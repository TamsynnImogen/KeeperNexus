use crate::cloth::Cloth;
use std::ffi::c_char;
use std::mem::size_of;
use std::ptr;

// These bounds also size the C renderer's scratch buffers (creature_models.h).
const MAX_VERTICES: usize = 65535;
const MAX_FACES: usize = 131072;
const MAX_BONES: usize = 256;
const MAX_CLIPS: usize = 32;

#[derive(Clone, Copy)]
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
    height: u32,
    unit: f32,
    lod_count: u32,
    lods: *const CreatureMesh,
    cloth: *const Cloth,
}

#[repr(C)]
struct OwnedMesh {
    mesh: CreatureMesh, // First field, so the C view also identifies its owner.
    _poses: Vec<f32>,
    _lods: Vec<CreatureMesh>,
    _cloth: Vec<Option<Cloth>>,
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
    let version = match take_array(&mut input)? {
        b"KNCRMD01" => 1,
        b"KNCRMD02" => 2,
        b"KNCRMD03" => 3,
        _ => return None,
    };
    let baked = version == 2;
    let first = read_word(&mut input)?;
    let second = read_word(&mut input)?;
    let bones = read_word(&mut input)?;
    let clips = read_word(&mut input)?;
    let texture = read_name(&mut input)?;
    let (count, height, unit) = if version == 3 {
        if !(1..=3).contains(&first) || !(1..=2047).contains(&second) {
            return None;
        }
        (first, second as u32, 1.0 / 16.0)
    } else {
        (1, 0, 1.0)
    };
    if !(1..=MAX_CLIPS).contains(&clips)
        || (baked && bones != 0)
        || (!baked && !(1..=MAX_BONES).contains(&bones))
        || texture[0] == 0
    {
        return None;
    }
    let mut levels = Vec::with_capacity(count);
    let mut fabric = Vec::with_capacity(count);
    let mut limit = MAX_FACES;
    for _ in 0..count {
        let (vertices, faces) = if version == 3 {
            (
                u32::from_le_bytes(*take_array(&mut input)?) as usize,
                u32::from_le_bytes(*take_array(&mut input)?) as usize,
            )
        } else {
            (first, second)
        };
        if !(1..=MAX_VERTICES).contains(&vertices) || !(1..=limit).contains(&faces) {
            return None;
        }
        limit = faces - 1;
        let vertex_data = take(&mut input, vertices * 10)?.as_ptr();
        let skin_data = if baked {
            ptr::null()
        } else {
            let skin = take(&mut input, vertices * 8)?;
            for row in skin.chunks_exact(8) {
                let (indices, weights) = row.split_at(4);
                if indices
                    .iter()
                    .zip(weights)
                    .any(|(&b, &w)| w != 0 && b as usize >= bones)
                    || (version == 3 && weights.iter().map(|&w| w as u32).sum::<u32>() != 255)
                {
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
        fabric.push(if version == 3 {
            Cloth::parse(take(&mut input, vertices * 5)?, faces_bytes, height as f32)?
        } else {
            None
        });
        levels.push(CreatureMesh {
            vertices: vertices as u32,
            faces: faces as u32,
            bones: bones as u32,
            clips: clips as u32,
            texture,
            vertex_data,
            skin_data,
            face_data: faces_bytes.as_ptr(),
            clip: std::array::from_fn(|_| CreatureMeshClip::default()),
            height,
            unit,
            lod_count: 0,
            lods: ptr::null(),
            cloth: ptr::null(),
        });
    }
    let vertices = first; // baked files only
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

    for (level, cloth) in levels.iter_mut().zip(&fabric) {
        level.clip = clip;
        if let Some(c) = cloth {
            level.cloth = c;
        }
    }
    let mut mesh = levels.remove(0);
    if !levels.is_empty() {
        mesh.lods = levels.as_ptr();
        mesh.lod_count = levels.len() as u32;
    }
    Some(OwnedMesh {
        mesh,
        _poses: poses,
        _lods: levels,
        _cloth: fabric,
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
        let mut data = if baked {
            b"KNCRMD02".to_vec()
        } else {
            b"KNCRMD01".to_vec()
        };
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
                assert!(
                    parse(&data[..length]).is_none(),
                    "accepted truncation at {length}"
                );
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

    #[test]
    fn lod_views_share_clips_and_reject_inconsistent_levels() {
        let base = model(false);
        let mut data = base[..48].to_vec();
        data[..8].copy_from_slice(b"KNCRMD03");
        data[8..12].copy_from_slice(&[2, 0, 44, 1]);
        for faces in [2u32, 1] {
            data.extend(1u32.to_le_bytes());
            data.extend(faces.to_le_bytes());
            data.extend(&base[48..66]);
            data.extend(vec![0; 6 * faces as usize]);
            data.extend([0, 0, 255, 255, 255]);
        }
        data.extend(&base[72..]);
        let owner = parse(&data).unwrap();
        assert_eq!(owner.mesh.lod_count, 1);
        let far = unsafe { &*owner.mesh.lods };
        assert_eq!(far.faces, 1);
        assert_eq!(far.clip[0].poses, owner.mesh.clip[0].poses);
        assert!(!far.cloth.is_null());
        for len in 0..data.len() {
            assert!(parse(&data[..len]).is_none());
        }
        let mut bad = data.clone();
        bad[48 + 8 + 18 + 12 + 5 + 4] = 2;
        assert!(parse(&bad).is_none());
        data[48 + 8 + 10 + 4] = 100;
        assert!(parse(&data).is_none());
    }

    #[test]
    fn large_model_keeps_u16_indices_and_u32_triangle_counts() {
        let mut data = b"KNCRMD03".to_vec();
        data.extend([1, 0, 88, 2, 0, 1, 1, 0]);
        data.extend(b"coat.png");
        data.resize(48, 0);
        data.extend((MAX_VERTICES as u32).to_le_bytes());
        data.extend((MAX_FACES as u32).to_le_bytes());
        data.resize(56 + 10 * MAX_VERTICES, 0);
        for _ in 0..MAX_VERTICES {
            data.extend([255, 0, 0, 0, 255, 0, 0, 0]);
        }
        for _ in 0..MAX_FACES {
            data.extend([0, 0, 1, 0, 254, 255]);
        }
        for i in 0..MAX_VERTICES {
            data.extend((i as u16).to_le_bytes());
            data.extend([0, 255, 255]);
        }
        data.extend(&model(false)[72..92]);
        data.resize(data.len() + MAX_BONES * 48, 0);
        assert_eq!(parse(&data).unwrap().mesh.faces, 131072);
        for (start, limit) in [(48, MAX_VERTICES), (52, MAX_FACES)] {
            let mut bad = data.clone();
            bad[start..start + 4].copy_from_slice(&((limit + 1) as u32).to_le_bytes());
            assert!(parse(&bad).is_none());
        }
        data[12] = 1;
        assert!(parse(&data).is_none());
    }
}
