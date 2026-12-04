#ifndef KFX_UI_HD_UI_H
#define KFX_UI_HD_UI_H

#include "bflib_basics.h"

#define NEXUS_HD_UI_ARCHIVE "nexus-hd-ui.zip"
#define NEXUS_FONT_ARCHIVE "nexus-font.zip"
#define NEXUS_CREATURE_ICON_ARCHIVE "nexus-creature-icons.zip"

struct TbSprite;
struct HdScreenImage;
struct RendererPresentImageDesc;

#ifdef __cplusplus
#include <cstring>
#include <vector>

constexpr int kHdUiSpriteScale = 4;

// Each entry is independent so a missing or incompatible asset can use the stock artwork.
std::vector<unsigned char> read_hd_ui_entry(const char *name, const char *archive = NEXUS_HD_UI_ARCHIVE);
const unsigned char *get_hd_sprite_pixels(const TbSprite *sprite);

inline uint32_t read_hd_ui_u32(const unsigned char *bytes)
{
    uint32_t value;
    std::memcpy(&value, bytes, sizeof(value));
    return u32le(value);
}

extern "C" {
#endif

void load_hd_frontend_background(const unsigned char *original);

struct HdScreenImage *load_hd_screen(const unsigned char *original, int32_t original_size, const unsigned char *palette);
void free_hd_screen(struct HdScreenImage **screen);
void apply_hd_screen(const struct HdScreenImage *screen, struct RendererPresentImageDesc *desc);

int find_hd_movie(const char *original, char *replacement, size_t path_size, int *original_width, int *original_height);
const unsigned char *get_hd_frontend_background(int *width, int *height);
const unsigned char *get_hd_frontend_background_rgba(int width, int height);

int get_nexus_creature_icon_id(const char *code, TbBool portrait);
const struct TbSprite *get_nexus_creature_icon_sprite(long id);

#ifdef __cplusplus
}
#endif

#endif
