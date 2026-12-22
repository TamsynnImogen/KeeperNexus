// SPDX-License-Identifier: GPL-2.0-or-later
//! The render thread owns a Bevy world. Borrow the frame only during extraction,
//! reuse the GPU staging and phase vectors, then submit in original bucket order.
use bevy_ecs::{prelude::*, system::InRef};
use std::{
    ffi::{c_long, c_void},
    mem::size_of,
    slice,
};

#[repr(C)]
#[derive(Clone, Copy, Default)]
struct Corner {
    x: c_long,
    y: c_long,
    u: c_long,
    v: c_long,
    shade: c_long,
    camera: i32,
    world: [i32; 3],
    depth16: i32,
}

#[repr(C)]
#[derive(Default)]
struct Triangle {
    corners: [Corner; 3],
    width: i32,
    height: i32,
    last_bucket: i32,
    variation: i32,
    tile: i32,
    layer: i32,
    attributes: i32,
    uv: i32,
    column: i32,
    row: i32,
    period_u: i32,
    period_v: i32,
}

#[repr(C)]
#[derive(Debug, PartialEq)]
pub struct Vertex {
    position: [f32; 3],
    texel: [f32; 2],
    shade: f32,
    subtile: [f32; 2],
    camera: f32,
    variation: f32,
    world: [f32; 3],
    tile: f32,
    surface: [f32; 2],
    layer: f32,
    attributes: f32,
}

impl Triangle {
    fn vertex(&self, p: Corner) -> Vertex {
        let texel = [p.u, p.v].map(|v| v as f32 / 65536.);
        let [u, v] = texel.map(|t| t / 32.);
        let surface = match self.uv {
            0 => [0.; 2],
            1 => [u, v],
            2 => [2. * u, v],
            _ => {
                let s = (self.column as f32 + u) / self.period_u as f32;
                let mut t = (self.row as f32 + v) / self.period_v as f32;
                if self.uv == 4 {
                    // Two rock variants share one texture. Avoid bleeding
                    // between their halves at the height-band boundary.
                    let inset = 0.5 / 512.;
                    let variant = (self.row / self.period_v) as f32;
                    t = 0.5 * variant + inset + (t - variant) * (0.5 - 2. * inset);
                }
                [s, t]
            }
        };
        Vertex {
            position: [
                p.x as f32 / self.width as f32 * 2. - 1.,
                1. - p.y as f32 / self.height as f32 * 2.,
                2. * (p.depth16 as f32 / 16.) / self.last_bucket as f32 - 1.,
            ],
            texel,
            shade: (p.shade >> 16) as f32 / 32.,
            subtile: [0.; 2],
            camera: p.camera.max(1) as f32,
            variation: self.variation as f32,
            world: p.world.map(|v| v as f32),
            tile: self.tile as f32,
            surface,
            layer: self.layer as f32,
            attributes: self.attributes as f32,
        }
    }
}

#[repr(C)]
#[derive(Default)]
struct Command {
    kind: i32,
    start: i32,
    count: i32,
    sprite_start: i32,
    sprite_count: i32,
}

#[derive(Resource, Default)]
struct Geometry(Vec<Vertex>);
#[derive(Resource, Default)]
struct Phase(Vec<Op>);
#[derive(Debug, PartialEq)]
enum Op {
    Draw(i32, i32),
    Clear,
    Animate,
}

fn prepare(InRef(triangles): InRef<[Triangle]>, mut geometry: ResMut<Geometry>) -> bool {
    let vertices = &mut geometry.0;
    vertices.clear();
    if triangles.len() > i32::MAX as usize / 3 {
        return false;
    }
    vertices.reserve(triangles.len() * 3);
    for t in triangles {
        if t.width <= 0
            || t.height <= 0
            || t.last_bucket <= 0
            || !(0..=4).contains(&t.uv)
            || (t.uv >= 3 && (t.period_u <= 0 || t.period_v <= 0))
        {
            return false;
        }
        vertices.extend(t.corners.map(|p| t.vertex(p)));
    }
    true
}

fn queue(
    InRef(commands): InRef<[Command]>,
    geometry: Res<Geometry>,
    mut phase: ResMut<Phase>,
) -> bool {
    phase.0.clear();
    for c in commands {
        match c.kind {
            0 => {
                let Some(end) = c.start.checked_add(c.count) else {
                    return false;
                };
                if c.start < 0
                    || c.count < 0
                    || c.start % 3 != 0
                    || c.count % 3 != 0
                    || end as usize > geometry.0.len()
                {
                    return false;
                }
                if c.count == 0 {
                    continue;
                }
                // Only merge contiguous draws with identical atlas state.
                if let Some(Op::Draw(first, count)) = phase.0.last_mut() {
                    if *first + *count == c.start {
                        *count += c.count;
                        continue;
                    }
                }
                phase.0.push(Op::Draw(c.start, c.count));
            }
            1 => (), // Sprites have their own later pass.
            2 => phase.0.push(Op::Clear),
            3 => phase.0.push(Op::Animate),
            _ => return false,
        }
    }
    true
}

#[repr(C)]
pub struct Input {
    triangles: *const Triangle,
    triangle_count: usize,
    commands: *const Command,
    command_count: usize,
    reference: *const Vertex,
    reference_count: usize,
}

pub struct WorldPass(World);
#[repr(u32)]
#[derive(Clone, Copy)]
pub enum Action {
    Upload,
    Draw,
    Clear,
    Animate,
}
type Sink = unsafe extern "C" fn(*mut c_void, Action, *const Vertex, i32, i32);

impl WorldPass {
    fn new() -> Self {
        let mut world = World::new();
        world.init_resource::<Geometry>();
        world.init_resource::<Phase>();
        Self(world)
    }

    fn render(
        &mut self,
        triangles: &[Triangle],
        commands: &[Command],
        reference: Option<&[Vertex]>,
        mut emit: impl FnMut(Action, *const Vertex, i32, i32),
    ) -> i32 {
        if !self
            .0
            .run_system_cached_with(prepare, triangles)
            .unwrap_or(false)
            || !self
                .0
                .run_system_cached_with(queue, commands)
                .unwrap_or(false)
        {
            return -1;
        }
        let vertices = &self.0.resource::<Geometry>().0;
        if let Some(expected) = reference {
            if expected.len() != vertices.len() {
                return -2;
            }
            if let Some(i) = vertices.iter().zip(expected).position(|(a, b)| a != b) {
                return i as i32 + 1;
            }
        }
        emit(Action::Upload, vertices.as_ptr(), 0, vertices.len() as i32);
        for op in &self.0.resource::<Phase>().0 {
            let (kind, start, count) = match *op {
                Op::Draw(s, n) => (Action::Draw, s, n),
                Op::Clear => (Action::Clear, 0, 0),
                Op::Animate => (Action::Animate, 0, 0),
            };
            emit(kind, std::ptr::null(), start, count);
        }
        0
    }
}

#[no_mangle]
pub extern "C" fn kfx_world_new(triangle: usize, command: usize, vertex: usize) -> *mut WorldPass {
    if (triangle, command, vertex)
        != (
            size_of::<Triangle>(),
            size_of::<Command>(),
            size_of::<Vertex>(),
        )
    {
        return std::ptr::null_mut();
    }
    Box::into_raw(Box::new(WorldPass::new()))
}

/// # Safety
/// Pass is null or the unique handle from kfx_world_new after the last submission.
#[no_mangle]
pub unsafe extern "C" fn kfx_world_free(pass: *mut WorldPass) {
    if !pass.is_null() {
        drop(unsafe { Box::from_raw(pass) });
    }
}

// SAFETY: caller supplies immutable native vectors alive for this submission.
// Empty std::vectors may return null. Reject impossible lengths before slicing.
unsafe fn borrowed<'a, T>(p: *const T, n: usize) -> Option<&'a [T]> {
    if n == 0 {
        return Some(&[]);
    }
    if p.is_null() || n > isize::MAX as usize / size_of::<T>() {
        return None;
    }
    Some(unsafe { slice::from_raw_parts(p, n) })
}

/// # Safety
/// The render thread owns pass exclusively. All input arrays are aligned,
/// initialized and borrowed for this call. The sink must consume upload bytes
/// synchronously, never re-enter, retain pointers or unwind across this ABI.
#[no_mangle]
pub unsafe extern "C" fn kfx_world_render(
    pass: *mut WorldPass,
    input: *const Input,
    context: *mut c_void,
    sink: Option<Sink>,
) -> i32 {
    let (Some(pass), Some(f), Some(sink)) =
        (unsafe { pass.as_mut() }, unsafe { input.as_ref() }, sink)
    else {
        return -1;
    };
    let Some(triangles) = (unsafe { borrowed(f.triangles, f.triangle_count) }) else {
        return -1;
    };
    let Some(commands) = (unsafe { borrowed(f.commands, f.command_count) }) else {
        return -1;
    };
    let reference = if f.reference.is_null() && f.reference_count == 0 {
        None
    } else {
        let Some(slice) = (unsafe { borrowed(f.reference, f.reference_count) }) else {
            return -1;
        };
        Some(slice)
    };
    pass.render(
        triangles,
        commands,
        reference,
        |op, data, first, count| unsafe { sink(context, op, data, first, count) },
    )
}

#[cfg(test)]
mod tests {
    use super::*;

    fn triangle() -> Triangle {
        Triangle {
            width: 800,
            height: 600,
            last_bucket: 4097,
            period_u: 3,
            period_v: 4,
            ..Default::default()
        }
    }

    #[test]
    fn projection_preserves_signed_texels_sub_bucket_depth_and_materials() {
        let mut t = triangle();
        let p = Corner {
            x: 600,
            y: 150,
            shade: 49 << 16,
            camera: -4,
            u: -16 << 16,
            v: 48 << 16,
            depth16: 4097 * 8,
            world: [-3, 2, 100],
        };
        let v = t.vertex(p);
        assert_eq!(v.position, [0.5, 0.5, 0.]);
        assert_eq!(v.texel, [-16., 48.]);
        assert_eq!(v.surface, [0., 0.]);
        assert_eq!(v.shade, 49. / 32.);
        assert_eq!(v.camera, 1.);
        assert_eq!(v.world, [-3., 2., 100.]);
        t.uv = 1;
        assert_eq!(t.vertex(p).surface, [-0.5, 1.5]);
        t.uv = 2;
        assert_eq!(t.vertex(p).surface, [-1., 1.5]);
        t.column = 2;
        t.row = 4;
        t.uv = 3;
        assert_eq!(t.vertex(p).surface, [0.5, 1.375]);
        t.uv = 4;
        assert_eq!(t.vertex(p).surface, [0.5, 0.68774414]);
    }

    fn draw(start: i32, count: i32) -> Command {
        Command {
            start,
            count,
            ..Default::default()
        }
    }

    #[test]
    fn batches_respect_texture_changes_and_reuse_the_world() {
        let mut world = WorldPass::new();
        let triangles = [triangle(), triangle(), triangle()];
        let commands = [
            draw(0, 3),
            draw(3, 3),
            Command {
                kind: 1,
                ..Default::default()
            },
            Command {
                kind: 3,
                ..Default::default()
            },
            draw(6, 3),
            Command {
                kind: 2,
                ..Default::default()
            },
            draw(0, 3),
        ];
        let mut output = Vec::new();
        assert_eq!(
            world.render(&triangles, &commands, None, |op, _, s, n| output
                .push((op as u32, s, n))),
            0
        );
        assert_eq!(
            output,
            [
                (0, 0, 9),
                (1, 0, 6),
                (3, 0, 0),
                (1, 6, 3),
                (2, 0, 0),
                (1, 0, 3)
            ]
        );
        output.clear();
        assert_eq!(
            world.render(&[], &[], None, |op, _, s, n| output.push((op as u32, s, n))),
            0
        );
        assert_eq!(output, [(0, 0, 0)]);
    }

    #[test]
    fn bad_frames_never_reach_the_gpu() {
        let mut world = WorldPass::new();
        let t = triangle();
        let mut expected = t.corners.map(|p| t.vertex(p));
        expected[1].tile = 1.;
        let triangles = &[t];
        let fail = |_, _, _, _| panic!("unexpected submission");
        assert_eq!(world.render(triangles, &[], Some(&expected), fail), 2);
        assert_eq!(world.render(triangles, &[], Some(&[]), fail), -2);
        for bad in [
            draw(-3, 3),
            draw(0, 4),
            draw(3, 3),
            draw(i32::MAX, 3),
            Command {
                kind: 9,
                ..Default::default()
            },
        ] {
            assert_eq!(world.render(triangles, &[draw(0, 3), bad], None, fail), -1);
        }
        assert_eq!(world.render(&[Triangle::default()], &[], None, fail), -1);
        assert!(kfx_world_new(1, 2, 3).is_null());
    }
}
