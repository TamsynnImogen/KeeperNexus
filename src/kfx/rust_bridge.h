#ifndef KFX_RUST_BRIDGE_H
#define KFX_RUST_BRIDGE_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/** Relative subtile offsets from the target slab centre, middle first. */
struct KfxDigOffset { int8_t x, y; };
struct KfxDigPlan { struct KfxDigOffset faces[4][3]; };
struct KfxDigPlan kfx_dig_plan(int32_t x, int32_t y, int32_t worker_x, int32_t worker_y);
struct KfxDigPlan kfx_dig_drop_plan(uint8_t first);

struct CreatureMesh;
/** The input stays readable and immutable until the mesh has been freed. */
const struct CreatureMesh *kfx_knm_parse(const uint8_t *data, size_t length);
void kfx_knm_free(const struct CreatureMesh *mesh);

/** Render thread only. xyz is the current rotated skinned pose in map units. */
void kfx_cloth_step(const void *cloth, float (*xyz)[3], uint32_t slot, uint32_t born,
    int64_t time_ns, float x, float y, float z, uint32_t quality);
void kfx_cloth_reset(void);

struct FrameHandoff;
/** The owner frees the handle only after joining the worker thread. */
struct FrameHandoff *kfx_frame_handoff_new(void);
void kfx_frame_handoff_free(struct FrameHandoff *handoff);
void kfx_frame_handoff_initialized(const struct FrameHandoff *handoff);
void kfx_frame_handoff_wait_initialized(const struct FrameHandoff *handoff);
void kfx_frame_handoff_wait_idle(const struct FrameHandoff *handoff);
uint8_t kfx_frame_handoff_is_idle(const struct FrameHandoff *handoff);
uint8_t kfx_frame_handoff_submit(const struct FrameHandoff *handoff, int32_t slot);
/** Block for a frame slot, or return -1 after stop. */
int32_t kfx_frame_handoff_take(const struct FrameHandoff *handoff);
void kfx_frame_handoff_finish(const struct FrameHandoff *handoff);
void kfx_frame_handoff_stop(const struct FrameHandoff *handoff);

#ifdef __cplusplus
}
#endif

#endif
