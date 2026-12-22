// SPDX-License-Identifier: GPL-2.0-or-later
//! Candidate order from KeeperFX spdigger_stack.c (Tomasz Lis and contributors).
//! The game checks a face's centre before its flanks. Map state, route queries
//! and player RNG remain in the host. A plan is just 24 signed byte offsets.

#[derive(Clone, Copy)]
#[repr(C)]
pub struct DigPlan {
    faces: [[[i8; 2]; 3]; 4],
}

fn plan(order: [usize; 4]) -> DigPlan {
    const SIDES: [[i8; 2]; 4] = [[0, -1], [1, 0], [0, 1], [-1, 0]];
    DigPlan {
        faces: order.map(|side| {
            let [x, y] = SIDES[side];
            [0, -1, 1].map(|k| [2 * x - k * y, 2 * y + k * x])
        }),
    }
}

/// Nearest side on the dominant axis, then both perpendicular sides,
/// then the opposite side. Ties go to x. Work in widened map coordinates.
#[no_mangle]
pub extern "C" fn kfx_dig_plan(x: i32, y: i32, worker_x: i32, worker_y: i32) -> DigPlan {
    let dx = i64::from(worker_x) - i64::from(x);
    let dy = i64::from(worker_y) - i64::from(y);
    let horizontal = if dx < 0 { 3 } else { 1 };
    let vertical = if dy < 0 { 0 } else { 2 };
    let (near, side) = if dx.abs() >= dy.abs() {
        (horizontal, vertical)
    } else {
        (vertical, horizontal)
    };
    plan([near, side, side ^ 2, near ^ 2])
}

/// The caller samples PLAYER_RANDOM exactly once after checking diggability.
#[no_mangle]
pub extern "C" fn kfx_dig_drop_plan(first: u8) -> DigPlan {
    plan([0, 1, 2, 3].map(|step| (usize::from(first) + step) % 4))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn face_offsets_match_keeperfx_small_around_and_dig_pos() {
        let faces = [
            [[0, -2], [-1, -2], [1, -2]],
            [[2, 0], [2, -1], [2, 1]],
            [[0, 2], [1, 2], [-1, 2]],
            [[-2, 0], [-2, 1], [-2, -1]],
        ];
        for first in 0..4 {
            let mut expected = faces;
            expected.rotate_left(first);
            assert_eq!(kfx_dig_drop_plan(first as u8).faces, expected);
        }
    }

    #[test]
    fn dominant_axis_ties_and_extreme_coordinates() {
        let centers = |x, y, sx, sy| kfx_dig_plan(x, y, sx, sy).faces.map(|f| f[0]);
        assert_eq!(centers(0, 0, 0, 0), [[2, 0], [0, 2], [0, -2], [-2, 0]]);
        assert_eq!(centers(0, 0, -1, -1), [[-2, 0], [0, -2], [0, 2], [2, 0]]);
        assert_eq!(centers(0, 0, 1, -2), [[0, -2], [2, 0], [-2, 0], [0, 2]]);
        assert_eq!(
            centers(i32::MAX, 0, i32::MIN, 1),
            [[-2, 0], [0, 2], [0, -2], [2, 0]]
        );
    }
}
