// Secondary motion belongs to the render thread, never to game turns or save files.
use std::cell::RefCell;

type Point = [f32; 3];
const NONE: u16 = u16::MAX;
const MAX_PARTICLES: usize = 8192;
const MAX_INSTANCES: usize = 64;

struct Node {
    vertex: usize,
    freedom: f32,
    body: u16,
}
pub(crate) struct Cloth {
    count: usize,
    height: f32,
    nodes: Vec<Node>,
    copies: Vec<(usize, usize)>,
    // Each edge begins at a dynamic node. Its other end may be a skinned pin.
    edges: Vec<(usize, u16)>,
    node_at: Vec<u16>,
}

fn word(row: &[u8]) -> u16 {
    u16::from_le_bytes([row[0], row[1]])
}

impl Cloth {
    pub(crate) fn parse(rows: &[u8], faces: &[u8], height: f32) -> Option<Option<Self>> {
        let count = rows.len() / 5;
        let mut nodes = Vec::new();
        let mut copies = Vec::new();
        let mut node_at = vec![NONE; count];
        let mut leader = Vec::with_capacity(count);
        for (i, r) in rows.chunks_exact(5).enumerate() {
            let src = word(r) as usize;
            let body = word(&r[3..]);
            if src > i
                || (body != NONE && (body as usize >= count || rows[body as usize * 5 + 2] != 0))
            {
                return None;
            }
            if src != i {
                if leader[src] != src || rows[5 * src + 2..5 * src + 5] != r[2..] {
                    return None;
                }
                node_at[i] = node_at[src];
                if r[2] != 0 {
                    copies.push((i, src));
                }
            } else if r[2] != 0 {
                if nodes.len() >= MAX_PARTICLES {
                    return None;
                }
                node_at[i] = nodes.len() as u16;
                nodes.push(Node {
                    vertex: i,
                    freedom: r[2] as f32 / 255.,
                    body,
                });
            }
            leader.push(src);
        }
        if nodes.is_empty() {
            return Some(None);
        }
        let mut edges = Vec::new();
        for t in faces.chunks_exact(6) {
            let ids = [
                leader[word(t) as usize],
                leader[word(&t[2..]) as usize],
                leader[word(&t[4..]) as usize],
            ];
            for j in 0..3 {
                let (mut a, mut b) = (ids[j], ids[(j + 1) % 3]);
                if node_at[a] > node_at[b] {
                    std::mem::swap(&mut a, &mut b);
                }
                if a != b && node_at[a] != NONE {
                    edges.push((node_at[a] as usize, b as u16));
                }
            }
        }
        edges.sort_unstable();
        edges.dedup();
        if edges.len() > MAX_PARTICLES * 8 {
            return None;
        }
        Some(Some(Self {
            count,
            height,
            nodes,
            copies,
            edges,
            node_at,
        }))
    }
}

fn diff(a: Point, b: Point) -> Point {
    std::array::from_fn(|i| a[i] - b[i])
}
fn dot(a: Point, b: Point) -> f32 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}
fn shift(p: &mut Point, d: Point, s: f32) {
    for i in 0..3 {
        p[i] += s * d[i];
    }
}

#[derive(Default)]
struct State {
    slot: u32,
    born: u32,
    model: usize,
    stamp: i64,
    origin: Point,
    pos: Vec<Point>,
    prev: Vec<Point>,
}

impl State {
    fn step(
        &mut self,
        c: &Cloth,
        pose: &mut [Point],
        born: u32,
        now: i64,
        origin: Point,
        quality: u32,
    ) {
        let model = c as *const Cloth as usize;
        let elapsed = now.saturating_sub(self.stamp);
        let offset = diff(self.origin, origin);
        if self.model != model
            || self.born != born
            || !(0..=250_000_000).contains(&elapsed)
            || dot(offset, offset) > c.height * c.height
            || self.pos.len() != c.nodes.len()
        {
            self.model = model;
            self.born = born;
            self.stamp = now;
            self.origin = origin;
            self.pos = c.nodes.iter().map(|n| pose[n.vertex]).collect();
            self.prev.clone_from(&self.pos);
            return;
        }
        // Fixed 60 Hz steps, at most four per draw. Keep fractional time for fast displays.
        const STEP: i64 = 16_666_667;
        let steps = (elapsed / STEP).min(4);
        if steps > 0 {
            self.stamp = now - elapsed % STEP;
            self.origin = origin;
            for (p, q) in self.pos.iter_mut().zip(&mut self.prev) {
                shift(p, offset, 1.);
                shift(q, offset, 1.);
            }
        }
        for _ in 0..steps {
            for (i, n) in c.nodes.iter().enumerate() {
                let p = self.pos[i];
                let speed = diff(p, self.prev[i]);
                self.prev[i] = p;
                shift(&mut self.pos[i], speed, 0.91 * n.freedom);
                shift(
                    &mut self.pos[i],
                    diff(pose[n.vertex], p),
                    0.055 + 0.6 * (1. - n.freedom),
                );
                self.pos[i][2] -= c.height * 0.0015 * n.freedom;
            }
            // Preserve lengths in the animated garment. Pinned ends have zero mobility.
            for _ in 0..if quality > 1 { 4 } else { 1 } {
                for &(a, v) in &c.edges {
                    let v = v as usize;
                    let b = c.node_at[v];
                    let (other, wb) = if b == NONE {
                        (pose[v], 0.)
                    } else {
                        (self.pos[b as usize], c.nodes[b as usize].freedom)
                    };
                    let wa = c.nodes[a].freedom;
                    let d = diff(self.pos[a], other);
                    let rest = diff(pose[c.nodes[a].vertex], pose[v]);
                    let len = dot(d, d);
                    if len < 1e-8 {
                        continue;
                    }
                    let factor = 0.82 * (1. - (dot(rest, rest) / len).sqrt()) / (wa + wb);
                    shift(&mut self.pos[a], d, -factor * wa);
                    if b != NONE {
                        shift(&mut self.pos[b as usize], d, factor * wb);
                    }
                }
                for (i, n) in c.nodes.iter().enumerate() {
                    let p = &mut self.pos[i];
                    let target = pose[n.vertex];
                    let delta = diff(*p, target);
                    let limit = c.height * 0.105 * n.freedom;
                    let length = dot(delta, delta).sqrt();
                    if length > limit {
                        *p = target;
                        shift(p, delta, limit / length);
                    }
                    // Local moving contact plane from the nearest painted body vertex.
                    if n.body != NONE {
                        let normal = diff(target, pose[n.body as usize]);
                        let d = dot(normal, normal);
                        if d > 1e-6 {
                            let depth = dot(diff(*p, target), normal) / d;
                            if depth < -0.7 {
                                shift(p, normal, -0.7 - depth);
                            }
                        }
                    }
                    if !p.iter().all(|v| v.is_finite()) {
                        *p = target;
                        self.prev[i] = target;
                    }
                }
            }
        }
        // On a sub-tick display frame preserve the simulated world position
        // even if the creature root has moved since the last integration.
        for (n, p) in c.nodes.iter().zip(&self.pos) {
            pose[n.vertex] = *p;
            if steps == 0 {
                shift(&mut pose[n.vertex], offset, 1.);
            }
        }
        for &(i, j) in &c.copies {
            pose[i] = pose[j];
        }
    }
}

thread_local! {static CACHE: RefCell<Vec<State>>=const {RefCell::new(Vec::new())};}

#[no_mangle]
pub extern "C" fn kfx_cloth_reset() {
    CACHE.with(|c| c.borrow_mut().clear());
}

/// Called with a live parsed cloth handle and a writable array of its level's vertices.
#[no_mangle]
pub unsafe extern "C" fn kfx_cloth_step(
    cloth: *const Cloth,
    xyz: *mut Point,
    slot: u32,
    born: u32,
    time_ns: i64,
    x: f32,
    y: f32,
    z: f32,
    quality: u32,
) {
    if cloth.is_null() || xyz.is_null() || quality == 0 {
        return;
    }
    let c = unsafe { &*cloth };
    let pose = unsafe { std::slice::from_raw_parts_mut(xyz, c.count) };
    CACHE.with(|cache| {
        let mut states = cache.borrow_mut();
        let index = if let Some(i) = states.iter().position(|s| s.slot == slot) {
            i
        } else {
            if states.len() == MAX_INSTANCES {
                // Don't thrash every active simulation in a packed room.
                let (oldest, state) = states
                    .iter()
                    .enumerate()
                    .min_by_key(|(_, s)| s.stamp)
                    .unwrap();
                if (0..=100_000_000).contains(&time_ns.saturating_sub(state.stamp)) {
                    return;
                }
                states.swap_remove(oldest);
            }
            states.push(State {
                slot,
                ..Default::default()
            });
            states.len() - 1
        };
        states[index].step(c, pose, born, time_ns, [x, y, z], quality);
    });
}

#[cfg(test)]
mod tests {
    use super::*;

    fn panel() -> Cloth {
        // Vertices 0 and 1 are pins, 3 is a split UV copy of the moving tip.
        let mut rows = Vec::new();
        for (i, w, b) in [
            (0u16, 0, NONE),
            (1, 0, NONE),
            (2, 255, 4),
            (2, 255, 4),
            (4, 0, NONE),
        ] {
            rows.extend(i.to_le_bytes());
            rows.push(w);
            rows.extend(b.to_le_bytes());
        }
        Cloth::parse(&rows, &[0, 0, 1, 0, 2, 0], 400.)
            .unwrap()
            .unwrap()
    }

    #[test]
    fn pins_seams_contacts_motion_and_resets() {
        let panel = panel();
        let rest = [
            [0., 0., 90.],
            [40., 0., 90.],
            [20., 0., 30.],
            [20., 0., 30.],
            [20., -4., 30.],
        ];
        let mut s = State::default();
        let mut p = rest;
        s.step(&panel, &mut p, 10, 0, [0.; 3], 2);
        s.step(&panel, &mut p, 10, 17_000_000, [0., 20., 0.], 2);
        assert_eq!(p[..2], rest[..2]);
        assert_eq!(p[2], p[3]);
        assert!(p[2][1] < -0.1 && p[2][1] >= -2.801);
        for i in 2..120 {
            p = rest;
            s.step(&panel, &mut p, 10, i * 17_000_000, [0., 20., 0.], 1);
            let d = diff(p[2], rest[2]);
            assert!(dot(d, d) <= 42.01 * 42.01);
        }
        p = rest;
        s.step(&panel, &mut p, 11, 120 * 17_000_000, [20., 0., 0.], 2);
        assert_eq!(p, rest);
        s.step(&panel, &mut p, 11, 3_000_000_000, [300., 0., 0.], 2);
        assert_eq!(p, rest);
    }

    #[test]
    fn rejects_missing_leaders_and_mobile_contacts() {
        assert!(Cloth::parse(&[1, 0, 0, 255, 255], &[], 300.).is_none());
        assert!(Cloth::parse(&[0, 0, 255, 0, 0], &[], 300.).is_none());
        assert!(Cloth::parse(&[0, 0, 255, 2, 0], &[], 300.).is_none());
        assert!(Cloth::parse(&[0, 0, 255, 255, 255, 0, 0, 128, 255, 255], &[], 300.).is_none());
    }
}
