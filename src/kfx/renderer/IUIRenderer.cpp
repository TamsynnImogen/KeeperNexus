/******************************************************************************/
// Dungeon Keeper - Renderer Abstraction Layer
/******************************************************************************/
/** @file IUIRenderer.cpp
 *     Software draw path for the shared UI submission API, plus the IR
 *     bind machinery a deferring backend (GL) needs.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "kfx/renderer/IUIRenderer.h"
#include "kfx/renderer/ir/UICommands.h"
#include "kfx/renderer/RendererManager.h"
#include "kfx/renderer/software/SwDrawTarget.h"
#include "kfx/ui/hd_ui.h"
#include "bflib_vidraw.h"   // the raster primitives
#include "bflib_sprite.h"   // TbSprite, num_sprites, get_sprite
#include "bflib_video.h"    // Lb_SPRITE_* draw flags
#include "gui_draw.h"       // draw_slab64k_background_immediate
#include <algorithm>        // std::fill, std::copy (AcquireMinimapBuffer)
#include <functional>       // std::less (ForgetSprites)
#include "post_inc.h"

/******************************************************************************/

namespace {

// Caption flags can remain set between sprites. The indexed sprite blitter ignores them.
constexpr TbDrawFlagsMask kTextDrawFlags = Lb_TEXT_HALIGN_LEFT | Lb_TEXT_HALIGN_RIGHT |
    Lb_TEXT_HALIGN_CENTER | Lb_TEXT_HALIGN_JUSTIFY | Lb_TEXT_ONE_COLOR |
    Lb_TEXT_UNDERLINE | Lb_TEXT_UNDERLNSHADOW | Lb_TEXT_REMAP;

/** Applies a submitted draw state for the duration of one draw. */
class ScopedDrawState {
public:
    explicit ScopedDrawState(TbDrawFlagsMask flags)
        : m_flags(RendererGetDrawFlags())
    {
        RendererSetDrawFlags((unsigned short)flags);
    }
    ~ScopedDrawState() { RendererSetDrawFlags(m_flags); }
private:
    unsigned short m_flags;
};

bool draw_hd_scaled(int32_t x, int32_t y, const TbSprite *sprite, int32_t w, int32_t h, const unsigned char *remap)
{
    if (w <= 0 || h <= 0 || (w <= sprite->SWidth && h <= sprite->SHeight))
        return false;
    const unsigned char *source = get_hd_sprite_pixels(sprite);
    auto *destination = SwTargetGraphicsWindowPtr();
    if (!source || !destination)
        return false;

    const int src_w = sprite->SWidth * kHdUiSpriteScale;
    const int src_h = sprite->SHeight * kHdUiSpriteScale;
    const int32_t pitch = SwTargetScanline();
    const int32_t left = std::max<int32_t>(0, x);
    const int32_t top = std::max<int32_t>(0, y);
    const int32_t right = std::min<int32_t>(x + w, SwTargetWindowWidth());
    const int32_t bottom = std::min<int32_t>(y + h, SwTargetWindowHeight());
    for (int32_t row = top; row < bottom; ++row)
    {
        const auto *src = source + ((row - y) * src_h / h) * src_w;
        auto *dst = destination + row * pitch;
        for (int32_t col = left; col < right; ++col)
        {
            const unsigned char pixel = src[(col - x) * src_w / w];
            if (pixel != 0)
                dst[col] = remap ? remap[pixel] : pixel;
        }
    }
    return true;
}

} // namespace

/******************************************************************************/
// Sprite handle registry

void IUIRenderer::RegisterSpriteHandle(SpriteHandle h, const struct TbSprite* spr)
{
    std::lock_guard<std::mutex> guard(m_handle_mutex);
    m_handle_to_sprite[h] = spr;
    m_sprite_to_handle[spr] = h;
}

SpriteHandle IUIRenderer::ResolveSprite(const struct TbSprite* spr)
{
    if (!spr) return kInvalidSpriteHandle;
    std::lock_guard<std::mutex> guard(m_handle_mutex);
    auto it = m_sprite_to_handle.find(spr);
    if (it != m_sprite_to_handle.end())
        return it->second;
    SpriteHandle h = m_next_handle++;
    m_handle_to_sprite[h] = spr;
    m_sprite_to_handle[spr] = h;
    return h;
}

int32_t IUIRenderer::ForgetSprites(const struct TbSprite* first, size_t count)
{
    if (first == nullptr || count == 0)
        return 0;
    const std::less<const struct TbSprite*> before;
    const struct TbSprite* const end = first + count;
    std::lock_guard<std::mutex> guard(m_handle_mutex);
    int32_t dropped = 0;
    for (auto it = m_sprite_to_handle.begin(); it != m_sprite_to_handle.end(); )
    {
        if (!before(it->first, first) && before(it->first, end))
        {
            m_handle_to_sprite.erase(it->second);
            it = m_sprite_to_handle.erase(it);
            ++dropped;
        }
        else
        {
            ++it;
        }
    }
    return dropped;
}

void IUIRenderer::RegisterSpriteSheet(const struct TbSpriteSheet* sheet)
{
    if (!sheet) return;
    const int32_t n = (int32_t)num_sprites(sheet);
    for (int32_t i = 0; i < n; ++i)
        ResolveSprite(get_sprite(sheet, i));
}

/******************************************************************************/
// Submission

TbResult IUIRenderer::SubmitRawSprite(int32_t x, int32_t y, const struct TbSprite* spr,
                                      KfxDrawState state)
{
    if (!spr) return Lb_FAIL;
    if (m_ui_write_cmds) {
        IRUISpriteCmd cmd;
        cmd.layer = ComputeCurrentLayer();
        ApplyGraphicsWindow(x, y, cmd.clip);
        cmd.x = x; cmd.y = y;
        cmd.sprite = ResolveSprite(spr);
        cmd.draw_flags = state.flags;
        cmd.ndc_z = ComputeCurrentNdcZ();
        cmd.seq = m_ui_write_cmds->NextSeq();
        m_ui_write_cmds->sprites.Append(cmd);
        return Lb_SUCCESS;
    }
    ScopedDrawState guard(state.flags);
    return LbSpriteDrawImmediate(x, y, spr);
}

TbResult IUIRenderer::SubmitRawSpriteOneColour(int32_t x, int32_t y, const struct TbSprite* spr,
                                               unsigned char colour, KfxDrawState state)
{
    if (!spr) return Lb_FAIL;
    if (m_ui_write_cmds) {
        IRUISpriteOneColourCmd cmd;
        cmd.layer = ComputeCurrentLayer();
        ApplyGraphicsWindow(x, y, cmd.clip);
        cmd.x = x; cmd.y = y;
        cmd.sprite = ResolveSprite(spr);
        cmd.colour = colour;
        cmd.draw_flags = state.flags;
        cmd.ndc_z = ComputeCurrentNdcZ();
        cmd.seq = m_ui_write_cmds->NextSeq();
        m_ui_write_cmds->sprites_one_colour.Append(cmd);
        return Lb_SUCCESS;
    }
    ScopedDrawState guard(state.flags);
    return LbSpriteDrawOneColourImmediate(x, y, spr, colour);
}

TbResult IUIRenderer::SubmitRawSpriteScaled(int32_t x, int32_t y, const struct TbSprite* spr,
                                            int32_t w, int32_t h, KfxDrawState state)
{
    if (!spr) return Lb_FAIL;
    if (m_ui_write_cmds) {
        IRUISpriteScaledCmd cmd;
        cmd.layer = ComputeCurrentLayer();
        ApplyGraphicsWindow(x, y, cmd.clip);
        cmd.x = x; cmd.y = y; cmd.w = w; cmd.h = h;
        cmd.sprite = ResolveSprite(spr);
        cmd.draw_flags = state.flags;
        cmd.ndc_z = ComputeCurrentNdcZ();
        cmd.seq = m_ui_write_cmds->NextSeq();
        m_ui_write_cmds->sprites_scaled.Append(cmd);
        return Lb_SUCCESS;
    }
    ScopedDrawState guard(state.flags);
    if ((state.flags & ~kTextDrawFlags) == 0 && draw_hd_scaled(x, y, spr, w, h, nullptr))
        return Lb_SUCCESS;
    return LbSpriteDrawScaledImmediate(x, y, spr, w, h);
}

TbResult IUIRenderer::SubmitRawSpriteScaledOneColour(int32_t x, int32_t y, const struct TbSprite* spr,
                                                     int32_t w, int32_t h, unsigned char colour,
                                                     KfxDrawState state)
{
    if (!spr) return Lb_FAIL;
    if (m_ui_write_cmds) {
        IRUISpriteScaledOneColourCmd cmd;
        cmd.layer = ComputeCurrentLayer();
        ApplyGraphicsWindow(x, y, cmd.clip);
        cmd.x = x; cmd.y = y; cmd.w = w; cmd.h = h;
        cmd.sprite = ResolveSprite(spr);
        cmd.colour = colour;
        cmd.draw_flags = state.flags;
        cmd.ndc_z = ComputeCurrentNdcZ();
        cmd.seq = m_ui_write_cmds->NextSeq();
        m_ui_write_cmds->sprites_scaled_one_colour.Append(cmd);
        return Lb_SUCCESS;
    }
    ScopedDrawState guard(state.flags);
    return LbSpriteDrawScaledOneColourImmediate(x, y, spr, w, h, colour);
}

int IUIRenderer::SubmitRawSpriteScaledRemap(int32_t x, int32_t y, const struct TbSprite* spr,
                                            int32_t w, int32_t h, const unsigned char* cmap,
                                            KfxDrawState state)
{
    if (!spr || !cmap) return Lb_FAIL;
    if (m_ui_write_cmds) {
        IRUISpriteScaledRemapCmd cmd;
        cmd.layer = ComputeCurrentLayer();
        ApplyGraphicsWindow(x, y, cmd.clip);
        cmd.x = x; cmd.y = y; cmd.w = w; cmd.h = h;
        cmd.sprite = ResolveSprite(spr);
        cmd.cmap = cmap;
        cmd.draw_flags = state.flags;
        cmd.ndc_z = ComputeCurrentNdcZ();
        cmd.seq = m_ui_write_cmds->NextSeq();
        m_ui_write_cmds->sprites_scaled_remap.Append(cmd);
        return Lb_SUCCESS;
    }
    ScopedDrawState guard(state.flags);
    if ((state.flags & ~kTextDrawFlags) == 0 && draw_hd_scaled(x, y, spr, w, h, cmap))
        return Lb_SUCCESS;
    return LbSpriteDrawScaledRemapImmediate(x, y, spr, w, h, cmap);
}

void IUIRenderer::SubmitSolidBox(int32_t x, int32_t y, int32_t w, int32_t h,
                                 uint8_t colour_idx, KfxDrawState state, uint32_t rgb)
{
    if (w <= 0 || h <= 0) return;
    if (m_ui_write_cmds) {
        IRUISolidBoxCmd cmd;
        cmd.layer = ComputeCurrentLayer();
        ApplyGraphicsWindow(x, y, cmd.clip);
        cmd.x = x; cmd.y = y; cmd.w = w; cmd.h = h;
        cmd.colour = colour_idx;
        cmd.rgb = rgb;
        cmd.draw_flags = state.flags;
        cmd.ndc_z = ComputeCurrentNdcZ();
        cmd.seq = m_ui_write_cmds->NextSeq();
        m_ui_write_cmds->solid_boxes.Append(cmd);
        return;
    }
    if (rgb != UINT32_MAX)
    {
        const unsigned char* palette = RendererGetActivePalette();
        if (palette != nullptr)
            colour_idx = LbPaletteFindColour(palette, (rgb >> 18) & 63, (rgb >> 10) & 63, (rgb >> 2) & 63);
    }
    // LbDrawBox reads the outline flag itself, so the whole state just goes ambient.
    ScopedDrawState guard(state.flags);
    LbDrawBoxImmediate(x, y, (unsigned long)w, (unsigned long)h, colour_idx);
}

void IUIRenderer::SubmitSlabBackground(int32_t x, int32_t y, int32_t w, int32_t h)
{
    if (m_ui_write_cmds) {
        IRUISlabBackgroundCmd cmd;
        cmd.layer = ComputeCurrentLayer();
        ApplyWindowOffset(cmd.layer, x, y);
        cmd.x = x; cmd.y = y; cmd.w = w; cmd.h = h;
        cmd.ndc_z = ComputeCurrentNdcZ();
        cmd.seq = m_ui_write_cmds->NextSeq();
        m_ui_write_cmds->slab_backgrounds.Append(cmd);
        return;
    }
    draw_slab64k_background_immediate(x, y, w, h);
}

uint8_t* IUIRenderer::AcquireMinimapBuffer(int screen_x, int screen_y, int size)
{
    if (size <= 0) return nullptr;
    const size_t needed = (size_t)size * (size_t)size;
    if (m_minimap_cpu_size != size)
    {
        m_minimap_cpu_buf.assign(needed, 0);
        m_minimap_cpu_size = size;
    }
    if (lbDisplay.WScreen == NULL)
    {
        std::fill(m_minimap_cpu_buf.begin(), m_minimap_cpu_buf.end(), (uint8_t)0);
        return m_minimap_cpu_buf.data();
    }
    // Start from what is already on screen, so pixels the minimap doesn't draw
    // keep the panel art when SubmitMinimap() copies the buffer back.
    const int32_t stride = RendererScreenWidth();
    const TbPixel* in_line = &lbDisplay.WScreen[screen_x + stride * screen_y];
    uint8_t* dst_line = m_minimap_cpu_buf.data();
    for (int h = 0; h < size; h++)
    {
        std::copy(in_line, in_line + size, dst_line);
        in_line += stride;
        dst_line += size;
    }
    return m_minimap_cpu_buf.data();
}

void IUIRenderer::SubmitMinimap(int screen_x, int screen_y, int size,
                                const int32_t* shape_start, const int32_t* shape_end)
{
    // CPU default: blit the acquired buffer straight into the framebuffer,
    // masked to the circular shape so panel art outside the minimap circle
    // survives (mirrors what the old direct-WScreen-write code did).
    if (size <= 0 || (int)m_minimap_cpu_buf.size() < size * size || lbDisplay.WScreen == NULL)
        return;
    const long stride = RendererScreenWidth();
    TbPixel* out_line = &lbDisplay.WScreen[screen_x + stride * screen_y];
    const uint8_t* src_line = m_minimap_cpu_buf.data();
    for (int h = 0; h < size; h++)
    {
        int w0 = shape_start ? shape_start[h] : 0;
        int w1 = shape_end   ? shape_end[h]   : size;
        if (w0 < 0) w0 = 0;
        if (w1 > size) w1 = size;
        for (int w = w0; w < w1; w++)
            out_line[w] = (TbPixel)src_line[w];
        out_line += stride;
        src_line += size;
    }
}

void IUIRenderer::BeginZoomBoxOverlay(int32_t x, int32_t y, int32_t w, int32_t h)
{
    LbScreenSetGraphicsWindow(x, y, w, h);
    m_zoom_box_x = x;
    m_zoom_box_y = y;
    m_zoom_box_active = true;
    SetTopOverlay();
}

void IUIRenderer::EndZoomBoxOverlay(int32_t x, int32_t y, int32_t w, int32_t h)
{
    (void)x; (void)y; (void)w; (void)h;
    m_zoom_box_active = false;
    ClearTopOverlay();
    LbScreenSetGraphicsWindow(0, 0, RendererScreenWidth(), RendererScreenHeight());
}

/******************************************************************************/
// Frame wiring

void IUIRenderer::SetUICommandBuffers(UICommandBuffers* cmds)
{
    m_ui_write_cmds = cmds;
}

void IUIRenderer::SetGameViewport(int32_t x, int32_t y, int32_t w, int32_t h)
{
    m_game_vp_x = x; m_game_vp_y = y; m_game_vp_w = w; m_game_vp_h = h;
    m_game_vp_set = true;
    if (m_ui_write_cmds) m_ui_write_cmds->game_vp = { x, y, w, h, true };
}

/******************************************************************************/
