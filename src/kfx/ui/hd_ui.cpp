#include "pre_inc.h"
#include "kfx/ui/hd_ui.h"
#include "config.h"
#include "kfx/renderer/RendererManager.h"
#include <algorithm>
#include <SDL3_image/SDL_image.h>
#include <cstdio>
#include <fstream>
#include <string>
#include <memory>
#include <minizip/unzip.h>
#include <zlib.h>
#include "post_inc.h"

std::vector<unsigned char> read_hd_ui_entry(const char *name, const char *filename)
{
    const char *path = prepare_file_path(FGrp_FxData, filename);
    const std::unique_ptr<void, decltype(&unzClose)> archive(unzOpen(path), unzClose);
    if (!archive)
        return {};

    std::vector<unsigned char> data;
    unz_file_info64 info = {};
    if (unzLocateFile(archive.get(), name, 1) == UNZ_OK &&
        unzGetCurrentFileInfo64(archive.get(), &info, nullptr, 0, nullptr, 0, nullptr, 0) == UNZ_OK &&
        info.uncompressed_size > 0 && info.uncompressed_size <= 32 * 1024 * 1024)
    {
        data.resize((size_t)info.uncompressed_size);
        if (unzOpenCurrentFile(archive.get()) != UNZ_OK)
            return {};
        const int read = unzReadCurrentFile(archive.get(), data.data(), (unsigned)data.size());
        const int result = unzCloseCurrentFile(archive.get());
        if (read != (int)data.size() || result != UNZ_OK)
            data.clear();
    }
    return data;
}

namespace {
// This buffer is immutable for the lifetime of the renderer's deferred frames.
const std::vector<unsigned char>& background()
{
    static const auto data = read_hd_ui_entry("front.raw");
    return data;
}

const std::vector<unsigned char>& colour_background()
{
    static const auto data = read_hd_ui_entry("front.rgba");
    return data;
}

bool background_matches = false;
constexpr int kBackgroundHeaderSize = 16;
}

void load_hd_frontend_background(const unsigned char *original)
{
    background_matches = false;
    const auto& data = background();
    if (!original || data.size() < kBackgroundHeaderSize || std::memcmp(data.data(), "NHB1", 4) != 0)
        return;
    const uint32_t w = read_hd_ui_u32(data.data() + 8);
    const uint32_t h = read_hd_ui_u32(data.data() + 12);
    background_matches = w > 640 && w <= 4096 && h > 480 && h <= 3072 && w * 3 == h * 4 &&
        data.size() == kBackgroundHeaderSize + (size_t)w * h &&
        read_hd_ui_u32(data.data() + 4) == (uint32_t)crc32(0, original, 640 * 480);
}

const unsigned char *get_hd_frontend_background(int *width, int *height)
{
    if (!background_matches)
        return nullptr;
    const auto& data = background();
    *width = read_hd_ui_u32(data.data() + 8);
    *height = read_hd_ui_u32(data.data() + 12);
    return data.data() + kBackgroundHeaderSize;
}

const unsigned char *get_hd_frontend_background_rgba(int width, int height)
{
    if (!background_matches)
        return nullptr;
    const auto& data = colour_background();
    if (data.size() != kBackgroundHeaderSize + (size_t)width * height * 4 ||
        std::memcmp(data.data(), "NHB2", 4) != 0 ||
        std::memcmp(data.data() + 4, background().data() + 4, kBackgroundHeaderSize - 4) != 0)
        return nullptr;
    return data.data() + kBackgroundHeaderSize;
}

struct HdScreenImage {
    std::vector<unsigned char> pixels;
    std::vector<unsigned char> coverage;
    uint32_t width, height;
    uint64_t revision;
    unsigned char palette_peak;
};

struct HdScreenImage *load_hd_screen(const unsigned char *original, int32_t original_size, const unsigned char *palette)
{
    if (!original || original_size <= 0 || !palette)
        return nullptr;
    char entry[48];
    std::snprintf(entry, sizeof(entry), "screens/%08x-%08x.dat",
        (unsigned int)crc32(0, original, original_size), (unsigned int)crc32(0, palette, PALETTE_SIZE));
    auto data = read_hd_ui_entry(entry);
    constexpr size_t header_size = 12;
    if (data.size() < header_size || std::memcmp(data.data(), "NHS3", 4) != 0)
        return nullptr;
    const uint32_t width = read_hd_ui_u32(data.data() + 4);
    const uint32_t height = read_hd_ui_u32(data.data() + 8);
    if (width == 0 || width > 4096 || height == 0 || height > 3072)
        return nullptr;
    const size_t num_pixels = (size_t)width * height;
    const size_t png_offset = header_size + num_pixels;
    if (data.size() <= png_offset)
        return nullptr;
    SDL_IOStream *stream = SDL_IOFromConstMem(data.data() + png_offset, data.size() - png_offset);
    if (!stream)
        return nullptr;
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> decoded(IMG_Load_IO(stream, true), SDL_DestroySurface);
    if (!decoded || decoded->w != (int)width || decoded->h != (int)height)
        return nullptr;
    const std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)> rgba(
        SDL_ConvertSurface(decoded.get(), SDL_PIXELFORMAT_RGBA32), SDL_DestroySurface);
    if (!rgba)
        return nullptr;
    data.resize(png_offset + num_pixels * 4);
    for (uint32_t y = 0; y < height; ++y)
        std::memcpy(data.data() + png_offset + (size_t)y * width * 4,
            static_cast<const unsigned char *>(rgba->pixels) + (size_t)y * rgba->pitch, (size_t)width * 4);
    std::vector<unsigned char> coverage;
    if (SDL_ISPIXELFORMAT_ALPHA(decoded->format))
    {
        coverage.resize(num_pixels);
        for (size_t pixel = 0; pixel < num_pixels; ++pixel)
            coverage[pixel] = data[png_offset + pixel * 4 + 3] >= 128 ? 255 : 0;
    }
    static uint64_t next_revision = 0;
    const unsigned char peak = *std::max_element(palette, palette + PALETTE_SIZE);
    return new HdScreenImage{std::move(data), std::move(coverage), width, height, ++next_revision,
        static_cast<unsigned char>(std::min<int>(peak, 63) * 255 / 63)};
}

void free_hd_screen(struct HdScreenImage **screen)
{
    if (*screen)
    {
        RendererWaitIdle();
        delete *screen;
        *screen = nullptr;
    }
}

void apply_hd_screen(const struct HdScreenImage *screen, struct RendererPresentImageDesc *desc)
{
    if (screen == nullptr)
        return;
    desc->src = screen->pixels.data() + 12;
    desc->src_w = desc->src_pitch = (int)screen->width;
    desc->src_h = (int)screen->height;
    desc->rgba_source = desc->src + (size_t)screen->width * screen->height;
    desc->immutable_source = true;
    desc->source_revision = screen->revision;
    desc->rgba_reference_peak = screen->palette_peak;
    if (desc->kind == PRESENT_KIND_TRANSPARENT && !screen->coverage.empty())
        desc->coverage = screen->coverage.data();
}

int find_hd_movie(const char *original, char *replacement, size_t path_size, int *original_width, int *original_height)
{
    const std::string path(original);
    const std::string name = path.substr(path.find_last_of("/\\") + 1);
    if (name.size() < 5 || name.substr(name.size() - 4) != ".smk")
        return false;
    const auto signature = read_hd_ui_entry(("movies/" + name + ".sig").c_str());
    if (signature.size() != 20 || std::memcmp(signature.data(), "NHM1", 4) != 0)
        return false;

    const std::string asset = "nexus-hd-movies/" + name + ".webm";
    prepare_file_path_buf(replacement, path_size, FGrp_FxData, asset.c_str());
    std::ifstream movie(replacement, std::ios::binary);
    std::ifstream source(original, std::ios::binary | std::ios::ate);
    if (!movie || !source || source.tellg() != read_hd_ui_u32(signature.data() + 4))
        return false;
    source.seekg(0);
    unsigned char buffer[32768];
    uLong checksum = crc32(0, nullptr, 0);
    while (source)
    {
        source.read(reinterpret_cast<char *>(buffer), sizeof(buffer));
        checksum = crc32(checksum, buffer, (uInt)source.gcount());
    }
    if (checksum != read_hd_ui_u32(signature.data() + 8))
        return false;
    *original_width = (int)read_hd_ui_u32(signature.data() + 12);
    *original_height = (int)read_hd_ui_u32(signature.data() + 16);
    return *original_width > 0 && *original_height > 0;
}
