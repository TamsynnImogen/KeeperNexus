#include "pre_inc.h"
#include "bflib_sprite.h"
#include "bflib_filelst.h"
#include "bflib_dernc.h"
#include "globals.h"        // SYNCLOG
#include "kfx/renderer/RendererBridge_UI.h" // RendererForgetSprites
#include "kfx/ui/hd_ui.h"
#include <vector>
#include <memory>
#include <unordered_map>
#include <algorithm>
#include <array>
#include <string>
#include <zlib.h>
#include "post_inc.h"

struct NexusFont {
    std::vector<unsigned char> data;
    std::vector<uint32_t> codepoints;
    std::vector<TbSprite> glyphs;
};

struct TbSpriteSheet {
    std::vector<TbSprite> sprites; // needs to be contiguous to avoid crashing some code
    std::vector<std::vector<unsigned char>> data;
    std::vector<unsigned char> hd_data;
    std::unique_ptr<NexusFont> font;
};

namespace {

// The sheet owns the pixels. Lookups and updates happen on the game thread.
std::unordered_map<const TbSprite *, const unsigned char *> hd_sprite_pixels;

#pragma pack(1)
#ifdef SPRITE_FORMAT_V2
    struct sprite_entry {
        uint32_t offset;
        uint16_t width;
        uint16_t height;
    };
#else
    struct sprite_entry {
        uint32_t offset;
        uint8_t width;
        uint8_t height;
    };
#endif
#pragma pack(0)

using offset_list = std::vector<std::pair<uint32_t, size_t>>;

bool load_index_file(TbSpriteSheet & sheet, offset_list & offsets, const char * filename)
{
    const auto fname = modify_data_load_filename_function(filename);
    const size_t index_size = LbFileLengthRnc(fname);
    if (index_size <= 0) return false;
    const size_t num_sprites = index_size / sizeof(sprite_entry);
    if (num_sprites == 0) return false;
    std::vector<sprite_entry> entries(num_sprites);
    if (LbFileLoadAt(fname, entries.data()) != index_size) return false;
    sheet.sprites.reserve(num_sprites);
    sheet.data.resize(num_sprites);
    offsets.reserve(num_sprites + 1);
    for (size_t i = 0; i < num_sprites; ++i) {
        const auto & entry = entries[i];
        sheet.sprites.emplace_back(TbSprite{nullptr, entry.width, entry.height});
        offsets.emplace_back(entry.offset, i);
    }
    return true;
}

bool load_data_file(TbSpriteSheet & sheet, offset_list & offsets, const char * filename)
{
    const auto num_sprites = sheet.sprites.size();
    const auto fname = modify_data_load_filename_function(filename);
    const size_t data_size = LbFileLengthRnc(fname);
    if (data_size <= 0) return false;
    // figure out the size of each sprite by sorting offsets
    offsets.emplace_back(data_size, num_sprites);
    std::sort(offsets.begin(), offsets.end(), [] (const auto & a, const auto & b) -> auto {
        return a.first < b.first;
    });
    std::vector<unsigned char> buffer(data_size);
    if (LbFileLoadAt(fname, buffer.data()) != data_size) return false;
    // populate sprite data
    for (size_t i = 0; i < num_sprites; ++i) {
        const auto first = buffer.begin() + offsets[i].first;
        const auto last = buffer.begin() + offsets[i + 1].first;
        const auto sprite_idx = offsets[i].second;
        auto & sprite = sheet.sprites[sprite_idx];
        auto & data = sheet.data[sprite_idx];
        data = std::move(std::vector<unsigned char>(first, last));
        sprite.Data = data.data();
    }
    return true;
}

const char *sheet_filename(const char *path)
{
    const char *name = path;
    for (const char *p = path; *p; ++p)
        if (*p == '/' || *p == '\\')
            name = p + 1;
    return name;
}

using HdSpriteMatches = std::vector<std::pair<const TbSprite *, size_t>>;

void register_hd_sprites(const std::vector<unsigned char>& data, const HdSpriteMatches& matches)
{
    try {
        for (const auto& [sprite, offset] : matches)
            hd_sprite_pixels.emplace(sprite, data.data() + offset);
    } catch (...) {
        for (const auto& match : matches)
            hd_sprite_pixels.erase(match.first);
        throw;
    }
}

constexpr int creature_icon_base = 2000; // Above the normal GUI and custom-icon slots.
constexpr int creature_icon_sizes[] = {20, 20, 36}; // Hand, unavailable hand, and query portrait.

struct CreatureIconSheet {
    std::vector<std::string> codes;
    TbSpriteSheet sheet;
};

std::vector<unsigned char> encode_small_icon(const unsigned char *pixels, int size)
{
    std::vector<unsigned char> encoded;
    const int stride = size * kHdUiSpriteScale;
    constexpr int centre = kHdUiSpriteScale / 2;
    for (int y = 0; y < size; ++y)
    {
        const auto *row = pixels + (y * kHdUiSpriteScale + centre) * stride + centre;
        for (int x = 0; x < size;)
        {
            const bool visible = row[x * kHdUiSpriteScale] != 0;
            int end = x + 1;
            while (end < size && (row[end * kHdUiSpriteScale] != 0) == visible)
                ++end;
            encoded.push_back(static_cast<unsigned char>(visible ? end - x : x - end));
            if (visible)
                for (int i = x; i < end; ++i)
                    encoded.push_back(row[i * kHdUiSpriteScale]);
            x = end;
        }
        encoded.push_back(0);
    }
    return encoded;
}

std::unique_ptr<CreatureIconSheet> load_creature_icons()
{
    constexpr size_t header_size = 8, code_size = 64;
    auto data = read_hd_ui_entry("icons.bin", NEXUS_CREATURE_ICON_ARCHIVE);
    if (data.size() < header_size || std::memcmp(data.data(), "NCI1", 4) != 0)
        return nullptr;

    const size_t count = read_hd_ui_u32(data.data() + 4);
    size_t pixels_per_creature = 0;
    for (int size : creature_icon_sizes)
        pixels_per_creature += size * size * kHdUiSpriteScale * kHdUiSpriteScale;
    if (count == 0 || count > 256 || data.size() != header_size + count * (code_size + pixels_per_creature))
        return nullptr;

    auto icons = std::make_unique<CreatureIconSheet>();
    auto& sheet = icons->sheet;
    icons->codes.reserve(count);
    sheet.sprites.reserve(count * std::size(creature_icon_sizes));
    sheet.data.reserve(count * std::size(creature_icon_sizes));
    HdSpriteMatches matches;
    size_t offset = header_size + count * code_size;
    for (size_t i = 0; i < count; ++i)
    {
        const char *code = reinterpret_cast<const char *>(data.data() + header_size + i * code_size);
        const auto *end = static_cast<const char *>(std::memchr(code, '\0', code_size));
        if (!end || code == end || (!icons->codes.empty() && icons->codes.back().compare(code) >= 0))
            return nullptr;
        icons->codes.emplace_back(code, end);
        for (int size : creature_icon_sizes)
        {
            sheet.data.push_back(encode_small_icon(data.data() + offset, size));
            sheet.sprites.push_back({sheet.data.back().data(), static_cast<unsigned char>(size), static_cast<unsigned char>(size)});
            matches.emplace_back(&sheet.sprites.back(), offset);
            offset += size * size * kHdUiSpriteScale * kHdUiSpriteScale;
        }
    }
    register_hd_sprites(data, matches);
    sheet.hd_data = std::move(data);
    return icons;
}

const CreatureIconSheet *creature_icons()
{
    static const auto icons = [] {
        try {
            return load_creature_icons();
        } catch (const std::exception& error) {
            WARNLOG("Could not load Nexus creature icons: %s", error.what());
            return std::unique_ptr<CreatureIconSheet>{};
        }
    }();
    return icons.get();
}

void load_hd_sprites(TbSpriteSheet& sheet, const char *filename)
{
    constexpr size_t header_size = 8;
    constexpr size_t record_size = 12;
    auto data = read_hd_ui_entry(sheet_filename(filename));
    const size_t table_end = header_size + sheet.sprites.size() * record_size;
    if (data.size() < table_end || std::memcmp(data.data(), "NHS1", 4) != 0 ||
        read_hd_ui_u32(data.data() + 4) != sheet.sprites.size())
        return;

    HdSpriteMatches matches;
    for (size_t i = 0; i < sheet.sprites.size(); ++i)
    {
        const auto& spr = sheet.sprites[i];
        const auto& legacy = sheet.data[i];
        const auto *record = data.data() + header_size + i * record_size;
        const size_t offset = read_hd_ui_u32(record);
        const size_t size = (size_t)spr.SWidth * spr.SHeight * kHdUiSpriteScale * kHdUiSpriteScale;
        const uint32_t dimensions = (uint32_t)spr.SWidth | ((uint32_t)spr.SHeight << 16);
        if (offset >= table_end && offset <= data.size() && size > 0 && size <= data.size() - offset &&
            !legacy.empty() && read_hd_ui_u32(record + 4) == dimensions &&
            read_hd_ui_u32(record + 8) == (uint32_t)crc32(0, legacy.data(), (uInt)legacy.size()))
            matches.emplace_back(&spr, offset);
    }
    if (matches.empty())
        return;

    register_hd_sprites(data, matches);
    sheet.hd_data = std::move(data);
}

bool valid_glyph_runs(const unsigned char *data, size_t size, unsigned width, unsigned height)
{
    size_t offset = 0;
    for (unsigned y = 0; y < height; ++y)
    {
        unsigned x = 0;
        while (offset < size && data[offset] != 0)
        {
            const int run = (int8_t)data[offset++];
            x += std::abs(run);
            if (x > width || (run > 0 && (size_t)run > size - offset))
                return false;
            if (run > 0)
                offset += run;
        }
        if (offset == size || x != width)
            return false;
        ++offset;
    }
    return offset == size;
}

std::unique_ptr<NexusFont> load_font_override(const char *name)
{
    constexpr size_t header_size = 8;
    constexpr size_t record_size = 16;
    auto data = read_hd_ui_entry(name, NEXUS_FONT_ARCHIVE);
    if (data.size() < header_size || std::memcmp(data.data(), "NPF1", 4) != 0)
        return nullptr;
    const uint32_t count = read_hd_ui_u32(data.data() + 4);
    if (count < 95 || count > 2048 || count > (data.size() - header_size) / record_size)
        return nullptr;

    const size_t table_end = header_size + count * record_size;
    auto font = std::make_unique<NexusFont>();
    font->data = std::move(data);
    font->glyphs.reserve(count);
    font->codepoints.reserve(count);
    HdSpriteMatches matches;
    matches.reserve(count);
    for (uint32_t i = 0; i < count; ++i)
    {
        const auto *record = font->data.data() + header_size + i * record_size;
        const uint32_t code = read_hd_ui_u32(record);
        const uint32_t dimensions = read_hd_ui_u32(record + 4);
        const uint32_t width = dimensions & 0xffff;
        const uint32_t height = dimensions >> 16;
        const size_t offset = read_hd_ui_u32(record + 8);
        const size_t runs = read_hd_ui_u32(record + 12);
        if (code < 32 || code > 0x10ffff || (i != 0 && code <= font->codepoints.back()) ||
            width == 0 || width > 120 || height == 0 || height > 120 ||
            (i != 0 && height != font->glyphs.front().SHeight) ||
            offset < table_end || offset > font->data.size() || runs > font->data.size() - offset)
            return nullptr;
        const size_t hd_size = (size_t)width * height * kHdUiSpriteScale * kHdUiSpriteScale;
        if (hd_size > font->data.size() - offset - runs ||
            !valid_glyph_runs(font->data.data() + offset, runs, width, height))
            return nullptr;
        font->codepoints.push_back(code);
        font->glyphs.push_back({font->data.data() + offset, (unsigned char)width, (unsigned char)height});
        matches.emplace_back(&font->glyphs.back(), offset + runs);
    }
    if (font->codepoints.front() != 32 || font->codepoints[94] != 126)
        return nullptr;
    register_hd_sprites(font->data, matches);
    return font;
}

void forget_sprites(const std::vector<TbSprite>& sprites, bool hd)
{
    if (sprites.empty())
        return;
    int32_t forgotten = RendererForgetSprites(sprites.data(), (long)sprites.size());
    if (forgotten > 0) {
        SYNCDBG(7,"forgot %d cached UI sprite handle(s) before freeing a sprite sheet", (int)forgotten);
    }
    if (hd) {
        for (const auto& sprite : sprites)
            hd_sprite_pixels.erase(&sprite);
    }
}

} // local

extern "C" TbSpriteSheet * create_spritesheet()
{
    try {
        return new TbSpriteSheet();
    } catch (const std::exception & e) {
        ERRORLOG("Failed to create sprite sheet: %s", e.what());
    }
    return nullptr;
}

extern "C" TbSpriteSheet * load_spritesheet(const char * data_fname, const char * index_fname)
{
    try {
        auto sheet = std::make_unique<TbSpriteSheet>();
        offset_list offsets;
        if (!load_index_file(*sheet, offsets, index_fname)) return nullptr;
        if (!load_data_file(*sheet, offsets, data_fname)) return nullptr;
        try {
            load_hd_sprites(*sheet, data_fname);
        } catch (const std::exception & e) {
            WARNLOG("Could not load HD sprites for %s: %s", data_fname, e.what());
        }
        return sheet.release();
    } catch (const std::exception & e) {
        ERRORLOG("Failed to load sprite sheet from %s %s: %s", data_fname, index_fname, e.what());
    }
    return nullptr;
}

extern "C" void free_spritesheet(TbSpriteSheet ** sheet)
{
    if (sheet && *sheet) {
        forget_sprites((*sheet)->sprites, !(*sheet)->hd_data.empty());
        if ((*sheet)->font)
            forget_sprites((*sheet)->font->glyphs, true);
    }
    if (sheet) {
        delete *sheet;
        *sheet = NULL;
    }
}

extern "C" TbSpriteSheet *load_font(const char *data_fname, const char *index_fname)
{
    TbSpriteSheet *sheet = load_spritesheet(data_fname, index_fname);
    try {
        if (sheet)
            sheet->font = load_font_override(sheet_filename(data_fname));
    } catch (const std::exception& error) {
        WARNLOG("Could not load Nexus font for %s: %s", data_fname, error.what());
    }
    return sheet;
}

extern "C" TbSpriteSheet *load_nexus_font(const char *name)
{
    try {
        auto sheet = std::make_unique<TbSpriteSheet>();
        sheet->font = load_font_override(name);
        if (sheet->font)
            return sheet.release();
    } catch (const std::exception& error) {
        WARNLOG("Could not load Nexus font for %s: %s", name, error.what());
    }
    return nullptr;
}

extern "C" const TbSprite *get_nexus_font_glyph(const TbSpriteSheet *sheet, uint32_t codepoint)
{
    if (!sheet || !sheet->font)
        return nullptr;
    const auto& font = *sheet->font;
    const auto found = std::lower_bound(font.codepoints.begin(), font.codepoints.end(), codepoint);
    if (found == font.codepoints.end() || *found != codepoint)
        return nullptr;
    return &font.glyphs[found - font.codepoints.begin()];
}

const unsigned char *get_hd_sprite_pixels(const TbSprite *sprite)
{
    const auto entry = hd_sprite_pixels.find(sprite);
    return entry == hd_sprite_pixels.end() ? nullptr : entry->second;
}

extern "C" int get_nexus_creature_icon_id(const char *code, TbBool portrait)
{
    const auto *icons = creature_icons();
    if (!icons)
        return 0;
    const auto match = std::lower_bound(icons->codes.begin(), icons->codes.end(), code);
    if (match == icons->codes.end() || *match != code)
        return 0;
    return creature_icon_base + (match - icons->codes.begin()) * std::size(creature_icon_sizes) + (portrait ? 2 : 0);
}

extern "C" const TbSprite *get_nexus_creature_icon_sprite(long id)
{
    if (id < creature_icon_base)
        return nullptr;
    const auto *icons = creature_icons();
    return icons ? get_sprite(&icons->sheet, id - creature_icon_base) : nullptr;
}

extern "C" const TbSprite * get_sprite(const TbSpriteSheet * sheet, const long index)
{
    if (!sheet) {
        return NULL;
    } else if (index >= sheet->sprites.size()) {
        return NULL;
    }
    return &sheet->sprites[index];
}

#ifdef SPRITE_FORMAT_V2
extern "C" TbBool add_sprite(TbSpriteSheet * sheet, unsigned short width, unsigned short height, int size, const void * data)
#else
extern "C" TbBool add_sprite(TbSpriteSheet * sheet, unsigned char width, unsigned char height, int size, const void * data)
#endif
{
    try {
        sheet->data.emplace_back(std::vector<unsigned char >(static_cast<const unsigned char *>(data), static_cast<const unsigned char *>(data) + size));
        const TbSprite * old_first = sheet->sprites.data();
        const size_t old_count = sheet->sprites.size();
        try {
            sheet->sprites.emplace_back(TbSprite{sheet->data.back().data(), width, height});
        } catch (...) {
            sheet->data.pop_back();
            throw;
        }
        if (old_count > 0 && sheet->sprites.data() != old_first) {
            // The sprites moved; their old addresses may be reused.
            RendererForgetSprites(old_first, (long)old_count);
        }
        return true;
    } catch (const std::exception & e) {
        ERRORLOG("Failed to add sprite: %s", e.what());
    }
    return false;
}

extern "C" long num_sprites(const TbSpriteSheet * sheet)
{
    if (!sheet) {
        return 0;
    }
    return sheet->sprites.size();
}
