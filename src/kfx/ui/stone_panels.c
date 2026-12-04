#include "pre_inc.h"
#include <SDL3/SDL.h>
#include <SDL3_image/SDL_image.h>
#include "bflib_sprfnt.h"
#include "bflib_sprite.h"
#include "bflib_vidraw.h"
#include "bflib_video.h"
#include "config.h"
#include "front_simple.h"
#include "frontend.h"
#include "gui_draw.h"
#include "kfx/renderer/RendererBridge_UI.h"
#include "kfx/renderer/RendererManager.h"
#include "post_inc.h"

// Indexed tiles fit the legacy sprite dimensions and follow the game palette.
enum { StoneTextureTile = 240 };

struct StoneTexture {
    const char *filename;
    struct TbSpriteSheet *sheet;
    int width, height;
    TbBool checked;
};

static struct StoneTexture sidebar = {.filename = "sidebar-background.png"};
static struct StoneTexture dialog = {.filename = "dialog-stone.png"};

static void load_stone_texture(struct StoneTexture *texture)
{
    const char *file = prepare_file_path(FGrp_FxData, texture->filename);
    SDL_Surface *image = IMG_Load(file);
    if (image == NULL)
        return;
    const SDL_Palette *colours = SDL_GetSurfacePalette(image);
    if (image->format != SDL_PIXELFORMAT_INDEX8 || colours == NULL ||
        image->w <= 0 || image->w > 2048 || image->h <= 0 || image->h > 2048)
    {
        WARNLOG("Invalid indexed stone texture: %s", file);
        SDL_DestroySurface(image);
        return;
    }

    TbPixel palette_map[256] = {0};
    for (int i = 0; i < colours->ncolors; ++i)
    {
        const SDL_Color colour = colours->colors[i];
        const TbPixel index = LbPaletteFindColour(engine_palette, colour.r >> 2, colour.g >> 2, colour.b >> 2);
        palette_map[i] = max(1, index);
    }

    texture->width = image->w;
    texture->height = image->h;
    texture->sheet = create_spritesheet();
    unsigned char runs[StoneTextureTile * (StoneTextureTile + 3)];
    for (int y = 0; y < image->h && texture->sheet != NULL; y += StoneTextureTile)
    {
        const int height = min(StoneTextureTile, image->h - y);
        for (int x = 0; x < image->w && texture->sheet != NULL; x += StoneTextureTile)
        {
            const int width = min(StoneTextureTile, image->w - x);
            int length = 0;
            for (int row = 0; row < height; ++row)
            {
                const unsigned char *source = (const unsigned char *)image->pixels + (y + row) * image->pitch + x;
                for (int col = 0; col < width;)
                {
                    const int count = min(127, width - col);
                    runs[length++] = count;
                    for (int end = col + count; col < end; ++col)
                        runs[length++] = palette_map[source[col]];
                }
                runs[length++] = 0;
            }
            if (!add_sprite(texture->sheet, width, height, length, runs))
                free_spritesheet(&texture->sheet);
        }
    }
    SDL_DestroySurface(image);
}

static void draw_stone_texture(struct StoneTexture *texture, int x, int y, int width, int height)
{
    if (width <= 0 || height <= 0)
        return;
    if (!texture->checked && engine_palette != NULL)
    {
        texture->checked = true;
        load_stone_texture(texture);
    }
    if (texture->sheet == NULL)
        return;

    int index = 0;
    for (int row = 0; row < texture->height; row += StoneTextureTile)
    {
        const int top = row * height / texture->height;
        for (int col = 0; col < texture->width; col += StoneTextureTile)
        {
            const struct TbSprite *sprite = get_sprite(texture->sheet, index++);
            const int left = col * width / texture->width;
            const int right = (col + sprite->SWidth) * width / texture->width;
            const int bottom = (row + sprite->SHeight) * height / texture->height;
            LbSpriteDrawScaled(x + left, y + top, sprite, right - left, bottom - top);
        }
    }
}

void free_stone_backgrounds(void)
{
    free_spritesheet(&sidebar.sheet);
    free_spritesheet(&dialog.sheet);
    sidebar.checked = false;
    dialog.checked = false;
}

void draw_sidebar_background(int x, int y, int width, int height)
{
    draw_stone_texture(&sidebar, x, y, width, height);
}

static void chamfered_box(int x, int y, int width, int height, int cut, uint32_t colour)
{
    cut = min(cut, (min(width, height) - 1) / 2);
    UIRenderer_SubmitSolidBoxRGB(x, y + cut, width, height - 2 * cut, colour);
    for (int row = 0; row < cut; ++row)
    {
        const int inset = cut - row;
        UIRenderer_SubmitSolidBoxRGB(x + inset, y + row, width - 2 * inset, 1, colour);
        UIRenderer_SubmitSolidBoxRGB(x + inset, y + height - 1 - row, width - 2 * inset, 1, colour);
    }
}

void draw_stone_panel(int x, int y, int width, int height, int units_per_px, enum StonePanelStyle style)
{
    if (width <= 0 || height <= 0)
        return;
    const int edge = clamp((units_per_px + 8) / 16, 1, 8);
    const TbBool window = style == StonePanel_Window;
    const TbBool hover = style == StonePanel_Hover;
    const TbBool pressed = style == StonePanel_Pressed;
    const int cut = edge * (window ? 5 : 3);
    const unsigned int flags = RendererGetDrawFlags();
    RendererSetDrawFlags(0);
    chamfered_box(x, y, width, height, cut, 0x23180Eu);
    if (width > 4 * edge && height > 4 * edge)
    {
        const uint32_t rim = hover ? 0xC59A5Fu : pressed ? 0x76502Eu : 0x9E7848u;
        const uint32_t face = style == StonePanel_Tooltip ? 0x21180Fu : 0x302316u;
        chamfered_box(x + edge, y + edge, width - 2 * edge, height - 2 * edge, cut - edge, rim);
        chamfered_box(x + 2 * edge, y + 2 * edge, width - 4 * edge, height - 4 * edge, cut - 2 * edge, face);
        UIRenderer_SubmitSolidBoxRGB(x + cut, y + height - 2 * edge, max(0, width - 2 * cut), edge, 0x594022u);
        if (window)
        {
            const int inset = 3 * edge;
            draw_stone_texture(&dialog, x + inset, y + inset, width - 2 * inset, height - 2 * inset);
        }
    }
    RendererSetDrawFlags(flags);
}

void draw_stone_caption(const char *text, int x, int y, int width, int height, uint32_t colour)
{
    if (text == NULL || *text == '\0' || width <= 0 || height <= 0)
        return;
    const struct TbSpriteSheet *font = lbFontPtr;
    LbTextSetFont(winfont);
    const int line_height = max(1, LbTextLineHeight());
    const int text_width = max(1, LbTextStringWidth(text));
    const int padding = max(1, height / 9);
    const int scale = min(9 * height / line_height, (width - 2 * padding) * 16 / text_width);
    if (scale > 0)
    {
        const unsigned int flags = RendererGetDrawFlags();
        int clip_x, clip_y, clip_w, clip_h, justify_x, justify_y, justify_w;
        LbTextGetClipWindow(&clip_x, &clip_y, &clip_w, &clip_h);
        LbTextGetJustifyWindow(&justify_x, &justify_y, &justify_w);
        LbTextSetWindow(x, y, width, height);
        RendererSetDrawFlags(Lb_TEXT_ONE_COLOR | Lb_TEXT_HALIGN_CENTER);
        RendererTextDrawResizedRGB(0, (height - line_height * scale / 16) / 2, scale, text, colour);
        RendererSetDrawFlags(flags);
        LbTextSetClipWindow(clip_x, clip_y, clip_w, clip_h);
        LbTextSetJustifyWindow(justify_x, justify_y, justify_w);
    }
    LbTextSetFont(font);
}
