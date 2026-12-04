use std::ffi::c_char;
use std::mem::size_of;
use std::ptr;

// These bounds also size the C renderer's scratch buffers (creature_models.h).
const MAX_VERTICES: usize = 8192;
const MAX_FACES: usize = 8192;
const MAX_BONES: usize = 64;
const MAX_CLIPS: usize = 32;

#[repr(C)]
struct CreatureMeshClip {
    name: [c_char; 16],
    frames: u16,
    fps: u8,
    looping: u8,
    poses: *const f32,
    vertex_frames: *const u8,
}

impl Default for CreatureMeshClip {
    fn default() -> Self {
        Self {
            name: [0; 16],
            frames: 0,
            fps: 0,
            looping: 0,
            poses: ptr::null(),
            vertex_frames: ptr::null(),
        }
    }
}

#[repr(C)]
pub struct CreatureMesh {
    vertices: u32,
    faces: u32,
    bones: u32,
    clips: u32,
    texture: [c_char; 32],
    vertex_data: *const u8,
    skin_data: *const u8,
    face_data: *const u8,
    clip: [CreatureMeshClip; MAX_CLIPS],
}

#[repr(C)]
struct OwnedMesh {
    mesh: CreatureMesh, // First field, so the C view also identifies its owner.
    _poses: Vec<f32>,
}

fn take<'a>(input: &mut &'a [u8], count: usize) -> Option<&'a [u8]> {
    let bytes = input.get(..count)?;
    *input = input.get(count..)?;
    Some(bytes)
}

fn take_array<'a, const N: usize>(input: &mut &'a [u8]) -> Option<&'a [u8; N]> {
    take(input, N)?.try_into().ok()
}

fn read_word(input: &mut &[u8]) -> Option<usize> {
    Some(u16::from_le_bytes(*take_array(input)?) as usize)
}

fn read_name<const N: usize>(input: &mut &[u8]) -> Option<[c_char; N]> {
    let mut name = take_array::<N>(input)?.map(|byte| byte as c_char);
    name[N - 1] = 0;
    Some(name)
}

fn parse(mut input: &[u8]) -> Option<OwnedMesh> {
    let baked = match take_array(&mut input)? {
        b"KNCRMD01" => false,
        b"KNCRMD02" => true,
        _ => return None,
    };
    let vertices = read_word(&mut input)?;
    let faces = read_word(&mut input)?;
    let bones = read_word(&mut input)?;
    let clips = read_word(&mut input)?;
    let texture = read_name(&mut input)?;
    if !(1..=MAX_VERTICES).contains(&vertices)
        || !(1..=MAX_FACES).contains(&faces)
        || !(1..=MAX_CLIPS).contains(&clips)
        || (baked && bones != 0)
        || (!baked && !(1..=MAX_BONES).contains(&bones))
        || texture[0] == 0
    {
        return None;
    }

    let vertex_data = take(&mut input, vertices * 10)?.as_ptr();
    let skin_data = if baked {
        ptr::null()
    } else {
        let skin = take(&mut input, vertices * 8)?;
        for weights in skin.chunks_exact(8) {
            let (indices, weights) = weights.split_at(4);
            if indices.iter().zip(weights).any(|(&bone, &weight)| weight != 0 && bone as usize >= bones) {
                return None;
            }
        }
        skin.as_ptr()
    };
    let faces_bytes = take(&mut input, faces * 6)?;
    let mut indices = faces_bytes;
    while !indices.is_empty() {
        if read_word(&mut indices)? >= vertices {
            return None;
        }
    }

    let mut clip = std::array::from_fn(|_| CreatureMeshClip::default());
    for entry in clip.get_mut(..clips)? {
        entry.name = read_name(&mut input)?;
        entry.frames = read_word(&mut input)? as u16;
        let [fps, flags] = *take_array(&mut input)?;
        entry.fps = fps;
        entry.looping = flags & 1;
        if entry.frames == 0 {
            return None;
        }
    }

    let active_clips = clip.get_mut(..clips)?;
    let mut poses = Vec::new();
    if baked {
        for entry in active_clips {
            let bytes = (entry.frames as usize).checked_mul(vertices * 6)?;
            entry.vertex_frames = take(&mut input, bytes)?.as_ptr();
        }
        if !input.is_empty() {
            return None;
        }
    } else {
        let floats_per_frame = bones * 12;
        let floats = active_clips.iter().try_fold(0usize, |total, entry| {
            total.checked_add((entry.frames as usize).checked_mul(floats_per_frame)?)
        })?;
        if input.len() != floats.checked_mul(size_of::<f32>())? {
            return None;
        }
        poses.try_reserve_exact(floats).ok()?;
        for _ in 0..floats {
            let value = f32::from_le_bytes(*take_array(&mut input)?);
            if !value.is_finite() {
                return None;
            }
            poses.push(value);
        }
        let mut start = 0;
        for entry in active_clips {
            let end = start + entry.frames as usize * floats_per_frame;
            entry.poses = poses.get(start..end)?.as_ptr();
            start = end;
        }
    }

    Some(OwnedMesh {
        mesh: CreatureMesh {
            vertices: vertices as u32,
            faces: faces as u32,
            bones: bones as u32,
            clips: clips as u32,
            texture,
            vertex_data,
            skin_data,
            face_data: faces_bytes.as_ptr(),
            clip,
        },
        _poses: poses,
    })
}

/// The caller keeps the input readable and immutable until the returned mesh is freed.
#[no_mangle]
pub unsafe extern "C" fn kfx_knm_parse(data: *const u8, length: usize) -> *const CreatureMesh {
    if data.is_null() || length > isize::MAX as usize {
        return ptr::null();
    }
    let bytes = unsafe { std::slice::from_raw_parts(data, length) };
    parse(bytes).map_or(ptr::null(), |mesh| Box::into_raw(Box::new(mesh)).cast())
}

/// A non-null pointer must be an outstanding result from kfx_knm_parse.
#[no_mangle]
pub unsafe extern "C" fn kfx_knm_free(mesh: *const CreatureMesh) {
    if !mesh.is_null() {
        drop(unsafe { Box::from_raw(mesh.cast_mut().cast::<OwnedMesh>()) });
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn model(baked: bool) -> Vec<u8> {
        let mut data = if baked { b"KNCRMD02".to_vec() } else { b"KNCRMD01".to_vec() };
        data.extend_from_slice(&[1, 0, 1, 0, u8::from(!baked), 0, 1, 0]);
        data.extend_from_slice(b"imp.png");
        data.resize(48 + 10, 0);
        if !baked {
            data.extend_from_slice(&[0, 255, 255, 255, 255, 0, 0, 0]);
        }
        data.extend_from_slice(&[0; 6]);
        data.extend_from_slice(b"Idle\0\0\0\0\0\0\0\0\0\0\0\0\x01\0\x1e\x01");
        if baked {
            data.extend_from_slice(&[1, 0, 2, 0, 3, 0]);
        } else {
            for _ in 0..12 {
                data.extend_from_slice(&1.25f32.to_le_bytes());
            }
        }
        data
    }

    #[test]
    fn validates_both_formats_and_every_truncation() {
        for baked in [false, true] {
            let mut data = model(baked);
            let mesh = parse(&data).unwrap();
            assert_eq!(mesh.mesh.clip[0].fps, 30);
            assert_eq!(mesh.mesh.clip[0].looping, 1);
            assert_eq!(mesh.mesh.clip[0].poses.is_null(), baked);
            assert_eq!(mesh.mesh.clip[0].vertex_frames.is_null(), !baked);
            if !baked {
                assert_eq!(mesh._poses, [1.25; 12]);
            }
            for length in 0..data.len() {
                assert!(parse(&data[..length]).is_none(), "accepted truncation at {length}");
            }
            data.push(0);
            assert!(parse(&data).is_none());
        }
    }

    #[test]
    fn rejects_invalid_face_bone_and_pose_values() {
        let mut data = model(false);
        data[58] = 1;
        assert!(parse(&data).is_none());
        data[58] = 0;
        data[66] = 1;
        assert!(parse(&data).is_none());
        data[66] = 0;
        let start = data.len() - 4;
        data[start..].copy_from_slice(&f32::NAN.to_le_bytes());
        assert!(parse(&data).is_none());
    }
}
