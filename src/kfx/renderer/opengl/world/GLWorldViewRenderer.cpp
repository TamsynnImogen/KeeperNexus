/******************************************************************************/
// Dungeon Keeper - Renderer Abstraction Layer
/******************************************************************************/
/** @file GLWorldViewRenderer.cpp
 *     OpenGL world-geometry renderer.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "kfx/renderer/opengl/world/GLWorldViewRenderer.h"
#include "kfx/renderer/opengl/world/KeeperSpriteDecode.h"
#include "kfx/renderer/SpriteScale.h"

#include "kfx/renderer/ITileAtlas.h"
#include "kfx/renderer/opengl/shaders/WorldShaders.h"
#include "kfx/renderer/opengl/shaders/SpriteShaders.h"
#include "kfx/renderer/opengl/shaders/LensShaders.h"
#include "kfx/renderer/opengl/core/GLResourceMapper.h"
#include "kfx/renderer/opengl/core/GLLog.h"
#include "kfx/renderer/opengl/core/GLCaps.h"
#include "kfx/renderer/opengl/atlas/GLTileAtlas.h"
#include "kfx/renderer/RendererThread.h"   // ASSERT_GAME_THREAD/ASSERT_RENDER_THREAD
#include "kfx/renderer/RendererSettings.h" // g_renderer_settings
#include "kfx/renderer/RendererManager.h"  // RendererGetCurrentSpriteOwner/WantsOutline
#include "kfx/profiling/KfxProfiling.h"
// TODO : I really don't like this touching the engine, should really be cleaning this up.
#include "front_simple.h"                   // engine_palette
#include "player_data.h"                    // get_player_color_idx/player_room_colours (outline colour)

#include "engine_buckets.h"   // QKinds enum, BasicQ, BucketKind* structs, buckets[]
#include "engine_render.h"    // BUCKETS_COUNT, orient_to_mapU/V tables
#include "engine_textures.h"  // TEXTURE_BLOCKS_COUNT, TEXTURE_LAND_MARKED_*, block_ptrs[]
#include "creature_graphics.h" // struct KeeperSprite, creature_table[], creature_table_add[]
#include "bflib_render.h"     // struct PolyPoint, render_fade_tables/render_ghost/render_alpha
#include "bflib_vidraw.h"     // vec_window_width/height
#include "bflib_video.h"      // LbPaletteGetReadonly(), pixel_size, Lb_SPRITE_* flags
#include "bflib_basics.h"     // ERRORLOG / SYNCLOG / WARNLOG
#include "bflib_fileio.h"     // LbFileExists
#include "config.h"           // prepare_file_path
#include "config_mods.h"
#include "vidmode.h"          // pixmap, alpha_sprite_table
#include <filesystem>
#include <fstream>
#include "player_data.h"      // get_my_player(), PVM_*
#include "local_camera.h"     // get_local_active_camera() (spinning-key gate)
#include "game_legacy.h"      // game.lish.subtile_lightness (lightmap snapshot in FlipBuffers)

#include <cstring>
#include <cstdlib>
#include <algorithm>
#include <memory>
#include <SDL3/SDL_endian.h>
#include <SDL3_image/SDL_image.h>
#include <SDL3/SDL_timer.h>
#include "post_inc.h"

/******************************************************************************/

GLuint GLWorldViewRenderer::ResolvePaletteTexId() const
{
    const GLTexture* tex = m_resource_mapper ? m_resource_mapper->ResolveTexture(m_palette_tex_handle) : nullptr;
    return tex ? tex->id : 0;
}

GLuint GLWorldViewRenderer::ResolveFadeTexId() const
{
    const GLTexture* tex = m_resource_mapper ? m_resource_mapper->ResolveTexture(m_fade_tex_handle) : nullptr;
    return tex ? tex->id : 0;
}

GLuint GLWorldViewRenderer::ResolveShaderId(GpuResourceHandle handle) const
{
    const GLProgram* prog = m_resource_mapper ? m_resource_mapper->ResolveProgram(handle) : nullptr;
    return prog ? prog->id : 0;
}



/******************************************************************************/

GLWorldViewRenderer::~GLWorldViewRenderer()
{
    free_gl_resources();
}

/******************************************************************************/

bool GLWorldViewRenderer::init_gl_resources()
{
    if (m_initialized)
        return true;

    if (!compile_world_shaders())
    {
        ERRORLOG("GLWorldViewRenderer: compile_world_shaders failed");
        return false;
    }

    // VAO + dynamic VBO for world geometry
    {
        GpuGeometryBufferDesc geom_desc;
        geom_desc.vertex_stride = (uint32_t)sizeof(WorldVertex);
        geom_desc.attribs = {
            // layout(location=0) vec3 a_pos  — x,y,z at byte offset 0
            { 0, 3, GpuVertexAttribType::Float, 0 },
            // layout(location=1) vec2 a_uv   — u,v at byte offset 12 (after x,y,z)
            { 1, 2, GpuVertexAttribType::Float, 3 * (uint32_t)sizeof(float) },
            // layout(location=2) float a_shade — shade at byte offset 20 (after x,y,z,u,v)
            { 2, 1, GpuVertexAttribType::Float, 5 * (uint32_t)sizeof(float) },
            // layout(location=3) vec2 a_stl — subtile coords at byte offset 24 (after x,y,z,u,v,shade)
            { 3, 2, GpuVertexAttribType::Float, 6 * (uint32_t)sizeof(float) },
            // layout(location=4) float a_camera_z — camera-space depth for perspective correction, byte offset 32
            { 4, 1, GpuVertexAttribType::Float, 8 * (uint32_t)sizeof(float) },
            // layout(location=5) float a_layer — texture array layer (atlas variation), byte offset 36
            { 5, 1, GpuVertexAttribType::Float, 9 * (uint32_t)sizeof(float) },
            // layout(location=6) vec3 aWorldPos — pre-projection world-space position
            { 6, 3, GpuVertexAttribType::Float, 10 * (uint32_t)sizeof(float) },
            // layout(location=7) float a_tile — tile index within the atlas layer
            { 7, 1, GpuVertexAttribType::Float, 13 * (uint32_t)sizeof(float) },
            { 8, 4, GpuVertexAttribType::Float, (uint32_t)offsetof(WorldVertex, wall_u) },
        };
        geom_desc.dynamic = true;
        geom_desc.initial_vertex_capacity = k_initial_verts * sizeof(WorldVertex);
        geom_desc.debug_name = "world_geom";
        m_geom_handle = m_resource_mapper->RequestCreateGeometryBuffer(geom_desc);
        if (m_resource_mapper->ResolveGeometryBuffer(m_geom_handle) == nullptr)
        {
            ERRORLOG("GLWorldViewRenderer: world geometry buffer realization failed");
            return false;
        }
    }

    // Cache uniform locations and bind samplers to fixed texture units
    const GLuint world_shader_id = ResolveShaderId(m_shader_handle);
    glUseProgram(world_shader_id);
    m_loc_tile_atlas = glGetUniformLocation(world_shader_id, "u_tile_atlas");
    glUniform1i(m_loc_tile_atlas, 0);   // GL_TEXTURE0 — R8 palette-index atlas array
    m_loc_palette = glGetUniformLocation(world_shader_id, "u_palette");
    glUniform1i(m_loc_palette, 1);      // GL_TEXTURE1 — 1D RGBA8 palette
    glUniform1i(glGetUniformLocation(world_shader_id, "u_wall_albedo"), 4);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_model_albedo"), 5);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_model_base"), WALL_TEXTURE_MODEL_BASE);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_lair_albedo"), 6);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_lair_base"), WALL_TEXTURE_LAIR_BASE);
    m_loc_lair_albedo_available = glGetUniformLocation(world_shader_id, "u_lair_albedo_available");
    glUniform3i(glGetUniformLocation(world_shader_id, "u_standard_wall_layers"),
        WallTextureEarthTop, WallTextureStandardSide, WallTextureStandardTop);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_standard_connector_layers"),
        WallTextureStandardConnectorSide, WallTextureStandardConnectorTop);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_standard_floor_layers"),
        WallTextureStandardFloorA, WallTextureStandardFloorB);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_dirt_path_layers"), WallTextureDirtPathA, WallTextureDirtPathB);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_water_layers"), WallTextureWater, WallTextureWaterFoam);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_lava_layer"), WallTextureLava);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_blood_toxic_layers"), WallTextureBlood, WallTextureToxic);
    glUniform3i(glGetUniformLocation(world_shader_id, "u_room_floor_layers"), WallTextureTreasuryFloor, WallTextureLairFloor, WallTexturePenFloor);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_graveyard_layers"), WallTextureCryptFloor, WallTextureCryptBones);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_temple_layers"), WallTextureSanctuaryFloor, WallTextureSanctuaryProps);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_barracks_layers"), WallTextureGarrisonFloor, WallTextureGarrisonDecor);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_alchemy_layers"), WallTextureAlchemyFloor, WallTextureAlchemyClutter);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_arena_layers"), WallTextureArenaFloor, WallTextureArenaConnector);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_den_layers"), WallTextureBeastDenFloor, WallTextureBeastDenGate);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_spirit_layers"), WallTextureSpiritChamberFloor, WallTextureSpiritChamberConnector);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_tavern_layers"), WallTextureTavernFloor, WallTextureTavernConnector);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_casino_kit_layers"), WallTextureCasino, WallTextureCasino + 1);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_bridge_layers"), WallTextureBridgeWoodMesh, WallTextureBridgeStoneMesh);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_scavenger_layers"), WallTextureArchivesFloorEdge, WallTextureBarracksRack);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_workshop_gear"), WallTextureFoundryAnvil);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_chamber_layers"), WallTextureTortureFloor, WallTextureTortureConnector);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_prison_gear"), WallTexturePrisonProps);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_training_gear"), WallTextureBarracksDummy);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_library_shelf"), WallTextureArchivesShelf);
    glUniform3i(glGetUniformLocation(world_shader_id, "u_work_room_floors"),
        WallTextureBarracksFloor, WallTextureArchivesFloor, WallTextureFoundryFloor);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_treasury_wall_layers"), WallTextureTreasuryWallA, WallTextureTreasuryWallC);
    glUniform4i(glGetUniformLocation(world_shader_id, "u_lair_pen_wall_layers"),
        WallTextureLairWallA, WallTextureLairWallD, WallTexturePenWallA, WallTexturePenWallD);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_treasury_trim_layer"), WallTextureTreasuryTrim);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_treasury_gold_layers"), WallTextureTreasuryGold, WallTextureTreasuryGoldLarge);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_pen_prop_layer"), WallTexturePenProps);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_pen_prop_coverage_layer"), WallTexturePenPropCoverage);
    m_loc_mist_view = glGetUniformLocation(world_shader_id, "u_mist_view");
    m_loc_mist = glGetUniformLocation(world_shader_id, "u_mist[0]");
    m_loc_lamp_count = glGetUniformLocation(world_shader_id, "u_lamp_count");
    m_loc_lamp_view = glGetUniformLocation(world_shader_id, "u_lamp_view");
    m_loc_lamp_anchors = glGetUniformLocation(world_shader_id, "u_lamp_anchors[0]");
    m_loc_kit_time = glGetUniformLocation(world_shader_id, "u_kit_time");
    m_loc_water_time = glGetUniformLocation(world_shader_id, "u_water_time");
    glUniform1i(glGetUniformLocation(world_shader_id, "u_reinforced_top_layer"), WallTextureReinforcedTop);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_heart_core_layer"), WallTextureHeartCore);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_gateway_stone_layer"), WallTextureGatewayStones);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_ceiling_rock_layer"), WallTextureCeilingRock);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_wall_panel_layers"), WallTexturePanelStandard, WallTexturePanelPen);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_work_room_panels"), WallTexturePanelBarracks, WallTexturePanelFoundry);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_extra_room_panels"), WallTexturePanelPrison, WallTexturePanelAlchemy);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_extra_room_floors"), WallTexturePrisonFloor, WallTextureBridgeStoneFloor);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_nexus_room_panels"), WallTexturePanelArena, WallTexturePanelTavern);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_nexus_room_floors"), WallTextureArenaFloor, WallTextureTavernFloor);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_foundry_cutouts"), WallTextureFoundryFurnace, WallTextureFoundryFire);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_corridor_mesh"), WallTextureWallTorch, WallTexturePanelConnector);
    glUniform2i(glGetUniformLocation(world_shader_id, "u_casino_layers"), WallTextureCasino, WallTextureCasinoLast);
    // Full-colour swatches in the order of cmpgn_human_player_options.
    const GLfloat team_colours[COLOURS_COUNT][3] = {
        {0.97f, 0.16f, 0.08f}, // Red
        {0.15f, 0.50f, 1.00f}, // Blue
        {0.31f, 0.83f, 0.16f}, // Green
        {1.00f, 0.81f, 0.12f}, // Yellow
        {0.94f, 0.95f, 1.00f}, // White
        {0.00f, 0.00f, 0.00f}, // Neutral, unused
        {0.68f, 0.31f, 0.97f}, // Purple
        {0.11f, 0.12f, 0.16f}, // Black
        {1.00f, 0.48f, 0.09f}, // Orange
    };
    glUniform3fv(glGetUniformLocation(world_shader_id, "u_team_colours[0]"), COLOURS_COUNT, team_colours[0]);
    m_loc_wall_albedo_available = glGetUniformLocation(world_shader_id, "u_wall_albedo_available");
    glUniform1i(glGetUniformLocation(world_shader_id, "u_model_hd"), 7);
    glUniform1i(glGetUniformLocation(world_shader_id, "u_model_hd_base"), WALL_TEXTURE_MODEL_HD_BASE);
    m_models[1].available = glGetUniformLocation(world_shader_id, "u_model_hd_available");
    m_models[0].available = glGetUniformLocation(world_shader_id, "u_model_albedo_available");
    m_loc_wall_colour_matrix = glGetUniformLocation(world_shader_id, "u_wall_colour_matrix");
    m_loc_wall_colour_offset = glGetUniformLocation(world_shader_id, "u_wall_colour_offset");
   
    m_loc_fullbright    = glGetUniformLocation(world_shader_id, "u_fullbright");
    m_loc_ambient       = glGetUniformLocation(world_shader_id, "u_ambient");
    m_loc_shade_scale   = glGetUniformLocation(world_shader_id, "u_shade_scale");
    m_loc_shade_gamma   = glGetUniformLocation(world_shader_id, "u_shade_gamma");
    m_loc_lighting_mode = glGetUniformLocation(world_shader_id, "u_lighting_mode");
    m_loc_darkness_mode = glGetUniformLocation(world_shader_id, "u_darkness_mode");
    m_loc_fade_table    = glGetUniformLocation(world_shader_id, "u_fade_table");
    m_loc_time          = glGetUniformLocation(world_shader_id, "u_time");
    m_loc_fog_speed     = glGetUniformLocation(world_shader_id, "u_fog_speed");
    m_loc_fog_density   = glGetUniformLocation(world_shader_id, "u_fog_density");
    m_loc_lightmap      = glGetUniformLocation(world_shader_id, "u_lightmap");
    m_loc_missing_tile  = glGetUniformLocation(world_shader_id, "u_missing_tile");
    m_loc_set_layer     = glGetUniformLocation(world_shader_id, "u_set_layer");
    m_loc_tile_filter   = glGetUniformLocation(world_shader_id, "u_tile_filter");
    
    glUniform1i(m_loc_fade_table,    3);  // GL_TEXTURE3
    glUniform1f(m_loc_time,          0.0f);
    glUniform1i(m_loc_lightmap,      2);  // GL_TEXTURE2
    glUniform1f(m_loc_missing_tile,  0.0f);
    glUseProgram(0);
    push_shade_uniforms();

    // Lightmap texture for the modern lighting shader.
    // GL_R16UI stores the raw 0..16128 lightness values; the shader normalises them.
    {
        GpuTextureDesc desc;
        desc.width = MAX_SUBTILES_X;
        desc.height = MAX_SUBTILES_Y;
        desc.format = GpuTextureFormat::R16UI;
        desc.min_filter = GpuTextureFilter::Nearest;
        desc.mag_filter = GpuTextureFilter::Nearest;
        desc.wrap = GpuTextureWrap::Clamp;
        desc.debug_name = "world_lightmap";
        m_lightmap_tex_handle = m_resource_mapper->RequestCreateTexture(desc);
        m_lightmap_uploaded = false;
        if (m_resource_mapper->ResolveTexture(m_lightmap_tex_handle) == nullptr)
        {
            ERRORLOG("GLWorldViewRenderer: lightmap texture realization failed");
            return false;
        }
    }

    if (!init_keeper_sprite_shader())
    {
        ERRORLOG("GLWorldViewRenderer: failed to initialise keeper-sprite shader");
        free_gl_resources();
        return false;
    }

    if (!init_shadow_shader())
    {
        WARNLOG("GLWorldViewRenderer: shadow shader unavailable -- creature shadows disabled");
    }

    if (!init_lens_shaders())
    {
        WARNLOG("GLWorldViewRenderer: lens shaders unavailable -- possession lens distortion disabled");
    }

#ifdef KFX_BEVY_RENDER
    static_assert(DrawCmd::CMD_TILES == 0 && DrawCmd::CMD_IR_KEEPER_SPRITES == 1
        && DrawCmd::CMD_CLEAR_KSPR_ATLAS == 2 && DrawCmd::CMD_UPDATE_ANIMATED_TILES == 3);
    static_assert(sizeof(DrawCmd) == 5 * sizeof(int32_t));
    static_assert(offsetof(DrawCmd, vert_start) == sizeof(int32_t));
    static_assert(offsetof(DrawCmd, vert_count) == 2 * sizeof(int32_t));
    static_assert(sizeof(WorldVertex) == 18 * sizeof(float));
    m_rust_world = kfx_world_new(sizeof(KfxTriangle), sizeof(DrawCmd), sizeof(WorldVertex));
    if (!m_rust_world)
    {
        GLERR("Rust world ABI mismatch");
        free_gl_resources();
        return false;
    }
    m_rust_frames = m_rust_vertices = 0;
#ifdef KFX_VERIFY_WORLD
    GLLOG("Rust Bevy world pass enabled with C++ vertex comparison");
#else
    GLLOG("Rust Bevy world pass enabled");
#endif
#endif
    m_initialized = true;
    SYNCLOG("GLWorldViewRenderer: initialised (VBO %d verts x %u bytes)",
            k_initial_verts, (unsigned)sizeof(WorldVertex));
    return true;
}

/** Pushes the settings-derived subset of the world shader's uniforms from
 *  the current g_renderer_settings. No-op if the world shader hasn't
 *  compiled yet (uniform locations still -1, harmless glUniform on an
 *  unbound program otherwise). */
void GLWorldViewRenderer::push_shade_uniforms()
{
    const GLuint world_shader_id = ResolveShaderId(m_shader_handle);
    if (world_shader_id == 0)
        return;
    glUseProgram(world_shader_id);
    glUniform1f(m_loc_fullbright,    g_renderer_settings.shade_fullbright);
    glUniform1f(m_loc_ambient,       g_renderer_settings.shade_ambient);
    glUniform1f(m_loc_shade_scale,   g_renderer_settings.shade_scale);
    glUniform1f(m_loc_shade_gamma,   g_renderer_settings.shade_gamma);
    glUniform1i(m_loc_lighting_mode, g_renderer_settings.lighting_mode);
    glUniform1i(m_loc_darkness_mode, g_renderer_settings.darkness_mode);
    glUniform1f(m_loc_fog_speed,     g_renderer_settings.fog_speed);
    glUniform1f(m_loc_fog_density,   g_renderer_settings.fog_density);
    glUniform1i(m_loc_tile_filter,   g_renderer_settings.tile_filter);
    m_tile_filter_applied = -1;  // force reapply on next flush
    glUseProgram(0);
}

void GLWorldViewRenderer::RefreshFadeTableAndSettings()
{
    if (m_resource_mapper != nullptr)
    {
        const GLTexture* tex = m_resource_mapper->ResolveTexture(m_fade_tex_handle);
        if (tex != nullptr)
        {
            glBindTexture(GL_TEXTURE_2D, tex->id);
            glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 64, GL_RED, GL_UNSIGNED_BYTE, pixmap.fade_tables);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
    }
    push_shade_uniforms();
}

void GLWorldViewRenderer::free_gl_resources()
{
#ifdef KFX_BEVY_RENDER
    if (m_rust_world)
    {
        GLLOG("Rust Bevy world pass submitted %llu frames, %llu vertices",
            (unsigned long long)m_rust_frames, (unsigned long long)m_rust_vertices);
        kfx_world_free(m_rust_world);
        m_rust_world = nullptr;
    }
#endif
    free_keeper_sprite_resources();
    free_shadow_resources();
    free_lens_resources();
    if (m_resource_mapper && m_wall_albedo != kInvalidGpuResource)
        m_resource_mapper->RequestRelease(m_wall_albedo);
    m_wall_albedo = m_rt_wall_albedo = kInvalidGpuResource;
    m_wall_albedo_checked = m_wall_albedo_mipmapped = false;
    m_wall_albedo_layers = 0;
    m_bridge_albedo_available = false;
    m_nexus_room_albedo_available = false;
    m_nexus_room_surface_albedo_available = false;
    m_casino_albedo_available = false;
    m_casino_kit_albedo_available = false;
    for (auto& atlas : m_models)
    {
        if (m_resource_mapper && atlas.handle != kInvalidGpuResource)
            m_resource_mapper->RequestRelease(atlas.handle);
        atlas = {};
    }
    m_model_albedo_checked = false;
    if (m_resource_mapper && m_lair_albedo != kInvalidGpuResource)
        m_resource_mapper->RequestRelease(m_lair_albedo);
    m_lair_albedo = m_rt_lair_albedo = kInvalidGpuResource;
    m_lair_albedo_checked = m_lair_albedo_mipmapped = false;
    m_lair_albedo_layers = 0;

    m_initialized = false;
}

using MaterialSurface = std::unique_ptr<SDL_Surface, decltype(&SDL_DestroySurface)>;

// Read the raw RGBA8 base level written by convert_world_textures_ktx2.py.
// Terrain arrays are exposed as stacked rows for the existing atlas assembly.
static MaterialSurface load_ktx2_material(const std::filesystem::path& png_path,
    int size, int max_layers, bool array_texture)
{
    MaterialSurface image(nullptr, SDL_DestroySurface);
    auto path = png_path;
    path.replace_extension(".ktx2");
    std::error_code error;
    const auto ktx_time = std::filesystem::last_write_time(path, error);
    if (error)
        return image;
    const auto png_time = std::filesystem::last_write_time(png_path, error);
    if (!error && png_time > ktx_time)
        return image;

    std::ifstream input(path, std::ios::binary | std::ios::ate);
    const auto file_size = input.tellg();
    std::array<uint8_t, 104> header{}; // 80-byte KTX2 header and one 24-byte level index
    input.seekg(0);
    if (!input.read(reinterpret_cast<char*>(header.data()), header.size()))
        return image;

    constexpr uint8_t identifier[] = {0xab, 'K', 'T', 'X', ' ', '2', '0', 0xbb, 0x0d, 0x0a, 0x1a, 0x0a};
    const auto word = [&header](size_t offset) {
        uint32_t value;
        std::memcpy(&value, header.data() + offset, sizeof(value));
        return SDL_Swap32LE(value);
    };
    const auto wide_word = [&header](size_t offset) {
        uint64_t value;
        std::memcpy(&value, header.data() + offset, sizeof(value));
        return SDL_Swap64LE(value);
    };
    constexpr uint32_t rgba8_unorm = 37;
    if (!array_texture && word(20) == 1024 && word(24) == 1024)
        size = 1024;
    const uint32_t array_layers = word(32);
    const uint32_t layers = std::max(array_layers, 1u);
    const uint64_t bytes = static_cast<uint64_t>(size) * size * 4 * layers;
    const uint64_t offset = wide_word(80);
    const uint64_t length = static_cast<uint64_t>(file_size);
    if (std::memcmp(header.data(), identifier, sizeof(identifier)) != 0
        || word(12) != rgba8_unorm || word(16) != 1
        || word(20) != static_cast<uint32_t>(size) || word(24) != static_cast<uint32_t>(size)
        || word(28) != 0 || (array_layers != 0) != array_texture || layers > static_cast<uint32_t>(max_layers)
        || word(36) != 1 || word(40) > 1 || word(44) != 0
        || word(48) != header.size() || word(52) < 4 || word(56) != 0 || word(60) != 0
        || wide_word(64) != 0 || wide_word(72) != 0
        || offset % 4 != 0 || offset < header.size() + word(52) || offset > length
        || length - offset != bytes || wide_word(88) != bytes || wide_word(96) != bytes)
    {
        GLWARN("Unsupported RGBA8 KTX2 world texture: %s", path.string().c_str());
        return image;
    }

    image.reset(SDL_CreateSurface(size, size * static_cast<int>(layers), SDL_PIXELFORMAT_RGBA32));
    if (!image || image->pitch != size * 4)
        return MaterialSurface(nullptr, SDL_DestroySurface);
    input.seekg(static_cast<std::streamoff>(offset));
    if (!input.read(static_cast<char*>(image->pixels), static_cast<std::streamsize>(bytes)))
        image.reset();
    return image;
}

static MaterialSurface load_png_material(const std::filesystem::path& path)
{
    MaterialSurface image(IMG_Load(path.string().c_str()), SDL_DestroySurface);
    if (image && image->format != SDL_PIXELFORMAT_RGBA32)
        image.reset(SDL_ConvertSurface(image.get(), SDL_PIXELFORMAT_RGBA32));
    return image;
}

void GLWorldViewRenderer::load_wall_albedo()
{
    ASSERT_GAME_THREAD();
    m_wall_albedo_checked = true;
    constexpr int size = 512;
    const auto valid_wall_count = [](int layers) {
        return layers == WallTextureReinforcedTop || layers == WallTextureStandardTop
            || layers == WallTextureStandardConnectorTop || layers == WallTextureStandardFloorB || layers == WallTextureWallTorch
            || layers == WallTextureHeartCore || layers == WallTextureGoldDeposit || layers == WallTextureWaterFoam
            || layers == WallTextureTreasuryGoldLarge || layers == WallTexturePenProps || layers == WallTexturePenPropCoverage
            || layers == WallTextureCeilingRock || layers == WallTexturePanelConnector
            || layers == WallTextureFoundryFire || layers == WallTextureLava
            || layers == WallTextureToxic || layers == WallTextureBrimstoneTop;
    };

    const auto load_materials = [=](const char* file, int count) {
        const std::string path = prepare_file_path(FGrp_FxData, file);
        const auto valid_size = [&](const MaterialSurface& image) {
            return image && image->w == size && image->h % size == 0
                && (count == 0 ? valid_wall_count(image->h / size) : image->h == count * size);
        };
        auto materials = load_ktx2_material(path, size, count == 0 ? int(WallTextureBrimstoneTop) : count, true);
        if (valid_size(materials))
            return materials;
        if (LbFileExists(path.c_str()))
        {
            materials = load_png_material(path);
            if (valid_size(materials))
                return materials;
            GLWARN("Unsupported terrain material texture: %s", path.c_str());
        }
        return MaterialSurface(nullptr, SDL_DestroySurface);
    };

    auto rgba = load_materials("wall-albedo.png", 0);
    if (!rgba)
        return;
    const int layers = rgba->h / size;
    MaterialSurface bridge_materials(nullptr, SDL_DestroySurface);
    MaterialSurface nexus_room_materials(nullptr, SDL_DestroySurface);
    MaterialSurface nexus_room_surfaces(nullptr, SDL_DestroySurface);
    auto casino_material = load_materials("nexus-casino.png", WallTextureCasinoLast - WallTextureCasino + 1);
    constexpr int nexus_room_layers = WallTextureCauldronRepeat - WallTexturePanelArena + 1;
    constexpr int nexus_surface_layers = WallTextureTavernOven - WallTextureArenaFloorMesh + 1;
    if (layers >= WallTextureToxic)
    {
        bridge_materials = load_materials("bridge-materials.png", 2);
        nexus_room_materials = load_materials("nexus-room-materials.png", nexus_room_layers);
        if (nexus_room_materials)
            nexus_room_surfaces = load_materials("nexus-room-surfaces.png", nexus_surface_layers);
    }
    MaterialSurface corridor(nullptr, SDL_DestroySurface);
    constexpr int corridor_layers = 7 * 3;
    if (LbFileExists(prepare_file_path(FGrp_FxData, "corridor-v2.flag")))
        corridor = load_materials("corridor-pbr.png", corridor_layers);
    MaterialSurface heart(nullptr, SDL_DestroySurface);
    constexpr int heart_layers = 3;
    if (corridor && LbFileExists(prepare_file_path(FGrp_FxData, "heart-v1.flag")))
        heart = load_materials("heart-pbr.png", heart_layers);
    // Append room-local PBR triplets without changing legacy material IDs.
    constexpr int portal_layers = 3, treasury_layers = 6, hatchery_layers = 6, lair_layers = 9;
    constexpr int portal_first = WallTextureCasinoLast + corridor_layers + heart_layers + 1;
    constexpr int treasury_first = portal_first + portal_layers;
    constexpr int hatchery_first = treasury_first + treasury_layers;
    constexpr int lair_first = hatchery_first + hatchery_layers;
    constexpr int library_first = lair_first + lair_layers, library_layers = 12;
    constexpr int training_first = library_first + library_layers, training_layers = 12;
    constexpr int prison_first = training_first + training_layers, prison_layers = 12;
    constexpr int chamber_first = prison_first + prison_layers, chamber_layers = 12;
    constexpr int workshop_first = chamber_first + chamber_layers, workshop_layers = 12;
    constexpr int scavenger_first = workshop_first + workshop_layers, scavenger_layers = 12;
    constexpr int temple_first = scavenger_first + scavenger_layers, temple_layers = 12;
    constexpr int graveyard_first = temple_first + temple_layers, graveyard_layers = 12;
    constexpr int barracks_first = graveyard_first + graveyard_layers, barracks_layers = 12;
    constexpr int bridges_first = barracks_first + barracks_layers, bridges_layers = 21;
    constexpr int guardpost_first = bridges_first + bridges_layers, guardpost_layers = 12;
    constexpr int alchemy_first = guardpost_first + guardpost_layers, alchemy_layers = 12;
    constexpr int arena_first = alchemy_first + alchemy_layers, arena_layers = 15;
    constexpr int den_first = arena_first + arena_layers, den_layers = 12;
    MaterialSurface den(nullptr, SDL_DestroySurface);
    constexpr int spirit_first = den_first + den_layers, spirit_layers = 12;
    MaterialSurface spirit(nullptr, SDL_DestroySurface);
    constexpr int tavern_first = spirit_first + spirit_layers, tavern_layers = 12;
    MaterialSurface tavern(nullptr, SDL_DestroySurface);
    constexpr int casino_first = tavern_first + tavern_layers, casino_layers = 12;
    MaterialSurface casino(nullptr, SDL_DestroySurface);
    MaterialSurface barracks(nullptr, SDL_DestroySurface);
    MaterialSurface bridges(nullptr, SDL_DestroySurface);
    MaterialSurface guardpost(nullptr, SDL_DestroySurface);
    MaterialSurface alchemy(nullptr, SDL_DestroySurface);
    MaterialSurface arena(nullptr, SDL_DestroySurface);
    MaterialSurface graveyard(nullptr, SDL_DestroySurface);
    MaterialSurface temple(nullptr, SDL_DestroySurface);
    MaterialSurface scavenger(nullptr, SDL_DestroySurface);
    MaterialSurface workshop(nullptr, SDL_DestroySurface);
    MaterialSurface chamber(nullptr, SDL_DestroySurface);
    MaterialSurface prison(nullptr, SDL_DestroySurface);
    MaterialSurface training(nullptr, SDL_DestroySurface);
    MaterialSurface library(nullptr, SDL_DestroySurface);
    MaterialSurface lair(nullptr, SDL_DestroySurface);
    MaterialSurface hatchery(nullptr, SDL_DestroySurface);
    MaterialSurface portal(nullptr, SDL_DestroySurface), treasury(nullptr, SDL_DestroySurface);
    if (heart)
    {
        portal = load_materials("portal-pbr.png", portal_layers);
        treasury = load_materials("treasury-pbr.png", treasury_layers);
        hatchery = load_materials("hatchery-pbr.png", hatchery_layers);
        lair = load_materials("lair-pbr.png", lair_layers);
        graveyard = load_materials("graveyard-pbr.png", graveyard_layers);
        // The shader addresses the Barracks after the Graveyard layers.
        if (graveyard)
            barracks = load_materials("barracks-pbr.png", barracks_layers);
        if (barracks)
            bridges = load_materials("bridges-pbr.png", bridges_layers);
        if (bridges)
            guardpost = load_materials("guardpost-pbr.png", guardpost_layers);
        if (guardpost)
            alchemy = load_materials("alchemy-pbr.png", alchemy_layers);
        if (alchemy)
            arena = load_materials("arena-pbr.png", arena_layers);
        if (arena)
            den = load_materials("den-pbr.png", den_layers);
        if (den)
            spirit = load_materials("spirit-pbr.png", spirit_layers);
        if (spirit)
            tavern = load_materials("tavern-pbr.png", tavern_layers);
        if (tavern)
            casino = load_materials("casino-pbr.png", casino_layers);
        temple = load_materials("temple-pbr.png", temple_layers);
        scavenger = load_materials("scavenger-pbr.png", scavenger_layers);
        workshop = load_materials("workshop-pbr.png", workshop_layers);
        chamber = load_materials("torture-pbr.png", chamber_layers);
        prison = load_materials("prison-pbr.png", prison_layers);
        training = load_materials("training-pbr.png", training_layers);
        library = load_materials("library-pbr.png", library_layers);
    }
    m_wall_albedo_layers = layers;
    m_bridge_albedo_available = bridge_materials != nullptr;
    m_nexus_room_albedo_available = nexus_room_materials != nullptr;
    m_nexus_room_surface_albedo_available = nexus_room_surfaces != nullptr;
    m_casino_albedo_available = casino_material != nullptr;
    m_casino_kit_albedo_available = casino != nullptr;

    GpuTextureDesc desc;
    desc.width = size;
    desc.height = size;
    desc.array_layers = m_casino_albedo_available ? WallTextureCasinoLast
        : m_nexus_room_surface_albedo_available ? WallTextureTavernOven
        : m_nexus_room_albedo_available ? WallTextureCauldronRepeat
        : m_bridge_albedo_available ? WallTextureBridgeStoneMesh : layers;
    if (corridor)
        desc.array_layers = WallTextureCasinoLast + corridor_layers + (heart ? heart_layers : 0);
    if (portal)
        desc.array_layers = portal_first - 1 + portal_layers;
    if (treasury)
        desc.array_layers = treasury_first - 1 + treasury_layers;
    if (hatchery)
        desc.array_layers = hatchery_first - 1 + hatchery_layers;
    if (lair)
        desc.array_layers = lair_first - 1 + lair_layers;
    if (library)
        desc.array_layers = library_first - 1 + library_layers;
    if (training)
        desc.array_layers = training_first - 1 + training_layers;
    if (prison)
        desc.array_layers = prison_first - 1 + prison_layers;
    if (chamber)
        desc.array_layers = chamber_first - 1 + chamber_layers;
    if (workshop)
        desc.array_layers = workshop_first - 1 + workshop_layers;
    if (scavenger)
        desc.array_layers = scavenger_first - 1 + scavenger_layers;
    if (temple)
        desc.array_layers = temple_first - 1 + temple_layers;
    if (graveyard)
        desc.array_layers = graveyard_first - 1 + graveyard_layers;
    if (barracks)
        desc.array_layers = barracks_first - 1 + barracks_layers;
    if (bridges)
        desc.array_layers = bridges_first - 1 + bridges_layers;
    if (guardpost)
        desc.array_layers = guardpost_first - 1 + guardpost_layers;
    if (alchemy)
        desc.array_layers = alchemy_first - 1 + alchemy_layers;
    if (arena)
        desc.array_layers = arena_first - 1 + arena_layers;
    if (den)
        desc.array_layers = den_first - 1 + den_layers;
    if (spirit)
        desc.array_layers = spirit_first - 1 + spirit_layers;
    if (tavern)
        desc.array_layers = tavern_first - 1 + tavern_layers;
    if (casino)
        desc.array_layers = casino_first - 1 + casino_layers;
    desc.format = GpuTextureFormat::RGBA8;
    desc.min_filter = desc.mag_filter = GpuTextureFilter::Linear;
    desc.wrap = GpuTextureWrap::Repeat;
    desc.debug_name = "wall_albedo";
    constexpr size_t row_bytes = size * 4;
    desc.initial_pixels.resize(row_bytes * size * desc.array_layers);
    const auto copy_layers = [&](const SDL_Surface& source, int first_layer) {
        const auto* pixels = static_cast<const uint8_t*>(source.pixels);
        const size_t first_row = static_cast<size_t>(first_layer - 1) * size;
        if (source.pitch == row_bytes)
        {
            memcpy(desc.initial_pixels.data() + first_row * row_bytes, pixels, source.h * row_bytes);
            return;
        }
        for (int row = 0; row < source.h; ++row)
            memcpy(desc.initial_pixels.data() + (first_row + row) * row_bytes, pixels + row * source.pitch, row_bytes);
    };
    copy_layers(*rgba, 1);
    if (bridge_materials)
        copy_layers(*bridge_materials, WallTextureBridgeWoodMesh);
    if (nexus_room_materials)
        copy_layers(*nexus_room_materials, WallTexturePanelArena);
    if (nexus_room_surfaces)
        copy_layers(*nexus_room_surfaces, WallTextureArenaFloorMesh);
    if (casino_material)
        copy_layers(*casino_material, WallTextureCasino);
    if (corridor)
    {
        copy_layers(*corridor, WallTextureCasinoLast + 1);
        SYNCLOG("Loaded seven corridor PBR material sets");
        if (heart)
        {
            copy_layers(*heart, WallTextureCasinoLast + corridor_layers + 1);
            SYNCLOG("Loaded Dungeon Heart PBR material set");
        }
    }
    if (portal)
    {
        copy_layers(*portal, portal_first);
        SYNCLOG("Loaded Portal PBR material set");
    }
    if (treasury)
    {
        copy_layers(*treasury, treasury_first);
        SYNCLOG("Loaded Treasury paving and fittings PBR material sets");
    }
    if (hatchery)
    {
        copy_layers(*hatchery, hatchery_first);
        SYNCLOG("Loaded Hatchery litter and timber PBR material sets");
    }
    if (lair)
    {
        copy_layers(*lair, lair_first);
        SYNCLOG("Loaded Lair walnut, quilted wool and alcove PBR material sets");
    }
    if (graveyard)
    {
        copy_layers(*graveyard, graveyard_first);
        SYNCLOG("Loaded Graveyard loam, plots, ledgers and masonry PBR sets");
    }
    if (barracks)
    {
        copy_layers(*barracks, barracks_first);
        SYNCLOG("Loaded Barracks slate, parade boards, muster star and armoury PBR sets");
    }
    if (bridges)
    {
        copy_layers(*bridges, bridges_first);
        SYNCLOG("Loaded oak deck, basalt causeway and bridge fittings PBR sets");
    }
    if (guardpost)
    {
        copy_layers(*guardpost, guardpost_first);
        SYNCLOG("Loaded Guard Post pavers, rampart edge, watchful eye and watch atlas PBR sets");
    }
    if (alchemy)
    {
        copy_layers(*alchemy, alchemy_first);
        SYNCLOG("Loaded Alchemy Lab sage tiles, copper drain, amber grate and glassworks PBR sets");
    }
    if (arena)
    {
        copy_layers(*arena, arena_first);
        SYNCLOG("Loaded Arena sand, kerb, chalk sun, pit masonry and colosseum PBR sets");
    }
    if (den)
    {
        copy_layers(*den, den_first);
        SYNCLOG("Loaded Beast Den dirt, log edge, moss hollow and den atlas PBR sets");
    }
    if (spirit)
    {
        copy_layers(*spirit, spirit_first);
        SYNCLOG("Loaded Spirit Chamber rhombi, silver border, moon disc and spirit atlas PBR sets");
    }
    if (tavern)
    {
        copy_layers(*tavern, tavern_first);
        SYNCLOG("Loaded Tavern herringbone oak, copper sill, barley inset and tavern atlas PBR sets");
    }
    if (casino)
    {
        copy_layers(*casino, casino_first);
        SYNCLOG("Loaded Casino checker marble, gilt diamond border, wheel mosaic and casino atlas PBR sets");
    }
    if (temple)
    {
        copy_layers(*temple, temple_first);
        SYNCLOG("Loaded Temple malachite, marble, pool and sanctuary PBR sets");
    }
    if (scavenger)
    {
        copy_layers(*scavenger, scavenger_first);
        SYNCLOG("Loaded Scavenger Room porphyry, inlay, spiral and fittings PBR sets");
    }
    if (workshop)
    {
        copy_layers(*workshop, workshop_first);
        SYNCLOG("Loaded Workshop flagstone, vent, rail and smithy PBR sets");
    }
    if (chamber)
    {
        copy_layers(*chamber, chamber_first);
        SYNCLOG("Loaded Torture Chamber brick, bronze inlay, lattice and fittings PBR sets");
    }
    if (prison)
    {
        copy_layers(*prison, prison_first);
        SYNCLOG("Loaded Prison slate, sump, drainage channel and ironwork PBR sets");
    }
    if (training)
    {
        copy_layers(*training, training_first);
        SYNCLOG("Loaded Training Room end grain, chalk, rail and equipment PBR sets");
    }
    if (library)
    {
        copy_layers(*library, library_first);
        SYNCLOG("Loaded Library slate, windrose, braid and bindings PBR material sets");
    }
    m_wall_albedo = m_resource_mapper->RequestCreateTexture(std::move(desc));
}

bool GLWorldViewRenderer::HasTerrainMaterial(unsigned int layer)
{
    if (!m_initialized)
        return false;
    if (!m_wall_albedo_checked)
        load_wall_albedo();
    if (layer == WallTextureBridgeWoodMesh || layer == WallTextureBridgeStoneMesh)
        return m_bridge_albedo_available && m_wall_albedo != kInvalidGpuResource;
    if (layer >= WallTexturePanelArena && layer <= WallTextureCauldronRepeat)
        return m_nexus_room_albedo_available && m_wall_albedo != kInvalidGpuResource;
    if (layer >= WallTextureArenaFloorMesh && layer <= WallTextureTavernOven)
        return m_nexus_room_surface_albedo_available && m_wall_albedo != kInvalidGpuResource;
    // The Nexus Casino kit addresses its own sets through the first two Casino layers.
    if (layer >= WallTextureCasino && layer <= WallTextureCasinoLast)
        return (m_casino_albedo_available || (m_casino_kit_albedo_available && layer <= WallTextureCasino + 1))
            && m_wall_albedo != kInvalidGpuResource;
    return layer > WallTextureNone && layer <= static_cast<unsigned int>(m_wall_albedo_layers)
        && m_wall_albedo != kInvalidGpuResource;
}

bool GLWorldViewRenderer::HasLairMaterial(unsigned int layer)
{
    if (!m_initialized || !m_resource_mapper || layer == 0)
        return false;
    if (!m_lair_albedo_checked)
    {
        ASSERT_GAME_THREAD();
        m_lair_albedo_checked = true;
        constexpr int size = 512;
        auto image = load_ktx2_material(get_game_file_path(FGrp_FxData, "creature-lairs.png"), size, m_model_layer_limit, true);
        if (image && image->h >= 2 * size)
        {
            m_lair_albedo_layers = image->h / size;
            GpuTextureDesc desc;
            desc.width = desc.height = size;
            desc.array_layers = m_lair_albedo_layers;
            desc.format = GpuTextureFormat::RGBA8;
            desc.min_filter = desc.mag_filter = GpuTextureFilter::Linear;
            desc.wrap = GpuTextureWrap::Clamp;
            desc.debug_name = "lair_albedo";
            const auto* pixels = static_cast<const uint8_t*>(image->pixels);
            desc.initial_pixels.assign(pixels, pixels + static_cast<size_t>(image->pitch) * image->h);
            m_lair_albedo = m_resource_mapper->RequestCreateTexture(std::move(desc));
        }
    }
    return m_lair_albedo != kInvalidGpuResource && layer <= static_cast<unsigned int>(m_lair_albedo_layers);
}

void GLWorldViewRenderer::load_model_albedo()
{
    ASSERT_GAME_THREAD();
    m_model_albedo_checked = true;
    if (!m_resource_mapper) return;
    std::vector<std::filesystem::path> files;
    const auto collect = [&files](const std::filesystem::path& folder) {
        std::error_code error;
        std::vector<std::filesystem::path> layer;
        for (const auto& entry : std::filesystem::directory_iterator(folder, error))
        {
            auto path = entry.path();
            if ((path.extension() == ".png" || path.extension() == ".ktx2") && entry.is_regular_file())
                layer.push_back(path.replace_extension(".png"));
        }
        std::sort(layer.begin(), layer.end());
        layer.erase(std::unique(layer.begin(), layer.end()), layer.end());
        for (auto& path : layer)
        {
            const auto previous = std::find_if(files.begin(), files.end(), [&path](const auto& file) {
                return file.filename() == path.filename();
            });
            if (previous != files.end())
                *previous = std::move(path);
            else
                files.push_back(std::move(path));
        }
    };
    collect(get_game_file_path(FGrp_FxData, "models"));
    for (int i = 0; const auto* mod = get_loaded_mod_at(i); ++i)
    {
        if (!mod->state.fx_data)
            continue;
        const std::string directory = std::string(MODS_DIR_NAME "/") + mod->name;
        collect(get_mod_file_path(directory.c_str(), FGrp_FxData, "models"));
    }
    std::array<std::vector<uint8_t>, 2> pixels;
    for (const auto& file : files)
    {
        auto rgba = load_ktx2_material(file, 512, 1, false);
        if (!rgba)
            rgba = load_png_material(file);
        const int hd = rgba && rgba->w == 1024 && rgba->h == 1024;
        const int size = hd ? 1024 : 512;
        const size_t limit = std::min(m_model_layer_limit, hd ? WALL_TEXTURE_LAIR_BASE - WALL_TEXTURE_MODEL_HD_BASE
                                                             : WALL_TEXTURE_MODEL_HD_BASE - WALL_TEXTURE_MODEL_BASE);
        auto& names = m_models[hd].names;
        if (names.size() >= limit)
            continue;
        if (rgba && (rgba->w != size || rgba->h != size))
            rgba.reset(SDL_ScaleSurface(rgba.get(), size, size, SDL_SCALEMODE_LINEAR));
        if (!rgba)
        {
            GLWARN("Could not load creature model texture %s", file.string().c_str());
            continue;
        }
        const size_t row_bytes = size * 4;
        auto& buffer = pixels[hd];
        const size_t offset = buffer.size();
        buffer.resize(offset + row_bytes * size);
        const auto* src = static_cast<const uint8_t*>(rgba->pixels);
        for (int y = 0; y < size; y++)
            memcpy(buffer.data() + offset + y * row_bytes, src + y * rgba->pitch, row_bytes);
        names.push_back(file.filename().string());
    }
    for (size_t i = 0; i < m_models.size(); ++i)
    {
        auto& atlas = m_models[i];
        if (atlas.names.empty())
            continue;
        // The mapper creates a plain 2D texture for a single layer.
        const int size = i ? 1024 : 512;
        const size_t layers = std::max<size_t>(atlas.names.size(), 2);
        pixels[i].resize(layers * size * size * 4);
        GpuTextureDesc desc;
        desc.width = desc.height = size;
        desc.array_layers = static_cast<int>(layers);
        desc.format = GpuTextureFormat::RGBA8;
        desc.min_filter = desc.mag_filter = GpuTextureFilter::Linear;
        desc.wrap = GpuTextureWrap::Repeat;
        desc.debug_name = i ? "model_hd" : "model_albedo";
        desc.initial_pixels = std::move(pixels[i]);
        atlas.handle = m_resource_mapper->RequestCreateTexture(std::move(desc));
        if (atlas.handle == kInvalidGpuResource)
            atlas.names.clear();
    }
}

int GLWorldViewRenderer::ModelMaterialLayer(const char* texture)
{
    if (!m_initialized || texture == nullptr)
        return 0;
    if (!m_model_albedo_checked)
        load_model_albedo();
    for (size_t i = 0; i < m_models.size(); ++i)
    {
        const auto& names = m_models[i].names;
        const auto it = std::find(names.begin(), names.end(), texture);
        if (it != names.end())
            return (i ? WALL_TEXTURE_MODEL_HD_BASE - WALL_TEXTURE_MODEL_BASE : 0) + static_cast<int>(it - names.begin()) + 1;
    }
    return 0;
}

void GLWorldViewRenderer::free_keeper_sprite_resources()
{
    m_kspr_cache.Clear();
    m_kspr_clut_remaps.clear();
    m_kspr_clut_used = 1;
    memset(m_kspr_clut_palette_snap, 0, sizeof(m_kspr_clut_palette_snap));
    m_kspr_instances.clear();
    m_kspr_instance_runs.clear();
    m_kspr_outline_instances.clear();
}

bool GLWorldViewRenderer::compile_world_shaders()
{
    if (!m_resource_mapper) return false;
    GpuProgramDesc desc;
    desc.vertex_src = WORLD_VERTEX_SHADER;
    desc.fragment_src = WORLD_FRAGMENT_SHADER;
    desc.debug_name = "world";
    m_shader_handle = m_resource_mapper->RequestCreateProgram(desc);
    return m_resource_mapper->ResolveProgram(m_shader_handle) != nullptr;
}

/******************************************************************************/
// Creature shadows 

namespace {
// GL-side vertex layout for the shadow pass: 7 floats/vertex
// (x, y, u, v, layer, z_ndc, darken). Only used within this section.
struct ShadowGLVertex { float x, y, u, v, layer, z_ndc, darken; float rect[4]; };

std::vector<ShadowGLVertex> s_shadow_verts;
} // namespace

bool GLWorldViewRenderer::init_shadow_shader()
{
    if (!m_resource_mapper) return false;

    GpuProgramDesc prog_desc;
    prog_desc.vertex_src = SHADOW_VERTEX_SHADER;
    prog_desc.fragment_src = SHADOW_FRAGMENT_SHADER;
    prog_desc.debug_name = "shadow";
    m_shadow_shader_handle = m_resource_mapper->RequestCreateProgram(prog_desc);

    const GLProgram* prog = m_resource_mapper->ResolveProgram(m_shadow_shader_handle);
    if (!prog) return false;

    glUseProgram(prog->id);
    m_shadow_loc_viewport = glGetUniformLocation(prog->id, "u_viewport");
    m_shadow_loc_sprite   = glGetUniformLocation(prog->id, "u_sprite");
    glUniform1i(m_shadow_loc_sprite, 0);  // GL_TEXTURE0
    glUseProgram(0);

    // VAO + dynamic VBO: x, y, u, v, layer, z_ndc, darken, rect[4]
    GpuGeometryBufferDesc geom_desc;
    geom_desc.vertex_stride = (uint32_t)sizeof(ShadowGLVertex);
    geom_desc.attribs = {
        { 0, 2, GpuVertexAttribType::Float, 0 },
        { 1, 2, GpuVertexAttribType::Float, 2 * (uint32_t)sizeof(float) },
        { 2, 1, GpuVertexAttribType::Float, 4 * (uint32_t)sizeof(float) },
        { 3, 1, GpuVertexAttribType::Float, 5 * (uint32_t)sizeof(float) },
        { 4, 1, GpuVertexAttribType::Float, 6 * (uint32_t)sizeof(float) },
        { 5, 4, GpuVertexAttribType::Float, 7 * (uint32_t)sizeof(float) },
    };
    geom_desc.dynamic = true;
    geom_desc.debug_name = "shadow_geom";
    m_shadow_geom_handle = m_resource_mapper->RequestCreateGeometryBuffer(geom_desc);

    return m_resource_mapper->ResolveGeometryBuffer(m_shadow_geom_handle) != nullptr;
}

void GLWorldViewRenderer::free_shadow_resources()
{
    m_shadow_cmds.clear();
    m_rt_shadow_cmds.clear();
}

/******************************************************************************/
// Possession lens
/******************************************************************************/

bool GLWorldViewRenderer::init_lens_shaders()
{
    if (!m_resource_mapper) return false;

    // Shared unit quad: two triangles covering NDC [-1,1], UV [0,1]. Drawn
    // with glViewport already set to the destination sub-rect (see
    // ResolveLensComposite()), so this one static buffer serves all three
    // passes regardless of where on screen the viewport actually sits.
    static const float k_quad[] = {
        //  x,     y,    u,    v
        -1.0f, -1.0f,  0.0f, 0.0f,
         1.0f, -1.0f,  1.0f, 0.0f,
         1.0f,  1.0f,  1.0f, 1.0f,
        -1.0f, -1.0f,  0.0f, 0.0f,
         1.0f,  1.0f,  1.0f, 1.0f,
        -1.0f,  1.0f,  0.0f, 1.0f,
    };
    {
        GpuGeometryBufferDesc geom_desc;
        geom_desc.vertex_stride = 4 * (uint32_t)sizeof(float);
        geom_desc.attribs = {
            { 0, 2, GpuVertexAttribType::Float, 0 },
            { 1, 2, GpuVertexAttribType::Float, 2 * (uint32_t)sizeof(float) },
        };
        geom_desc.dynamic = false; // static unit quad, content never changes
        geom_desc.initial_vertex_capacity = sizeof(k_quad);
        geom_desc.debug_name = "lens_quad";
        m_lens_quad_geom_handle = m_resource_mapper->RequestCreateGeometryBuffer(geom_desc);
        const GLGeometryBuffer* geom = m_resource_mapper->ResolveGeometryBuffer(m_lens_quad_geom_handle);
        if (!geom) return false;
        glBindBuffer(GL_ARRAY_BUFFER, geom->vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(k_quad), k_quad);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    bool any_ok = false;

    // Mist
    {
        GpuProgramDesc desc;
        desc.vertex_src = LENS_COMPOSITE_VERTEX_SHADER;
        desc.fragment_src = LENS_MIST_FRAGMENT_SHADER;
        desc.debug_name = "lens_mist";
        m_lens_shader_mist_handle = m_resource_mapper->RequestCreateProgram(desc);
        const GLProgram* prog = m_resource_mapper->ResolveProgram(m_lens_shader_mist_handle);
        if (prog)
        {
            glUseProgram(prog->id);
            glUniform1i(glGetUniformLocation(prog->id, "u_scene"), 0);
            glUniform1i(glGetUniformLocation(prog->id, "u_mist"), 1);
            glUniform1i(glGetUniformLocation(prog->id, "u_palette"), 2);
            glUniform1i(glGetUniformLocation(prog->id, "u_index_lookup"), 3);
            glUniform1i(glGetUniformLocation(prog->id, "u_fade_table"), 4);
            m_lens_mist_loc_src_x     = glGetUniformLocation(prog->id, "u_src_x");
            m_lens_mist_loc_view_size = glGetUniformLocation(prog->id, "u_view_size");
            m_lens_mist_loc_pos       = glGetUniformLocation(prog->id, "u_pos");
            m_lens_mist_loc_sec       = glGetUniformLocation(prog->id, "u_sec");
            m_lens_mist_loc_lightness = glGetUniformLocation(prog->id, "u_lightness");
            glUseProgram(0);
            any_ok = true;
        }
        else
        {
            WARNLOG("GLWorldViewRenderer: lens mist shader unavailable");
        }
    }

    // Remap (displacement/flyeye -- same table layout, same shader)
    {
        GpuProgramDesc desc;
        desc.vertex_src = LENS_COMPOSITE_VERTEX_SHADER;
        desc.fragment_src = LENS_REMAP_FRAGMENT_SHADER;
        desc.debug_name = "lens_remap";
        m_lens_shader_remap_handle = m_resource_mapper->RequestCreateProgram(desc);
        const GLProgram* prog = m_resource_mapper->ResolveProgram(m_lens_shader_remap_handle);
        if (prog)
        {
            glUseProgram(prog->id);
            glUniform1i(glGetUniformLocation(prog->id, "u_scene"), 0);
            glUniform1i(glGetUniformLocation(prog->id, "u_remap"), 1);
            m_lens_remap_loc_src_x     = glGetUniformLocation(prog->id, "u_src_x");
            m_lens_remap_loc_view_size = glGetUniformLocation(prog->id, "u_view_size");
            glUseProgram(0);
            any_ok = true;
        }
        else
        {
            WARNLOG("GLWorldViewRenderer: lens remap shader unavailable");
        }
    }

    // Overlay
    {
        GpuProgramDesc desc;
        desc.vertex_src = LENS_COMPOSITE_VERTEX_SHADER;
        desc.fragment_src = LENS_OVERLAY_FRAGMENT_SHADER;
        desc.debug_name = "lens_overlay";
        m_lens_shader_overlay_handle = m_resource_mapper->RequestCreateProgram(desc);
        const GLProgram* prog = m_resource_mapper->ResolveProgram(m_lens_shader_overlay_handle);
        if (prog)
        {
            glUseProgram(prog->id);
            glUniform1i(glGetUniformLocation(prog->id, "u_scene"), 0);
            glUniform1i(glGetUniformLocation(prog->id, "u_overlay"), 1);
            glUniform1i(glGetUniformLocation(prog->id, "u_palette"), 2);
            glUniform1i(glGetUniformLocation(prog->id, "u_index_lookup"), 3);
            m_lens_overlay_loc_src_x     = glGetUniformLocation(prog->id, "u_src_x");
            m_lens_overlay_loc_view_size = glGetUniformLocation(prog->id, "u_view_size");
            m_lens_overlay_loc_alpha     = glGetUniformLocation(prog->id, "u_alpha");
            glUseProgram(0);
            any_ok = true;
        }
        else
        {
            WARNLOG("GLWorldViewRenderer: lens overlay shader unavailable");
        }
    }

    // Copy (no pixel effect, or the effect's resources are unavailable)
    {
        GpuProgramDesc desc;
        desc.vertex_src = LENS_COMPOSITE_VERTEX_SHADER;
        desc.fragment_src = LENS_COPY_FRAGMENT_SHADER;
        desc.debug_name = "lens_copy";
        m_lens_shader_copy_handle = m_resource_mapper->RequestCreateProgram(desc);
        const GLProgram* prog = m_resource_mapper->ResolveProgram(m_lens_shader_copy_handle);
        if (prog)
        {
            glUseProgram(prog->id);
            glUniform1i(glGetUniformLocation(prog->id, "u_scene"), 0);
            m_lens_copy_loc_src_x     = glGetUniformLocation(prog->id, "u_src_x");
            m_lens_copy_loc_view_size = glGetUniformLocation(prog->id, "u_view_size");
            glUseProgram(0);
            any_ok = true;
        }
        else
        {
            WARNLOG("GLWorldViewRenderer: lens copy shader unavailable");
        }
    }

    return any_ok;
}

void GLWorldViewRenderer::free_lens_resources()
{
    m_lens_mist_uploaded_version = m_lens_remap_uploaded_version = m_lens_overlay_uploaded_version = 0xFFFFFFFFu;
    m_lens_scene_gt_w = m_lens_scene_gt_h = 0;
    m_lens_remap_gt_w = m_lens_remap_gt_h = 0;
    m_lens_overlay_gt_w = m_lens_overlay_gt_h = 0;

    m_lens_cmd    = IRWorldLensCmd{};
    m_rt_lens_cmd = IRWorldLensCmd{};
}

void GLWorldViewRenderer::SubmitPossessionLens(const IRWorldLensCmd& cmd)
{
    ASSERT_GAME_THREAD();
    m_lens_cmd = cmd;

    EnsureLensSceneRT(RendererScreenWidth(), RendererScreenHeight());

    if (cmd.type == LensPixelEffectType::Displacement || cmd.type == LensPixelEffectType::Flyeye)
        EnsureLensRemapTexture(cmd.remap_w, cmd.remap_h);
    else if (cmd.type == LensPixelEffectType::Overlay)
        EnsureLensOverlayTexture(cmd.overlay_w, cmd.overlay_h);
}

void GLWorldViewRenderer::EnsureLensSceneRT(int w, int h)
{
    if (!m_resource_mapper || w <= 0 || h <= 0)
        return;
    if (m_lens_scene_rt_handle != kInvalidGpuResource && m_lens_scene_gt_w == w && m_lens_scene_gt_h == h)
        return;

    GpuRenderTargetDesc desc;
    desc.width = w;
    desc.height = h;
    // Depth24Stencil8, not the original's depth-only GL_DEPTH_COMPONENT24
    // renderbuffer -- GpuTextureFormat has no depth-only option and
    // RealizeRenderTarget only supports texture attachments (not
    // renderbuffers). Functionally equivalent for this use (nothing reads
    // the depth buffer as a texture; GL_DEPTH_TEST is all that's needed),
    // just an unused stencil channel.
    desc.attachments = {
        { GpuTextureFormat::RGBA8, false },
        { GpuTextureFormat::Depth24Stencil8, true },
    };
    desc.debug_name = "lens_scene";
    desc.screen_sized = true;

    if (m_lens_scene_rt_handle == kInvalidGpuResource)
        m_lens_scene_rt_handle = m_resource_mapper->RequestCreateRenderTarget(desc);
    else
        m_lens_scene_rt_handle = m_resource_mapper->RequestReloadRenderTarget(m_lens_scene_rt_handle, desc);

    m_lens_scene_gt_w = w;
    m_lens_scene_gt_h = h;
}

void GLWorldViewRenderer::EnsureLensRemapTexture(int w, int h)
{
    if (!m_resource_mapper || w <= 0 || h <= 0)
        return;
    if (m_lens_remap_tex_handle != kInvalidGpuResource && m_lens_remap_gt_w == w && m_lens_remap_gt_h == h)
        return;

    GpuTextureDesc desc;
    desc.width = w;
    desc.height = h;
    desc.format = GpuTextureFormat::RG16UI;
    desc.min_filter = GpuTextureFilter::Nearest;
    desc.mag_filter = GpuTextureFilter::Nearest;
    desc.wrap = GpuTextureWrap::Clamp;
    desc.debug_name = "lens_remap";
    desc.screen_sized = true;

    if (m_lens_remap_tex_handle == kInvalidGpuResource)
        m_lens_remap_tex_handle = m_resource_mapper->RequestCreateTexture(desc);
    else
        m_lens_remap_tex_handle = m_resource_mapper->RequestReloadTexture(m_lens_remap_tex_handle, desc);

    m_lens_remap_gt_w = w;
    m_lens_remap_gt_h = h;
}

void GLWorldViewRenderer::EnsureLensOverlayTexture(int w, int h)
{
    if (!m_resource_mapper || w <= 0 || h <= 0)
        return;
    if (m_lens_overlay_tex_handle != kInvalidGpuResource && m_lens_overlay_gt_w == w && m_lens_overlay_gt_h == h)
        return;

    GpuTextureDesc desc;
    desc.width = w;
    desc.height = h;
    desc.format = GpuTextureFormat::R8;
    // GL_NEAREST matches COverlayRenderer::Render()'s own "nearest-neighbor
    // sampling" comment.
    desc.min_filter = GpuTextureFilter::Nearest;
    desc.mag_filter = GpuTextureFilter::Nearest;
    desc.wrap = GpuTextureWrap::Clamp;
    desc.debug_name = "lens_overlay";
    desc.screen_sized = true;

    if (m_lens_overlay_tex_handle == kInvalidGpuResource)
        m_lens_overlay_tex_handle = m_resource_mapper->RequestCreateTexture(desc);
    else
        m_lens_overlay_tex_handle = m_resource_mapper->RequestReloadTexture(m_lens_overlay_tex_handle, desc);

    m_lens_overlay_gt_w = w;
    m_lens_overlay_gt_h = h;
}

void GLWorldViewRenderer::upload_lens_textures_if_dirty()
{
    if (!m_resource_mapper) return;

    switch (m_rt_lens_cmd.type)
    {
    case LensPixelEffectType::Mist:
        if (m_rt_lens_cmd.mist_pixels.size() != 256 * 256)
            break;
        if (m_lens_mist_tex_handle == kInvalidGpuResource)
        {
            GpuTextureDesc desc;
            desc.width = 256;
            desc.height = 256;
            desc.format = GpuTextureFormat::R8;
            desc.min_filter = GpuTextureFilter::Nearest;
            desc.mag_filter = GpuTextureFilter::Nearest;
            desc.wrap = GpuTextureWrap::Clamp;
            desc.debug_name = "lens_mist";
            m_lens_mist_tex_handle = m_resource_mapper->RequestCreateTexture(desc);
            m_lens_mist_uploaded_version = 0xFFFFFFFFu;
        }
        if (m_rt_lens_cmd.mist_version != m_lens_mist_uploaded_version)
        {
            const GLTexture* tex = m_resource_mapper->ResolveTexture(m_lens_mist_tex_handle);
            if (tex)
            {
                glBindTexture(GL_TEXTURE_2D, tex->id);
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 256, GL_RED, GL_UNSIGNED_BYTE, m_rt_lens_cmd.mist_pixels.data());
                glBindTexture(GL_TEXTURE_2D, 0);
                m_lens_mist_uploaded_version = m_rt_lens_cmd.mist_version;
            }
        }
        break;

    case LensPixelEffectType::Displacement:
    case LensPixelEffectType::Flyeye:
        if (m_rt_lens_cmd.remap_w <= 0 || m_rt_lens_cmd.remap_h <= 0 ||
            (size_t)(m_rt_lens_cmd.remap_w * m_rt_lens_cmd.remap_h * 2) != m_rt_lens_cmd.remap_pixels.size())
            break;
        if (m_rt_lens_cmd.remap_version != m_lens_remap_uploaded_version)
        {
            const GLTexture* tex = m_resource_mapper->ResolveTexture(m_lens_remap_tex_handle);
            if (tex)
            {
                glBindTexture(GL_TEXTURE_2D, tex->id);
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_rt_lens_cmd.remap_w, m_rt_lens_cmd.remap_h,
                                GL_RG_INTEGER, GL_UNSIGNED_SHORT, m_rt_lens_cmd.remap_pixels.data());
                glBindTexture(GL_TEXTURE_2D, 0);
                m_lens_remap_uploaded_version = m_rt_lens_cmd.remap_version;
            }
        }
        break;

    case LensPixelEffectType::Overlay:
        // Sizing already settled on the game thread (EnsureLensOverlayTexture(),
        // called from SubmitPossessionLens()) -- this only uploads content.
        if (m_rt_lens_cmd.overlay_w <= 0 || m_rt_lens_cmd.overlay_h <= 0 ||
            (size_t)(m_rt_lens_cmd.overlay_w * m_rt_lens_cmd.overlay_h) != m_rt_lens_cmd.overlay_pixels.size())
            break;
        if (m_rt_lens_cmd.overlay_version != m_lens_overlay_uploaded_version)
        {
            const GLTexture* tex = m_resource_mapper->ResolveTexture(m_lens_overlay_tex_handle);
            if (tex)
            {
                glBindTexture(GL_TEXTURE_2D, tex->id);
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, m_rt_lens_cmd.overlay_w, m_rt_lens_cmd.overlay_h,
                                GL_RED, GL_UNSIGNED_BYTE, m_rt_lens_cmd.overlay_pixels.data());
                glBindTexture(GL_TEXTURE_2D, 0);
                m_lens_overlay_uploaded_version = m_rt_lens_cmd.overlay_version;
            }
        }
        break;

    default:
        break;
    }
}

bool GLWorldViewRenderer::BeginLensCapture(const float* clear_rgba)
{
    ASSERT_RENDER_THREAD();

    if (!m_rt_lens_cmd.active)
        return false;
    if (!m_resource_mapper)
        return false;

    GpuResourceHandle shader_handle = kInvalidGpuResource;
    switch (m_rt_lens_cmd.type)
    {
    case LensPixelEffectType::Mist:         shader_handle = m_lens_shader_mist_handle;    break;
    case LensPixelEffectType::Displacement:
    case LensPixelEffectType::Flyeye:       shader_handle = m_lens_shader_remap_handle;   break;
    case LensPixelEffectType::Overlay:      shader_handle = m_lens_shader_overlay_handle; break;
    default: break;
    }
    if (ResolveShaderId(shader_handle) == 0 && ResolveShaderId(m_lens_shader_copy_handle) == 0)
        return false;

    const GLRenderTarget* rt = m_resource_mapper->ResolveRenderTarget(m_lens_scene_rt_handle);
    if (!rt)
        return false;

    glBindFramebuffer(GL_FRAMEBUFFER, rt->fbo);
    glClearColor(clear_rgba[0], clear_rgba[1], clear_rgba[2], clear_rgba[3]);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    return true;
}

void GLWorldViewRenderer::ResolveLensComposite()
{
    ASSERT_RENDER_THREAD();
    if (!m_resource_mapper) return;

    glBindFramebuffer(GL_FRAMEBUFFER, m_resource_mapper->GetScreenFramebuffer());

    upload_lens_textures_if_dirty();

    const GLRenderTarget* scene_rt = m_resource_mapper->ResolveRenderTarget(m_lens_scene_rt_handle);
    const GLGeometryBuffer* quad_geom = m_resource_mapper->ResolveGeometryBuffer(m_lens_quad_geom_handle);
    if (!scene_rt || scene_rt->color_attachments.empty() || !quad_geom)
        return;

    if (m_rt_lens_cmd.viewport_w <= 0 || m_rt_lens_cmd.viewport_h <= 0)
        return;
    const float vp_x = (float)m_rt_lens_cmd.viewport_x;
    const float vp_w = (float)m_rt_lens_cmd.viewport_w;
    const float vp_h = (float)m_rt_lens_cmd.viewport_h;

    const int dest_vp_y_gl = m_full_screen_h - m_rt_lens_cmd.viewport_y - m_rt_lens_cmd.viewport_h;
    glViewport(m_rt_lens_cmd.viewport_x, dest_vp_y_gl, m_rt_lens_cmd.viewport_w, m_rt_lens_cmd.viewport_h);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);

    const GLTexture* index_tex = m_resource_mapper->ResolveTexture(m_palette_index_tex_handle);
    const GLuint palette_tex_id = ResolvePaletteTexId();
    const GLuint fade_tex_id = ResolveFadeTexId();
    const bool have_index_tables = (index_tex != nullptr) && (palette_tex_id != 0) && (fade_tex_id != 0);

    glBindVertexArray(quad_geom->vao);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, scene_rt->color_attachments[0]);

    bool drawn = false;
    switch (m_rt_lens_cmd.type)
    {
    case LensPixelEffectType::Mist:
    {
        const GLProgram* prog = m_resource_mapper->ResolveProgram(m_lens_shader_mist_handle);
        const GLTexture* mist_tex = m_resource_mapper->ResolveTexture(m_lens_mist_tex_handle);
        if (prog && mist_tex && have_index_tables)
        {
            drawn = true;
            glUseProgram(prog->id);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, mist_tex->id);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, palette_tex_id);
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, index_tex->id);
            glActiveTexture(GL_TEXTURE4);
            glBindTexture(GL_TEXTURE_2D, fade_tex_id);
            glUniform1f(m_lens_mist_loc_src_x, vp_x);
            glUniform2f(m_lens_mist_loc_view_size, vp_w, vp_h);
            glUniform2f(m_lens_mist_loc_pos, m_rt_lens_cmd.mist_pos_x, m_rt_lens_cmd.mist_pos_y);
            glUniform2f(m_lens_mist_loc_sec, m_rt_lens_cmd.mist_sec_x, m_rt_lens_cmd.mist_sec_y);
            glUniform1f(m_lens_mist_loc_lightness, (float)m_rt_lens_cmd.mist_lightness);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        break;
    }

    case LensPixelEffectType::Displacement:
    case LensPixelEffectType::Flyeye:
    {
        const GLProgram* prog = m_resource_mapper->ResolveProgram(m_lens_shader_remap_handle);
        const GLTexture* remap_tex = m_resource_mapper->ResolveTexture(m_lens_remap_tex_handle);
        if (prog && remap_tex)
        {
            drawn = true;
            glUseProgram(prog->id);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, remap_tex->id);
            glUniform1f(m_lens_remap_loc_src_x, vp_x);
            glUniform2f(m_lens_remap_loc_view_size, vp_w, vp_h);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        break;
    }

    case LensPixelEffectType::Overlay:
    {
        const GLProgram* prog = m_resource_mapper->ResolveProgram(m_lens_shader_overlay_handle);
        const GLTexture* overlay_tex = m_resource_mapper->ResolveTexture(m_lens_overlay_tex_handle);
        if (prog && overlay_tex && have_index_tables)
        {
            drawn = true;
            glUseProgram(prog->id);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, overlay_tex->id);
            glActiveTexture(GL_TEXTURE2);
            glBindTexture(GL_TEXTURE_2D, palette_tex_id);
            glActiveTexture(GL_TEXTURE3);
            glBindTexture(GL_TEXTURE_2D, index_tex->id);
            glUniform1f(m_lens_overlay_loc_src_x, vp_x);
            glUniform2f(m_lens_overlay_loc_view_size, vp_w, vp_h);
            glUniform1i(m_lens_overlay_loc_alpha, (GLint)(m_rt_lens_cmd.overlay_alpha * 256.0f + 0.5f));
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
        break;
    }

    default:
        break;
    }

    if (!drawn)
    {
        const GLProgram* prog = m_resource_mapper->ResolveProgram(m_lens_shader_copy_handle);
        if (prog)
        {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, scene_rt->color_attachments[0]);
            glUseProgram(prog->id);
            glUniform1f(m_lens_copy_loc_src_x, vp_x);
            glUniform2f(m_lens_copy_loc_view_size, vp_w, vp_h);
            glDrawArrays(GL_TRIANGLES, 0, 6);
        }
    }

    glUseProgram(0);
    glBindVertexArray(0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glDepthMask(GL_TRUE);
    // Everything drawn after the lens (UI, overlays) expects the full screen.
    glViewport(0, 0, m_full_screen_w, m_full_screen_h);
}

void GLWorldViewRenderer::append_shadow_quad(const struct BucketKindCreatureShadow* sh,
                                             int32_t draw_idx, const unsigned char* data,
                                             int src_w, int src_h)
{
    if (m_shadow_shader_handle == kInvalidGpuResource)
        return;  // shadow GL resources unavailable this run -- no fallback needed, just skip

    ShadowSubmission cmd;
    const struct PolyPoint* pts[4] = { &sh->vertex_first, &sh->vertex_second, &sh->vertex_third, &sh->vertex_fourth };
    for (int i = 0; i < 4; i++)
    {
        cmd.x[i] = (float)pts[i]->X;
        cmd.y[i] = (float)pts[i]->Y;
        // U/V stay in source pixels; draw_shadows_gpu() adds the cache origin.
        cmd.u[i] = (float)pts[i]->U / 65536.0f;
        cmd.v[i] = (float)pts[i]->V / 65536.0f;
    }
    cmd.z_ndc   = 2.0f * (float)sh->bucket_idx / (float)(BUCKETS_COUNT - 1) - 1.0f;
    // dist_sq is clamped to [16,31] by create_shadows() -- approximate linear falloff (closer = darker). 
    // Todo make configurable?
    const float dist_sq = (float)sh->vertex_first.S;
    const float t = std::min(std::max((dist_sq - 16.0f) / 15.0f, 0.0f), 1.0f);
    cmd.darken  = 0.55f - 0.35f * t;
    cmd.draw_idx = draw_idx;
    cmd.data     = data;
    cmd.src_w    = src_w;
    cmd.src_h    = src_h;
    m_shadow_cmds.push_back(cmd);
}

void GLWorldViewRenderer::draw_shadows_gpu()
{
    if (m_rt_shadow_cmds.empty() || !m_resource_mapper)
        return;
    const GLProgram* const shadow_prog = m_resource_mapper->ResolveProgram(m_shadow_shader_handle);
    const GLGeometryBuffer* const shadow_geom = m_resource_mapper->ResolveGeometryBuffer(m_shadow_geom_handle);
    if (!shadow_prog || !shadow_geom)
        return;

    std::vector<ShadowGLVertex>& s_verts = s_shadow_verts;
    s_verts.clear();
    s_verts.reserve(m_rt_shadow_cmds.size() * 6);

    for (const auto& cmd : m_rt_shadow_cmds)
    {
        KsprCacheRef ref;
        if (!resolve_kspr_cache(cmd.draw_idx, cmd.data, cmd.src_w, cmd.src_h, &ref))
            continue;
        const int layer = ref.layer;  // atlas full/unsupported -- shadow silently dropped, matches
                       // the sprite pass's own "no CPU fallback for this beat" scope

        const int tri[6] = { 0, 1, 2, 0, 2, 3 };
        for (int t : tri)
        {
            ShadowGLVertex gv;
            gv.x = cmd.x[t];
            gv.y = cmd.y[t];
            gv.u = ((float)ref.x + cmd.u[t]) / (float)GLKeeperSpriteCache::k_layer_dim;
            gv.v = ((float)ref.y + cmd.v[t]) / (float)GLKeeperSpriteCache::k_layer_dim;
            gv.layer  = (float)layer;
            gv.z_ndc  = cmd.z_ndc;
            gv.darken = cmd.darken;
            gv.rect[0] = (float)ref.x;
            gv.rect[1] = (float)ref.y;
            gv.rect[2] = (float)(ref.x + cmd.src_w);
            gv.rect[3] = (float)(ref.y + cmd.src_h);
            s_verts.push_back(gv);
        }
    }
    if (s_verts.empty())
        return;

    glBindBuffer(GL_ARRAY_BUFFER, shadow_geom->vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(s_verts.size() * sizeof(ShadowGLVertex)),
                 s_verts.data(), GL_STREAM_DRAW);

    glUseProgram(shadow_prog->id);
    glBindVertexArray(shadow_geom->vao);
    glUniform2f(m_shadow_loc_viewport, (float)m_draw_screen_w, (float)m_draw_screen_h);

    const GLTexture* sprite_array_tex = m_resource_mapper->ResolveTexture(m_kspr_cache.Texture());
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindTexture(GL_TEXTURE_2D_ARRAY, sprite_array_tex ? sprite_array_tex->id : 0);

    glEnable(GL_BLEND);
    glBlendFunc(GL_ZERO, GL_SRC_COLOR);
    glDepthMask(GL_FALSE);  // shadows test against tile depth but don't occlude each other

    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)s_verts.size());

    glDepthMask(GL_TRUE);
    glDisable(GL_BLEND);
}

/******************************************************************************/
// Keeper sprites
namespace {
/** Mechanical helper for init_keeper_sprite_shader()'s many "create program,
 *  resolve, cache uniform locations if it linked" blocks -- returns the
 *  resolved GLProgram* (nullptr on failure), so the caller's own
 *  uniform-caching code (which differs per shader) stays inline. */
const GLProgram* CreateKsprProgram(GLResourceMapper* mapper, GpuResourceHandle& handle,
                                   const char* vs_src, const char* fs_src, const char* debug_name)
{
    GpuProgramDesc desc;
    desc.vertex_src = vs_src;
    desc.fragment_src = fs_src;
    desc.debug_name = debug_name;
    handle = mapper->RequestCreateProgram(desc);
    return mapper->ResolveProgram(handle);
}
} // namespace

bool GLWorldViewRenderer::init_keeper_sprite_shader()
{
    if (!m_resource_mapper) return false;

    // Non-instanced fallback: single-texture, palette+CLUT shader.
    const GLProgram* kspr_prog = CreateKsprProgram(m_resource_mapper, m_kspr_shader_handle,
        KSPR_VERTEX_SHADER, KSPR_FRAGMENT_SHADER, "kspr");
    if (!kspr_prog)
    {
        ERRORLOG("GLWorldViewRenderer: keeper-sprite shader link error");
        return false;
    }
    glUseProgram(kspr_prog->id);
    m_kspr_loc_viewport = glGetUniformLocation(kspr_prog->id, "u_viewport");
    m_kspr_loc_sprite   = glGetUniformLocation(kspr_prog->id, "u_sprite");
    m_kspr_loc_palette  = glGetUniformLocation(kspr_prog->id, "u_palette");
    m_kspr_loc_alpha    = glGetUniformLocation(kspr_prog->id, "u_alpha");
    m_kspr_loc_z_ndc    = glGetUniformLocation(kspr_prog->id, "u_z_ndc");
    glUniform1i(m_kspr_loc_sprite,  0);  // GL_TEXTURE0
    glUniform1i(m_kspr_loc_palette, 1);  // GL_TEXTURE1
    glUseProgram(0);

    // Additive-glow variant
    {
        const GLProgram* glow_prog = CreateKsprProgram(m_resource_mapper, m_kspr_glow_shader_handle,
            KSPR_VERTEX_SHADER, KSPR_GLOW_FRAGMENT_SHADER, "kspr_glow");
        if (glow_prog)
        {
            glUseProgram(glow_prog->id);
            m_kspr_glow_loc_viewport = glGetUniformLocation(glow_prog->id, "u_viewport");
            m_kspr_glow_loc_sprite   = glGetUniformLocation(glow_prog->id, "u_sprite");
            m_kspr_glow_loc_z_ndc    = glGetUniformLocation(glow_prog->id, "u_z_ndc");
            m_kspr_glow_loc_palette_xform = glGetUniformLocation(glow_prog->id, "u_palette_xform");
            m_kspr_glow_loc_darken   = glGetUniformLocation(glow_prog->id, "u_darken");
            glUniform1i(m_kspr_glow_loc_sprite, 0);  // GL_TEXTURE0
            glUseProgram(0);
        }
        else
        {
            WARNLOG("GLWorldViewRenderer: keeper-sprite glow shader unavailable");
        }
    }

    // Reusable 256x256 RG8 texture -- overwritten per sprite. Zero-initialised
    // so unwritten regions sample as zero coverage (transparent) rather than
    // undefined garbage.
    {
        static const uint8_t s_zero_256x256[256 * 256 * 2] = {};
        GpuTextureDesc desc;
        desc.width = 256;
        desc.height = 256;
        desc.format = GpuTextureFormat::RG8;
        desc.min_filter = GpuTextureFilter::Nearest;
        desc.mag_filter = GpuTextureFilter::Nearest;
        desc.wrap = GpuTextureWrap::Clamp;
        desc.initial_pixels.assign(s_zero_256x256, s_zero_256x256 + sizeof(s_zero_256x256));
        desc.debug_name = "kspr_sprite";
        m_kspr_sprite_tex_handle = m_resource_mapper->RequestCreateTexture(desc);
        if (m_resource_mapper->ResolveTexture(m_kspr_sprite_tex_handle) == nullptr)
        {
            ERRORLOG("GLWorldViewRenderer: keeper-sprite texture realization failed");
            return false;
        }
    }

    // VAO + VBO: 6 vertices x (pos, local px, map, src, flip) = 11 floats each
    {
        GpuGeometryBufferDesc desc;
        desc.vertex_stride = 11 * (uint32_t)sizeof(float);
        desc.attribs = {
            { 0, 2, GpuVertexAttribType::Float, 0 },
            { 1, 2, GpuVertexAttribType::Float, 2 * (uint32_t)sizeof(float) },
            { 2, 4, GpuVertexAttribType::Float, 4 * (uint32_t)sizeof(float) },
            { 3, 2, GpuVertexAttribType::Float, 8 * (uint32_t)sizeof(float) },
            { 4, 1, GpuVertexAttribType::Float, 10 * (uint32_t)sizeof(float) },
        };
        desc.dynamic = true;
        desc.initial_vertex_capacity = 6 * 11 * sizeof(float);
        desc.debug_name = "kspr_geom";
        m_kspr_geom_handle = m_resource_mapper->RequestCreateGeometryBuffer(desc);
        if (m_resource_mapper->ResolveGeometryBuffer(m_kspr_geom_handle) == nullptr)
        {
            ERRORLOG("GLWorldViewRenderer: keeper-sprite geometry buffer realization failed");
            return false;
        }
    }

    // Attempt to build the sprite decode atlas (GL_TEXTURE_2D_ARRAY).
    do {
        const GLProgram* atlas_prog = CreateKsprProgram(m_resource_mapper, m_kspr_atlas_shader_handle,
            KSPR_VERTEX_SHADER, KSPR_ARRAY_FRAGMENT_SHADER, "kspr_array");
        if (!atlas_prog)
        {
            WARNLOG("kspr_array shader link failed");
            break;
        }
        glUseProgram(atlas_prog->id);
        m_kspr_atlas_loc_viewport = glGetUniformLocation(atlas_prog->id, "u_viewport");
        m_kspr_atlas_loc_sprite   = glGetUniformLocation(atlas_prog->id, "u_sprite");
        m_kspr_atlas_loc_clut     = glGetUniformLocation(atlas_prog->id, "u_clut");
        m_kspr_atlas_loc_alpha    = glGetUniformLocation(atlas_prog->id, "u_alpha");
        m_kspr_atlas_loc_z_ndc    = glGetUniformLocation(atlas_prog->id, "u_z_ndc");
        m_kspr_atlas_loc_layer    = glGetUniformLocation(atlas_prog->id, "u_layer");
        m_kspr_atlas_loc_origin   = glGetUniformLocation(atlas_prog->id, "u_origin");
        m_kspr_atlas_loc_clut_v   = glGetUniformLocation(atlas_prog->id, "u_clut_v");
        glUniform1i(m_kspr_atlas_loc_sprite, 0);  // GL_TEXTURE0
        glUniform1i(m_kspr_atlas_loc_clut,   1);  // GL_TEXTURE1
        glUseProgram(0);

        // Additive-glow variant of the atlas shader
        {
            const GLProgram* atlas_glow_prog = CreateKsprProgram(m_resource_mapper, m_kspr_atlas_glow_shader_handle,
                KSPR_VERTEX_SHADER, KSPR_ARRAY_GLOW_FRAGMENT_SHADER, "kspr_array_glow");
            if (atlas_glow_prog)
            {
                glUseProgram(atlas_glow_prog->id);
                m_kspr_atlas_glow_loc_viewport = glGetUniformLocation(atlas_glow_prog->id, "u_viewport");
                m_kspr_atlas_glow_loc_sprite   = glGetUniformLocation(atlas_glow_prog->id, "u_sprite");
                m_kspr_atlas_glow_loc_z_ndc    = glGetUniformLocation(atlas_glow_prog->id, "u_z_ndc");
                m_kspr_atlas_glow_loc_layer    = glGetUniformLocation(atlas_glow_prog->id, "u_layer");
                m_kspr_atlas_glow_loc_origin   = glGetUniformLocation(atlas_glow_prog->id, "u_origin");
                m_kspr_atlas_glow_loc_palette_xform = glGetUniformLocation(atlas_glow_prog->id, "u_palette_xform");
                m_kspr_atlas_glow_loc_darken   = glGetUniformLocation(atlas_glow_prog->id, "u_darken");
                glUniform1i(m_kspr_atlas_glow_loc_sprite, 0);  // GL_TEXTURE0
                glUseProgram(0);
            }
            else
            {
                WARNLOG("GLWorldViewRenderer: failed to compile keeper-sprite array glow shader");
            }
        }

        if (!m_kspr_cache.Create(m_resource_mapper))
        {
            m_kspr_atlas_shader_handle = kInvalidGpuResource;
            m_kspr_atlas_glow_shader_handle = kInvalidGpuResource;
            break;
        }
    } while (false);

    // CLUT texture -- only useful (and only allocated) when the atlas shader
    // compiled successfully.
    if (m_kspr_atlas_shader_handle != kInvalidGpuResource && m_kspr_clut_tex_handle == kInvalidGpuResource)
    {
        // Clear the entire CLUT to zero (transparent black) so unwritten
        // rows never produce garbage. Only 256*k_clut_rows*4 = 128 KB.
        std::vector<uint8_t> zero_clut((size_t)256 * k_clut_rows * 4, 0);
        GpuTextureDesc desc;
        desc.width = 256;
        desc.height = k_clut_rows;
        desc.format = GpuTextureFormat::RGBA8;
        desc.min_filter = GpuTextureFilter::Nearest;
        desc.mag_filter = GpuTextureFilter::Nearest;
        desc.wrap = GpuTextureWrap::Clamp;
        desc.initial_pixels = std::move(zero_clut);
        desc.debug_name = "kspr_clut";
        m_kspr_clut_tex_handle = m_resource_mapper->RequestCreateTexture(desc);
        m_resource_mapper->ResolveTexture(m_kspr_clut_tex_handle); // force realization now
        m_kspr_clut_used = 1;
    }

    // ── Depth-fail outline shaders ───────────────────────────────────
    // Todo : fix and customise,the colour should be the owner's colour of the creature, same rules as unclaimed rooms
    {
        const GLProgram* outline_prog = CreateKsprProgram(m_resource_mapper, m_kspr_outline_shader_handle,
            KSPR_VERTEX_SHADER, KSPR_OUTLINE_FRAGMENT_SHADER, "kspr_outline");
        if (outline_prog)
        {
            glUseProgram(outline_prog->id);
            m_kspr_outline_loc_viewport = glGetUniformLocation(outline_prog->id, "u_viewport");
            m_kspr_outline_loc_sprite   = glGetUniformLocation(outline_prog->id, "u_sprite");
            m_kspr_outline_loc_z_ndc    = glGetUniformLocation(outline_prog->id, "u_z_ndc");
            m_kspr_outline_loc_color    = glGetUniformLocation(outline_prog->id, "u_outline_color");
            glUniform1i(m_kspr_outline_loc_sprite, 0); // GL_TEXTURE0
            glUseProgram(0);
        }
        else
        {
            WARNLOG("GLWorldViewRenderer: kspr_outline shader link failed");
        }

        if (m_kspr_atlas_shader_handle != kInvalidGpuResource)
        {
            const GLProgram* atlas_outline_prog = CreateKsprProgram(m_resource_mapper, m_kspr_atlas_outline_shader_handle,
                KSPR_VERTEX_SHADER, KSPR_ARRAY_OUTLINE_FRAGMENT_SHADER, "kspr_array_outline");
            if (atlas_outline_prog)
            {
                glUseProgram(atlas_outline_prog->id);
                m_kspr_atlas_outline_loc_viewport = glGetUniformLocation(atlas_outline_prog->id, "u_viewport");
                m_kspr_atlas_outline_loc_sprite   = glGetUniformLocation(atlas_outline_prog->id, "u_sprite");
                m_kspr_atlas_outline_loc_z_ndc    = glGetUniformLocation(atlas_outline_prog->id, "u_z_ndc");
                m_kspr_atlas_outline_loc_color    = glGetUniformLocation(atlas_outline_prog->id, "u_outline_color");
                m_kspr_atlas_outline_loc_layer    = glGetUniformLocation(atlas_outline_prog->id, "u_layer");
                m_kspr_atlas_outline_loc_origin   = glGetUniformLocation(atlas_outline_prog->id, "u_origin");
                glUniform1i(m_kspr_atlas_outline_loc_sprite, 0); // GL_TEXTURE0
                glUseProgram(0);
            }
            else
            {
                WARNLOG("GLWorldViewRenderer: kspr_array_outline shader link failed");
            }
        }
    }

    // ── Edge-detect outline shaders ──────────────────────────────────
    // Todo : fix and customise,the colour should be the owner's colour of the creature, same rules as unclaimed rooms
    {
        const GLProgram* edge_prog = CreateKsprProgram(m_resource_mapper, m_kspr_edge_shader_handle,
            KSPR_VERTEX_SHADER, KSPR_EDGE_FRAGMENT_SHADER, "kspr_edge");
        if (edge_prog)
        {
            glUseProgram(edge_prog->id);
            m_kspr_edge_loc_viewport = glGetUniformLocation(edge_prog->id, "u_viewport");
            m_kspr_edge_loc_sprite   = glGetUniformLocation(edge_prog->id, "u_sprite");
            m_kspr_edge_loc_z_ndc    = glGetUniformLocation(edge_prog->id, "u_z_ndc");
            m_kspr_edge_loc_color    = glGetUniformLocation(edge_prog->id, "u_outline_color");
            glUniform1i(m_kspr_edge_loc_sprite, 0);
            glUseProgram(0);
        }
        else
        {
            WARNLOG("GLWorldViewRenderer: kspr_edge shader link failed");
        }

        if (m_kspr_atlas_shader_handle != kInvalidGpuResource)
        {
            const GLProgram* atlas_edge_prog = CreateKsprProgram(m_resource_mapper, m_kspr_atlas_edge_shader_handle,
                KSPR_VERTEX_SHADER, KSPR_ARRAY_EDGE_FRAGMENT_SHADER, "kspr_array_edge");
            if (atlas_edge_prog)
            {
                glUseProgram(atlas_edge_prog->id);
                m_kspr_atlas_edge_loc_viewport = glGetUniformLocation(atlas_edge_prog->id, "u_viewport");
                m_kspr_atlas_edge_loc_sprite   = glGetUniformLocation(atlas_edge_prog->id, "u_sprite");
                m_kspr_atlas_edge_loc_z_ndc    = glGetUniformLocation(atlas_edge_prog->id, "u_z_ndc");
                m_kspr_atlas_edge_loc_color    = glGetUniformLocation(atlas_edge_prog->id, "u_outline_color");
                m_kspr_atlas_edge_loc_layer    = glGetUniformLocation(atlas_edge_prog->id, "u_layer");
                m_kspr_atlas_edge_loc_origin   = glGetUniformLocation(atlas_edge_prog->id, "u_origin");
                glUniform1i(m_kspr_atlas_edge_loc_sprite, 0);
                glUseProgram(0);
            }
            else
            {
                WARNLOG("GLWorldViewRenderer: kspr_array_edge shader link failed");
            }
        }
    }

    SYNCLOG("GLWorldViewRenderer: keeper-sprite shader initialised");

    // Instanced fast path: optional, requires the decode atlas. Failure just
    // leaves the per-sprite path active (handle invalid gates usage in
    // gpu_execute_passes()).
    if (m_kspr_cache.Texture() != kInvalidGpuResource && !init_keeper_sprite_instancing())
        WARNLOG("GLWorldViewRenderer: sprite instancing unavailable, using per-sprite path");

    return true;
}

bool GLWorldViewRenderer::init_keeper_sprite_instancing()
{
    if (!m_resource_mapper) return false;

    const GLProgram* inst_prog = CreateKsprProgram(m_resource_mapper, m_kspr_inst_shader_handle,
        KSPR_INST_VERTEX_SHADER, KSPR_INST_FRAGMENT_SHADER, "kspr_inst");
    if (!inst_prog)
        return false;

    glUseProgram(inst_prog->id);
    m_kspr_inst_loc_viewport = glGetUniformLocation(inst_prog->id, "u_viewport");
    m_kspr_inst_loc_palette_xform = glGetUniformLocation(inst_prog->id, "u_palette_xform");
    glUniform1i(glGetUniformLocation(inst_prog->id, "u_sprite"), 0);  // GL_TEXTURE0
    glUniform1i(glGetUniformLocation(inst_prog->id, "u_clut"),   1);  // GL_TEXTURE1
    glUseProgram(0);

    static const float k_unit_quad[8] = {
        0.0f, 0.0f,
        1.0f, 0.0f,
        0.0f, 1.0f,
        1.0f, 1.0f,
    };
    {
        GpuGeometryBufferDesc desc;
        desc.vertex_stride = 2 * (uint32_t)sizeof(float);
        desc.attribs = { { 0, 2, GpuVertexAttribType::Float, 0 } };
        desc.dynamic = false; // static unit quad, content never changes
        desc.initial_vertex_capacity = sizeof(k_unit_quad);
        desc.debug_name = "kspr_inst_quad";
        m_kspr_inst_quad_geom_handle = m_resource_mapper->RequestCreateGeometryBuffer(desc);
        const GLGeometryBuffer* quad_geom = m_resource_mapper->ResolveGeometryBuffer(m_kspr_inst_quad_geom_handle);
        if (!quad_geom) return false;
        glBindBuffer(GL_ARRAY_BUFFER, quad_geom->vbo);
        glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(k_unit_quad), k_unit_quad);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }

    // Attribute byte offsets, locked to KsprInstance's layout.
    static_assert(sizeof(KsprInstance) == 68, "KsprInstance layout changed -- update attrib offsets");
    constexpr uintptr_t k_inst_off_rect  = 0;   // float[4]
    constexpr uintptr_t k_inst_off_src   = 16;  // float[2]
    constexpr uintptr_t k_inst_off_map   = 24;  // float[4]
    constexpr uintptr_t k_inst_off_misc  = 40;  // layer, clut_v, alpha, z_ndc
    constexpr uintptr_t k_inst_off_flags = 56;  // uint32_t
    constexpr uintptr_t k_inst_off_origin = 60; // float[2]

    {
        GpuGeometryBufferDesc desc;
        desc.vertex_stride = (uint32_t)sizeof(KsprInstance);
        desc.dynamic = true;
        desc.debug_name = "kspr_inst_geom";
        m_kspr_inst_geom_handle = m_resource_mapper->RequestCreateGeometryBuffer(desc);
    }
    const GLGeometryBuffer* quad_geom = m_resource_mapper->ResolveGeometryBuffer(m_kspr_inst_quad_geom_handle);
    const GLGeometryBuffer* inst_geom = m_resource_mapper->ResolveGeometryBuffer(m_kspr_inst_geom_handle);
    if (!quad_geom || !inst_geom) return false;

    glBindVertexArray(inst_geom->vao);
    glBindBuffer(GL_ARRAY_BUFFER, quad_geom->vbo);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, inst_geom->vbo);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(KsprInstance),
                          (void*)k_inst_off_rect);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(KsprInstance),
                          (void*)k_inst_off_src);
    glVertexAttribPointer(3, 4, GL_FLOAT, GL_FALSE, sizeof(KsprInstance),
                          (void*)k_inst_off_misc);
    glVertexAttribIPointer(4, 1, GL_UNSIGNED_INT, sizeof(KsprInstance),
                           (void*)k_inst_off_flags);
    glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, sizeof(KsprInstance),
                          (void*)k_inst_off_map);
    glVertexAttribPointer(6, 2, GL_FLOAT, GL_FALSE, sizeof(KsprInstance),
                          (void*)k_inst_off_origin);
    for (GLuint loc = 1; loc <= 6; ++loc)
    {
        glEnableVertexAttribArray(loc);
        glVertexAttribDivisor(loc, 1);
    }
    glBindVertexArray(0);

    // Instanced depth-fail outline shader
    {
        const GLProgram* inst_outline_prog = CreateKsprProgram(m_resource_mapper, m_kspr_inst_outline_shader_handle,
            KSPR_INST_OUTLINE_VERTEX_SHADER, KSPR_INST_OUTLINE_FRAGMENT_SHADER, "kspr_inst_outline");
        if (inst_outline_prog)
        {
            glUseProgram(inst_outline_prog->id);
            m_kspr_inst_outline_loc_viewport = glGetUniformLocation(inst_outline_prog->id, "u_viewport");
            glUniform1i(glGetUniformLocation(inst_outline_prog->id, "u_sprite"), 0);
            glUseProgram(0);
        }
    }

    // Instanced edge-detect shader -- shares the same vertex shader and VAO
    // as the instanced outline, but uses edge-detection in the fragment shader.
    {
        const GLProgram* inst_edge_prog = CreateKsprProgram(m_resource_mapper, m_kspr_inst_edge_shader_handle,
            KSPR_INST_OUTLINE_VERTEX_SHADER, KSPR_INST_EDGE_FRAGMENT_SHADER, "kspr_inst_edge");
        if (inst_edge_prog)
        {
            glUseProgram(inst_edge_prog->id);
            m_kspr_inst_edge_loc_viewport = glGetUniformLocation(inst_edge_prog->id, "u_viewport");
            glUniform1i(glGetUniformLocation(inst_edge_prog->id, "u_sprite"), 0);
            glUseProgram(0);
        }
    }

    // Outline VAO: same shared unit quad, KsprOutlineInstance layout.
    static_assert(sizeof(KsprOutlineInstance) == 76, "KsprOutlineInstance layout changed -- update attrib offsets");
    constexpr uintptr_t k_outl_off_rect  = 0;   // float[4]
    constexpr uintptr_t k_outl_off_src   = 16;  // float[2]
    constexpr uintptr_t k_outl_off_map   = 24;  // float[4]
    constexpr uintptr_t k_outl_off_lzf   = 40;  // layer, z_ndc, flip
    constexpr uintptr_t k_outl_off_color = 52;  // float[4]
    constexpr uintptr_t k_outl_off_origin = 68; // float[2]

    {
        GpuGeometryBufferDesc desc;
        desc.vertex_stride = (uint32_t)sizeof(KsprOutlineInstance);
        desc.dynamic = true;
        desc.debug_name = "kspr_inst_outline_geom";
        m_kspr_inst_outline_geom_handle = m_resource_mapper->RequestCreateGeometryBuffer(desc);
    }
    const GLGeometryBuffer* outline_geom = m_resource_mapper->ResolveGeometryBuffer(m_kspr_inst_outline_geom_handle);
    if (!outline_geom) return false;

    glBindVertexArray(outline_geom->vao);
    glBindBuffer(GL_ARRAY_BUFFER, quad_geom->vbo);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 2 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, outline_geom->vbo);
    glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, sizeof(KsprOutlineInstance),
                          (void*)k_outl_off_rect);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(KsprOutlineInstance),
                          (void*)k_outl_off_src);
    glVertexAttribPointer(3, 3, GL_FLOAT, GL_FALSE, sizeof(KsprOutlineInstance),
                          (void*)k_outl_off_lzf);
    glVertexAttribPointer(4, 4, GL_FLOAT, GL_FALSE, sizeof(KsprOutlineInstance),
                          (void*)k_outl_off_color);
    glVertexAttribPointer(5, 4, GL_FLOAT, GL_FALSE, sizeof(KsprOutlineInstance),
                          (void*)k_outl_off_map);
    glVertexAttribPointer(6, 2, GL_FLOAT, GL_FALSE, sizeof(KsprOutlineInstance),
                          (void*)k_outl_off_origin);
    for (GLuint loc = 1; loc <= 6; ++loc)
    {
        glEnableVertexAttribArray(loc);
        glVertexAttribDivisor(loc, 1);
    }
    glBindVertexArray(0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);

    SYNCLOG("GLWorldViewRenderer: instanced keeper-sprite path ready");
    return true;
}

/******************************************************************************/

void GLWorldViewRenderer::BeginWorldPass(int w, int h, int vp_x, int vp_y)
{
    ASSERT_GAME_THREAD();

    m_screen_w         = w;
    m_screen_h         = h;
    m_vp_x             = vp_x;
    m_vp_y             = vp_y;
    m_current_bucket   = 0;
    m_world_pass_active = true;
    m_sprite_entry_seq  = 0;
    m_kspr_pass_start   = m_kspr_ir.size();

    gpu_flush();
    m_cmd_vert_start = m_vert_count;

    // Set the vec globals that bucket-list filling code reads
    // (setup_rotate_stuff, fill_in_points_*, etc.) without the software
    // world pass's setup_vecs(), which also points vec_screen/poly_screen
    // at the CPU raster's target -- unnecessary for the GPU path.
    if (w > 0) vec_window_width  = (long)w;
    if (h > 0) vec_window_height = (long)h;
}

/******************************************************************************/

bool GLWorldViewRenderer::append_triangle(int tile_id,
                                           const struct PolyPoint* p0,
                                           const struct PolyPoint* p1,
                                           const struct PolyPoint* p2,
                                           const struct WallTextureRegion* wall_texture,
                                           const uint16_t* prop_depth,
                                           int32_t cam_z0, int32_t cam_z1, int32_t cam_z2,
                                           int32_t wx0, int32_t wy0, int32_t wz0,
                                           int32_t wx1, int32_t wy1, int32_t wz1,
                                           int32_t wx2, int32_t wy2, int32_t wz2)
{
    const int variation  = tile_id / TEXTURE_BLOCKS_COUNT;
    const int tile_local = tile_id % TEXTURE_BLOCKS_COUNT;

    if (!m_world_write_cmds)
        return false;
    if (variation >= 0 && variation < TEXTURE_VARIATIONS_COUNT)
        m_world_write_cmds->used_sets |= 1u << variation;

    const bool has_wall_texture = wall_texture && wall_texture->layer != WallTextureNone;
    int wall_layer = has_wall_texture ? static_cast<int>(wall_texture->layer) : WallTextureNone;
    int wall_attributes = 0;
    bool plain_uv = false;
    bool repeat_u = false;
    int u_period = 1;
    int v_period = 1;
    if (wall_layer > WALL_TEXTURE_MODEL_BASE)
    {
        plain_uv = true;
        wall_attributes = wall_texture->team_colour << 8; // model material flags or glow
        m_world_write_cmds->has_model_meshes = true;
    }
    else if (has_wall_texture)
    {
        if (wall_layer > m_wall_albedo_layers && wall_layer >= WallTextureStandardSideB
            && !HasTerrainMaterial(wall_layer))
            wall_layer = wall_layer >= WallTextureStandardFloorA ? WallTextureNone : WallTextureStandardSide;
        if (m_wall_albedo_layers < WallTextureStandardTop)
        {
            if (wall_layer == WallTextureStandardSide)
                wall_layer = WallTextureReinforcedSide;
            else if (wall_layer == WallTextureStandardTop)
                wall_layer = WallTextureReinforcedTop;
        }
        const bool is_side = wall_layer <= WallTextureReinforcedSide || wall_layer == WallTextureStandardSide
            || (wall_layer >= WallTextureStandardSideB && wall_layer <= WallTextureStandardSideF)
            || (wall_layer >= WallTextureTreasuryWallA && wall_layer <= WallTextureTreasuryWallC)
            || (wall_layer >= WallTextureLairWallA && wall_layer <= WallTextureLairWallD)
            || (wall_layer >= WallTexturePenWallA && wall_layer <= WallTexturePenWallD)
            || wall_layer == WallTexturePermafrostSide || wall_layer == WallTextureBrimstoneSide;
        plain_uv = (wall_layer >= WallTextureWallTorch && wall_layer <= WallTextureGoldDeposit)
            || (wall_layer >= WallTextureTreasuryTrim && wall_layer <= WallTextureTreasuryGoldLarge)
            || (wall_layer >= WallTextureLairWood && wall_layer <= WallTextureLairBed)
            || (wall_layer >= WallTexturePenWood && wall_layer <= WallTexturePenProps)
            || (wall_layer >= WallTexturePanelStandard && wall_layer <= WallTexturePanelFoundry)
            || (wall_layer >= WallTextureBarracksDummy && wall_layer <= WallTextureFoundryFire)
            || (wall_layer >= WallTexturePanelPrison && wall_layer <= WallTexturePanelAlchemy)
            || (wall_layer >= WallTexturePrisonProps && wall_layer <= WallTextureAlchemyCauldron)
            || (wall_layer >= WallTexturePanelArena && wall_layer <= WallTexturePanelTavern)
            || (wall_layer >= WallTextureArenaConnector && wall_layer <= WallTextureTavernOven)
            || (wall_layer >= WallTextureCasino && wall_layer <= WallTextureCasinoLast
                // The Nexus Casino floor spans the slab like the other room floors.
                && !(wall_layer == WallTextureCasino && (wall_texture->team_colour & 128)))
            || wall_layer == WallTextureBridgeWoodMesh || wall_layer == WallTextureBridgeStoneMesh
            || wall_layer == WallTextureObsidianCap || wall_layer == WallTextureObsidianWall;
        // The supplied gateway uses two horizontal repeats. The Nexus
        // portal encodes the whole threshold in the first UV range.
        repeat_u = (wall_layer == WallTextureGatewayFloor && (wall_texture->team_colour & 16) == 0)
            || wall_layer == WallTextureObsidianWall
            || (wall_layer >= WallTexturePanelStandard && wall_layer <= WallTexturePanelFoundry
                && wall_layer != WallTexturePanelConnector)
            || (wall_layer >= WallTexturePanelPrison && wall_layer <= WallTexturePanelAlchemy)
            || (wall_layer >= WallTexturePanelArena && wall_layer <= WallTexturePanelTavern)
            || (wall_layer >= WallTextureTavernTable && wall_layer <= WallTextureTavernOven
                // The Beast Den kit addresses its own atlas through the gate layer.
                && !(wall_layer == WallTextureBeastDenGate && (wall_texture->team_colour & 128)));
        u_period = wall_layer == WallTextureWater || wall_layer == WallTextureLava || wall_layer == WallTextureBlood
            || wall_layer == WallTextureToxic ? WATER_TEXTURE_PERIOD : STL_PER_SLB;
        v_period = is_side ? WALL_TEXTURE_HEIGHT_BANDS : u_period;
        // Four bits for exposed sides, then four for connector corners or
        // face ends, followed by the one-based team colour index.
        const int connectors = m_wall_albedo_layers >= WallTextureStandardConnectorTop ? wall_texture->connectors : 0;
        wall_attributes = wall_texture->exposed_edges | (connectors << 4) | (wall_texture->team_colour << 8);

        if (!m_world_write_cmds->has_depth_tested_terrain)
        {
            m_world_write_cmds->has_depth_tested_terrain =
                (wall_layer >= WallTexturePanelStandard && wall_layer <= WallTexturePanelFoundry)
                || (wall_layer >= WallTexturePanelPrison && wall_layer <= WallTexturePanelAlchemy)
                || (wall_layer >= WallTexturePanelArena && wall_layer <= WallTexturePanelTavern)
                || (wall_layer >= WallTextureArenaFloorMesh && wall_layer <= WallTextureTavernOven)
                || (wall_layer >= WallTextureCasino && wall_layer <= WallTextureCasinoLast)
                || wall_layer == WallTextureObsidianWall || wall_layer == WallTextureObsidianCap;
            m_world_write_cmds->has_gold_deposits |= wall_layer == WallTextureGoldDeposit;
        }
    }

    const struct PolyPoint* pts[3] = { p0, p1, p2 };
    const int32_t cam_z[3]   = { cam_z0, cam_z1, cam_z2 };
    const int32_t world_x[3] = { wx0, wx1, wx2 };
    const int32_t world_y[3] = { wy0, wy1, wy2 };
    const int32_t world_z[3] = { wz0, wz1, wz2 };
#ifdef KFX_BEVY_RENDER
    // Resolve asset-dependent rules here. Only copied values enter the frame.
    auto& triangle = m_world_write_cmds->triangles.emplace_back();
    for (int i = 0; i < 3; ++i)
    {
        const auto& p = *pts[i];
        triangle.corners[i] = { p.X, p.Y, p.U, p.V, p.S, cam_z[i],
            {world_x[i], world_y[i], world_z[i]},
            prop_depth ? int32_t(prop_depth[i]) : int32_t(m_current_bucket) * 16 };
    }
    triangle.width = m_screen_w;
    triangle.height = m_screen_h;
    triangle.last_bucket = BUCKETS_COUNT - 1;
    triangle.variation = variation;
    triangle.tile = tile_local;
    triangle.layer = wall_layer;
    triangle.attributes = wall_attributes;
    triangle.uv = plain_uv ? (repeat_u ? KfxUvMode::RepeatU : KfxUvMode::Plain)
        : !has_wall_texture ? KfxUvMode::Indexed
        : wall_layer == WallTextureRockSide ? KfxUvMode::Rock : KfxUvMode::Surface;
    triangle.column = has_wall_texture && !plain_uv ? wall_texture->column : 0;
    triangle.row = has_wall_texture && !plain_uv ? wall_texture->row : 0;
    triangle.period_u = u_period;
    triangle.period_v = v_period;
#endif
#if !defined(KFX_BEVY_RENDER) || defined(KFX_VERIFY_WORLD)
    std::vector<WorldVertex>& verts_vec = m_world_write_cmds->tile_verts;
    verts_vec.resize((size_t)(m_vert_count + 3));

    // Derive NDC depth from the painter's-algorithm bucket index:
    //   high bi (far away) -> z near +1.0; low bi (close) -> z near -1.0.
    const float z_ndc = 2.0f * (float)m_current_bucket / (float)(BUCKETS_COUNT - 1) - 1.0f;
    const float layer = (float)variation;   // set index; the shader maps it to a layer
    WorldVertex* const verts = verts_vec.data();
    for (int i = 0; i < 3; i++)
    {
        WorldVertex* wv = &verts[m_vert_count + i];
        // X/Y are integer screen pixels (not 16:16 fixed-point).
        wv->x = (float)(pts[i]->X) / (float)m_screen_w * 2.0f - 1.0f;
        wv->y = 1.0f - (float)(pts[i]->Y) / (float)m_screen_h * 2.0f;
        wv->z = prop_depth ? 2.0f * (prop_depth[i] / 16.f) / (BUCKETS_COUNT - 1) - 1.0f : z_ndc;
        // U/V are 16:16 texel coordinates. They can run past the tile (scrolled
        // liquid); the shader wraps them within the tile like the software rasteriser.
        wv->u = (float)pts[i]->U / 65536.0f;
        wv->v = (float)pts[i]->V / 65536.0f;
        // S = shade_intensity<<8; (S>>16) gives shade level 0..62.
        wv->shade = (float)(pts[i]->S >> 16) / 32.0f;
        wv->stl_x = 0.0f;
        wv->stl_y = 0.0f;
        wv->camera_z = (cam_z[i] > 0) ? (float)cam_z[i] : 1.0f;
        wv->atlas_layer = layer;
        wv->wx = (float)world_x[i];
        wv->wy = (float)world_y[i];
        wv->wz = (float)world_z[i];
        wv->tile = (float)tile_local;
        wv->wall_layer = wall_layer;
        wv->wall_attributes = wall_attributes;
        wv->wall_u = wv->wall_v = 0.0f;
        if (plain_uv)
        {
            wv->wall_u = wv->u / 32.f;
            if (repeat_u)
                wv->wall_u *= 2.f;
            wv->wall_v = wv->v / 32.f;
        }
        else if (has_wall_texture)
        {
            wv->wall_u = (wall_texture->column + wv->u / 32.f) / u_period;
            wv->wall_v = (wall_texture->row + wv->v / 32.f) / v_period;
            if (wall_layer == WallTextureRockSide)
            {
                constexpr float inset = 0.5f / 512.f;
                const int variant = wall_texture->row / WALL_TEXTURE_HEIGHT_BANDS;
                const float height = wv->wall_v - variant;
                wv->wall_v = 0.5f * variant + inset + height * (0.5f - 2.f * inset);
            }
        }
    }
#endif
    m_vert_count += 3;
    return true;
}

bool GLWorldViewRenderer::append_frontview_quad(const struct BucketKindTexturedQuad* txquad)
{
    // Mirror draw_texturedquad_block() (engine_render.c) exactly, including
    // its /pixel_size scaling (the reference this was ported from has no
    // such division -- this branch's own draw_texturedquad_block() does,
    // so match it, not the reference).
    struct PolyPoint a, d, b, c;
    a.X = (txquad->texture_x >> 8) / pixel_size;
    a.Y = (txquad->texture_y >> 8) / pixel_size;
    a.U = orient_to_mapU1[txquad->orient] + txquad->texture_scroll.x.val;
    a.V = orient_to_mapV1[txquad->orient] + txquad->texture_scroll.y.val;
    a.S = txquad->shade_intensity0;

    d.X = ((txquad->zoom_x + txquad->texture_x) >> 8) / pixel_size;
    d.Y = (txquad->texture_y >> 8) / pixel_size;
    d.U = orient_to_mapU2[txquad->orient] + txquad->texture_scroll.x.val;
    d.V = orient_to_mapV2[txquad->orient] + txquad->texture_scroll.y.val;
    d.S = txquad->shade_intensity1;

    b.X = ((txquad->zoom_x + txquad->texture_x) >> 8) / pixel_size;
    b.Y = ((txquad->zoom_y + txquad->texture_y) >> 8) / pixel_size;
    b.U = orient_to_mapU3[txquad->orient] + txquad->texture_scroll.x.val;
    b.V = orient_to_mapV3[txquad->orient] + txquad->texture_scroll.y.val;
    b.S = txquad->shade_intensity2;

    c.X = (txquad->texture_x >> 8) / pixel_size;
    c.Y = ((txquad->zoom_y + txquad->texture_y) >> 8) / pixel_size;
    c.U = orient_to_mapU4[txquad->orient] + txquad->texture_scroll.x.val;
    c.V = orient_to_mapV4[txquad->orient] + txquad->texture_scroll.y.val;
    c.S = txquad->shade_intensity3;

    int tile_id;
    switch (txquad->marked_mode)
    {
        case 0:  tile_id = TEXTURE_LAND_MARKED_LAND; break;
        case 1:  tile_id = TEXTURE_LAND_MARKED_GOLD; break;
        default: tile_id = (int)txquad->texture_idx; break;
    }

    bool ok = append_triangle(tile_id, &a, &d, &b);
    ok     &= append_triangle(tile_id, &a, &b, &c);
    return ok;
}

/******************************************************************************/
// Keeper sprites

void GLWorldViewRenderer::SetKeeperSpriteCacheLimits(int32_t max_layers, int32_t budget_layers)
{
    m_kspr_cache.SetLimits(max_layers, budget_layers);
}

void GLWorldViewRenderer::ClearKeeperSpriteAtlas()
{
    DrawCmd cmd;
    cmd.type = DrawCmd::CMD_CLEAR_KSPR_ATLAS;
    m_draw_cmds.push_back(cmd);
    SYNCLOG("GLWorldViewRenderer: CMD_CLEAR_KSPR_ATLAS queued");
}

void GLWorldViewRenderer::UpdateAnimatedTiles()
{
    DrawCmd cmd;
    cmd.type = DrawCmd::CMD_UPDATE_ANIMATED_TILES;
    m_draw_cmds.push_back(cmd);
}

static double to_mib(uint64_t bytes)
{
    return (double)bytes / (1024.0 * 1024.0);
}

void GLWorldViewRenderer::LogMemorySummary() const
{
    if (!m_resource_mapper)
        return;
    const GLMemoryUsage usage = m_resource_mapper->GetMemoryUsage();
    const uint64_t total = usage.asset_bytes + usage.screen_bytes + usage.buffer_bytes;
    const std::string tiles = m_atlas ? " " + m_atlas->Summary() : std::string();
    GLLOG("Video memory in use: %.0f MiB (game assets %.0f MiB, screen %.0f MiB at %dx%d, buffers %.0f MiB). %s%s",
          to_mib(total), to_mib(usage.asset_bytes), to_mib(usage.screen_bytes),
          m_full_screen_w, m_full_screen_h, to_mib(usage.buffer_bytes),
          m_kspr_cache.Summary().c_str(), tiles.c_str());
}

void GLWorldViewRenderer::execute_clear_atlas()
{
    LogMemorySummary();
    m_kspr_cache.Clear();
    if (m_atlas)
        m_atlas->ResetSets();
    m_kspr_clut_remaps.clear();
    m_kspr_clut_used = 1;
    memset(m_kspr_clut_palette_snap, 0, sizeof(m_kspr_clut_palette_snap));
    SYNCDBG(6, "GLWorldViewRenderer: keeper-sprite atlas cleared");
}

void GLWorldViewRenderer::ensure_clut_valid()
{
    if (!m_resource_mapper) return;
    const GLTexture* clut_tex = m_resource_mapper->ResolveTexture(m_kspr_clut_tex_handle);
    if (!clut_tex) return;
    if (memcmp(m_rt_palette, m_kspr_clut_palette_snap, sizeof(m_rt_palette)) == 0) return;

    memcpy(m_kspr_clut_palette_snap, m_rt_palette, sizeof(m_rt_palette));

    // Rebuild identity CLUT row 0: palette[i] for all i.
    uint8_t row[256 * 4];
    for (int i = 0; i < 256; i++) {
        row[i*4+0] = RendererPaletteChannel8(m_rt_palette[i*3+0]);
        row[i*4+1] = RendererPaletteChannel8(m_rt_palette[i*3+1]);
        row[i*4+2] = RendererPaletteChannel8(m_rt_palette[i*3+2]);
        row[i*4+3] = 255;
    }
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, clut_tex->id);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, 256, 1, GL_RGBA, GL_UNSIGNED_BYTE, row);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);  // restore active unit

    // Invalidate all cached remap CLUTs -- they depend on the old palette values.
    m_kspr_clut_remaps.clear();
    m_kspr_clut_used = 1;

    SYNCDBG(6, "GLWorldViewRenderer: CLUT rebuilt (palette changed)");
}

void GLWorldViewRenderer::SubmitKeeperSprite(
    const struct SpriteScale* scale,
    const unsigned char* data, int src_w, int src_h, int32_t content_h,
    unsigned int draw_flags, const unsigned char* remap,
    int32_t sprite_id)
{
    if (src_w <= 0 || src_h <= 0 || src_w > k_kspr_decode_dim || src_h > k_kspr_decode_dim) {
        static int s_dim = 0;
        if (s_dim++ < 20)
            WARNLOG("SubmitKeeperSprite: invalid sprite dimensions %dx%d (max %d) -- dropped",
                    src_w, src_h, k_kspr_decode_dim);
        return;
    }
    // Clamp rather than trust the caller: a bad content_h must not produce
    // rows past the decoded sprite.
    if (content_h <= 0 || content_h > src_h) content_h = src_h;

    struct SpriteScaleAxis ax, ay;
    sprite_scale_axis(scale->frame_x, scale->frame_src_w, scale->frame_dst_w, scale->window_w,
                      scale->content_x, src_w, &ax);
    sprite_scale_axis(scale->frame_y, scale->frame_src_h, scale->frame_dst_h, scale->window_h,
                      scale->content_y, content_h, &ay);
    if (ax.dst_len <= 0 || ay.dst_len <= 0) return;

    IRWorldKeeperSpriteCmd cmd;
    cmd.dst_x         = ax.dst_start;
    cmd.dst_y         = ay.dst_start;
    cmd.dst_w         = ax.dst_len;
    cmd.dst_h         = ay.dst_len;
    cmd.phase_x       = ax.phase;
    cmd.phase_y       = ay.phase;
    cmd.step_x        = ax.step;
    cmd.step_y        = ay.step;
    cmd.src_w         = src_w;
    cmd.src_h         = src_h;
    cmd.content_h     = content_h;
    cmd.draw_flags    = draw_flags;
    cmd.data          = data;
    cmd.remap_enabled = (remap != nullptr) ? 1 : 0;
    if (cmd.remap_enabled)
        memcpy(cmd.remap_table, remap, sizeof(cmd.remap_table));
    cmd.z_ndc         = m_current_sprite_z;
    cmd.owner         = (int8_t)RendererGetCurrentSpriteOwner();
    cmd.wants_outline = (int8_t)RendererGetCurrentSpriteWantsOutline();
    cmd.sprite_id     = sprite_id;
    cmd.sort_key      = m_current_sprite_sort_key;
    if (m_capturing_cursor)
        m_cursor_kspr_ir.push_back(cmd);
    else
        m_kspr_ir.push_back(cmd);
}

bool GLWorldViewRenderer::resolve_kspr_cache(int32_t sprite_id, const unsigned char* data,
                                             int src_w, int src_h, KsprCacheRef* out)
{
    if (!m_resource_mapper || m_kspr_atlas_shader_handle == kInvalidGpuResource
        || m_resource_mapper->ResolveTexture(m_kspr_clut_tex_handle) == nullptr)
        return false;
    return m_kspr_cache.Lookup(sprite_id, data, src_w, src_h, out);
}

float GLWorldViewRenderer::resolve_clut_v(const unsigned char* remap)
{
    // Row 0 = identity (non-remapped sprites).
    float clut_v = 0.5f / (float)k_clut_rows;
    if (!m_resource_mapper) return clut_v;
    const GLTexture* clut_tex = m_resource_mapper->ResolveTexture(m_kspr_clut_tex_handle);
    if (!remap || !clut_tex)
        return clut_v;
    for (size_t i = 0; i < m_kspr_clut_remaps.size(); ++i)
    {
        if (memcmp(m_kspr_clut_remaps[i].data(), remap, 256) == 0)
            return (float(i + 1) + 0.5f) / (float)k_clut_rows;
    }
    if (m_kspr_clut_used >= k_clut_rows)
        return clut_v;  // CLUT full: identity fallback (wrong colour, no crash)

    const int row_idx = m_kspr_clut_used++;
    uint8_t row_data[256 * 4];
    for (int ci = 0; ci < 256; ci++) {
        int ri = remap[ci];
        row_data[ci*4+0] = RendererPaletteChannel8(m_rt_palette[ri*3+0]);
        row_data[ci*4+1] = RendererPaletteChannel8(m_rt_palette[ri*3+1]);
        row_data[ci*4+2] = RendererPaletteChannel8(m_rt_palette[ri*3+2]);
        row_data[ci*4+3] = 255;
    }
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, clut_tex->id);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, row_idx, 256, 1,
                    GL_RGBA, GL_UNSIGNED_BYTE, row_data);
    glBindTexture(GL_TEXTURE_2D, 0);
    glActiveTexture(GL_TEXTURE0);
    std::array<uint8_t, 256> remap_copy;
    memcpy(remap_copy.data(), remap, remap_copy.size());
    m_kspr_clut_remaps.push_back(remap_copy);
    return (float(row_idx) + 0.5f) / (float)k_clut_rows;
}

void GLWorldViewRenderer::BeginWorldSpriteCapture(int32_t bucket_idx)
{
    if (!m_initialized || m_world_write_cmds == nullptr)
        return;
    if (bucket_idx >= BUCKETS_COUNT)
        bucket_idx = BUCKETS_COUNT - 1;
    else if (bucket_idx < 0)
        bucket_idx = 0;
    // Biased half a bucket closer to the camera so sprites always pass the
    // depth test against same-bucket ground polygons.
    m_current_sprite_z = 2.0f * ((float)bucket_idx - 0.5f) / (float)(BUCKETS_COUNT - 1) - 1.0f;
    m_current_sprite_sort_key = ((uint64_t)bucket_idx << 32) | m_sprite_entry_seq++;
}

void GLWorldViewRenderer::BeginCursorCapture()
{
    ASSERT_GAME_THREAD();
    m_capturing_cursor = true;
    m_current_sprite_z = -1.0f;
    m_current_sprite_sort_key = 0;
}

void GLWorldViewRenderer::EndCursorCapture()
{
    ASSERT_GAME_THREAD();
    m_capturing_cursor = false;
}

void GLWorldViewRenderer::append_keeper_sprite_instance(const IRWorldKeeperSpriteCmd& cmd)
{
    if (cmd.src_w <= 0 || cmd.src_h <= 0 ||
        cmd.src_w > k_kspr_decode_dim || cmd.src_h > k_kspr_decode_dim)
        return;
    if (cmd.dst_w <= 0 || cmd.dst_h <= 0)
        return;

    const bool additive = (cmd.draw_flags & Lb_SPRITE_ALPHA_ADDITIVE) != 0;
    const unsigned char* remap = cmd.remap_enabled ? cmd.remap_table : nullptr;
    const bool use_remap = remap && (cmd.draw_flags & Lb_SPRITE_REMAP) && !additive;

    KsprCacheRef ref;
    if (!resolve_kspr_cache(cmd.sprite_id, cmd.data, cmd.src_w, cmd.src_h, &ref))
    {
        // Atlas full: flush what we have so painter's order holds, then draw
        // this one sprite through the legacy per-sprite path.
        flush_keeper_sprite_instances();
        DrawKeeperSpriteGL(cmd);
        return;
    }

    float clut_v = 0.5f / (float)k_clut_rows;
    if (use_remap)
        clut_v = resolve_clut_v(remap);

    const float alpha = draw_flags_source_weight(cmd.draw_flags);

    KsprInstance inst;
    inst.rect[0]  = (float)cmd.dst_x;
    inst.rect[1]  = (float)cmd.dst_y;
    inst.rect[2]  = (float)cmd.dst_w;
    inst.rect[3]  = (float)cmd.dst_h;
    inst.src[0]   = (float)cmd.src_w;
    inst.src[1]   = (float)cmd.content_h;
    inst.map[0]   = (float)cmd.phase_x;
    inst.map[1]   = (float)cmd.phase_y;
    inst.map[2]   = (float)cmd.step_x;
    inst.map[3]   = (float)cmd.step_y;
    inst.layer    = (float)ref.layer;
    inst.origin[0] = (float)ref.x;
    inst.origin[1] = (float)ref.y;
    inst.clut_v   = clut_v;
    inst.alpha    = alpha;
    inst.z_ndc    = cmd.z_ndc;
    inst.flags    = ((cmd.draw_flags & Lb_SPRITE_FLIP_HORIZ) ? 1u : 0u)
                  | (additive ? 2u : 0u);
    push_keeper_sprite_instance(inst, false);
    if (additive && ref.darkens)
    {
        inst.flags |= 4u;
        push_keeper_sprite_instance(inst, true);
    }

    // Depth-fail outline pass
    if (g_renderer_settings.creature_outline_mode != RENDERER_OUTLINE_NONE && !additive && cmd.wants_outline
        && (m_kspr_inst_outline_shader_handle != kInvalidGpuResource || m_kspr_inst_edge_shader_handle != kInvalidGpuResource))
    {
        // Resolve owner -> player colour index -> linear RGB from the palette.
        float oc_r = 0.9f, oc_g = 0.9f, oc_b = 0.9f;
        if (cmd.owner >= 0)
        {
            unsigned char color_idx = get_player_color_idx((PlayerNumber)cmd.owner);
            if (color_idx < 9)
            {
                uint8_t pal_idx = player_room_colours[color_idx];
                oc_r = (float)RendererPaletteChannel8(m_rt_palette[pal_idx * 3 + 0]) / 255.0f;
                oc_g = (float)RendererPaletteChannel8(m_rt_palette[pal_idx * 3 + 1]) / 255.0f;
                oc_b = (float)RendererPaletteChannel8(m_rt_palette[pal_idx * 3 + 2]) / 255.0f;
            }
        }
        KsprOutlineInstance o;
        memcpy(o.rect, inst.rect, sizeof(o.rect));
        memcpy(o.src,  inst.src,  sizeof(o.src));
        memcpy(o.map,  inst.map,  sizeof(o.map));
        o.layer    = (float)ref.layer;
        o.origin[0] = (float)ref.x;
        o.origin[1] = (float)ref.y;
        // Push the outline slightly farther from the camera so it only appears
        // when the sprite is meaningfully behind geometry, not at tile edges
        // where depth values are nearly equal (avoids stray corner pixels).
        o.z_ndc    = cmd.z_ndc + 0.002f;
        o.flip     = (cmd.draw_flags & Lb_SPRITE_FLIP_HORIZ) ? 1.0f : 0.0f;
        o.color[0] = oc_r;
        o.color[1] = oc_g;
        o.color[2] = oc_b;
        o.color[3] = g_renderer_settings.creature_outline_alpha;
        m_kspr_outline_instances.push_back(o);
    }
}

void GLWorldViewRenderer::push_keeper_sprite_instance(const KsprInstance& inst, bool darken)
{
    m_kspr_instances.push_back(inst);
    if (m_kspr_instance_runs.empty() || m_kspr_instance_runs.back().darken != darken)
        m_kspr_instance_runs.push_back({0, darken});
    m_kspr_instance_runs.back().count++;
}

void GLWorldViewRenderer::flush_keeper_sprite_instances()
{
    if (m_kspr_instances.empty() && m_kspr_outline_instances.empty())
        return;
    if (!m_resource_mapper) return;

    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);
    // Premultiplied alpha: the shader outputs (rgb*a, a) for normal sprites
    // and (rgb, 0) for additive glow, so one blend mode covers both.
    glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);

    {
        const GLTexture* clut_tex = m_resource_mapper->ResolveTexture(m_kspr_clut_tex_handle);
        const GLTexture* sprite_array = m_resource_mapper->ResolveTexture(m_kspr_cache.Texture());
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, clut_tex ? clut_tex->id : 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D_ARRAY, sprite_array ? sprite_array->id : 0);
    }

    // Depth-fail outline pass first
    if (!m_kspr_outline_instances.empty())
    {
        const bool use_edge = (g_renderer_settings.creature_outline_mode == RENDERER_OUTLINE_EDGE);
        GpuResourceHandle prog_handle = use_edge ? m_kspr_inst_edge_shader_handle : m_kspr_inst_outline_shader_handle;
        GLint  vloc = use_edge ? m_kspr_inst_edge_loc_viewport : m_kspr_inst_outline_loc_viewport;
        const GLProgram* prog = m_resource_mapper->ResolveProgram(prog_handle);
        const GLGeometryBuffer* outline_geom = m_resource_mapper->ResolveGeometryBuffer(m_kspr_inst_outline_geom_handle);
        if (prog && outline_geom)
        {
            glDepthFunc(GL_GREATER);
            glUseProgram(prog->id);
            glUniform2f(vloc, (float)m_draw_screen_w, (float)m_draw_screen_h);
            glBindVertexArray(outline_geom->vao);
            glBindBuffer(GL_ARRAY_BUFFER, outline_geom->vbo);
            glBufferData(GL_ARRAY_BUFFER,
                         (GLsizeiptr)(m_kspr_outline_instances.size() * sizeof(KsprOutlineInstance)),
                         m_kspr_outline_instances.data(), GL_STREAM_DRAW);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4,
                                  (GLsizei)m_kspr_outline_instances.size());
        }
    }

    if (!m_kspr_instances.empty())
    {
        const GLProgram* prog = m_resource_mapper->ResolveProgram(m_kspr_inst_shader_handle);
        const GLGeometryBuffer* inst_geom = m_resource_mapper->ResolveGeometryBuffer(m_kspr_inst_geom_handle);
        if (prog && inst_geom)
        {
            glDepthFunc(GL_LEQUAL);
            glUseProgram(prog->id);
            glUniform2f(m_kspr_inst_loc_viewport,
                        (float)m_draw_screen_w, (float)m_draw_screen_h);
            glUniformMatrix3fv(m_kspr_inst_loc_palette_xform, 1, GL_TRUE, &m_rt_palette_xform.m[0][0]);
            glBindVertexArray(inst_geom->vao);
            glBindBuffer(GL_ARRAY_BUFFER, inst_geom->vbo);
            // Runs keep submission order; a darken run subtracts from what is already drawn.
            size_t first = 0;
            for (const KsprInstanceRun& run : m_kspr_instance_runs)
            {
                glBlendEquation(run.darken ? GL_FUNC_REVERSE_SUBTRACT : GL_FUNC_ADD);
                glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(run.count * sizeof(KsprInstance)),
                             m_kspr_instances.data() + first, GL_STREAM_DRAW);
                glDrawArraysInstanced(GL_TRIANGLE_STRIP, 0, 4, (GLsizei)run.count);
                first += run.count;
            }
            glBlendEquation(GL_FUNC_ADD);
        }
    }

    glDepthFunc(GL_LEQUAL);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
    glBindVertexArray(0);
    glUseProgram(0);

    m_kspr_instances.clear();
    m_kspr_instance_runs.clear();
    m_kspr_outline_instances.clear();
}

int GLWorldViewRenderer::render_keepersprite_gpu(const IRWorldKeeperSpriteCmd& cmd)
{
    const unsigned char* data = cmd.data;
    const int src_w = cmd.src_w;
    const int src_h = cmd.src_h;
    int32_t content_h = cmd.content_h;
    const unsigned int draw_flags = cmd.draw_flags;
    const unsigned char* remap = cmd.remap_enabled ? cmd.remap_table : nullptr;
    const float z_ndc = cmd.z_ndc;
    const int sprite_owner = (int)cmd.owner;
    const int sprite_wants_outline = (int)cmd.wants_outline;
    const int32_t sprite_id = cmd.sprite_id;
    // No mapper, no run.
    if (!m_resource_mapper) return 1;
    const GLProgram* kspr_prog = m_resource_mapper->ResolveProgram(m_kspr_shader_handle);
    const GLTexture* kspr_sprite_tex = m_resource_mapper->ResolveTexture(m_kspr_sprite_tex_handle);
    const GLGeometryBuffer* kspr_geom = m_resource_mapper->ResolveGeometryBuffer(m_kspr_geom_handle);
    if (!kspr_prog || !kspr_sprite_tex || !kspr_geom || m_palette_tex_handle == kInvalidGpuResource) {
        m_resource_mapper->ReportSkippedDraw(!kspr_prog ? m_kspr_shader_handle
                                             : !kspr_sprite_tex ? m_kspr_sprite_tex_handle
                                             : !kspr_geom ? m_kspr_geom_handle
                                             : m_palette_tex_handle, "creature sprite draws");
        return 1;
    }
    const GLProgram* kspr_glow_prog = m_resource_mapper->ResolveProgram(m_kspr_glow_shader_handle);
    const GLProgram* kspr_atlas_glow_prog = m_resource_mapper->ResolveProgram(m_kspr_atlas_glow_shader_handle);
    const GLProgram* kspr_atlas_prog = m_resource_mapper->ResolveProgram(m_kspr_atlas_shader_handle);
    const GLTexture* kspr_sprite_array = m_resource_mapper->ResolveTexture(m_kspr_cache.Texture());
    const GLTexture* kspr_clut_tex = m_resource_mapper->ResolveTexture(m_kspr_clut_tex_handle);
    const GLProgram* kspr_outline_prog = m_resource_mapper->ResolveProgram(m_kspr_outline_shader_handle);
    const GLProgram* kspr_atlas_outline_prog = m_resource_mapper->ResolveProgram(m_kspr_atlas_outline_shader_handle);
    const GLProgram* kspr_edge_prog = m_resource_mapper->ResolveProgram(m_kspr_edge_shader_handle);
    const GLProgram* kspr_atlas_edge_prog = m_resource_mapper->ResolveProgram(m_kspr_atlas_edge_shader_handle);
    if (src_w <= 0 || src_h <= 0 || src_w > k_kspr_decode_dim || src_h > k_kspr_decode_dim) {
        static int s_dim = 0;
        if (s_dim++ < 20)
            WARNLOG("render_keepersprite_gpu: invalid sprite dimensions %dx%d (max %d) -- dropped",
                    src_w, src_h, k_kspr_decode_dim);
        return 1;
    }
    if (cmd.dst_w <= 0 || cmd.dst_h <= 0) return 1;
    if (content_h <= 0 || content_h > src_h) content_h = src_h;

    const bool additive = (draw_flags & Lb_SPRITE_ALPHA_ADDITIVE) != 0;
    const bool use_remap = remap && (draw_flags & Lb_SPRITE_REMAP) && !additive;
    KsprCacheRef cache_ref{ -1, 0, 0, false };
    const int atlas_layer = resolve_kspr_cache(sprite_id, data, src_w, src_h, &cache_ref) ? cache_ref.layer : -1;

    float clut_v = 0.5f / (float)k_clut_rows;
    if (atlas_layer >= 0 && use_remap && kspr_clut_tex)
        clut_v = resolve_clut_v(remap);

    const float vx0 = (float)cmd.dst_x, vy0 = (float)cmd.dst_y;
    const float vw  = (float)cmd.dst_w, vh  = (float)cmd.dst_h;
    const float mpx = (float)cmd.phase_x, mpy = (float)cmd.phase_y;
    const float msx = (float)cmd.step_x,  msy = (float)cmd.step_y;
    const float sw  = (float)src_w, sh = (float)content_h;
    const float flip = (draw_flags & Lb_SPRITE_FLIP_HORIZ) ? 1.0f : 0.0f;

    float sv[6][11] = {
        { vx0,      vy0,      0.0f, 0.0f, mpx, mpy, msx, msy, sw, sh, flip },
        { vx0 + vw, vy0,      vw,   0.0f, mpx, mpy, msx, msy, sw, sh, flip },
        { vx0 + vw, vy0 + vh, vw,   vh,   mpx, mpy, msx, msy, sw, sh, flip },
        { vx0,      vy0,      0.0f, 0.0f, mpx, mpy, msx, msy, sw, sh, flip },
        { vx0 + vw, vy0 + vh, vw,   vh,   mpx, mpy, msx, msy, sw, sh, flip },
        { vx0,      vy0 + vh, 0.0f, vh,   mpx, mpy, msx, msy, sw, sh, flip },
    };
    glBindBuffer(GL_ARRAY_BUFFER, kspr_geom->vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(sv), nullptr, GL_DYNAMIC_DRAW);
    glBufferSubData(GL_ARRAY_BUFFER, 0, sizeof(sv), sv);

    const float alpha = draw_flags_source_weight(draw_flags);

    // Draws the black pixels of the glow quad just drawn, subtracted.
    auto draw_glow_darken_pass = [](GLint loc_darken) {
        glUniform1i(loc_darken, 1);
        glBlendEquation(GL_FUNC_REVERSE_SUBTRACT);
        glDrawArrays(GL_TRIANGLES, 0, 6);
        glBlendEquation(GL_FUNC_ADD);
    };

    // Additive glow
    const bool use_glow_atlas    = additive && atlas_layer >= 0 && kspr_atlas_glow_prog;
    const bool use_glow_fallback = additive && atlas_layer <  0 && kspr_glow_prog;
    const GLenum blend_dfactor = additive ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA;

    glBindVertexArray(kspr_geom->vao);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_FALSE);
    glEnable(GL_BLEND);

    // ── Depth-fail outline pass ──────────────────────────────────────
    // Draws a flat owner-colour silhouette only where the sprite is BEHIND
    // geometry (GL_GREATER depth test). The normal draw below then paints
    // over the visible portion with GL_LEQUAL, leaving the outline only
    // peeking out from behind walls/columns.
    const bool wants_outline = sprite_wants_outline != 0;
    if (g_renderer_settings.creature_outline_mode != RENDERER_OUTLINE_NONE && !additive && wants_outline)
    {
        // Resolve owner -> player colour index -> linear RGB from the palette.
        float oc_r = 0.9f, oc_g = 0.9f, oc_b = 0.9f;
        if (sprite_owner >= 0)
        {
            unsigned char color_idx = get_player_color_idx((PlayerNumber)sprite_owner);
            if (color_idx < 9)
            {
                uint8_t pal_idx = player_room_colours[color_idx];
                oc_r = (float)RendererPaletteChannel8(m_rt_palette[pal_idx * 3 + 0]) / 255.0f;
                oc_g = (float)RendererPaletteChannel8(m_rt_palette[pal_idx * 3 + 1]) / 255.0f;
                oc_b = (float)RendererPaletteChannel8(m_rt_palette[pal_idx * 3 + 2]) / 255.0f;
            }
        }
        const float oc_a = g_renderer_settings.creature_outline_alpha;

        glDepthFunc(GL_GREATER);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

        // Push the outline slightly farther from the camera so it only appears
        // when the sprite is meaningfully behind geometry, not at tile edges
        // where depth values are nearly equal (avoids stray corner pixels).
        const float outline_z = z_ndc + 0.002f;

        const bool use_edge = (g_renderer_settings.creature_outline_mode == RENDERER_OUTLINE_EDGE);

        if (atlas_layer >= 0)
        {
            // Select edge vs silhouette shader for the atlas path.
            const GLProgram* prog = use_edge ? kspr_atlas_edge_prog : kspr_atlas_outline_prog;
            GLint  loc_vp  = use_edge ? m_kspr_atlas_edge_loc_viewport   : m_kspr_atlas_outline_loc_viewport;
            GLint  loc_z   = use_edge ? m_kspr_atlas_edge_loc_z_ndc      : m_kspr_atlas_outline_loc_z_ndc;
            GLint  loc_lay = use_edge ? m_kspr_atlas_edge_loc_layer      : m_kspr_atlas_outline_loc_layer;
            GLint  loc_col = use_edge ? m_kspr_atlas_edge_loc_color      : m_kspr_atlas_outline_loc_color;
            GLint  loc_org = use_edge ? m_kspr_atlas_edge_loc_origin     : m_kspr_atlas_outline_loc_origin;
            if (prog && kspr_sprite_array)
            {
                // Atlas path: texture already cached in kspr_sprite_array.
                glUseProgram(prog->id);
                glUniform2f(loc_vp, (float)m_draw_screen_w, (float)m_draw_screen_h);
                glUniform1f(loc_z,    outline_z);
                glUniform1f(loc_lay,  (float)atlas_layer);
                glUniform2f(loc_org,  (float)cache_ref.x, (float)cache_ref.y);
                glUniform4f(loc_col,  oc_r, oc_g, oc_b, oc_a);
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D_ARRAY, kspr_sprite_array->id);
                glDrawArrays(GL_TRIANGLES, 0, 6);
            }
        }
        else
        {
            // Fallback path: decode + upload now so the outline has pixel data.
            // The normal draw below will re-use the already-uploaded texture.
            const GLProgram* prog = use_edge ? kspr_edge_prog : kspr_outline_prog;
            GLint  loc_vp  = use_edge ? m_kspr_edge_loc_viewport   : m_kspr_outline_loc_viewport;
            GLint  loc_z   = use_edge ? m_kspr_edge_loc_z_ndc      : m_kspr_outline_loc_z_ndc;
            GLint  loc_col = use_edge ? m_kspr_edge_loc_color      : m_kspr_outline_loc_color;
            if (prog)
            {
                decode_keeper_rle(kspr_decode_buf, data, src_w, src_h);
                if (use_remap)
                {
                    for (int oy = 0; oy < src_h; ++oy) {
                        uint8_t* orow = kspr_decode_buf + oy * k_kspr_decode_dim * 2;
                        for (int ox = 0; ox < src_w; ++ox)
                            if (orow[ox * 2 + 1] != 0) orow[ox * 2] = remap[orow[ox * 2]];
                    }
                }
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, kspr_sprite_tex->id);
                glPixelStorei(GL_UNPACK_ROW_LENGTH, k_kspr_decode_dim);
                glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, src_w, src_h,
                                GL_RG, GL_UNSIGNED_BYTE, kspr_decode_buf);
                glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);

                glUseProgram(prog->id);
                glUniform2f(loc_vp, (float)m_draw_screen_w, (float)m_draw_screen_h);
                glUniform1f(loc_z,    outline_z);
                glUniform4f(loc_col,  oc_r, oc_g, oc_b, oc_a);
                glDrawArrays(GL_TRIANGLES, 0, 6);
            }
        }

        glDepthFunc(GL_LEQUAL); // restore for normal draw below
    }

    if (atlas_layer >= 0) {
        if (use_glow_atlas) {
            // Additive glow via atlas: no CLUT/palette needed, glow math in shader.
            glUseProgram(kspr_atlas_glow_prog->id);
            glUniform2f(m_kspr_atlas_glow_loc_viewport, (float)m_draw_screen_w, (float)m_draw_screen_h);
            glUniform1f(m_kspr_atlas_glow_loc_z_ndc, z_ndc);
            glUniform1f(m_kspr_atlas_glow_loc_layer, (float)atlas_layer);
            glUniform2f(m_kspr_atlas_glow_loc_origin, (float)cache_ref.x, (float)cache_ref.y);
            glUniformMatrix3fv(m_kspr_atlas_glow_loc_palette_xform, 1, GL_TRUE, &m_rt_palette_xform.m[0][0]);
            glUniform1i(m_kspr_atlas_glow_loc_darken, 0);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D_ARRAY, kspr_sprite_array ? kspr_sprite_array->id : 0);
            glBlendFunc(GL_ONE, GL_ONE);
        } else {
            // Normal or remapped sprite via atlas + CLUT.
            glUseProgram(kspr_atlas_prog->id);
            glUniform2f(m_kspr_atlas_loc_viewport, (float)m_draw_screen_w, (float)m_draw_screen_h);
            glUniform1f(m_kspr_atlas_loc_alpha, alpha);
            glUniform1f(m_kspr_atlas_loc_z_ndc, z_ndc);
            glUniform1f(m_kspr_atlas_loc_layer, (float)atlas_layer);
            glUniform2f(m_kspr_atlas_loc_origin, (float)cache_ref.x, (float)cache_ref.y);
            glUniform1f(m_kspr_atlas_loc_clut_v, clut_v);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, kspr_clut_tex ? kspr_clut_tex->id : 0);
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D_ARRAY, kspr_sprite_array ? kspr_sprite_array->id : 0);
            glBlendFunc(GL_SRC_ALPHA, blend_dfactor);
        }
        glDrawArrays(GL_TRIANGLES, 0, 6);
        if (use_glow_atlas)
            draw_glow_darken_pass(m_kspr_atlas_glow_loc_darken);
        glDisable(GL_BLEND);
        glBindVertexArray(0);
        glUseProgram(0);
        return 1;
    }

    // Atlas miss/full/unknown-id: decode into the reusable single texture.
    // If the outline block above already decoded + uploaded the sprite
    // (fallback-path outline), skip the redundant decode/upload here.
    const bool outline_uploaded = g_renderer_settings.creature_outline_mode != RENDERER_OUTLINE_NONE
                                   && !additive
                                   && wants_outline
                                   && atlas_layer < 0
                                   && (kspr_outline_prog || kspr_edge_prog);
    if (!outline_uploaded)
    {
        decode_keeper_rle(kspr_decode_buf, data, src_w, src_h);
        if (use_remap)
        {
            for (int y = 0; y < src_h; ++y) {
                uint8_t* row = kspr_decode_buf + y * k_kspr_decode_dim * 2;
                for (int x = 0; x < src_w; ++x)
                    if (row[x * 2 + 1] != 0) row[x * 2] = remap[row[x * 2]];
            }
        }
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, kspr_sprite_tex->id);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, k_kspr_decode_dim);
        glTexSubImage2D(GL_TEXTURE_2D, 0, 0, 0, src_w, src_h,
                        GL_RG, GL_UNSIGNED_BYTE, kspr_decode_buf);
        glPixelStorei(GL_UNPACK_ROW_LENGTH, 0);
    }

    if (use_glow_fallback)
    {
        // Pure additive blend: adds the glow RGB delta to the framebuffer.
        glUseProgram(kspr_glow_prog->id);
        glUniform2f(m_kspr_glow_loc_viewport, (float)m_draw_screen_w, (float)m_draw_screen_h);
        glUniform1f(m_kspr_glow_loc_z_ndc,    z_ndc);
        glUniformMatrix3fv(m_kspr_glow_loc_palette_xform, 1, GL_TRUE, &m_rt_palette_xform.m[0][0]);
        glUniform1i(m_kspr_glow_loc_darken, 0);
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, kspr_sprite_tex->id);
        glBlendFunc(GL_ONE, GL_ONE);
    }
    else
    {
        glUseProgram(kspr_prog->id);
        glUniform2f(m_kspr_loc_viewport, (float)m_draw_screen_w, (float)m_draw_screen_h);
        glUniform1f(m_kspr_loc_alpha,    alpha);
        glUniform1f(m_kspr_loc_z_ndc,    z_ndc);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_2D, ResolvePaletteTexId());
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, kspr_sprite_tex->id);
        glBlendFunc(GL_SRC_ALPHA, blend_dfactor);
    }

    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (use_glow_fallback)
        draw_glow_darken_pass(m_kspr_glow_loc_darken);

    glDisable(GL_BLEND);
    glBindVertexArray(0);
    glUseProgram(0);
    return 1;
}

void GLWorldViewRenderer::DrawKeeperSpriteGL(const IRWorldKeeperSpriteCmd& cmd)
{
    ASSERT_RENDER_THREAD();
    render_keepersprite_gpu(cmd);
}

void GLWorldViewRenderer::DrawCursorKeeperSprites()
{
    ASSERT_RENDER_THREAD();
    if (m_rt_cursor_kspr_ir.empty())
        return;
    ensure_clut_valid();

    const int saved_draw_w = m_draw_screen_w;
    const int saved_draw_h = m_draw_screen_h;
    const float saved_z    = m_current_sprite_z;

    // Cursor sprites are full-screen (mouse coords, not 3D-viewport-relative)
    // and must always render on top -- force full-window size/near-z before
    // drawing, same as develop's DrawCursorKeeperSprites().
    m_draw_screen_w    = m_full_screen_w;
    m_draw_screen_h    = m_full_screen_h;
    m_current_sprite_z = -1.0f;

    glViewport(0, 0, m_full_screen_w, m_full_screen_h);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);

    for (const IRWorldKeeperSpriteCmd& cmd : m_rt_cursor_kspr_ir)
        append_keeper_sprite_instance(cmd);
    flush_keeper_sprite_instances();

    glDepthMask(GL_TRUE);

    m_draw_screen_w    = saved_draw_w;
    m_draw_screen_h    = saved_draw_h;
    m_current_sprite_z = saved_z;
}

void GLWorldViewRenderer::gpu_flush()
{
    if (!m_initialized || m_vert_count <= m_cmd_vert_start)
        return;

    // Record the current tile batch as a deferred draw command. No GL calls
    // are issued here — everything is replayed in GPURenderNow().
    DrawCmd cmd;
    cmd.type       = DrawCmd::CMD_TILES;
    cmd.vert_start = m_cmd_vert_start;
    cmd.vert_count = m_vert_count - m_cmd_vert_start;
    m_draw_cmds.push_back(cmd);
    m_cmd_vert_start = m_vert_count;
}

void GLWorldViewRenderer::FlipBuffers()
{
    ASSERT_GAME_THREAD();
    // The render thread has finished with the old vectors, so reuse their storage.
    m_rt_draw_cmds.swap(m_draw_cmds);
    m_rt_kspr_ir.swap(m_kspr_ir);
    m_rt_cursor_kspr_ir.swap(m_cursor_kspr_ir);
    m_rt_shadow_cmds.swap(m_shadow_cmds);
    m_rt_portal_mist.swap(m_portal_mist);
    m_portal_mist.clear();
    m_rt_kit_time = m_kit_time;
    m_rt_corridor_lights.swap(m_corridor_lights);
    m_corridor_lights.clear();
    m_draw_cmds.clear();
    m_kspr_ir.clear();
    m_cursor_kspr_ir.clear();
    m_shadow_cmds.clear();
    m_rt_lens_cmd    = std::move(m_lens_cmd);
    m_lens_cmd = IRWorldLensCmd{};
    m_rt_screen_w  = m_screen_w;
    m_rt_screen_h  = m_screen_h;
    m_rt_vp_x      = m_vp_x;
    m_rt_vp_y      = m_vp_y;
    m_rt_wall_albedo = m_wall_albedo;
    for (auto& atlas : m_models)
        atlas.rt_handle = atlas.handle;
    m_rt_lair_albedo = m_lair_albedo;

    uint8_t palette[768] = {};
    if (m_palette_data)
        memcpy(palette, m_palette_data, sizeof(palette));
    if (memcmp(palette, m_rt_palette, sizeof(palette)) != 0)
    {
        memcpy(m_rt_palette, palette, sizeof(m_rt_palette));
        m_rt_palette_xform = PaletteTransformFit(engine_palette, m_rt_palette);
    }

    // Snapshot the lightmap only when the world shader will sample it.
    if (g_renderer_settings.lighting_mode == RENDERER_LIGHTING_MODERN && !m_rt_draw_cmds.empty())
        memcpy(m_rt_lightmap, game.lish.subtile_lightness, sizeof(m_rt_lightmap));

    m_vert_count     = 0;
    m_cmd_vert_start = 0;
}

/******************************************************************************/

void GLWorldViewRenderer::GPURenderNow(const WorldCommandBuffers& cmds)
{
    ASSERT_RENDER_THREAD();

    m_world_pass_active = false;

    if (!m_initialized)
    {
        m_rt_draw_cmds.clear();
        m_cmd_vert_start = 0;
        return;
    }

    if (m_rt_draw_cmds.empty())
        return;

    const int vp_y_gl = m_full_screen_h - m_rt_vp_y - m_rt_screen_h;
    m_rt_used_sets = cmds.used_sets;
    if (m_atlas)
        m_atlas->EnsureSets(m_rt_used_sets);
    gpu_execute_passes(m_rt_vp_x, vp_y_gl, m_rt_screen_w, m_rt_screen_h, cmds);
}

void GLWorldViewRenderer::upload_lightmap()
{
    constexpr size_t row_bytes = k_lightmap_w * sizeof(uint16_t);
    int first_row = 0;
    int end_row = k_lightmap_h;
    if (m_lightmap_uploaded)
    {
        // Compare against the data actually submitted to GL, including after frames were skipped.
        const auto row_matches = [&](int row) {
            const size_t offset = row * k_lightmap_w;
            return std::memcmp(m_rt_lightmap + offset, m_uploaded_lightmap + offset, row_bytes) == 0;
        };
        while (first_row < end_row && row_matches(first_row))
            ++first_row;
        if (first_row == end_row)
            return;
        while (end_row > first_row + 1 && row_matches(end_row - 1))
            --end_row;
    }

    const size_t offset = first_row * k_lightmap_w;
    const int row_count = end_row - first_row;
    glPixelStorei(GL_UNPACK_ALIGNMENT, 2);
    glTexSubImage2D(GL_TEXTURE_2D, 0, 0, first_row, k_lightmap_w, row_count,
                    GL_RED_INTEGER, GL_UNSIGNED_SHORT, m_rt_lightmap + offset);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
    std::memcpy(m_uploaded_lightmap + offset, m_rt_lightmap + offset, row_count * row_bytes);
    m_lightmap_uploaded = true;
}

void GLWorldViewRenderer::gpu_execute_passes(int vp_x, int vp_y_gl, int screen_w, int screen_h,
                                             const WorldCommandBuffers& cmds)
{
    KFX_ZONE_COLOR("GLWorldViewRenderer::gpu_execute_passes", KFX_COLOR_RENDER_GPU);
    KFX_GPU_ZONE("World Draw");

    m_draw_screen_w = screen_w;
    m_draw_screen_h = screen_h;

    m_kspr_cache.BeginFrame();

    ensure_clut_valid();  // identity row 0 must exist before any sprite draws

    if (!m_resource_mapper) return;
    const GLGeometryBuffer* const world_geom = m_resource_mapper->ResolveGeometryBuffer(m_geom_handle);
    const GLuint world_shader_id = ResolveShaderId(m_shader_handle);
    const GLTexture* const lightmap_tex = m_resource_mapper->ResolveTexture(m_lightmap_tex_handle);
    if (!world_geom || !world_shader_id || !lightmap_tex) return;

    glViewport(vp_x, vp_y_gl, screen_w, screen_h);
    glUseProgram(world_shader_id);
    glBindVertexArray(world_geom->vao);

    glUniform1i(m_loc_lamp_count, int(m_rt_corridor_lights.size() / 12));
    if (!m_rt_corridor_lights.empty())
    {
        glUniform3f(m_loc_lamp_view, vp_x, vp_y_gl + screen_h, (BUCKETS_COUNT - 1) * BUCKETS_STEP);
        glUniform4fv(m_loc_lamp_anchors, int(m_rt_corridor_lights.size() / 4), m_rt_corridor_lights.data());
    }
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LEQUAL);
    glDepthMask(GL_TRUE);

    const GLTexture* wall_albedo = m_rt_wall_albedo != kInvalidGpuResource
        ? m_resource_mapper->ResolveTexture(m_rt_wall_albedo) : nullptr;
    bool model_albedo = false;
    for (size_t i = 0; i < m_models.size(); ++i)
    {
        auto& atlas = m_models[i];
        const auto* texture = atlas.rt_handle != kInvalidGpuResource
            ? m_resource_mapper->ResolveTexture(atlas.rt_handle) : nullptr;
        glUniform1i(atlas.available, texture != nullptr);
        if (!texture)
            continue;
        model_albedo = true;
        glActiveTexture(i ? GL_TEXTURE7 : GL_TEXTURE5);
        glBindTexture(GL_TEXTURE_2D_ARRAY, texture->id);
        if (!atlas.mipmapped)
        {
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            atlas.mipmapped = true;
            GLLOG("Loaded %d creature model textures at %dpx", texture->array_layers, i ? 1024 : 512);
        }
    }
    const GLTexture* lair_albedo = m_rt_lair_albedo != kInvalidGpuResource
        ? m_resource_mapper->ResolveTexture(m_rt_lair_albedo) : nullptr;
    const bool has_models = (model_albedo || lair_albedo) && cmds.has_model_meshes;
    const bool use_mesh_depth = has_models || (wall_albedo && wall_albedo->array_layers >= WallTexturePanelConnector
        && (cmds.has_depth_tested_terrain || (cmds.has_gold_deposits && wall_albedo->array_layers >= WallTextureLava)));

    glUniform1i(m_loc_wall_albedo_available, wall_albedo != nullptr);
    if (wall_albedo)
    {
        glActiveTexture(GL_TEXTURE4);
        glBindTexture(GL_TEXTURE_2D_ARRAY, wall_albedo->id);
        if (!m_wall_albedo_mipmapped)
        {
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            m_wall_albedo_mipmapped = true;
            GLLOG("Loaded full-color terrain surface textures");
        }
        glUniform1f(m_loc_kit_time, m_rt_kit_time);
        glUniform1f(m_loc_water_time, static_cast<float>(SDL_GetTicks() * 0.001));
        glUniformMatrix3fv(m_loc_wall_colour_matrix, 1, GL_TRUE, &m_rt_palette_xform.m[0][0]);
        const auto& offset = m_rt_palette_xform.offset;
        glUniform3f(m_loc_wall_colour_offset, offset[0] / 63.f, offset[1] / 63.f, offset[2] / 63.f);
    }

    glUniform1i(m_loc_lair_albedo_available, lair_albedo != nullptr);
    if (lair_albedo)
    {
        glActiveTexture(GL_TEXTURE6);
        glBindTexture(GL_TEXTURE_2D_ARRAY, lair_albedo->id);
        if (!m_lair_albedo_mipmapped)
        {
            glGenerateMipmap(GL_TEXTURE_2D_ARRAY);
            glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            m_lair_albedo_mipmapped = true;
            GLLOG("Loaded %d creature lair material layers", lair_albedo->array_layers);
        }
    }
    if (!wall_albedo && (model_albedo || lair_albedo))
    {
        glUniformMatrix3fv(m_loc_wall_colour_matrix, 1, GL_TRUE, &m_rt_palette_xform.m[0][0]);
        const auto& offset = m_rt_palette_xform.offset;
        glUniform3f(m_loc_wall_colour_offset, offset[0] / 63.f, offset[1] / 63.f, offset[2] / 63.f);
    }

    bool atlas_bound       = false;  // tile atlas array bound to GL_TEXTURE0

    glActiveTexture(GL_TEXTURE2);
    glBindTexture(GL_TEXTURE_2D, lightmap_tex->id);
    if (g_renderer_settings.lighting_mode == RENDERER_LIGHTING_MODERN)
        upload_lightmap();

    // Bind fade table to unit 3 unconditionally — the sampler must always
    // reference a valid texture even when darkness_mode != PALETTE.
    if (m_fade_tex_handle != kInvalidGpuResource)
    {
        glActiveTexture(GL_TEXTURE3);
        glBindTexture(GL_TEXTURE_2D, ResolveFadeTexId());
    }

    glActiveTexture(GL_TEXTURE0);  // restore default active texture unit

    // Bind palette once for the entire pass — it never changes mid-frame.
    glActiveTexture(GL_TEXTURE1);
    glBindTexture(GL_TEXTURE_2D, ResolvePaletteTexId());

    // Both queues use exactly the same OpenGL resource bindings. The
    // callback is synchronous so no context or GL handles enter the ECS.
    auto submit = [&](KfxRenderOp op, const WorldVertex* data, int32_t first, int32_t count) {
        if (op == KfxRenderOp::UploadVertices)
        {
            glBindBuffer(GL_ARRAY_BUFFER, world_geom->vbo);
            glBufferData(GL_ARRAY_BUFFER, GLsizeiptr(count) * sizeof(WorldVertex), data, GL_STREAM_DRAW);
        }
        else if (op == KfxRenderOp::DrawTriangles)
        {
            if (!atlas_bound)
            {
                GLuint atlas_tex = 0;
                if (m_atlas && m_atlas->IsInitialized() && m_resource_mapper)
                {
                    const GLTexture* const tex = m_resource_mapper->ResolveTexture(m_atlas->GetAtlasTextureArray());
                    atlas_tex = tex ? tex->id : 0;
                }
                glActiveTexture(GL_TEXTURE0);
                glBindTexture(GL_TEXTURE_2D, 0);
                glBindTexture(GL_TEXTURE_2D_ARRAY, atlas_tex);
                glUniform1f(m_loc_missing_tile, (atlas_tex == 0) ? 1.0f : 0.0f);
                if (m_atlas)
                    glUniform1iv(m_loc_set_layer, TEXTURE_VARIATIONS_COUNT, m_atlas->SetLayerTable());
                atlas_bound = true;
                if (m_tile_filter_applied != g_renderer_settings.tile_filter)
                {
                    const GLint filter = (g_renderer_settings.tile_filter == RENDERER_FILTER_LINEAR)
                                        ? GL_LINEAR : GL_NEAREST;
                    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MIN_FILTER, filter);
                    glTexParameteri(GL_TEXTURE_2D_ARRAY, GL_TEXTURE_MAG_FILTER, filter);
                    m_tile_filter_applied = g_renderer_settings.tile_filter;
                }
            }
            glDepthFunc(use_mesh_depth ? GL_LEQUAL : GL_ALWAYS);
            glDrawArrays(GL_TRIANGLES, first, count);
        }
        else if (op == KfxRenderOp::ClearAtlas)
        {
            // Tile sets lose their layers here; give this frame's sets layers
            // again and re-upload the table before the next tile draw.
            execute_clear_atlas();
            if (m_atlas)
                m_atlas->EnsureSets(m_rt_used_sets);
            glUseProgram(world_shader_id);
            glBindVertexArray(world_geom->vao);
            atlas_bound = false;
        }
        else if (op == KfxRenderOp::AnimateTiles)
        {
            if (m_atlas)
                m_atlas->UpdateAnimatedTiles();
        }
    };
#ifdef KFX_BEVY_RENDER
    const KfxRenderInput frame = {
        cmds.triangles.data(), cmds.triangles.size(), m_rt_draw_cmds.data(), m_rt_draw_cmds.size(),
#ifdef KFX_VERIFY_WORLD
        cmds.tile_verts.data(), cmds.tile_verts.size()
#else
        nullptr, 0
#endif
    };
    const int32_t result = kfx_world_render(m_rust_world, &frame, &submit,
        [](void* ctx, KfxRenderOp op, const WorldVertex* data, int32_t first, int32_t count) noexcept {
            (*static_cast<decltype(submit)*>(ctx))(op, data, first, count);
        });
    if (result != 0)
    {
        GLERR("Rust world rejected frame, status/vertex %d", result);
    }
    else
    {
        ++m_rust_frames;
        m_rust_vertices += cmds.triangles.size() * 3;
    }
#else
    submit(KfxRenderOp::UploadVertices, cmds.tile_verts.data(), 0, int32_t(cmds.tile_verts.size()));
    for (const auto& cmd : m_rt_draw_cmds)
    {
        if (cmd.type == DrawCmd::CMD_TILES)
            submit(KfxRenderOp::DrawTriangles, nullptr, cmd.vert_start, cmd.vert_count);
        else if (cmd.type == DrawCmd::CMD_CLEAR_KSPR_ATLAS)
            submit(KfxRenderOp::ClearAtlas, nullptr, 0, 0);
        else if (cmd.type == DrawCmd::CMD_UPDATE_ANIMATED_TILES)
            submit(KfxRenderOp::AnimateTiles, nullptr, 0, 0);
    }
#endif

    glDepthFunc(GL_LEQUAL);

    // ── Creature shadows  ───────────────────────────────────────────────
    draw_shadows_gpu();
    glUseProgram(world_shader_id);
    glBindVertexArray(world_geom->vao);

    // Composite turbulent wisps from back to front against the opaque
    // depth buffer. Never write smoke depths over creatures or scenery.
    if (!m_rt_portal_mist.empty() && wall_albedo)
    {
        glUniform3f(m_loc_mist_view,screen_w,screen_h,(BUCKETS_COUNT-1)*BUCKETS_STEP);
        glEnable(GL_BLEND);
        glBlendFunc(GL_ONE,GL_ONE_MINUS_SRC_ALPHA);
        glDepthMask(GL_FALSE);
        for (size_t first=0; first<m_rt_portal_mist.size(); first+=64*8)
        {
            const auto count = (GLsizei)std::min<size_t>(64,(m_rt_portal_mist.size()-first)/8);
            glUniform4fv(m_loc_mist,2*count,m_rt_portal_mist.data()+first);
            glDrawArraysInstanced(GL_TRIANGLE_STRIP,0,4,count);
        }
        glDepthMask(GL_TRUE);
        glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
        glDisable(GL_BLEND);
        glUniform3f(m_loc_mist_view,0,0,0);
    }

    // ── Keeper sprites ────────────────────────────────────────────────────────
    // Scissor-clip to the world viewport so sprites can't bleed into the
    // sidebar region -- without it the GPU still rasterises (and
    // alpha-blends) sprites behind the sidebar UI.
    {
        bool any_sprites = false;
        for (const auto& cmd : m_rt_draw_cmds)
            if (cmd.type == DrawCmd::CMD_IR_KEEPER_SPRITES) { any_sprites = true; break; }

        if (any_sprites)
        {
            glEnable(GL_SCISSOR_TEST);
            glScissor(vp_x, vp_y_gl, screen_w, screen_h);
            glBindVertexArray(0);
            glUseProgram(0);

            auto sort_range = [&](const DrawCmd& cmd) -> const std::vector<int>& {
                m_kspr_sorted_idx.clear();
                const int end = cmd.sprite_ir_start + cmd.sprite_ir_count;
                for (int i = cmd.sprite_ir_start; i < end; ++i)
                    m_kspr_sorted_idx.push_back(i);
                std::stable_sort(m_kspr_sorted_idx.begin(), m_kspr_sorted_idx.end(),
                                 [this](int a, int b) {
                                     // Far buckets first; within a bucket, keep submission
                                     // order to match the software bucket walk.
                                     const uint64_t ka = m_rt_kspr_ir[a].sort_key;
                                     const uint64_t kb = m_rt_kspr_ir[b].sort_key;
                                     if ((ka >> 32) != (kb >> 32))
                                         return (ka >> 32) > (kb >> 32);
                                     return (uint32_t)ka < (uint32_t)kb;
                                 });
                return m_kspr_sorted_idx;
            };

            const bool use_instancing = (m_kspr_inst_shader_handle != kInvalidGpuResource)
                                      && (m_kspr_cache.Texture() != kInvalidGpuResource);
            if (use_instancing)
            {
                m_kspr_instances.clear();
                for (const auto& cmd : m_rt_draw_cmds)
                {
                    if (cmd.type != DrawCmd::CMD_IR_KEEPER_SPRITES) continue;
                    for (int i : sort_range(cmd))
                        append_keeper_sprite_instance(m_rt_kspr_ir[i]);
                }
                flush_keeper_sprite_instances();
            }
            else
            {
                for (const auto& cmd : m_rt_draw_cmds)
                {
                    if (cmd.type != DrawCmd::CMD_IR_KEEPER_SPRITES) continue;
                    for (int i : sort_range(cmd))
                        DrawKeeperSpriteGL(m_rt_kspr_ir[i]);
                }
            }

            glDisable(GL_SCISSOR_TEST);
            glUseProgram(world_shader_id);
            glBindVertexArray(world_geom->vao);
            // Sprite pass leaves unit 1 bound to m_kspr_clut_tex. The tile
            // shader samples unit 1 as the 256x1 palette -- restore it so a
            // subsequent CMD_TILES batch (front view after iso, etc.)
            // doesn't sample the wrong row of the CLUT.
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_2D, ResolvePaletteTexId());
            glActiveTexture(GL_TEXTURE0);
        }
    }

    glBindVertexArray(0);
    glUseProgram(0);
    glActiveTexture(GL_TEXTURE0);
    glDepthMask(GL_TRUE);
    glDisable(GL_DEPTH_TEST);
    glViewport(0, 0, m_full_screen_w, m_full_screen_h);

    m_rt_draw_cmds.clear();
    m_rt_kspr_ir.clear();
    m_rt_shadow_cmds.clear();
    m_cmd_vert_start = 0;
}

/******************************************************************************/

void GLWorldViewRenderer::DrawIsometricView()
{
    if (!m_initialized)
    {
        ERRORLOG("GLWorldViewRenderer asked to draw ISO but not initialised — frame dropped");
        return;
    }
    if (!m_world_write_cmds)
        return;

    const auto& lights = *get_corridor_lights();
    m_portal_mist.resize(lights.mist_count * 8);
    if (lights.mist_count)
        memcpy(m_portal_mist.data(), lights.mist, lights.mist_count * sizeof(lights.mist[0]));
    m_kit_time = lights.kit_time;
    m_corridor_lights.assign(lights.anchors, lights.anchors + lights.count * 12);

    render_fade_tables = pixmap.fade_tables;
    render_ghost        = pixmap.ghost;
    render_alpha        = (unsigned char *)&alpha_sprite_table;

    union {
        struct BasicQ *b;
        struct BucketKindPolygonStandard *polygonStandard;
        struct BucketKindPropTriangle *propTriangle;
        struct BucketKindPolygonNearFP *polygonNearFP;
        struct BucketKindTexturedMeshTriangle *perspectiveMesh;
        struct BucketKindJontySprite *jontySprite;
        struct BucketKindCreatureShadow *creatureShadow;
        struct BucketKindRoomFlag *roomFlag;
        struct BucketKindFloatingGoldText *floatingGoldText;
        struct BucketKindCreatureStatus *creatureStatus;
        struct BucketKindSlabSelector *slabSelector;
    } item;
    struct Camera *cam;

    for (long bucket_num = BUCKETS_COUNT - 1; bucket_num > 0; bucket_num--)
    {
        m_current_bucket = (int)bucket_num;

        for (item.b = buckets[bucket_num]; item.b != NULL; item.b = item.b->next)
        {
            switch (item.b->kind)
            {
            case QK_PolygonStandard: // All textured polygons for isometric and 'far' textures in 1st person view
                if (!m_wall_albedo_checked && item.polygonStandard->wall_texture.layer != WallTextureNone)
                    load_wall_albedo();
                if (item.polygonStandard->wall_texture.layer == WallTextureWallTorch
                    && !HasTerrainMaterial(WallTextureWallTorch))
                    break;
                append_triangle(item.polygonStandard->block,
                                &item.polygonStandard->vertex_first,
                                &item.polygonStandard->vertex_second,
                                &item.polygonStandard->vertex_third,
                                &item.polygonStandard->wall_texture);
                break;
            case QK_PropTriangle:
            {
                const auto* prop = item.propTriangle;
                const WallTextureRegion material = {prop->layer, 0, 0, 0, 0, prop->team_colour};
                append_triangle(0, &prop->point[0], &prop->point[1], &prop->point[2], &material, prop->depth);
                break;
            }
            case QK_TexturedMeshTriangle:
            {
                const auto* triangle = item.perspectiveMesh;
                const struct XYZ empty[3] = {};
                const auto* world = triangle->material.layer >= WallTextureCeilingRock
                    && triangle->material.layer <= WallTexturePanelFoundry ? triangle->world : empty;
                const auto* camera_depth = triangle->affine ? nullptr : triangle->depth;
                uint16_t render_depth[3];
                for (int i = 0; i < 3; ++i)
                    render_depth[i] = std::min<int>(triangle->depth[i] + triangle->depth_bias, UINT16_MAX);
                append_triangle(0, &triangle->point[0], &triangle->point[1], &triangle->point[2],
                    &triangle->material, render_depth, camera_depth ? camera_depth[0] : 0,
                    camera_depth ? camera_depth[1] : 0, camera_depth ? camera_depth[2] : 0,
                    world[0].x, world[0].y, world[0].z, world[1].x, world[1].y, world[1].z,
                    world[2].x, world[2].y, world[2].z);
                break;
            }
            case QK_JontySprite:
                if (item.jontySprite->replacement_mesh)
                    break;
                draw_jonty_mapwho(item.jontySprite, item.jontySprite->wall_torch_mesh
                    && HasTerrainMaterial(WallTextureWallTorch));
                break;
            case QK_JontyISOSprite:
                cam = get_local_active_camera();
                if (cam != NULL)
                {
                    if (cam->view_mode == PVM_IsoWibbleView || cam->view_mode == PVM_IsoStraightView) {
                        draw_jonty_mapwho(item.jontySprite, false);
                    }
                }
                break;
            case QK_CreatureShadow:
            {
                int32_t draw_idx;
                const unsigned char* data;
                int src_w, src_h;
                if (resolve_keepersprite_draw_data(item.creatureShadow->anim_sprite,
                        (short)item.creatureShadow->angle, item.creatureShadow->current_frame,
                        &draw_idx, &data, &src_w, &src_h, nullptr))
                {
                    append_shadow_quad(item.creatureShadow, draw_idx, data, src_w, src_h);
                }
                break;
            }
            case QK_RoomFlagBottomPole: // Room-flag pole
            {
                const float ndc_z = 2.0f * ((float)m_current_bucket - 0.5f) / (float)(BUCKETS_COUNT - 1) - 1.0f;
                RendererSetWorldOverlayFlat(ndc_z);
                draw_engine_room_flagpole(item.roomFlag);
                RendererClearWorldOverlayFlat();
                break;
            }
            case QK_RoomFlagStatusBox: // Room-flag top status box
            {
                const float ndc_z = 2.0f * ((float)m_current_bucket - 0.5f) / (float)(BUCKETS_COUNT - 1) - 1.0f;
                RendererSetWorldOverlayFlat(ndc_z);
                draw_engine_room_flag_top(item.roomFlag);
                RendererClearWorldOverlayFlat();
                break;
            }
            case QK_FloatingGoldText: // Floating gold/damage/experience numbers
            {
                const float ndc_z = 2.0f * ((float)m_current_bucket - 0.5f) / (float)(BUCKETS_COUNT - 1) - 1.0f;
                RendererSetWorldOverlayFlat(ndc_z);
                draw_engine_number(item.floatingGoldText);
                RendererClearWorldOverlayFlat();
                break;
            }
            case QK_CreatureStatus: // Health-flower/anger/state icon above a creature.
            {
                const float ndc_z = 2.0f * ((float)m_current_bucket - 0.5f) / (float)(BUCKETS_COUNT - 1) - 1.0f;
                RendererSetWorldOverlay(ndc_z);
                draw_status_sprites(item.creatureStatus->x, item.creatureStatus->y, item.creatureStatus->thing);
                RendererClearWorldOverlay();
                break;
            }

            case QK_PolygonNearFP:
                append_triangle(item.polygonNearFP->block,
                                &item.polygonNearFP->vertex_first,
                                &item.polygonNearFP->vertex_second,
                                &item.polygonNearFP->vertex_third);
                break;

            case QK_SlabSelector: // Selection outline box for placing/digging slabs
            {
                // fudge the position of the slab selector to look more like CPU
                const float true_bucket = (float)m_current_bucket + 2.0f;
                const float ndc_z = 2.0f * (true_bucket - 0.5f) / (float)(BUCKETS_COUNT - 1) - 1.0f;
                RendererSetWorldOverlay(ndc_z);
                draw_clipped_line(item.slabSelector->p.X, item.slabSelector->p.Y,
                                  item.slabSelector->p.U, item.slabSelector->p.V,
                                  item.slabSelector->p.S);
                RendererClearWorldOverlay();
                break;
            }

            default:
                break;
            }
        }
    }

    gpu_flush();


    {
        const int ir_count = (int)(m_kspr_ir.size() - m_kspr_pass_start);
        if (ir_count > 0)
        {
            DrawCmd cmd;
            cmd.type            = DrawCmd::CMD_IR_KEEPER_SPRITES;
            cmd.sprite_ir_start = (int)m_kspr_pass_start;
            cmd.sprite_ir_count = ir_count;
            m_draw_cmds.push_back(cmd);
            m_kspr_pass_start = m_kspr_ir.size();
        }
    }
}

void GLWorldViewRenderer::DrawFrontView(struct Camera* cam)
{
    if (!m_initialized)
        return;
    if (!m_world_write_cmds)
        return;

    render_fade_tables = pixmap.fade_tables;
    render_ghost        = pixmap.ghost;
    render_alpha        = (unsigned char *)&alpha_sprite_table;

    for (long bucket_num = BUCKETS_COUNT - 1; bucket_num >= 0; bucket_num--)
    {
        m_current_bucket = (int)bucket_num;
        const float ndc_z = 2.0f * ((float)m_current_bucket - 0.5f) / (float)(BUCKETS_COUNT - 1) - 1.0f;
        for (struct BasicQ* b = buckets[bucket_num]; b != NULL; b = b->next)
        {
            if (b->kind == QK_TextureQuad)
                append_frontview_quad((const struct BucketKindTexturedQuad*)b);
            else if (b->kind == QK_JontySprite)
                draw_fastview_mapwho(cam, (struct BucketKindJontySprite*)b);
            else if (b->kind == QK_JontyISOSprite)
                draw_iso_only_fastview_mapwho(cam, (struct BucketKindJontySprite*)b);
            else if (b->kind == QK_PolygonNearFP)
            {
                const struct BucketKindPolygonNearFP* p = (const struct BucketKindPolygonNearFP*)b;
                append_triangle((int)p->block, &p->vertex_first, &p->vertex_second, &p->vertex_third);
            }
            else if (b->kind == QK_PolygonStandard)
            {
                const struct BucketKindPolygonStandard* p = (const struct BucketKindPolygonStandard*)b;
                append_triangle((int)p->block, &p->vertex_first, &p->vertex_second, &p->vertex_third);
            }
            else if (b->kind == QK_SlabSelector) // Selection outline box for placing/digging slabs
            {
                const struct BucketKindSlabSelector* p = (const struct BucketKindSlabSelector*)b;
                RendererSetWorldOverlay(ndc_z);
                draw_clipped_line(p->p.X, p->p.Y, p->p.U, p->p.V, p->p.S);
                RendererClearWorldOverlay();
            }
            else if (b->kind == QK_CreatureStatus) // Health-flower/anger/state icon above a creature
            {
                const struct BucketKindCreatureStatus* p = (const struct BucketKindCreatureStatus*)b;
                RendererSetWorldOverlayFlat(ndc_z);
                draw_status_sprites(p->x, p->y, p->thing);
                RendererClearWorldOverlayFlat();
            }
            else if (b->kind == QK_FloatingGoldText) // Floating gold/damage/experience numbers
            {
                RendererSetWorldOverlayFlat(ndc_z);
                draw_engine_number((struct BucketKindFloatingGoldText*)b);
                RendererClearWorldOverlayFlat();
            }
            else if (b->kind == QK_RoomFlagBottomPole) // Room-flag pole
            {
                RendererSetWorldOverlayFlat(ndc_z);
                draw_engine_room_flagpole((struct BucketKindRoomFlag*)b);
                RendererClearWorldOverlayFlat();
            }
            else if (b->kind == QK_RoomFlagStatusBox) // Room-flag top status box
            {
                RendererSetWorldOverlayFlat(ndc_z);
                draw_engine_room_flag_top((struct BucketKindRoomFlag*)b);
                RendererClearWorldOverlayFlat();
            }
        }
    }

    gpu_flush();
    {
        const int ir_count = (int)(m_kspr_ir.size() - m_kspr_pass_start);
        if (ir_count > 0)
        {
            DrawCmd cmd;
            cmd.type            = DrawCmd::CMD_IR_KEEPER_SPRITES;
            cmd.sprite_ir_start = (int)m_kspr_pass_start;
            cmd.sprite_ir_count = ir_count;
            m_draw_cmds.push_back(cmd);
            m_kspr_pass_start = m_kspr_ir.size();
        }
    }
}
