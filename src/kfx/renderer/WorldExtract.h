// SPDX-License-Identifier: GPL-2.0-or-later
#pragma once
#include <cstddef>
#include <cstdint>

// Plain, naturally aligned data only. Never pass a packed PolyPoint or any
// pointer to game state through the render-thread handoff.
struct KfxCorner {
    long x, y, u, v, shade;
    int32_t camera, world[3], depth16;
};
enum class KfxUvMode : int32_t { Indexed, Plain, RepeatU, Surface, Rock };
struct KfxTriangle {
    KfxCorner corners[3];
    int32_t width, height, last_bucket, variation, tile, layer, attributes;
    KfxUvMode uv;
    int32_t column, row, period_u, period_v;
};

struct KfxWorldPass;
struct WorldVertex;
struct KfxRenderInput {
    const KfxTriangle* triangles;
    size_t triangle_count;
    const void* commands; // GLWorldViewRenderer::DrawCmd
    size_t command_count;
    const WorldVertex* reference; // optional C++ verification pass
    size_t reference_count;
};

// Synchronous on the current render thread. Upload data is borrowed only
// during the callback. Atlas changes are barriers between ordered draws.
enum class KfxRenderOp : uint32_t { UploadVertices, DrawTriangles, ClearAtlas, AnimateTiles };
using KfxRenderSink = void (*)(void*, KfxRenderOp, const WorldVertex*, int32_t, int32_t);

extern "C" {
KfxWorldPass* kfx_world_new(size_t triangle_size, size_t command_size, size_t vertex_size);
void kfx_world_free(KfxWorldPass* pass);
// Zero on success, negative on invalid input, otherwise first mismatch (one-based).
int32_t kfx_world_render(KfxWorldPass* pass, const KfxRenderInput* input, void* context, KfxRenderSink sink);
}
