"""Fold the Fairy's wings and relax the sleep pose in the 19-bone export."""

import argparse
from pathlib import Path
import struct

import numpy as np


def soften_joint(transform, amount):
    """Reduce a joint's bend around its existing pivot."""
    rotation = transform[:3, :3]
    offset = transform[:3, 3]
    cross = (rotation - rotation.T) * .5
    sine = np.linalg.norm(cross[[2, 0, 1], [1, 2, 0]])
    if sine < 1e-6:
        return transform
    angle = np.arctan2(sine, (np.trace(rotation) - 1) * .5) * amount
    cross /= sine
    identity = np.eye(3)
    softened = identity + np.sin(angle) * cross + (1 - np.cos(angle)) * cross @ cross
    pivot = np.linalg.pinv(identity - rotation, rcond=1e-5) @ offset
    result = np.eye(4)
    result[:3, :3] = softened
    result[:3, 3] = (identity - softened) @ pivot + amount * (offset - (identity - rotation) @ pivot)
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("model", type=Path)
    parser.add_argument("output", type=Path)
    args = parser.parse_args()
    data = bytearray(args.model.read_bytes())
    vertices, faces, bones, clips = struct.unpack_from("<4H", data, 8)
    if not data.startswith(b"KNCRMD01") or bones != 19 or data[16:48].rstrip(b"\0") != b"fairy.png":
        raise ValueError("Expected the Fairy's 19-bone Keeper Nexus mesh")

    # The Fairy rig places both wing bones after the upper body, before the legs.
    # Their transform during sleep should follow the chest while the wings rest.
    chest = 2
    wings = (11, 12)
    directory = 48 + vertices * 18 + faces * 6
    cursor = directory + 20 * clips
    for index in range(clips):
        name, frames, _, _ = struct.unpack_from("<16sHBB", data, directory + index * 20)
        if name.rstrip(b"\0") == b"Sleep":
            break
        cursor += frames * bones * 48
    else:
        raise ValueError("Fairy mesh has no Sleep clip")

    track = np.frombuffer(data, dtype="<f4", count=frames * bones * 12, offset=cursor).reshape(frames, bones, 3, 4)
    matrices = np.tile(np.eye(4), (frames, bones, 1, 1))
    matrices[:, :, :3] = track
    relative = np.linalg.inv(matrices[:, chest, None]) @ matrices[:, wings]

    # Use the same fold already present at the most tucked phase of the flapping clip.
    # Pick the phase with the narrowest total wing span in the chest's frame.
    rest = np.frombuffer(data, dtype="<i2", count=vertices * 5, offset=48).reshape(vertices, 5)[:, :3]
    skin = np.frombuffer(data, dtype="u1", count=vertices * 8, offset=48 + vertices * 10).reshape(vertices, 8)
    weighted = np.argmax(skin[:, 4:], axis=1)
    dominant = skin[np.arange(vertices), weighted]
    centroids = np.array([np.median(rest[dominant == wing], axis=0) for wing in wings])
    if not np.all(np.isfinite(centroids)):
        raise ValueError("Expected weighted vertices on both Fairy wing bones")
    local = relative[:, :, :3, :3] @ centroids[..., None] + relative[:, :, :3, 3, None]
    folded = np.argmin(np.linalg.norm(local[:, 0] - local[:, 1], axis=1).ravel())
    tuned = matrices.copy()
    tuned[:, wings] = matrices[:, chest, None] @ relative[folded]

    # Ease the deep knee curls and head tilt inherited from the stock humanoid pose.
    # The children follow the adjusted hips and knees at their original connections.
    for joint, parent, amount in ((4, 3, .55), (13, 0, .68), (14, 13, .62), (15, 14, 1.),
                                  (16, 0, .68), (17, 16, .62), (18, 17, 1.)):
        local = np.linalg.inv(matrices[:, parent]) @ matrices[:, joint]
        if amount < 1.:
            local = np.stack([soften_joint(frame, amount) for frame in local])
        tuned[:, joint] = tuned[:, parent] @ local
    track[:] = tuned[:, :, :3, :]
    args.output.write_bytes(data)


if __name__ == "__main__":
    main()
