/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file engine_render.c
 *     Rendering the 3D view functions.
 * @par Purpose:
 *     Functions for displaying drawlist elements on screen.
 * @par Comment:
 *     None.
 * @author   Tomasz Lis
 * @date     20 Mar 2009 - 20 May 2011
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "kfx/renderer/RendererManager.h"
#include "kfx/renderer/RendererSettings.h" // g_renderer_settings.creature_outline_class_mask
#include "kfx/renderer/SpriteScale.h"
#include <stddef.h>
#include <stdlib.h>

#include "engine_render.h"
#include "engine_buckets.h"
#include "globals.h"

#include "bflib_basics.h"
#include "bflib_dernc.h"
#include "bflib_fileio.h"
#include "bflib_math.h"
#include "bflib_planar.h"
#include "bflib_render.h"
#include "bflib_sprite.h"
#include "bflib_video.h"
#include "bflib_vidraw.h"
#include "config_creature.h"
#include "config_effects.h"
#include "config_magic.h"
#include "config_players.h"
#include "config_settings.h"
#include "config_spritecolors.h"
#include "config_terrain.h"
#include "config_keeperfx.h"
#include "kfx/ui/sidebar_tab_icons.h"
#include "nexus_casino.h"
#include "creature_graphics.h"
#include "creature_models.h"
#include "kfx/rust_bridge.h"
#include "creature_states_tortr.h"
#include "creature_states_prisn.h"
#include "creature_instances.h"
#include "creature_states.h"
#include "creature_states_combt.h"
#include "creature_states_gardn.h"
#include "creature_states_lair.h"
#include "creature_states_mood.h"
#include "custom_sprites.h"
#include "cursor_tag.h"
#include "engine_arrays.h"
#include "engine_camera.h"
#include "engine_lenses.h"
#include "engine_redraw.h"
#include "engine_textures.h"
#include "local_camera.h"
#include "local_hand.h"
#include "bflib_datetm.h"
#include "thing_creature.h"
#include "thing_doors.h"
#include "thing_effects.h"
#include "power_hand.h"
#include "observer.h"
#include "local_possession.h"
#include "map_utils.h"
#include "front_simple.h"
#include "frontend.h"
#include "game_heap.h"
#include "game_lghtshdw.h"
#include "gui_draw.h"
#include "keeperfx.hpp"
#include "kjm_input.h"
#include "player_instances.h"
#include "roomspace_input.h"
#include "map_columns.h"
#include "room_data.h"
#include "room_lair.h"
#include "room_entrance.h"
#include "room_mesh.h"
#include "room_arena.h"
#include "slab_data.h"
#include "sprites.h"
#include "thing_stats.h"
#include "thing_corpses.h"
#include "thing_list.h"
#include "thing_traps.h"
#include "vidfade.h"
#include "vidmode.h"

#include <math.h>
#include <float.h>
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif

#define TO_FIXED(x)    ((x) << 16)
#define FROM_FIXED(x)    ((x) >> 16)
#define ABYSS_WALL_RENDER_HEIGHT 6
#define ABYSS_WALL_TOP_BRIGHTNESS 70
#define ABYSS_WALL_BOTTOM_BRIGHTNESS 0
#define ABYSS_LAVA_SCROLL_SPEED 0.75f
#define ABYSS_WATER_SCROLL_SPEED 2.25f
#define ABYSS_LIQUID_SCROLL_CYCLE 128.0f

// QKinds enum, BasicQ, and all BucketKind* item structs moved to
// engine_buckets.h so GLWorldViewRenderer can walk the same
// buckets[] list (included above). buckets[] itself stays defined here
// (below), only extern-declared there.

struct MinMax;
struct Camera;
struct PlayerInfo;

/* Corner slot holding the ceiling vertex. Slots 0..COLUMN_STACK_HEIGHT belong to the
   cubes of a column and the abyss walls own the slots above them, so the ceiling needs
   a slot of its own past both. Sharing slot COLUMN_STACK_HEIGHT with the cubes made a
   column with every cube filled draw its top face and topmost side at ceiling height. */
#define ENGINE_COL_CEILING_CORNER (COLUMN_STACK_HEIGHT + ABYSS_WALL_RENDER_HEIGHT + 3)

struct EngineCol {
    struct EngineCoord cors[ENGINE_COL_CEILING_CORNER + 1];
};

struct SideOri {
    unsigned char back_texture_index;
    unsigned char top_texture_index;
    unsigned char front_texture_index;
    unsigned char bottom_texture_index;
};

/******************************************************************************/
static const struct SideOri sideoris[] = {
    { 0,  1,  2,  3},
    { 0,  0,  3,  2},
    { 1,128,  2,  1},
    { 0,  3,128,  2},
    { 3,  0,  1,  0},
    { 3,  2,  1,  0},
    {128, 3,  0,  1},
    { 2,  0,  1,  2},
    { 3,  0,  0,  1},
    { 0,  3,  2,128},
};

long const x_offs[] =  { 0, 1, 1, 0};
long const y_offs[] =  { 0, 0, 1, 1};
long const x_step1[] = { 0,-1, 0, 1};
long const y_step1[] = { 1, 0,-1, 0};
long const x_step2[] = { 1, 0,-1, 0};
long const y_step2[] = { 0, 1, 0,-1};
long const orient_table_xflip[] =  {0, 0, 1, 1};
long const orient_table_yflip[] =  {0, 1, 1, 0};
long const orient_table_rotate[] = {0, 1, 0, 1};
long const orient_to_mapU1[] = { 0x00, 0x1F0000, 0x1F0000, 0x00 };
long const orient_to_mapU2[] = { 0x1F0000, 0x1F0000, 0x00, 0x00 };
long const orient_to_mapU3[] = { 0x1F0000, 0x00, 0x00, 0x1F0000 };
long const orient_to_mapU4[] = { 0x00, 0x00, 0x1F0000, 0x1F0000 };
long const orient_to_mapV1[] = { 0x00, 0x00, 0x1F0000, 0x1F0000 };
long const orient_to_mapV2[] = { 0x00, 0x1F0000, 0x1F0000, 0x00 };
long const orient_to_mapV3[] = { 0x1F0000, 0x1F0000, 0x00, 0x00 };
long const orient_to_mapV4[] = { 0x1F0000, 0x00, 0x00, 0x1F0000 };

unsigned char const height_masks[] = {
  0, 1, 2, 2, 3, 3, 3, 3,
  4, 4, 4, 4, 4, 4, 4, 4,
  5, 5, 5, 5, 5, 5, 5, 5,
  5, 5, 5, 5, 5, 5, 5, 5,
  6, 6, 6, 6, 6, 6, 6, 6,
  6, 6, 6, 6, 6, 6, 6, 6,
  6, 6, 6, 6, 6, 6, 6, 6,
  6, 6, 6, 6, 6, 6, 6, 6,
  7, 7, 7, 7, 7, 7, 7, 7,
  7, 7, 7, 7, 7, 7, 7, 7,
  7, 7, 7, 7, 7, 7, 7, 7,
  7, 7, 7, 7, 7, 7, 7, 7,
  7, 7, 7, 7, 7, 7, 7, 7,
  7, 7, 7, 7, 7, 7, 7, 7,
  7, 7, 7, 7, 7, 7, 7, 7,
  7, 7, 7, 7, 7, 7, 7, 7,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
  8, 8, 8, 8, 8, 8, 8, 8,
};

// View distance related
struct MinMax minmaxs[MINMAX_LENGTH];
unsigned char *getpoly;
unsigned char poly_pool[POLY_POOL_SIZE];
static unsigned int detailed_creature_faces;
// Queuing copies the triangles, so all model draws can reuse these buffers.
static struct EngineCoord creature_projection[CreatureMeshMaxVertices];
static unsigned char creature_faces[CreatureMeshMaxFaces * MeshFaceBytes];
unsigned char *poly_pool_end;
struct BasicQ *buckets[BUCKETS_COUNT];
long cells_away;
long max_i_can_see;
const int MAX_I_CAN_SEE_OVERHEAD = (MINMAX_LENGTH/2)-2;
TbBool engine_hide_ceiling = false;
TbBool engine_view_above_walls = false;
uint32_t engine_view_distance_limit = 0;
struct EngineCol ecs1[MINMAX_LENGTH-1];
struct EngineCol ecs2[MINMAX_LENGTH-1];
struct EngineCol *front_ec;
struct EngineCol *back_ec;
float hud_scale;

int line_box_size = 150; // Default value, overwritten by cfg setting
int creature_status_size = 16; // Default value, overwritten by cfg setting
static int water_wibble_angle = 0;
static float render_water_wibble = 0; // Rendering float
static float render_abyss_lava_scroll;
static float render_abyss_water_scroll;
static struct Coord2d texture_scroll;
static unsigned long render_problems;
static long render_prob_kind;

Offset vert_offset[3];
Offset hori_offset[3];
Offset high_offset[3];
long x_init_off;
long y_init_off;
long floor_pointed_at_x;
long floor_pointed_at_y;

static long fade_scaler;
static long fade_way_out;
static long map_roll;
static long map_tilt;
static long view_alt;
static long fade_min;
static long fade_range;
static long depth_init_off;
static int normal_shade_left;
static int normal_shade_right;
static long apos;
static long bpos;
static long split1at;
static long split2at;
static long map_x_pos;
static long map_y_pos;
static long map_z_pos;
static int normal_shade_front;
static int normal_shade_back;
static long me_distance;
static long thelens;
static long fade_mmm;
static long spr_map_angle;
static long lfade_max;
static long lfade_min;
static unsigned char thing_being_displayed_is_creature;
static long global_scaler;
static long water_source_cutoff;
static long water_y_offset;
static long cam_map_angle;

static struct M33 camera_matrix;
struct EngineCoord object_origin;

short mx;
short my;
short mz;
unsigned char temp_cluedo_mode; // This is true(1) if the "short wall" have been enabled in the graphics options
struct Thing *thing_being_displayed;

TbSpriteData *keepsprite[KEEPSPRITE_LENGTH];
TbSpriteData sprite_heap_handle[KEEPSPRITE_LENGTH];
struct HeapMgrHeader *graphics_heap;
TbFileHandle jty_file_handle;

struct MapVolumeBox map_volume_box;
long view_height_over_2;
long view_width_over_2;
long z_threshold_near;
long split_2;
long fade_max;

static const char splittypes[64] = {
    0, 0, 0, 0, 0, 1, 1, 1, 0, 1, 5, 5, 0, 1, 5, 5,
    0, 2, 2, 2, 3, 4, 4, 4, 3, 4, 8, 8, 3, 4, 8, 8,
    0, 2, 6, 6, 3, 4, 9, 9, 7, 10, 11, 11, 7, 10, 11, 11,
    0, 2, 6, 6, 3, 4, 9, 9, 7, 10, 11, 11, 7, 10, 11, 11
};

/******************************************************************************/
#ifdef __cplusplus
}
#endif
/******************************************************************************/
static void draw_things_on_map_block(struct Map *mapblk, MapSubtlCoord stl_x, MapSubtlCoord stl_y, struct Camera *frontview_cam);
static void queue_room_meshes(void);
static void queue_casino_signs(const struct Camera *camera);
static void queue_casino_tile(int x, int y, int floor);
static TbBool render_casino;
struct CasinoSign {
    int x, y, size;
    RoomIndex room;
};
static struct CasinoSign casino_signs[ROOMS_COUNT];
static unsigned int casino_sign_count;
struct RoomTerrainKit;
static const struct RoomTerrainKit *room_kit_for_floor(SlabKind kind);
static void queue_room_kit_details(const struct RoomTerrainKit *kit, int x, int y, int floor_height, unsigned char edges);
static TbBool queue_vault_pavement(const struct RoomTerrainKit *kit, int x, int y, int height, unsigned char edges);
static enum WallTextureLayer bridge_liquid_layer(int x, int y);
static TbBool queue_bridge_slab(int x, int y, enum WallTextureLayer liquid);
static TbBool queue_nexus_room_surface(int theme, int x, int y, unsigned char edges);
static unsigned short cutaway_column_mask(const struct Map *map, const struct Column *column);

struct RenderedRoomMesh {
    ThingIndex thing;
    RoomKind kind;
    int x0, y0, x1, y1;
};
static struct RenderedRoomMesh rendered_rooms[THINGS_COUNT];
static unsigned int rendered_room_count;
static unsigned char rendered_door_slabs[(MAX_SUBTILES_X / STL_PER_SLB + 1) * (MAX_SUBTILES_Y / STL_PER_SLB + 1)];
static TbBool rendered_doors;
static TbBool render_treasury;
static TbBool nexus_treasury;
static TbBool nexus_hatchery;
static const struct PropMeshPart *lair_decor;
static const struct PropMeshPart *graveyard_model;
static const struct PropMeshPart *barracks_model;
static const struct PropMeshPart *guardpost_model;
static const struct PropMeshPart *alchemy_model;
static const struct PropMeshPart *arena_model;
static const struct PropMeshPart *den_model;
static const struct PropMeshPart *spirit_model;
static const struct PropMeshPart *tavern_model;
static const struct PropMeshPart *casino_model;
static const struct PropMeshPart *temple_model;
static const struct PropMeshPart *scavenger_model;
static const struct PropMeshPart *workshop_model;
static const struct PropMeshPart *chamber_model;
static const struct PropMeshPart *prison_model;
static const struct PropMeshPart *training_model;
static const struct PropMeshPart *library_model;
static TbBool render_lair_and_pen;
static TbBool render_work_rooms;
static TbBool render_extra_rooms;
static TbBool render_nexus_rooms;
static TbBool render_nexus_room_surfaces;
static TbBool render_bridge_meshes;
static TbBool nexus_bridges;
static unsigned char bridge_draw_state[sizeof(rendered_door_slabs)];
static unsigned char room_surface_draw_state[sizeof(rendered_door_slabs)];
static int archives_decor_layer;
static const struct PropMeshPart *archives_decor;

static const struct RenderedRoomMesh *rendered_room_at(int x, int y)
{
    for (unsigned int i = 0; i < rendered_room_count; ++i)
    {
        const struct RenderedRoomMesh *room = &rendered_rooms[i];
        if (x >= room->x0 && x < room->x1 && y >= room->y0 && y < room->y1)
            return room;
    }
    return NULL;
}

static TbBool rendered_door_slab_at(int x, int y)
{
    return rendered_doors && !subtile_coords_invalid(x, y)
        && rendered_door_slabs[get_slab_number(subtile_slab(x), subtile_slab(y))];
}

static unsigned short rendered_column_mask(const struct Map *map, const struct Column *column, int x, int y, TbBool cutaway)
{
    if (rendered_room_at(x, y) != NULL)
        return 1;
    if (rendered_door_slab_at(x, y))
        return 1;
    if (map->floor_recess != 0)
        return column->solidmask & ~((1u << get_column_floor_filled_subtiles(column)) - 1);
    if (render_bridge_meshes && (map->flags & SlbAtFlg_IsRoom) && bridge_liquid_layer(x, y) != WallTextureNone)
        return 0;
    if ((render_treasury || render_lair_and_pen || render_work_rooms || render_extra_rooms || render_nexus_rooms) && (column->solidmask & 1) && column->solidmask != 1
        && (map->flags & SlbAtFlg_IsRoom)
        && room_kit_for_floor(get_slabmap_for_subtile(x, y)->kind) != NULL)
        return 1;
    return cutaway ? cutaway_column_mask(map, column) : column->solidmask;
}
static void (*render_sprite_debug_fn) (struct Thing*, long scrpos_x, long scrpos_y) = NULL;
static int render_sprite_debug_level = 0;
static void draw_keepsprite_unscaled_in_buffer(unsigned short kspr_n, short angle, unsigned char current_frame, unsigned char *outbuf);

static TbBool animation_sprite_id_invalid(unsigned short animation_sprite)
{
    return ((animation_sprite >= CREATURE_FRAMELIST_LENGTH) && (animation_sprite < KEEPERSPRITE_ADD_OFFSET))
        || (animation_sprite >= KEEPERSPRITE_ADD_OFFSET + KEEPERSPRITE_ADD_NUM);
}
/******************************************************************************/

static void calculate_hud_scale(struct Camera *cam) {
    // hud_scale is the current camera zoom converted to a percentage that ranges between base level zoom and fully zoomed out.
    // HUD items: creature status flowers, room flags, popup gold numbers. They scale with the zoom.
    float range_input = cam->zoom;
    float range_min;
    float range_max;
    switch (cam->view_mode) {
        case PVM_IsoWibbleView:
        case PVM_IsoStraightView:
            range_min = CAMERA_ZOOM_MIN; // Fully zoomed out
            range_max = 4100; // Base zoom level
            break;
        case PVM_FrontView:
            range_min = FRONTVIEW_CAMERA_ZOOM_MIN; // Fully zoomed out
            range_max = 32768; // Base zoom level
            break;
        default:
            hud_scale = 0;
            return;
    }
    if (range_input < range_min) {
        range_input = range_min;
    } else if (range_input > range_max) {
        range_input = range_max;
    }
    hud_scale = ((range_input - range_min)) / (range_max - range_min);
}

extern float interpolate_time;  // main.cpp

float interpolate(float previous, float current)
{
    if (! is_feature_on(Ft_DeltaTime))
        return current;

    return LbLerp(previous, current, interpolate_time);
}

// For things that stop moving when the game is paused.
float interpolate_synced(float previous, float current)
{
    if (flag_is_set(game.operation_flags, GOF_Paused))
        return current;

    return interpolate(previous, current);
}

struct ThingInterpolateResult interpolate_thing(struct Thing *thing)
{
    struct ThingInterpolateResult result;

    if (get_gameturn() - thing->creation_turn <= 1)
    {
        // Set initial interp position when Thing has just been created
        thing->previous_mappos = thing->mappos;
        thing->previous_floor_height = thing->floor_height;
    }

    // Interpolate position every frame
    result.mappos.x.val = interpolate_synced(thing->previous_mappos.x.val, thing->mappos.x.val);
    result.mappos.y.val = interpolate_synced(thing->previous_mappos.y.val, thing->mappos.y.val);
    result.mappos.z.val = interpolate_synced(thing->previous_mappos.z.val, thing->mappos.z.val);
    result.floor_height = interpolate_synced(thing->previous_floor_height, thing->floor_height);

    // Cancel interpolation if distance to interpolate is too far. This is a
    // catch-all to solve any remaining interpolation bugs.
    if ((abs(thing->previous_mappos.x.val - thing->mappos.x.val) >= 10000) ||
        (abs(thing->previous_mappos.y.val - thing->mappos.y.val) >= 10000) ||
        (abs(thing->previous_mappos.z.val - thing->mappos.z.val) >= 10000))
    {
        ERRORLOG("The %s index %d owned by player %d moved an unrealistic distance((%d,%d,%d) to (%d,%d,%d)), refusing interpolation.",
                 thing_model_name(thing), (int)thing->index, (int)thing->owner,
                 thing->previous_mappos.x.stl.num, thing->previous_mappos.y.stl.num, thing->previous_mappos.z.stl.num,
                 thing->mappos.x.stl.num, thing->mappos.y.stl.num, thing->mappos.z.stl.num);
        result.mappos = thing->mappos;
        result.floor_height = thing->floor_height;
    }
    offset_local_possession_shot(thing, &result.mappos);

    return result;
}

static void get_floor_pointed_at(long x, long y, int32_t *floor_x, int32_t *floor_y)
{
    long long ofs_x;
    long long ofs_y;
    long long sor_hp;
    long long sor_hn;
    long long sor_vp;
    long long sor_vn;
    long long der_hp;
    long long der_hn;
    long long der_vp;
    long long der_vn;
    long long div_v;
    long long div_h;
    if ( (vert_offset[1] == 0) && (hori_offset[1] == 0) )
    {
        *floor_x = 0;
        *floor_y = 0;
        return;
    }
    ofs_x = (long long)x - (long long)x_init_off;
    ofs_y = (long long)y - (long long)y_init_off;
    sor_vp = (((long long)vert_offset[1] * ofs_x) / 2LL);
    sor_vn = (((long long)vert_offset[0] * ofs_y) / 2LL);
    der_vp = ((long long)hori_offset[0] * (long long)vert_offset[1]) / 8LL;
    der_vn = ((long long)vert_offset[0] * (long long)hori_offset[1]) / 8LL;
    sor_hp = (((long long)hori_offset[1] * ofs_x) / 2LL);
    sor_hn = (((long long)hori_offset[0] * ofs_y) / 2LL);
    der_hp = ((long long)vert_offset[0] * (long long)hori_offset[1]) / 8LL;
    der_hn = ((long long)hori_offset[0] * (long long)vert_offset[1]) / 8LL;
    div_v = (der_vp - der_vn) >> 8;
    div_h = (der_hp - der_hn) >> 8;
    if (div_v == 0 || div_h == 0)
    {
        ERRORLOG("Invalid floor value from %ld,%ld", x, y);
        *floor_x = 0;
        *floor_y = 0;
        return;
    }
    *floor_y = ((sor_vp - sor_vn) / div_v) >> 2;
    *floor_x = ((sor_hp - sor_hn) / div_h) >> 2;
}

static long compute_cells_away(void) // For overhead view, not for 1st person view
{
    long half_width;
    long half_height;
    int32_t xmin;
    int32_t ymin;
    int32_t xmax;
    int32_t ymax;
    int32_t xcell;
    int32_t ycell;
    long ncells_a;
    half_width = (local_state.engine_window_width >> 1);
    half_height = (local_state.engine_window_height >> 1);
    xcell = ((half_width<<1) + (half_width>>4))/pixel_size - local_state.engine_window_x/pixel_size;
    ycell = ((8 * high_offset[1]) >> 8) - (half_width>>4)/pixel_size - local_state.engine_window_y/pixel_size;
    get_floor_pointed_at(xcell, ycell, &xmax, &ymax);
    xcell = (half_width)/pixel_size - local_state.engine_window_x/pixel_size;
    ycell = (half_height)/pixel_size - local_state.engine_window_y/pixel_size;
    get_floor_pointed_at(xcell, ycell, &xmin, &ymin);
    xcell = abs(ymax - ymin);
    ycell = abs(xmax - xmin);
    if (ycell >= xcell) {
        ncells_a = ycell + (xcell >> 1);
    } else {
        ncells_a = xcell + (ycell >> 1);
    }
    ncells_a += 2;
    if (ncells_a > MAX_I_CAN_SEE_OVERHEAD) {
        ncells_a = MAX_I_CAN_SEE_OVERHEAD;
    }
    return ncells_a;
}

static void init_coords_and_rotation(struct EngineCoord *origin,struct M33 *matx)
{
    origin->x = 0;
    origin->y = 0;
    origin->z = 0;
    matx->r[0].v[0] = 0x4000u;
    matx->r[0].v[1] = 0;
    matx->r[0].v[2] = 0;
    matx->r[1].v[0] = 0;
    matx->r[1].v[1] = 0x4000u;
    matx->r[1].v[2] = 0;
    matx->r[2].v[0] = 0;
    matx->r[2].v[1] = 0;
    matx->r[2].v[2] = 0x4000u;
}

static void update_fade_limits(long ncells_a)
{
    fade_max = (ncells_a << 8);
    fade_scaler = (ncells_a << 8);
    fade_way_out = (ncells_a + 1) << 8;
    fade_min = (768 * ncells_a) / 4;
    z_threshold_near = (split1at << 8);
    split_2 = (split2at << 8);
}

static void update_normal_shade(struct M33 *matx)
{
    normal_shade_left = matx->r[2].v[0];
    normal_shade_right = -matx->r[2].v[0];
    normal_shade_back = -matx->r[2].v[2];
    normal_shade_front = matx->r[2].v[2];
    if (normal_shade_front < 0)
      normal_shade_front = 0;
    if (normal_shade_back < 0)
      normal_shade_back = 0;
    if (normal_shade_left < 0)
      normal_shade_left = 0;
    if (normal_shade_right < 0)
      normal_shade_right = 0;
}

void update_engine_settings(void)
{
    switch (settings.video_detail_level)
    {
    case 0:
        split1at = 4;
        split2at = 3;
        break;
    case 1:
        split1at = 3;
        split2at = 2;
        break;
    case 2:
        split1at = 2;
        split2at = 1;
        break;
    case 3:
    default:
        split1at = 0;
        split2at = 0;
        break;
    }
    me_pointed_at = NULL;
    me_distance = 100000000;
    max_i_can_see = get_max_i_can_see_from_settings();
    const struct UserState *ustate = get_local_user_state_prediction();
    if ((lens_mode != 0) || user_state_invalid(ustate))
      temp_cluedo_mode = 0;
    else
      temp_cluedo_mode = (ustate->prefs[UPref_WallHeight] != 0);
    thing_pointed_at = NULL;
}

/**
 * Sets the reserved amount of poly pool entries.
 * Entries which are reserved won't be filled by standard rendering items, even if the queue is full.
 * @param nitems
 */
static void poly_pool_end_reserve(int nitems)
{
    poly_pool_end = &poly_pool[sizeof(poly_pool)-(nitems*sizeof(struct BucketKindSlabSelector))];
}

static TbBool is_free_space_in_poly_pool(int nitems)
{
    return (getpoly+(nitems*sizeof(struct BucketKindSlabSelector)) <= poly_pool_end);
}

static void rotpers_parallel_3(struct EngineCoord *epos, struct M33 *matx, long zoom)
{
    long factor_w;
    long factor_h;
    long inp_x;
    long inp_y;
    long inp_z;
    long long out_x;
    long long out_y;
    inp_x = epos->x;
    inp_y = epos->y;
    inp_z = epos->z;
    out_x = ((long long)(inp_z * matx->r[0].v[2]) + ((long long)(inp_y + matx->r[0].v[0]) * (long long)(inp_x + matx->r[0].v[1])) - (long long)matx->r[0].v[3] - (long long)(inp_x * inp_y)) >> 14;
    epos->x = out_x;
    out_y = ((long long)(inp_z * matx->r[1].v[2]) + ((long long)(inp_y + matx->r[1].v[0]) * (long long)(inp_x + matx->r[1].v[1])) - (long long)matx->r[1].v[3] - (long long)(inp_x * inp_y)) >> 14;
    epos->y = out_y;
    epos->z = ((long long)(inp_z * matx->r[2].v[2]) + ((long long)(inp_y + matx->r[2].v[0]) * (long long)(inp_x + matx->r[2].v[1])) - (long long)matx->r[2].v[3] - (long long)(inp_x * inp_y)) >> 14;
    factor_w = (long)view_width_over_2 + (zoom * out_x >> 16);
    epos->view_width = factor_w;
    factor_h = (long)view_height_over_2 - (zoom * out_y >> 16);
    epos->view_height = factor_h;
    if (factor_w < 0)
    {
        epos->clip_flags |= 0x0008;
    } else
    if (vec_window_width <= factor_w)
    {
        epos->clip_flags |= 0x0010;
    }
    if (factor_h < 0)
    {
        epos->clip_flags |= 0x0020;
    } else
    if (factor_h >= vec_window_height)
    {
        epos->clip_flags |= 0x0040;
    }
    epos->clip_flags |= 0x0400;
}

static void base_vec_normalisation(struct M33 *matx, unsigned char a2)
{
    struct M31 *vec;
    vec = &matx->r[a2];
    long rv0;
    long rv1;
    long rv2;
    long rvlen;
    rv0 = vec->v[0];
    rv1 = vec->v[1];
    rv2 = vec->v[2];
    rvlen = LbSqrL(rv0 * rv0 + rv1 * rv1 + rv2 * rv2);
    vec->v[0] = (rv0 << 14) / rvlen;
    vec->v[1] = (rv1 << 14) / rvlen;
    vec->v[2] = (rv2 << 14) / rvlen;
}

static void vec_cross_prod(struct M31 *outvec, const struct M31 *vec2, const struct M31 *vec3)
{
    outvec->v[0] = vec3->v[2] * vec2->v[1] - vec3->v[1] * vec2->v[2];
    outvec->v[1] = vec3->v[0] * vec2->v[2] - vec3->v[2] * vec2->v[0];
    outvec->v[2] = vec3->v[1] * vec2->v[0] - vec3->v[0] * vec2->v[1];
}

static void matrix_transform(struct M31 *outvec, const struct M33 *matx, const struct M31 *vec2)
{
    outvec->v[0] = matx->r[0].v[2] * vec2->v[2] + matx->r[0].v[0] * vec2->v[0] + matx->r[0].v[1] * vec2->v[1];
    outvec->v[1] = matx->r[1].v[2] * vec2->v[2] + matx->r[1].v[0] * vec2->v[0] + matx->r[1].v[1] * vec2->v[1];
    outvec->v[2] = matx->r[2].v[2] * vec2->v[2] + matx->r[2].v[1] * vec2->v[1] + matx->r[2].v[0] * vec2->v[0];
}

static void rotate_base_axis(struct M33 *matx, short angle, unsigned char axis)
{
    unsigned char scor0;
    unsigned char scor1;
    unsigned char scor2;
    switch (axis)
    {
    case 1:
        scor0 = 1;
        scor1 = 2;
        scor2 = 0;
        break;
    case 2:
        scor0 = 0;
        scor1 = 2;
        scor2 = 1;
        break;
    case 3:
        scor0 = 0;
        scor1 = 1;
        scor2 = 2;
        break;
    default:
        ERRORLOG("Bad axis");
        scor0 = 0;
        scor1 = 1;
        scor2 = 2;
        break;
    }

    struct M33 matt;
    {
#define TRIG_LIMIT (1 << (LbFPMath_TrigmBits - 2))
        int angle_sin;
        int angle_cos;
        angle_sin = LbSinL(angle) >> 2;
        angle_cos = LbCosL(angle) >> 2;
        long matrix_x_component;
        long matrix_y_component;
        long matrix_z_component;
        matrix_x_component = matx->r[scor2].v[0];
        matrix_z_component = matx->r[scor2].v[2];
        matrix_y_component = matx->r[scor2].v[1];
        long shf0;
        long shf1;
        long shf2;
        long mag0;
        long mag1;
        long mag2;
        matt.r[0].v[0] = (matrix_x_component * matrix_x_component >> 14) + (angle_cos * (TRIG_LIMIT - (matrix_x_component * matrix_x_component >> 14)) >> 14);
        matt.r[1].v[1] = (matrix_y_component * matrix_y_component >> 14) + (angle_cos * (TRIG_LIMIT - (matrix_y_component * matrix_y_component >> 14)) >> 14);
        matt.r[2].v[2] = (matrix_z_component * matrix_z_component >> 14) + (angle_cos * (TRIG_LIMIT - (matrix_z_component * matrix_z_component >> 14)) >> 14);
        mag2 = (TRIG_LIMIT - angle_cos) * (matrix_y_component * matrix_x_component >> 14) >> 14;
        shf2 = angle_sin * matrix_z_component >> 14;
        mag1 = (TRIG_LIMIT - angle_cos) * (matrix_x_component * matrix_z_component >> 14) >> 14;
        shf1 = angle_sin * matrix_y_component >> 14;
        mag0 = (TRIG_LIMIT - angle_cos) * (matrix_y_component * matrix_z_component >> 14) >> 14;
        shf0 = angle_sin * matrix_x_component >> 14;
        matt.r[0].v[1] = mag2 - shf2;
        matt.r[0].v[2] = mag1 + shf1;
        matt.r[1].v[2] = mag0 - shf0;
        matt.r[1].v[0] = mag2 + shf2;
        matt.r[2].v[0] = mag1 - shf1;
        matt.r[2].v[1] = mag0 + shf0;
#undef TRIG_LIMIT
    }

    struct M31 locvec;
    matrix_transform(&locvec, &matt, &matx->r[scor0]);
    matx->r[scor0].v[0] = locvec.v[0] >> 14;
    matx->r[scor0].v[1] = locvec.v[1] >> 14;
    matx->r[scor0].v[2] = locvec.v[2] >> 14;
    matrix_transform(&locvec, &matt, &matx->r[scor1]);
    matx->r[scor1].v[0] = locvec.v[0] >> 14;
    matx->r[scor1].v[1] = locvec.v[1] >> 14;
    matx->r[scor1].v[2] = locvec.v[2] >> 14;
    base_vec_normalisation(matx, 2);

    vec_cross_prod(&locvec, &matx->r[2], &matx->r[0]);
    matx->r[1].v[0] = locvec.v[0] >> 14;
    matx->r[1].v[1] = locvec.v[1] >> 14;
    matx->r[1].v[2] = locvec.v[2] >> 14;
    base_vec_normalisation(matx, 1);

    vec_cross_prod(&locvec, &matx->r[1], &matx->r[2]);
    matx->r[0].v[0] = locvec.v[0] >> 14;
    matx->r[0].v[1] = locvec.v[1] >> 14;
    matx->r[0].v[2] = locvec.v[2] >> 14;
    base_vec_normalisation(matx, 0);

    matx->r[0].v[3] = matx->r[0].v[0] * matx->r[0].v[1];
    matx->r[1].v[3] = matx->r[1].v[0] * matx->r[1].v[1];
    matx->r[2].v[3] = matx->r[2].v[0] * matx->r[2].v[1];
}

struct WibbleTable *get_wibble_from_table(struct Camera *cam, long table_index, MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    if (table_index < 0 || table_index >= WIBBLE_TABLE_SIZE) {
        ERRORLOG("Invalid wibble table index %ld", table_index);
        return &blank_wibble_table[0];
    }
    if ((cam->view_mode != PVM_IsoStraightView) && (cam->view_mode != PVM_FrontView))
    {
        return &wibble_table[table_index];
    }
    else if (cam->view_mode == PVM_IsoStraightView)
    {
        struct SlabMap *slb = get_slabmap_for_subtile(stl_slab_center_subtile(stl_x), stl_slab_center_subtile(stl_y));
         // additional checks needed to keep straight edges around liquid with liquid wibble mode
        struct SlabMap *slb2 = get_slabmap_for_subtile(stl_slab_center_subtile(stl_x), stl_slab_center_subtile(stl_y+1));
        struct SlabMap *slb3 = get_slabmap_for_subtile(stl_slab_center_subtile(stl_x-1), stl_slab_center_subtile(stl_y));
        if (slab_kind_is_liquid(slb3->kind) && slab_kind_is_liquid(slb2->kind) && slab_kind_is_liquid(slb->kind))
        {
            return &wibble_table[table_index];
        }
    }
    return &blank_wibble_table[table_index];
}

static struct BasicQ *get_bucket_item(int min_cor_z, enum QKinds kind, size_t size, int *out_bckt_idx)
{
    if (getpoly >= poly_pool_end)
    {
        return NULL;
    }

    int bckt_idx = min_cor_z / BUCKETS_STEP;
    if (bckt_idx < 0)
    {
        bckt_idx = 0;
    }
    else if (bckt_idx > BUCKETS_COUNT-2)
    {
        bckt_idx = BUCKETS_COUNT-2;
    }
    if (out_bckt_idx != NULL)
        *out_bckt_idx = bckt_idx;
    struct BasicQ * kspr;
    kspr = (struct BasicQ *)getpoly;
    getpoly += size;
    kspr->next = buckets[bckt_idx];
    kspr->kind = kind;
    buckets[bckt_idx] = (struct BasicQ *)kspr;
    return kspr;
}

static int32_t ABYSS_SHADE(int32_t lightness, int32_t depth)
{
    if (depth > ABYSS_WALL_RENDER_HEIGHT) {
        return 0;
    }
    return lightness * (ABYSS_WALL_TOP_BRIGHTNESS + (ABYSS_WALL_BOTTOM_BRIGHTNESS - ABYSS_WALL_TOP_BRIGHTNESS) * depth / ABYSS_WALL_RENDER_HEIGHT) / 100;
}

static const struct Column *get_abyss_wall_column(const struct Column *colmn, const struct Map *mapblk, MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    if ((mapblk->flags & SlbAtFlg_IsRoom) == 0) {
        return colmn;
    }
    struct SlabMap *slb = get_slabmap_for_subtile(stl_x, stl_y);
    if (get_slab_stats(slb)->wlb_type != WlbT_Bridge) {
        return colmn;
    }
    int32_t slbkind = slab_kind_from_wlb_type(slabmap_wlb(slb));
    if (slbkind < 0) {
        return colmn;
    }
    return get_column(-game.slabset[SLABSETS_PER_SLAB * slbkind].col_idx[(stl_y % STL_PER_SLB) * STL_PER_SLB + stl_x % STL_PER_SLB]);
}

static int32_t get_column_top_cube(const struct Column *colmn)
{
    if (colmn->cubes[0] != 0) {
        return colmn->cubes[0];
    }
    return game.top_cube[colmn->floor_texture];
}

static TbBool map_block_has_rendered_abyss(const struct Map *mapblk, MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    return cube_is_abyss(game.top_cube[get_abyss_wall_column(get_map_column(mapblk), mapblk, stl_x, stl_y)->floor_texture]);
}

static void fill_in_abyss_points_parallel(struct WibbleTable *wibl, struct EngineCol *ecol, int32_t eview_w, int32_t hview_y, int32_t hview_z, int32_t dview_h, int32_t dview_z, int32_t lightness)
{
    ecol->cors[COLUMN_STACK_HEIGHT + 1] = ecol->cors[0];
    ecol->cors[COLUMN_STACK_HEIGHT + 1].shade_intensity = ABYSS_SHADE(ecol->cors[0].shade_intensity, 0);
    int32_t idxh;
    for (idxh = 1; idxh <= ABYSS_WALL_RENDER_HEIGHT + 1; idxh++) {
        int32_t depth = idxh;
        if (depth > ABYSS_WALL_RENDER_HEIGHT) {
            depth = ABYSS_DEPTH;
        }
        struct EngineCoord *ecord = &ecol->cors[COLUMN_STACK_HEIGHT + idxh + 1];
        struct WibbleTable *abyss_wibl = &wibl[2 * ((depth - 1) % COLUMN_STACK_HEIGHT)];
        ecord->view_width = (eview_w + abyss_wibl->view_width_offset) >> 8;
        ecord->view_height = (hview_y - dview_h * depth + abyss_wibl->view_height_offset) >> 8;
        ecord->z = clamp(hview_z - dview_z * depth, 0, Z_DRAW_DISTANCE_MAX);
        ecord->clip_flags = 0;
        ecord->shade_intensity = ABYSS_SHADE(lightness, depth);
    }
}

static void fill_in_points_perspective(struct Camera *cam, long bstl_x, long bstl_y, struct MinMax *mm)
{
    if ((bstl_y < 0) || (bstl_y > game.map_subtiles_y-1)) {
        return;
    }
    long mmin;
    long mmax;
    mmin = min(mm[0].min,mm[1].min);
    mmax = max(mm[0].max,mm[1].max);
    if (mmin + bstl_x < 1)
      mmin = 1 - bstl_x;
    if (mmax + bstl_x > game.map_subtiles_x)
      mmax = game.map_subtiles_x - bstl_x;
    MapSubtlCoord stl_x;
    MapSubtlCoord stl_y;
    stl_y = bstl_y;
    stl_x = mmin + bstl_x;
    apos += subtile_coord(mmin,0);
    struct EngineCol *ecol;
    ecol = &front_ec[mmin + MINMAX_ALMOST_HALF];
    unsigned long mask_unrev;
    {
        struct Column *col;
        col = get_column(game.unrevealed_column_idx);
        mask_unrev = col->solidmask + 65536;
    }
    struct Map *mapblk;
    struct Column *col;
    unsigned long pfulmask_or;
    unsigned long pfulmask_and;
    int32_t abyss_mask = 0;
    {
        unsigned long mask_cur;
        unsigned long mask_yp;
        mask_cur = mask_unrev;
        mask_yp = mask_unrev;
        mapblk = get_map_block_at(stl_x-1, stl_y+1);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_cur = rendered_column_mask(mapblk, col, stl_x - 1, stl_y + 1, false);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x - 1, stl_y + 1) << 1;
        }
        mapblk = get_map_block_at(stl_x-1, stl_y);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_yp = rendered_column_mask(mapblk, col, stl_x - 1, stl_y, false);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x - 1, stl_y);
        }
        pfulmask_or = mask_cur | mask_yp;
        pfulmask_and = mask_cur & mask_yp;
    }

    int wib_x;
    int wib_y;
    int wib_v;
    wib_y = (stl_y + 1) & 3;
    int idxx;
    for (idxx=mmax-mmin+1; idxx > 0; idxx--)
    {
        unsigned long mask_cur;
        unsigned long mask_yp;
        mask_cur = mask_unrev;
        mask_yp = mask_unrev;
        mapblk = get_map_block_at(stl_x, stl_y+1);
        wib_v = get_mapblk_wibble_value(mapblk);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_cur = rendered_column_mask(mapblk, col, stl_x, stl_y + 1, false);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x, stl_y + 1) << 3;
        }
        mapblk = get_map_block_at(stl_x, stl_y);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_yp = rendered_column_mask(mapblk, col, stl_x, stl_y, false);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x, stl_y) << 2;
        }
        unsigned long nfulmask_or;
        unsigned long nfulmask_and;
        nfulmask_or = mask_cur | mask_yp;
        nfulmask_and = mask_cur & mask_yp;
        unsigned long fulmask_or;
        unsigned long fulmask_and;
        fulmask_or = nfulmask_or | pfulmask_or;
        fulmask_and = nfulmask_and & pfulmask_and;
        pfulmask_or = nfulmask_or;
        pfulmask_and = nfulmask_and;
        int lightness;
        lightness = 0;
        if ((fulmask_or & 0x10000) == 0)
            lightness = get_subtile_lightness(&game.lish,stl_x,stl_y+1);
        long hmin;
        long hmax;
        hmax = height_masks[fulmask_or & 0xff];
        hmin = floor_height_table[fulmask_and & 0xff];
        if ((hmin > 0) && (abyss_mask != 0)) {
            hmin = 0;
        }
        struct EngineCoord *ecord;
        ecord = &ecol->cors[hmin];
        long hpos;
        hpos = subtile_coord(hmin,0) - view_alt;
        wib_x = stl_x & 3;
        struct WibbleTable *wibl;
        wibl = get_wibble_from_table(cam, 32 * wib_v + wib_x + (wib_y << 2), stl_x, stl_y);
        int idxh;
        for (idxh = hmax-hmin+1; idxh > 0; idxh--)
        {
            ecord->x = apos + wibl->offset_x;
            ecord->y = hpos + wibl->offset_y;
            ecord->z = bpos + wibl->offset_z;
            ecord->clip_flags = 0;
            lightness += wibl->lightness_offset;
            if (lightness < 0)
                lightness = 0;
            if (lightness > 16128)
                lightness = 16128;
            ecord->shade_intensity = lightness;
            wibl += 2;
            hpos += COORD_PER_STL;
            rotpers(ecord, &camera_matrix);
            ecord++;
        }
        wibl -= 2;
        // Set ceiling
        mapblk = get_map_block_at(stl_x, stl_y+1);
        wib_v = get_mapblk_wibble_value(mapblk);
        hpos = subtile_coord(get_mapblk_filled_subtiles(mapblk),0) - view_alt;
        if (wib_v == 2)
        {
            wibl = get_wibble_from_table(cam, wib_x + 2 * (hmax + 2 * wib_y - hmin) + 32, stl_x, stl_y);
        }
        ecord = &ecol->cors[ENGINE_COL_CEILING_CORNER];
        {
            ecord->x = apos + wibl->offset_x;
            ecord->y = hpos + wibl->offset_y;
            ecord->z = bpos + wibl->offset_z;
            ecord->clip_flags = 0;
            // Use lightness from last cube
            ecord->shade_intensity = lightness;
            rotpers(ecord, &camera_matrix);
        }
        if (abyss_mask != 0) {
            wibl = get_wibble_from_table(cam, 32 * wib_v + wib_x + (wib_y << 2), stl_x, stl_y);
            ecol->cors[COLUMN_STACK_HEIGHT + 1] = ecol->cors[0];
            ecol->cors[COLUMN_STACK_HEIGHT + 1].shade_intensity = ABYSS_SHADE(ecol->cors[0].shade_intensity, 0);
            for (idxh = 1; idxh <= ABYSS_WALL_RENDER_HEIGHT + 1; idxh++) {
                int32_t depth = idxh;
                if (depth > ABYSS_WALL_RENDER_HEIGHT) {
                    depth = ABYSS_DEPTH;
                }
                ecord = &ecol->cors[COLUMN_STACK_HEIGHT + idxh + 1];
                struct WibbleTable *abyss_wibl = &wibl[2 * ((depth - 1) % COLUMN_STACK_HEIGHT)];
                ecord->x = apos + abyss_wibl->offset_x;
                ecord->y = -depth * COORD_PER_STL - view_alt + abyss_wibl->offset_y;
                ecord->z = bpos + abyss_wibl->offset_z;
                ecord->clip_flags = 0;
                ecord->shade_intensity = ABYSS_SHADE(lightness, depth);
                rotpers(ecord, &camera_matrix);
            }
        }
        abyss_mask >>= 2;
        stl_x++;
        ecol++;
        apos += COORD_PER_STL;
    }
}

static void fill_in_points_cluedo(struct Camera *cam, long bstl_x, long bstl_y, struct MinMax *mm)
{
    if ((bstl_y < 0) || (bstl_y > game.map_subtiles_y-1)) {
        return;
    }
    long mmin;
    long mmax;
    mmin = min(mm[0].min,mm[1].min);
    mmax = max(mm[0].max,mm[1].max);
    if (mmin + bstl_x < 1) {
        mmin = 1 - bstl_x;
    }
    if (mmax + bstl_x > game.map_subtiles_x) {
        mmax = game.map_subtiles_x - bstl_x;
    }
    if (mmax < mmin) {
        return;
    }
    MapSubtlCoord stl_x;
    MapSubtlCoord stl_y;
    stl_y = bstl_y;
    stl_x = mmin + bstl_x;
    apos += (mmin << 8);
    struct EngineCol *ecol;
    ecol = &front_ec[mmin + MINMAX_ALMOST_HALF];
    unsigned long mask_unrev;
    {
        struct Column *col;
        col = get_column(game.unrevealed_column_idx);
        mask_unrev = (col->solidmask & 3) + 65536;
    }
    struct Map *mapblk;
    struct Column *col;
    unsigned long pfulmask_or;
    unsigned long pfulmask_and;
    int32_t abyss_mask = 0;
    {
        unsigned long mask_cur;
        unsigned long mask_yp;
        mask_cur = mask_unrev;
        mask_yp = mask_unrev;
        mapblk = get_map_block_at(stl_x-1, stl_y+1);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_cur = rendered_column_mask(mapblk, col, stl_x - 1, stl_y + 1, true);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x - 1, stl_y + 1) << 1;
        }
        mapblk = get_map_block_at(stl_x-1, stl_y);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_yp = rendered_column_mask(mapblk, col, stl_x - 1, stl_y, true);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x - 1, stl_y);
        }
        pfulmask_or = mask_cur | mask_yp;
        pfulmask_and = mask_cur & mask_yp;
    }
    long view_z;
    int zoom;
    long eview_w;
    long eview_h;
    long eview_z;
    int hview_y;
    int hview_z;
    zoom = camera_zoom / pixel_size;
    view_z = object_origin.z + (cells_away << 8)
        + ((bpos * camera_matrix.r[2].v[2]
         + (apos + camera_matrix.r[2].v[1]) * (camera_matrix.r[2].v[0] - view_alt)
          - camera_matrix.r[2].v[3]
          - apos * -view_alt) >> 14);
    eview_w = (view_width_over_2 + (zoom
          * (object_origin.x
           + ((bpos * camera_matrix.r[0].v[2]
            + (apos + camera_matrix.r[0].v[1]) * (camera_matrix.r[0].v[0] - view_alt)
             - camera_matrix.r[0].v[3]
             - apos * -view_alt) >> 14)) >> 16)) << 8;
    hview_y = (view_height_over_2 - (zoom
          * (object_origin.y
           + ((bpos * camera_matrix.r[1].v[2]
            + (apos + camera_matrix.r[1].v[1]) * (camera_matrix.r[1].v[0] - view_alt)
             - camera_matrix.r[1].v[3]
             - apos * -view_alt) >> 14)) >> 16)) << 8;
    hview_z = (abs(view_z) >> 1);
    if (hview_z < 32) {
        hview_z = 0;
    } else
    if (hview_z >= Z_DRAW_DISTANCE_MAX) {
        hview_z = Z_DRAW_DISTANCE_MAX;
    }
    int dview_w;
    int dview_h;
    int dview_z;
    int dhview_y;
    int dhview_z;

    dview_w = zoom * camera_matrix.r[0].v[0] >> 14;
    dhview_y = -(zoom * camera_matrix.r[1].v[0]) >> 14;
    dhview_z = camera_matrix.r[2].v[0] >> 7;
    dview_h = -(zoom * camera_matrix.r[1].v[1]) >> 14;
    dview_z = camera_matrix.r[2].v[1] >> 7;
    int wib_x;
    int wib_y;
    int wib_v;
    wib_y = (stl_y + 1) & 3;
    int idxx;
    for (idxx=mmax-mmin+1; idxx > 0; idxx--)
    {
        unsigned long mask_cur;
        unsigned long mask_yp;
        mask_cur = mask_unrev;
        mask_yp = mask_unrev;
        mapblk = get_map_block_at(stl_x, stl_y+1);
        wib_v = get_mapblk_wibble_value(mapblk);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_cur = rendered_column_mask(mapblk, col, stl_x, stl_y + 1, true);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x, stl_y + 1) << 3;
        }
        mapblk = get_map_block_at(stl_x, stl_y);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_yp = rendered_column_mask(mapblk, col, stl_x, stl_y, true);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x, stl_y) << 2;
        }
        unsigned long nfulmask_or;
        unsigned long nfulmask_and;
        nfulmask_or = mask_cur | mask_yp;
        nfulmask_and = mask_cur & mask_yp;
        unsigned long fulmask_or;
        unsigned long fulmask_and;
        fulmask_or = nfulmask_or | pfulmask_or;
        fulmask_and = nfulmask_and & pfulmask_and;
        pfulmask_or = nfulmask_or;
        pfulmask_and = nfulmask_and;
        int lightness;
        lightness = 0;
        if ((fulmask_or & 0x10000) == 0)
            lightness = get_subtile_lightness(&game.lish,stl_x,stl_y+1);

        long hmin;
        long hmax;
        hmax = height_masks[fulmask_or & 0xff];
        hmin = floor_height_table[fulmask_and & 0xff];
        if ((hmin > 0) && (abyss_mask != 0)) {
            hmin = 0;
        }
        struct EngineCoord *ecord;
        ecord = &ecol->cors[hmin];
        wib_x = stl_x & 3;
        struct WibbleTable *wibl;
        wibl = get_wibble_from_table(cam, 32 * wib_v + wib_x + (wib_y << 2), stl_x, stl_y);
        int32_t *randmis;
        randmis = &randomisors[(stl_x + 17 * (stl_y + 1)) & 0xff];
        eview_h = dview_h * hmin + hview_y;
        eview_z = dview_z * hmin + hview_z;
        int idxh;
        for (idxh = hmax-hmin+1; idxh > 0; idxh--)
        {
            ecord->view_width = (eview_w + wibl->view_width_offset) >> 8;
            ecord->view_height = (eview_h + wibl->view_height_offset) >> 8;
            ecord->z = eview_z;
            ecord->clip_flags = 0;
            lightness += *randmis;
            if (lightness < 0)
                lightness = 0;
            if (lightness > 16128)
                lightness = 16128;
            ecord->shade_intensity = lightness;
            if (ecord->z < 32) {
                ecord->z = 0;
            } else
            if (ecord->z >= Z_DRAW_DISTANCE_MAX) {
                ecord->z = Z_DRAW_DISTANCE_MAX;
            }
            if (ecord->view_width < 0) {
                ecord->clip_flags |= 0x08;
            } else
            if (ecord->view_width >= vec_window_width) {
                ecord->clip_flags |= 0x10;
            }
            if (ecord->view_height < 0) {
                ecord->clip_flags |= 0x20;
            } else
            if (ecord->view_height >= vec_window_height) {
                ecord->clip_flags |= 0x40;
            }

            wibl += 2;
            ecord++;
            randmis++;
            eview_h += dview_h;
            eview_z += dview_z;
        }
        if (abyss_mask != 0) {
            fill_in_abyss_points_parallel(wibl - 2 * (hmax - hmin + 1), ecol, eview_w, hview_y, hview_z, dview_h, dview_z, lightness);
        }
        abyss_mask >>= 2;
        stl_x++;
        ecol++;
        apos += 256;
        eview_w += dview_w;
        hview_y += dhview_y;
        hview_z += dhview_z;
    }
}

static void fill_in_points_isometric(struct Camera *cam, long bstl_x, long bstl_y, struct MinMax *mm)
{
    if ((bstl_y < 0) || (bstl_y > game.map_subtiles_y-1)) {
        return;
    }
    long mmin;
    long mmax;
    TbBool clip_min;
    TbBool clip_max;
    mmin = min(mm[0].min,mm[1].min);
    mmax = max(mm[0].max,mm[1].max);
    clip_min = false;
    clip_max = false;
    if (mmin + bstl_x <= 1) {
        clip_min = true;
        mmin = 1 - bstl_x;
    }
    if (mmax + bstl_x >= game.map_subtiles_x) {
        clip_max = true;
        mmax = game.map_subtiles_x - bstl_x;
    }
    if (mmax < mmin) {
        return;
    }
    MapSubtlCoord stl_x;
    MapSubtlCoord stl_y;
    stl_y = bstl_y;
    stl_x = mmin + bstl_x;
    TbBool lim_min;
    TbBool lim_max;
    lim_min = (stl_y <= 0);
    lim_max = (stl_y >= game.map_subtiles_y-1);
    TbBool clip;
    clip = clip_min | clip_max | lim_max | lim_min;
    apos += (mmin << 8);
    struct EngineCol *ecol;
    ecol = &front_ec[mmin + MINMAX_ALMOST_HALF];
    unsigned long mask_unrev;
    {
        struct Column *col;
        col = get_column(game.unrevealed_column_idx);
        mask_unrev = col->solidmask + 65536;
    }
    struct Map *mapblk;
    struct Column *col;
    unsigned long pfulmask_or;
    unsigned long pfulmask_and;
    int32_t abyss_mask = 0;
    {
        unsigned long mask_cur;
        unsigned long mask_yp;
        mask_cur = mask_unrev;
        mask_yp = mask_unrev;
        mapblk = get_map_block_at(stl_x-1, stl_y+1);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_cur = rendered_column_mask(mapblk, col, stl_x - 1, stl_y + 1, false);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x - 1, stl_y + 1) << 1;
        }
        mapblk = get_map_block_at(stl_x-1, stl_y);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_yp = rendered_column_mask(mapblk, col, stl_x - 1, stl_y, false);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x - 1, stl_y);
        }
        if (clip)
        {
            if (clip_min || lim_max)
                mask_cur = 0;
            if (clip_min || lim_min)
                mask_yp = 0;
        }
        pfulmask_or = mask_cur | mask_yp;
        pfulmask_and = mask_cur & mask_yp;
    }

    long hpos;
    long view_x;
    long view_y;
    long view_z;
    int zoom;
    int hview_z;

    zoom = camera_zoom / pixel_size;
    hpos = -view_alt * apos;
    view_x = view_width_over_2 + (zoom
         * (object_origin.x
          + ((bpos * camera_matrix.r[0].v[2]
           + (apos + camera_matrix.r[0].v[1]) * (camera_matrix.r[0].v[0] - view_alt)
            - hpos - camera_matrix.r[0].v[3]) >> 14)) >> 16);
    view_y = view_height_over_2 - (zoom
         * (object_origin.y
          + ((bpos * camera_matrix.r[1].v[2]
           + (apos + camera_matrix.r[1].v[1]) * (camera_matrix.r[1].v[0] - view_alt)
            - hpos - camera_matrix.r[1].v[3]) >> 14)) >> 16);
    view_z = object_origin.z + (cells_away << 8)
        + ((bpos * camera_matrix.r[2].v[2]
         + (apos + camera_matrix.r[2].v[1]) * (camera_matrix.r[2].v[0] - view_alt)
          - hpos - camera_matrix.r[2].v[3]) >> 14);
    hview_z = (abs(view_z) >> 1);
    if (hview_z < 32) {
        hview_z = 0;
    } else
    if (hview_z >= Z_DRAW_DISTANCE_MAX) {
        hview_z = Z_DRAW_DISTANCE_MAX;
    }
    long eview_w;
    long eview_h;
    long eview_z;
    long hview_y;
    int32_t *randmis;
    int dview_w;
    int dview_h;
    int dview_z;
    int dhview_y;
    int dhview_z;

    eview_w = view_x << 8;
    hview_y = view_y << 8;
    dview_w = zoom * camera_matrix.r[0].v[0] >> 14;
    dhview_y = -(zoom * camera_matrix.r[1].v[0]) >> 14;
    dhview_z = camera_matrix.r[2].v[0] >> 7;
    dview_h = -(zoom * camera_matrix.r[1].v[1]) >> 14;
    dview_z = camera_matrix.r[2].v[1] >> 7;
    int wib_x;
    int wib_y;
    int wib_v;
    wib_y = (stl_y + 1) & 3;
    int idxx;
    for (idxx=mmax-mmin+1; idxx > 0; idxx--)
    {
        unsigned long mask_cur;
        unsigned long mask_yp;
        mask_cur = mask_unrev;
        mask_yp = mask_unrev;
        mapblk = get_map_block_at(stl_x, stl_y+1);
        wib_v = get_mapblk_wibble_value(mapblk);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_cur = rendered_column_mask(mapblk, col, stl_x, stl_y + 1, false);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x, stl_y + 1) << 3;
        }
        mapblk = get_map_block_at(stl_x, stl_y);
        if (map_block_revealed(mapblk, my_player_number)) {
            col = get_map_column(mapblk);
            mask_yp = rendered_column_mask(mapblk, col, stl_x, stl_y, false);
            abyss_mask |= map_block_has_rendered_abyss(mapblk, stl_x, stl_y) << 2;
        }
        if (clip)
        {
            if (clip_max && (idxx == 1)) {
                mask_cur = 0;
                mask_yp = 0;
            }
            if (lim_max)
                mask_cur = 0;
            if (lim_min)
                mask_yp = 0;
        }
        unsigned long nfulmask_or;
        unsigned long nfulmask_and;
        nfulmask_or = mask_cur | mask_yp;
        nfulmask_and = mask_cur & mask_yp;
        unsigned long fulmask_or;
        unsigned long fulmask_and;
        fulmask_or = nfulmask_or | pfulmask_or;
        fulmask_and = nfulmask_and & pfulmask_and;
        pfulmask_or = nfulmask_or;
        pfulmask_and = nfulmask_and;
        int lightness;
        lightness = 0;
        if ((fulmask_or & 0x10000) == 0)
            lightness = get_subtile_lightness(&game.lish,stl_x,stl_y+1);
        long hmin;
        long hmax;
        hmax = height_masks[fulmask_or & 0xff];
        hmin = floor_height_table[fulmask_and & 0xff];
        if ((hmin > 0) && (abyss_mask != 0)) {
            hmin = 0;
        }
        struct EngineCoord *ecord;
        ecord = &ecol->cors[hmin];
        wib_x = stl_x & 3;
        struct WibbleTable *wibl;
        wibl = get_wibble_from_table(cam, 32 * wib_v + wib_x + (wib_y << 2), stl_x, stl_y);
        eview_h = dview_h * hmin + hview_y;
        eview_z = dview_z * hmin + hview_z;
        randmis = &randomisors[(stl_x + 17 * (stl_y+1)) & 0xff] + hmin;
        int idxh;
        for (idxh = hmax-hmin+1; idxh > 0; idxh--)
        {
            ecord->view_width = (eview_w + wibl->view_width_offset) >> 8;
            ecord->view_height = (eview_h + wibl->view_height_offset) >> 8;
            ecord->z = eview_z;
            ecord->clip_flags = 0;
            lightness += 4 * (*randmis & 0xff) - 512;
            if (lightness < 0)
                lightness = 0;
            if (lightness > 15872)
                lightness = 15872;
            ecord->shade_intensity = lightness;
            if (ecord->z < 32) {
                ecord->z = 0;
            } else
            if (ecord->z >= Z_DRAW_DISTANCE_MAX) {
                ecord->z = Z_DRAW_DISTANCE_MAX;
            }
            if (ecord->view_width < 0) {
                ecord->clip_flags |= 0x08;
            } else
            if (ecord->view_width >= vec_window_width) {
                ecord->clip_flags |= 0x10;
            }
            if (ecord->view_height < 0) {
                ecord->clip_flags |= 0x20;
            } else
            if (ecord->view_height >= vec_window_height) {
                ecord->clip_flags |= 0x40;
            }
            wibl += 2;
            ecord++;
            randmis++;
            eview_h += dview_h;
            eview_z += dview_z;
        }
        if (abyss_mask != 0) {
            fill_in_abyss_points_parallel(wibl - 2 * (hmax - hmin + 1), ecol, eview_w, hview_y, hview_z, dview_h, dview_z, lightness);
        }
        abyss_mask >>= 2;
        stl_x++;
        ecol++;
        apos += 256;
        hview_z += dhview_z;
        eview_w += dview_w;
        hview_y += dhview_y;
    }
}

void frame_wibble_generate(void)
{
    int i;
    struct WibbleTable *wibl;
    wibl = &wibble_table[64];
    for (i = 0; i < 16; i++)
    {
        unsigned short angle;
        int osc;
        angle = water_wibble_angle + ((i & 0xFFFC) * ((i & 3) + 1) << 7);
        osc = LbSinL(angle);
        wibl->offset_y = osc >> 11;
        wibl->lightness_offset = osc >> 6;
        wibl++;
    }
    render_water_wibble += DEGREES_8_18 * local_state.delta_time;
    water_wibble_angle = (int)render_water_wibble & ANGLE_MASK;
    render_abyss_lava_scroll += ABYSS_LAVA_SCROLL_SPEED * local_state.delta_time;
    if (render_abyss_lava_scroll >= ABYSS_LIQUID_SCROLL_CYCLE) {
        render_abyss_lava_scroll -= ABYSS_LIQUID_SCROLL_CYCLE;
    }
    render_abyss_water_scroll += ABYSS_WATER_SCROLL_SPEED * local_state.delta_time;
    if (render_abyss_water_scroll >= ABYSS_LIQUID_SCROLL_CYCLE) {
        render_abyss_water_scroll -= ABYSS_LIQUID_SCROLL_CYCLE;
    }
    int zoom;
    {
        zoom = camera_zoom / pixel_size;
    }

    int zm00;
    int zm02;
    int zm10;
    int zm11;
    int zm12;
    zm00 = zoom * camera_matrix.r[0].v[0] >> 14;
    zm02 = zoom * camera_matrix.r[0].v[2] >> 14;
    zm10 = zoom * camera_matrix.r[1].v[0] >> 14;
    zm12 = zoom * camera_matrix.r[1].v[2] >> 14;
    zm11 = zoom * camera_matrix.r[1].v[1] >> 14;

    wibl = &wibble_table[32];
    for (i=64; i > 0; i--)
    {
        wibl->view_width_offset =   ((zm00 * wibl->offset_x) >> 8)
                         + ((zm02 * wibl->offset_z) >> 8);
        wibl->view_height_offset = -(((zm12 * wibl->offset_z) >> 8)
                         + ((zm10 * wibl->offset_x) >> 8)
                         + ((zm11 * wibl->offset_y) >> 8));
        wibl++;
    }
}

void setup_rotate_stuff(long x, long y, long z, long rotate_fade_max, long rotate_fade_min, long zoom, long map_angle, long rotate_map_roll)
{
    view_width_over_2 = vec_window_width / 2;
    view_height_over_2 = vec_window_height / 2;
    map_x_pos = x;
    map_y_pos = y;
    map_z_pos = z;
    thelens = zoom;
    spr_map_angle = map_angle;
    lfade_min = rotate_fade_min;
    lfade_max = rotate_fade_max;
    fade_mmm = rotate_fade_max - rotate_fade_min;
}

static void create_box_coords(struct EngineCoord *coord, long x, long z, long y)
{
    coord->x = x;
    coord->z = z;
    coord->clip_flags = 0;
    coord->y = y;
    rotpers(coord, &camera_matrix);
}

static void do_perspective_rotation(long x, long y, long z)
{
    struct EngineCoord epos;
    long zoom;
    long engine_w;
    long engine_h;
    zoom = camera_zoom / pixel_size;
    engine_w = local_state.engine_window_width/pixel_size;
    engine_h = local_state.engine_window_height/pixel_size;
    epos.x = -x;
    epos.y = 0;
    epos.z = y;
    rotpers_parallel_3(&epos, &camera_matrix, zoom);
    x_init_off = epos.view_width;
    y_init_off = epos.view_height;
    depth_init_off = epos.z;
    epos.x = 65536;
    epos.y = 0;
    epos.z = 0;
    rotpers_parallel_3(&epos, &camera_matrix, zoom);
    hori_offset[0] = epos.view_width - (engine_w >> 1);
    hori_offset[1] = epos.view_height - (engine_h >> 1);
    hori_offset[2] = epos.z;
    epos.x = 0;
    epos.y = 0;
    epos.z = -65536;
    rotpers_parallel_3(&epos, &camera_matrix, zoom);
    vert_offset[0] = epos.view_width - (engine_w >> 1);
    vert_offset[1] = epos.view_height - (engine_h >> 1);
    vert_offset[2] = epos.z;
    epos.x = 0;
    epos.y = 65536;
    epos.z = 0;
    rotpers_parallel_3(&epos, &camera_matrix, zoom);
    high_offset[0] = epos.view_width - (engine_w >> 1);
    high_offset[1] = epos.view_height - (engine_h >> 1);
    high_offset[2] = epos.z;
}

static void find_gamut(void)
{
    SYNCDBG(19,"Starting");
    {
        long cell_cur;
        long cell_lim;
        struct MinMax *mml;
        struct MinMax *mmr;
        cell_lim = cells_away + 1;
        mml = &minmaxs[MINMAX_ALMOST_HALF];
        mmr = &minmaxs[MINMAX_ALMOST_HALF];
        for (cell_cur = 0; cell_cur < cell_lim; cell_cur++)
        {
            long dist;
            dist = LbSqrL(cell_lim * cell_lim - cell_cur * cell_cur);
            mmr->max = dist;
            mml->max = dist;
            dist = -mmr->max;
            mmr->min = dist;
            mml->min = dist;
            mmr++;
            mml--;
        }
    }
    if (lens_mode == 0) {
        return;
    }

    int angle_sin;
    int angle_cos;
    angle_sin = LbSinL(cam_map_angle);
    angle_cos = LbCosL(cam_map_angle);
    int cells_w;
    int cells_h;
    cells_h = 6 * angle_cos >> 16;
    cells_w = -6 * angle_sin >> 16;
    int scr_w1;
    int scr_h1;
    int scr_w2;
    int scr_h2;
    long screen_dist;
    screen_dist = (RendererPhysicalWidth() << 7) / lens;
    if (engine_view_above_walls) {
        int32_t pitch_down = map_tilt & ANGLE_MASK;
        if (pitch_down > DEGREES_180) {
            pitch_down -= DEGREES_360;
        }
        if (pitch_down > 0) {
            const float tan_half_w = screen_dist / 256.0f;
            const float tan_half_h = tan_half_w * local_state.engine_window_height / max(local_state.engine_window_width, 1);
            const float pitch = (float)pitch_down * (float)M_PI / DEGREES_180;
            const float denom = cosf(pitch) - tan_half_h * sinf(pitch);
            if (denom <= 0.05f) {
                return;
            }
            screen_dist = lroundf(screen_dist / denom);
        }
    }
    scr_w1 = cells_w + ((screen_dist * angle_cos - (angle_sin << 8)) >> 16);
    scr_h1 = cells_h + (((angle_cos << 8) + screen_dist * angle_sin) >> 16);
    scr_w2 = cells_w + ((-screen_dist * angle_cos - (angle_sin << 8)) >> 16);
    scr_h2 = cells_h + (((angle_cos << 8) - screen_dist * angle_sin) >> 16);
    int mbase;
    int delta;
    struct MinMax *mm;
    int cell_curr;
    if (scr_h1 < cells_h)
    {
        delta = ((scr_w1 - cells_w) << 8) / (scr_h1 - cells_h);
        mm = &minmaxs[-cells_away + MINMAX_ALMOST_HALF];
        mbase = delta * (-cells_away - cells_h);
        for (cell_curr = -cells_away; cell_curr <= cells_away; cell_curr++)
        {
            int nlimit;
            nlimit = cells_w + (mbase >> 8);
            if (mm->max > nlimit)
                mm->max = nlimit;
            mm++;
            mbase += delta;
        }
    } else
    if (scr_h1 > cells_h)
    {
        delta = ((scr_w1 - cells_w) << 8) / (scr_h1 - cells_h);
        mm = &minmaxs[-cells_away + MINMAX_ALMOST_HALF];
        mbase = delta * (-cells_away - cells_h);
        for (cell_curr = -cells_away; cell_curr <= cells_away; cell_curr++)
        {
            int nlimit;
            nlimit = cells_w + (mbase >> 8);
            if (mm->min < nlimit)
                mm->min = nlimit;
            mm++;
            mbase += delta;
        }
    } else
    {
        if (scr_w1 <= cells_w)
        {
            mm = &minmaxs[cells_h + MINMAX_ALMOST_HALF];
            for (cell_curr = cells_h; cell_curr >= -cells_away; cell_curr--)
            {
                mm->max = 0;
                mm->min = 0;
                mm--;
            }
        } else
        {
            mm = &minmaxs[cells_h + MINMAX_ALMOST_HALF];
            for (cell_curr = cells_h; cell_curr <= cells_away; cell_curr++)
            {
                mm->max = 0;
                mm->min = 0;
                mm++;
            }
        }
    }

    if (scr_h2 < cells_h)
    {
        delta = ((scr_w2 - cells_w) << 8) / (scr_h2 - cells_h);
        mm = &minmaxs[-cells_away + MINMAX_ALMOST_HALF];
        mbase = delta * (-cells_away - cells_h);
        for (cell_curr = -cells_away; cell_curr <= cells_away; cell_curr++)
        {
            int nlimit;
            nlimit = cells_w + (mbase >> 8);
            if ( mm->min < nlimit )
              mm->min = nlimit;
            mm++;
            mbase += delta;
        }
    } else
    if (scr_h2 > cells_h)
    {
        delta = ((scr_w2 - cells_w) << 8) / (scr_h2 - cells_h);
        mm = &minmaxs[-cells_away + MINMAX_ALMOST_HALF];
        mbase = delta * (-cells_away - cells_h);
        for (cell_curr = -cells_away; cell_curr <= cells_away; cell_curr++)
        {
            int nlimit;
            nlimit = cells_w + (mbase >> 8);
            if (mm->max > nlimit)
              mm->max = nlimit;
            mm++;
            mbase += delta;
        }
    } else
    {
        if (cells_w <= scr_w2)
        {
            mm = &minmaxs[cells_h + MINMAX_ALMOST_HALF];
            for ( ; cells_h >= -cells_away; cells_h--)
            {
                mm->max = 0;
                mm->min = 0;
                mm--;
            }
        } else
        {
            mm = &minmaxs[cells_h + MINMAX_ALMOST_HALF];
            for ( ; cells_away >= cells_h; cells_h++)
            {
                mm->max = 0;
                mm->min = 0;
                mm++;
            }
        }
    }
}

static void fiddle_half_gamut(long start_stl_x, long start_stl_y, long step, long a4)
{
    long end_stl_x;
    long stl_xc;
    long stl_xp;
    long stl_xn;

    end_stl_x = start_stl_x + minmaxs[(MINMAX_LENGTH/2)].min;
    for (stl_xc=start_stl_x; 1; stl_xc--)
    {
        if (stl_xc < end_stl_x) {
            stl_xc = -4000;
            break;
        }
        struct Map *mapblk;
        mapblk = get_map_block_at(stl_xc, start_stl_y);
        if  ((mapblk->flags & SlbAtFlg_Blocking) != 0) {
            break;
        }
    }
    for (stl_xp=start_stl_x; 1; stl_xp--)
    {
        if (stl_xp < end_stl_x) {
            stl_xp = -4000;
            break;
        }
        struct Map *mapblk;
        mapblk = get_map_block_at(stl_xp, start_stl_y-1);
        if  ((mapblk->flags & SlbAtFlg_Blocking) != 0) {
            break;
        }
    }
    for (stl_xn=start_stl_x; 1; stl_xn--)
    {
        if (stl_xn < end_stl_x) {
            stl_xn = -4000;
            break;
        }
        struct Map *mapblk;
        mapblk = get_map_block_at(stl_xn, start_stl_y-1);
        if  ((mapblk->flags & SlbAtFlg_Blocking) != 0) {
            break;
        }
    }
    long stl_x_min;
    stl_x_min = 0;
    TbBool set_x_min;
    set_x_min = false;
    if ((stl_xc != -4000) && (stl_xp != -4000) && (stl_xn != -4000))
    {
        stl_x_min = min(min(stl_xn, stl_xp), stl_xc);
        set_x_min = true;
        minmaxs[(MINMAX_LENGTH/2)].min = stl_x_min - start_stl_x;
    }

    end_stl_x = start_stl_x + minmaxs[(MINMAX_LENGTH/2)].max;
    for (stl_xc=start_stl_x; 1; stl_xc++)
    {
        if (stl_xc > end_stl_x) {
            stl_xc = -4000;
            break;
        }
        struct Map *mapblk;
        mapblk = get_map_block_at(stl_xc, start_stl_y);
        if  ((mapblk->flags & SlbAtFlg_Blocking) != 0) {
            break;
        }
    }
    for (stl_xp=start_stl_x; 1; stl_xp++)
    {
        if (stl_xp > end_stl_x) {
            stl_xp = -4000;
            break;
        }
        struct Map *mapblk;
        mapblk = get_map_block_at(stl_xp, start_stl_y-1);
        if  ((mapblk->flags & SlbAtFlg_Blocking) != 0) {
            break;
        }
    }
    for (stl_xn=start_stl_x; 1; stl_xn++)
    {
        if (stl_xn > end_stl_x) {
            stl_xn = -4000;
            break;
        }
        struct Map *mapblk;
        mapblk = get_map_block_at(stl_xn, start_stl_y-1);
        if  ((mapblk->flags & SlbAtFlg_Blocking) != 0) {
            break;
        }
    }
    long stl_x_max;
    stl_x_max = 0;
    TbBool set_x_max;
    set_x_max = false;
    if ((stl_xc != -4000) && (stl_xp != -4000) && (stl_xn != -4000))
    {
        stl_x_max = max(max(stl_xn, stl_xp), stl_xc);
        set_x_max = true;
        minmaxs[(MINMAX_LENGTH/2)].max = stl_x_max - start_stl_x + 1;
    }

    struct MinMax *mm;
    long stl_y;
    stl_y = start_stl_y + step;
    mm = &minmaxs[step + (MINMAX_LENGTH/2)];
    long n;
    for (n=1; n < a4; n++)
    {
        if (mm->max <= mm->min)
        {
            long i;
            for (i=a4-n; i > 0; i--)
            {
                mm->min = 0;
                mm->max = 0;
                mm += step;
            }
            break;
        }
        long stl_x_min_limit;
        stl_x_min_limit = start_stl_x + mm->min;
        if (!set_x_min || (stl_x_min < stl_x_min_limit)) {
            stl_x_min = stl_x_min_limit;
        }
        long stl_x_max_limit;
        stl_x_max_limit = start_stl_x + mm->max;
        if (!set_x_max || (stl_x_max > stl_x_max_limit)) {
            stl_x_max = stl_x_max_limit;
        }

        /* The variable needs to be volatile to disallow changing it to float during optimisations.
         * Changing it to float would lead to conditions like "if (delta_y != 1)" not working.
         */
        volatile long delta_y;
        delta_y = abs(stl_y - start_stl_y);
        long rect_factor;

        TbBool set_x_min_rect;
        if (delta_y != 1) {
            rect_factor = (stl_x_min - start_stl_x) / (delta_y - 1);
        } else {
            rect_factor = 1;
        }
        if (rect_factor - 1 <= 0) {
            set_x_min_rect = false;
        } else {
            set_x_min_rect = true;
            stl_x_min = rect_factor + stl_x_min - 1;
        }

        long stl_x;
        long stl_x_lc_min;

        for (stl_x=stl_x_min-1; stl_x < stl_x_max_limit; stl_x++)
        {
            struct Map *mapblk;
            mapblk = get_map_block_at(stl_x+1, stl_y);
            if ((mapblk->flags & SlbAtFlg_Blocking) == 0)
              break;
        }
        stl_x_lc_min = stl_x;

        if ( set_x_min_rect
          || stl_x_lc_min > stl_x_min
          || (get_map_block_at(stl_x_lc_min, stl_y)->flags & SlbAtFlg_Blocking) )
        {
            long relative_x_offset;
            relative_x_offset = stl_x_min - start_stl_x;
            stl_x_min = stl_x_lc_min;
            set_x_min = true;
            mm->min = relative_x_offset - 1;
        }
        else
        {
          if (delta_y != 1) {
              rect_factor = (stl_x_lc_min - start_stl_x) / (delta_y - 1);
          } else {
              rect_factor = 1;
          }
          long stl_x_min_sublim;
          if ((delta_y == 1) || (stl_x_min + rect_factor - 1 < stl_x_min_limit))
          {
              set_x_min = false;
              stl_x_min_sublim = stl_x_min_limit;
          } else
          {
              stl_x_min += rect_factor - 1;
              set_x_min = true;
              stl_x_min_sublim = stl_x_min;
              mm->min = stl_x_min - start_stl_x - 1;
          }
          for (stl_x=stl_x_min; stl_x >= stl_x_min_sublim; stl_x--)
          {
              struct Map *mapblk;
              mapblk = get_map_block_at(stl_x, stl_y);
              if ((mapblk->flags & SlbAtFlg_Blocking) != 0) {
                  stl_x_min = stl_x;
                  set_x_min = true;
                  mm->min = stl_x - start_stl_x - 1;
                  break;
              }
          }
        }

        TbBool set_x_max_rect;
        if (delta_y != 1) {
            rect_factor = (stl_x_max - start_stl_x) / (delta_y - 1);
        } else {
            rect_factor = 1;
        }
        if (rect_factor + 1 >= 0) {
            set_x_max_rect = false;
        } else {
            set_x_max_rect = true;
            stl_x_max += rect_factor + 1;
        }

        for (stl_x=stl_x_max+1; stl_x > stl_x_min_limit; stl_x--)
        {
            struct Map *mapblk;
            mapblk = get_map_block_at(stl_x-1, stl_y);
            if ((mapblk->flags & SlbAtFlg_Blocking) == 0)
              break;
        }
        stl_x_lc_min = stl_x;

        if ( set_x_max_rect
          || stl_x_lc_min < stl_x_max
          || (get_map_block_at(stl_x_lc_min, stl_y)->flags & SlbAtFlg_Blocking) )
        {
            long stl_tmp;
            stl_tmp = stl_x_max - start_stl_x;
            stl_x_max = stl_x_lc_min;
            mm->max = stl_tmp + 2;
            set_x_max = true;
        }
        else
        {
          set_x_max = 0;
          if (delta_y != 1) {
              rect_factor = (stl_x_lc_min - start_stl_x) / (delta_y - 1);
          } else {
              rect_factor = 1;
          }

          long stl_x_max_sublim;
          if ((delta_y == 1) || (stl_x_max + rect_factor + 1 > start_stl_x + mm->max))
          {
              stl_x_max_sublim = start_stl_x + mm->max;
          } else
          {
              stl_x_max += rect_factor + 1;
              set_x_max = true;
              stl_x_max_sublim = stl_x_max;
              mm->max = stl_x_max - start_stl_x + 2;
          }
          for (stl_x=stl_x_max; stl_x <= stl_x_max_sublim; stl_x++)
          {
              struct Map *mapblk;
              mapblk = get_map_block_at(stl_x, stl_y);
              if ((mapblk->flags & SlbAtFlg_Blocking) != 0) {
                  set_x_max = true;
                  stl_x_max = stl_x;
                  mm->max = stl_x - start_stl_x + 2;
                  break;
              }
          }
        }

        if (mm->min < -cells_away)
            mm->min = -cells_away;
        if (mm->max > cells_away)
            mm->max = cells_away;
        if (mm->min >= mm->max)
        {
            long i;
            for (i=a4-n; i > 0; i--)
            {
                mm->min = 0;
                mm->max = 0;
                mm += step;
            }
            break;
        }
        mm += step;
        stl_y += step;
    }
}

static void fiddle_gamut_find_limits(int32_t *floor_x, int32_t *floor_y, long ewwidth, long ewheight, long ewzoom)
{
    long edge_length_01;
    long edge_length_02;
    long edge_length_13;
    long edge_length_23;
    long tmp_y;
    long tmp_x;
    long i;
    get_floor_pointed_at(ewwidth + ewzoom, -ewzoom, &floor_y[2], &floor_x[2]);
    get_floor_pointed_at(ewwidth + ewzoom, ewheight + ewzoom, &floor_y[1], &floor_x[1]);
    get_floor_pointed_at(-ewzoom, ewheight + ewzoom, &floor_y[0], &floor_x[0]);
    get_floor_pointed_at(-ewzoom, -ewzoom, &floor_y[3], &floor_x[3]);
    // Get the value with lowest X coord into [0]
    for (i=1; i < 4; i++)
    {
        tmp_y = floor_y[i];
        if (floor_y[0] > tmp_y)
        {
          tmp_x = floor_x[i];
          floor_x[i] = floor_x[0];
          floor_x[0] = tmp_x;
          floor_y[i] = floor_y[0];
          floor_y[0] = tmp_y;
        }
    }
    // Get the value with highest X coord into [3]
    for (i=0; i < 3; i++)
    {
        tmp_y = floor_y[i];
        if (floor_y[3] < tmp_y)
        {
          tmp_x = floor_x[i];
          floor_x[i] = floor_x[3];
          floor_x[3] = tmp_x;
          floor_y[i] = floor_y[3];
          floor_y[3] = tmp_y;
        }
    }
    // Between values with medicore X, place the lowest Y first
    if (floor_x[1] > floor_x[2])
    {
        tmp_x = floor_x[1];
        tmp_y = floor_y[1];
        floor_x[1] = floor_x[2];
        floor_x[2] = tmp_x;
        floor_y[1] = floor_y[2];
        floor_y[2] = tmp_y;
    }

    // Lengths of X vectors
    edge_length_01 = abs(floor_y[1] - floor_y[0]);
    edge_length_13 = abs(floor_y[3] - floor_y[1]);
    edge_length_02 = abs(floor_y[2] - floor_y[0]);
    edge_length_23 = abs(floor_y[3] - floor_y[2]);
    // Update points according to both coordinates
    if ( (floor_x[1] > floor_x[0]) && (edge_length_01 < edge_length_13) )
    {
        tmp_x = floor_x[1];
        floor_y[1] = floor_y[0];
        floor_x[1] = floor_x[0];
        floor_x[0] = tmp_x;
    }
    if ( (floor_x[1] > floor_x[3]) && (edge_length_13 < edge_length_01) )
    {
        tmp_x = floor_x[1];
        floor_y[1] = floor_y[3];
        floor_x[1] = floor_x[3];
        floor_x[3] = tmp_x;
    }
    if ( (floor_x[2] < floor_x[0]) && (edge_length_02 < edge_length_23) )
    {
        tmp_x = floor_x[2];
        floor_y[2] = floor_y[0];
        floor_x[2] = floor_x[0];
        floor_x[0] = tmp_x;
    }
    if ( (floor_x[2] < floor_x[3]) && (edge_length_23 < edge_length_02) )
    {
        tmp_x = floor_x[2];
        floor_x[2] = floor_x[3];
        floor_x[3] = tmp_x;
        floor_y[2] = floor_y[3];
    }
}

static void fiddle_gamut_set_base(int32_t *floor_x, int32_t *floor_y, long pos_x, long pos_y)
{
    floor_x[0] -= pos_x;
    floor_x[1] -= pos_x;
    floor_y[0] += (MINMAX_LENGTH/2) - pos_y;
    floor_x[2] -= pos_x;
    floor_y[1] += (MINMAX_LENGTH/2) - pos_y;
    floor_y[2] += (MINMAX_LENGTH/2) - pos_y;
    floor_x[3] -= pos_x;
    floor_y[3] += (MINMAX_LENGTH/2) - pos_y;
}

static void fiddle_gamut_set_minmaxes(int32_t *floor_x, int32_t *floor_y, long max_tiles)
{
    struct MinMax *mm;
    long mlimit;
    long bormul;
    long bormuh;
    long borinc;
    short bordec;
    long midx;
    midx = 0;
    mlimit = floor_y[0];
    if (mlimit > MINMAX_LENGTH-1)
      mlimit = MINMAX_LENGTH-1;
    for (; midx < mlimit; midx++)
    {
        mm = &minmaxs[midx];
        mm->min = 0;
        mm->max = 0;
    }
    if (floor_y[1] <= floor_y[0])
        borinc = floor_x[0];
    else
        borinc = ((floor_x[1] - floor_x[0]) << 16) / (floor_y[1] - floor_y[0]);

    bormul = (floor_x[0] << 16);
    if (floor_y[0] < 0)
        bormul -= floor_y[0] * borinc;

    mlimit = floor_y[1];
    if (mlimit > MINMAX_LENGTH-1)
      mlimit = MINMAX_LENGTH-1;
    for (; midx < mlimit; midx++)
    {
        mm = &minmaxs[midx];
        bordec = (bormul >> 16);
        if (bordec < -max_tiles)
            mm->min = -max_tiles;
        else
            mm->min = bordec;
        bormul += borinc;
    }

    bormul = floor_x[1] << 16;
    if (floor_y[1] < floor_y[3])
      borinc = ((floor_x[3] - floor_x[1]) << 16) / (floor_y[3] - floor_y[1]);

    mlimit = floor_y[3];
    if (mlimit > MINMAX_LENGTH-1)
      mlimit = MINMAX_LENGTH-1;
    if (midx < 0) {
        bormul -= midx * borinc;
        midx = 0;
    }

    for (; midx < mlimit; midx++)
    {
        mm = &minmaxs[midx];
        bordec = (bormul >> 16);
        if (bordec < -max_tiles)
            mm->min = -max_tiles;
        else
            mm->min = bordec;
        bormul += borinc;
    }
    midx = floor_y[0];
    if (floor_y[2] > floor_y[0])
        borinc = ((floor_x[2] - floor_x[0]) << 16) / (floor_y[2] - floor_y[0]);
    mlimit = floor_y[2];
    if (mlimit > MINMAX_LENGTH-1)
        mlimit = MINMAX_LENGTH-1;
    bormuh = (floor_x[0] << 16);
    if (midx < 0) {
        bormuh -= floor_y[0] * borinc;
        midx = 0;
    }

    for (; midx < mlimit; midx++)
    {
        mm = &minmaxs[midx];
        bordec = (bormuh >> 16) + 1;
        if (bordec > max_tiles)
            mm->max = max_tiles;
        else
            mm->max = bordec;
        bormuh += borinc;
    }

    bormul = floor_x[2] << 16;
    if (floor_y[2] < floor_y[3])
      borinc = ((floor_x[3] - floor_x[2]) << 16) / (floor_y[3] - floor_y[2]);
    mlimit = floor_y[3];
    if (mlimit > MINMAX_LENGTH-1)
      mlimit = MINMAX_LENGTH-1;
    if ( midx < 0 ) {
        bormul -= midx * borinc;
        midx = 0;
    }

    for (; midx < mlimit; midx++)
    {
        mm = &minmaxs[midx];
        bordec = (bormul >> 16) + 1;
        if (bordec > max_tiles)
            mm->max = max_tiles;
        else
            mm->max = bordec;
        bormul += borinc;
    }
    for (; midx <= MINMAX_LENGTH-1; midx++)
    {
        mm = &minmaxs[midx];
        mm->min = 0;
        mm->max = 0;
    }
}

/** Prepares limits for tiles to be rendered.
 *
 * @param pos_x
 * @param pos_y
 */
static void fiddle_gamut(long pos_x, long pos_y)
{
    struct Camera *camera = get_local_active_camera();
    long ewwidth;
    long ewheight;
    long ewzoom;
    int32_t floor_x[4];
    int32_t floor_y[4];
    const unsigned char view_type = get_local_view_type();
    if ((view_type == PVT_CreatureContrl) || (view_type == PVT_CreaturePasngr))
    {
        if (!engine_view_above_walls) {
            fiddle_half_gamut(pos_x, pos_y, 1, cells_away);
            fiddle_half_gamut(pos_x, pos_y, -1, cells_away + 2);
        }
        return;
    }
    switch (camera->view_mode)
    {
    case PVM_IsoWibbleView:
    case PVM_IsoStraightView:
        // Retrieve coordinates on limiting map points
        ewwidth = local_state.engine_window_width / pixel_size;
        ewheight = local_state.engine_window_height / pixel_size - ((8 * high_offset[1]) >> 8);
        ewzoom = (768 * (camera_zoom/pixel_size)) >> 17;
        fiddle_gamut_find_limits(floor_x, floor_y, ewwidth, ewheight, ewzoom);
        // Place the area at proper base coords
        fiddle_gamut_set_base(floor_x, floor_y, pos_x, pos_y);
        fiddle_gamut_set_minmaxes(floor_x, floor_y, MAX_I_CAN_SEE_OVERHEAD);
        break;
    }
}

int floor_height_for_volume_box(PlayerNumber plyr_idx, MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    struct SlabMap* slb = get_slabmap_block(slb_x, slb_y);
    struct SlabConfigStats* slabst = get_slab_stats(slb);
    if (!subtile_revealed(slab_subtile_center(slb_x), slab_subtile_center(slb_y), plyr_idx) || ((slabst->block_flags & (SlbAtFlg_Filled|SlbAtFlg_Digable|SlbAtFlg_Valuable)) != 0))
    {
        return (temp_cluedo_mode == 0) ? 5 : 2; // return a height of 5 for a wall, or if cluedo mode (low walls mode) is enabled, return a wall height of 2.
    }
    if (slab_kind_is_liquid(slb->kind))
    {
        return 0; // Water/Lava is at height 0
    }
    return 1; // Floor is at height 1
}

static void create_line_element(long a1, long a2, long a3, long a4, long bckt_idx, TbPixel color)
{
    struct BucketKindSlabSelector *poly;
    if (!is_free_space_in_poly_pool(1))
    {
        return;
    }
    if (bckt_idx >= BUCKETS_COUNT)
        bckt_idx = BUCKETS_COUNT-1;
    else
    if (bckt_idx < 0)
        bckt_idx = 0;
    poly = (struct BucketKindSlabSelector *)getpoly;
    getpoly += sizeof(struct BucketKindSlabSelector);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_SlabSelector;
    buckets[bckt_idx] = (struct BasicQ *)poly;
    if (pixel_size > 0)
    {
        poly->p.X = a1 / pixel_size;
        poly->p.Y = a2 / pixel_size;
        poly->p.U = a3 / pixel_size;
        poly->p.V = a4 / pixel_size;
    }
    poly->p.S = color;
}

static void create_line_segment(struct EngineCoord *start, struct EngineCoord *end, TbPixel color)
{
    struct BucketKindSlabSelector *poly;
    long bckt_idx;
    if (!is_free_space_in_poly_pool(1))
        return;

    // Reducing line_z will make the lines look cleaner, but the "fancy_map_volume_box" vertical lines become more visible.
    float line_z = 0.994;
    bckt_idx = (( (start->z*line_z) + (end->z*line_z) ) / 32) - 2;
    // Original calculation:  bckt_idx = (start->z+end->z)/2 / 16 - 2;

    if (bckt_idx >= BUCKETS_COUNT)
        bckt_idx = BUCKETS_COUNT-1;
    else
    if (bckt_idx < 0)
        bckt_idx = 0;
    // Add to bucket
    poly = (struct BucketKindSlabSelector *)getpoly;
    getpoly += sizeof(struct BucketKindSlabSelector);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_SlabSelector;
    buckets[bckt_idx] = (struct BasicQ *)poly;
    // Fill parameters
    if (pixel_size > 0)
    {
        poly->p.X = start->view_width;
        poly->p.Y = start->view_height;
        poly->p.U = end->view_width;
        poly->p.V = end->view_height;
    }
    poly->p.S = color;
}

/**
* Adds a line with constant Z coord to the drawlist of perspective view.
* @param color Color index.
* @param pos_z The Z coord, constant for whole line.
* @param beg_x The X coord of start of the line.
* @param end_x The X coord of end of the line.
* @param beg_y The Y coord of start of the line.
* @param end_y The Y coord of end of the line.
*/
static void create_line_const_z(unsigned char color, long pos_z, long beg_x, long end_x, long beg_y, long end_y)
{
    struct EngineCoord end;
    struct EngineCoord start;
    long vec_x;
    long vec_y;
    long pos_x;
    long pos_y;
    vec_x = end_x - beg_x;
    vec_y = end_y - beg_y;
    create_box_coords(&start, beg_x, beg_y, pos_z);

    if (abs(vec_y) > abs(vec_x))
    {
        if (vec_y < 0)
        {
            long vec_tmp;
            vec_tmp = beg_x;
            beg_x = end_x;
            end_x = vec_tmp;
            vec_tmp = beg_y;
            beg_y = end_y;
            end_y = vec_tmp;
            vec_x = -vec_x;
            vec_y = -vec_y;
        }
        for (pos_y = beg_y + COORD_PER_STL; pos_y <= end_y; pos_y += COORD_PER_STL)
        {
            pos_x = beg_x + vec_x * abs(pos_y - beg_y) / abs(vec_y);
            create_box_coords(&end, pos_x, pos_y, pos_z);
            create_line_segment(&start, &end, color);
            memcpy(&start, &end, sizeof(struct EngineCoord));
        }
    }
    else
    {
        if (vec_x < 0)
        {
            long vec_tmp;
            vec_tmp = beg_x;
            beg_x = end_x;
            end_x = vec_tmp;
            vec_tmp = beg_y;
            beg_y = end_y;
            end_y = vec_tmp;
            vec_x = -vec_x;
            vec_y = -vec_y;
        }
        for (pos_x = beg_x + COORD_PER_STL; pos_x <= end_x; pos_x += COORD_PER_STL)
        {
            pos_y = beg_y + vec_y * abs(pos_x - beg_x) / abs(vec_x);
            create_box_coords(&end, pos_x, pos_y, pos_z);
            create_line_segment(&start, &end, color);
            memcpy(&start, &end, sizeof(struct EngineCoord));
        }
    }
}

/**
* Adds a line with constant XZ coords to the drawlist of perspective view.
* @param pos_x The X coord, constant for whole line.
* @param pos_z The Z coord, constant for whole line.
* @param start_y The Y coord of start of the line.
* @param end_y The Y coord of end of the line.
*/
static void create_line_const_xz(long pos_x, long pos_z, long start_y, long end_y)
{
    struct EngineCoord end;
    struct EngineCoord start;
    long pos_y;
    create_box_coords(&start, pos_x, start_y, pos_z);
    for (pos_y = start_y+256; pos_y <= end_y; pos_y+=256)
    {
        create_box_coords(&end, pos_x, pos_y, pos_z);
        create_line_segment(&start, &end, map_volume_box.color);
        memcpy(&start, &end, sizeof(struct EngineCoord));
    }
}

/**
* Adds a line with constant XY coords to the drawlist of perspective view.
* @param pos_x The X coord, constant for whole line.
* @param pos_y The Y coord, constant for whole line.
* @param start_z The Z coord of start of the line.
* @param end_z The Z coord of end of the line.
*/
static void create_line_const_xy(long pos_x, long pos_y, long start_z, long end_z)
{
    struct EngineCoord end;
    struct EngineCoord start;
    long pos_z;
    create_box_coords(&start, pos_x, pos_y, start_z);
    for (pos_z = start_z+256; pos_z <= end_z; pos_z+=256)
    {
        create_box_coords(&end, pos_x, pos_y, pos_z);
        create_line_segment(&start, &end, map_volume_box.color);
        memcpy(&start, &end, sizeof(struct EngineCoord));
    }
}

/**
* Adds a line with constant YZ coords to the drawlist of perspective view.
* @param pos_y The Y coord, constant for whole line.
* @param pos_z The Z coord, constant for whole line.
* @param start_x The X coord of start of the line.
* @param end_x The X coord of end of the line.
*/
static void create_line_const_yz(long pos_y, long pos_z, long start_x, long end_x)
{
    struct EngineCoord end;
    struct EngineCoord start;
    long pos_x;
    create_box_coords(&start, start_x, pos_y, pos_z);
    for (pos_x = start_x+256; pos_x <= end_x; pos_x+=256)
    {
        create_box_coords(&end, pos_x, pos_y, pos_z);
        create_line_segment(&start, &end, map_volume_box.color);
        memcpy(&start, &end, sizeof(struct EngineCoord));
    }
}

void create_map_volume_box(long x, long y, long z, long line_color)
{
    long box_xs;
    long box_xe;
    long box_ys;
    long box_ye;
    long box_zs;
    long box_ze;
    long i;
    long box_color = map_volume_box.color;
    map_volume_box.color = line_color;

    box_xs = map_volume_box.beg_x - x;
    box_ys = y - map_volume_box.beg_y;
    box_ye = y - map_volume_box.end_y;
    box_xe = map_volume_box.end_x - x;

    if ( temp_cluedo_mode )
    {
        box_ze = 2*COORD_PER_STL - z;
    }
    else
    {
        box_ze = 5*COORD_PER_STL - z;
    }

    box_zs = (map_volume_box.floor_height_z << 8) - z;
    if ( box_zs >= box_ze )
    {
      box_zs = box_ze;
    }

    if ( box_xe < box_xs )
    {
        i = map_volume_box.beg_x;
        box_xs = map_volume_box.end_x - x;
        box_xe = map_volume_box.beg_x - x;
        map_volume_box.beg_x = map_volume_box.end_x;
        map_volume_box.end_x = i;
    }

    if ( box_ye < box_ys )
    {
        i = map_volume_box.beg_y;
        box_ys = y - map_volume_box.end_y;
        box_ye = y - map_volume_box.beg_y;
        map_volume_box.beg_y = map_volume_box.end_y;
        map_volume_box.end_y = i;
    }

    // Draw top rectangle
    create_line_const_yz(box_ye, box_zs, box_xs, box_xe);
    create_line_const_yz(box_ys, box_zs, box_xs, box_xe);
    create_line_const_xz(box_xs, box_zs, box_ys, box_ye);
    create_line_const_xz(box_xe, box_zs, box_ys, box_ye);
    // Vertical lines which connect the rectangles
    create_line_const_xy(box_xs, box_ys, box_zs, box_ze);
    create_line_const_xy(box_xe, box_ys, box_zs, box_ze);
    create_line_const_xy(box_xe, box_ye, box_zs, box_ze);
    create_line_const_xy(box_xs, box_ye, box_zs, box_ze);
    // Bottom rectangle
    create_line_const_yz(box_ye, box_ze, box_xs, box_xe);
    create_line_const_yz(box_ys, box_ze, box_xs, box_xe);
    create_line_const_xz(box_xs, box_ze, box_ys, box_ye);
    create_line_const_xz(box_xe, box_ze, box_ys, box_ye);

    map_volume_box.color = box_color;
}

void create_fancy_map_volume_box(struct RoomSpace roomspace, long x, long y, long z, long color, TbBool show_outer_box)
{
    long line_color = color;
    if (show_outer_box)
    {
        line_color = map_volume_box.color; //  set the "inner" box color to the default colour (usually red/green)
    }
    long box_xs;
    long box_xe;
    long box_ys;
    long box_ye;
    long box_zs;
    long box_ze;
    long i;
    long box_color = map_volume_box.color;
    map_volume_box.color = line_color;
    struct MapVolumeBox valid_slabs = map_volume_box;
    // get the 'accurate' roomspace shape instead of the outer box
    valid_slabs.beg_x = subtile_coord((roomspace.left * 3), 0);
    valid_slabs.beg_y = subtile_coord((roomspace.top * 3), 0);
    valid_slabs.end_x = subtile_coord((3*1) + (roomspace.right * 3), 0);
    valid_slabs.end_y = subtile_coord(((3*1) + roomspace.bottom * 3), 0);

    box_xs = valid_slabs.beg_x - x;
    box_ys = y - valid_slabs.beg_y;
    box_ye = y - valid_slabs.end_y;
    box_xe = valid_slabs.end_x - x;

    if ( temp_cluedo_mode )
    {
        box_ze = 2*COORD_PER_STL - z;
    }
    else
    {
        box_ze = 5*COORD_PER_STL - z;
    }

    box_zs = 256 - z;
    if ( box_zs >= box_ze )
    {
      box_zs = box_ze;
    }

    if ( box_xe < box_xs )
    {
        i = valid_slabs.beg_x;
        box_xs = valid_slabs.end_x - x;
        box_xe = valid_slabs.beg_x - x;
        valid_slabs.beg_x = valid_slabs.end_x;
        valid_slabs.end_x = i;
    }

    if ( box_ye > box_ys )
    {
        i = valid_slabs.beg_y;
        box_ys = y - valid_slabs.end_y;
        box_ye = y - valid_slabs.beg_y;
        valid_slabs.beg_y = valid_slabs.end_y;
        valid_slabs.end_y = i;
    }
    for (int roomspace_y = 0; roomspace_y < roomspace.height; roomspace_y++)
    {
        for (int roomspace_x = 0; roomspace_x < roomspace.width; roomspace_x++)
        {
            TbBool is_in_roomspace = roomspace.slab_grid[roomspace_x][roomspace_y];
            int slab_xstart = box_xs + (roomspace_x * 3 * COORD_PER_STL);
            int slab_ystart = box_ys - (roomspace_y * 3 * COORD_PER_STL);
            int slab_xend = box_xs + ((roomspace_x + 1) * 3 * COORD_PER_STL);
            int slab_yend = box_ys - ((roomspace_y + 1) * 3 * COORD_PER_STL);
            if (is_in_roomspace)
            {
                TbBool air_left = (roomspace_x == 0) ? true : (roomspace.slab_grid[roomspace_x-1][roomspace_y] == false);
                TbBool air_right = (roomspace_x == roomspace.width) ? true : (roomspace.slab_grid[roomspace_x+1][roomspace_y] == false);
                TbBool air_above = (roomspace_y == 0) ? true : (roomspace.slab_grid[roomspace_x][roomspace_y-1] == false);
                TbBool air_below = (roomspace_y == roomspace.height) ? true : (roomspace.slab_grid[roomspace_x][roomspace_y+1] == false);
                if (air_left)
                {
                    // Draw top rectangle
                    create_line_const_xz(slab_xstart, box_zs, slab_yend, slab_ystart);
                    // Bottom rectangle
                    create_line_const_xz(slab_xstart, box_ze, slab_yend, slab_ystart);
                    // Vertical lines which connect the rectangles
                    if (air_above)
                    {
                        create_line_const_xy(slab_xstart, slab_ystart, box_zs, box_ze);
                    }
                    if (air_below)
                    {
                        create_line_const_xy(slab_xstart, slab_yend, box_zs, box_ze);
                    }
                }
                if (air_right)
                {
                    // Draw top rectangle
                    create_line_const_xz(slab_xend, box_zs, slab_yend, slab_ystart);
                    // Bottom rectangle
                    create_line_const_xz(slab_xend, box_ze, slab_yend, slab_ystart);
                    // Vertical lines which connect the rectangles
                    if (air_above)
                    {
                        create_line_const_xy(slab_xend, slab_ystart, box_zs, box_ze);
                    }
                    if (air_below)
                    {
                        create_line_const_xy(slab_xend, slab_yend, box_zs, box_ze);
                    }
                }
                if (air_above)
                {
                    // Draw top rectangle
                    create_line_const_yz(slab_ystart, box_zs, slab_xstart, slab_xend);
                    // Bottom rectangle
                    create_line_const_yz(slab_ystart, box_ze, slab_xstart, slab_xend);
                }
                if (air_below)
                {
                    // Draw top rectangle
                    create_line_const_yz(slab_yend, box_zs, slab_xstart, slab_xend);
                    // Bottom rectangle
                    create_line_const_yz(slab_yend, box_ze, slab_xstart, slab_xend);
                }
            }
            else if (!is_in_roomspace) //this handles "inside corners"
            {
                TbBool room_left = (roomspace_x == 0) ? false : roomspace.slab_grid[roomspace_x-1][roomspace_y];
                TbBool room_right = (roomspace_x == roomspace.width) ? false : roomspace.slab_grid[roomspace_x+1][roomspace_y];
                TbBool room_above = (roomspace_y == 0) ? false : roomspace.slab_grid[roomspace_x][roomspace_y-1];
                TbBool room_below = (roomspace_y == roomspace.height) ? false : roomspace.slab_grid[roomspace_x][roomspace_y+1];
                if (room_left)
                {
                    // Vertical lines which connect the rectangles
                    if (room_above)
                    {
                        create_line_const_xy(slab_xstart, slab_ystart, box_zs, box_ze);
                    }
                    if (room_below)
                    {
                        create_line_const_xy(slab_xstart, slab_yend, box_zs, box_ze);
                    }
                }
                if (room_right)
                {
                    // Vertical lines which connect the rectangles
                    if (room_above)
                    {
                        create_line_const_xy(slab_xend, slab_ystart, box_zs, box_ze);
                    }
                    if (room_below)
                    {
                        create_line_const_xy(slab_xend, slab_yend, box_zs, box_ze);
                    }
                }
                if (show_outer_box) // this handles the "outer line" (only when it is not in the roomspace)
                {
                    //draw 2nd line, i.e. the outer line - the one around the edge of the 5x5 cursor, not the valid slabs within the cursor
                    map_volume_box.color = color; // switch to the "secondary colour" (the one passed as a variable if show_outer_box is true)
                    TbBool left_edge   = (roomspace_x == 0)                    ? true : false;
                    TbBool right_edge  = (roomspace_x == roomspace.width - 1)  ? true : false;
                    TbBool top_edge    = (roomspace_y == 0)                    ? true : false;
                    TbBool bottom_edge = (roomspace_y == roomspace.height - 1) ? true : false;
                    if (left_edge)
                    {
                        create_line_const_xz(slab_xstart, box_zs, slab_yend, slab_ystart);
                        create_line_const_xz(slab_xstart, box_ze, slab_yend, slab_ystart);
                        if (top_edge)
                        {
                            create_line_const_xy(slab_xstart, slab_ystart, box_zs, box_ze);
                        }
                        if (bottom_edge)
                        {
                            create_line_const_xy(slab_xstart, slab_yend, box_zs, box_ze);
                        }
                    }
                    if (right_edge)
                    {
                        create_line_const_xz(slab_xend, box_zs, slab_yend, slab_ystart);
                        create_line_const_xz(slab_xend, box_ze, slab_yend, slab_ystart);
                        if (top_edge)
                        {
                            create_line_const_xy(slab_xend, slab_ystart, box_zs, box_ze);
                        }
                        if (bottom_edge)
                        {
                            create_line_const_xy(slab_xend, slab_yend, box_zs, box_ze);
                        }
                    }
                    if (top_edge)
                    {
                        create_line_const_yz(slab_ystart, box_zs, slab_xstart, slab_xend);
                        create_line_const_yz(slab_ystart, box_ze, slab_xstart, slab_xend);
                    }
                    if (bottom_edge)
                    {
                        create_line_const_yz(slab_yend, box_zs, slab_xstart, slab_xend);
                        create_line_const_yz(slab_yend, box_ze, slab_xstart, slab_xend);
                    }
                    map_volume_box.color = line_color; // switch back to default color (red/green) for the inner line
                }
            }
        }
    }

    map_volume_box.color = box_color;
}

static int count_visible_co_user_cursor_boxes(void)
{
    int count = 0;
    for (NetUserId user = 0; user < MAX_NET_USERS; user++) {
        if (get_visible_co_user_cursor_box(user) != NULL) {
            count++;
        }
    }
    return count;
}

static void process_isometric_map_volume_box(long x, long y, long z, NetUserId user)
{
    unsigned char default_color = map_volume_box.color;
    unsigned char line_color = default_color;
    const struct UserState *ustate = get_user_state_prediction(user);
    const struct RoomSpace *render_roomspace = &ustate->render_roomspace;
    // Check if a roomspace is currently being built
    // and if so feed this back to the user
    if ((get_user_state(user)->roomspace.is_active) && ((ustate->work_state == PSt_Sell) || (ustate->work_state == PSt_BuildRoom)))
    {
        line_color = SLC_REDYELLOW; // change the cursor color to indicate to the user that nothing else can be built or sold at the moment
    }
    line_color = get_user_cursor_box_colour(user, line_color);
    if (render_roomspace->render_roomspace_as_box)
    {
        if (render_roomspace->is_roomspace_a_box)
        {
            // This is a basic square box
            create_map_volume_box(x, y, z, line_color);
        }
        else
        {
            // This is a "2-line" square box
            // i.e. an "accurate" box with an outer square box
            map_volume_box.color = line_color;
            create_fancy_map_volume_box(*render_roomspace, x, y, z, get_user_cursor_box_colour(user, (render_roomspace->slab_count == 0) ? SLC_RED : SLC_BROWN), true);
        }
    }
    else
    {
        // This is an "accurate"/"automagic" box
        create_fancy_map_volume_box(*render_roomspace, x, y, z, line_color, false);
    }
    map_volume_box.color = default_color;
}

static void process_isometric_map_volume_boxes(long x, long y, long z)
{
    const NetUserId displayed = get_displayed_user();
    if (map_volume_box.visible && should_draw_cursor_box(displayed)) {
        process_isometric_map_volume_box(x, y, z, displayed);
    }
    const struct MapVolumeBox own_box = map_volume_box;
    for (NetUserId user = 0; user < MAX_NET_USERS; user++) {
        const struct MapVolumeBox *box = get_visible_co_user_cursor_box(user);
        if (box != NULL) {
            map_volume_box = *box;
            process_isometric_map_volume_box(x, y, z, user);
        }
    }
    map_volume_box = own_box;
}

static void do_a_trig_gourad_tr(struct EngineCoord *engine_coordinate_1, struct EngineCoord *engine_coordinate_2, struct EngineCoord *engine_coordinate_3, short textr_idx, long argument5)
{
    struct BucketKindPolygonNearFP *triangle_bucket_near_1;
    struct BucketKindPolygonNearFP *triangle_bucket_near_2;
    struct BucketKindPolygonNearFP *triangle_bucket_near_3;
    struct BucketKindPolygonNearFP *triangle_bucket_near_4;
    struct BucketKindPolygonStandard *triangle_bucket_far;
    struct PolyPoint *polypoint1;
    struct PolyPoint *polypoint2;
    struct PolyPoint *polypoint3;
    struct XYZ *xyz1;
    struct XYZ *xyz2;
    struct XYZ *xyz3;
    struct XYZ *xyz4;
    struct XYZ *xyz5;
    struct XYZ *xyz6;
    short coordinate_1_frustum = engine_coordinate_1->clip_flags;
    short coordinate_2_frustum = engine_coordinate_2->clip_flags;
    short coordinate_3_frustum = engine_coordinate_3->clip_flags;

    if (((unsigned short)coordinate_1_frustum & (unsigned short)(coordinate_2_frustum & coordinate_3_frustum) & 0x1F8) == 0 && (engine_coordinate_1->view_height - engine_coordinate_2->view_height) * (engine_coordinate_3->view_width - engine_coordinate_2->view_width) + (engine_coordinate_3->view_height - engine_coordinate_2->view_height) * (engine_coordinate_2->view_width - engine_coordinate_1->view_width) > 0)
    {
        int choose_largest_z = engine_coordinate_1->z;
        if (engine_coordinate_2->z > choose_largest_z)
            choose_largest_z = engine_coordinate_2->z;
        if (engine_coordinate_3->z > choose_largest_z)
            choose_largest_z = engine_coordinate_3->z;
        int divided_z = choose_largest_z / 16;
        if (getpoly < poly_pool_end)
        {
            if ((((uint8_t)coordinate_3_frustum | (uint8_t)(coordinate_2_frustum | coordinate_1_frustum)) & 3) != 0)
            {
                triangle_bucket_near_1 = (struct BucketKindPolygonNearFP *)getpoly;
                getpoly += sizeof(struct BucketKindPolygonNearFP);
                triangle_bucket_near_1->subtype = splittypes[16 * (engine_coordinate_3->clip_flags & 3) + 4 * (engine_coordinate_1->clip_flags & 3) + (engine_coordinate_2->clip_flags & 3)];
                triangle_bucket_near_1->b.next = buckets[divided_z];
                triangle_bucket_near_1->b.kind = QK_PolygonNearFP;
                buckets[divided_z] = &triangle_bucket_near_1->b;
                triangle_bucket_near_1->block = textr_idx;
                triangle_bucket_near_1->vertex_first.X = engine_coordinate_1->view_width;
                triangle_bucket_near_1->vertex_first.Y = engine_coordinate_1->view_height;
                triangle_bucket_near_1->vertex_first.U = texture_scroll.x.val;
                triangle_bucket_near_1->vertex_first.V = texture_scroll.y.val;

                int coordinate_1_lightness = engine_coordinate_1->shade_intensity;
                int coordinate_1_distance = engine_coordinate_1->render_distance;

                if (argument5 >= 0)
                    coordinate_1_lightness = (coordinate_1_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_nearby_1;
                if (fade_min >= coordinate_1_distance)
                {
                    apply_lighting_to_triangle_nearby_1 = coordinate_1_lightness << 8;
                }
                else if (fade_max > coordinate_1_distance)
                {
                    apply_lighting_to_triangle_nearby_1 = coordinate_1_lightness * (fade_scaler - coordinate_1_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_nearby_1 = 0x8000;
                }

                triangle_bucket_near_1->vertex_first.S = apply_lighting_to_triangle_nearby_1;
                triangle_bucket_near_1->vertex_second.X = engine_coordinate_2->view_width;
                triangle_bucket_near_1->vertex_second.Y = engine_coordinate_2->view_height;
                triangle_bucket_near_1->vertex_second.U = 0x1FFFFF + texture_scroll.x.val;
                triangle_bucket_near_1->vertex_second.V = texture_scroll.y.val;

                int coordinate_2_lightness = engine_coordinate_2->shade_intensity;
                int coordinate_2_distance = engine_coordinate_2->render_distance;

                if (argument5 >= 0)
                    coordinate_2_lightness = (coordinate_2_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_nearby_2;
                if (coordinate_2_distance <= fade_min)
                {
                    apply_lighting_to_triangle_nearby_2 = coordinate_2_lightness << 8;
                }
                else if (coordinate_2_distance < fade_max)
                {
                    apply_lighting_to_triangle_nearby_2 = coordinate_2_lightness * (fade_scaler - coordinate_2_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_nearby_2 = 0x8000;
                }

                triangle_bucket_near_1->vertex_second.S = apply_lighting_to_triangle_nearby_2;
                triangle_bucket_near_1->vertex_third.X = engine_coordinate_3->view_width;
                triangle_bucket_near_1->vertex_third.Y = engine_coordinate_3->view_height;
                triangle_bucket_near_1->vertex_third.U = 0x1FFFFF + texture_scroll.x.val;
                triangle_bucket_near_1->vertex_third.V = 0x1FFFFF + texture_scroll.y.val;

                int coordinate_3_lightness = engine_coordinate_3->shade_intensity;
                int coordinate_3_distance = engine_coordinate_3->render_distance;

                if (argument5 >= 0)
                    coordinate_3_lightness = (coordinate_3_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_nearby_3;
                if (fade_min >= coordinate_3_distance)
                {
                    apply_lighting_to_triangle_nearby_3 = coordinate_3_lightness << 8;
                }
                else if (fade_max > coordinate_3_distance)
                {
                    apply_lighting_to_triangle_nearby_3 = coordinate_3_lightness * (fade_scaler - coordinate_3_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_nearby_3 = 0x8000;
                }

                triangle_bucket_near_1->vertex_third.S = apply_lighting_to_triangle_nearby_3;

                int coordinate_1_z = engine_coordinate_1->z;
                if (coordinate_1_z >= 32)
                {
                    int coordinate_2_z = engine_coordinate_2->z;
                    int coordinate_3_z = engine_coordinate_3->z;
                    if (coordinate_2_z >= 32)
                    {
                        if (coordinate_3_z >= 32)
                        {
                            triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x;
                            triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y;
                            triangle_bucket_near_1->coordinate_first.z = engine_coordinate_1->z;
                            xyz5 = &triangle_bucket_near_1->coordinate_second;
                            triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x;
                            xyz6 = &triangle_bucket_near_1->coordinate_third;
                            xyz5->y = engine_coordinate_2->y;
                            xyz5->z = engine_coordinate_2->z;
                            xyz6->x = engine_coordinate_3->x;
                            xyz6->y = engine_coordinate_3->y;
                            xyz6->z = engine_coordinate_3->z;
                        }
                        else
                        {
                            triangle_bucket_near_4 = (struct BucketKindPolygonNearFP *)getpoly;
                            getpoly += sizeof(struct BucketKindPolygonNearFP);
                            triangle_bucket_near_4->subtype = splittypes[16 * (engine_coordinate_3->clip_flags & 3) + 4 * (engine_coordinate_1->clip_flags & 3) + (engine_coordinate_2->clip_flags & 3)];
                            triangle_bucket_near_4->b.next = buckets[divided_z];
                            triangle_bucket_near_4->b.kind = QK_PolygonNearFP;
                            buckets[divided_z] = &triangle_bucket_near_4->b;
                            triangle_bucket_near_4->block = textr_idx;
                            triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x;
                            triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y;
                            triangle_bucket_near_1->coordinate_first.z = engine_coordinate_1->z;
                            triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x;
                            triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y;
                            triangle_bucket_near_1->coordinate_second.z = engine_coordinate_2->z;
                            memcpy(&triangle_bucket_near_4->vertex_third, &triangle_bucket_near_1->vertex_third, sizeof(triangle_bucket_near_4->vertex_third));
                            memcpy(&triangle_bucket_near_4->vertex_second, &triangle_bucket_near_1->vertex_second, sizeof(triangle_bucket_near_4->vertex_second));

                            int z_ratio_1 = ((32 - engine_coordinate_3->z) << 8) / (engine_coordinate_1->z - engine_coordinate_3->z);

                            triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x + ((z_ratio_1 * (engine_coordinate_1->x - engine_coordinate_3->x)) >> 8);
                            triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y + ((z_ratio_1 * (engine_coordinate_1->y - engine_coordinate_3->y)) >> 8);
                            triangle_bucket_near_1->coordinate_third.z = 32;
                            perspective(&triangle_bucket_near_1->coordinate_third, &triangle_bucket_near_1->vertex_third);
                            triangle_bucket_near_1->vertex_third.U += (z_ratio_1 * (triangle_bucket_near_1->vertex_first.U - triangle_bucket_near_1->vertex_third.U)) >> 8;
                            triangle_bucket_near_1->vertex_third.V += (z_ratio_1 * (triangle_bucket_near_1->vertex_first.V - triangle_bucket_near_1->vertex_third.V)) >> 8;

                            int light_factor_1 = triangle_bucket_near_1->vertex_third.S;
                            int light_delta_1 = (z_ratio_1 * (triangle_bucket_near_1->vertex_first.S - light_factor_1)) >> 8;

                            polypoint3 = &triangle_bucket_near_1->vertex_third;
                            xyz4 = &triangle_bucket_near_1->coordinate_third;
                            xyz4[-3].z = light_factor_1 + light_delta_1;
                            memcpy(&triangle_bucket_near_4->vertex_first, polypoint3, sizeof(triangle_bucket_near_4->vertex_first));
                            triangle_bucket_near_4->coordinate_first.x = xyz4->x;
                            triangle_bucket_near_4->coordinate_first.y = xyz4->y;
                            triangle_bucket_near_4->coordinate_first.z = xyz4->z;
                            triangle_bucket_near_4->coordinate_second.x = engine_coordinate_2->x;
                            triangle_bucket_near_4->coordinate_second.y = engine_coordinate_2->y;
                            triangle_bucket_near_4->coordinate_second.z = engine_coordinate_2->z;

                            int z_ratio_2 = ((32 - engine_coordinate_3->z) << 8) / (engine_coordinate_2->z - engine_coordinate_3->z);

                            triangle_bucket_near_4->coordinate_third.x = engine_coordinate_3->x + ((z_ratio_2 * (engine_coordinate_2->x - engine_coordinate_3->x)) >> 8);
                            triangle_bucket_near_4->coordinate_third.y = engine_coordinate_3->y + ((z_ratio_2 * (engine_coordinate_2->y - engine_coordinate_3->y)) >> 8);
                            triangle_bucket_near_4->coordinate_third.z = 32;
                            perspective(&triangle_bucket_near_4->coordinate_third, &triangle_bucket_near_4->vertex_third);
                            triangle_bucket_near_4->vertex_third.U += (z_ratio_2 * (triangle_bucket_near_4->vertex_second.U - triangle_bucket_near_4->vertex_third.U)) >> 8;
                            triangle_bucket_near_4->vertex_third.V += (z_ratio_2 * (triangle_bucket_near_4->vertex_second.V - triangle_bucket_near_4->vertex_third.V)) >> 8;
                            triangle_bucket_near_4->vertex_third.S += (z_ratio_2 * (triangle_bucket_near_4->vertex_second.S - triangle_bucket_near_4->vertex_third.S)) >> 8;
                        }
                    }
                    else if (coordinate_3_z >= 32)
                    {
                        triangle_bucket_near_3 = (struct BucketKindPolygonNearFP *)getpoly;
                        getpoly += sizeof(struct BucketKindPolygonNearFP);
                        triangle_bucket_near_3->subtype = splittypes[16 * (engine_coordinate_3->clip_flags & 3) + 4 * (engine_coordinate_1->clip_flags & 3) + (engine_coordinate_2->clip_flags & 3)];
                        triangle_bucket_near_3->b.next = buckets[divided_z];
                        triangle_bucket_near_3->b.kind = QK_PolygonNearFP;
                        buckets[divided_z] = &triangle_bucket_near_3->b;
                        triangle_bucket_near_3->block = textr_idx;
                        triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x;
                        triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y;
                        triangle_bucket_near_1->coordinate_first.z = engine_coordinate_1->z;
                        triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x;
                        triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y;
                        triangle_bucket_near_1->coordinate_third.z = engine_coordinate_3->z;
                        memcpy(&triangle_bucket_near_3->vertex_second, &triangle_bucket_near_1->vertex_second, sizeof(triangle_bucket_near_3->vertex_second));
                        memcpy(&triangle_bucket_near_3->vertex_third, &triangle_bucket_near_1->vertex_third, sizeof(triangle_bucket_near_3->vertex_third));

                        int z_split_1 = ((32 - engine_coordinate_2->z) << 8) / (engine_coordinate_1->z - engine_coordinate_2->z);

                        triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x + ((z_split_1 * (engine_coordinate_1->x - engine_coordinate_2->x)) >> 8);
                        triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y + ((z_split_1 * (engine_coordinate_1->y - engine_coordinate_2->y)) >> 8);
                        triangle_bucket_near_1->coordinate_second.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_second, &triangle_bucket_near_1->vertex_second);
                        triangle_bucket_near_1->vertex_second.U += (z_split_1 * (triangle_bucket_near_1->vertex_first.U - triangle_bucket_near_1->vertex_second.U)) >> 8;
                        triangle_bucket_near_1->vertex_second.V += (z_split_1 * (triangle_bucket_near_1->vertex_first.V - triangle_bucket_near_1->vertex_second.V)) >> 8;

                        int light_base_1 = triangle_bucket_near_1->vertex_second.S;
                        int light_delta_2 = (z_split_1 * (triangle_bucket_near_1->vertex_first.S - light_base_1)) >> 8;

                        polypoint2 = &triangle_bucket_near_1->vertex_second;
                        xyz3 = &triangle_bucket_near_1->coordinate_second;
                        xyz3[-3].x = light_base_1 + light_delta_2;
                        memcpy(&triangle_bucket_near_3->vertex_first, polypoint2, sizeof(triangle_bucket_near_3->vertex_first));
                        triangle_bucket_near_3->coordinate_first.x = xyz3->x;
                        triangle_bucket_near_3->coordinate_first.y = xyz3->y;
                        triangle_bucket_near_3->coordinate_first.z = xyz3->z;
                        triangle_bucket_near_3->coordinate_third.x = engine_coordinate_3->x;
                        triangle_bucket_near_3->coordinate_third.y = engine_coordinate_3->y;
                        triangle_bucket_near_3->coordinate_third.z = engine_coordinate_3->z;

                        int z_ratio_3 = ((32 - engine_coordinate_2->z) << 8) / (engine_coordinate_3->z - engine_coordinate_2->z);

                        triangle_bucket_near_3->coordinate_second.x = engine_coordinate_2->x + ((z_ratio_3 * (engine_coordinate_3->x - engine_coordinate_2->x)) >> 8);
                        triangle_bucket_near_3->coordinate_second.y = engine_coordinate_2->y + ((z_ratio_3 * (engine_coordinate_3->y - engine_coordinate_2->y)) >> 8);
                        triangle_bucket_near_3->coordinate_second.z = 32;
                        perspective(&triangle_bucket_near_3->coordinate_second, &triangle_bucket_near_3->vertex_second);
                        triangle_bucket_near_3->vertex_second.U += (z_ratio_3 * (triangle_bucket_near_3->vertex_third.U - triangle_bucket_near_3->vertex_second.U)) >> 8;
                        triangle_bucket_near_3->vertex_second.V += (z_ratio_3 * (triangle_bucket_near_3->vertex_third.V - triangle_bucket_near_3->vertex_second.V)) >> 8;
                        triangle_bucket_near_3->vertex_second.S += (z_ratio_3 * (triangle_bucket_near_3->vertex_third.S - triangle_bucket_near_3->vertex_second.S)) >> 8;
                    }
                    else
                    {
                        int z_split_2 = ((32 - coordinate_2_z) << 8) / (coordinate_1_z - coordinate_2_z);

                        triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x + ((z_split_2 * (engine_coordinate_1->x - engine_coordinate_2->x)) >> 8);
                        triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y + ((z_split_2 * (engine_coordinate_1->y - engine_coordinate_2->y)) >> 8);
                        triangle_bucket_near_1->coordinate_second.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_second, &triangle_bucket_near_1->vertex_second);
                        triangle_bucket_near_1->vertex_second.U += (z_split_2 * (triangle_bucket_near_1->vertex_first.U - triangle_bucket_near_1->vertex_second.U)) >> 8;
                        triangle_bucket_near_1->vertex_second.V += (z_split_2 * (triangle_bucket_near_1->vertex_first.V - triangle_bucket_near_1->vertex_second.V)) >> 8;
                        triangle_bucket_near_1->vertex_second.S += (z_split_2 * (triangle_bucket_near_1->vertex_first.S - triangle_bucket_near_1->vertex_second.S)) >> 8;

                        int z_ratio_4 = ((32 - engine_coordinate_3->z) << 8) / (engine_coordinate_1->z - engine_coordinate_3->z);

                        triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x + ((z_ratio_4 * (engine_coordinate_1->x - engine_coordinate_3->x)) >> 8);
                        triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y + ((z_ratio_4 * (engine_coordinate_1->y - engine_coordinate_3->y)) >> 8);
                        triangle_bucket_near_1->coordinate_third.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_third, &triangle_bucket_near_1->vertex_third);
                        triangle_bucket_near_1->vertex_third.U += (z_ratio_4 * (triangle_bucket_near_1->vertex_first.U - triangle_bucket_near_1->vertex_third.U)) >> 8;
                        triangle_bucket_near_1->vertex_third.V += (z_ratio_4 * (triangle_bucket_near_1->vertex_first.V - triangle_bucket_near_1->vertex_third.V)) >> 8;

                        int light_base_2 = triangle_bucket_near_1->vertex_first.S;
                        int light_base_3 = triangle_bucket_near_1->vertex_third.S;

                        xyz2 = &triangle_bucket_near_1->coordinate_first;
                        xyz2[-1].z = light_base_3 + ((z_ratio_4 * (light_base_2 - light_base_3)) >> 8);
                        xyz2->x = engine_coordinate_1->x;
                        xyz2->y = engine_coordinate_1->y;
                        xyz2->z = engine_coordinate_1->z;
                    }
                }
                else if (engine_coordinate_2->z >= 32)
                {
                    if (engine_coordinate_3->z >= 32)
                    {
                        triangle_bucket_near_2 = (struct BucketKindPolygonNearFP *)getpoly;
                        getpoly += sizeof(struct BucketKindPolygonNearFP);
                        triangle_bucket_near_2->subtype = splittypes[16 * (engine_coordinate_3->clip_flags & 3) + 4 * (engine_coordinate_1->clip_flags & 3) + (engine_coordinate_2->clip_flags & 3)];
                        triangle_bucket_near_2->b.next = buckets[divided_z];
                        triangle_bucket_near_2->b.kind = QK_PolygonNearFP;
                        buckets[divided_z] = &triangle_bucket_near_2->b;
                        triangle_bucket_near_2->block = textr_idx;
                        triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x;
                        triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y;
                        triangle_bucket_near_1->coordinate_second.z = engine_coordinate_2->z;
                        triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x;
                        triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y;
                        triangle_bucket_near_1->coordinate_third.z = engine_coordinate_3->z;
                        memcpy(&triangle_bucket_near_2->vertex_first, &triangle_bucket_near_1->vertex_first, sizeof(triangle_bucket_near_2->vertex_first));
                        memcpy(&triangle_bucket_near_2->vertex_third, &triangle_bucket_near_1->vertex_third, sizeof(triangle_bucket_near_2->vertex_third));

                        int z_split_3 = ((32 - engine_coordinate_1->z) << 8) / (engine_coordinate_2->z - engine_coordinate_1->z);

                        triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x + ((z_split_3 * (engine_coordinate_2->x - engine_coordinate_1->x)) >> 8);
                        triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y + ((z_split_3 * (engine_coordinate_2->y - engine_coordinate_1->y)) >> 8);
                        triangle_bucket_near_1->coordinate_first.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_first, &triangle_bucket_near_1->vertex_first);
                        triangle_bucket_near_1->vertex_first.U += (z_split_3 * (triangle_bucket_near_1->vertex_second.U - triangle_bucket_near_1->vertex_first.U)) >> 8;
                        triangle_bucket_near_1->vertex_first.V += (z_split_3 * (triangle_bucket_near_1->vertex_second.V - triangle_bucket_near_1->vertex_first.V)) >> 8;

                        int light_base_4 = triangle_bucket_near_1->vertex_first.S;
                        int light_delta_3 = (z_split_3 * (triangle_bucket_near_1->vertex_second.S - light_base_4)) >> 8;

                        polypoint1 = &triangle_bucket_near_1->vertex_first;
                        xyz1 = &triangle_bucket_near_1->coordinate_first;
                        xyz1[-4].y = light_base_4 + light_delta_3;
                        memcpy(&triangle_bucket_near_2->vertex_second, polypoint1, sizeof(triangle_bucket_near_2->vertex_second));
                        triangle_bucket_near_2->coordinate_second.x = xyz1->x;
                        triangle_bucket_near_2->coordinate_second.y = xyz1->y;
                        triangle_bucket_near_2->coordinate_second.z = xyz1->z;
                        triangle_bucket_near_2->coordinate_third.x = engine_coordinate_3->x;
                        triangle_bucket_near_2->coordinate_third.y = engine_coordinate_3->y;
                        triangle_bucket_near_2->coordinate_third.z = engine_coordinate_3->z;

                        int z_ratio_5 = ((32 - engine_coordinate_1->z) << 8) / (engine_coordinate_3->z - engine_coordinate_1->z);

                        triangle_bucket_near_2->coordinate_first.x = engine_coordinate_1->x + ((z_ratio_5 * (engine_coordinate_3->x - engine_coordinate_1->x)) >> 8);
                        triangle_bucket_near_2->coordinate_first.y = engine_coordinate_1->y + ((z_ratio_5 * (engine_coordinate_3->y - engine_coordinate_1->y)) >> 8);
                        triangle_bucket_near_2->coordinate_first.z = 32;
                        perspective(&triangle_bucket_near_2->coordinate_first, &triangle_bucket_near_2->vertex_first);
                        triangle_bucket_near_2->vertex_first.U += (z_ratio_5 * (triangle_bucket_near_2->vertex_third.U - triangle_bucket_near_2->vertex_first.U)) >> 8;
                        triangle_bucket_near_2->vertex_first.V += (z_ratio_5 * (triangle_bucket_near_2->vertex_third.V - triangle_bucket_near_2->vertex_first.V)) >> 8;
                        triangle_bucket_near_2->vertex_first.S += (z_ratio_5 * (triangle_bucket_near_2->vertex_third.S - triangle_bucket_near_2->vertex_first.S)) >> 8;
                    }
                    else
                    {
                        triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x;
                        triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y;
                        triangle_bucket_near_1->coordinate_second.z = engine_coordinate_2->z;

                        int z_split_4 = ((32 - engine_coordinate_1->z) << 8) / (engine_coordinate_2->z - engine_coordinate_1->z);

                        triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x + ((z_split_4 * (engine_coordinate_2->x - engine_coordinate_1->x)) >> 8);
                        triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y + ((z_split_4 * (engine_coordinate_2->y - engine_coordinate_1->y)) >> 8);
                        triangle_bucket_near_1->coordinate_first.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_first, &triangle_bucket_near_1->vertex_first);
                        triangle_bucket_near_1->vertex_first.U += (z_split_4 * (triangle_bucket_near_1->vertex_second.U - triangle_bucket_near_1->vertex_first.U)) >> 8;
                        triangle_bucket_near_1->vertex_first.V += (z_split_4 * (triangle_bucket_near_1->vertex_second.V - triangle_bucket_near_1->vertex_first.V)) >> 8;
                        triangle_bucket_near_1->vertex_first.S += (z_split_4 * (triangle_bucket_near_1->vertex_second.S - triangle_bucket_near_1->vertex_first.S)) >> 8;

                        int z_ratio_6 = ((32 - engine_coordinate_3->z) << 8) / (engine_coordinate_2->z - engine_coordinate_3->z);

                        triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x + ((z_ratio_6 * (engine_coordinate_2->x - engine_coordinate_3->x)) >> 8);
                        triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y + ((z_ratio_6 * (engine_coordinate_2->y - engine_coordinate_3->y)) >> 8);
                        triangle_bucket_near_1->coordinate_third.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_third, &triangle_bucket_near_1->vertex_third);
                        triangle_bucket_near_1->vertex_third.U += (z_ratio_6 * (triangle_bucket_near_1->vertex_second.U - triangle_bucket_near_1->vertex_third.U)) >> 8;
                        triangle_bucket_near_1->vertex_third.V += (z_ratio_6 * (triangle_bucket_near_1->vertex_second.V - triangle_bucket_near_1->vertex_third.V)) >> 8;
                        triangle_bucket_near_1->vertex_third.S += (z_ratio_6 * (triangle_bucket_near_1->vertex_second.S - triangle_bucket_near_1->vertex_third.S)) >> 8;
                    }
                }
                else
                {
                    triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x;
                    triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y;
                    triangle_bucket_near_1->coordinate_third.z = engine_coordinate_3->z;

                    int z_ratio_7 = ((32 - engine_coordinate_1->z) << 8) / (engine_coordinate_3->z - engine_coordinate_1->z);

                    triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x + ((z_ratio_7 * (engine_coordinate_3->x - engine_coordinate_1->x)) >> 8);
                    triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y + ((z_ratio_7 * (engine_coordinate_3->y - engine_coordinate_1->y)) >> 8);
                    triangle_bucket_near_1->coordinate_first.z = 32;
                    perspective(&triangle_bucket_near_1->coordinate_first, &triangle_bucket_near_1->vertex_first);
                    triangle_bucket_near_1->vertex_first.U += (z_ratio_7 * (triangle_bucket_near_1->vertex_third.U - triangle_bucket_near_1->vertex_first.U)) >> 8;
                    triangle_bucket_near_1->vertex_first.V += (z_ratio_7 * (triangle_bucket_near_1->vertex_third.V - triangle_bucket_near_1->vertex_first.V)) >> 8;
                    triangle_bucket_near_1->vertex_first.S += (z_ratio_7 * (triangle_bucket_near_1->vertex_third.S - triangle_bucket_near_1->vertex_first.S)) >> 8;

                    int z_ratio_8 = ((32 - engine_coordinate_2->z) << 8) / (engine_coordinate_3->z - engine_coordinate_2->z);

                    triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x + ((z_ratio_8 * (engine_coordinate_3->x - engine_coordinate_2->x)) >> 8);
                    triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y + ((z_ratio_8 * (engine_coordinate_3->y - engine_coordinate_2->y)) >> 8);
                    triangle_bucket_near_1->coordinate_second.z = 32;
                    perspective(&triangle_bucket_near_1->coordinate_second, &triangle_bucket_near_1->vertex_second);
                    triangle_bucket_near_1->vertex_second.U += (z_ratio_8 * (triangle_bucket_near_1->vertex_third.U - triangle_bucket_near_1->vertex_second.U)) >> 8;
                    triangle_bucket_near_1->vertex_second.V += (z_ratio_8 * (triangle_bucket_near_1->vertex_third.V - triangle_bucket_near_1->vertex_second.V)) >> 8;
                    triangle_bucket_near_1->vertex_second.S += (z_ratio_8 * (triangle_bucket_near_1->vertex_third.S - triangle_bucket_near_1->vertex_second.S)) >> 8;
                }
            }
            else
            {
                triangle_bucket_far = (struct BucketKindPolygonStandard *)getpoly;
                getpoly += sizeof(struct BucketKindPolygonStandard);
                triangle_bucket_far->b.next = buckets[divided_z];
                triangle_bucket_far->b.kind = QK_PolygonStandard;
                triangle_bucket_far->wall_texture = (struct WallTextureRegion){0};
                buckets[divided_z] = &triangle_bucket_far->b;

                triangle_bucket_far->block = textr_idx;
                triangle_bucket_far->vertex_first.X = engine_coordinate_1->view_width;
                triangle_bucket_far->vertex_first.Y = engine_coordinate_1->view_height;
                triangle_bucket_far->vertex_first.U = texture_scroll.x.val;
                triangle_bucket_far->vertex_first.V = texture_scroll.y.val;

                int coordinate_1_lightness = engine_coordinate_1->shade_intensity;
                int coordinate_1_distance = engine_coordinate_1->render_distance;

                if (argument5 >= 0)
                    coordinate_1_lightness = (coordinate_1_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_far_1;
                if (coordinate_1_distance <= fade_min)
                {
                    apply_lighting_to_triangle_far_1 = coordinate_1_lightness << 8;
                }
                else if (coordinate_1_distance < fade_max)
                {
                    apply_lighting_to_triangle_far_1 = coordinate_1_lightness * (fade_scaler - coordinate_1_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_far_1 = 0x8000;
                }

                triangle_bucket_far->vertex_first.S = apply_lighting_to_triangle_far_1;
                triangle_bucket_far->vertex_second.X = engine_coordinate_2->view_width;
                triangle_bucket_far->vertex_second.Y = engine_coordinate_2->view_height;
                triangle_bucket_far->vertex_second.U = 0x1FFFFF + texture_scroll.x.val;
                triangle_bucket_far->vertex_second.V = texture_scroll.y.val;

                int coordinate_2_lightness = engine_coordinate_2->shade_intensity;
                int coordinate_2_distance = engine_coordinate_2->render_distance;

                if (argument5 >= 0)
                    coordinate_2_lightness = (coordinate_2_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_far_2;
                if (coordinate_2_distance <= fade_min)
                {
                    apply_lighting_to_triangle_far_2 = coordinate_2_lightness << 8;
                }
                else if (coordinate_2_distance < fade_max)
                {
                    apply_lighting_to_triangle_far_2 = coordinate_2_lightness * (fade_scaler - coordinate_2_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_far_2 = 0x8000;
                }

                triangle_bucket_far->vertex_second.S = apply_lighting_to_triangle_far_2;
                triangle_bucket_far->vertex_third.X = engine_coordinate_3->view_width;
                triangle_bucket_far->vertex_third.Y = engine_coordinate_3->view_height;
                triangle_bucket_far->vertex_third.U = 0x1FFFFF + texture_scroll.x.val;
                triangle_bucket_far->vertex_third.V = 0x1FFFFF + texture_scroll.y.val;

                int coordinate_3_lightness = engine_coordinate_3->shade_intensity;
                int coordinate_3_distance = engine_coordinate_3->render_distance;

                if (argument5 >= 0)
                    coordinate_3_lightness = (coordinate_3_lightness * (3 * argument5 + 81920)) >> 17;

                if (coordinate_3_distance <= fade_min)
                {
                    triangle_bucket_far->vertex_third.S = coordinate_3_lightness << 8;
                }
                else if (coordinate_3_distance < fade_max)
                {
                    triangle_bucket_far->vertex_third.S = coordinate_3_lightness * (fade_scaler - coordinate_3_distance) / fade_range + 0x8000;
                }
                else
                {
                    triangle_bucket_far->vertex_third.S = 0x8000;
                }
            }
        }
    }
}

static void do_a_trig_gourad_bl(struct EngineCoord *engine_coordinate_1, struct EngineCoord *engine_coordinate_2, struct EngineCoord *engine_coordinate_3, short argument4, long argument5)
{
    struct BucketKindPolygonNearFP *triangle_bucket_near_1;
    struct BucketKindPolygonNearFP *triangle_bucket_near_2;
    struct BucketKindPolygonNearFP *triangle_bucket_near_3;
    struct BucketKindPolygonNearFP *triangle_bucket_near_4;
    struct BucketKindPolygonStandard *triangle_bucket_far;
    struct PolyPoint *polypoint1;
    struct PolyPoint *polypoint2;
    struct PolyPoint *polypoint3;
    struct XYZ *xyz1;
    struct XYZ *xyz2;
    struct XYZ *xyz3;
    struct XYZ *xyz4;
    struct XYZ *xyz5;
    struct XYZ *xyz6;
    short coordinate_1_frustum = engine_coordinate_1->clip_flags;
    short coordinate_2_frustum = engine_coordinate_2->clip_flags;
    short coordinate_3_frustum = engine_coordinate_3->clip_flags;

    if (((unsigned short)coordinate_2_frustum & (unsigned short)(coordinate_3_frustum & coordinate_1_frustum) & 0x1F8) == 0 && (engine_coordinate_2->view_width - engine_coordinate_1->view_width) * (engine_coordinate_3->view_height - engine_coordinate_2->view_height) + (engine_coordinate_3->view_width - engine_coordinate_2->view_width) * (engine_coordinate_1->view_height - engine_coordinate_2->view_height) > 0)
    {
        int choose_smallest_z = engine_coordinate_1->z;
        if (choose_smallest_z < engine_coordinate_2->z)
            choose_smallest_z = engine_coordinate_2->z;
        if (choose_smallest_z < engine_coordinate_3->z)
            choose_smallest_z = engine_coordinate_3->z;
        int divided_z = choose_smallest_z / 16;
        if (getpoly < poly_pool_end)
        {
            if ((((uint8_t)coordinate_1_frustum | (uint8_t)(coordinate_3_frustum | coordinate_2_frustum)) & 3) != 0)
            {
                triangle_bucket_near_1 = (struct BucketKindPolygonNearFP *)getpoly;
                getpoly += sizeof(struct BucketKindPolygonNearFP);
                triangle_bucket_near_1->subtype = splittypes[16 * (engine_coordinate_3->clip_flags & 3) + 4 * (engine_coordinate_1->clip_flags & 3) + (engine_coordinate_2->clip_flags & 3)];
                triangle_bucket_near_1->b.next = buckets[divided_z];
                triangle_bucket_near_1->b.kind = QK_PolygonNearFP;
                buckets[divided_z] = &triangle_bucket_near_1->b;
                triangle_bucket_near_1->block = argument4;

                triangle_bucket_near_1->vertex_first.X = engine_coordinate_1->view_width;
                triangle_bucket_near_1->vertex_first.Y = engine_coordinate_1->view_height;
                triangle_bucket_near_1->vertex_first.U = 0x1FFFFF + texture_scroll.x.val;
                triangle_bucket_near_1->vertex_first.V = 0x1FFFFF + texture_scroll.y.val;

                int coordinate_1_lightness = engine_coordinate_1->shade_intensity;
                int coordinate_1_distance = engine_coordinate_1->render_distance;

                if (argument5 >= 0)
                    coordinate_1_lightness = (coordinate_1_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_nearby_1;
                if (coordinate_1_distance <= fade_min)
                {
                    apply_lighting_to_triangle_nearby_1 = coordinate_1_lightness << 8;
                }
                else if (coordinate_1_distance < fade_max)
                {
                    apply_lighting_to_triangle_nearby_1 = coordinate_1_lightness * (fade_scaler - coordinate_1_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_nearby_1 = 0x8000;
                }

                triangle_bucket_near_1->vertex_first.S = apply_lighting_to_triangle_nearby_1;
                triangle_bucket_near_1->vertex_second.X = engine_coordinate_2->view_width;
                triangle_bucket_near_1->vertex_second.Y = engine_coordinate_2->view_height;
                triangle_bucket_near_1->vertex_second.U = texture_scroll.x.val;
                triangle_bucket_near_1->vertex_second.V = 0x1FFFFF + texture_scroll.y.val;

                int coordinate_2_lightness = engine_coordinate_2->shade_intensity;
                int coordinate_2_distance = engine_coordinate_2->render_distance;

                if (argument5 >= 0)
                    coordinate_2_lightness = (coordinate_2_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_nearby_2;
                if (coordinate_2_distance <= fade_min)
                {
                    apply_lighting_to_triangle_nearby_2 = coordinate_2_lightness << 8;
                }
                else if (coordinate_2_distance < fade_max)
                {
                    apply_lighting_to_triangle_nearby_2 = coordinate_2_lightness * (fade_scaler - coordinate_2_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_nearby_2 = 0x8000;
                }

                triangle_bucket_near_1->vertex_second.S = apply_lighting_to_triangle_nearby_2;
                triangle_bucket_near_1->vertex_third.X = engine_coordinate_3->view_width;
                triangle_bucket_near_1->vertex_third.Y = engine_coordinate_3->view_height;
                triangle_bucket_near_1->vertex_third.U = texture_scroll.x.val;
                triangle_bucket_near_1->vertex_third.V = texture_scroll.y.val;

                int coordinate_3_lightness = engine_coordinate_3->shade_intensity;
                int coordinate_3_distance = engine_coordinate_3->render_distance;

                if (argument5 >= 0)
                    coordinate_3_lightness = (coordinate_3_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_nearby_3;
                if (coordinate_3_distance <= fade_min)
                {
                    apply_lighting_to_triangle_nearby_3 = coordinate_3_lightness << 8;
                }
                else if (coordinate_3_distance < fade_max)
                {
                    apply_lighting_to_triangle_nearby_3 = coordinate_3_lightness * (fade_scaler - coordinate_3_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_nearby_3 = 0x8000;
                }

                triangle_bucket_near_1->vertex_third.S = apply_lighting_to_triangle_nearby_3;

                int coordinate_1_z = engine_coordinate_1->z;
                if (coordinate_1_z >= 32)
                {
                    int coordinate_2_z = engine_coordinate_2->z;
                    int coordinate_3_z = engine_coordinate_3->z;
                    if (coordinate_2_z >= 32)
                    {
                        if (coordinate_3_z >= 32)
                        {
                            triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x;
                            triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y;
                            triangle_bucket_near_1->coordinate_first.z = engine_coordinate_1->z;
                            xyz5 = &triangle_bucket_near_1->coordinate_second;
                            triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x;
                            xyz6 = &triangle_bucket_near_1->coordinate_third;
                            xyz5->y = engine_coordinate_2->y;
                            xyz5->z = engine_coordinate_2->z;
                            xyz6->x = engine_coordinate_3->x;
                            xyz6->y = engine_coordinate_3->y;
                            xyz6->z = engine_coordinate_3->z;
                        }
                        else
                        {
                            triangle_bucket_near_4 = (struct BucketKindPolygonNearFP *)getpoly;
                            getpoly += sizeof(struct BucketKindPolygonNearFP);
                            triangle_bucket_near_4->subtype = splittypes[16 * (engine_coordinate_3->clip_flags & 3) + 4 * (engine_coordinate_1->clip_flags & 3) + (engine_coordinate_2->clip_flags & 3)];
                            triangle_bucket_near_4->b.next = buckets[divided_z];
                            triangle_bucket_near_4->b.kind = QK_PolygonNearFP;
                            buckets[divided_z] = &triangle_bucket_near_4->b;
                            triangle_bucket_near_4->block = argument4;
                            triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x;
                            triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y;
                            triangle_bucket_near_1->coordinate_first.z = engine_coordinate_1->z;
                            triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x;
                            triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y;
                            triangle_bucket_near_1->coordinate_second.z = engine_coordinate_2->z;
                            memcpy(&triangle_bucket_near_4->vertex_third, &triangle_bucket_near_1->vertex_third, sizeof(triangle_bucket_near_4->vertex_third));
                            memcpy(&triangle_bucket_near_4->vertex_second, &triangle_bucket_near_1->vertex_second, sizeof(triangle_bucket_near_4->vertex_second));

                            int z_ratio_1 = ((32 - engine_coordinate_3->z) << 8) / (engine_coordinate_1->z - engine_coordinate_3->z);

                            triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x + ((z_ratio_1 * (engine_coordinate_1->x - engine_coordinate_3->x)) >> 8);
                            triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y + ((z_ratio_1 * (engine_coordinate_1->y - engine_coordinate_3->y)) >> 8);
                            triangle_bucket_near_1->coordinate_third.z = 32;
                            perspective(&triangle_bucket_near_1->coordinate_third, &triangle_bucket_near_1->vertex_third);
                            triangle_bucket_near_1->vertex_third.U += (z_ratio_1 * (triangle_bucket_near_1->vertex_first.U - triangle_bucket_near_1->vertex_third.U)) >> 8;
                            triangle_bucket_near_1->vertex_third.V += (z_ratio_1 * (triangle_bucket_near_1->vertex_first.V - triangle_bucket_near_1->vertex_third.V)) >> 8;

                            int light_factor_1 = triangle_bucket_near_1->vertex_third.S;
                            int light_delta_1 = (z_ratio_1 * (triangle_bucket_near_1->vertex_first.S - light_factor_1)) >> 8;

                            polypoint3 = &triangle_bucket_near_1->vertex_third;
                            xyz4 = &triangle_bucket_near_1->coordinate_third;
                            xyz4[-3].z = light_factor_1 + light_delta_1;
                            memcpy(&triangle_bucket_near_4->vertex_first, polypoint3, sizeof(triangle_bucket_near_4->vertex_first));
                            triangle_bucket_near_4->coordinate_first.x = xyz4->x;
                            triangle_bucket_near_4->coordinate_first.y = xyz4->y;
                            triangle_bucket_near_4->coordinate_first.z = xyz4->z;
                            triangle_bucket_near_4->coordinate_second.x = engine_coordinate_2->x;
                            triangle_bucket_near_4->coordinate_second.y = engine_coordinate_2->y;
                            triangle_bucket_near_4->coordinate_second.z = engine_coordinate_2->z;

                            int z_ratio_2 = ((32 - engine_coordinate_3->z) << 8) / (engine_coordinate_2->z - engine_coordinate_3->z);

                            triangle_bucket_near_4->coordinate_third.x = engine_coordinate_3->x + ((z_ratio_2 * (engine_coordinate_2->x - engine_coordinate_3->x)) >> 8);
                            triangle_bucket_near_4->coordinate_third.y = engine_coordinate_3->y + ((z_ratio_2 * (engine_coordinate_2->y - engine_coordinate_3->y)) >> 8);
                            triangle_bucket_near_4->coordinate_third.z = 32;
                            perspective(&triangle_bucket_near_4->coordinate_third, &triangle_bucket_near_4->vertex_third);
                            triangle_bucket_near_4->vertex_third.U += (z_ratio_2 * (triangle_bucket_near_4->vertex_second.U - triangle_bucket_near_4->vertex_third.U)) >> 8;
                            triangle_bucket_near_4->vertex_third.V += (z_ratio_2 * (triangle_bucket_near_4->vertex_second.V - triangle_bucket_near_4->vertex_third.V)) >> 8;
                            triangle_bucket_near_4->vertex_third.S += (z_ratio_2 * (triangle_bucket_near_4->vertex_second.S - triangle_bucket_near_4->vertex_third.S)) >> 8;
                        }
                    }
                    else if (coordinate_3_z >= 32)
                    {
                        triangle_bucket_near_3 = (struct BucketKindPolygonNearFP *)getpoly;
                        getpoly += sizeof(struct BucketKindPolygonNearFP);
                        triangle_bucket_near_3->subtype = splittypes[16 * (engine_coordinate_3->clip_flags & 3) + 4 * (engine_coordinate_1->clip_flags & 3) + (engine_coordinate_2->clip_flags & 3)];
                        triangle_bucket_near_3->b.next = buckets[divided_z];
                        triangle_bucket_near_3->b.kind = QK_PolygonNearFP;
                        buckets[divided_z] = &triangle_bucket_near_3->b;
                        triangle_bucket_near_3->block = argument4;
                        triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x;
                        triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y;
                        triangle_bucket_near_1->coordinate_first.z = engine_coordinate_1->z;
                        triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x;
                        triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y;
                        triangle_bucket_near_1->coordinate_third.z = engine_coordinate_3->z;
                        memcpy(&triangle_bucket_near_3->vertex_second, &triangle_bucket_near_1->vertex_second, sizeof(triangle_bucket_near_3->vertex_second));
                        memcpy(&triangle_bucket_near_3->vertex_third, &triangle_bucket_near_1->vertex_third, sizeof(triangle_bucket_near_3->vertex_third));

                        int z_split_1 = ((32 - engine_coordinate_2->z) << 8) / (engine_coordinate_1->z - engine_coordinate_2->z);

                        triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x + ((z_split_1 * (engine_coordinate_1->x - engine_coordinate_2->x)) >> 8);
                        triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y + ((z_split_1 * (engine_coordinate_1->y - engine_coordinate_2->y)) >> 8);
                        triangle_bucket_near_1->coordinate_second.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_second, &triangle_bucket_near_1->vertex_second);
                        triangle_bucket_near_1->vertex_second.U += (z_split_1 * (triangle_bucket_near_1->vertex_first.U - triangle_bucket_near_1->vertex_second.U)) >> 8;
                        triangle_bucket_near_1->vertex_second.V += (z_split_1 * (triangle_bucket_near_1->vertex_first.V - triangle_bucket_near_1->vertex_second.V)) >> 8;

                        int light_base_1 = triangle_bucket_near_1->vertex_second.S;
                        int light_delta_2 = (z_split_1 * (triangle_bucket_near_1->vertex_first.S - light_base_1)) >> 8;

                        polypoint2 = &triangle_bucket_near_1->vertex_second;
                        xyz3 = &triangle_bucket_near_1->coordinate_second;
                        xyz3[-3].x = light_base_1 + light_delta_2;
                        memcpy(&triangle_bucket_near_3->vertex_first, polypoint2, sizeof(triangle_bucket_near_3->vertex_first));
                        triangle_bucket_near_3->coordinate_first.x = xyz3->x;
                        triangle_bucket_near_3->coordinate_first.y = xyz3->y;
                        triangle_bucket_near_3->coordinate_first.z = xyz3->z;
                        triangle_bucket_near_3->coordinate_third.x = engine_coordinate_3->x;
                        triangle_bucket_near_3->coordinate_third.y = engine_coordinate_3->y;
                        triangle_bucket_near_3->coordinate_third.z = engine_coordinate_3->z;

                        int z_ratio_3 = ((32 - engine_coordinate_2->z) << 8) / (engine_coordinate_3->z - engine_coordinate_2->z);

                        triangle_bucket_near_3->coordinate_second.x = engine_coordinate_2->x + ((z_ratio_3 * (engine_coordinate_3->x - engine_coordinate_2->x)) >> 8);
                        triangle_bucket_near_3->coordinate_second.y = engine_coordinate_2->y + ((z_ratio_3 * (engine_coordinate_3->y - engine_coordinate_2->y)) >> 8);
                        triangle_bucket_near_3->coordinate_second.z = 32;
                        perspective(&triangle_bucket_near_3->coordinate_second, &triangle_bucket_near_3->vertex_second);
                        triangle_bucket_near_3->vertex_second.U += (z_ratio_3 * (triangle_bucket_near_3->vertex_third.U - triangle_bucket_near_3->vertex_second.U)) >> 8;
                        triangle_bucket_near_3->vertex_second.V += (z_ratio_3 * (triangle_bucket_near_3->vertex_third.V - triangle_bucket_near_3->vertex_second.V)) >> 8;
                        triangle_bucket_near_3->vertex_second.S += (z_ratio_3 * (triangle_bucket_near_3->vertex_third.S - triangle_bucket_near_3->vertex_second.S)) >> 8;
                    }
                    else
                    {
                        int z_split_2 = ((32 - coordinate_2_z) << 8) / (coordinate_1_z - coordinate_2_z);

                        triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x + ((z_split_2 * (engine_coordinate_1->x - engine_coordinate_2->x)) >> 8);
                        triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y + ((z_split_2 * (engine_coordinate_1->y - engine_coordinate_2->y)) >> 8);
                        triangle_bucket_near_1->coordinate_second.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_second, &triangle_bucket_near_1->vertex_second);
                        triangle_bucket_near_1->vertex_second.U += (z_split_2 * (triangle_bucket_near_1->vertex_first.U - triangle_bucket_near_1->vertex_second.U)) >> 8;
                        triangle_bucket_near_1->vertex_second.V += (z_split_2 * (triangle_bucket_near_1->vertex_first.V - triangle_bucket_near_1->vertex_second.V)) >> 8;
                        triangle_bucket_near_1->vertex_second.S += (z_split_2 * (triangle_bucket_near_1->vertex_first.S - triangle_bucket_near_1->vertex_second.S)) >> 8;

                        int z_ratio_4 = ((32 - engine_coordinate_3->z) << 8) / (engine_coordinate_1->z - engine_coordinate_3->z);

                        triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x + ((z_ratio_4 * (engine_coordinate_1->x - engine_coordinate_3->x)) >> 8);
                        triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y + ((z_ratio_4 * (engine_coordinate_1->y - engine_coordinate_3->y)) >> 8);
                        triangle_bucket_near_1->coordinate_third.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_third, &triangle_bucket_near_1->vertex_third);
                        triangle_bucket_near_1->vertex_third.U += (z_ratio_4 * (triangle_bucket_near_1->vertex_first.U - triangle_bucket_near_1->vertex_third.U)) >> 8;
                        triangle_bucket_near_1->vertex_third.V += (z_ratio_4 * (triangle_bucket_near_1->vertex_first.V - triangle_bucket_near_1->vertex_third.V)) >> 8;

                        int light_base_2 = triangle_bucket_near_1->vertex_first.S;
                        int light_base_3 = triangle_bucket_near_1->vertex_third.S;

                        xyz2 = &triangle_bucket_near_1->coordinate_first;
                        xyz2[-1].z = light_base_3 + ((z_ratio_4 * (light_base_2 - light_base_3)) >> 8);
                        xyz2->x = engine_coordinate_1->x;
                        xyz2->y = engine_coordinate_1->y;
                        xyz2->z = engine_coordinate_1->z;
                    }
                }
                else if (engine_coordinate_2->z >= 32)
                {
                    if (engine_coordinate_3->z >= 32)
                    {
                        triangle_bucket_near_2 = (struct BucketKindPolygonNearFP *)getpoly;
                        getpoly += sizeof(struct BucketKindPolygonNearFP);
                        triangle_bucket_near_2->subtype = splittypes[16 * (engine_coordinate_3->clip_flags & 3) + 4 * (engine_coordinate_1->clip_flags & 3) + (engine_coordinate_2->clip_flags & 3)];
                        triangle_bucket_near_2->b.next = buckets[divided_z];
                        triangle_bucket_near_2->b.kind = QK_PolygonNearFP;
                        buckets[divided_z] = &triangle_bucket_near_2->b;
                        triangle_bucket_near_2->block = argument4;
                        triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x;
                        triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y;
                        triangle_bucket_near_1->coordinate_second.z = engine_coordinate_2->z;
                        triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x;
                        triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y;
                        triangle_bucket_near_1->coordinate_third.z = engine_coordinate_3->z;
                        memcpy(&triangle_bucket_near_2->vertex_first, &triangle_bucket_near_1->vertex_first, sizeof(triangle_bucket_near_2->vertex_first));
                        memcpy(&triangle_bucket_near_2->vertex_third, &triangle_bucket_near_1->vertex_third, sizeof(triangle_bucket_near_2->vertex_third));

                        int z_split_3 = ((32 - engine_coordinate_1->z) << 8) / (engine_coordinate_2->z - engine_coordinate_1->z);

                        triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x + ((z_split_3 * (engine_coordinate_2->x - engine_coordinate_1->x)) >> 8);
                        triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y + ((z_split_3 * (engine_coordinate_2->y - engine_coordinate_1->y)) >> 8);
                        triangle_bucket_near_1->coordinate_first.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_first, &triangle_bucket_near_1->vertex_first);
                        triangle_bucket_near_1->vertex_first.U += (z_split_3 * (triangle_bucket_near_1->vertex_second.U - triangle_bucket_near_1->vertex_first.U)) >> 8;
                        triangle_bucket_near_1->vertex_first.V += (z_split_3 * (triangle_bucket_near_1->vertex_second.V - triangle_bucket_near_1->vertex_first.V)) >> 8;

                        int light_base_4 = triangle_bucket_near_1->vertex_first.S;
                        int light_delta_3 = (z_split_3 * (triangle_bucket_near_1->vertex_second.S - light_base_4)) >> 8;

                        polypoint1 = &triangle_bucket_near_1->vertex_first;
                        xyz1 = &triangle_bucket_near_1->coordinate_first;
                        xyz1[-4].y = light_base_4 + light_delta_3;
                        memcpy(&triangle_bucket_near_2->vertex_second, polypoint1, sizeof(triangle_bucket_near_2->vertex_second));
                        triangle_bucket_near_2->coordinate_second.x = xyz1->x;
                        triangle_bucket_near_2->coordinate_second.y = xyz1->y;
                        triangle_bucket_near_2->coordinate_second.z = xyz1->z;
                        triangle_bucket_near_2->coordinate_third.x = engine_coordinate_3->x;
                        triangle_bucket_near_2->coordinate_third.y = engine_coordinate_3->y;
                        triangle_bucket_near_2->coordinate_third.z = engine_coordinate_3->z;

                        int z_ratio_5 = ((32 - engine_coordinate_1->z) << 8) / (engine_coordinate_3->z - engine_coordinate_1->z);

                        triangle_bucket_near_2->coordinate_first.x = engine_coordinate_1->x + ((z_ratio_5 * (engine_coordinate_3->x - engine_coordinate_1->x)) >> 8);
                        triangle_bucket_near_2->coordinate_first.y = engine_coordinate_1->y + ((z_ratio_5 * (engine_coordinate_3->y - engine_coordinate_1->y)) >> 8);
                        triangle_bucket_near_2->coordinate_first.z = 32;
                        perspective(&triangle_bucket_near_2->coordinate_first, &triangle_bucket_near_2->vertex_first);
                        triangle_bucket_near_2->vertex_first.U += (z_ratio_5 * (triangle_bucket_near_2->vertex_third.U - triangle_bucket_near_2->vertex_first.U)) >> 8;
                        triangle_bucket_near_2->vertex_first.V += (z_ratio_5 * (triangle_bucket_near_2->vertex_third.V - triangle_bucket_near_2->vertex_first.V)) >> 8;
                        triangle_bucket_near_2->vertex_first.S += (z_ratio_5 * (triangle_bucket_near_2->vertex_third.S - triangle_bucket_near_2->vertex_first.S)) >> 8;
                    }
                    else
                    {
                        triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x;
                        triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y;
                        triangle_bucket_near_1->coordinate_second.z = engine_coordinate_2->z;

                        int z_split_4 = ((32 - engine_coordinate_1->z) << 8) / (engine_coordinate_2->z - engine_coordinate_1->z);

                        triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x + ((z_split_4 * (engine_coordinate_2->x - engine_coordinate_1->x)) >> 8);
                        triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y + ((z_split_4 * (engine_coordinate_2->y - engine_coordinate_1->y)) >> 8);
                        triangle_bucket_near_1->coordinate_first.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_first, &triangle_bucket_near_1->vertex_first);
                        triangle_bucket_near_1->vertex_first.U += (z_split_4 * (triangle_bucket_near_1->vertex_second.U - triangle_bucket_near_1->vertex_first.U)) >> 8;
                        triangle_bucket_near_1->vertex_first.V += (z_split_4 * (triangle_bucket_near_1->vertex_second.V - triangle_bucket_near_1->vertex_first.V)) >> 8;
                        triangle_bucket_near_1->vertex_first.S += (z_split_4 * (triangle_bucket_near_1->vertex_second.S - triangle_bucket_near_1->vertex_first.S)) >> 8;

                        int z_ratio_6 = ((32 - engine_coordinate_3->z) << 8) / (engine_coordinate_2->z - engine_coordinate_3->z);

                        triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x + ((z_ratio_6 * (engine_coordinate_2->x - engine_coordinate_3->x)) >> 8);
                        triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y + ((z_ratio_6 * (engine_coordinate_2->y - engine_coordinate_3->y)) >> 8);
                        triangle_bucket_near_1->coordinate_third.z = 32;
                        perspective(&triangle_bucket_near_1->coordinate_third, &triangle_bucket_near_1->vertex_third);
                        triangle_bucket_near_1->vertex_third.U += (z_ratio_6 * (triangle_bucket_near_1->vertex_second.U - triangle_bucket_near_1->vertex_third.U)) >> 8;
                        triangle_bucket_near_1->vertex_third.V += (z_ratio_6 * (triangle_bucket_near_1->vertex_second.V - triangle_bucket_near_1->vertex_third.V)) >> 8;
                        triangle_bucket_near_1->vertex_third.S += (z_ratio_6 * (triangle_bucket_near_1->vertex_second.S - triangle_bucket_near_1->vertex_third.S)) >> 8;
                    }
                }
                else
                {
                    triangle_bucket_near_1->coordinate_third.x = engine_coordinate_3->x;
                    triangle_bucket_near_1->coordinate_third.y = engine_coordinate_3->y;
                    triangle_bucket_near_1->coordinate_third.z = engine_coordinate_3->z;

                    int z_ratio_7 = ((32 - engine_coordinate_1->z) << 8) / (engine_coordinate_3->z - engine_coordinate_1->z);

                    triangle_bucket_near_1->coordinate_first.x = engine_coordinate_1->x + ((z_ratio_7 * (engine_coordinate_3->x - engine_coordinate_1->x)) >> 8);
                    triangle_bucket_near_1->coordinate_first.y = engine_coordinate_1->y + ((z_ratio_7 * (engine_coordinate_3->y - engine_coordinate_1->y)) >> 8);
                    triangle_bucket_near_1->coordinate_first.z = 32;
                    perspective(&triangle_bucket_near_1->coordinate_first, &triangle_bucket_near_1->vertex_first);
                    triangle_bucket_near_1->vertex_first.U += (z_ratio_7 * (triangle_bucket_near_1->vertex_third.U - triangle_bucket_near_1->vertex_first.U)) >> 8;
                    triangle_bucket_near_1->vertex_first.V += (z_ratio_7 * (triangle_bucket_near_1->vertex_third.V - triangle_bucket_near_1->vertex_first.V)) >> 8;
                    triangle_bucket_near_1->vertex_first.S += (z_ratio_7 * (triangle_bucket_near_1->vertex_third.S - triangle_bucket_near_1->vertex_first.S)) >> 8;

                    int z_ratio_8 = ((32 - engine_coordinate_2->z) << 8) / (engine_coordinate_3->z - engine_coordinate_2->z);

                    triangle_bucket_near_1->coordinate_second.x = engine_coordinate_2->x + ((z_ratio_8 * (engine_coordinate_3->x - engine_coordinate_2->x)) >> 8);
                    triangle_bucket_near_1->coordinate_second.y = engine_coordinate_2->y + ((z_ratio_8 * (engine_coordinate_3->y - engine_coordinate_2->y)) >> 8);
                    triangle_bucket_near_1->coordinate_second.z = 32;
                    perspective(&triangle_bucket_near_1->coordinate_second, &triangle_bucket_near_1->vertex_second);
                    triangle_bucket_near_1->vertex_second.U += (z_ratio_8 * (triangle_bucket_near_1->vertex_third.U - triangle_bucket_near_1->vertex_second.U)) >> 8;
                    triangle_bucket_near_1->vertex_second.V += (z_ratio_8 * (triangle_bucket_near_1->vertex_third.V - triangle_bucket_near_1->vertex_second.V)) >> 8;
                    triangle_bucket_near_1->vertex_second.S += (z_ratio_8 * (triangle_bucket_near_1->vertex_third.S - triangle_bucket_near_1->vertex_second.S)) >> 8;
                }
            }
            else
            {
                triangle_bucket_far = (struct BucketKindPolygonStandard *)getpoly;
                getpoly += sizeof(struct BucketKindPolygonStandard);
                triangle_bucket_far->b.next = buckets[divided_z];
                triangle_bucket_far->b.kind = QK_PolygonStandard;
                triangle_bucket_far->wall_texture = (struct WallTextureRegion){0};
                buckets[divided_z] = &triangle_bucket_far->b;
                triangle_bucket_far->block = argument4;

                triangle_bucket_far->vertex_first.X = engine_coordinate_1->view_width;
                triangle_bucket_far->vertex_first.Y = engine_coordinate_1->view_height;
                triangle_bucket_far->vertex_first.U = 0x1FFFFF + texture_scroll.x.val;
                triangle_bucket_far->vertex_first.V = 0x1FFFFF + texture_scroll.y.val;

                int coordinate_1_lightness = engine_coordinate_1->shade_intensity;
                int coordinate_1_distance = engine_coordinate_1->render_distance;

                if (argument5 >= 0)
                    coordinate_1_lightness = (coordinate_1_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_far_1;
                if (coordinate_1_distance <= fade_min)
                {
                    apply_lighting_to_triangle_far_1 = coordinate_1_lightness << 8;
                }
                else if (coordinate_1_distance < fade_max)
                {
                    apply_lighting_to_triangle_far_1 = coordinate_1_lightness * (fade_scaler - coordinate_1_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_far_1 = 0x8000;
                }

                triangle_bucket_far->vertex_first.S = apply_lighting_to_triangle_far_1;
                triangle_bucket_far->vertex_second.X = engine_coordinate_2->view_width;
                triangle_bucket_far->vertex_second.Y = engine_coordinate_2->view_height;
                triangle_bucket_far->vertex_second.U = texture_scroll.x.val;
                triangle_bucket_far->vertex_second.V = 0x1FFFFF + texture_scroll.y.val;

                int coordinate_2_lightness = engine_coordinate_2->shade_intensity;
                int coordinate_2_distance = engine_coordinate_2->render_distance;

                if (argument5 >= 0)
                    coordinate_2_lightness = (coordinate_2_lightness * (3 * argument5 + 81920)) >> 17;

                int apply_lighting_to_triangle_far_2;
                if (coordinate_2_distance <= fade_min)
                {
                    apply_lighting_to_triangle_far_2 = coordinate_2_lightness << 8;
                }
                else if (coordinate_2_distance < fade_max)
                {
                    apply_lighting_to_triangle_far_2 = coordinate_2_lightness * (fade_scaler - coordinate_2_distance) / fade_range + 0x8000;
                }
                else
                {
                    apply_lighting_to_triangle_far_2 = 0x8000;
                }

                triangle_bucket_far->vertex_second.S = apply_lighting_to_triangle_far_2;
                triangle_bucket_far->vertex_third.X = engine_coordinate_3->view_width;
                triangle_bucket_far->vertex_third.Y = engine_coordinate_3->view_height;
                triangle_bucket_far->vertex_third.U = texture_scroll.x.val;
                triangle_bucket_far->vertex_third.V = texture_scroll.y.val;

                int coordinate_3_lightness = engine_coordinate_3->shade_intensity;
                int coordinate_3_distance = engine_coordinate_3->render_distance;

                if (argument5 >= 0)
                    coordinate_3_lightness = (coordinate_3_lightness * (3 * argument5 + 81920)) >> 17;

                if (coordinate_3_distance <= fade_min)
                {
                    triangle_bucket_far->vertex_third.S = coordinate_3_lightness << 8;
                }
                else if (coordinate_3_distance < fade_max)
                {
                    triangle_bucket_far->vertex_third.S = coordinate_3_lightness * (fade_scaler - coordinate_3_distance) / fade_range + 0x8000;
                }
                else
                {
                    triangle_bucket_far->vertex_third.S = 0x8000;
                }
            }
        }
    }
}

static TbBool add_light_to_nearest_list(struct NearestLights* nlgt, int32_t * nlgt_dist, const struct Light* lgt, long dist)
{
    int i;
    for (i = settings.video_shadows-1; i > 0; i--)
    {
        nlgt_dist[i] = nlgt_dist[i-1];
        nlgt->coord[i] = nlgt->coord[i-1];
    }
    nlgt_dist[0] = dist;
    nlgt->coord[0] = lgt->mappos;
    return true;
}

static void find_closest_lights_on_list(struct NearestLights *nlgt, int32_t *nlgt_dist, const struct Coord3d *pos, ThingIndex list_start_idx)
{
    long i;
    unsigned long k;
    if (settings.video_shadows < 1)
        return;
    i = list_start_idx;
    k = 0;
    while (i > 0)
    {
        struct Light *lgt;
        lgt = &game.lish.lights[i];
        i = lgt->next_in_list;
        // Per-light code
        if ((lgt->flags & LgtF_Allocated) != 0)
        {
            long dist;
            dist = get_chessboard_distance(pos, &lgt->mappos);
            if ((dist < 2560) && (nlgt_dist[settings.video_shadows-1] > dist)
                && (pos->x.val != lgt->mappos.x.val) && (pos->y.val != lgt->mappos.y.val))
            {
                add_light_to_nearest_list(nlgt, nlgt_dist, lgt, dist);
            }
        }
        // Per-light code ends
        k++;
        if (k > LIGHTS_COUNT)
        {
            ERRORLOG("Infinite loop detected when sweeping lights list");
            break;
        }
    }
}

static long find_closest_lights(const struct Coord3d* pos, struct NearestLights* nlgt)
{
    long count;
    int32_t nlgt_dist[SHADOW_SOURCES_MAX_COUNT];
    long i;
    for (i = 0; i < SHADOW_SOURCES_MAX_COUNT; i++) {
        nlgt_dist[i] = INT32_MAX;
    }
    i = game.thing_lists[TngList_StaticLights].index;
    find_closest_lights_on_list(nlgt, nlgt_dist, pos, i);
    i = game.thing_lists[TngList_DynamLights].index;
    find_closest_lights_on_list(nlgt, nlgt_dist, pos, i);
    count = 0;
    for (i = 0; i < SHADOW_SOURCES_MAX_COUNT; i++) {
        if (nlgt_dist[i] == INT32_MAX)
            break;
        count++;
    }
    return count;
}

static long find_fade_S(struct EngineCoord *ecor)
{
    if (ecor->render_distance <= fade_min) {
        return ecor->shade_intensity << 8;
    }
    else if (ecor->render_distance >= fade_max) {
        return 32768;
    } else {
        return ecor->shade_intensity * (fade_scaler - ecor->render_distance) / fade_range + 32768;
    }
}

static void create_shadows(struct Thing *thing, struct EngineCoord *ecor, struct Coord3d *pos)
{
    unsigned short animation_sprite;
    unsigned char current_frame;
    short mv_angle;
    short sh_angle;
    short sprite_angle;
    long dist_sq;
    struct EngineCoord ecor1;
    struct EngineCoord ecor2;
    struct EngineCoord ecor3;
    struct EngineCoord ecor4;

    animation_sprite = get_render_animation_sprite(thing->anim_sprite);
    current_frame = thing->current_frame;
    struct KeeperSprite *spr = keepersprite_array(animation_sprite);
    if (spr == NULL) {
        return;
    }

    mv_angle = thing->move_angle_xy;
    sh_angle = get_angle_xy_to(pos, &thing->mappos);
    sprite_angle = (mv_angle - sh_angle) & ANGLE_MASK;
    dist_sq = (get_2d_distance_squared(&thing->mappos, pos) >> 17) + 16;
    if (dist_sq < 16) {
        dist_sq = 16;
    }
    else if (dist_sq > 31) {
        dist_sq = 31;
    }
    short dim_ow;
    short dim_oh;
    short dim_th;
    short dim_tw;
    get_keepsprite_unscaled_dimensions(animation_sprite, sprite_angle, current_frame, &dim_ow, &dim_oh, &dim_tw, &dim_th);
    if (dim_ow <= 0 || dim_oh <= 0 || dim_ow > 256 || dim_oh > 256)
    {
        WARNLOG("[md10 crash investigation] Invalid shadow dimensions dim_ow=%d dim_oh=%d for thing %d (anim=%d frame=%d)",
                dim_ow, dim_oh, thing->index, animation_sprite, current_frame);
        return;
    }
    {
        int sh_angle_sin = LbSinL(sh_angle);
        int sh_angle_cos = LbCosL(sh_angle);

        int base_y2 = 8 * (6 - dim_oh - dim_th + spr->shadow_offset);
        int base_z2 = 8 * dim_tw;
        int base_th = 8 * (dim_th - 4 * dist_sq) + 560;
        int base_tw = 8 * (dim_tw + dim_ow);

        int base_x = ecor->x;
        int base_y = ecor->y;
        int base_z = ecor->z;

        // near and far are measured from origin of thing
        int near_x = base_y2 * sh_angle_sin;
        int near_y = base_y2 * sh_angle_cos;

        int left_x = base_z2 * sh_angle_cos;
        int left_y = base_z2 * sh_angle_sin;
        int far_x = base_th * sh_angle_sin;
        int far_y = base_th * sh_angle_cos;
        int right_x = base_tw * sh_angle_cos;
        int right_y = base_tw * sh_angle_sin;

        // near/left
        ecor1.x = base_x + FROM_FIXED(left_x - near_x);
        ecor1.y = base_y;
        ecor1.z = base_z - FROM_FIXED(left_y + near_y);

        // far/left
        ecor2.x = base_x + FROM_FIXED(left_x - far_x);
        ecor2.y = base_y;
        ecor2.z = base_z - FROM_FIXED(left_y + far_y);

        // far/right
        ecor3.x = base_x + FROM_FIXED(right_x - far_x);
        ecor3.y = base_y;
        ecor3.z = base_z - FROM_FIXED(right_y + far_y);

        // near/right
        ecor4.x = base_x + FROM_FIXED(right_x - near_x);
        ecor4.y = base_y;
        ecor4.z = base_z - FROM_FIXED(right_y + near_y);
    }

    rotpers(&ecor1, &camera_matrix);
    rotpers(&ecor2, &camera_matrix);
    rotpers(&ecor3, &camera_matrix);
    rotpers(&ecor4, &camera_matrix);

    int min_cor_z = min(min(ecor1.z,ecor2.z),min(ecor3.z,ecor4.z));
    int shadow_bckt_idx;
    struct BucketKindCreatureShadow *kspr = (struct BucketKindCreatureShadow *)get_bucket_item(min_cor_z, QK_CreatureShadow, sizeof(struct BucketKindCreatureShadow), &shadow_bckt_idx);
    if (kspr == NULL)
        return;
    kspr->bucket_idx = shadow_bckt_idx;

    kspr->vertex_first.X = ecor1.view_width;
    kspr->vertex_first.Y = ecor1.view_height;
    kspr->vertex_first.U = 0;
    kspr->vertex_first.V = TO_FIXED(dim_oh - 1);
    kspr->vertex_first.S = find_fade_S(&ecor1);

    kspr->vertex_second.X = ecor2.view_width;
    kspr->vertex_second.Y = ecor2.view_height;
    kspr->vertex_second.U = 0;
    kspr->vertex_second.V = 0;
    kspr->vertex_second.S = find_fade_S(&ecor2);

    kspr->vertex_third.X = ecor3.view_width;
    kspr->vertex_third.Y = ecor3.view_height;
    kspr->vertex_third.U = TO_FIXED(dim_ow - 1);
    kspr->vertex_third.V = 0;
    kspr->vertex_third.S = find_fade_S(&ecor3);

    kspr->vertex_fourth.X = ecor4.view_width;
    kspr->vertex_fourth.Y = ecor4.view_height;
    kspr->vertex_fourth.U = TO_FIXED(dim_ow - 1);
    kspr->vertex_fourth.V = TO_FIXED(dim_oh - 1);
    kspr->vertex_fourth.S = find_fade_S(&ecor4);

    // overall
    kspr->vertex_first.S = dist_sq;
    kspr->angle = sprite_angle;
    kspr->anim_sprite = animation_sprite;
    kspr->current_frame = current_frame;
}

// Creature status flower above head in isometric view
static void add_draw_status_box(struct Thing *thing, struct EngineCoord *ecor)
{
    struct EngineCoord coord = *ecor;
    const struct CreatureModelConfig* crconf = creature_stats_get_from_thing(thing);
    struct CreatureControl* cctrl = creature_control_get_from_thing(thing);
    short offset = thing->clipbox_size_z + crconf->status_offset;
    offset += (offset * game.conf.crtr_conf.exp.size_increase_on_exp * cctrl->exp_level) / 100;
    coord.y += offset;
    rotpers(&coord, &camera_matrix);

    int z_val = coord.z;
    if (!lens_mode)
        z_val = BUCKETS_STEP; // should get into bucket 1

    struct BucketKindCreatureStatus* poly = (struct BucketKindCreatureStatus*)get_bucket_item(z_val, QK_CreatureStatus, sizeof(struct BucketKindCreatureStatus), NULL);
    if (poly == NULL)
        return;

    poly->thing = thing;
    poly->x = coord.view_width;
    poly->y = coord.view_height;
    poly->z = coord.z;
}

unsigned short engine_remap_texture_blocks(long stl_x, long stl_y, unsigned short tex_id)
{
    texture_scroll = (struct Coord2d){0};
    long slb_x = subtile_slab(stl_x);
    long slb_y = subtile_slab(stl_y);
    return tex_id + (game.slab_ext_data[get_slab_number(slb_x,slb_y)] & 0x1F) * TEXTURE_BLOCKS_COUNT;
}

static int32_t get_abyss_liquid_scroll(const struct CubeConfigStats *texturing)
{
    float scroll = 0;
    if (flag_is_set(texturing->properties_flags, CPF_IsLava)) {
        scroll += render_abyss_lava_scroll;
    }
    if (flag_is_set(texturing->properties_flags, CPF_IsWater)) {
        scroll += render_abyss_water_scroll;
    }
    return TO_FIXED((int32_t)scroll);
}

static unsigned short engine_remap_top_texture_blocks(MapSubtlCoord stl_x, MapSubtlCoord stl_y, unsigned short texture)
{
    const struct CubeConfigStats *texturing = get_cube_model_stats(game.top_cube[texture]);
    texture = engine_remap_texture_blocks(stl_x, stl_y, texture);
    int32_t offset = get_abyss_liquid_scroll(texturing);
    if (offset == 0) {
        return texture;
    }
    // The whole slab scrolls one way, toward the abyss slabs around it, so its
    // subtiles stay joined. Diagonal abyss only counts when no side touches one.
    MapSlabCoord slb_x = subtile_slab(stl_x);
    MapSlabCoord slb_y = subtile_slab(stl_y);
    TbBool touches_abyss = false;
    int32_t flow_x = 0;
    int32_t flow_y = 0;
    for (int32_t side = 0; side < AROUND_EIGHT_LENGTH && (side < 4 || !touches_abyss); side++) {
        const struct Around *direction = &my_around_eight[(2 * side + side / 4) & 7];
        MapSlabCoord adjacent_slb_x = slb_x + direction->delta_x;
        MapSlabCoord adjacent_slb_y = slb_y + direction->delta_y;
        if (side >= 4 && (!slab_is_liquid(adjacent_slb_x, slb_y) || !slab_is_liquid(slb_x, adjacent_slb_y))) {
            continue;
        }
        MapSubtlCoord adjacent_x = slab_subtile_center(adjacent_slb_x);
        MapSubtlCoord adjacent_y = slab_subtile_center(adjacent_slb_y);
        struct Map *adjacent_map = get_map_block_at(adjacent_x, adjacent_y);
        if (!map_block_revealed(adjacent_map, my_player_number) || !map_block_has_rendered_abyss(adjacent_map, adjacent_x, adjacent_y)) {
            continue;
        }
        touches_abyss = true;
        flow_x += direction->delta_x;
        flow_y += direction->delta_y;
    }
    texture_scroll.x.val = -max(-1, min(1, flow_x)) * offset;
    texture_scroll.y.val = -max(-1, min(1, flow_y)) * offset;
    return texture;
}

static unsigned short engine_remap_abyss_wall_texture_blocks(MapSubtlCoord stl_x, MapSubtlCoord stl_y, int32_t cube, int32_t side)
{
    const struct CubeConfigStats *texturing = get_cube_model_stats(cube);
    unsigned short texture = floor_to_ceiling_map[0];
    if (any_flag_is_set(texturing->properties_flags, CPF_IsLava | CPF_IsWater)) {
        texture = texturing->texture_id[side];
    }
    texture = engine_remap_texture_blocks(stl_x, stl_y, texture);
    texture_scroll.y.val = -get_abyss_liquid_scroll(texturing);
    return texture;
}

static void draw_abyss(const struct Column *colmn, const struct Map *mapblk, struct EngineCol *bec, struct EngineCol *fec, MapSubtlCoord stl_x, MapSubtlCoord stl_y);

static struct BucketKindPolygonStandard * do_a_gpoly_gourad_tr(struct EngineCoord *ec1, struct EngineCoord *ec2, struct EngineCoord *ec3, short textr_id, int a5)
{
    int z;
    struct BucketKindPolygonStandard *current_polygon_bucket;
    int bucket_index;
    struct BucketKindPolygonStandard *polygon_bucket_ptr;
    struct BasicQ *previous_bucket_item;
    struct PolyPoint *polypoint1;
    struct PolyPoint *polypoint2;
    struct PolyPoint *polypoint3;
    int ec1_fieldA;
    int ec2_fieldA;
    int ec3_fieldA;

    if ( (ec1->clip_flags & (uint16_t)(ec2->clip_flags & ec3->clip_flags) & 0x1F8) == 0
        && (ec2->view_width - ec1->view_width) * (ec3->view_height - ec2->view_height)
        + (ec1->view_height - ec2->view_height) * (ec3->view_width - ec2->view_width) > 0 )
    {
        z = ec1->z;
        if ( z < ec2->z )
        z = ec2->z;
        if ( z < ec3->z )
        z = ec3->z;
        current_polygon_bucket = (struct BucketKindPolygonStandard *)getpoly;
        bucket_index = z / 16;
        if (poly_pool_end - getpoly >= (ptrdiff_t)sizeof(*current_polygon_bucket))
        {
            polygon_bucket_ptr = (struct BucketKindPolygonStandard *)getpoly;
            previous_bucket_item = buckets[bucket_index];
            getpoly += sizeof(struct BucketKindPolygonStandard);
            current_polygon_bucket->b.next = previous_bucket_item;
            polypoint1 = &current_polygon_bucket->vertex_first;
            current_polygon_bucket->b.kind = 0;
            current_polygon_bucket->wall_texture = (struct WallTextureRegion){0};
            buckets[bucket_index] = &current_polygon_bucket->b;
            current_polygon_bucket->block = textr_id;
            ec1_fieldA = ec1->shade_intensity;
            ec2_fieldA = ec2->shade_intensity;
            ec3_fieldA = ec3->shade_intensity;
            if ( a5 >= 0 )
            {
                ec1_fieldA = (4 * ec1_fieldA * (a5 + 0x4000)) >> 17;
                ec2_fieldA = (4 * ec2_fieldA * (a5 + 0x4000)) >> 17;
                ec3_fieldA = (4 * (a5 + 0x4000) * ec3_fieldA) >> 17;
            }
            polypoint1->X = ec1->view_width;
            polypoint1->Y = ec1->view_height;
            polypoint1->U = texture_scroll.x.val;
            polypoint1->V = texture_scroll.y.val;
            polypoint1->S = ec1_fieldA << 8;
            polypoint2 = &polygon_bucket_ptr->vertex_second;
            polygon_bucket_ptr->vertex_second.X = ec2->view_width;
            polypoint3 = &polygon_bucket_ptr->vertex_third;
            polypoint2->Y = ec2->view_height;
            polypoint2->U = 0x1FFFFF + texture_scroll.x.val;
            polypoint2->V = texture_scroll.y.val;
            polypoint2->S = ec2_fieldA << 8;
            polypoint3->X = ec3->view_width;
            polypoint3->Y = ec3->view_height;
            polypoint3->U = 0x1FFFFF + texture_scroll.x.val;
            polypoint3->V = 0x1FFFFF + texture_scroll.y.val;
            polypoint3->S = ec3_fieldA << 8;
            return current_polygon_bucket;
        }
    }
    return NULL;
}

static void do_a_gpoly_unlit_tr(struct EngineCoord *ec1, struct EngineCoord *ec2, struct EngineCoord *ec3, short textr_id)
{
    int z;
    struct BucketKindPolygonStandard *current_polygon_bucket;
    int bucket_index;
    struct BucketKindPolygonStandard *polygon_bucket;
    struct BasicQ *previous_bucket_item;

    if ( (ec1->clip_flags & (uint16_t)(ec2->clip_flags & ec3->clip_flags) & 0x1F8) == 0
        && (ec3->view_width - ec2->view_width) * (ec1->view_height - ec2->view_height)
        + (ec3->view_height - ec2->view_height) * (ec2->view_width - ec1->view_width) > 0 )
    {
        z = ec1->z;
        if ( z < ec2->z )
        z = ec2->z;
        if ( z < ec3->z )
        z = ec3->z;
        current_polygon_bucket = (struct BucketKindPolygonStandard *)getpoly;
        bucket_index = z / 16;
        if ( getpoly < poly_pool_end )
        {
            polygon_bucket = (struct BucketKindPolygonStandard *)getpoly;
            previous_bucket_item = buckets[bucket_index];
            getpoly += sizeof(struct BucketKindPolygonStandard);
            current_polygon_bucket->b.next = previous_bucket_item;
            current_polygon_bucket->b.kind = 0;
            current_polygon_bucket->wall_texture = (struct WallTextureRegion){0};
            buckets[bucket_index] = &current_polygon_bucket->b;
            current_polygon_bucket->block = textr_id;
            current_polygon_bucket->vertex_first.X = ec1->view_width;
            current_polygon_bucket->vertex_first.Y = ec1->view_height;
            current_polygon_bucket->vertex_first.U = 0;
            current_polygon_bucket->vertex_first.V = 0;
            current_polygon_bucket->vertex_first.S = (ec1->shade_intensity + 3072) << 8;
            current_polygon_bucket->vertex_second.X = ec2->view_width;
            current_polygon_bucket->vertex_second.Y = ec2->view_height;
            current_polygon_bucket->vertex_second.U = 0x1FFFFF;
            current_polygon_bucket->vertex_second.V = 0;
            current_polygon_bucket->vertex_second.S = (ec2->shade_intensity + 3072) << 8;
            polygon_bucket->vertex_third.X = ec3->view_width;
            polygon_bucket->vertex_third.Y = ec3->view_height;
            polygon_bucket->vertex_third.U = 0x1FFFFF;
            polygon_bucket->vertex_third.V = 0x1FFFFF;
            polygon_bucket->vertex_third.S = (ec3->shade_intensity + 3072) << 8;
        }
    }
}

static void do_a_gpoly_unlit_bl(struct EngineCoord *ec1, struct EngineCoord *ec2, struct EngineCoord *ec3, short textr_id)
{
    int z;
    struct BucketKindPolygonStandard *current_polygon_bucket;
    int bucket_index;
    struct BasicQ *next_bucket_item;

    if ( (ec1->clip_flags & (uint16_t)(ec2->clip_flags & ec3->clip_flags) & 0x1F8) == 0
        && (ec3->view_width - ec2->view_width) * (ec1->view_height - ec2->view_height)
        + (ec3->view_height - ec2->view_height) * (ec2->view_width - ec1->view_width) > 0 )
    {
        z = ec1->z;
        if ( z < ec2->z )
        z = ec2->z;
        if ( z < ec3->z )
        z = ec3->z;
        current_polygon_bucket = (struct BucketKindPolygonStandard *)getpoly;
        bucket_index = z / 16;
        if ( getpoly < poly_pool_end )
        {
        next_bucket_item = buckets[bucket_index];
        getpoly += sizeof(struct BucketKindPolygonStandard);
        current_polygon_bucket->b.next = next_bucket_item;
        current_polygon_bucket->b.kind = 0;
        current_polygon_bucket->wall_texture = (struct WallTextureRegion){0};
        buckets[bucket_index] = &current_polygon_bucket->b;
        current_polygon_bucket->block = textr_id;
        current_polygon_bucket->vertex_first.X = ec1->view_width;
        current_polygon_bucket->vertex_first.Y = ec1->view_height;
        current_polygon_bucket->vertex_first.U = 0x1FFFFF;
        current_polygon_bucket->vertex_first.V = 0x1FFFFF;
        current_polygon_bucket->vertex_first.S = (ec1->shade_intensity + 3072) << 8;
        current_polygon_bucket->vertex_second.X = ec2->view_width;
        current_polygon_bucket->vertex_second.Y = ec2->view_height;
        current_polygon_bucket->vertex_second.U = 0;
        current_polygon_bucket->vertex_second.V = 0x1FFFFF;
        current_polygon_bucket->vertex_second.S = (ec2->shade_intensity + 3072) << 8;
        current_polygon_bucket->vertex_third.X = ec3->view_width;
        current_polygon_bucket->vertex_third.Y = ec3->view_height;
        current_polygon_bucket->vertex_third.U = 0;
        current_polygon_bucket->vertex_third.V = 0;
        current_polygon_bucket->vertex_third.S = (ec3->shade_intensity + 3072) << 8;
        }
    }
}

static struct BucketKindPolygonStandard * do_a_gpoly_gourad_bl(struct EngineCoord *ec1, struct EngineCoord *ec2, struct EngineCoord *ec3, short textr_id, int a5)
{
    int z;
    struct BucketKindPolygonStandard *current_polygon_bucket;
    int zdiv16;
    struct BucketKindPolygonStandard *poly_ptr;
    struct BasicQ *previous_bucket_item;
    int ec1_fieldA;
    int ec2_fieldA;
    int ec3_fieldA;
    struct PolyPoint *polypoint2;
    struct PolyPoint *polypoint3;
    struct PolyPoint *polypoint1;

    if ( (ec1->clip_flags & (uint16_t)(ec2->clip_flags & ec3->clip_flags) & 0x1F8) == 0
        && (ec3->view_height - ec2->view_height) * (ec2->view_width - ec1->view_width)
        + (ec1->view_height - ec2->view_height) * (ec3->view_width - ec2->view_width) > 0 )
    {
        z = ec1->z;
        if ( z < ec2->z )
        z = ec2->z;
        if ( z < ec3->z )
        z = ec3->z;
        current_polygon_bucket = (struct BucketKindPolygonStandard *)getpoly;
        zdiv16 = z / 16;
        if (poly_pool_end - getpoly >= (ptrdiff_t)sizeof(*current_polygon_bucket))
        {
            poly_ptr = (struct BucketKindPolygonStandard *)getpoly;
            previous_bucket_item = buckets[zdiv16];
            getpoly += sizeof(struct BucketKindPolygonStandard);
            current_polygon_bucket->b.next = previous_bucket_item;
            polypoint1 = &current_polygon_bucket->vertex_first;
            current_polygon_bucket->b.kind = 0;
            current_polygon_bucket->wall_texture = (struct WallTextureRegion){0};
            buckets[zdiv16] = &current_polygon_bucket->b;
            current_polygon_bucket->block = textr_id;
            ec1_fieldA = ec1->shade_intensity;
            ec2_fieldA = ec2->shade_intensity;
            ec3_fieldA = ec3->shade_intensity;
            if ( a5 >= 0 )
            {
                ec1_fieldA = (4 * (a5 + 0x4000) * ec1_fieldA) >> 17;
                ec2_fieldA = (4 * (a5 + 0x4000) * ec2_fieldA) >> 17;
                ec3_fieldA = (4 * (a5 + 0x4000) * ec3_fieldA) >> 17;
            }
            polypoint1->X = ec1->view_width;
            polypoint2 = &poly_ptr->vertex_second;
            polypoint1->Y = ec1->view_height;
            polypoint1->U = 0x1FFFFF + texture_scroll.x.val;
            polypoint1->V = 0x1FFFFF + texture_scroll.y.val;
            polypoint1->S = ec1_fieldA << 8;
            poly_ptr->vertex_second.X = ec2->view_width;
            polypoint3 = &poly_ptr->vertex_third;
            polypoint2->Y = ec2->view_height;
            polypoint2->U = texture_scroll.x.val;
            polypoint2->V = 0x1FFFFF + texture_scroll.y.val;
            polypoint2->S = ec2_fieldA << 8;
            polypoint3->X = ec3->view_width;
            polypoint3->Y = ec3->view_height;
            polypoint3->U = texture_scroll.x.val;
            polypoint3->V = texture_scroll.y.val;
            polypoint3->S = ec3_fieldA << 8;
            return current_polygon_bucket;
        }
    }
    return NULL;
}

enum WallFaceDirection { WallFaceBack, WallFaceFront, WallFaceLeft, WallFaceRight, WallFaceCount };
enum { WallMeshDepthBias = 64, WallMeshTriangleCount = 10 };

static const signed char wall_neighbor[WallFaceCount][2] = {{0, -1}, {0, 1}, {-1, 0}, {1, 0}};
static const unsigned char wall_face_ends[WallFaceCount][2] = {{1, 0}, {2, 3}, {0, 2}, {3, 1}};

static void draw_gold_deposit(struct EngineCoord *const corners[4], int x, int y, int band, enum WallFaceDirection side);
static void draw_obsidian_cap(struct EngineCoord *const corners[4], int x, int y);
static TbBool load_authored_wall_panels(void);
static TbBool draw_authored_wall_panel(struct EngineCoord *const corners[4], struct WallTextureRegion region,
    unsigned short texture, int shade, enum WallFaceDirection side, int height,
    const struct RoomTerrainKit *kit, unsigned int variant, TbBool obsidian);
static void draw_authored_wall_connector(int x, int y, int height);
static TbBool render_gold_deposits;
static TbBool render_obsidian;
static TbBool render_lava;
static TbBool render_blood;
static TbBool render_wfto_terrain;
static TbBool render_toxic;
static TbBool render_authored_walls;
static unsigned char drawn_wall_connectors[MAX_SUBTILES_Y + 1][MAX_SUBTILES_X + 1];

struct WallRimVertex {
    struct EngineCoord position;
    int inset;
    int drop;
};

struct WallRim {
    unsigned int edges;
    struct WallRimVertex vertex[WallFaceCount];
};

enum {
    StandardWallVariants = 6,
    StandardWallProfile = WallTextureReinforcedSide,
    StandardConnectorProfile = StandardWallProfile + StandardWallVariants,
    TreasuryWallVariants = WallTextureTreasuryWallC - WallTextureTreasuryWallA + 1,
    WorkRoomWallVariants = 4,
};
static struct WallMeshProfile wall_mesh_profiles[StandardConnectorProfile + 1];
static struct WallMeshProfile treasury_wall_profiles[TreasuryWallVariants];
static struct WallMeshProfile lair_pen_wall_profiles[2 * LairPenWallVariants];

struct RoomTerrainKit {
    SlabKind floor, wall;
    enum WallTextureLayer floor_layer, wall_layer;
    unsigned int wall_variants;
    const struct WallMeshProfile *profiles;
    unsigned char extra_theme; // One-based ExtraRoomTheme, or zero
    TbBool floor_only;         // Bridges replace the floor and keep the walls around them
};

// Prison, Torture Chamber, Graveyard, Temple and Barracks/Guard Post use the
// WFTO Prison, Torture Chamber, Crypt, Sanctuary and Garrison kits.
enum ExtraRoomTheme {
    ExtraPrison, ExtraTorture, ExtraCrypt, ExtraSanctuary, ExtraGarrison, ExtraAlchemy, ExtraRoomThemes,
    ExtraArena = ExtraRoomThemes, ExtraBeastDen, ExtraSpiritChamber, ExtraTavern, ExtraThemeCount,
};
enum ExtraRoomPart {
    ExtraRoomWallSections = ExtraRoomThemes * WorkRoomWallVariants * WallMeshBands * STL_PER_SLB,
    ExtraRoomConnector = ExtraRoomWallSections,
    ExtraRoomGarrisonDecor = ExtraRoomConnector + ExtraRoomThemes,
    ExtraRoomPrisonClutter = ExtraRoomGarrisonDecor + 4,
    ExtraRoomTortureClutter = ExtraRoomPrisonClutter + 4,
    ExtraRoomCryptBones = ExtraRoomTortureClutter + 3,
    ExtraRoomAlchemyClutter = ExtraRoomCryptBones + 2,
    ExtraRoomAlchemyCauldron = ExtraRoomAlchemyClutter + 4,
    ExtraRoomPartCount = ExtraRoomAlchemyCauldron + 1,
};
static struct PropMeshPart extra_room_parts[ExtraRoomPartCount];
static float extra_connector_height[ExtraRoomThemes];
static const enum WallTextureLayer extra_connector_layer[ExtraRoomThemes] = {
    WallTexturePrisonProps, WallTextureTortureConnector, WallTexturePanelCrypt,
    WallTextureSanctuaryProps, WallTexturePanelGarrison, WallTexturePanelAlchemy,
};

enum NexusRoomPart {
    NexusRoomCount = ExtraThemeCount - ExtraRoomThemes,
    NexusRoomConnector = NexusRoomCount * WorkRoomWallVariants * WallMeshBands * STL_PER_SLB,
    NexusRoomSpiritPillar = NexusRoomConnector + NexusRoomCount,
    NexusRoomSpiritShaft,
    NexusRoomTavernTable,
    NexusRoomCauldron,
    NexusRoomPartCount,
};
static struct PropMeshPart nexus_room_parts[NexusRoomPartCount];
static float nexus_connector_height[NexusRoomCount];
static const enum WallTextureLayer nexus_connector_layer[NexusRoomCount] = {
    WallTextureArenaConnector, WallTextureNone, WallTextureSpiritChamberConnector, WallTextureTavernConnector,
};
static const enum WallTextureLayer nexus_panel_material[NexusRoomCount][WorkRoomWallVariants] = {
    {WallTexturePanelArena, WallTexturePanelArena, WallTexturePanelArena, WallTexturePanelArena},
    {WallTexturePanelBeastDen, WallTexturePanelBeastDen, WallTexturePanelBeastDenAlt, WallTexturePanelBeastDenAlt},
    {WallTexturePanelSpiritChamberAlt, WallTexturePanelSpiritChamber, WallTexturePanelSpiritChamber, WallTexturePanelSpiritChamber},
    {WallTexturePanelTavern, WallTexturePanelTavern, WallTexturePanelTavern, WallTexturePanelTavern},
};

static const struct RoomTerrainKit room_terrain_kits[] = {
    {SlbT_TREASURE, SlbT_TREASURE_WALL, WallTextureTreasuryFloor, WallTextureTreasuryWallA,
        TreasuryWallVariants, treasury_wall_profiles, 0, false},
    {SlbT_LAIR, SlbT_LAIR_WALL, WallTextureLairFloor, WallTextureLairWallA,
        LairPenWallVariants, lair_pen_wall_profiles, 0, false},
    {SlbT_GARDEN, SlbT_GARDEN_WALL, WallTexturePenFloor, WallTexturePenWallA,
        LairPenWallVariants, lair_pen_wall_profiles + LairPenWallVariants, 0, false},
    {SlbT_TRAINING, SlbT_TRAINING_WALL, WallTextureBarracksFloor, WallTexturePanelBarracks, WorkRoomWallVariants, NULL, 0, false},
    {SlbT_LIBRARY, SlbT_LIBRARY_WALL, WallTextureArchivesFloor, WallTexturePanelArchives, WorkRoomWallVariants, NULL, 0, false},
    {SlbT_WORKSHOP, SlbT_WORKSHOP_WALL, WallTextureFoundryFloor, WallTexturePanelFoundry, WorkRoomWallVariants, NULL, 0, false},
    {SlbT_PRISON, SlbT_PRISON_WALL, WallTexturePrisonFloor, WallTexturePanelPrison, WorkRoomWallVariants, NULL, 1 + ExtraPrison, false},
    {SlbT_TORTURE, SlbT_TORTURE_WALL, WallTextureTortureFloor, WallTexturePanelTorture, WorkRoomWallVariants, NULL, 1 + ExtraTorture, false},
    {SlbT_GRAVEYARD, SlbT_GRAVEYARD_WALL, WallTextureCryptFloor, WallTexturePanelCrypt, WorkRoomWallVariants, NULL, 1 + ExtraCrypt, false},
    {SlbT_TEMPLE, SlbT_TEMPLE_WALL, WallTextureSanctuaryFloor, WallTexturePanelSanctuary, WorkRoomWallVariants, NULL, 1 + ExtraSanctuary, false},
    {SlbT_BARRACKS, SlbT_BARRACKS_WALL, WallTextureGarrisonFloor, WallTexturePanelGarrison, WorkRoomWallVariants, NULL, 1 + ExtraGarrison, false},
    {SlbT_GUARDPOST, SlbT_BARRACKS_WALL, WallTextureGarrisonFloor, WallTexturePanelGarrison, WorkRoomWallVariants, NULL, 1 + ExtraGarrison, false},
    {SlbT_ALCHEMY_AREA, SlbT_ALCHEMY_WALL, WallTextureAlchemyFloor, WallTexturePanelAlchemy, WorkRoomWallVariants, NULL, 1 + ExtraAlchemy, false},
    {SlbT_BRIDGE, SlbT_BRIDGE, WallTextureBridgeWoodFloor, WallTextureNone, 1, NULL, 0, true},
    {SlbT_BRIDGE, SlbT_BRIDGE, WallTextureBridgeStoneFloor, WallTextureNone, 1, NULL, 0, true},
    {SlbT_ARENA, SlbT_ARENA_WALL, WallTextureArenaFloor, WallTexturePanelArena, WorkRoomWallVariants, NULL, 1 + ExtraArena, false},
    {SlbT_BEAST_DEN, SlbT_BEAST_DEN_WALL, WallTextureBeastDenFloor, WallTexturePanelBeastDen, WorkRoomWallVariants, NULL, 1 + ExtraBeastDen, false},
    {SlbT_SPIRIT_CHAMBER, SlbT_SPIRIT_CHAMBER_WALL, WallTextureSpiritChamberFloor, WallTexturePanelSpiritChamber, WorkRoomWallVariants, NULL, 1 + ExtraSpiritChamber, false},
    {SlbT_TAVERN, SlbT_TAVERN_WALL, WallTextureTavernFloor, WallTexturePanelTavern, WorkRoomWallVariants, NULL, 1 + ExtraTavern, false},
    // Tagged floor and prop layers use the existing 3x3 and plain UV paths.
    {SlbT_SCAVENGER, SlbT_SCAVENGER_WALL, WallTextureArchivesFloorEdge, WallTextureNone, 1, NULL, 0, false},
    // The Nexus Casino kit tags its floor with bit 7 on the first Casino layer.
    {SlbT_CASINO, SlbT_CASINO_WALL, WallTextureCasino, WallTextureNone, 1, NULL, 0, false},
};
enum { RoomKitPrison = 6, RoomKitBridgeWood = RoomKitPrison + 7, RoomKitBridgeStone,
    RoomKitArena, RoomKitBeastDen, RoomKitSpiritChamber, RoomKitTavern, RoomKitScavenger, RoomKitCasino };

static const struct RoomTerrainKit *room_kit_for_floor(SlabKind kind)
{
    switch (kind)
    {
    case SlbT_TREASURE: return render_treasury ? &room_terrain_kits[0] : NULL;
    case SlbT_LAIR: return render_lair_and_pen ? &room_terrain_kits[1] : NULL;
    case SlbT_GARDEN: return render_lair_and_pen ? &room_terrain_kits[2] : NULL;
    case SlbT_TRAINING: return (training_model || render_work_rooms) ? &room_terrain_kits[3] : NULL;
    case SlbT_LIBRARY: return (library_model || render_work_rooms) ? &room_terrain_kits[4] : NULL;
    case SlbT_SCAVENGER: return scavenger_model ? &room_terrain_kits[RoomKitScavenger] : NULL;
    case SlbT_WORKSHOP: return (workshop_model || render_work_rooms) ? &room_terrain_kits[5] : NULL;
    case SlbT_PRISON: return (prison_model || render_extra_rooms) ? &room_terrain_kits[RoomKitPrison] : NULL;
    case SlbT_TORTURE: return (chamber_model || render_extra_rooms) ? &room_terrain_kits[RoomKitPrison + 1] : NULL;
    case SlbT_GRAVEYARD: return (graveyard_model || render_extra_rooms) ? &room_terrain_kits[RoomKitPrison + 2] : NULL;
    case SlbT_TEMPLE: return (temple_model || render_extra_rooms) ? &room_terrain_kits[RoomKitPrison + 3] : NULL;
    case SlbT_BARRACKS: return (barracks_model || render_extra_rooms) ? &room_terrain_kits[RoomKitPrison + 4] : NULL;
    case SlbT_GUARDPOST: return (guardpost_model || render_extra_rooms) ? &room_terrain_kits[RoomKitPrison + 5] : NULL;
    case SlbT_ALCHEMY_AREA: return (alchemy_model || render_extra_rooms) ? &room_terrain_kits[RoomKitPrison + 6] : NULL;
    case SlbT_BRIDGE: return render_extra_rooms ? &room_terrain_kits[RoomKitBridgeWood] : NULL;
    case SlbT_ARENA: return (arena_model || render_nexus_rooms) ? &room_terrain_kits[RoomKitArena] : NULL;
    case SlbT_BEAST_DEN: return render_nexus_rooms ? &room_terrain_kits[RoomKitBeastDen] : NULL;
    case SlbT_SPIRIT_CHAMBER: return render_nexus_rooms ? &room_terrain_kits[RoomKitSpiritChamber] : NULL;
    case SlbT_TAVERN: return render_nexus_rooms ? &room_terrain_kits[RoomKitTavern] : NULL;
    case SlbT_CASINO: return casino_model ? &room_terrain_kits[RoomKitCasino] : NULL;
    default: return NULL;
    }
}

static TbBool render_wall_materials;
static TbBool render_ground_surfaces;
static TbBool render_wall_meshes;
static TbBool corridor_floor_atlas;
static TbBool heart_kit;
static struct CorridorLights corridor_lights;

const struct CorridorLights *get_corridor_lights(void)
{
    return &corridor_lights;
}

static TbBool standard_wall_profile_loaded;
static TbBool standard_wall_variants_loaded;

static TbBool load_wall_mesh_profiles(void)
{
    static TbBool checked;
    static TbBool ready;
    if (checked)
        return ready;
    checked = true;
    corridor_floor_atlas = LbFileExists(prepare_file_path(FGrp_FxData, "corridor-v2.flag"));
    heart_kit = dungeon_heart_has_braziers();
    if (corridor_floor_atlas)
        SYNCLOG("Using Keeper Nexus corridor floor atlas");
    const size_t header_size = sizeof("KNWMESH1") - 1;
    unsigned char data[sizeof("KNWMESH1") - 1 + sizeof(wall_mesh_profiles)];
    const char *path = prepare_file_path(FGrp_FxData, "wall-meshes.dat");
    const long length = LbFileLoadAtMax(path, data, sizeof(data));
    if (length == LbLoadAtMax_Missing)
        return false;
    const TbBool variants = length == sizeof(data) && memcmp(data, "KNWMESH3", header_size) == 0;
    const TbBool standard = length == header_size + (StandardWallProfile + 1) * sizeof(struct WallMeshProfile)
        && memcmp(data, "KNWMESH2", header_size) == 0;
    const TbBool legacy = length == header_size + StandardWallProfile * sizeof(struct WallMeshProfile)
        && memcmp(data, "KNWMESH1", header_size) == 0;
    if (!variants && !standard && !legacy)
    {
        WARNLOG("Invalid wall mesh file %s", path);
        return false;
    }
    for (size_t i = header_size; i < (size_t)length; i++)
    {
        if (data[i] < 44 || data[i] > 116)
        {
            WARNLOG("Wall mesh relief outside the supported range in %s", path);
            return false;
        }
    }
    memcpy(wall_mesh_profiles, data + header_size, (size_t)length - header_size);
    standard_wall_profile_loaded = variants || standard;
    standard_wall_variants_loaded = variants;
    ready = true;
    SYNCLOG("Loaded imported wall meshes for earth, rock and reinforced walls");
    if (variants)
        SYNCLOG("Loaded six Standard wall variants and the connector");
    else if (standard)
        SYNCLOG("Loaded the Standard reinforced wall profile for the local player");
    return true;
}

static enum WallTextureLayer wall_texture_layer(int stl_x, int stl_y, TbBool revealed)
{
    if (!render_wall_materials || !revealed)
        return WallTextureNone;
    const struct SlabMap *slab = get_slabmap_for_subtile(stl_x, stl_y);
    const SlabKind kind = slab->kind;
    if (kind == SlbT_GEMS && render_obsidian)
        return WallTextureObsidianWall;
    if (kind == SlbT_EARTH || kind == SlbT_TORCHDIRT || (kind == SlbT_GOLD && render_gold_deposits))
        return WallTextureEarthSide;
    if (kind == SlbT_PERMAFROST)
        return render_wfto_terrain ? WallTexturePermafrostSide : WallTextureRockSide;
    if (kind == SlbT_BRIMSTONE)
        return render_wfto_terrain ? WallTextureBrimstoneSide : WallTextureRockSide;
    if (kind == SlbT_ROCK)
        return WallTextureRockSide;
    if ((kind >= SlbT_WALLDRAPE && kind <= SlbT_DAMAGEDWALL) || kind == SlbT_GOLD_WALL || (render_treasury && kind == SlbT_TREASURE_WALL)
        || (render_lair_and_pen && (kind == SlbT_LAIR_WALL || kind == SlbT_GARDEN_WALL))
        || (graveyard_model && kind == SlbT_GRAVEYARD_WALL)
        || (barracks_model && kind == SlbT_BARRACKS_WALL)
        || (alchemy_model && kind == SlbT_ALCHEMY_WALL)
        || (arena_model && kind == SlbT_ARENA_WALL)
        || (den_model && kind == SlbT_BEAST_DEN_WALL)
        || (spirit_model && kind == SlbT_SPIRIT_CHAMBER_WALL)
        || (tavern_model && kind == SlbT_TAVERN_WALL)
        || (casino_model && kind == SlbT_CASINO_WALL)
        || (temple_model && kind == SlbT_TEMPLE_WALL)
        || (scavenger_model && kind == SlbT_SCAVENGER_WALL)
        || (render_work_rooms && (kind == SlbT_TRAINING_WALL || kind == SlbT_LIBRARY_WALL || kind == SlbT_WORKSHOP_WALL))
        || (render_extra_rooms && (kind == SlbT_PRISON_WALL || kind == SlbT_TORTURE_WALL || kind == SlbT_GRAVEYARD_WALL
            || kind == SlbT_TEMPLE_WALL || kind == SlbT_BARRACKS_WALL || kind == SlbT_ALCHEMY_WALL))
        || (render_nexus_rooms && (kind == SlbT_ARENA_WALL || kind == SlbT_BEAST_DEN_WALL
            || kind == SlbT_SPIRIT_CHAMBER_WALL || kind == SlbT_TAVERN_WALL)))
    {
        if (standard_wall_profile_loaded && kind != SlbT_DAMAGEDWALL && slabmap_owner(slab) == my_player_number)
            return WallTextureStandardSide;
        return WallTextureReinforcedSide;
    }
    return WallTextureNone;
}

static unsigned char mesh_team_colour(PlayerNumber owner)
{
    if (owner < 0 || owner >= PLAYERS_COUNT || owner == game.neutral_player_num || owner == PLAYER_NEUTRAL)
        return 0;
    const unsigned char colour = get_player_color_idx(owner);
    return colour < COLOURS_COUNT && colour != PLAYER_NEUTRAL ? colour + 1 : 0;
}

static void set_wall_texture(struct BucketKindPolygonStandard *poly, struct WallTextureRegion region)
{
    if (poly != NULL)
        poly->wall_texture = region;
}

static int wall_face_segment(enum WallFaceDirection side, int stl_x, int stl_y)
{
    const int segment = (side == WallFaceBack || side == WallFaceFront ? stl_x : stl_y) % STL_PER_SLB;
    if (side == WallFaceBack || side == WallFaceRight)
        return STL_PER_SLB - 1 - segment;
    return segment;
}

static const unsigned char *wall_face_relief(enum WallTextureLayer layer, int height, int segment)
{
    const int band = clamp(height - 1, 0, WallMeshBands - 1);
    // Permafrost and Brimstone use the earth block relief.
    if (layer == WallTexturePermafrostSide || layer == WallTextureBrimstoneSide)
        return wall_mesh_profiles[WallTextureEarthSide - 1].depth[band][segment];
    if (layer >= WallTextureTreasuryWallA)
    {
        for (size_t i = 0; i < sizeof(room_terrain_kits) / sizeof(room_terrain_kits[0]); ++i)
        {
            const struct RoomTerrainKit *kit = &room_terrain_kits[i];
            const unsigned int variant = layer - kit->wall_layer;
            if (kit->profiles != NULL && variant < kit->wall_variants)
                return kit->profiles[variant].depth[band][segment];
        }
    }
    int profile = layer - 1;
    if (layer == WallTextureStandardSide)
        profile = StandardWallProfile;
    else if (layer >= WallTextureStandardSideB && layer <= WallTextureStandardSideF)
        profile = StandardWallProfile + 1 + layer - WallTextureStandardSideB;
    return wall_mesh_profiles[profile].depth[band][segment];
}

static unsigned short cutaway_column_mask(const struct Map *map, const struct Column *column)
{
    if (column->solidmask >= (1 << 3) && !(map->flags & (SlbAtFlg_IsDoor | SlbAtFlg_IsRoom)) && !(column->bitfields & 0xE))
        return column->solidmask & 3;
    return column->solidmask;
}

static unsigned char standard_connector_corners(int x, int y, int height, TbBool cutaway)
{
    if (height < 2)
        return 0;
    const struct Column *unrevealed = get_column(game.unrevealed_column_idx);
    const unsigned int top_band = 1u << (height - 1);
    unsigned char solid[3][3] = {{0}}, standard[3][3] = {{0}};
    for (int row = 0; row < 3; ++row)
    for (int col = 0; col < 3; ++col)
    {
        const int sx = x + col - 1, sy = y + row - 1;
        if (sx < 0 || sx >= game.map_subtiles_x || sy < 0 || sy >= game.map_subtiles_y)
            continue;
        const struct Map *map = get_map_block_at(sx, sy);
        const TbBool revealed = map_block_revealed(map, my_player_number);
        const struct Column *column = revealed ? get_map_column(map) : unrevealed;
        const unsigned short mask = revealed ? rendered_column_mask(map, column, sx, sy, cutaway)
            : cutaway ? column->solidmask & 3 : column->solidmask;
        if (mask & top_band)
        {
            solid[row][col] = 1;
            standard[row][col] = wall_texture_layer(sx, sy, revealed) == WallTextureStandardSide;
        }
    }

    unsigned char corners = 0;
    for (int row = 0; row < 2; ++row)
    for (int col = 0; col < 2; ++col)
    {
        // Classify the shared grid vertex in NW, NE, SW, SE order. All
        // neighboring caps see the same result at the same height.
        const unsigned int occupied = solid[row][col] | (solid[row][col + 1] << 1)
            | (solid[row + 1][col] << 2) | (solid[row + 1][col + 1] << 3);
        if (occupied == 0 || occupied == 15)
            continue;
        const unsigned int theme = standard[row][col] | (standard[row][col + 1] << 1)
            | (standard[row + 1][col] << 2) | (standard[row + 1][col + 1] << 3);
        // Straight runs join at slab boundaries. Turns, projecting edges
        // and changes of material also get a connector within a slab.
        const TbBool straight_x = occupied == 3 || occupied == 12;
        const TbBool straight_y = occupied == 5 || occupied == 10;
        if (theme != occupied || (!straight_x && !straight_y)
            || (straight_x && (x + col) % STL_PER_SLB == 0)
            || (straight_y && (y + row) % STL_PER_SLB == 0))
            corners |= 1u << (row * 2 + col);
    }
    return corners;
}

static uint32_t scenery_variant_key(uint32_t x, uint32_t y, uint32_t salt)
{
    uint32_t key = x * UINT32_C(0x1f123bb5)
        ^ y * UINT32_C(0x05491333)
        ^ salt * UINT32_C(0x9e3779b9);
    key ^= key >> 16;
    key *= UINT32_C(0x7feb352d);
    return key ^ (key >> 15);
}

static uint32_t terrain_variant_key(int x, int y, uint32_t salt)
{
    // All nine subtiles of the slab share a key for a given surface.
    return scenery_variant_key(subtile_slab(x), subtile_slab(y), salt);
}

static enum WallTextureLayer standard_wall_variant(int x, int y, enum WallFaceDirection side)
{
    const unsigned int variant = terrain_variant_key(x, y, side + 1) % StandardWallVariants;
    return variant == 0 ? WallTextureStandardSide : WallTextureStandardSideB + variant - 1;
}

static enum WallTextureLayer standard_floor_texture(int x, int y, TbBool revealed)
{
    if (!render_wall_materials || !revealed)
        return WallTextureNone;
    const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    // Visible rival corridors need the same paving with their own seal.
    const TbBool claimed = slab->kind == SlbT_CLAIMED;
    if (!claimed && !rendered_door_slab_at(x, y))
        return WallTextureNone;
    if ((!claimed || !corridor_floor_atlas) && slabmap_owner(slab) != my_player_number)
        return WallTextureNone;
    return terrain_variant_key(x, y, WallFaceCount + 1) & 1u ? WallTextureStandardFloorB : WallTextureStandardFloorA;
}

static void queue_corridor_sign(int x, int y, int side);

enum CorridorNeighbor { CorridorOpen, CorridorWall, CorridorThreshold };

static enum CorridorNeighbor corridor_neighbor(int x, int y)
{
    if (subtile_coords_invalid(x, y))
        return CorridorOpen;
    const struct Map *map = get_map_block_at(x, y);
    if (!map_block_revealed(map, my_player_number))
        return CorridorOpen;
    const SlabKind kind = get_slabmap_for_subtile(x, y)->kind;
    if (kind == SlbT_CLAIMED)
        return CorridorOpen;
    if (slab_kind_is_door(kind))
        return CorridorThreshold;
    if (map->flags & SlbAtFlg_Blocking)
        return CorridorWall;
    if (slab_kind_is_room(kind) || kind == SlbT_PATH || kind == SlbT_ROCK_FLOOR)
        return CorridorThreshold;
    return CorridorOpen;
}

// Edges use N,S,W,E bits. Connectors mark isolated diagonal walls NW,NE,SW,SE.
// Work from the slab centre so every subtile gets exactly the same mask.
static void corridor_floor_region(struct WallTextureRegion *region, int x, int y)
{
    int cx = slab_subtile_center(subtile_slab(x));
    int cy = slab_subtile_center(subtile_slab(y));
    unsigned int edges = 0, corners = 0;
    for (int side = 0; side < WallFaceCount; ++side)
    {
        const int dx = wall_neighbor[side][0] * STL_PER_SLB;
        const int dy = wall_neighbor[side][1] * STL_PER_SLB;
        enum CorridorNeighbor neighbor = corridor_neighbor(cx + dx, cy + dy);
        if (neighbor == CorridorWall)
            edges |= 1u << side;
        // One post at the start of each continuous transition. Preserve the
        // walking centre and never place a post between two corridor slabs.
        if (x == cx && y == cy && neighbor == CorridorThreshold)
        {
            const int px = cx + dy, py = cy - dx;
            if (subtile_coords_invalid(px, py) || get_slabmap_for_subtile(px, py)->kind != SlbT_CLAIMED
                || corridor_neighbor(px + dx, py + dy) != CorridorThreshold)
                queue_corridor_sign(cx, cy, side);
        }
    }
    for (int i = 0; i < 4; ++i)
    {
        const int horizontal = 2 + (i & 1), vertical = i >> 1;
        if (edges & ((1u << horizontal) | (1u << vertical)))
            continue;
        const int nx = cx + wall_neighbor[horizontal][0] * STL_PER_SLB;
        const int ny = cy + wall_neighbor[vertical][1] * STL_PER_SLB;
        if (corridor_neighbor(nx, ny) == CorridorWall)
            corners |= 1u << i;
    }
    const unsigned int key = terrain_variant_key(cx, cy, WallFaceCount + 1);
    region->layer = !edges && !corners && key % 11 == 0 ? WallTextureStandardFloorB : WallTextureStandardFloorA;
    region->exposed_edges = edges;
    region->connectors = corners;
    // Only claimed floors receive a seal. Doors and room underlays share
    // these texture layers, but have no reason to display one.
    if (region->team_colour)
        region->team_colour |= 16;
}

static unsigned char room_kit_floor_edges(int x, int y, const struct SlabMap *floor)
{
    unsigned char edges = 0;
    for (int side = 0; side < WallFaceCount; ++side)
    {
        const int nx = x + STL_PER_SLB * wall_neighbor[side][0];
        const int ny = y + STL_PER_SLB * wall_neighbor[side][1];
        const struct SlabMap *neighbor = get_slabmap_for_subtile(nx, ny);
        if (neighbor->kind != floor->kind || neighbor->room_index != floor->room_index)
            edges |= 1u << side;
    }
    return edges;
}

// Arena sand: bit 16 sets the chalk sun on the room's centre slab. Pit slabs
// set bit 32 and report the sides facing the rim or a stair, where the shader
// paints the red ring. Rim and stair slabs keep their room edges for the kerb.
static void arena_floor_region(struct WallTextureRegion *region, const struct SlabMap *floor, int x, int y)
{
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    const struct Room *room = room_get(floor->room_index);
    region->team_colour |= 128;
    if (room_exists(room) && sx == subtile_slab(room->central_stl_x) && sy == subtile_slab(room->central_stl_y))
        region->team_colour |= 16;
    const int pit = 1 + DUNGEON_SUBFLOOR_LEVELS;
    const int cx = slab_subtile_center(sx), cy = slab_subtile_center(sy);
    if (get_map_block_at(cx, cy)->floor_recess != pit)
        return;
    unsigned char ring = 0;
    for (int side = 0; side < WallFaceCount; ++side)
    {
        const struct Map *next = get_map_block_at(cx + STL_PER_SLB * wall_neighbor[side][0],
            cy + STL_PER_SLB * wall_neighbor[side][1]);
        if (next->floor_recess != pit)
            ring |= 1u << side;
    }
    region->team_colour |= 32;
    region->exposed_edges = ring;
}

// Beast Den: bit 7 selects the den materials, bit 4 a moss sleeping hollow
// and bit 5 the bottom of the burrow shaft. The log edge follows the exposed
// room edges, like the Arena kerb.
// Spirit Chamber: bit 7 selects its materials and bit 4 the moon-phase disc
// under the soul lantern. The silver border follows the exposed room edges.
static void spirit_floor_region(struct WallTextureRegion *region, const struct SlabMap *floor, int x, int y)
{
    region->team_colour |= 128;
    const struct Room *room = room_get(floor->room_index);
    if (room_exists(room) && subtile_slab(x) == subtile_slab(room->central_stl_x)
        && subtile_slab(y) == subtile_slab(room->central_stl_y))
        region->team_colour |= 16;
}

// Tavern: bit 7 selects its materials and bit 4 the slate barley inset. The
// insets lie on the inner slabs beside the bread oven, between the dining
// tables. The copper sill follows the exposed room edges.
static void tavern_floor_region(struct WallTextureRegion *region, const struct SlabMap *floor, int x, int y)
{
    region->team_colour |= 128;
    const struct Room *room = room_get(floor->room_index);
    if (!room_exists(room))
        return;
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    if (abs(sx - subtile_slab(room->central_stl_x)) + abs(sy - subtile_slab(room->central_stl_y)) != 1)
        return;
    for (int i = 0; i < 4; ++i)
        if (get_slabmap_block(sx + wall_neighbor[i][0], sy + wall_neighbor[i][1])->room_index != floor->room_index)
            return;
    region->team_colour |= 16;
}

// Casino: bit 7 selects its materials and bit 4 the eight-spoke wheel
// mosaic on the inner slabs beside the centre. The gilt diamond border
// follows the exposed room edges.
static void casino_floor_region(struct WallTextureRegion *region, const struct SlabMap *floor, int x, int y)
{
    region->team_colour |= 128;
    const struct Room *room = room_get(floor->room_index);
    if (!room_exists(room))
        return;
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    if (abs(sx - subtile_slab(room->central_stl_x)) + abs(sy - subtile_slab(room->central_stl_y)) != 1)
        return;
    for (int i = 0; i < 4; ++i)
        if (get_slabmap_block(sx + wall_neighbor[i][0], sy + wall_neighbor[i][1])->room_index != floor->room_index)
            return;
    region->team_colour |= 16;
}

static void den_floor_region(struct WallTextureRegion *region, int x, int y)
{
    region->team_colour |= 128;
    if (get_map_block_at(x, y)->floor_recess != 0)
        region->team_colour |= 32;
    else if (den_hollow_slab(subtile_slab(x), subtile_slab(y)))
        region->team_colour |= 16;
}

static TbBool is_room_kit_wall(const struct RoomTerrainKit *kit, const struct SlabMap *slab)
{
    return slab_kind_is_fortified_wall(slab->kind) || slab->kind == kit->wall;
}

static const struct RoomTerrainKit *room_kit_wall_face(int x, int y, enum WallFaceDirection side)
{
    const struct SlabMap *wall = get_slabmap_for_subtile(x, y);
    const int nx = x + wall_neighbor[side][0], ny = y + wall_neighbor[side][1];
    const struct SlabMap *floor = get_slabmap_for_subtile(nx, ny);
    const struct RoomTerrainKit *kit = room_kit_for_floor(floor->kind);
    if (kit != NULL && !kit->floor_only && is_room_kit_wall(kit, wall) && slabmap_owner(floor) == slabmap_owner(wall)
        && map_block_revealed(get_map_block_at(x, y), my_player_number)
        && map_block_revealed(get_map_block_at(nx, ny), my_player_number))
        return kit;
    return NULL;
}

/** Wooden bridges span water. Anything else under a bridge, such as lava, gets stone. */
static TbBool bridge_over_water(int stl_x, int stl_y)
{
    // The slab remembers the liquid it was built over.
    switch (slabmap_wlb(get_slabmap_for_subtile(stl_x, stl_y)))
    {
    case WlbT_Water: case WlbT_Blood: return true;
    case WlbT_Lava: case WlbT_Toxic: return false;
    default: break;
    }
    // The bridge columns keep the liquid cubes they were built over.
    const struct Column *column = get_column_at(stl_x, stl_y);
    for (int i = 0; i < COLUMN_STACK_HEIGHT; ++i)
    {
        if (cube_is_lava(column->cubes[i]))
            return false;
        if (cube_is_water(column->cubes[i]))
            return true;
    }
    // Otherwise use the nearest liquid beside the crossing.
    const MapSlabCoord sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
    for (int radius = 1; radius <= 3; ++radius)
    {
        int water = 0, lava = 0;
        for (int dy = -radius; dy <= radius; ++dy)
        for (int dx = -radius; dx <= radius; ++dx)
        {
            if (max(abs(dx), abs(dy)) != radius)
                continue;
            const struct SlabMap *slab = get_slabmap_block(sx + dx, sy + dy);
            water += slab_kind_is_water(slab->kind);
            lava += slab_kind_is_lava(slab->kind);
        }
        if (water != lava)
            return water > lava;
    }
    return false;
}

static enum WallTextureLayer bridge_liquid_layer(int x, int y)
{
    struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    if (slab->kind != SlbT_BRIDGE)
        return WallTextureNone;
    switch (slabmap_wlb(slab))
    {
    case WlbT_Water: return WallTextureWater;
    case WlbT_Lava: return WallTextureLava;
    case WlbT_Blood: return WallTextureBlood;
    case WlbT_Toxic: return WallTextureToxic;
    default: return WallTextureNone;
    }
}

static enum WallTextureLayer column_liquid_floor(const struct Map *map, int stl_x, int stl_y)
{
    if (render_bridge_meshes && (map->flags & SlbAtFlg_IsRoom))
    {
        const enum WallTextureLayer liquid = bridge_liquid_layer(stl_x, stl_y);
        if (liquid != WallTextureNone)
            return liquid;
    }
    const struct Column *column = get_map_column(map);
    if (column->solidmask & 1)
        return WallTextureNone;
    switch (subtile_liquid_type(stl_x, stl_y))
    {
    case WlbT_Blood: return render_blood ? WallTextureBlood : WallTextureWater;
    case WlbT_Toxic: return render_toxic ? WallTextureToxic : WallTextureLava;
    case WlbT_Water: return WallTextureWater;
    case WlbT_Lava: return WallTextureLava;
    default: return WallTextureNone;
    }
}

static unsigned char liquid_shore_mask(int x, int y, enum WallTextureLayer liquid)
{
    static const signed char offsets[8][2] = {
        {0, -1}, {0, 1}, {-1, 0}, {1, 0},
        {-1, -1}, {1, -1}, {-1, 1}, {1, 1},
    };
    unsigned char edges = 0;
    for (int i = 0; i < 8; ++i)
    {
        const int nx = x + offsets[i][0];
        const int ny = y + offsets[i][1];
        const struct Map *map = get_map_block_at(nx, ny);
        if (map_block_revealed(map, my_player_number) && column_liquid_floor(map, nx, ny) != liquid
            && !map_block_has_rendered_abyss(map, nx, ny))
            edges |= 1u << i;
    }
    return edges;
}

static void wall_projection(enum WallFaceDirection side, int outward, int up, float *x, float *y, float *z)
{
    static const signed char normal[WallFaceCount][2] = {{0, 1}, {0, -1}, {-1, 0}, {1, 0}};
    const int dx = outward * normal[side][0];
    const int dz = outward * normal[side][1];
    const float zoom = (float)(camera_zoom / pixel_size) / 1073741824.f;
    *x = zoom * (dx * camera_matrix.r[0].v[0] + up * camera_matrix.r[0].v[1] + dz * camera_matrix.r[0].v[2]);
    *y = -zoom * (dx * camera_matrix.r[1].v[0] + up * camera_matrix.r[1].v[1] + dz * camera_matrix.r[1].v[2]);
    *z = (dx * camera_matrix.r[2].v[0] + up * camera_matrix.r[2].v[1] + dz * camera_matrix.r[2].v[2]) / 32768.f;
}

static const enum WallFaceDirection wall_top_edges[WallFaceCount] = {
    WallFaceBack, WallFaceRight, WallFaceFront, WallFaceLeft,
};

static void prepare_wall_rim(struct WallRim *rim, const struct EngineCol *back, const struct EngineCol *front,
    int height, int stl_x, int stl_y, enum WallTextureLayer layer, unsigned char render_flags,
    unsigned short solid_mask, const unsigned short neighbors[WallFaceCount])
{
    rim->edges = 0;
    if (!render_wall_meshes || layer == WallTextureNone || layer == WallTextureStandardSide || layer == WallTextureObsidianWall
        || height < 2 || height > COLUMN_STACK_HEIGHT
        || solid_mask != (1u << height) - 1 || (render_flags & (SlbAtFlg_Unexplored | SlbAtFlg_TaggedValuable)))
        return;

    // Leave room for the cap, sides and abyss walls together. A rim cannot
    // fall back to a flat side or cap independently once it has been queued.
    const int max_triangles = WallFaceCount * (COLUMN_STACK_HEIGHT * WallMeshTriangleCount + 1
        + 2 + 2 * (ABYSS_WALL_RENDER_HEIGHT + 1));
    if (poly_pool_end - getpoly < max_triangles * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return;

    const struct EngineCoord *corners[4] = {
        &back[0].cors[height], &back[1].cors[height], &front[1].cors[height], &front[0].cors[height],
    };
    for (int i = 0; i < WallFaceCount; ++i)
    {
        const enum WallFaceDirection side = wall_top_edges[i];
        // Keep the shared grid edge when a neighboring solid can meet it.
        if (neighbors[side] >> (height - 1))
            continue;
        const struct EngineCoord *a = corners[i], *b = corners[(i + 1) % WallFaceCount];
        const unsigned char *relief = wall_face_relief(layer, height - 1, wall_face_segment(side, stl_x, stl_y));
        struct WallRimVertex *edge = &rim->vertex[side];
        edge->inset = clamp(40 + relief[0] + relief[1] - 2 * WallMeshDepthBias, 24, 68);
        edge->drop = clamp(28 + (relief[0] - relief[1]) / 2, 14, 44);
        float x, y, z;
        wall_projection(side, -edge->inset, -edge->drop, &x, &y, &z);
        edge->position = (struct EngineCoord){
            .view_width = lroundf((a->view_width + b->view_width) * .5f + x),
            .view_height = lroundf((a->view_height + b->view_height) * .5f + y),
            .shade_intensity = (a->shade_intensity + b->shade_intensity) / 2,
            .z = lroundf((a->z + b->z) * .5f + z),
        };
        rim->edges |= 1u << side;
    }
}

static TbBool wall_mesh_front_facing(const struct EngineCoord *a, const struct EngineCoord *b, const struct EngineCoord *c)
{
    return (b->view_width - a->view_width) * (c->view_height - a->view_height)
        - (b->view_height - a->view_height) * (c->view_width - a->view_width) > 0;
}

static struct PolyPoint wall_mesh_point(const struct EngineCoord *point, float u, float v)
{
    return (struct PolyPoint){
        .X = point->view_width, .Y = point->view_height, .S = point->shade_intensity << 8,
        .U = lroundf(u * 0x1FFFFF) + texture_scroll.x.val,
        .V = lroundf(v * 0x1FFFFF) + texture_scroll.y.val,
    };
}

struct PerspectiveMeshPoint {
    struct XYZ camera;
    struct PolyPoint poly;
};

static struct XYZ unproject_mesh_position(const struct XYZ *camera)
{
    // The camera matrix is a rotation. Its transpose restores the unrotated
    // offset, where engine Y is height and engine Z runs against map Y.
    return (struct XYZ){
        map_x_pos + ((camera_matrix.r[0].v[0] * camera->x + camera_matrix.r[1].v[0] * camera->y
            + camera_matrix.r[2].v[0] * camera->z) >> 14),
        map_y_pos - ((camera_matrix.r[0].v[2] * camera->x + camera_matrix.r[1].v[2] * camera->y
            + camera_matrix.r[2].v[2] * camera->z) >> 14),
        map_z_pos + ((camera_matrix.r[0].v[1] * camera->x + camera_matrix.r[1].v[1] * camera->y
            + camera_matrix.r[2].v[1] * camera->z) >> 14),
    };
}

static void queue_perspective_mesh_triangle(const struct EngineCoord *const corner[3], const struct PolyPoint uv[3],
    struct WallTextureRegion material, long sort_depth, unsigned char depth_bias)
{
    enum { NearPlane = 32 };
    if (min(corner[0]->z, min(corner[1]->z, corner[2]->z)) > fade_max)
        return;
    struct PerspectiveMeshPoint in[3], clipped[4];
    for (int i = 0; i < 3; ++i)
        in[i] = (struct PerspectiveMeshPoint){{corner[i]->x, corner[i]->y, corner[i]->z}, uv[i]};

    int count = 0;
    for (int i = 0; i < 3; ++i)
    {
        const struct PerspectiveMeshPoint *a = &in[(i + 2) % 3], *b = &in[i];
        const TbBool inside_a = a->camera.z >= NearPlane, inside_b = b->camera.z >= NearPlane;
        if (inside_a != inside_b)
        {
            const float t = (NearPlane - a->camera.z) / (float)(b->camera.z - a->camera.z);
            clipped[count++] = (struct PerspectiveMeshPoint){
                .camera = {
                    a->camera.x + lroundf(t * (b->camera.x - a->camera.x)),
                    a->camera.y + lroundf(t * (b->camera.y - a->camera.y)),
                    NearPlane,
                },
                .poly = {
                    .U = a->poly.U + lroundf(t * (b->poly.U - a->poly.U)),
                    .V = a->poly.V + lroundf(t * (b->poly.V - a->poly.V)),
                    .S = a->poly.S + lroundf(t * (b->poly.S - a->poly.S)),
                },
            };
        }
        if (inside_b)
            clipped[count++] = *b;
    }
    if (count < 3)
        return;

    unsigned char outside = 15;
    for (int i = 0; i < count; ++i)
    {
        struct PolyPoint *p = &clipped[i].poly;
        perspective(&clipped[i].camera, p);
        outside &= (p->X < 0) | ((p->X >= vec_window_width) << 1)
            | ((p->Y < 0) << 2) | ((p->Y >= vec_window_height) << 3);
    }
    if (outside != 0)
        return;

    const int bucket = clamp(sort_depth / 16, 1, BUCKETS_COUNT - 1);
    for (int i = 1; i + 1 < count; ++i)
    {
        const struct PerspectiveMeshPoint *a = &clipped[0], *b = &clipped[i], *c = &clipped[i + 1];
        const int64_t area = (int64_t)(b->poly.X - a->poly.X) * (c->poly.Y - a->poly.Y)
            - (int64_t)(b->poly.Y - a->poly.Y) * (c->poly.X - a->poly.X);
        if (area <= 0)
            continue;
        if (poly_pool_end - getpoly < (ptrdiff_t)sizeof(struct BucketKindTexturedMeshTriangle))
            return;
        struct BucketKindTexturedMeshTriangle *triangle = (struct BucketKindTexturedMeshTriangle *)getpoly;
        getpoly += sizeof(*triangle);
        triangle->b.kind = QK_TexturedMeshTriangle;
        triangle->b.next = buckets[bucket];
        buckets[bucket] = &triangle->b;
        triangle->point[0] = a->poly;
        triangle->point[1] = b->poly;
        triangle->point[2] = c->poly;
        triangle->depth[0] = min(a->camera.z, UINT16_MAX);
        triangle->depth[1] = min(b->camera.z, UINT16_MAX);
        triangle->depth[2] = min(c->camera.z, UINT16_MAX);
        triangle->material = material;
        triangle->affine = false;
        triangle->depth_bias = depth_bias;
        if ((material.layer >= WallTextureCeilingRock && material.layer <= WallTexturePanelFoundry)
            || (material.layer >= WallTexturePanelPrison && material.layer <= WallTexturePanelAlchemy)
            || (material.layer >= WallTexturePanelArena && material.layer <= WallTexturePanelTavern))
        {
            triangle->world[0] = unproject_mesh_position(&a->camera);
            triangle->world[1] = unproject_mesh_position(&b->camera);
            triangle->world[2] = unproject_mesh_position(&c->camera);
        }
    }
}

static long perspective_mesh_shade(const struct EngineCoord *point, int light)
{
    struct EngineCoord lit = *point;
    lit.shade_intensity = clamp(light, 0, 16128);
    return find_fade_S(&lit);
}

static struct EngineCoord perspective_surface_point(const struct EngineCoord *const corner[4], float u, float v,
    int dx, int up, int dz)
{
    const float weights[4] = {(1-u)*(1-v), u*(1-v), u*v, (1-u)*v};
    float x = (camera_matrix.r[0].v[0] * dx + camera_matrix.r[0].v[1] * up + camera_matrix.r[0].v[2] * dz) / 16384.f;
    float y = (camera_matrix.r[1].v[0] * dx + camera_matrix.r[1].v[1] * up + camera_matrix.r[1].v[2] * dz) / 16384.f;
    float z = (camera_matrix.r[2].v[0] * dx + camera_matrix.r[2].v[1] * up + camera_matrix.r[2].v[2] * dz) / 16384.f;
    float light = 0;
    for (int i = 0; i < 4; ++i)
    {
        x += weights[i] * corner[i]->x;
        y += weights[i] * corner[i]->y;
        z += weights[i] * corner[i]->z;
        light += weights[i] * corner[i]->shade_intensity;
    }
    return (struct EngineCoord){.x = lroundf(x), .y = lroundf(y), .z = lroundf(z),
        .render_distance = lroundf(fabsf(x) + fabsf(y) + z), .shade_intensity = lroundf(light)};
}

static void draw_perspective_quad(struct EngineCoord *const corner[4], unsigned short texture, int shade,
    struct WallTextureRegion material, unsigned char depth_bias)
{
    if (material.layer == WallTextureNone || !WorldViewRenderer_HasTerrainMaterial(material.layer))
    {
        do_a_trig_gourad_tr(corner[0], corner[1], corner[2], texture, shade);
        do_a_trig_gourad_bl(corner[2], corner[3], corner[0], texture, shade);
        return;
    }
    static const int uv[4][2] = {{0,0}, {1,0}, {1,1}, {0,1}};
    struct PolyPoint points[4];
    for (int i = 0; i < 4; ++i)
    {
        points[i] = wall_mesh_point(corner[i], uv[i][0], uv[i][1]);
        const int light = shade < 0 ? corner[i]->shade_intensity : (corner[i]->shade_intensity * (3 * shade + 81920)) >> 17;
        points[i].S = perspective_mesh_shade(corner[i], light);
    }
    static const unsigned char faces[2][3] = {{0,1,2}, {2,3,0}};
    for (int i = 0; i < 2; ++i)
    {
        const unsigned char *face = faces[i];
        const struct EngineCoord *tri[] = {corner[face[0]], corner[face[1]], corner[face[2]]};
        const struct PolyPoint tex[] = {points[face[0]], points[face[1]], points[face[2]]};
        queue_perspective_mesh_triangle(tri, tex, material, max(tri[0]->z, max(tri[1]->z, tri[2]->z)) + depth_bias, depth_bias);
    }
}

static struct BucketKindPolygonStandard *queue_wall_triangle(struct PolyPoint a, struct PolyPoint b, struct PolyPoint c,
    long depth, struct WallTextureRegion region, unsigned short texture)
{
    const int bucket = clamp(depth / 16, 1, BUCKETS_COUNT - 1);
    struct BucketKindPolygonStandard *poly = (struct BucketKindPolygonStandard *)getpoly;
    getpoly += sizeof(*poly);
    poly->b.kind = QK_PolygonStandard;
    poly->b.next = buckets[bucket];
    buckets[bucket] = &poly->b;
    poly->block = texture;
    poly->wall_texture = region;
    poly->vertex_first = a;
    poly->vertex_second = b;
    poly->vertex_third = c;
    return poly;
}

static struct EngineCoord project_mesh_point(int x, int y, int z);

static struct EngineCoord recessed_floor_corner(const struct EngineCol *column, int x, int y, int level)
{
    if (level >= 0)
        return column->cors[level];
    struct EngineCoord point = project_mesh_point(x, y, level * COORD_PER_STL);
    point.shade_intensity = column->cors[0].shade_intensity;
    return point;
}

static void draw_recessed_floor_walls(struct EngineCol *const columns[4], int x, int y,
    int floor, int native_floor, unsigned short texture)
{
    static const signed char corner_x[4] = {0, 1, 1, 0};
    static const signed char corner_y[4] = {0, 0, 1, 1};
    // The Nexus Arena faces its pit with masonry, using bit 64 on its floor layer.
    const TbBool nexus_pit = arena_model && get_slabmap_for_subtile(x, y)->kind == SlbT_ARENA;
    // The Beast Den's burrow shaft is lined with dark root-bound earth.
    const TbBool den_shaft = den_model && get_slabmap_for_subtile(x, y)->kind == SlbT_BEAST_DEN;
    const struct WallTextureRegion stone = {
        .layer = nexus_pit ? WallTextureArenaFloor : den_shaft ? WallTextureBeastDenFloor
            : render_nexus_room_surfaces ? WallTextureArenaStands : WallTextureNone,
        .team_colour = nexus_pit || den_shaft ? 128 | 64 : 0,
    };
    for (int i = 0; i < WallFaceCount; ++i)
    {
        const int j = (i + 1) % WallFaceCount;
        const enum WallFaceDirection side = wall_top_edges[i];
        const struct Map *neighbor = get_map_block_at(x + wall_neighbor[side][0], y + wall_neighbor[side][1]);
        const int top = min(native_floor, get_map_floor_height(neighbor) / COORD_PER_STL);
        if (!map_block_revealed(neighbor, my_player_number) || top <= floor)
            continue;
        const int xi = subtile_coord(x + corner_x[i], 0), yi = subtile_coord(y + corner_y[i], 0);
        const int xj = subtile_coord(x + corner_x[j], 0), yj = subtile_coord(y + corner_y[j], 0);
        for (int band = floor; band < top; ++band)
        {
            struct EngineCoord face[4] = {
                recessed_floor_corner(columns[i], xi, yi, band + 1),
                recessed_floor_corner(columns[j], xj, yj, band + 1),
                recessed_floor_corner(columns[j], xj, yj, band),
                recessed_floor_corner(columns[i], xi, yi, band),
            };
            for (int c = 0; c < 4; ++c)
                face[c].shade_intensity = face[c].shade_intensity * 3 / 4;
            if (lens_mode != 0)
            {
                struct EngineCoord *corners[] = {&face[0], &face[1], &face[2], &face[3]};
                draw_perspective_quad(corners, texture, -1, stone, 0);
            }
            else
            {
                set_wall_texture(do_a_gpoly_gourad_tr(&face[0], &face[1], &face[2], texture, -1), stone);
                set_wall_texture(do_a_gpoly_gourad_bl(&face[2], &face[3], &face[0], texture, -1), stone);
            }
        }
    }
}

// Keep alternate machine cells as anvils. The floor and equipment must
// agree on which ones sit over a flue after sale or expansion.
static TbBool workshop_forge_at(int x, int y)
{
    return ((subtile_slab(x) + subtile_slab(y)) & 1) != 0;
}

// A single painter's bucket for an entire triangle can put a strip of
// floor in front of a low bed. Retain the terrain's exact shared screen
// edges and lighting, but project its depth like the furniture above it.
static TbBool draw_decor_floor(struct EngineCoord *const corners[4], int x, int y, int height,
    struct WallTextureRegion region)
{
    const TbBool decorated = (lair_decor && region.layer == WallTextureLairFloor)
        || (graveyard_model && region.layer == WallTextureCryptFloor)
        || (barracks_model && region.layer == WallTextureGarrisonFloor && (region.team_colour & 128))
        || (alchemy_model && region.layer == WallTextureAlchemyFloor && (region.team_colour & 128))
        || (arena_model && region.layer == WallTextureArenaFloor && (region.team_colour & 128))
        || (den_model && region.layer == WallTextureBeastDenFloor && (region.team_colour & 128))
        || (spirit_model && region.layer == WallTextureSpiritChamberFloor && (region.team_colour & 128))
        || (tavern_model && region.layer == WallTextureTavernFloor && (region.team_colour & 128))
        || (casino_model && region.layer == WallTextureCasino && (region.team_colour & 128))
        || (temple_model && region.layer == WallTextureSanctuaryFloor)
        || (scavenger_model && region.layer == WallTextureArchivesFloorEdge)
        || (workshop_model && region.layer == WallTextureFoundryFloor)
        || (chamber_model && region.layer == WallTextureTortureFloor)
        || (prison_model && region.layer == WallTexturePrisonFloor)
        || (training_model && region.layer == WallTextureBarracksFloor)
        || (library_model && region.layer == WallTextureArchivesFloor)
        || (nexus_hatchery && region.layer == WallTexturePenFloor);
    if (!decorated || poly_pool_end - getpoly < 2 * (ptrdiff_t)sizeof(struct BucketKindTexturedMeshTriangle))
        return false;
    static const unsigned char uv[4][2] = {{0,0},{1,0},{1,1},{0,1}};
    struct PolyPoint points[4];
    uint16_t depth[4];
    for (int i = 0; i < 4; ++i)
    {
        const int u = uv[i][0], v = uv[i][1];
        const struct EngineCoord projected = project_mesh_point(subtile_coord(x+u, 0),
            subtile_coord(y+v, 0), height * COORD_PER_STL);
        depth[i] = clamp(projected.z, 0, UINT16_MAX);
        points[i] = wall_mesh_point(corners[i], u, v);
    }
    for (int i = 0; i < 4; i += 2)
    {
        const int j = i+1, k = (i+2)&3;
        if ((corners[i]->clip_flags & corners[j]->clip_flags & corners[k]->clip_flags & 0x1f8)
            || !wall_mesh_front_facing(corners[i], corners[j], corners[k]))
            continue;
        const int bucket = clamp(max(depth[i], max(depth[j], depth[k])) / 16, 1, BUCKETS_COUNT-1);
        struct BucketKindTexturedMeshTriangle *tri = (struct BucketKindTexturedMeshTriangle *)getpoly;
        getpoly += sizeof(*tri);
        *tri = (struct BucketKindTexturedMeshTriangle){
            .b = {.kind = QK_TexturedMeshTriangle, .next = buckets[bucket]},
            .point = {points[i], points[j], points[k]},
            .depth = {depth[i], depth[j], depth[k]},
            // Allow for rounding at shared, integer screen coordinates.
            .material = region, .affine = true, .depth_bias = 4,
        };
        buckets[bucket] = &tri->b;
    }
    return true;
}

static void draw_terrain_top(struct EngineCol *back, struct EngineCol *front, int height,
    int stl_x, int stl_y, enum WallTextureLayer side_layer, unsigned short texture, const struct WallRim *rim,
    const unsigned short neighbors[WallFaceCount], unsigned char connector_corners, TbBool revealed)
{
    struct WallTextureRegion region = {0};
    // A legacy dirt or rock slab can contain a liquid floor at a shoreline
    // corner. Choose the floor material from the subtile's actual column.
    const enum WallTextureLayer liquid = height == 0 && revealed && (render_ground_surfaces || render_lava)
        ? column_liquid_floor(get_map_block_at(stl_x, stl_y), stl_x, stl_y) : WallTextureNone;
    const TbBool casino_floor = revealed && render_casino && height <= 1
        && get_slabmap_for_subtile(stl_x, stl_y)->kind == SlbT_CASINO;
    if (casino_floor)
        queue_casino_tile(stl_x, stl_y, height);
    const TbBool custom_liquid = (liquid == WallTextureWater && render_ground_surfaces)
        || (liquid == WallTextureLava && render_lava)
        || liquid == WallTextureBlood || liquid == WallTextureToxic;
    const TbBool bridge = custom_liquid && render_bridge_meshes
        && get_slabmap_for_subtile(stl_x, stl_y)->kind == SlbT_BRIDGE;
    const TbBool bridge_mesh = bridge && queue_bridge_slab(stl_x, stl_y, liquid);
    TbBool room_surface_drawn = casino_floor;
    const TbBool draw_liquid = custom_liquid && (!bridge || bridge_mesh);
    if (bridge && !bridge_mesh)
    {
        // The model can exceed the remaining triangle budget in a busy view.
        const struct Column *column = get_column_at(stl_x, stl_y);
        height = floor_height_table[column->solidmask];
        if (height > 0)
            texture = engine_remap_top_texture_blocks(stl_x, stl_y, get_cube_model_stats(column->cubes[height - 1])->texture_id[4]);
    }
    if (draw_liquid)
    {
        const unsigned char shore = liquid_shore_mask(stl_x, stl_y, liquid);
        region.layer = liquid;
        region.exposed_edges = shore & 15;
        region.connectors = shore >> 4;
    }
    else if (side_layer != WallTextureNone)
    {
        region.layer = side_layer == WallTextureObsidianWall ? WallTextureObsidianTop
            : side_layer == WallTextureStandardSide ? WallTextureStandardTop
            : side_layer == WallTexturePermafrostSide ? WallTexturePermafrostTop
            : side_layer == WallTextureBrimstoneSide ? WallTextureBrimstoneTop
            : side_layer + WallTextureEarthTop - WallTextureEarthSide;
        if (side_layer == WallTextureStandardSide || side_layer == WallTextureReinforcedSide)
        {
            if (side_layer == WallTextureStandardSide)
                region.connectors = connector_corners;
            region.team_colour = mesh_team_colour(slabmap_owner(get_slabmap_for_subtile(stl_x, stl_y)));
            for (int side = 0; side < WallFaceCount; ++side)
            {
                if ((neighbors[side] >> (height - 1)) == 0)
                    region.exposed_edges |= 1u << side;
            }
        }
    }
    else
    {
        const struct SlabMap *floor = get_slabmap_for_subtile(stl_x, stl_y);
        const struct RoomTerrainKit *kit = revealed && height <= 1 ? room_kit_for_floor(floor->kind) : NULL;
        if (kit != NULL && kit->floor_only && !bridge_over_water(stl_x, stl_y))
            kit = &room_terrain_kits[RoomKitBridgeStone];
        if (kit != NULL)
        {
            region.layer = nexus_treasury && kit->floor == SlbT_TREASURE
                ? WallTextureStandardFloorA : kit->floor_layer;
            region.exposed_edges = room_kit_floor_edges(stl_x, stl_y, floor);
            region.team_colour = mesh_team_colour(slabmap_owner(floor));
            if (graveyard_model && kit->floor == SlbT_GRAVEYARD)
            {
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
                const unsigned key = terrain_variant_key(sx,sy,109);
                region.team_colour |= 128 | ((key & 1) ? 64 : 0);
                if (layout->part == GraveyardTomb || layout->part == GraveyardStone)
                    region.team_colour |= 32;
                else if (layout->part == GraveyardVault || (key & 2))
                    region.team_colour |= 16;
                region.connectors = layout->part == GraveyardVault ? 3 : layout->part == GraveyardTomb ? 2 : 1;
            }
            if (barracks_model && kit->floor == SlbT_BARRACKS)
            {
                // The muster star marks the room centre. Every other slab on
                // the room boundary carries the parade boards and chevrons.
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const struct Room *room = room_get(floor->room_index);
                const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
                region.team_colour |= 128;
                if (room_exists(room) && sx == subtile_slab(room->central_stl_x) && sy == subtile_slab(room->central_stl_y))
                    region.team_colour |= 16;
                else if (region.exposed_edges != 0)
                    region.team_colour |= 32;
                region.connectors = layout->part == BarracksTable ? 3
                    : (layout->part == BarracksStandard || (layout->part == BarracksChest && !layout->walls)) ? 1 : 0;
            }
            if (alchemy_model && kit->floor == SlbT_ALCHEMY_AREA)
            {
                // Bit 16 sets the amber grate under the cauldron and on every
                // third inner slab. The shader adds the copper drain along exposed edges.
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const struct Room *room = room_get(floor->room_index);
                const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
                region.team_colour |= 128;
                if (room_exists(room) && region.exposed_edges == 0)
                {
                    const int dx = sx - subtile_slab(room->central_stl_x), dy = sy - subtile_slab(room->central_stl_y);
                    if (dx % 3 == 0 && dy % 3 == 0)
                        region.team_colour |= 16;
                }
                if (layout->part == AlchemyCauldron)
                    region.team_colour |= 16;
                region.connectors = layout->part == AlchemyCauldron ? 3 : 0;
            }
            if (guardpost_model && kit->floor == SlbT_GUARDPOST)
            {
                // Bit 64 selects the guard post sets on the shared Garrison layer.
                // Bit 16 sets the eye badge under each pennant.
                const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(stl_x),subtile_slab(stl_y));
                region.team_colour |= 128 | 64;
                if (layout->part == GuardPennant)
                    region.team_colour |= 16;
                region.connectors = layout->part == GuardPlatform ? 3 : 0;
            }
            if (temple_model && kit->floor == SlbT_TEMPLE)
            {
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const struct Room *room = room_get(floor->room_index);
                region.team_colour |= 128;
                if (room_exists(room) && room->creatures_list)
                    region.team_colour |= 64;
                if (subtile_has_sacrificial_on_top(stl_x,stl_y))
                {
                    // Join adjacent pools. Match the drop test even on custom maps.
                    region.team_colour |= 16;
                    if (room_exists(room) && sx == subtile_slab(room->central_stl_x)
                        && sy == subtile_slab(room->central_stl_y))
                        region.team_colour |= 32;
                    for (int i=0; i<WallFaceCount; ++i)
                    {
                        const int nx = slab_subtile_center(sx+wall_neighbor[i][0]);
                        const int ny = slab_subtile_center(sy+wall_neighbor[i][1]);
                        if ((region.exposed_edges & (1u<<i)) || !subtile_has_sacrificial_on_top(nx,ny))
                            region.connectors |= 1u << i;
                    }
                }
                else
                {
                    const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
                    if (layout->part == TempleStatue || layout->part == TempleAltar)
                        region.team_colour |= 32;
                    if (layout->part == TempleAltar)
                        region.connectors = 10+layout->side;
                    else if (layout->part >= TempleStatue && layout->part <= TempleCenser)
                        region.connectors = 5+layout->x/COORD_PER_STL+3*(layout->y/COORD_PER_STL);
                }
            }
            if (kit->floor == SlbT_SCAVENGER)
            {
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
                const struct Room *room = room_get(floor->room_index);
                region.team_colour |= 128;
                if (layout->part == ScavengerSpiral)
                    region.team_colour |= 32;
                else if (layout->part == ScavengerInlay)
                    region.team_colour |= 16;
                else if (layout->solid & 0x010)
                {
                    region.team_colour |= 16;
                    region.connectors = (layout->solid & 0x028) ? 2 : 1;
                }
                if (room_exists(room) && room->creatures_list)
                    region.team_colour |= 64;
            }
            if (workshop_model && kit->floor == SlbT_WORKSHOP)
            {
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const int x = slab_subtile_center(sx), y = slab_subtile_center(sy);
                const struct RoomDecorLayout *layout = room_decor_layout_at(sx, sy);
                const unsigned int variant = terrain_variant_key(x,y,83);
                region.team_colour |= 128 | ((variant & 3u) << 5);
                const TbBool machine = thing_exists(find_base_thing_on_mapwho(TCls_Object, ObjMdl_WorkshopMachine, x,y));
                if ((layout->walls && layout->part == WorkshopFirebox && (sx+sy)%2 == 0)
                    || (machine && workshop_forge_at(x,y)))
                    region.team_colour |= 16;
                if (machine || thing_exists(find_base_thing_on_mapwho(TCls_Object, ObjMdl_Anvil,x,y)))
                    region.connectors = 1;
            }
            if (chamber_model && kit->floor == SlbT_TORTURE)
            {
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const struct RoomDecorLayout *layout = room_decor_layout_at(sx, sy);
                const struct Thing *station = find_base_thing_on_mapwho(TCls_Object, ObjMdl_Torturer,
                    slab_subtile_center(sx), slab_subtile_center(sy));
                region.team_colour |= 128 | ((terrain_variant_key(stl_x, stl_y, 104) & 3u) << 5);
                if (thing_exists(station))
                    region.team_colour |= 16;
                else if (layout->part == ChamberCoals)
                    region.connectors = 1 + (layout->x/COORD_PER_STL+1) + 3*(layout->y/COORD_PER_STL+1);
            }
            if (prison_model && kit->floor == SlbT_PRISON)
            {
                const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(stl_x), subtile_slab(stl_y));
                region.connectors = layout->bars;
                // Use the two mirror bits to orient the contact shadow in furnished corners.
                region.team_colour |= 128;
                if (layout->part == PrisonHatch)
                    region.team_colour |= 16;
                else if (layout->part == PrisonPallet || layout->part == PrisonPail)
                    region.team_colour |= 64 | (layout->x > 0 ? 32 : 0) | (layout->y > 0 ? 16 : 0);
                else
                {
                    static const unsigned char mirrors[] = {0, 32, 48};
                    region.team_colour |= mirrors[terrain_variant_key(stl_x, stl_y, 97) % 3u];
                }
            }
            if (training_model && kit->floor == SlbT_TRAINING)
            {
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const TbBool post = thing_exists(find_base_thing_on_mapwho(TCls_Object, ObjMdl_TrainingPost,
                    slab_subtile_center(sx), slab_subtile_center(sy)));
                // Mirror a whole slab at a time. Chalk belongs to the post, even after a room edit.
                region.team_colour |= 128 | (post ? 16 : 0) | ((terrain_variant_key(stl_x, stl_y, 83) & 3u) << 5);
            }
            if (library_model && kit->floor == SlbT_LIBRARY)
            {
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const struct Room *room = subtile_room_get(stl_x, stl_y);
                const struct RoomDecorLayout *layout = room_decor_layout_at(sx, sy);
                // Bit 7 selects Library materials. The other high bits locate
                // the mosaic or the contact shadows beneath the study furniture.
                region.team_colour |= 128;
                if (layout->part == LibraryDesk)
                    region.team_colour |= layout->side ? 96 : 64;
                else if (layout->part == LibraryGlobe)
                    region.team_colour |= 32;
                else if (thing_exists(find_base_thing_on_mapwho(TCls_Object, ObjMdl_ArchivesClutter,
                    slab_subtile_center(sx), slab_subtile_center(sy))))
                    region.team_colour |= 48;
                else if (room_exists(room) && subtile_slab(room->central_stl_x) == sx
                    && subtile_slab(room->central_stl_y) == sy)
                    region.team_colour |= 16;
            }
            if (lair_decor && kit->floor == SlbT_LAIR)
            {
                const int sx = subtile_slab(stl_x), sy = subtile_slab(stl_y);
                const unsigned int key = terrain_variant_key(stl_x, stl_y, 81);
                const TbBool rug = (!region.exposed_edges && (sx+sy) % 2 == 1)
                    || region.exposed_edges == 15;
                region.team_colour |= (rug ? 16 : 0) | ((key & 3u) << 5);
            }
            if (nexus_hatchery && kit->floor == SlbT_GARDEN)
            {
                // Mirror or transpose whole slabs, keeping all nine subtiles in sync.
                const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(stl_x), subtile_slab(stl_y));
                if (layout->part == RoostCoop)
                    region.team_colour |= 128 | (layout->x < 0 ? 16 : 0) | (layout->y < 0 ? 32 : 0);
                else
                    region.team_colour |= (terrain_variant_key(stl_x, stl_y, 71) & 7u) << 4;
            }
            if (nexus_treasury && kit->floor == SlbT_TREASURE)
                room_surface_drawn = queue_vault_pavement(kit, stl_x, stl_y, height, region.exposed_edges);
            else if (render_nexus_room_surfaces && kit->extra_theme > ExtraRoomThemes
                && !(arena_model && kit->floor == SlbT_ARENA) && !(den_model && kit->floor == SlbT_BEAST_DEN)
                && !(spirit_model && kit->floor == SlbT_SPIRIT_CHAMBER)
                && !(tavern_model && kit->floor == SlbT_TAVERN))
                room_surface_drawn = queue_nexus_room_surface(kit->extra_theme - 1, stl_x, stl_y, region.exposed_edges);
            queue_room_kit_details(kit, stl_x, stl_y, height, region.exposed_edges);
            if (arena_model && kit->floor == SlbT_ARENA)
                arena_floor_region(&region, floor, stl_x, stl_y);
            if (den_model && kit->floor == SlbT_BEAST_DEN)
                den_floor_region(&region, stl_x, stl_y);
            if (spirit_model && kit->floor == SlbT_SPIRIT_CHAMBER)
                spirit_floor_region(&region, floor, stl_x, stl_y);
            if (tavern_model && kit->floor == SlbT_TAVERN)
                tavern_floor_region(&region, floor, stl_x, stl_y);
            if (casino_model && kit->floor == SlbT_CASINO)
                casino_floor_region(&region, floor, stl_x, stl_y);
        }
        else if ((region.layer = standard_floor_texture(stl_x, stl_y, revealed)) != WallTextureNone)
        {
            region.team_colour = mesh_team_colour(slabmap_owner(floor));
            if (corridor_floor_atlas && floor->kind == SlbT_CLAIMED)
                corridor_floor_region(&region, stl_x, stl_y);
            else if (corridor_floor_atlas)
                region.layer = WallTextureStandardFloorA;
        }
        else if (render_ground_surfaces && revealed)
        {
            const SlabKind kind = get_slabmap_for_subtile(stl_x, stl_y)->kind;
            if (kind == SlbT_PATH)
                region.layer = (terrain_variant_key(stl_x, stl_y, WallFaceCount + 2) & 1u)
                    ? WallTextureDirtPathB : WallTextureDirtPathA;
        }
    }
    if (region.layer != WallTextureNone)
    {
        const int period = draw_liquid ? WATER_TEXTURE_PERIOD : STL_PER_SLB;
        region.column = stl_x % period;
        region.row = stl_y % period;
    }
    struct EngineCol *columns[4] = {&back[0], &back[1], &front[1], &front[0]};
    struct EngineCoord *corners[4] = {
        &columns[0]->cors[height], &columns[1]->cors[height], &columns[2]->cors[height], &columns[3]->cors[height],
    };
    struct EngineCoord recessed[4];
    const struct Map *map = get_map_block_at(stl_x, stl_y);
    if (revealed && map->floor_recess != 0)
    {
        const int floor = get_map_floor_height(map) / COORD_PER_STL;
        static const signed char corner_x[4] = {0, 1, 1, 0};
        static const signed char corner_y[4] = {0, 0, 1, 1};
        for (int i = 0; i < 4; ++i)
        {
            recessed[i] = recessed_floor_corner(columns[i], subtile_coord(stl_x + corner_x[i], 0),
                subtile_coord(stl_y + corner_y[i], 0), floor);
            corners[i] = &recessed[i];
        }
        draw_recessed_floor_walls(columns, stl_x, stl_y, floor, height, texture);
    }
    const SlabKind slab_kind = get_slabmap_for_subtile(stl_x, stl_y)->kind;
    if (height > 0 && side_layer != WallTextureNone && render_gold_deposits
        && (slab_kind == SlbT_GOLD || slab_kind == SlbT_GOLD_WALL))
        draw_gold_deposit(corners, stl_x, stl_y, 0, WallFaceCount);
    else if (height > 0 && side_layer == WallTextureObsidianWall)
        draw_obsidian_cap(corners, stl_x, stl_y);
    if (rim->edges == 0)
    {
        // The shader flows in map space. Legacy UV scroll is for indexed tiles
        // and would also move the new shoreline mask away from the bank.
        const struct Coord2d scroll = texture_scroll;
        if (draw_liquid)
            texture_scroll = (struct Coord2d){0};
        const int underlay_bias = room_surface_drawn ? COORD_PER_STL : 0;
        if (lens_mode != 0)
            draw_perspective_quad(corners, texture, -1, region, underlay_bias);
        else
        {
            if (room_surface_drawn)
            {
                // Close any small openings in the authored surface with a backing
                // that cannot compete with the mesh at the same depth.
                struct EngineCoord underlay[4] = {*corners[0], *corners[1], *corners[2], *corners[3]};
                for (int i = 0; i < 4; ++i)
                    underlay[i].z = min(underlay[i].z + underlay_bias, Z_DRAW_DISTANCE_MAX - 1);
                set_wall_texture(do_a_gpoly_gourad_tr(&underlay[0], &underlay[1], &underlay[2], texture, -1), region);
                set_wall_texture(do_a_gpoly_gourad_bl(&underlay[2], &underlay[3], &underlay[0], texture, -1), region);
            }
            else if (!draw_decor_floor(corners, stl_x, stl_y, height, region))
            {
                set_wall_texture(do_a_gpoly_gourad_tr(corners[0], corners[1], corners[2], texture, -1), region);
                set_wall_texture(do_a_gpoly_gourad_bl(corners[2], corners[3], corners[0], texture, -1), region);
            }
        }
        texture_scroll = scroll;
        return;
    }
    static const float uv[4][2] = {{0, 0}, {1, 0}, {1, 1}, {0, 1}};
    const struct EngineCoord *boundary[8];
    struct PolyPoint points[8];
    long depth[8];
    // Subdivide each original triangle on its diagonal so its draw order
    // against sprites and other terrain stays the same.
    const struct EngineCoord center = {
        .view_width = (corners[0]->view_width + corners[2]->view_width) / 2,
        .view_height = (corners[0]->view_height + corners[2]->view_height) / 2,
        .shade_intensity = (corners[0]->shade_intensity + corners[2]->shade_intensity) / 2,
    };
    const long diagonal_depth = max(corners[0]->z, corners[2]->z);
    int count = 0;
    for (int i = 0; i < WallFaceCount; ++i)
    {
        const int j = (i + 1) % WallFaceCount;
        const struct EngineCoord *corner = corners[i];
        const long triangle_depth = max(diagonal_depth, corners[i < 2 ? 1 : 3]->z);
        boundary[count] = corner;
        depth[count] = triangle_depth;
        points[count++] = wall_mesh_point(corner, uv[i][0], uv[i][1]);
        const enum WallFaceDirection edge = wall_top_edges[i];
        if (rim->edges & (1u << edge))
        {
            const struct EngineCoord *midpoint = &rim->vertex[edge].position;
            boundary[count] = midpoint;
            depth[count] = triangle_depth;
            points[count++] = wall_mesh_point(midpoint, (uv[i][0] + uv[j][0]) * .5f, (uv[i][1] + uv[j][1]) * .5f);
        }
    }
    const struct PolyPoint middle = wall_mesh_point(&center, .5f, .5f);
    for (int i = 0; i < count; ++i)
    {
        const int j = (i + 1) % count;
        if (wall_mesh_front_facing(boundary[i], boundary[j], &center))
            queue_wall_triangle(points[i], points[j], middle, depth[i], region, texture);
    }
}

static void draw_room_floor_underlay(const struct EngineCol *back, const struct EngineCol *front, int x, int y,
    const struct RenderedRoomMesh *room)
{
    // Only the portal's outside edge needs an underlay; its central pit
    // extends below the surrounding floor.
    if (room->kind == RoK_ENTRANCE && x > room->x0 && x < room->x1 - 1 && y > room->y0 && y < room->y1 - 1)
        return;
    struct EngineCoord corners[4] = {back[0].cors[1], back[1].cors[1], front[1].cors[1], front[0].cors[1]};
    const struct WallTextureRegion region = {
        .layer = !corridor_floor_atlas && (terrain_variant_key(x, y, WallFaceCount + 1) & 1u)
            ? WallTextureStandardFloorB : WallTextureStandardFloorA,
        .column = x % STL_PER_SLB, .row = y % STL_PER_SLB,
    };
    const unsigned short texture = engine_remap_texture_blocks(x, y, 0);
    if (lens_mode != 0)
    {
        struct EngineCoord *quad[] = {&corners[0], &corners[1], &corners[2], &corners[3]};
        draw_perspective_quad(quad, texture, -1, region, COORD_PER_STL / 2);
        return;
    }
    // Keep the terrain's shared screen vertices and put the underlay behind
    // the imported floor in the isometric view's depth buckets.
    for (int i = 0; i < 4; ++i)
        corners[i].z = min(corners[i].z + 64, Z_DRAW_DISTANCE_MAX - 1);
    set_wall_texture(do_a_gpoly_gourad_tr(&corners[0], &corners[1], &corners[2], texture, -1), region);
    set_wall_texture(do_a_gpoly_gourad_bl(&corners[2], &corners[3], &corners[0], texture, -1), region);
}

static void draw_wall_mesh(const struct EngineCoord *const corners[4], const unsigned char relief[4],
    enum WallFaceDirection side, struct WallTextureRegion region, unsigned short texture, int shade,
    const struct WallRimVertex *rim)
{
    static TbBool logged;
    static const float coords[9][2] = {
        {0, 0}, {1, 0}, {1, 1}, {0, 1},
        {.25f, 1.f/3}, {.75f, 1.f/3}, {.75f, 2.f/3}, {.25f, 2.f/3},
        {.5f, 0},
    };
    // The last triangle and vertex split the top edge when the cap uses the
    // same displaced midpoint. All other edges keep the original endpoints.
    static const unsigned char triangles[WallMeshTriangleCount + 1][3] = {
        {0, 1, 5}, {0, 5, 4}, {1, 2, 6}, {1, 6, 5},
        {2, 3, 7}, {2, 7, 6}, {3, 0, 4}, {3, 4, 7},
        {4, 5, 6}, {4, 6, 7}, {8, 1, 5},
    };
    if (lens_mode != 0)
    {
        struct EngineCoord points[8];
        struct PolyPoint uv[8];
        for (int i = 0; i < 8; ++i)
        {
            if (i < 4)
                points[i] = *corners[i];
            else
            {
                const int outward = (int)relief[i - 4] - WallMeshDepthBias;
                points[i] = perspective_surface_point(corners, coords[i][0], coords[i][1],
                    outward * wall_neighbor[side][0], 0, -outward * wall_neighbor[side][1]);
            }
            uv[i] = wall_mesh_point(&points[i], coords[i][0], coords[i][1]);
            const int light = (points[i].shade_intensity * (3 * shade + 81920)) >> 17;
            uv[i].S = perspective_mesh_shade(&points[i], light);
        }
        for (int i = 0; i < WallMeshTriangleCount; ++i)
        {
            const unsigned char *face = triangles[i];
            const struct EngineCoord *tri[] = {&points[face[0]], &points[face[1]], &points[face[2]]};
            const struct PolyPoint tex[] = {uv[face[0]], uv[face[1]], uv[face[2]]};
            queue_perspective_mesh_triangle(tri, tex, region, max(tri[0]->z, max(tri[1]->z, tri[2]->z)), 0);
        }
        return;
    }
    if (!logged)
    {
        SYNCLOG("Drawing imported wall faces and shared cap rims");
        logged = true;
    }
    float dx, dy, dz;
    wall_projection(side, 1, 0, &dx, &dy, &dz);
    struct PolyPoint points[9];
    long view_depth[9];
    int offset[9] = {0};
    float vertical[9] = {0, 0, 1, 1, 1.f/3, 1.f/3, 2.f/3, 2.f/3, 0};

    for (int i = 0; i < 4; i++)
    {
        points[i] = wall_mesh_point(corners[i], coords[i][0], coords[i][1]);
        view_depth[i] = corners[i]->z;
    }
    for (int i = 4; i < 8; i++)
    {
        const float u = coords[i][0];
        const float v = coords[i][1];
        const float weights[4] = {(1-u)*(1-v), u*(1-v), u*v, (1-u)*v};
        offset[i] = (int)relief[i - 4] - WallMeshDepthBias;
        float x = offset[i] * dx;
        float y = offset[i] * dy;
        float depth = offset[i] * dz;
        float light = 0;
        for (int j = 0; j < 4; j++)
        {
            x += weights[j] * corners[j]->view_width;
            y += weights[j] * corners[j]->view_height;
            depth += weights[j] * corners[j]->z;
            light += weights[j] * corners[j]->shade_intensity;
        }
        const struct EngineCoord point = {
            .view_width = lroundf(x), .view_height = lroundf(y), .shade_intensity = lroundf(light),
        };
        points[i] = wall_mesh_point(&point, u, v);
        view_depth[i] = lroundf(depth);
    }
    if (rim != NULL)
    {
        points[8] = wall_mesh_point(&rim->position, coords[8][0], coords[8][1]);
        view_depth[8] = rim->position.z;
        offset[8] = -rim->inset;
        vertical[8] = rim->drop / (float)COORD_PER_STL;
    }
    const float base_shade = (shade + 0x4000) / 32768.f;
    for (int i = 0; i < WallMeshTriangleCount + (rim != NULL); i++)
    {
        const int a = triangles[i][0], b = i == 0 && rim != NULL ? 8 : triangles[i][1], c = triangles[i][2];
        if (rim != NULL
            && (points[b].X - points[a].X) * (points[c].Y - points[a].Y)
                - (points[b].Y - points[a].Y) * (points[c].X - points[a].X) <= 0)
            continue;
        const long depth = i == 0 || i == WallMeshTriangleCount
            ? max(view_depth[0], max(view_depth[1], view_depth[5]))
            : max(view_depth[a], max(view_depth[b], view_depth[c]));
        struct BucketKindPolygonStandard *poly = queue_wall_triangle(points[a], points[b], points[c], depth, region, texture);

        // Light the facets from above using their actual displacement gradient.
        const float ax = coords[b][0] - coords[a][0], ay = vertical[b] - vertical[a];
        const float bx = coords[c][0] - coords[a][0], by = vertical[c] - vertical[a];
        const float az = (offset[b] - offset[a]) / (float)COORD_PER_STL;
        const float bz = (offset[c] - offset[a]) / (float)COORD_PER_STL;
        const float normal_x = ay*bz - az*by;
        const float normal_y = az*bx - ax*bz;
        const float normal_z = ax*by - ay*bx;
        const float diffuse = (0.30f * normal_x - 0.54f * normal_y + 0.78f * normal_z)
            / sqrtf(normal_x*normal_x + normal_y*normal_y + normal_z*normal_z);
        const float light = base_shade * (0.73f + 0.35f * max(0.f, diffuse));
        poly->vertex_first.S = min(lroundf((points[a].S >> 8) * light), 16128) << 8;
        poly->vertex_second.S = min(lroundf((points[b].S >> 8) * light), 16128) << 8;
        poly->vertex_third.S = min(lroundf((points[c].S >> 8) * light), 16128) << 8;
    }
}

static void draw_wall_face(enum WallTextureLayer layer, struct EngineCol *first, struct EngineCol *second,
    int height, int stl_x, int stl_y, enum WallFaceDirection side, unsigned short texture, int shade,
    const struct WallRim *rim, int top_height, unsigned char connector_corners)
{
    struct EngineCoord *corners[4] = {
        &first->cors[height + 1], &second->cors[height + 1], &second->cors[height], &first->cors[height],
    };
    const int segment = wall_face_segment(side, stl_x, stl_y);
    const TbBool obsidian = layer == WallTextureObsidianWall;
    if (obsidian)
        layer = WallTextureRockSide;
    const int texture_band = (height - 1 + WALL_TEXTURE_HEIGHT_BANDS) % WALL_TEXTURE_HEIGHT_BANDS;
    const SlabKind slab_kind = get_slabmap_for_subtile(stl_x, stl_y)->kind;
    if (layer != WallTextureNone && render_gold_deposits && height >= 1 && height <= WallMeshBands
        && (slab_kind == SlbT_GOLD || slab_kind == SlbT_GOLD_WALL))
        draw_gold_deposit(corners, stl_x, stl_y, WallMeshBands - height, side);
    unsigned char connectors = 0;
    unsigned char team_colour = 0;
    const struct RoomTerrainKit *kit = render_treasury || render_lair_and_pen || render_work_rooms || render_extra_rooms || render_nexus_rooms
        ? room_kit_wall_face(stl_x, stl_y, side) : NULL;
    // Watch wall panels stand only 18 units in front of the face, so the
    // masonry behind a guard post is drawn flat, without relief or connectors.
    const TbBool flat_backing = kit != NULL && ((guardpost_model && kit->floor == SlbT_GUARDPOST)
        || (alchemy_model && kit->floor == SlbT_ALCHEMY_AREA)
        || (arena_model && kit->floor == SlbT_ARENA)
        || (den_model && kit->floor == SlbT_BEAST_DEN)
        || (spirit_model && kit->floor == SlbT_SPIRIT_CHAMBER)
        || (tavern_model && kit->floor == SlbT_TAVERN)
        || (casino_model && kit->floor == SlbT_CASINO));
    // Freestanding panels use the corridor masonry as backing.
    if (kit != NULL && ((nexus_treasury && kit->floor == SlbT_TREASURE)
        || (nexus_hatchery && kit->floor == SlbT_GARDEN)
        || (graveyard_model && kit->floor == SlbT_GRAVEYARD)
        || (barracks_model && kit->floor == SlbT_BARRACKS)
        || (guardpost_model && kit->floor == SlbT_GUARDPOST)
        || (alchemy_model && kit->floor == SlbT_ALCHEMY_AREA)
        || (arena_model && kit->floor == SlbT_ARENA)
        || (den_model && kit->floor == SlbT_BEAST_DEN)
        || (spirit_model && kit->floor == SlbT_SPIRIT_CHAMBER)
        || (tavern_model && kit->floor == SlbT_TAVERN)
        || (casino_model && kit->floor == SlbT_CASINO)
        || (temple_model && kit->floor == SlbT_TEMPLE)
        || (kit->floor == SlbT_SCAVENGER)
        || (workshop_model && kit->floor == SlbT_WORKSHOP)
        || (chamber_model && kit->floor == SlbT_TORTURE)
        || (prison_model && kit->floor == SlbT_PRISON)
        || (training_model && kit->floor == SlbT_TRAINING)
        || (library_model && kit->floor == SlbT_LIBRARY)
        || (lair_decor && kit->floor == SlbT_LAIR)))
        kit = NULL;
    const unsigned int variant = kit == NULL ? 0 : terrain_variant_key(stl_x, stl_y, side + 23) % kit->wall_variants;
    const TbBool work_room = kit != NULL && kit->profiles == NULL;
    if (kit != NULL && !work_room)
        layer = kit->wall_layer + variant;
    if (kit != NULL || layer == WallTextureStandardSide || layer == WallTextureReinforcedSide)
        team_colour = mesh_team_colour(slabmap_owner(get_slabmap_for_subtile(stl_x, stl_y)));
    if (layer == WallTextureStandardSide && standard_wall_variants_loaded && !flat_backing)
    {
        const unsigned char *ends = wall_face_ends[side];
        connectors = ((connector_corners >> ends[0]) & 1) | (((connector_corners >> ends[1]) & 1) << 1);
        layer = standard_wall_variant(stl_x, stl_y, side);
    }
    enum WallTextureLayer facing = layer;
    if ((render_ground_surfaces || render_lair_and_pen || render_nexus_rooms || arena_model) && layer == WallTextureNone && height == 0
        && map_block_revealed(get_map_block_at(stl_x, stl_y), my_player_number))
    {
        const SlabKind kind = get_slabmap_for_subtile(stl_x, stl_y)->kind;
        if (render_ground_surfaces && kind == SlbT_PATH)
            facing = WallTextureEarthSide;
        else if (render_lair_and_pen && kind == SlbT_GARDEN)
            facing = WallTexturePenFloorEdge;
        else if (arena_model && kind == SlbT_ARENA)
        {
            // The rim's face above the pit continues the pit masonry.
            facing = WallTextureArenaFloor;
            team_colour = 128 | 64;
        }
        else if (render_nexus_rooms && kind == SlbT_ARENA)
            facing = WallTextureReinforcedSide;
        else if (render_ground_surfaces && kind == SlbT_CLAIMED && (render_blood || render_toxic))
        {
            const int x = stl_x + wall_neighbor[side][0], y = stl_y + wall_neighbor[side][1];
            const struct Map *neighbor = get_map_block_at(x, y);
            const enum WallTextureLayer liquid = column_liquid_floor(neighbor, x, y);
            if (map_block_revealed(neighbor, my_player_number) && (liquid == WallTextureBlood || liquid == WallTextureToxic))
                facing = WallTextureReinforcedSide;
        }
    }
    int texture_row = WALL_TEXTURE_HEIGHT_BANDS - 1 - texture_band;
    if (facing == WallTextureRockSide && !obsidian)
    {
        // The rock sheet holds two complete faces stacked vertically.
        const int variant = terrain_variant_key(stl_x, stl_y, side + 47) & 1u;
        const int band = clamp(height - 1, 0, WALL_TEXTURE_HEIGHT_BANDS - 1);
        texture_row = variant * WALL_TEXTURE_HEIGHT_BANDS + WALL_TEXTURE_HEIGHT_BANDS - 1 - band;
    }
    const struct WallTextureRegion region = {
        .layer = facing, .column = segment, .row = texture_row,
        .connectors = connectors, .team_colour = team_colour,
    };
    if (flat_backing)
    {
        if (lens_mode != 0)
            draw_perspective_quad(corners, texture, shade, region, 0);
        else
        {
            set_wall_texture(do_a_gpoly_gourad_tr(corners[0], corners[1], corners[2], texture, shade), region);
            set_wall_texture(do_a_gpoly_gourad_bl(corners[2], corners[3], corners[0], texture, shade), region);
        }
        return;
    }
    if ((render_authored_walls || work_room || obsidian) && height >= 1 && height <= WallMeshBands
        && draw_authored_wall_panel(corners, region, texture, shade, side, height, kit, variant, obsidian))
    {
        if (!work_room && height + 1 == top_height && connectors != 0)
        {
            for (int i = 0; i < 2; ++i)
            {
                const unsigned int corner = wall_face_ends[side][i];
                if (connectors & (1u << i))
                    draw_authored_wall_connector(stl_x + (corner & 1), stl_y + (corner >> 1), top_height);
            }
        }
        return;
    }
    const ptrdiff_t mesh_budget = WallMeshTriangleCount * (lens_mode != 0
        ? 2 * (ptrdiff_t)sizeof(struct BucketKindTexturedMeshTriangle) : (ptrdiff_t)sizeof(struct BucketKindPolygonStandard));
    if ((!render_wall_meshes && kit == NULL) || layer == WallTextureNone || poly_pool_end - getpoly < mesh_budget
        || (lens_mode != 0 && !WorldViewRenderer_HasTerrainMaterial(layer)))
    {
        if (lens_mode != 0)
            draw_perspective_quad(corners, texture, shade, region, 0);
        else
        {
            set_wall_texture(do_a_gpoly_gourad_tr(corners[0], corners[1], corners[2], texture, shade), region);
            set_wall_texture(do_a_gpoly_gourad_bl(corners[2], corners[3], corners[0], texture, shade), region);
        }
        return;
    }
    const struct WallRimVertex *edge = height + 1 == top_height && (rim->edges & (1u << side)) ? &rim->vertex[side] : NULL;
    if (lens_mode == 0 && edge == NULL
        && (corners[0]->clip_flags & corners[1]->clip_flags & corners[2]->clip_flags & corners[3]->clip_flags & 0x1F8) != 0)
        return;
    if (lens_mode == 0 && edge == NULL && !wall_mesh_front_facing(corners[0], corners[1], corners[2])
        && !wall_mesh_front_facing(corners[2], corners[3], corners[0]))
        return;
    const struct EngineCoord *mesh_corners[4] = {corners[0], corners[1], corners[2], corners[3]};
    const unsigned char *relief = wall_face_relief(layer, height, segment);
    unsigned char joined[WallMeshInnerVertices];
    if (connectors != 0)
    {
        memcpy(joined, relief, sizeof(joined));
        const int band = clamp(height - 1, 0, WallMeshBands - 1);
        const struct WallMeshProfile *connector = &wall_mesh_profiles[StandardConnectorProfile];
        const int standoff = WallMeshDepthBias + 16;
        for (int end = 0; end < 2; ++end)
        {
            if ((connectors & (1u << end)) == 0)
                continue;
            // Each face uses half the connector and keeps the shared grid
            // endpoints exact. Use the profile on the adjacent inner vertices.
            const unsigned char *depth = connector->depth[band][end == 0 ? STL_PER_SLB - 1 : 0];
            joined[end] = max(joined[end], standoff + (depth[0] + depth[1] - 2 * WallMeshDepthBias) / 4);
            joined[3 - end] = max(joined[3 - end], standoff + (depth[2] + depth[3] - 2 * WallMeshDepthBias) / 4);
        }
        relief = joined;
    }
    draw_wall_mesh(mesh_corners, relief, side, region, texture, shade, edge);
}

static void draw_abyss(const struct Column *colmn, const struct Map *mapblk, struct EngineCol *bec, struct EngineCol *fec, MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    colmn = get_abyss_wall_column(colmn, mapblk, stl_x, stl_y);
    if (cube_is_abyss(game.top_cube[colmn->floor_texture])) {
        return;
    }
    int32_t side;
    int32_t depth;
    int32_t top;
    int32_t cube = get_column_top_cube(colmn);
    struct EngineCol *edges[] = {&fec[1], &fec[0], &bec[0], &bec[1], &fec[1]};
    const int32_t shades[] = {normal_shade_front, normal_shade_left, normal_shade_back, normal_shade_right};
    for (side = 0; side < 4; side++) {
        MapSubtlCoord adjacent_x = stl_x + x_step1[side];
        MapSubtlCoord adjacent_y = stl_y + y_step1[side];
        struct Map *adjacent_map = get_map_block_at(adjacent_x, adjacent_y);
        if (!map_block_revealed(adjacent_map, my_player_number) || !map_block_has_rendered_abyss(adjacent_map, adjacent_x, adjacent_y)) {
            continue;
        }
        unsigned short textr_idx = engine_remap_abyss_wall_texture_blocks(stl_x, stl_y, cube, (side + 2) & 3);
        for (depth = COLUMN_STACK_HEIGHT + 2, top = COLUMN_STACK_HEIGHT + 1; depth <= COLUMN_STACK_HEIGHT + ABYSS_WALL_RENDER_HEIGHT + 2; top = depth++) {
            if (lens_mode != 0) {
                do_a_trig_gourad_tr(&edges[side + 1]->cors[top], &edges[side]->cors[top], &edges[side]->cors[depth], textr_idx, shades[side]);
                do_a_trig_gourad_bl(&edges[side]->cors[depth], &edges[side + 1]->cors[depth], &edges[side + 1]->cors[top], textr_idx, shades[side]);
            } else {
                do_a_gpoly_gourad_tr(&edges[side + 1]->cors[top], &edges[side]->cors[top], &edges[side]->cors[depth], textr_idx, shades[side]);
                do_a_gpoly_gourad_bl(&edges[side]->cors[depth], &edges[side + 1]->cors[depth], &edges[side + 1]->cors[top], textr_idx, shades[side]);
            }
        }
    }
}

enum { CeilingVariants = 3 };
static unsigned char ceiling_profiles[CeilingVariants][STL_PER_SLB][STL_PER_SLB];
static TbBool render_ceiling_mesh;

static TbBool load_ceiling_profiles(void)
{
    static TbBool checked, ready;
    if (!checked)
    {
        checked = true;
        unsigned char data[8 + sizeof(ceiling_profiles)];
        const char *path = prepare_file_path(FGrp_FxData, "ceilings.dat");
        const long length = LbFileLoadAtMax(path, data, sizeof(data));
        if (length == sizeof(data) && memcmp(data, "KNWROOF1", 8) == 0)
        {
            ready = true;
            for (size_t i = 8; i < sizeof(data); ++i)
                if (data[i] > 96)
                    ready = false;
            if (ready)
            {
                memcpy(ceiling_profiles, data + 8, sizeof(ceiling_profiles));
                SYNCLOG("Loaded three WFTO Natural Ceiling profiles");
            }
        }
    }
    return ready;
}

void prepare_dungeon_visual_assets(void)
{
    // Decode and queue the terrain array before the opening camera starts.
    if (RendererGetActiveType() == RENDERER_OPENGL)
        WorldViewRenderer_HasTerrainMaterial(WallTextureEarthSide);
}

static void draw_perspective_ceiling(struct EngineCoord *const corners[4], int x, int y,
    unsigned short texture, TbBool revealed)
{
    const struct WallTextureRegion rock = {
        .layer = render_ceiling_mesh && revealed ? WallTextureCeilingRock : WallTextureNone,
        .column = x % STL_PER_SLB, .row = y % STL_PER_SLB,
    };
    if (rock.layer == WallTextureNone
        || poly_pool_end - getpoly < 8 * (ptrdiff_t)sizeof(struct BucketKindTexturedMeshTriangle))
    {
        draw_perspective_quad(corners, texture, -1, rock, 0);
        return;
    }

    const unsigned int variant = terrain_variant_key(x, y, 53) % CeilingVariants;
    const struct EngineCoord *boundary[4] = {corners[0], corners[1], corners[2], corners[3]};
    const struct EngineCoord center = perspective_surface_point(boundary, .5f, .5f, 0,
        -ceiling_profiles[variant][rock.row][rock.column], 0);
    static const float uv[4][2] = {{0,0}, {1,0}, {1,1}, {0,1}};
    struct PolyPoint points[5];
    for (int i = 0; i < 4; ++i)
    {
        points[i] = wall_mesh_point(corners[i], uv[i][0], uv[i][1]);
        points[i].S = perspective_mesh_shade(corners[i], corners[i]->shade_intensity);
    }
    points[4] = wall_mesh_point(&center, .5f, .5f);
    points[4].S = perspective_mesh_shade(&center, center.shade_intensity * 89 / 100);
    for (int i = 0; i < 4; ++i)
    {
        const int j = (i + 1) % 4;
        const struct EngineCoord *triangle[] = {corners[i], corners[j], &center};
        const struct PolyPoint tex[] = {points[i], points[j], points[4]};
        queue_perspective_mesh_triangle(triangle, tex, rock, max(corners[i]->z, max(corners[j]->z, center.z)), 0);
    }
}

static void do_a_plane_of_engine_columns_perspective(long stl_x, long stl_y, long plane_start, long plane_end)
{
    if (stl_y <= 0 || stl_y >= game.map_subtiles_y)
        return;
    const long start = max(plane_start, 1 - stl_x);
    const long end = min(plane_end, game.map_subtiles_x - stl_x);
    const struct Column *blank = get_column(game.unrevealed_column_idx);
    const struct WallRim rim = {0};
    const int face_shades[WallFaceCount] = {normal_shade_back, normal_shade_front, normal_shade_left, normal_shade_right};
    const int face_textures[WallFaceCount] = {sideoris[0].back_texture_index, sideoris[0].front_texture_index,
        sideoris[0].bottom_texture_index, sideoris[0].top_texture_index};

    for (long i = start; i < end; ++i)
    {
        const int x = stl_x + i, y = stl_y;
        struct EngineCol *back = &back_ec[i + MINMAX_ALMOST_HALF], *front = &front_ec[i + MINMAX_ALMOST_HALF];
        struct Map *map = get_map_block_at(x, y);
        const TbBool revealed = map_block_revealed(map, my_player_number);
        const struct Column *column = revealed ? get_map_column(map) : blank;
        const unsigned short mask = revealed ? rendered_column_mask(map, column, x, y, false) : blank->solidmask;
        const int top = floor_height_table[mask];
        const TbBool abyss = cube_is_abyss(game.top_cube[column->floor_texture]);
        if (revealed)
            draw_things_on_map_block(map, x, y, NULL);

        const struct RenderedRoomMesh *room = revealed ? rendered_room_at(x, y) : NULL;
        if (room != NULL)
            draw_room_floor_underlay(back, front, x, y, room);
        else
        {
            unsigned short neighbors[WallFaceCount];
            for (int side = 0; side < WallFaceCount; ++side)
            {
                const int nx = x + wall_neighbor[side][0], ny = y + wall_neighbor[side][1];
                const struct Map *next = get_map_block_at(nx, ny);
                neighbors[side] = map_block_revealed(next, my_player_number)
                    ? rendered_column_mask(next, get_map_column(next), nx, ny, false) : blank->solidmask;
            }
            const enum WallTextureLayer wall = wall_texture_layer(x, y, revealed);
            const unsigned char connectors = wall == WallTextureStandardSide && standard_wall_variants_loaded
                ? standard_connector_corners(x, y, top, false) : 0;
            struct EngineCol *first[WallFaceCount] = {&back[1], &front[0], &back[0], &front[1]};
            struct EngineCol *second[WallFaceCount] = {&back[0], &front[1], &front[0], &back[1]};
            for (int band = 0; (1u << band) <= mask; ++band)
            {
                const unsigned int bit = 1u << band;
                if (!(mask & bit))
                    continue;
                const struct CubeConfigStats *cube = get_cube_model_stats(column->cubes[band]);
                for (int side = 0; side < WallFaceCount; ++side)
                {
                    if (neighbors[side] & bit)
                        continue;
                    const unsigned short texture = engine_remap_texture_blocks(x, y, cube->texture_id[face_textures[side]]);
                    draw_wall_face(wall, first[side], second[side], band, x, y, side, texture, face_shades[side],
                        &rim, top, connectors);
                }
            }
            draw_abyss(column, map, back, front, x, y);

            if (top > 0 || !abyss)
            {
                const unsigned short tile = top > 0 ? get_cube_model_stats(column->cubes[top - 1])->texture_id[4] : column->floor_texture;
                const unsigned short texture = engine_remap_top_texture_blocks(x, y, tile);
                draw_terrain_top(back, front, top, x, y, wall, texture, &rim, neighbors, connectors, revealed);
            }

            const int lintel = lintel_top_height[mask];
            if (lintel > 0)
            {
                const struct CubeConfigStats *cube = get_cube_model_stats(column->cubes[lintel - 1]);
                const unsigned short texture = engine_remap_top_texture_blocks(x, y, cube->texture_id[4]);
                struct EngineCoord *above[] = {&back[0].cors[lintel], &back[1].cors[lintel], &front[1].cors[lintel], &front[0].cors[lintel]};
                draw_perspective_quad(above, texture, -1, (struct WallTextureRegion){0}, 0);

                const int base = lintel_bottom_height[mask];
                const unsigned short underside = engine_remap_texture_blocks(x, y, cube->texture_id[5]);
                struct EngineCoord *below[] = {&front[0].cors[base], &front[1].cors[base], &back[1].cors[base], &back[0].cors[base]};
                draw_perspective_ceiling(below, x, y, underside, revealed);
            }
        }

        const TbBool edge_abyss = abyss && (x == 1 || x == game.map_subtiles_x - 1 || y == 1 || y == game.map_subtiles_y - 1);
        if (!edge_abyss && !engine_hide_ceiling)
        {
            const int roof = ENGINE_COL_CEILING_CORNER;
            const unsigned short texture = engine_remap_texture_blocks(x, y, floor_to_ceiling_map[column->floor_texture * !abyss]);
            struct EngineCoord *ceiling[] = {&front[0].cors[roof], &front[1].cors[roof], &back[1].cors[roof], &back[0].cors[roof]};
            draw_perspective_ceiling(ceiling, x, y, texture, revealed);
        }
    }
}

static void do_a_plane_of_engine_columns_cluedo(long stl_x, long stl_y, long plane_start, long plane_end)
{
    if ((stl_y < 1) || (stl_y > (game.map_subtiles_y - 1))) {
        return;
    }
    long xaval;
    long xbval;
    xaval = plane_start;
    if (stl_x + plane_start < 1) {
        xaval = 1 - stl_x;
    }
    xbval = plane_end;
    if (stl_x + plane_end > game.map_subtiles_x) {
        xbval = game.map_subtiles_x - stl_x;
    }
    int xidx;
    int xdelta;
    xdelta = xbval - xaval;
    const struct Column *unrev_colmn;
    unrev_colmn = get_column(game.unrevealed_column_idx);
    for (xidx=0; xidx < xdelta; xidx++)
    {
        const int column_x = stl_x + xaval + xidx;
        struct Map *cur_mapblk = get_map_block_at(column_x, stl_y);
        const TbBool revealed = map_block_revealed(cur_mapblk, my_player_number);
        const enum WallTextureLayer wall_layer = wall_texture_layer(column_x, stl_y, revealed);
        unsigned char render_map_flags = get_dig_prediction_render_flags(stl_x + xaval + xidx, stl_y, cur_mapblk->flags);
        // Get solidmasks of sibling columns
        unsigned short solidmsk_cur_raw;
        unsigned short solidmsk_cur;
        unsigned short solidmsk_back;
        unsigned short solidmsk_front;
        unsigned short solidmsk_left;
        unsigned short solidmsk_right;
        solidmsk_cur_raw = unrev_colmn->solidmask;
        solidmsk_cur = unrev_colmn->solidmask & 3;
        solidmsk_back = unrev_colmn->solidmask & 3;
        solidmsk_right = unrev_colmn->solidmask & 3;
        solidmsk_front = unrev_colmn->solidmask & 3;
        solidmsk_left = unrev_colmn->solidmask & 3;
        // Get column to be drawn
        const struct Column *cur_colmn;
        cur_colmn = unrev_colmn;
        if (revealed)
        {
            draw_things_on_map_block(cur_mapblk, stl_x + xaval + xidx, stl_y, NULL);
            const struct RenderedRoomMesh *room = rendered_room_at(column_x, stl_y);
            if (room != NULL)
            {
                draw_room_floor_underlay(&back_ec[xaval + MINMAX_ALMOST_HALF + xidx],
                    &front_ec[xaval + MINMAX_ALMOST_HALF + xidx], column_x, stl_y, room);
                continue;
            }
            cur_colmn = get_map_column(cur_mapblk);
            solidmsk_cur_raw = cur_colmn->solidmask;
            solidmsk_cur = rendered_column_mask(cur_mapblk, cur_colmn, column_x, stl_y, true);
        }
        struct Map *sib_mapblk;
        sib_mapblk = get_map_block_at(stl_x + xaval + xidx, stl_y - 1);
        if (map_block_revealed(sib_mapblk, my_player_number)) {
            struct Column *colmn;
            colmn = get_map_column(sib_mapblk);
            solidmsk_back = rendered_column_mask(sib_mapblk, colmn, column_x, stl_y - 1, true);
        }
        sib_mapblk = get_map_block_at(stl_x + xaval + xidx, stl_y + 1);
        if (map_block_revealed(sib_mapblk, my_player_number)) {
            struct Column *colmn;
            colmn = get_map_column(sib_mapblk);
            solidmsk_front = rendered_column_mask(sib_mapblk, colmn, column_x, stl_y + 1, true);
        }
        sib_mapblk = get_map_block_at(stl_x + xaval + xidx - 1, stl_y);
        if (map_block_revealed(sib_mapblk, my_player_number)) {
            struct Column *colmn;
            colmn = get_map_column(sib_mapblk);
            solidmsk_left = rendered_column_mask(sib_mapblk, colmn, column_x - 1, stl_y, true);
        }
        sib_mapblk = get_map_block_at(stl_x + xaval + xidx + 1, stl_y);
        if (map_block_revealed(sib_mapblk, my_player_number)) {
            struct Column *colmn;
            colmn = get_map_column(sib_mapblk);
            solidmsk_right = rendered_column_mask(sib_mapblk, colmn, column_x + 1, stl_y, true);
        }

        struct EngineCol *bec;
        struct EngineCol *fec;
        bec = &back_ec[xaval + MINMAX_ALMOST_HALF + xidx];
        fec = &front_ec[xaval + MINMAX_ALMOST_HALF + xidx];
        const int top_height = floor_height_table[solidmsk_cur];
        const unsigned short neighbors[WallFaceCount] = {
            [WallFaceBack] = solidmsk_back, [WallFaceFront] = solidmsk_front,
            [WallFaceLeft] = solidmsk_left, [WallFaceRight] = solidmsk_right,
        };
        const unsigned char connector_corners = wall_layer == WallTextureStandardSide && standard_wall_variants_loaded
            ? standard_connector_corners(column_x, stl_y, top_height, true) : 0;
        struct WallRim rim = {0};
        prepare_wall_rim(&rim, bec, fec, top_height, column_x, stl_y, wall_layer,
            render_map_flags, solidmsk_cur, neighbors);
        unsigned short mask;
        int ncor;
        for (mask=1,ncor=0; mask <= solidmsk_cur; mask*=2,ncor++)
        {
            unsigned short textr_id;
            struct CubeConfigStats *cubed;
            cubed = get_cube_model_stats(cur_colmn->cubes[ncor]);
            if ((mask & solidmsk_cur) == 0)
            {
                continue;
            }
            if ((mask & solidmsk_back) == 0)
            {
                textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[sideoris[0].back_texture_index]);
                draw_wall_face(wall_layer, &bec[1], &bec[0], ncor, column_x, stl_y,
                    WallFaceBack, textr_id, normal_shade_back, &rim, top_height, connector_corners);
            }
            if ((solidmsk_front & mask) == 0)
            {
                textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[sideoris[0].front_texture_index]);
                draw_wall_face(wall_layer, &fec[0], &fec[1], ncor, column_x, stl_y,
                    WallFaceFront, textr_id, normal_shade_front, &rim, top_height, connector_corners);
            }
            if ((solidmsk_left & mask) == 0)
            {
                textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[sideoris[0].bottom_texture_index]);
                draw_wall_face(wall_layer, &bec[0], &fec[0], ncor, column_x, stl_y,
                    WallFaceLeft, textr_id, normal_shade_left, &rim, top_height, connector_corners);
            }
            if ((solidmsk_right & mask) == 0)
            {
                textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[sideoris[0].top_texture_index]);
                draw_wall_face(wall_layer, &fec[1], &bec[1], ncor, column_x, stl_y,
                    WallFaceRight, textr_id, normal_shade_right, &rim, top_height, connector_corners);
            }
        }
        draw_abyss(cur_colmn, cur_mapblk, bec, fec, column_x, stl_y);

        ncor = top_height;
        if ((ncor > 0) && (ncor <= COLUMN_STACK_HEIGHT))
        {
            int ncor_raw;
            ncor_raw = floor_height_table[solidmsk_cur_raw];
            if ( (render_map_flags & SlbAtFlg_Unexplored) != 0 )
            {
                unsigned short textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, TEXTURE_LAND_MARKED_LAND);
                do_a_gpoly_unlit_tr(&bec[0].cors[ncor], &bec[1].cors[ncor], &fec[1].cors[ncor], textr_id);
                do_a_gpoly_unlit_bl(&fec[1].cors[ncor], &fec[0].cors[ncor], &bec[0].cors[ncor], textr_id);
            } else
            if ((render_map_flags & SlbAtFlg_TaggedValuable) != 0)
            {
                unsigned short textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, TEXTURE_LAND_MARKED_GOLD);
                do_a_gpoly_unlit_tr(&bec[0].cors[ncor], &bec[1].cors[ncor], &fec[1].cors[ncor], textr_id);
                do_a_gpoly_unlit_bl(&fec[1].cors[ncor], &fec[0].cors[ncor], &bec[0].cors[ncor], textr_id);
            } else
             {
                if ((ncor_raw > 0) && (ncor_raw <= COLUMN_STACK_HEIGHT))
                {
                    struct CubeConfigStats * cubed = get_cube_model_stats(cur_colmn->cubes[ncor_raw-1]);
                    unsigned short textr_id = engine_remap_top_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[4]);
                    // Top surface in cluedo mode
                    draw_terrain_top(bec, fec, ncor, column_x, stl_y, wall_layer, textr_id, &rim,
                        neighbors, connector_corners, revealed);
                }
            }
        } else if (!cube_is_abyss(game.top_cube[cur_colmn->floor_texture])) {
            if ((render_map_flags & SlbAtFlg_Unexplored) == 0) {
                unsigned short textr_id = engine_remap_top_texture_blocks(stl_x + xaval + xidx, stl_y, cur_colmn->floor_texture);
                draw_terrain_top(bec, fec, 0, column_x, stl_y, WallTextureNone, textr_id, &rim,
                    neighbors, 0, revealed);
            } else {
                unsigned short textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, TEXTURE_LAND_MARKED_LAND);
                do_a_gpoly_unlit_tr(&bec[0].cors[0], &bec[1].cors[0], &fec[1].cors[0], textr_id);
                do_a_gpoly_unlit_bl(&fec[1].cors[0], &fec[0].cors[0], &bec[0].cors[0], textr_id);
            }
        }
        ncor = lintel_top_height[solidmsk_cur];
        if ((ncor > 0) && (ncor <= COLUMN_STACK_HEIGHT))
        {
            struct CubeConfigStats * cubed;
            cubed = get_cube_model_stats(cur_colmn->cubes[ncor-1]);
            unsigned short textr_id = engine_remap_top_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[4]);
            do_a_gpoly_gourad_tr(&bec[0].cors[ncor], &bec[1].cors[ncor], &fec[1].cors[ncor], textr_id, -1);
            do_a_gpoly_gourad_bl(&fec[1].cors[ncor], &fec[0].cors[ncor], &bec[0].cors[ncor], textr_id, -1);
        }
    }
}

static void do_a_plane_of_engine_columns_isometric(long stl_x, long stl_y, long plane_start, long plane_end)
{
    if ((stl_y < 1) || (stl_y > game.map_subtiles_y - 1)) {
        return;
    }

    long xaval;
    long xbval;
    TbBool xaclip;
    TbBool xbclip;
    xaval = plane_start;
    xaclip = 0;
    xbclip = 0;
    if (stl_x + plane_start <= 1) {
        xaclip = 1;
        xaval = 1 - stl_x;
    }
    xbval = plane_end;
    if (stl_x + plane_end >= game.map_subtiles_x) {
        xbclip = 1;
        xbval = game.map_subtiles_x - stl_x;
    }
    int xidx;
    int xdelta;
    xdelta = xbval - xaval;
    const struct Column *unrev_colmn;
    unrev_colmn = get_column(game.unrevealed_column_idx);
    for (xidx=0; xidx < xdelta; xidx++)
    {
        const int column_x = stl_x + xaval + xidx;
        struct Map *cur_mapblk = get_map_block_at(column_x, stl_y);
        const TbBool revealed = map_block_revealed(cur_mapblk, my_player_number);
        const enum WallTextureLayer wall_layer = wall_texture_layer(column_x, stl_y, revealed);
        unsigned char render_map_flags = get_dig_prediction_render_flags(stl_x + xaval + xidx, stl_y, cur_mapblk->flags);
        // Get column to be drawn
        const struct Column *cur_colmn;
        cur_colmn = unrev_colmn;
        if (revealed)
        {
            draw_things_on_map_block(cur_mapblk, stl_x + xaval + xidx, stl_y, NULL);
            const struct RenderedRoomMesh *room = rendered_room_at(column_x, stl_y);
            if (room != NULL)
            {
                draw_room_floor_underlay(&back_ec[xaval + MINMAX_ALMOST_HALF + xidx],
                    &front_ec[xaval + MINMAX_ALMOST_HALF + xidx], column_x, stl_y, room);
                continue;
            }
            cur_colmn = get_map_column(cur_mapblk);
        }
        // Get solidmasks of sibling columns
        unsigned short solidmsk_cur;
        unsigned short solidmsk_back;
        unsigned short solidmsk_front;
        unsigned short solidmsk_left;
        unsigned short solidmsk_right;
        solidmsk_cur = revealed ? rendered_column_mask(cur_mapblk, cur_colmn, column_x, stl_y, false) : unrev_colmn->solidmask;
        solidmsk_back = unrev_colmn->solidmask;
        solidmsk_right = unrev_colmn->solidmask;
        solidmsk_front = unrev_colmn->solidmask;
        solidmsk_left = unrev_colmn->solidmask;
        struct Map *sib_mapblk;
        sib_mapblk = get_map_block_at(stl_x + xaval + xidx, stl_y - 1);
        if (map_block_revealed(sib_mapblk, my_player_number)) {
            struct Column *colmn;
            colmn = get_map_column(sib_mapblk);
            solidmsk_back = rendered_column_mask(sib_mapblk, colmn, column_x, stl_y - 1, false);
        }
        sib_mapblk = get_map_block_at(stl_x + xaval + xidx, stl_y + 1);
        if (map_block_revealed(sib_mapblk, my_player_number)) {
            struct Column *colmn;
            colmn = get_map_column(sib_mapblk);
            solidmsk_front = rendered_column_mask(sib_mapblk, colmn, column_x, stl_y + 1, false);
        }
        sib_mapblk = get_map_block_at(stl_x + xaval + xidx - 1, stl_y);
        if (map_block_revealed(sib_mapblk, my_player_number)) {
            struct Column *colmn;
            colmn = get_map_column(sib_mapblk);
            solidmsk_left = rendered_column_mask(sib_mapblk, colmn, column_x - 1, stl_y, false);
        }
        sib_mapblk = get_map_block_at(stl_x + xaval + xidx + 1, stl_y);
        if (map_block_revealed(sib_mapblk, my_player_number)) {
            struct Column *colmn;
            colmn = get_map_column(sib_mapblk);
            solidmsk_right = rendered_column_mask(sib_mapblk, colmn, column_x + 1, stl_y, false);
        }
        if ( xaclip || xbclip || (stl_y <= 1) || (stl_y >= game.map_subtiles_y - 1))
        {
            if (xaclip && (xidx == 0)) {
                solidmsk_left = 0;
            }
            if (xbclip && (xdelta - xidx == 1)) {
                solidmsk_right = 0;
            }
            if (stl_y <= 1) {
                solidmsk_back = 0;
            }
            if (stl_y >= game.map_subtiles_y - 1) {
                solidmsk_front = 0;
            }
        }

        struct EngineCol *bec;
        struct EngineCol *fec;
        bec = &back_ec[xaval + MINMAX_ALMOST_HALF + xidx];
        fec = &front_ec[xaval + MINMAX_ALMOST_HALF + xidx];
        const int top_height = floor_height_table[solidmsk_cur];
        const unsigned short neighbors[WallFaceCount] = {
            [WallFaceBack] = solidmsk_back, [WallFaceFront] = solidmsk_front,
            [WallFaceLeft] = solidmsk_left, [WallFaceRight] = solidmsk_right,
        };
        const unsigned char connector_corners = wall_layer == WallTextureStandardSide && standard_wall_variants_loaded
            ? standard_connector_corners(column_x, stl_y, top_height, false) : 0;
        struct WallRim rim = {0};
        prepare_wall_rim(&rim, bec, fec, top_height, column_x, stl_y, wall_layer,
            render_map_flags, solidmsk_cur, neighbors);
        unsigned short mask;
        int ncor;
        for (mask=1,ncor=0; mask <= solidmsk_cur; mask*=2,ncor++)
        {
            unsigned short textr_id;
            struct CubeConfigStats *cubed;
            cubed = get_cube_model_stats(cur_colmn->cubes[ncor]);
            if ((mask & solidmsk_cur) == 0)
            {
                continue;
            }
            if ((mask & solidmsk_back) == 0)
            {
                textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[sideoris[0].back_texture_index]);
                draw_wall_face(wall_layer, &bec[1], &bec[0], ncor, column_x, stl_y,
                    WallFaceBack, textr_id, normal_shade_back, &rim, top_height, connector_corners);
            }
            if ((solidmsk_front & mask) == 0)
            {
                textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[sideoris[0].front_texture_index]);
                draw_wall_face(wall_layer, &fec[0], &fec[1], ncor, column_x, stl_y,
                    WallFaceFront, textr_id, normal_shade_front, &rim, top_height, connector_corners);
            }
            if ((solidmsk_left & mask) == 0)
            {
                textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[sideoris[0].bottom_texture_index]);
                draw_wall_face(wall_layer, &bec[0], &fec[0], ncor, column_x, stl_y,
                    WallFaceLeft, textr_id, normal_shade_left, &rim, top_height, connector_corners);
            }
            if ((solidmsk_right & mask) == 0)
            {
                textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[sideoris[0].top_texture_index]);
                draw_wall_face(wall_layer, &fec[1], &bec[1], ncor, column_x, stl_y,
                    WallFaceRight, textr_id, normal_shade_right, &rim, top_height, connector_corners);
            }
        }
        draw_abyss(cur_colmn, cur_mapblk, bec, fec, column_x, stl_y);

        ncor = top_height;
        if (ncor > 0)
        {
            if (render_map_flags & SlbAtFlg_Unexplored)
            {
                unsigned short textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, TEXTURE_LAND_MARKED_LAND);
                do_a_gpoly_unlit_tr(&bec[0].cors[ncor], &bec[1].cors[ncor], &fec[1].cors[ncor], textr_id);
                do_a_gpoly_unlit_bl(&fec[1].cors[ncor], &fec[0].cors[ncor], &bec[0].cors[ncor], textr_id);
            }
            else if ((render_map_flags & (SlbAtFlg_TaggedValuable|SlbAtFlg_Unexplored)) == 0)
            {
                struct CubeConfigStats * cubed;
                cubed = get_cube_model_stats(*(short *)((char *)&cur_colmn->floor_texture + 2 * ncor + 1));
                unsigned short textr_id = engine_remap_top_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[4]);
                // Top surface on full iso mode
                draw_terrain_top(bec, fec, ncor, column_x, stl_y, wall_layer, textr_id, &rim,
                    neighbors, connector_corners, revealed);
            } else
            if ((render_map_flags & SlbAtFlg_Valuable) != 0)
            {
                unsigned short textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, TEXTURE_LAND_MARKED_GOLD);
                do_a_gpoly_unlit_tr(&bec[0].cors[ncor], &bec[1].cors[ncor], &fec[1].cors[ncor], textr_id);
                do_a_gpoly_unlit_bl(&fec[1].cors[ncor], &fec[0].cors[ncor], &bec[0].cors[ncor], textr_id);
            }
        } else if (!cube_is_abyss(game.top_cube[cur_colmn->floor_texture])) {
            if ((render_map_flags & SlbAtFlg_Unexplored) == 0) {
                unsigned short textr_id = engine_remap_top_texture_blocks(stl_x + xaval + xidx, stl_y, cur_colmn->floor_texture);
                draw_terrain_top(bec, fec, 0, column_x, stl_y, WallTextureNone, textr_id, &rim,
                    neighbors, 0, revealed);
            } else {
                unsigned short textr_id = engine_remap_texture_blocks(stl_x + xaval + xidx, stl_y, TEXTURE_LAND_MARKED_LAND);
                do_a_gpoly_unlit_tr(&bec[0].cors[0], &bec[1].cors[0], &fec[1].cors[0], textr_id);
                do_a_gpoly_unlit_bl(&fec[1].cors[0], &fec[0].cors[0], &bec[0].cors[0], textr_id);
            }
        }
        ncor = lintel_top_height[solidmsk_cur];
        if (ncor > 0)
        {
            struct CubeConfigStats * cubed;
            cubed = get_cube_model_stats(*(short *)((char *)&cur_colmn->floor_texture + 2 * ncor + 1));
            unsigned short textr_id = engine_remap_top_texture_blocks(stl_x + xaval + xidx, stl_y, cubed->texture_id[4]);
            do_a_gpoly_gourad_tr(&bec[0].cors[ncor], &bec[1].cors[ncor], &fec[1].cors[ncor], textr_id, -1);
            do_a_gpoly_gourad_bl(&fec[1].cors[ncor], &fec[0].cors[ncor], &bec[0].cors[ncor], textr_id, -1);
        }
    }
}

void draw_map_volume_box(struct MapVolumeBox *box, long cor1_x, long cor1_y, long cor2_x, long cor2_y, long floor_height_z, unsigned char color)
{
    box->visible = 1;
    box->beg_x = cor1_x & 0xFFFFFF00;
    box->beg_y = cor1_y & 0xFFFF00;
    box->end_x = cor2_x & 0xFFFFFF00;
    box->end_y = cor2_y & 0xFFFFFF00;
    box->floor_height_z = floor_height_z;
    box->color = color;
}

static void draw_wall_torch_flame(const struct BucketKindJontySprite *sprite, unsigned short animation,
    long angle, unsigned int frame, long scale)
{
    const struct KeeperSprite *base = keepersprite_array(animation);
    if (base == NULL)
        return;
    const int rotation = base->Rotable == 2 ? abs(4 - (((angle + DEGREES_22_5) & ANGLE_MASK) >> 8)) : 0;
    const struct KeeperSprite *image = &base[rotation * base->FramesCount + frame];
    const TbBool flipped = base->Rotable == 2 && (angle & ANGLE_MASK) > 1151 && (angle & ANGLE_MASK) < 1919;
    const long frame_x = flipped ? base->FrameWidth - image->FrameOffsW - image->SWidth - base->offset_x
        : base->offset_x + image->FrameOffsW;
    const long frame_y = base->offset_y + image->FrameOffsH;
    // Anchor the bright part of the fire at the cup. The frame extends
    // below that point with a soft glow.
    scale = scale * 7 / 8;
    const long x = sprite->flame_x - ((scale * (frame_x + image->SWidth / 2)) >> 5);
    const long y = sprite->flame_y - ((scale * (frame_y + image->SHeight * 5 / 6)) >> 5);
    process_keeper_sprite(x, y, animation, angle, frame, scale);
}

/** Draw the object's sprite and its animated flame. A modeled torch only needs the flame sprite. */
static void process_keeper_flame_on_sprite(struct BucketKindJontySprite* jspr, long angle, long base_sprite_size,
    TbBool use_torch_mesh)
{
    struct Thing* thing = jspr->thing;
    struct ObjectConfigStats* objst;
    struct TrapConfigStats* trapst;
    struct FlameProperties flame;
    unsigned short animation_sprite;
    unsigned char current_frame;
    unsigned long nframe;
    long add_x, add_y;
    long scale = 0;
    if (thing_is_object(thing))
    {
        objst = get_object_model_stats(thing->model);
        flame = objst->flame;
    } else
    if (thing_is_deployed_trap(thing))
    {
        trapst = get_trap_model_stats(thing->model);
        flame = trapst->flame;
    }
    else
    {
        ERRORLOG("Thing %s is neither an object nor a flame.", thing_model_name(thing));
        return;
    }
    if (thing->sprite_size != 0)
    {
        scale = (flame.sprite_size * base_sprite_size / thing->sprite_size);
    }

    if (get_local_view_type() == PVT_DungeonTop)
    {
        add_x = (base_sprite_size * flame.td_add_x) >> 5;
        add_y = (base_sprite_size * flame.td_add_y) >> 5;
    }
    else
    {
        add_x = (base_sprite_size * flame.fp_add_x) >> 5;
        add_y = (base_sprite_size * flame.fp_add_y) >> 5;
    }

    //Object/Trap itself
    RendererClearDrawFlags(TRF_Transpar_Flags);
    EngineSpriteDrawUsingAlpha = 0;
    if (flag_is_set(thing->rendering_flags,TRF_Transpar_8))
        RendererAddDrawFlags(Lb_SPRITE_TRANSPAR8);
    if (flag_is_set(thing->rendering_flags, TRF_Transpar_4))
        RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
    if (flag_is_set(thing->rendering_flags, TRF_Transpar_Alpha)) {
        EngineSpriteDrawUsingAlpha = 1;
        RendererAddDrawFlags(Lb_SPRITE_ALPHA_ADDITIVE);
    }
    if (!use_torch_mesh)
    {
        animation_sprite = get_render_animation_sprite(thing->anim_sprite);
        current_frame = thing->current_frame;
        process_keeper_sprite(jspr->scr_x, jspr->scr_y, animation_sprite, angle, current_frame, base_sprite_size);
    }

    //Flame
    RendererSetDrawFlags(0);
    EngineSpriteDrawUsingAlpha = 0;
    if (flame.transparency_flags == TRF_Transpar_8)
    {
        RendererAddDrawFlags(Lb_SPRITE_TRANSPAR8);
    }
    else if (flame.transparency_flags == TRF_Transpar_4)
    {
        RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
    }
    else if (flame.transparency_flags == TRF_Transpar_Alpha)
    {
        EngineSpriteDrawUsingAlpha = 1;
        RendererAddDrawFlags(Lb_SPRITE_ALPHA_ADDITIVE);
    }
    unsigned short flame_sprite = get_render_animation_sprite(flame.animation_id);
    unsigned char flame_frames = keepersprite_frames(flame_sprite);
    if (flame_frames > 0) {
        nframe = (thing->index + get_gameturn() * flame.anim_speed / 256) % flame_frames;
        if (use_torch_mesh)
            draw_wall_torch_flame(jspr, flame_sprite, angle, nframe, scale);
        else
            process_keeper_sprite(jspr->scr_x + add_x, jspr->scr_y + add_y, flame_sprite, angle, nframe, scale);
    }
}

static unsigned short get_thing_shade(struct Thing* thing);
void draw_fastview_mapwho(struct Camera *cam, struct BucketKindJontySprite *jspr)
{
    unsigned short flg_mem;
    unsigned char alpha_mem;
    const struct UserState *ustate = get_user_state(get_displayed_user());
    struct ObjectConfigStats* objst;
    struct Thing *thing = jspr->thing;
    unsigned short animation_sprite;
    unsigned char current_frame;
    short angle;
    RendererBeginWorldSpriteCapture((int32_t)jspr->bucket_idx);
    flg_mem = RendererGetDrawFlags();
    alpha_mem = EngineSpriteDrawUsingAlpha;
    animation_sprite = get_render_animation_sprite(thing->anim_sprite);
    current_frame = thing->current_frame;
    if (keepersprite_rotable(animation_sprite))
    {
        angle = thing->move_angle_xy - cam->rotation_angle_x; // rotation_angle_x maybe short
    }
    else
    {
        angle = thing->move_angle_xy;
    }

    switch(thing->rendering_flags & TRF_Transpar_Alpha)
    {
        case TRF_Transpar_8:
            RendererAddDrawFlags(Lb_SPRITE_TRANSPAR8);
            break;
        case TRF_Transpar_4:
            RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
            break;
        default:
            break;
    }
    unsigned short shade_intensity = 0x2000;
    if ( !(thing->rendering_flags & TRF_Unshaded) )
        shade_intensity = get_thing_shade(thing);
    shade_intensity >>= 8;

    int size_on_screen = thing->sprite_size * (int)((((int64_t)camera_zoom << 13) / 0x10000) / pixel_size) / 0x10000;
    if ( thing->rendering_flags & TRF_Tint_Flags )
    {
        RendererAddDrawFlags(Lb_SPRITE_REMAP);
        lbSpriteReMapPtr = &pixmap.ghost[256 * thing->tint_colour];
    }
    else if ( shade_intensity == 0x2000 )
    {
        RendererClearDrawFlags(Lb_SPRITE_REMAP);
    }
    else
    {
        RendererAddDrawFlags(Lb_SPRITE_REMAP);
        lbSpriteReMapPtr = &pixmap.fade_tables[shade_intensity << 8];
    }

    EngineSpriteDrawUsingAlpha = 0;
    switch (thing->rendering_flags & (TRF_Transpar_Flags))
    {
        case TRF_Transpar_8:
            RendererAddDrawFlags(Lb_SPRITE_TRANSPAR8);
            RendererClearDrawFlags(Lb_SPRITE_REMAP);
            break;
        case TRF_Transpar_4:
            RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
            RendererClearDrawFlags(Lb_SPRITE_REMAP);
            break;
        case TRF_Transpar_Alpha:
            EngineSpriteDrawUsingAlpha = 1;
            RendererAddDrawFlags(Lb_SPRITE_ALPHA_ADDITIVE);  // see power_hand.c's identical precedent
            RendererClearDrawFlags(Lb_SPRITE_REMAP);
            break;
    }

    if ((thing->class_id == TCls_Creature)
        || (thing->class_id == TCls_Object)
        || (thing->class_id == TCls_DeadCreature)
        || (ustate->work_state == PSt_QueryAll))
    {
        if (local_hand_shows_flash(thing, LocalHandFlash_Damage)) {
            RendererAddDrawFlags(Lb_SPRITE_REMAP);
            lbSpriteReMapPtr = red_pal;
        } else if ((local_state.local_thing_under_hand == thing->index) && ((get_gameturn() % (4 * gui_blink_rate)) >= 2 * gui_blink_rate)) {
            RendererAddDrawFlags(Lb_SPRITE_REMAP);
            lbSpriteReMapPtr = white_pal;
        }
        thing_being_displayed_is_creature = 1;
        thing_being_displayed = thing;
    } else
    {
        thing_being_displayed_is_creature = 0;
        thing_being_displayed = NULL;
    }
    {
        int wants_outline = (g_renderer_settings.creature_outline_class_mask >> thing->class_id) & 1u;
        if ((ustate->view_type == PVT_CreatureContrl) || (ustate->view_type == PVT_CreaturePasngr))
            wants_outline = 0;
        RendererSetCurrentSpriteContext((int)thing->owner, wants_outline);
    }

    if (animation_sprite_id_invalid(animation_sprite))
    {
        ERRORLOG("Invalid graphic Id %d from model %d, class %d", (int)animation_sprite, (int)thing->model, (int)thing->class_id);
        RendererSetDrawFlags(flg_mem);
        EngineSpriteDrawUsingAlpha = alpha_mem;
        return;
    }
    TbBool flame_on_sprite = false;
    TbBool is_shown = true;
    if (thing_is_object(thing))
    {
        objst = get_object_model_stats(thing->model);
        if (objst->flame.animation_id != 0)
        {
            flame_on_sprite = true;
            process_keeper_flame_on_sprite(jspr, angle, size_on_screen, false);
        }
    }
    else
    {
        if (thing->class_id == TCls_Trap)
        {
            is_shown = !game.conf.trapdoor_conf.trap_cfgstats[thing->model].hidden;
            if (is_shown || thing->trap.revealed)
            {
                struct TrapConfigStats* trapst = get_trap_model_stats(thing->model);
                if ((trapst->flame.animation_id != 0) && (thing->trap.num_shots != 0))
                {
                    flame_on_sprite = true;
                    process_keeper_flame_on_sprite(jspr, angle, size_on_screen, false);
                }
            }
        }
        else
        {
            is_shown = ((thing->rendering_flags & TRF_Invisible) == 0);
        }
    }
    if (!flame_on_sprite)
    {
        if (is_shown || get_my_player()->id_number == thing->owner || thing->trap.revealed)
        {
            process_keeper_sprite(jspr->scr_x, jspr->scr_y, animation_sprite, angle, current_frame, size_on_screen);
        }
    }
    RendererSetDrawFlags(flg_mem);
    EngineSpriteDrawUsingAlpha = alpha_mem;
    // Reset so next doesn't inhherit the outline setting
    RendererSetCurrentSpriteContext(-1, 0);
}

void draw_engine_number(struct BucketKindFloatingGoldText *num)
{
    unsigned short flg_mem;
    const struct TbSprite *spr;
    long remaining_digits;
    long ndigits;
    long w;
    long h;
    long pos_x;

    // 1st argument: the scale when fully zoomed out. 2nd argument: the scale at base level zoom
    float scale_by_zoom = LbLerp(0.15, 1.00, hud_scale);

    flg_mem = RendererGetDrawFlags();
    RendererClearDrawFlags(Lb_SPRITE_FLIP_HORIZ);
    spr = get_button_sprite(GBS_fontchars_number_dig0);
    w = scale_ui_value(spr->SWidth) * scale_by_zoom;
    h = scale_ui_value(spr->SHeight) * scale_by_zoom;
    struct Camera *active_cam = get_local_active_camera();
    if (active_cam != NULL && (active_cam->view_mode == PVM_IsoWibbleView || active_cam->view_mode == PVM_FrontView || active_cam->view_mode == PVM_IsoStraightView)) {
        // Count digits to be displayed
        ndigits=0;
        for (remaining_digits = num->lvl; remaining_digits > 0; remaining_digits /= 10)
            ndigits++;
        if (ndigits > 0)
        {
            // Show the digits
            pos_x = w*(ndigits-1)/2 + num->x;
            for (remaining_digits = num->lvl; remaining_digits > 0; remaining_digits /= 10)
            {
                spr = get_button_sprite((remaining_digits%10) + GBS_fontchars_number_dig0);
                LbSpriteDrawScaled(pos_x, num->y - h, spr, w, h);

                pos_x -= w;
            }
        }
    }
    RendererSetDrawFlags(flg_mem);
}

void draw_engine_room_flagpole(struct BucketKindRoomFlag *rflg)
{
    RendererClearDrawFlags(Lb_SPRITE_FLIP_HORIZ);

    struct Room *room = room_get(rflg->lvl);
    if (!room_exists(room) || !room_can_have_ensign(room->kind)) {
        return;
    }
    const struct Camera *cam = get_local_active_camera();

    if (
        cam->view_mode == PVM_IsoWibbleView ||
        cam->view_mode == PVM_FrontView ||
        cam->view_mode == PVM_IsoStraightView
    ) {
        if (settings.roomflags_on)
        {
            int deltay, height, zoom_factor;
            // 1st argument: the scale when fully zoomed out. 2nd argument: the scale at base level zoom
            float scale_by_zoom = LbLerp(0.15, 1.00, hud_scale);

            if (cam->view_mode == PVM_FrontView) {
                zoom_factor = 4094*scale_by_zoom;
                deltay = (zoom_factor << 7 >> 13) * units_per_pixel_ui / 16;
                height = ((2 * (71 * zoom_factor) >> 13) * units_per_pixel_ui + 8) / 16;
            } else {
                zoom_factor = camera_zoom;
                deltay = (zoom_factor << 7 >> 13);
                height = (2 * (71 * zoom_factor) >> 13) + 8;
            }

            LbDrawBox(rflg->x,
                      rflg->y - deltay,
                      ((4*scale_by_zoom) * units_per_pixel_ui + 8) / 16,
                      height,
                      colours[3][1][0]);
            LbDrawBox(rflg->x + (2*scale_by_zoom) * (units_per_pixel_ui) / 16,
                      rflg->y - deltay,
                      ((2*scale_by_zoom) * units_per_pixel_ui + 8) / 16,
                      height,
                      colours[1][0][0]);
        }
    }
}

/**
 * Selects index of a sprite used to show creature health flower.
 * @param thing
 */
unsigned short choose_health_sprite(const struct Thing* thing)
{
    struct CreatureControl *cctrl;
    cctrl = creature_control_get_from_thing(thing);
    HitPoints health;
    HitPoints maxhealth;
    health = thing->health;
    maxhealth = cctrl->max_health;

    if ((maxhealth <= 0) || (health <= 0))
    {
        return get_player_colored_button_sprite_idx(GBS_creature_flower_health_r1,thing->owner);
    } else
    if (health >= maxhealth)
    {
        return get_player_colored_button_sprite_idx(GBS_creature_flower_health_r1,thing->owner) - 7;
    } else
    {
        return get_player_colored_button_sprite_idx(GBS_creature_flower_health_r1,thing->owner) - (8 * health / maxhealth);
    }
}

static RoomKind creature_activity_room(const struct Thing *thing, const struct CreatureControl *control,
    const struct CreatureStateConfig *state)
{
    const CrtrStateId id = state - game.conf.crtr_conf.states;
    RoomRole roles = RoRoF_None;
    switch (id)
    {
    case CrSt_CreatureWantsAHome:
    case CrSt_CreatureChooseRoomForLairSite:
    case CrSt_CreatureAtNewLair:
    case CrSt_CreatureChangeLair:
    case CrSt_CreatureAtChangedLair:
    case CrSt_PersonSulkHeadForLair:
    case CrSt_PersonSulkAtLair:
    case CrSt_AtLairToSleep:
        roles = RoRoF_LairStorage;
        break;
    case CrSt_CreatureToGarden:
    case CrSt_CreatureEatingAtGarden:
        roles = RoRoF_FoodStorage;
        break;
    case CrSt_CreatureWantsSalary:
        roles = RoRoF_GoldStorage;
        break;
    default:
        for (int job = 1; job < game.conf.crtr_conf.jobs_count; ++job)
        {
            const struct CreatureJobConfig *config = &game.conf.crtr_conf.jobs[job];
            if (config->initial_crstate == id || config->continue_crstate == id)
                roles |= config->room_role;
        }
        break;
    }
    if (roles == RoRoF_None)
        return RoK_NONE;

    const struct Room *candidates[] = {
        room_get(control->work_room_id),
        room_get(control->target_room_id),
        get_room_thing_is_on(thing),
        (roles & (RoRoF_LairStorage | RoRoF_CrHealSleep)) != 0 ? get_creature_lair_room(thing) : INVALID_ROOM,
    };
    for (unsigned int i = 0; i < sizeof(candidates) / sizeof(candidates[0]); ++i)
    {
        if (room_exists(candidates[i]) && room_role_matches(candidates[i]->kind, roles))
            return candidates[i]->kind;
    }
    return find_first_roomkind_with_role(roles);
}

void fill_status_sprite_indexes(struct Thing *thing, struct CreatureControl *cctrl, short *health_spridx,
                                short *state_spridx, short *anger_spridx, RoomKind *room_kind)
{
    (*health_spridx) = choose_health_sprite(thing);
    if (is_my_player_number(thing->owner))
    {
        RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
        if (get_gameturn() - cctrl->thought_bubble_last_turn_drawn == 1)
        {
            if (cctrl->thought_bubble_display_timer < 40) {
                cctrl->thought_bubble_display_timer++;
            }
        } else {
            if (get_gameturn() - cctrl->thought_bubble_last_turn_drawn > 1) {
                cctrl->thought_bubble_display_timer = 0;
            }
        }
        cctrl->thought_bubble_last_turn_drawn = get_gameturn();
        if (cctrl->thought_bubble_display_timer >= 40)
        {
            struct CreatureStateConfig *stati;
            stati = get_creature_state_with_task_completion(thing);
            if (!stati->blocks_all_state_changes)
            {
                if (creature_under_spell_effect(thing, CSAfF_MadKilling))
                {
                    stati = &game.conf.crtr_conf.states[CrSt_MadKillingPsycho];
                }
                else if (anger_is_creature_livid(thing))
                {
                    stati = &game.conf.crtr_conf.states[CrSt_CreatureLeavingDungeon];
                }
                else if (creature_is_called_to_arms(thing))
                {
                    stati = &game.conf.crtr_conf.states[CrSt_ArriveAtCallToArms];
                }
                else if (creature_is_at_alarm(thing))
                {
                    stati = &game.conf.crtr_conf.states[CrSt_ArriveAtAlarm];
                }
                else if (anger_is_creature_angry(thing))
                {
                    stati = &game.conf.crtr_conf.states[CrSt_PersonSulkAtLair];
                }
                else if (hunger_is_creature_hungry(thing))
                {
                    stati = &game.conf.crtr_conf.states[CrSt_CreatureArrivedAtGarden];
                }
                else if (creature_requires_healing(thing))
                {
                    stati = &game.conf.crtr_conf.states[CrSt_CreatureSleep];
                }
                else if (cctrl->paydays_owed)
                {
                    stati = &game.conf.crtr_conf.states[CrSt_CreatureWantsSalary];
                }
                if (stati->display_thought_bubble || thing_pointed_at == thing)
                {
                    (*state_spridx) = stati->sprite_idx;
                    *room_kind = creature_activity_room(thing, cctrl, stati);
                }
                switch (anger_get_creature_anger_type(thing))
                {
                case AngR_NotPaid:
                    if ((cctrl->paydays_owed <= 0) && (cctrl->paydays_advanced >= 0))
                    {
                        (*anger_spridx) = GBS_creature_states_angry;
                    }
                    else
                    {
                        (*anger_spridx) = GBS_creature_states_getgold;
                    }
                    break;
                case AngR_Hungry:
                    (*anger_spridx) = GBS_creature_states_hungry;
                    break;
                case AngR_NoLair:
                    (*anger_spridx) = GBS_creature_states_sleep;
                    break;
                case AngR_Other:
                    (*anger_spridx) = GBS_creature_states_angry;
                    break;
                default:
                    break;
                }
            }
        }
    }
}

void draw_status_sprites(long scrpos_x, long scrpos_y, struct Thing *thing)
{
    struct PlayerInfo *player = get_my_player();
    const struct Camera *cam = get_local_active_camera();
    if (cam == NULL)
    {
        return;
    }

    float scale_by_zoom;
    int base_size = creature_status_size * 256;
    const unsigned char view_type = get_local_view_type();
    if (view_type == PVT_MapScreen)
    {
        scale_by_zoom = 1;
    } else
    if ((view_type == PVT_CreatureContrl) || (view_type == PVT_CreaturePasngr))
    {
        return;
    } else
    {
        // 1st argument: the scale when fully zoomed out. 2nd argument: the scale at base level zoom.
        scale_by_zoom = LbLerp(0.15, 1.00, hud_scale);
    }

    unsigned short flg_mem;

    flg_mem = RendererGetDrawFlags();
    RendererSetDrawFlags(0);

    struct CreatureControl *cctrl;
    cctrl = creature_control_get_from_thing(thing);
    if ((cctrl->force_health_flower_hidden == true) || flag_is_set(get_creature_model_flags(thing), CMF_NoHealthFlower)) {
        RendererSetDrawFlags(flg_mem);
        return;
    }
    if (flag_is_set(game.mode_flags,MFlg_NoHeroHealthFlower))
    {
        if (local_state.local_thing_under_hand != thing->index) {
            cctrl->thought_bubble_last_turn_drawn = get_gameturn();
            if (cctrl->force_health_flower_displayed == false)
            {
                return;
            }
        }
        cctrl->thought_bubble_display_timer = 40;
    }

    short health_spridx;
    short state_spridx;
    signed short anger_spridx;

    anger_spridx = 0;
    health_spridx = 0;
    state_spridx = 0;
    RoomKind room_kind = RoK_NONE;

    CrtrExpLevel exp_level = min(cctrl->exp_level, 9);
    if (view_type != PVT_MapScreen)
    {
        fill_status_sprite_indexes(thing, cctrl, &health_spridx, &state_spridx, &anger_spridx, &room_kind);
    }

    int h_add;
    h_add = 0;
    int w;
    int h;
    const struct TbSprite *spr;
    int bs_units_per_px;
    const struct TbSprite *cloud = get_button_sprite(GBS_creature_states_cloud);
    const struct TbSprite *room_emblem = room_kind != RoK_NONE ? room_banner_icon(room_kind) : NULL;
    const struct TbSprite *state_emblem = state_spridx ? get_button_sprite_for_player(state_spridx, thing->owner) : NULL;
    const struct TbSprite *activity_slot = state_emblem != NULL && state_emblem->SHeight > 0 ? state_emblem : cloud;
    const TbBool show_activity = state_emblem != NULL || room_emblem != NULL;
    bs_units_per_px = units_per_pixel_ui * 2 * scale_by_zoom;

    if (cam->view_mode == PVM_FrontView)
    {
        float flower_distance = 1280; // Higher number means flower is further away from creature.
        scrpos_y -= (int)((flower_distance / cloud->SHeight) * ((float)camera_zoom / FRONTVIEW_CAMERA_ZOOM_MAX));
    }

    if (show_activity || anger_spridx)
    {
        w = (base_size * cloud->SWidth * bs_units_per_px / 16) >> 13;
        h = (base_size * cloud->SHeight * bs_units_per_px / 16) >> 13;
        LbSpriteDrawScaled(scrpos_x - w / 2, scrpos_y - h, cloud, w, h);
    }

    RendererClearDrawFlags(Lb_SPRITE_TRANSPAR8);
    RendererClearDrawFlags(Lb_SPRITE_TRANSPAR4);
    if (((get_gameturn() % (8 * gui_blink_rate)) < 4 * gui_blink_rate) && (anger_spridx > 0))
    {
        spr = get_button_sprite(anger_spridx);
        w = (base_size * spr->SWidth * bs_units_per_px / 16) >> 13;
        h = (base_size * spr->SHeight * bs_units_per_px / 16) >> 13;
        const struct TbSprite *anger_emblem = creature_state_icon(anger_spridx);
        if (anger_emblem != NULL)
        {
            const int size = min(w, h);
            LbSpriteDrawScaled(scrpos_x - size / 2, scrpos_y - (h + size) / 2, anger_emblem, size, size);
        }
        else
            LbSpriteDrawScaled(scrpos_x - w / 2, scrpos_y - h, spr, w, h);
    }
    else if (show_activity)
    {
        w = (base_size * activity_slot->SWidth * bs_units_per_px / 16) >> 13;
        h = (base_size * activity_slot->SHeight * bs_units_per_px / 16) >> 13;
        // Room work shows the room's emblem; other activities use the Keeper Nexus state emblems.
        const struct TbSprite *emblem = room_emblem != NULL ? room_emblem : creature_state_icon(state_spridx);
        if (emblem != NULL)
        {
            const int size = min(w, h);
            LbSpriteDrawScaled(scrpos_x - size / 2, scrpos_y - (h + size) / 2, emblem, size, size);
        }
        else
            LbSpriteDrawScaled(scrpos_x - w / 2, scrpos_y - h, state_emblem, w, h);
    }
    // Keep the health flower in place when the bubble alternates between activity and anger.
    if (show_activity || anger_spridx)
    {
        spr = show_activity ? activity_slot : get_button_sprite(anger_spridx);
        h_add = (base_size * spr->SHeight * bs_units_per_px / 16) >> 13;
    }

    if (local_hand_shows_flash(thing, LocalHandFlash_HealthFlower) && (health_spridx > 0) && ((get_gameturn() % (2 * gui_blink_rate)) >= gui_blink_rate)) {
        int flash_color = get_player_color_idx(thing->owner);
        if (flash_color == PLAYER_NEUTRAL)
        {
            flash_color = (get_gameturn() % (4 * neutral_flash_rate)) / neutral_flash_rate;
        }
        spr = get_button_sprite_for_player(health_spridx, thing->owner);
        w = (base_size * spr->SWidth * bs_units_per_px / 16) >> 13;
        h = (base_size * spr->SHeight * bs_units_per_px / 16) >> 13;
        LbSpriteDrawScaledOneColour(scrpos_x - w / 2, scrpos_y - h - h_add, spr, w, h, player_flash_colours[flash_color]);
    }
    else
    {
        // Determine if the creature is under the player's hand (being hovered over).
        TbBool is_thing_under_hand = (local_state.local_thing_under_hand == thing->index);
        // Check if the creature is an enemy and is visible.
        TbBool is_enemy_and_visible = players_are_enemies(player->id_number, thing->owner) && !creature_is_invisible(thing);
        // Check if the creature belongs to the player, is hurt but not unconscious.
        TbBool is_owned_and_hurt = false;
        // Check if the creature belongs to an ally.
        TbBool is_allied = false;
        TbBool should_drag_to_lair = false;
        TbBool is_zombie_player = !flag_is_set(get_player(thing->owner)->allocflags, PlaF_Allocated);
        TbBool forced_visible = cctrl->force_health_flower_displayed;
        if (!is_enemy_and_visible)
        {
            is_owned_and_hurt = creature_would_benefit_from_healing(thing) && !creature_is_being_unconscious(thing) && (player->id_number == thing->owner);
            is_allied = players_are_mutual_allies(player->id_number, thing->owner) && (player->id_number != thing->owner);
            should_drag_to_lair = creature_is_being_unconscious(thing) && (player->id_number == thing->owner)
            // Check if the creature has a lair room or can heal in a lair.
            && ((game.conf.rules[thing->owner].workers.drag_to_lair == 1 && !room_is_invalid(get_creature_lair_room(thing)))
            // Or check if the creature can have lair and heal in it.
            || (game.conf.rules[thing->owner].workers.drag_to_lair == 2 && creature_can_do_healing_sleep(thing)));
        }
        // Check if the creature is in combat.
        TbBool is_in_combat = (cctrl->combat_flags != 0);
        // Check if the creature has a lair.
        TbBool has_lair = (thing->lair.spr_size > 0);
        // Determine if the current view is the schematic top-down map view.
        TbBool is_parchment_map_view = (view_type == PVT_MapScreen);
        if ((forced_visible)
        || (is_thing_under_hand)
        || (is_enemy_and_visible)
        || (is_owned_and_hurt)
        || (is_allied)
        || (is_zombie_player)
        || (thing->owner == PLAYER_NEUTRAL)
        // If drag_to_lair rule is active.
        || (should_drag_to_lair)
        || (is_in_combat)
        || (has_lair)
        || (is_parchment_map_view))
        {
            if (health_spridx > 0)
            {
                spr = get_button_sprite_for_player(health_spridx, thing->owner);
                w = (base_size * spr->SWidth * bs_units_per_px / 16) >> 13;
                h = (base_size * spr->SHeight * bs_units_per_px / 16) >> 13;
                LbSpriteDrawScaled(scrpos_x - w / 2, scrpos_y - h - h_add, spr, w, h);
            }
            spr = get_button_sprite(GBS_creature_flower_level_01 + exp_level);
            w = (base_size * spr->SWidth * bs_units_per_px / 16) >> 13;
            h = (base_size * spr->SHeight * bs_units_per_px / 16) >> 13;
            LbSpriteDrawScaled(scrpos_x - w / 2, scrpos_y - h - h_add, spr, w, h);
        }
    }
    RendererSetDrawFlags(flg_mem);
}

void draw_iso_only_fastview_mapwho(struct Camera *cam, struct BucketKindJontySprite *spr)
{
    if (cam->view_mode == PVM_FrontView)
      draw_fastview_mapwho(cam, spr);
}

#define ROOM_FLAG_PROGRESS_BAR_WIDTH 10
static void draw_room_flag_top(long x, long y, int units_per_px, const struct Room *room)
{
    unsigned long flg_mem;
    flg_mem = RendererGetDrawFlags();
    int bar_fill;
    int bar_empty;
    const struct TbSprite *spr;
    int ps_units_per_px;
    spr = get_panel_sprite(GPS_rpanel_room_ensign_filled);
    ps_units_per_px = 36*units_per_px/spr->SHeight;
    LbSpriteDrawScaled(x, y, spr, spr->SWidth * ps_units_per_px / 16, spr->SHeight * ps_units_per_px / 16);
    struct RoomConfigStats *roomst;
    roomst = get_room_kind_stats(room->kind);
    int barpos_x;
    barpos_x = x + spr->SWidth * ps_units_per_px / 16 - (8 * units_per_px - 8) / 16;
    const struct TbSprite *emblem = room_banner_icon(room->kind);
    if (emblem != NULL)
    {
        const int size = max(1, 25 * units_per_px / 16);
        LbSpriteDrawScaled(x + units_per_px / 16, y + 5 * units_per_px / 16, emblem, size, size);
    }
    else
    {
        spr = get_panel_sprite(roomst->medsym_sprite_idx);
        LbSpriteDrawResized(x - 2*units_per_px/16, y - 4*units_per_px/16, ps_units_per_px, spr);
    }
    bar_fill = ROOM_FLAG_PROGRESS_BAR_WIDTH;
    bar_empty = 0;
    if (room->slabs_count > 0)
    {
        bar_fill = ROOM_FLAG_PROGRESS_BAR_WIDTH * room->health / compute_room_max_health(room->slabs_count, room->efficiency);
        bar_empty = ROOM_FLAG_PROGRESS_BAR_WIDTH - bar_fill;
    }
    int bar_width;
    int bar_height;
    bar_width = (2 * bar_empty * units_per_px + 8) / 16;
    // Compute height in a way which will assure covering whole bar area
    bar_height = (5 * units_per_px - 8) / 16;
    LbDrawBox(barpos_x - bar_width, y +  (8 * units_per_px + 8) / 16, bar_width, bar_height, colours[0][0][0]);
    bar_empty = 0;
    if (room->total_capacity > 0)
    {
        bar_fill = ROOM_FLAG_PROGRESS_BAR_WIDTH * room->used_capacity / room->total_capacity;
        bar_empty = ROOM_FLAG_PROGRESS_BAR_WIDTH - bar_fill;
    }
    bar_width = (2 * bar_empty * units_per_px + 8) / 16;
    LbDrawBox(barpos_x - bar_width, y + (16 * units_per_px + 8) / 16, bar_width, bar_height, colours[0][0][0]);
    bar_empty = 0;
    {
        bar_fill = ROOM_FLAG_PROGRESS_BAR_WIDTH * room->efficiency / ROOM_EFFICIENCY_MAX;
        bar_empty = ROOM_FLAG_PROGRESS_BAR_WIDTH - bar_fill;
    }
    bar_width = (2 * bar_empty * units_per_px + 8) / 16;
    LbDrawBox(barpos_x - bar_width, y + (24 * units_per_px + 8) / 16, bar_width, bar_height, colours[0][0][0]);
    RendererSetDrawFlags(flg_mem);
}
#undef ROOM_FLAG_PROGRESS_BAR_WIDTH

static int casino_sign_size(void)
{
    return max(16, (int)(units_per_pixel_ui * 2 * LbLerp(0.32, 1.0, hud_scale)));
}

RoomIndex casino_sign_at_screen(int x, int y)
{
    for (unsigned int i = casino_sign_count; i > 0; --i)
    {
        const struct CasinoSign *sign = &casino_signs[i - 1];
        if (abs(x - sign->x) <= sign->size / 2 && abs(y - sign->y) <= sign->size / 2)
            return sign->room;
    }
    return 0;
}

static void draw_casino_payout_sign(const struct BucketKindRoomFlag *flag, const struct Room *room)
{
    const int size = casino_sign_size();
    const int x = flag->x - size / 2, y = flag->y - size / 2;
    const TbPixel dark = colours[2][1][0];
    const TbPixel rim = room->casino_house_edge ? colours[15][11][5] : colours[6][13][9];
    const struct TbSprite *icon = casino_payout_icon(room->casino_house_edge);
    LbDrawBox(x + size / 2 - 2, y + size - 2, 5, size / 2, colours[8][4][1]);
    LbDrawBox(x, y, size, size, dark);
    LbDrawBox(x + 1, y + 1, size - 2, size - 2, rim);
    LbDrawBox(x + 3, y + 3, size - 6, size - 6, dark);
    if (icon != NULL)
        LbSpriteDrawScaled(x + 3, y + 3, icon, size - 6, size - 6);
}

void draw_engine_room_flag_top(struct BucketKindRoomFlag *rflg)
{
    RendererClearDrawFlags(Lb_SPRITE_FLIP_HORIZ);

    struct Room *room = room_get(rflg->lvl);
    if (!room_exists(room))
        return;
    if (room->kind == RoK_CASINO)
    {
        draw_casino_payout_sign(rflg, room);
        return;
    }
    if (!room_can_have_ensign(room->kind))
        return;
    const struct Camera *cam = get_local_active_camera();

    if (
        cam->view_mode == PVM_IsoWibbleView ||
        cam->view_mode == PVM_FrontView ||
        cam->view_mode == PVM_IsoStraightView
    ) {
        if (settings.roomflags_on)
        {
            int top_of_pole_offset, zoom_factor;
            // 1st argument: the scale when fully zoomed out. 2nd argument: the scale at base level zoom
            float scale_by_zoom = LbLerp(0.15, 1.00, hud_scale);

            if (cam->view_mode == PVM_FrontView) {
                zoom_factor = (4094*scale_by_zoom);
                top_of_pole_offset = (zoom_factor << 7 >> 13) * (units_per_pixel_ui)/16;
            } else {
                zoom_factor = camera_zoom;
                top_of_pole_offset = (zoom_factor << 7 >> 13);
            }
            draw_room_flag_top(rflg->x, rflg->y - top_of_pole_offset, (units_per_pixel_ui *scale_by_zoom), room);
        }
    }
}

static void draw_stripey_line(long x1,long y1,long x2,long y2,unsigned char line_color)
{
    if ((x1 == x2) && (y1 == y2)) return; // todo if distance is 0, provide a red square

    // get the 4 least significant bits of get_gameturn(), to loop through the starting index of the color array, using numbers 0-15.
    unsigned char color_index = get_gameturn() & 0xf;

    // get engine window width and height
    long relative_window_width = ((local_state.engine_window_width * 256) / (pixel_size * 256)) - 1;
    long relative_window_height = ((local_state.engine_window_height * 256) / (pixel_size * 256)) - 1;

    // Bresenham’s Line Drawing Algorithm - handles all octants
    // A and B are relative, and are set to be either X (shallow curves) or Y (steep curves).
    // A1 and A2, and B1 and B2, are swapped when the line is directed towards -1 X/Y.
    // A and B are incremented, apart from when the slope of the lines goes from 0 to -1 in A, where B will decrement instead
    int32_t distance_a, distance_b, a, b, a1, b1, a2, b2, relative_window_a, relative_window_b, remainder, remainder_limit;
    int32_t *x_coord, *y_coord; // Maintain a reference to the actual X/Y coordinates, even after swapping A and B

    if (abs(y2 - y1) < abs(x2 - x1))
    {
        x_coord = &a;
        y_coord = &b;
        relative_window_a = relative_window_width;
        relative_window_b = relative_window_height;
        if (x1 < x2)
        {
            a1 = x1;
            b1 = y1;
            a2 = x2;
            b2 = y2;
        }
        else // Swap n1 with n2
        {
            a1 = x2;
            b1 = y2;
            a2 = x1;
            b2 = y1;
            color_index = 0xf - color_index; // invert the color index
        }
    }
    else // Reverse X and Y
    {
        x_coord = &b;
        y_coord = &a;
        relative_window_a = relative_window_height;
        relative_window_b = relative_window_width;
        if (y1 < y2)
        {
            a1 = y1;
            b1 = x1;
            a2 = y2;
            b2 = x2;
        }
        else // Swap n1 with n2
        {
            a1 = y2;
            b1 = x2;
            a2 = y1;
            b2 = x1;
            color_index = 0xf - color_index; // invert the color index
        }
    }

    distance_a = a2 - a1;
    distance_b = b2 - b1;

    if (distance_b == 0)
    {
        if ((b1 < 0) || (b1 > relative_window_b))
        {
            return; // line is off the screen
        }
    }
    if (distance_a == 0)
    {
        if ((a1 < 0) || (a1 > relative_window_a))
        {
            return; // line is off the screen
        }
    }

    long start_b_dist_from_window = 0 - b1; // For window clipping
    long end_b_dist_from_window = b2 - relative_window_b; // For window clipping

    // Handle going towards 0 in B (i.e. B counts down, not up)
    long b_increment = 1;
    if (distance_b < 0)
    {
        b_increment = -1;
        distance_b = -distance_b;
        start_b_dist_from_window = b1 - relative_window_b;
        end_b_dist_from_window = 0 - b2;
    }

    // Clip line within engine_window
    remainder_limit = (distance_b+1)/2;
    // Find starting A coord
    if (distance_b == 0)
    {
        remainder = 0;
    }
    else
    {
        remainder = start_b_dist_from_window * distance_a % distance_b;
    }
    long min_a_start = 0;
    if ((b1 < 0 || b1 > relative_window_b))
    {
        min_a_start = a1 + ( (start_b_dist_from_window) * distance_a / distance_b );
        if (remainder >= remainder_limit)
        {
            min_a_start++;
        }
        min_a_start = max(min_a_start, 0);
    }
    long a_start = max(a1, min_a_start);
    // Find ending A coord
    if (distance_b == 0)
    {
        remainder = 0;
    }
    else
    {
        remainder = end_b_dist_from_window * distance_a % distance_b;
    }
    long max_a_end = relative_window_a;
    if (b2 < 0 || b2 > relative_window_b)
    {
        max_a_end = a2 - ( (end_b_dist_from_window) * distance_a / distance_b );
        if (remainder >= remainder_limit)
        {
            max_a_end--;
        }
        max_a_end = min(max_a_end, relative_window_a);

    }
    long a_end = min(a2, max_a_end);
    // Find starting B coord
    remainder_limit = (distance_a+1)/2;
    if (distance_a == 0)
    {
        remainder = 0;
    }
    else
    {
        remainder = (a_start - a1) * distance_b % distance_a; // initialise remainder for loop
    }
    long b_start =  (distance_a == 0) ? b1 : b1 + ( b_increment * (a_start - a1) * distance_b / distance_a );
    if (remainder >= remainder_limit)
    {
        remainder -= distance_a;
        b_start += b_increment;
    }
    b = b_start;

    // A hack-fix to ensure that pixels are always drawn on screen. Otherwise when zoomed in, pixels have trouble being drawn in the bottom right corner
    relative_window_a = RendererScreenWidth();
    relative_window_b = RendererScreenHeight();

    // Set up parameters before starting the drawing loop
    float custom_line_box_size = line_box_size / 100.0;
    int line_thickness = max(1, (custom_line_box_size * units_per_pixel_best / 16.0) );

    // Make the line slightly thinner when zoomed out
    line_thickness = LbLerp(line_thickness, 1, 1.0-hud_scale);

    int put_pixels_left = line_thickness/2; // Allocate half of the thickness to the left

    TbBool isHorizontal = abs(x2 - x1) >= abs(y2 - y1); // Check if line is more horizontal than vertical, helps with the "pixel-art look".
    int temp_x, temp_y;
    float color_animation_position = color_index;
    // Main loop to draw the line
    for (a = a_start; a <= a_end; a++) {

        //if ((a < 0) || (a > relative_window_a) || (b < 0) || (b > relative_window_b))
        //{
        //    Temporary Error message, this should never appear in the log, but if it does, then the line must have been clipped incorrectly
        //    WARNMSG("draw_stripey_line: Pixel rendered outside engine window. X: %d, Y: %d, window_width: %d, window_height %d, A1: %d, A2 %d, B1 %d, B2 %d, a_start: %d, a_end: %d, b_start: %d, rWA: %d", *x_coord, *y_coord, relative_window_width, relative_window_height, a1, a2, b1, b2, a_start, a_end, b_start, relative_window_a);
        //}
        color_animation_position += LbLerp(1.0, 4.0, 1.0-hud_scale) * (16.0/units_per_pixel_best);
        if (color_animation_position >= 16.0) {
            color_animation_position -= 16.0;
        }
        color_index = max(0, (int)color_animation_position);

        if (isHorizontal) {
            temp_x = *x_coord;
            temp_y = *y_coord - put_pixels_left;
            if ((temp_x >= 0) && (temp_x < relative_window_a)) {
                long box_y0 = max(temp_y, 0L);
                long box_y1 = min(temp_y + line_thickness, relative_window_b);
                if (box_y1 > box_y0)
                    LbDrawBox(temp_x, box_y0, 1, box_y1 - box_y0, colored_stripey_lines[line_color].stripey_line_color_array[color_index]);
            }
        } else {
            temp_x = *x_coord - put_pixels_left;
            temp_y = *y_coord;
            if ((temp_y >= 0) && (temp_y < relative_window_b)) {
                long box_x0 = max(temp_x, 0L);
                long box_x1 = min(temp_x + line_thickness, relative_window_a);
                if (box_x1 > box_x0)
                    LbDrawBox(box_x0, temp_y, box_x1 - box_x0, 1, colored_stripey_lines[line_color].stripey_line_color_array[color_index]);
            }
        }

        if (remainder >= remainder_limit) {
            b += b_increment;
            remainder -= distance_a;
        }
        remainder += distance_b;
    }
}

void draw_clipped_line(long x1, long y1, long x2, long y2, TbPixel color)
{
    if ((x1 >= 0) || (x2 >= 0))
    {
      if ((y1 >= 0) || (y2 >= 0))
      {
        if ((x1 < local_state.engine_window_width) || (x2 < local_state.engine_window_width))
        {
          if ((y1 < local_state.engine_window_height) || (y2 < local_state.engine_window_height))
          {
            draw_stripey_line(x1, y1, x2, y2, color);
          }
        }
      }
    }
}

static void draw_subdivided_near_polygon(struct BucketKindPolygonNearFP *polygon_data)
{
    struct XYZ coord_a;
    struct XYZ coord_b;
    struct XYZ coord_c;
    struct XYZ coord_d;
    struct XYZ coord_e;
    struct PolyPoint point_a;
    struct PolyPoint point_b;
    struct PolyPoint point_c;
    struct PolyPoint point_d;
    struct PolyPoint point_e;
    struct PolyPoint point_f;
    struct PolyPoint point_g;
    struct PolyPoint point_h;
    struct PolyPoint point_i;
    struct PolyPoint point_j;
    struct PolyPoint point_k;
    struct PolyPoint point_l;
    vec_map = block_ptrs[polygon_data->block];
    switch (polygon_data->subtype)
    {
    case 0:
        vec_mode = VM_QuadTextured;
        draw_gpoly(&polygon_data->vertex_first,&polygon_data->vertex_second,&polygon_data->vertex_third);
        break;
    case 1:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        point_a.S = (polygon_data->vertex_second.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_a, &point_a);
        draw_gpoly(&polygon_data->vertex_first, &point_a, &polygon_data->vertex_third);
        draw_gpoly(&point_a, &polygon_data->vertex_second, &polygon_data->vertex_third);
        break;
    case 2:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_a.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        point_a.S = (polygon_data->vertex_third.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_a, &point_a);
        draw_gpoly(&polygon_data->vertex_first, &polygon_data->vertex_second, &point_a);
        draw_gpoly(&polygon_data->vertex_first, &point_a, &polygon_data->vertex_third);
        break;
    case 3:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_a.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_a.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        point_a.S = (polygon_data->vertex_third.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_a, &point_a);
        draw_gpoly(&polygon_data->vertex_first, &polygon_data->vertex_second, &point_a);
        draw_gpoly(&point_a, &polygon_data->vertex_second, &polygon_data->vertex_third);
        break;
    case 4:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        point_a.S = (polygon_data->vertex_second.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        point_b.S = (polygon_data->vertex_third.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        point_c.S = (polygon_data->vertex_third.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_c, &point_c);
        draw_gpoly(&polygon_data->vertex_first, &point_a, &point_c);
        draw_gpoly(&point_a, &polygon_data->vertex_second, &point_b);
        draw_gpoly(&point_a, &point_b, &point_c);
        draw_gpoly(&point_c, &point_b, &polygon_data->vertex_third);
        break;
    case 5:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        point_a.S = (polygon_data->vertex_second.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (coord_a.x + polygon_data->coordinate_first.x) >> 1;
        coord_b.y = (coord_a.y + polygon_data->coordinate_first.y) >> 1;
        coord_b.z = (coord_a.z + polygon_data->coordinate_first.z) >> 1;
        point_b.U = (point_a.U + polygon_data->vertex_first.U) >> 1;
        point_b.V = (point_a.V + polygon_data->vertex_first.V) >> 1;
        point_b.S = (point_a.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (coord_a.x + polygon_data->coordinate_second.x) >> 1;
        coord_c.y = (coord_a.y + polygon_data->coordinate_second.y) >> 1;
        coord_c.z = (coord_a.z + polygon_data->coordinate_second.z) >> 1;
        point_c.U = (point_a.U + polygon_data->vertex_second.U) >> 1;
        point_c.V = (point_a.V + polygon_data->vertex_second.V) >> 1;
        point_c.S = (point_a.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_c, &point_c);
        draw_gpoly(&polygon_data->vertex_first, &point_b, &polygon_data->vertex_third);
        draw_gpoly(&point_b, &point_a, &polygon_data->vertex_third);
        draw_gpoly(&point_a, &point_c, &polygon_data->vertex_third);
        draw_gpoly(&point_c, &polygon_data->vertex_second, &polygon_data->vertex_third);
        break;
    case 6:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_a.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        point_a.S = (polygon_data->vertex_third.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (coord_a.x + polygon_data->coordinate_second.x) >> 1;
        coord_b.y = (coord_a.y + polygon_data->coordinate_second.y) >> 1;
        coord_b.z = (coord_a.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (point_a.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (point_a.V + polygon_data->vertex_second.V) >> 1;
        point_b.S = (point_a.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (coord_a.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (coord_a.y + polygon_data->coordinate_third.y) >> 1;
        coord_c.z = (coord_a.z + polygon_data->coordinate_third.z) >> 1;
        point_c.U = (point_a.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (point_a.V + polygon_data->vertex_third.V) >> 1;
        point_c.S = (point_a.S + polygon_data->vertex_third.S) >> 1;
        perspective(&coord_c, &point_c);
        draw_gpoly(&polygon_data->vertex_first, &polygon_data->vertex_second, &point_b);
        draw_gpoly(&polygon_data->vertex_first, &point_b, &point_a);
        draw_gpoly(&polygon_data->vertex_first, &point_a, &point_c);
        draw_gpoly(&polygon_data->vertex_first, &point_c, &polygon_data->vertex_third);
        break;
    case 7:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_a.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_a.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        point_a.S = (polygon_data->vertex_third.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (coord_a.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (coord_a.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (coord_a.z + polygon_data->coordinate_third.z) >> 1;
        point_b.U = (point_a.U + polygon_data->vertex_third.U) >> 1;
        point_b.V = (point_a.V + polygon_data->vertex_third.V) >> 1;
        point_b.S = (point_a.S + polygon_data->vertex_third.S) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (coord_a.x + polygon_data->coordinate_first.x) >> 1;
        coord_c.y = (coord_a.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (coord_a.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (point_a.U + polygon_data->vertex_first.U) >> 1;
        point_c.V = (point_a.V + polygon_data->vertex_first.V) >> 1;
        point_c.S = (point_a.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_c, &point_c);
        draw_gpoly(&polygon_data->vertex_second, &polygon_data->vertex_third, &point_b);
        draw_gpoly(&polygon_data->vertex_second, &point_b, &point_a);
        draw_gpoly(&polygon_data->vertex_second, &point_a, &point_c);
        draw_gpoly(&polygon_data->vertex_second, &point_c, &polygon_data->vertex_first);
        break;
    case 8:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        point_a.S = (polygon_data->vertex_second.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        point_b.S = (polygon_data->vertex_third.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        point_c.S = (polygon_data->vertex_third.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_c, &point_c);
        coord_d.x = (coord_a.x + polygon_data->coordinate_first.x) >> 1;
        coord_d.y = (coord_a.y + polygon_data->coordinate_first.y) >> 1;
        coord_d.z = (coord_a.z + polygon_data->coordinate_first.z) >> 1;
        point_d.U = (point_a.U + polygon_data->vertex_first.U) >> 1;
        point_d.V = (point_a.V + polygon_data->vertex_first.V) >> 1;
        point_d.S = (point_a.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_d, &point_d);
        coord_e.x = (coord_a.x + polygon_data->coordinate_second.x) >> 1;
        coord_e.y = (coord_a.y + polygon_data->coordinate_second.y) >> 1;
        coord_e.z = (coord_a.z + polygon_data->coordinate_second.z) >> 1;
        point_e.U = (point_a.U + polygon_data->vertex_second.U) >> 1;
        point_e.V = (point_a.V + polygon_data->vertex_second.V) >> 1;
        point_e.S = (point_a.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_e, &point_e);
        draw_gpoly(&polygon_data->vertex_first, &point_d, &point_c);
        draw_gpoly(&point_d, &point_a, &point_c);
        draw_gpoly(&point_a, &point_e, &point_b);
        draw_gpoly(&point_e, &polygon_data->vertex_second, &point_b);
        draw_gpoly(&point_a, &point_b, &point_c);
        draw_gpoly(&point_c, &point_b, &polygon_data->vertex_third);
        break;
    case 9:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        point_a.S = (polygon_data->vertex_second.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        point_b.S = (polygon_data->vertex_third.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        point_c.S = (polygon_data->vertex_third.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_c, &point_c);
        coord_d.x = (coord_b.x + polygon_data->coordinate_second.x) >> 1;
        coord_d.y = (coord_b.y + polygon_data->coordinate_second.y) >> 1;
        coord_d.z = (coord_b.z + polygon_data->coordinate_second.z) >> 1;
        point_d.U = (point_b.U + polygon_data->vertex_second.U) >> 1;
        point_d.V = (point_b.V + polygon_data->vertex_second.V) >> 1;
        point_d.S = (point_b.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_d, &point_d);
        coord_e.x = (coord_b.x + polygon_data->coordinate_third.x) >> 1;
        coord_e.y = (coord_b.y + polygon_data->coordinate_third.y) >> 1;
        coord_e.z = (coord_b.z + polygon_data->coordinate_third.z) >> 1;
        point_e.U = (point_b.U + polygon_data->vertex_third.U) >> 1;
        point_e.V = (point_b.V + polygon_data->vertex_third.V) >> 1;
        point_e.S = (point_b.S + polygon_data->vertex_third.S) >> 1;
        perspective(&coord_e, &point_e);
        draw_gpoly(&polygon_data->vertex_first, &point_a, &point_c);
        draw_gpoly(&point_a, &point_b, &point_c);
        draw_gpoly(&point_a, &polygon_data->vertex_second, &point_d);
        draw_gpoly(&point_a, &point_d, &point_b);
        draw_gpoly(&point_c, &point_b, &point_e);
        draw_gpoly(&point_c, &point_e, &polygon_data->vertex_third);
        break;
    case 10:
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        point_a.S = (polygon_data->vertex_second.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        point_b.S = (polygon_data->vertex_third.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        point_c.S = (polygon_data->vertex_third.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_c, &point_c);
        coord_d.x = (coord_c.x + polygon_data->coordinate_third.x) >> 1;
        coord_d.y = (coord_c.y + polygon_data->coordinate_third.y) >> 1;
        coord_d.z = (coord_c.z + polygon_data->coordinate_third.z) >> 1;
        point_d.U = (point_c.U + polygon_data->vertex_third.U) >> 1;
        point_d.V = (point_c.V + polygon_data->vertex_third.V) >> 1;
        point_d.S = (point_c.S + polygon_data->vertex_third.S) >> 1;
        perspective(&coord_d, &point_d);
        coord_e.x = (coord_c.x + polygon_data->coordinate_first.x) >> 1;
        coord_e.y = (coord_c.y + polygon_data->coordinate_first.y) >> 1;
        coord_e.z = (coord_c.z + polygon_data->coordinate_first.z) >> 1;
        point_e.U = (point_c.U + polygon_data->vertex_first.U) >> 1;
        point_e.V = (point_c.V + polygon_data->vertex_first.V) >> 1;
        point_e.S = (point_c.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_e, &point_e);
        draw_gpoly(&point_a, &polygon_data->vertex_second, &point_b);
        draw_gpoly(&point_a, &point_b, &point_c);
        draw_gpoly(&polygon_data->vertex_first, &point_a, &point_e);
        draw_gpoly(&point_e, &point_a, &point_c);
        draw_gpoly(&point_c, &point_b, &point_d);
        draw_gpoly(&point_d, &point_b, &polygon_data->vertex_third);
        break;
    case 11: // Flickers in 1st person (before flicker_fix() was applied)
        vec_mode = VM_QuadTextured;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        point_a.S = (polygon_data->vertex_second.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        point_b.S = (polygon_data->vertex_third.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        point_c.S = (polygon_data->vertex_third.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_c, &point_c);
        coord_d.x = (coord_a.x + polygon_data->coordinate_first.x) >> 1;
        coord_d.y = (coord_a.y + polygon_data->coordinate_first.y) >> 1;
        coord_d.z = (coord_a.z + polygon_data->coordinate_first.z) >> 1;
        point_d.U = (point_a.U + polygon_data->vertex_first.U) >> 1;
        point_d.V = (point_a.V + polygon_data->vertex_first.V) >> 1;
        point_d.S = (point_a.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_d, &point_d);
        coord_e.x = (coord_a.x + polygon_data->coordinate_second.x) >> 1;
        coord_e.y = (coord_a.y + polygon_data->coordinate_second.y) >> 1;
        coord_e.z = (coord_a.z + polygon_data->coordinate_second.z) >> 1;
        point_e.U = (point_a.U + polygon_data->vertex_second.U) >> 1;
        point_e.V = (point_a.V + polygon_data->vertex_second.V) >> 1;
        point_e.S = (point_a.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_e, &point_e);
        coord_d.x = (coord_b.x + polygon_data->coordinate_second.x) >> 1;
        coord_d.y = (coord_b.y + polygon_data->coordinate_second.y) >> 1;
        coord_d.z = (coord_b.z + polygon_data->coordinate_second.z) >> 1;
        point_f.U = (point_b.U + polygon_data->vertex_second.U) >> 1;
        point_f.V = (point_b.V + polygon_data->vertex_second.V) >> 1;
        point_f.S = (point_b.S + polygon_data->vertex_second.S) >> 1;
        perspective(&coord_d, &point_f);
        coord_e.x = (coord_b.x + polygon_data->coordinate_third.x) >> 1;
        coord_e.y = (coord_b.y + polygon_data->coordinate_third.y) >> 1;
        coord_e.z = (coord_b.z + polygon_data->coordinate_third.z) >> 1;
        point_g.U = (point_b.U + polygon_data->vertex_third.U) >> 1;
        point_g.V = (point_b.V + polygon_data->vertex_third.V) >> 1;
        point_g.S = (point_b.S + polygon_data->vertex_third.S) >> 1;
        perspective(&coord_e, &point_g);
        coord_d.x = (coord_c.x + polygon_data->coordinate_third.x) >> 1;
        coord_d.y = (coord_c.y + polygon_data->coordinate_third.y) >> 1;
        coord_d.z = (coord_c.z + polygon_data->coordinate_third.z) >> 1;
        point_h.U = (point_c.U + polygon_data->vertex_third.U) >> 1;
        point_h.V = (point_c.V + polygon_data->vertex_third.V) >> 1;
        point_h.S = (point_c.S + polygon_data->vertex_third.S) >> 1;
        perspective(&coord_d, &point_h);
        coord_e.x = (coord_c.x + polygon_data->coordinate_first.x) >> 1;
        coord_e.y = (coord_c.y + polygon_data->coordinate_first.y) >> 1;
        coord_e.z = (coord_c.z + polygon_data->coordinate_first.z) >> 1;
        point_i.U = (point_c.U + polygon_data->vertex_first.U) >> 1;
        point_i.V = (point_c.V + polygon_data->vertex_first.V) >> 1;
        point_i.S = (point_c.S + polygon_data->vertex_first.S) >> 1;
        perspective(&coord_e, &point_i);
        coord_d.x = (coord_a.x + coord_c.x) >> 1;
        coord_d.y = (coord_a.y + coord_c.y) >> 1;
        coord_d.z = (coord_a.z + coord_c.z) >> 1;
        point_j.U = (point_a.U + point_c.U) >> 1;
        point_j.V = (point_a.V + point_c.V) >> 1;
        point_j.S = (point_a.S + point_c.S) >> 1;
        perspective(&coord_d, &point_j);
        coord_e.x = (coord_a.x + coord_b.x) >> 1;
        coord_e.y = (coord_a.y + coord_b.y) >> 1;
        coord_e.z = (coord_a.z + coord_b.z) >> 1;
        point_k.U = (point_a.U + point_b.U) >> 1;
        point_k.V = (point_a.V + point_b.V) >> 1;
        point_k.S = (point_a.S + point_b.S) >> 1;
        perspective(&coord_e, &point_k);
        coord_d.x = (coord_b.x + coord_c.x) >> 1;
        coord_d.y = (coord_b.y + coord_c.y) >> 1;
        coord_d.z = (coord_b.z + coord_c.z) >> 1;
        point_l.U = (point_b.U + point_c.U) >> 1;
        point_l.V = (point_b.V + point_c.V) >> 1;
        point_l.S = (point_b.S + point_c.S) >> 1;
        perspective(&coord_d, &point_l);
        draw_gpoly(&polygon_data->vertex_first, &point_d, &point_i);
        draw_gpoly(&point_d, &point_a, &point_j);
        draw_gpoly(&point_a, &point_e, &point_k);
        draw_gpoly(&point_e, &polygon_data->vertex_second, &point_f);
        draw_gpoly(&point_d, &point_j, &point_i);
        draw_gpoly(&point_a, &point_k, &point_j);
        draw_gpoly(&point_e, &point_f, &point_k);
        draw_gpoly(&point_i, &point_j, &point_c);
        draw_gpoly(&point_j, &point_k, &point_l);
        draw_gpoly(&point_k, &point_f, &point_b);
        draw_gpoly(&point_j, &point_l, &point_c);
        draw_gpoly(&point_k, &point_b, &point_l);
        draw_gpoly(&point_c, &point_l, &point_h);
        draw_gpoly(&point_l, &point_b, &point_g);
        draw_gpoly(&point_l, &point_g, &point_h);
        draw_gpoly(&point_h, &point_g, &polygon_data->vertex_third);
        break;
    case 12:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        trig(&polygon_data->vertex_first, &polygon_data->vertex_second, &polygon_data->vertex_third);
        break;
    case 13:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_a, &point_a);
        trig(&polygon_data->vertex_first, &point_a, &polygon_data->vertex_third);
        trig(&point_a, &polygon_data->vertex_second, &polygon_data->vertex_third);
        break;
    case 14:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_a.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_a, &point_a);
        trig(&polygon_data->vertex_first, &polygon_data->vertex_second, &point_a);
        trig(&polygon_data->vertex_first, &point_a, &polygon_data->vertex_third);
        break;
    case 15:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_a.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_a.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_a, &point_a);
        trig(&polygon_data->vertex_first, &polygon_data->vertex_second, &point_a);
        trig(&point_a, &polygon_data->vertex_second, &polygon_data->vertex_third);
        break;
    case 16:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_c, &point_c);
        trig(&polygon_data->vertex_first, &point_a, &point_c);
        trig(&point_a, &polygon_data->vertex_second, &point_b);
        trig(&point_a, &point_b, &point_c);
        trig(&point_c, &point_b, &polygon_data->vertex_third);
        break;
    case 17:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (coord_a.x + polygon_data->coordinate_first.x) >> 1;
        coord_b.y = (coord_a.y + polygon_data->coordinate_first.y) >> 1;
        coord_b.z = (coord_a.z + polygon_data->coordinate_first.z) >> 1;
        point_b.U = (point_a.U + polygon_data->vertex_first.U) >> 1;
        point_b.V = (point_a.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (coord_a.x + polygon_data->coordinate_second.x) >> 1;
        coord_c.y = (coord_a.y + polygon_data->coordinate_second.y) >> 1;
        coord_c.z = (coord_a.z + polygon_data->coordinate_second.z) >> 1;
        point_c.U = (point_a.U + polygon_data->vertex_second.U) >> 1;
        point_c.V = (point_a.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_c, &point_c);
        trig(&polygon_data->vertex_first, &point_b, &polygon_data->vertex_third);
        trig(&point_b, &point_a, &polygon_data->vertex_third);
        trig(&point_a, &point_c, &polygon_data->vertex_third);
        trig(&point_c, &polygon_data->vertex_second, &polygon_data->vertex_third);
        break;
    case 18:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_a.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (coord_a.x + polygon_data->coordinate_second.x) >> 1;
        coord_b.y = (coord_a.y + polygon_data->coordinate_second.y) >> 1;
        coord_b.z = (coord_a.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (point_a.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (point_a.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (coord_a.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (coord_a.y + polygon_data->coordinate_third.y) >> 1;
        coord_c.z = (coord_a.z + polygon_data->coordinate_third.z) >> 1;
        point_c.U = (point_a.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (point_a.V + polygon_data->vertex_third.V) >> 1;
        perspective(&coord_c, &point_c);
        trig(&polygon_data->vertex_first, &polygon_data->vertex_second, &point_b);
        trig(&polygon_data->vertex_first, &point_b, &point_a);
        trig(&polygon_data->vertex_first, &point_a, &point_c);
        trig(&polygon_data->vertex_first, &point_c, &polygon_data->vertex_third);
        break;
    case 19:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_a.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_a.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (coord_a.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (coord_a.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (coord_a.z + polygon_data->coordinate_third.z) >> 1;
        point_b.U = (point_a.U + polygon_data->vertex_third.U) >> 1;
        point_b.V = (point_a.V + polygon_data->vertex_third.V) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (coord_a.x + polygon_data->coordinate_first.x) >> 1;
        coord_c.y = (coord_a.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (coord_a.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (point_a.U + polygon_data->vertex_first.U) >> 1;
        point_c.V = (point_a.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_c, &point_c);
        trig(&polygon_data->vertex_second, &polygon_data->vertex_third, &point_b);
        trig(&polygon_data->vertex_second, &point_b, &point_a);
        trig(&polygon_data->vertex_second, &point_a, &point_c);
        trig(&polygon_data->vertex_second, &point_c, &polygon_data->vertex_first);
        break;
    case 20:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_c, &point_c);
        coord_d.x = (coord_a.x + polygon_data->coordinate_first.x) >> 1;
        coord_d.y = (coord_a.y + polygon_data->coordinate_first.y) >> 1;
        coord_d.z = (coord_a.z + polygon_data->coordinate_first.z) >> 1;
        point_d.U = (point_a.U + polygon_data->vertex_first.U) >> 1;
        point_d.V = (point_a.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_d, &point_d);
        coord_e.x = (coord_a.x + polygon_data->coordinate_second.x) >> 1;
        coord_e.y = (coord_a.y + polygon_data->coordinate_second.y) >> 1;
        coord_e.z = (coord_a.z + polygon_data->coordinate_second.z) >> 1;
        point_e.U = (point_a.U + polygon_data->vertex_second.U) >> 1;
        point_e.V = (point_a.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_e, &point_e);
        trig(&polygon_data->vertex_first, &point_d, &point_c);
        trig(&point_d, &point_a, &point_c);
        trig(&point_a, &point_e, &point_b);
        trig(&point_e, &polygon_data->vertex_second, &point_b);
        trig(&point_a, &point_b, &point_c);
        trig(&point_c, &point_b, &polygon_data->vertex_third);
        break;
    case 21:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_c, &point_c);
        coord_d.x = (coord_b.x + polygon_data->coordinate_second.x) >> 1;
        coord_d.y = (coord_b.y + polygon_data->coordinate_second.y) >> 1;
        coord_d.z = (coord_b.z + polygon_data->coordinate_second.z) >> 1;
        point_d.U = (point_b.U + polygon_data->vertex_second.U) >> 1;
        point_d.V = (point_b.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_d, &point_d);
        coord_e.x = (coord_b.x + polygon_data->coordinate_third.x) >> 1;
        coord_e.y = (coord_b.y + polygon_data->coordinate_third.y) >> 1;
        coord_e.z = (coord_b.z + polygon_data->coordinate_third.z) >> 1;
        point_e.U = (point_b.U + polygon_data->vertex_third.U) >> 1;
        point_e.V = (point_b.V + polygon_data->vertex_third.V) >> 1;
        perspective(&coord_e, &point_e);
        trig(&polygon_data->vertex_first, &point_a, &point_c);
        trig(&point_a, &point_b, &point_c);
        trig(&point_a, &polygon_data->vertex_second, &point_d);
        trig(&point_a, &point_d, &point_b);
        trig(&point_c, &point_b, &point_e);
        trig(&point_c, &point_e, &polygon_data->vertex_third);
        break;
    case 22:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_c, &point_c);
        coord_d.x = (coord_c.x + polygon_data->coordinate_third.x) >> 1;
        coord_d.y = (coord_c.y + polygon_data->coordinate_third.y) >> 1;
        coord_d.z = (coord_c.z + polygon_data->coordinate_third.z) >> 1;
        point_d.U = (point_c.U + polygon_data->vertex_third.U) >> 1;
        point_d.V = (point_c.V + polygon_data->vertex_third.V) >> 1;
        perspective(&coord_d, &point_d);
        coord_e.x = (coord_c.x + polygon_data->coordinate_first.x) >> 1;
        coord_e.y = (coord_c.y + polygon_data->coordinate_first.y) >> 1;
        coord_e.z = (coord_c.z + polygon_data->coordinate_first.z) >> 1;
        point_e.U = (point_c.U + polygon_data->vertex_first.U) >> 1;
        point_e.V = (point_c.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_e, &point_e);
        trig(&point_a, &polygon_data->vertex_second, &point_b);
        trig(&point_a, &point_b, &point_c);
        trig(&polygon_data->vertex_first, &point_a, &point_e);
        trig(&point_e, &point_a, &point_c);
        trig(&point_c, &point_b, &point_d);
        trig(&point_d, &point_b, &polygon_data->vertex_third);
        break;
    case 23:
        vec_mode = VM_SolidColor;
        vec_colour = (polygon_data->vertex_third.S + polygon_data->vertex_second.S + polygon_data->vertex_first.S) / 3 >> 16;
        coord_a.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_first.x) >> 1;
        coord_a.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_first.y) >> 1;
        coord_a.z = (polygon_data->coordinate_first.z + polygon_data->coordinate_second.z) >> 1;
        point_a.U = (polygon_data->vertex_first.U + polygon_data->vertex_second.U) >> 1;
        point_a.V = (polygon_data->vertex_second.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_a, &point_a);
        coord_b.x = (polygon_data->coordinate_second.x + polygon_data->coordinate_third.x) >> 1;
        coord_b.y = (polygon_data->coordinate_second.y + polygon_data->coordinate_third.y) >> 1;
        coord_b.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_second.z) >> 1;
        point_b.U = (polygon_data->vertex_third.U + polygon_data->vertex_second.U) >> 1;
        point_b.V = (polygon_data->vertex_third.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_b, &point_b);
        coord_c.x = (polygon_data->coordinate_first.x + polygon_data->coordinate_third.x) >> 1;
        coord_c.y = (polygon_data->coordinate_third.y + polygon_data->coordinate_first.y) >> 1;
        coord_c.z = (polygon_data->coordinate_third.z + polygon_data->coordinate_first.z) >> 1;
        point_c.U = (polygon_data->vertex_first.U + polygon_data->vertex_third.U) >> 1;
        point_c.V = (polygon_data->vertex_third.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_c, &point_c);
        coord_d.x = (coord_a.x + polygon_data->coordinate_first.x) >> 1;
        coord_d.y = (coord_a.y + polygon_data->coordinate_first.y) >> 1;
        coord_d.z = (coord_a.z + polygon_data->coordinate_first.z) >> 1;
        point_d.U = (point_a.U + polygon_data->vertex_first.U) >> 1;
        point_d.V = (point_a.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_d, &point_d);
        coord_e.x = (coord_a.x + polygon_data->coordinate_second.x) >> 1;
        coord_e.y = (coord_a.y + polygon_data->coordinate_second.y) >> 1;
        coord_e.z = (coord_a.z + polygon_data->coordinate_second.z) >> 1;
        point_e.U = (point_a.U + polygon_data->vertex_second.U) >> 1;
        point_e.V = (point_a.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_e, &point_e);
        coord_d.x = (coord_b.x + polygon_data->coordinate_second.x) >> 1;
        coord_d.y = (coord_b.y + polygon_data->coordinate_second.y) >> 1;
        coord_d.z = (coord_b.z + polygon_data->coordinate_second.z) >> 1;
        point_f.U = (point_b.U + polygon_data->vertex_second.U) >> 1;
        point_f.V = (point_b.V + polygon_data->vertex_second.V) >> 1;
        perspective(&coord_d, &point_f);
        coord_e.x = (coord_b.x + polygon_data->coordinate_third.x) >> 1;
        coord_e.y = (coord_b.y + polygon_data->coordinate_third.y) >> 1;
        coord_e.z = (coord_b.z + polygon_data->coordinate_third.z) >> 1;
        point_g.U = (point_b.U + polygon_data->vertex_third.U) >> 1;
        point_g.V = (point_b.V + polygon_data->vertex_third.V) >> 1;
        perspective(&coord_e, &point_g);
        coord_d.x = (coord_c.x + polygon_data->coordinate_third.x) >> 1;
        coord_d.y = (coord_c.y + polygon_data->coordinate_third.y) >> 1;
        coord_d.z = (coord_c.z + polygon_data->coordinate_third.z) >> 1;
        point_h.U = (point_c.U + polygon_data->vertex_third.U) >> 1;
        point_h.V = (point_c.V + polygon_data->vertex_third.V) >> 1;
        perspective(&coord_d, &point_h);
        coord_e.x = (coord_c.x + polygon_data->coordinate_first.x) >> 1;
        coord_e.y = (coord_c.y + polygon_data->coordinate_first.y) >> 1;
        coord_e.z = (coord_c.z + polygon_data->coordinate_first.z) >> 1;
        point_i.U = (point_c.U + polygon_data->vertex_first.U) >> 1;
        point_i.V = (point_c.V + polygon_data->vertex_first.V) >> 1;
        perspective(&coord_e, &point_i);
        coord_d.x = (coord_a.x + coord_c.x) >> 1;
        coord_d.y = (coord_a.y + coord_c.y) >> 1;
        coord_d.z = (coord_a.z + coord_c.z) >> 1;
        point_j.U = (point_a.U + point_c.U) >> 1;
        point_j.V = (point_a.V + point_c.V) >> 1;
        perspective(&coord_d, &point_j);
        coord_e.x = (coord_a.x + coord_b.x) >> 1;
        coord_e.y = (coord_a.y + coord_b.y) >> 1;
        coord_e.z = (coord_a.z + coord_b.z) >> 1;
        point_k.U = (point_a.U + point_b.U) >> 1;
        point_k.V = (point_a.V + point_b.V) >> 1;
        perspective(&coord_e, &point_k);
        coord_d.x = (coord_b.x + coord_c.x) >> 1;
        coord_d.y = (coord_b.y + coord_c.y) >> 1;
        coord_d.z = (coord_b.z + coord_c.z) >> 1;
        point_l.U = (point_b.U + point_c.U) >> 1;
        point_l.V = (point_b.V + point_c.V) >> 1;
        perspective(&coord_d, &point_l);
        trig(&polygon_data->vertex_first, &point_d, &point_i);
        trig(&point_d, &point_a, &point_j);
        trig(&point_a, &point_e, &point_k);
        trig(&point_e, &polygon_data->vertex_second, &point_f);
        trig(&point_d, &point_j, &point_i);
        trig(&point_a, &point_k, &point_j);
        trig(&point_e, &point_f, &point_k);
        trig(&point_i, &point_j, &point_c);
        trig(&point_j, &point_k, &point_l);
        trig(&point_k, &point_f, &point_b);
        trig(&point_j, &point_l, &point_c);
        trig(&point_k, &point_b, &point_l);
        trig(&point_c, &point_l, &point_h);
        trig(&point_l, &point_b, &point_g);
        trig(&point_l, &point_g, &point_h);
        trig(&point_h, &point_g, &polygon_data->vertex_third);
        break;
    default:
        render_problems++;
        render_prob_kind = polygon_data->b.kind;
        break;
    }

}
void display_drawlist(void) // Draws isometric and 1st person view. Not frontview.
{
    const struct Camera *cam;
    union {
        struct BasicQ *b;
        struct BucketKindPolygonStandard *polygonStandard;
        struct BucketKindPolygonNearFP *polygonNearFP;
        struct BucketKindJontySprite *jontySprite;
        struct BucketKindCreatureShadow *creatureShadow;
        struct BucketKindSlabSelector *slabSelector;
        struct BucketKindCreatureStatus *creatureStatus;
        struct BucketKindTexturedQuad *texturedQuad;
        struct BucketKindFloatingGoldText *floatingGoldText;
        struct BucketKindRoomFlag *roomFlag;
    } item;
    long bucket_num;
    SYNCDBG(9,"Starting");
    // Color rendering array pointers used by draw_keepersprite()
    render_fade_tables = pixmap.fade_tables;
    render_ghost = pixmap.ghost;
    render_alpha = (unsigned char *)&alpha_sprite_table;
    render_problems = 0;
    thing_pointed_at = 0;

    // The bucket list is the final step in drawing something to the screen. Visuals are added to the bucket list in previous functions.
    for (bucket_num = BUCKETS_COUNT-1; bucket_num > 0; bucket_num--)
    {
        for (item.b = buckets[bucket_num]; item.b != NULL; item.b = item.b->next)
        {
            //JUSTLOG("%d",(int)item.b->kind);
            switch ( item.b->kind )
            {
            case QK_PolygonStandard: // All textured polygons for isometric and 'far' textures in 1st person view
                vec_mode = VM_QuadTextured;
                vec_map = block_ptrs[item.polygonStandard->block];
                draw_gpoly(&item.polygonStandard->vertex_first, &item.polygonStandard->vertex_second, &item.polygonStandard->vertex_third);
                break;
            case QK_PolygonNearFP: // 'Near' textured polygons (closer to camera) in 1st person view
                draw_subdivided_near_polygon(item.polygonNearFP);
                break;
            case QK_JontySprite: // All creatures and things in isometric and 1st person view
                draw_jonty_mapwho(item.jontySprite, false);
                break;
            case QK_CreatureShadow: // Shadows of creatures in isometric and 1st person view
                // TODO: this could be cached
                draw_keepsprite_unscaled_in_buffer(item.creatureShadow->anim_sprite, item.creatureShadow->angle, item.creatureShadow->current_frame, big_scratch);
                vec_map = big_scratch;
                vec_mode = VM_SpriteTranslucent;
                vec_colour = item.creatureShadow->vertex_first.S;
                trig(&item.creatureShadow->vertex_first, &item.creatureShadow->vertex_second, &item.creatureShadow->vertex_third);
                trig(&item.creatureShadow->vertex_first, &item.creatureShadow->vertex_third, &item.creatureShadow->vertex_fourth);
                break;
            case QK_SlabSelector: // Selection outline box for placing/digging slabs
                draw_clipped_line(
                    item.slabSelector->p.X,
                    item.slabSelector->p.Y,
                    item.slabSelector->p.U,
                    item.slabSelector->p.V,
                    item.slabSelector->p.S);
                break;
            case QK_CreatureStatus: // Status flower above creature heads
                draw_status_sprites(item.creatureStatus->x, item.creatureStatus->y, item.creatureStatus->thing);
                break;
            case QK_FloatingGoldText: // Floating gold text when placing or selling a slab
                draw_engine_number(item.floatingGoldText);
                break;
            case QK_RoomFlagBottomPole: // The bottom pole part, doesn't affect the status sitting on top of the pole
                draw_engine_room_flagpole(item.roomFlag);
                break;
            case QK_JontyISOSprite: // Spinning key
                cam = get_local_active_camera();
                if (cam != NULL)
                {
                    if (cam->view_mode == PVM_IsoWibbleView || cam->view_mode == PVM_IsoStraightView) {
                        draw_jonty_mapwho(item.jontySprite, false);
                    }
                }
                break;
            case QK_RoomFlagStatusBox: // The status sitting on top of the pole
                draw_engine_room_flag_top(item.roomFlag);
                break;
            default:
                render_problems++;
                render_prob_kind = item.b->kind;
                break;
            }
        }
    }
    if (render_problems > 0)
      WARNLOG("Incurred %lu rendering problems; last was with poly kind %ld",render_problems,render_prob_kind);
}

/** Rasterize the world pass recorded by WorldViewRenderer_BeginWorldPass().
 *  Called synchronously by SoftwareWorldViewRenderer from inside
 *  DrawIsometricView()/DrawFrontView() -- both draw_view()'s and
 *  draw_frontview_engine()'s callers restore the wide GraphicsWindow
 *  immediately after those calls return, so the narrow viewport must be
 *  re-established here, right before the actual rasterize. */
void software_execute_world_from_ir(int win_x, int win_y, int win_w, int win_h,
                                    int is_frontview, struct Camera *cam)
{
    LbScreenSetGraphicsWindow(win_x, win_y, win_w, win_h);
    setup_vecs(lbDisplay.GraphicsWindowPtr, NULL, RendererScreenWidth(),
               (unsigned int)win_w, (unsigned int)win_h);
    render_fade_tables = pixmap.fade_tables;
    if (is_frontview)
        display_fast_drawlist(cam);
    else
        display_drawlist();
}

static void prepare_draw_plane_of_engine_columns(struct Camera *cam, long aposc, long bposc, long xcell, long ycell, struct MinMax *mm)
{
    apos = aposc;
    bpos = bposc;
    back_ec = &ecs1[0];
    front_ec = &ecs2[0];
    if (lens_mode != 0)
    {
        fill_in_points_perspective(cam, xcell, ycell, mm);
    } else
    if (settings.video_cluedo_mode)
    {
        fill_in_points_cluedo(cam, xcell, ycell, mm);
    } else
    {
        fill_in_points_isometric(cam, xcell, ycell, mm);
    }
}

/**
 * Draws single plane of engine columns.
 *
 * @param aposc
 * @param bposc
 * @param xcell
 * @param ycell
 */
static void draw_plane_of_engine_columns(struct Camera *cam, long aposc, long bposc, long xcell, long ycell, struct MinMax *mm)
{
    struct EngineCol *ec;
    ec = front_ec;
    front_ec = back_ec;
    back_ec = ec;
    apos = aposc;
    bpos = bposc;
    if (lens_mode != 0)
    {
        fill_in_points_perspective(cam, xcell, ycell, mm);
        if (mm->min < mm->max)
        {
          apos = aposc;
          bpos = bposc;
          do_a_plane_of_engine_columns_perspective(xcell, ycell, mm->min, mm->max);
        }
    } else
    if ( settings.video_cluedo_mode )
    {
        fill_in_points_cluedo(cam, xcell, ycell, mm);
        if (mm->min < mm->max)
        {
          apos = aposc;
          bpos = bposc;
          do_a_plane_of_engine_columns_cluedo(xcell, ycell, mm->min, mm->max);
        }
    } else
    {
        fill_in_points_isometric(cam, xcell, ycell, mm);
        if (mm->min < mm->max)
        {
          apos = aposc;
          bpos = bposc;
          do_a_plane_of_engine_columns_isometric(xcell, ycell, mm->min, mm->max);
        }
    }
}

/**
 * Draws rectangular area of engine columns.
 * @param aposc
 * @param bposc
 * @param xcell
 * @param ycell
 */
static void draw_view_map_plane(struct Camera *cam, long aposc, long bposc, long xcell, long ycell)
{
    struct MinMax *mm;
    long i;
    i = MINMAX_ALMOST_HALF-cells_away;
    if (i < 0)
        i = 0;
    mm = &minmaxs[i];
    prepare_draw_plane_of_engine_columns(cam, aposc, bposc, xcell, ycell, mm);

    for (i = 2*cells_away-1; i > 0; i--)
    {
        ycell++;
        bposc -= 256;
        mm++;
        draw_plane_of_engine_columns(cam, aposc, bposc, xcell, ycell, mm);
    }
}

static TbBool held_model_drawn, hand_model_drawn, hand_pickaxe_drawn;
static float held_anchor_x, held_anchor_y;
static TbBool draw_held_thing_model(void);
static TbBool draw_hand_model(void);

void draw_view(struct Camera *cam, unsigned char a2)
{
    long zoom_mem;
    long xcell;
    long ycell;
    long i;
    long aposc;
    long bposc;
    SYNCDBG(9,"Starting");
    calculate_hud_scale(cam);
    camera_zoom = scale_camera_zoom_to_screen(cam->zoom);
    zoom_mem = cam->zoom;//TODO [zoom] remove when all cam->zoom will be changed to camera_zoom
    cam->zoom = camera_zoom;//TODO [zoom] remove when all cam->zoom will be changed to camera_zoom
    long x = cam->mappos.x.val;
    long y = cam->mappos.y.val;
    long z = cam->mappos.z.val;

    getpoly = poly_pool;
    detailed_creature_faces = 0;
    memset(buckets, 0, sizeof(buckets));
    // only visible in dungeon view
    const TbBool show_cursor_boxes = (lens_mode == 0);
    const int co_user_boxes = show_cursor_boxes ? count_visible_co_user_cursor_boxes() : 0;
    poly_pool_end_reserve(4 + (map_volume_box.visible ? 10 : 0) + 10 * co_user_boxes);
    i = lens_mode;
    if ((i < 0) || (i >= PERS_ROUTINES_COUNT))
    {
        i = 0;
    }

    perspective = perspective_routines[i];
    rotpers = rotpers_routines[i];
    update_fade_limits(cells_away);
    init_coords_and_rotation(&object_origin,&camera_matrix);
    rotate_base_axis(&camera_matrix, cam->rotation_angle_x, 2);
    update_normal_shade(&camera_matrix);
    rotate_base_axis(&camera_matrix, -cam->rotation_angle_y, 1);
    rotate_base_axis(&camera_matrix, -cam->rotation_angle_z, 3);
    cam_map_angle = cam->rotation_angle_x;
    map_roll = cam->rotation_angle_z;
    map_tilt = -cam->rotation_angle_y;

    frame_wibble_generate();
    view_alt = z;
    if (lens_mode != 0)
    { // 1st person
        cells_away = max_i_can_see;
        if ((engine_view_distance_limit > 0) && (cells_away > (long)engine_view_distance_limit)) {
            cells_away = engine_view_distance_limit;
        }
        update_fade_limits(cells_away);
        fade_range = (fade_max - fade_min) >> 8;
        setup_rotate_stuff(x, y, z, fade_max, fade_min, lens, cam_map_angle, map_roll);
    }
    else
    { // isometric and straight view
        fade_min = 1000000;
        setup_rotate_stuff(x, y, z, fade_max, fade_min, camera_zoom/pixel_size, cam_map_angle, map_roll);
        do_perspective_rotation(x, y, z);
        cells_away = compute_cells_away();
    }

    xcell = (x >> 8);
    aposc = -(x & 0xFF);
    bposc = (cells_away << 8) + (y & 0xFF);
    ycell = (y >> 8) - (cells_away+1);
    find_gamut();
    fiddle_gamut(xcell, ycell + (cells_away+1));

    corridor_lights.count = 0;
    corridor_lights.mist_count = 0;
    // Follow game speed and pause. One nominal second is 20 simulation turns.
    corridor_lights.kit_time = (get_gameturn() + interpolate_time) * .05f;
    render_wall_materials = RendererGetActiveType() == RENDERER_OPENGL;
    render_ground_surfaces = render_wall_materials && WorldViewRenderer_HasTerrainMaterial(WallTextureWaterFoam);
    render_wall_meshes = render_wall_materials && load_wall_mesh_profiles();
    render_authored_walls = render_wall_meshes && WorldViewRenderer_HasTerrainMaterial(WallTexturePanelConnector)
        && load_authored_wall_panels();
    if (render_authored_walls)
        memset(drawn_wall_connectors, 0, sizeof(drawn_wall_connectors));
    render_ceiling_mesh = lens_mode != 0 && render_wall_materials
        && WorldViewRenderer_HasTerrainMaterial(WallTextureCeilingRock) && load_ceiling_profiles();
    rendered_room_count = 0;
    rendered_doors = false;
    render_gold_deposits = false;
    render_obsidian = false;
    render_lava = false;
    render_blood = false;
    render_wfto_terrain = false;
    render_toxic = false;
    render_treasury = false;
    render_lair_and_pen = false;
    render_work_rooms = false;
    render_extra_rooms = false;
    render_bridge_meshes = false;
    nexus_bridges = false;
    archives_decor_layer = 0;
    graveyard_model = NULL;
    barracks_model = NULL;
    guardpost_model = NULL;
    alchemy_model = NULL;
    arena_model = NULL;
    den_model = NULL;
    spirit_model = NULL;
    tavern_model = NULL;
    casino_model = NULL;
    temple_model = NULL;
    scavenger_model = NULL;
    workshop_model = NULL;
    chamber_model = NULL;
    prison_model = NULL;
    training_model = NULL;
    library_model = NULL;
    render_casino = false;
    if (render_wall_materials)
        queue_room_meshes();
    draw_view_map_plane(cam, aposc, bposc, xcell, ycell);
    queue_casino_signs(cam);
    held_model_drawn = draw_held_thing_model();
    hand_model_drawn = draw_hand_model();

    if (show_cursor_boxes && ((map_volume_box.visible && should_draw_cursor_box(get_displayed_user())) || co_user_boxes > 0)) {
        poly_pool_end_reserve(0);
        process_isometric_map_volume_boxes(x, y, z);
    }

    WorldViewRenderer_DrawIsometricView();
    cam->zoom = zoom_mem;//TODO [zoom] remove when all cam->zoom will be changed to camera_zoom
    SYNCDBG(9,"Finished");
}

static void clear_fast_bucket_list(void)
{
    getpoly = poly_pool;
    detailed_creature_faces = 0;
    memset(buckets, 0, sizeof(buckets));
}

static void draw_texturedquad_block(struct BucketKindTexturedQuad *txquad)
{
    struct PolyPoint point_a;
    struct PolyPoint point_b;
    struct PolyPoint point_c;
    struct PolyPoint point_d;
    vec_mode = VM_QuadTextured;
    switch (txquad->marked_mode) // Is visible/selected
    {
    case 0:
        vec_map = block_ptrs[TEXTURE_LAND_MARKED_LAND];
        break;
    case 1:
        vec_map = block_ptrs[TEXTURE_LAND_MARKED_GOLD];
        break;
    case 3:
    default:
        vec_map = block_ptrs[txquad->texture_idx];
        break;
    }
    point_a.X = (txquad->texture_x >> 8) / pixel_size;
    point_a.Y = (txquad->texture_y >> 8) / pixel_size;
    point_a.U = orient_to_mapU1[txquad->orient] + txquad->texture_scroll.x.val;
    point_a.V = orient_to_mapV1[txquad->orient] + txquad->texture_scroll.y.val;
    point_a.S = txquad->shade_intensity0;
    point_d.X = ((txquad->zoom_x + txquad->texture_x) >> 8) / pixel_size;
    point_d.Y = (txquad->texture_y >> 8) / pixel_size;
    point_d.U = orient_to_mapU2[txquad->orient] + txquad->texture_scroll.x.val;
    point_d.V = orient_to_mapV2[txquad->orient] + txquad->texture_scroll.y.val;
    point_d.S = txquad->shade_intensity1;
    point_b.X = ((txquad->zoom_x + txquad->texture_x) >> 8) / pixel_size;
    point_b.Y = ((txquad->zoom_y + txquad->texture_y) >> 8) / pixel_size;
    point_b.U = orient_to_mapU3[txquad->orient] + txquad->texture_scroll.x.val;
    point_b.V = orient_to_mapV3[txquad->orient] + txquad->texture_scroll.y.val;
    point_b.S = txquad->shade_intensity2;
    point_c.X = (txquad->texture_x >> 8) / pixel_size;
    point_c.Y = ((txquad->zoom_y + txquad->texture_y) >> 8) / pixel_size;
    point_c.U = orient_to_mapU4[txquad->orient] + txquad->texture_scroll.x.val;
    point_c.V = orient_to_mapV4[txquad->orient] + txquad->texture_scroll.y.val;
    point_c.S = txquad->shade_intensity3;
    draw_gpoly(&point_a, &point_d, &point_b);
    draw_gpoly(&point_a, &point_b, &point_c);
}

void display_fast_drawlist(struct Camera *cam) // Draws frontview only. Not isometric or 1st person view.
{
    int bucket_num;
    union {
        struct BasicQ *b;
        // Unused in display_fast_drawlist()
        struct BucketKindPolygonStandard *polygonStandard;
        struct BucketKindPolygonNearFP *polygonNearFP;
        struct BucketKindCreatureShadow *creatureShadow;
        // Used
        struct BucketKindJontySprite *jontySprite;
        struct BucketKindSlabSelector *slabSelector;
        struct BucketKindCreatureStatus *creatureStatus;
        struct BucketKindTexturedQuad *texturedQuad;
        struct BucketKindFloatingGoldText *floatingGoldText;
        struct BucketKindRoomFlag *roomFlag;
    } item;
    // Color rendering array pointers used by draw_keepersprite()
    render_fade_tables = pixmap.fade_tables;
    render_ghost = pixmap.ghost;
    render_alpha = (unsigned char *)&alpha_sprite_table;
    render_problems = 0;
    thing_pointed_at = 0;

    for (bucket_num = BUCKETS_COUNT-1; bucket_num >= 0; bucket_num--)
    {
        for (item.b = buckets[bucket_num]; item.b != NULL; item.b = item.b->next)
        {
            switch (item.b->kind)
            {
            case QK_JontySprite: // Creatures and things
                draw_fastview_mapwho(cam, item.jontySprite);
                break;
            case QK_SlabSelector: // Selection outline box for placing/digging slabs
                draw_clipped_line(
                    item.slabSelector->p.X,
                    item.slabSelector->p.Y,
                    item.slabSelector->p.U,
                    item.slabSelector->p.V,
                    item.slabSelector->p.S);
                break;
            case QK_CreatureStatus: // Status flower above creature heads
                draw_status_sprites(item.creatureStatus->x, item.creatureStatus->y, item.creatureStatus->thing);
                break;
            case QK_TextureQuad: // Textured polygons
                draw_texturedquad_block(item.texturedQuad);
                break;
            case QK_FloatingGoldText: // Floating gold text when placing or selling a slab
                draw_engine_number(item.floatingGoldText);
                break;
            case QK_RoomFlagBottomPole: // The bottom pole part, doesn't affect the status sitting on top of the pole
                draw_engine_room_flagpole(item.roomFlag);
                break;
            case QK_JontyISOSprite: // Spinning Key
                draw_iso_only_fastview_mapwho(cam, item.jontySprite);
                break;
            case QK_RoomFlagStatusBox: // The status sitting on top of the pole
                draw_engine_room_flag_top(item.roomFlag);
                break;
            default:
                render_problems++;
                render_prob_kind = item.b->kind;
                break;
            }
        }
    } // end for(bucket_num...
    if (render_problems > 0) {
        WARNLOG("Incurred %lu rendering problems; last was with poly kind %ld",render_problems,render_prob_kind);
    }
}

/**
 * sub of convert_world_coord_to_front_view_screen_coord for a single point
 *
 * @param player The player determine the point for
 * @param zoom The zoom level of the camera
 * @param vertical_delta The vertical difference between the camera and the pos
 * @param horizontal_delta The horizontal difference between the camera and the pos
 * @return true if projected point is withing player's window, false otherwise
 */

#define PPH_EVEN_ALIGN_MASK 0xFFFE
#define FRONTVIEW_BUCKET_MARGIN 1024
static TbBool project_point_helper(struct PlayerInfo *player, int zoom, MapCoordDelta vertical_delta, MapCoordDelta horizontal_delta, MapCoord pos_z, int32_t *x_out, int32_t *y_out, int32_t *z_out)
{
    int vertical_shift;
    int64_t new_zoom;
    short window_width = local_state.engine_window_width;
    short window_height = local_state.engine_window_height;

    *x_out = (zoom * horizontal_delta >> 16) + (*(uint16_t *)&window_width / 2);
    vertical_shift = zoom * vertical_delta >> 8;
    *z_out = window_height - ((vertical_shift + ((uint16_t)(window_height & PPH_EVEN_ALIGN_MASK) << 7)) >> 8) + FRONTVIEW_BUCKET_MARGIN;
    // prevent 32bit int overflow for the big sprites.
    new_zoom = ((int64_t)zoom * (int16_t)pos_z) << 7;
    *y_out = (int32_t)((vertical_shift + ((uint16_t)(window_height & PPH_EVEN_ALIGN_MASK) << 7)
                        - (int32_t)(new_zoom >> 16)) >> 8);

    return (*x_out >= 0 && *x_out < window_width && *y_out >= 0 && *y_out < window_height);
}

/**
 * determines where on the screen an object should be drawn
 *
 * @param player The player determine the point for
 * @param cam The camera to use for the point
 * @param x_out The x position of the object relative to the camera
 * @param y_out The y position of the object relative to the camera
 * @param z_out The z position of the object relative to the camera
 * @return true if projected point is withing player's window, false otherwise
 */
static TbBool convert_world_coord_to_front_view_screen_coord(struct Coord3d* pos, struct Camera* cam, int32_t * x_out, int32_t * y_out, int32_t * z_out)
{
    int zoom;
    unsigned int orientation;
    int vertical_delta, horizontal_delta;
    long result = 0;
    struct PlayerInfo* player = get_my_player();

    zoom = 32 * camera_zoom / 256;
    orientation = ((unsigned int)(cam->rotation_angle_x + DEGREES_45) / DEGREES_90) & 3;

    switch ( orientation )
    {
        case 0:
            vertical_delta = pos->y.val - cam->mappos.y.val;
            horizontal_delta = pos->x.val - cam->mappos.x.val;
            result = project_point_helper(player, zoom, vertical_delta, horizontal_delta, pos->z.val, x_out, y_out, z_out);
            break;

        case 1:
            vertical_delta = cam->mappos.x.val - pos->x.val;
            horizontal_delta = pos->y.val - cam->mappos.y.val;
            result = project_point_helper(player, zoom, vertical_delta, horizontal_delta, pos->z.val, x_out, y_out, z_out);
            break;

        case 2:
            vertical_delta = cam->mappos.y.val - pos->y.val;
            horizontal_delta = cam->mappos.x.val - pos->x.val;
            result = project_point_helper(player, zoom, vertical_delta, horizontal_delta, pos->z.val, x_out, y_out, z_out);
            break;

        case 3:
            vertical_delta = pos->x.val - cam->mappos.x.val;
            horizontal_delta = cam->mappos.y.val - pos->y.val;
            result = project_point_helper(player, zoom, vertical_delta, horizontal_delta, pos->z.val, x_out, y_out, z_out);
            break;
    }

    return result;
}

/** Height of the top of the column as rendered for the local view (unrevealed and walls are at preferred wall height) */
MapCoord get_rendered_floor_height(MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    struct Map *mapblk = get_map_block_at(stl_x, stl_y);
    const TbBool revealed = map_block_revealed(mapblk, my_player_number);
    const struct Column *col = revealed ? get_map_column(mapblk) : get_column(game.unrevealed_column_idx);
    int32_t height = get_column_floor_filled_subtiles(col);
    if (temp_cluedo_mode && col->solidmask >= 8
        && (!revealed || ((mapblk->flags & (SlbAtFlg_IsDoor | SlbAtFlg_IsRoom)) == 0 && (col->bitfields & 0xE) == 0))) {
        height = min(height, 2);
    }
    return height * COORD_PER_STL;
}

TbBool map_to_screen(struct Coord3d *pos, int32_t *screen_x, int32_t *screen_y)
{
    struct Camera *cam = get_local_active_camera();
    int32_t x;
    int32_t y;
    if (cam->view_mode == PVM_FrontView) {
        int32_t z;
        if (!convert_world_coord_to_front_view_screen_coord(pos, cam, &x, &y, &z)) {
            return false;
        }
    } else {
        struct EngineCoord coord = {0};
        coord.x = pos->x.val - map_x_pos;
        coord.y = pos->z.val - map_z_pos;
        coord.z = map_y_pos - pos->y.val;
        rotpers(&coord, &camera_matrix);
        x = coord.view_width * pixel_size;
        y = coord.view_height * pixel_size;
    }
    *screen_x = local_state.engine_window_x + x;
    *screen_y = local_state.engine_window_y + y;
    return x >= 0 && y >= 0 && x < local_state.engine_window_width && y < local_state.engine_window_height;
}

static struct BucketKindJontySprite *add_thing_sprite_to_polypool(struct Thing *thing,
    long scr_x, long scr_y, long a4, long bckt_idx)
{
    struct BucketKindJontySprite *poly;
    if (bckt_idx >= BUCKETS_COUNT)
        bckt_idx = BUCKETS_COUNT-1;
    else
    if (bckt_idx < 0)
        bckt_idx = 0;
    poly = (struct BucketKindJontySprite *)getpoly;
    getpoly += sizeof(struct BucketKindJontySprite);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_JontySprite;
    buckets[bckt_idx] = (struct BasicQ *)poly;
    poly->thing = thing;
    if (pixel_size > 0)
    {
        poly->scr_x = scr_x / pixel_size;
        poly->scr_y = scr_y / pixel_size;
    }
    poly->depth_fade = a4;
    poly->bucket_idx = bckt_idx;
    poly->wall_torch_mesh = false;
    poly->replacement_mesh = false;
    return poly;
}

static void add_spinning_key_to_polypool(struct Thing *thing, long scr_x, long scr_y, long a4, long bckt_idx)
{
    struct BucketKindJontySprite *poly;
    if (bckt_idx >= BUCKETS_COUNT)
      bckt_idx = BUCKETS_COUNT-1;
    else
    if (bckt_idx < 0)
      bckt_idx = 0;
    poly = (struct BucketKindJontySprite *)getpoly;
    getpoly += sizeof(struct BucketKindJontySprite);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_JontyISOSprite;
    buckets[bckt_idx] = (struct BasicQ *)poly;
    poly->thing = thing;
    if (pixel_size > 0)
    {
      poly->scr_x = scr_x / pixel_size;
      poly->scr_y = scr_y / pixel_size;
    }
    poly->depth_fade = a4;
    poly->bucket_idx = bckt_idx;
}

// Creature status flower above head in FrontView
static void create_status_box_element(struct Thing *thing, long a2, long a3, long a4, long bckt_idx) //
{
    struct BucketKindCreatureStatus *poly;
    if (bckt_idx >= BUCKETS_COUNT) {
      bckt_idx = BUCKETS_COUNT-1;
    } else
    if (bckt_idx < 0) {
      bckt_idx = 0;
    }
    poly = (struct BucketKindCreatureStatus *)getpoly;
    getpoly += sizeof(struct BucketKindCreatureStatus);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_CreatureStatus;
    buckets[bckt_idx] = (struct BasicQ *)poly;
    poly->thing = thing;
    if (pixel_size > 0)
    {
        poly->x = a2 / pixel_size;
        poly->y = a3 / pixel_size;
    }
    poly->z = a4;
}

static void add_textruredquad_to_polypool(long x, long y, long texture_idx, long zoom, long orient, long lightness, long marked_mode, long bckt_idx)
{
    struct BucketKindTexturedQuad *poly;
    if (bckt_idx >= BUCKETS_COUNT) {
      bckt_idx = BUCKETS_COUNT-1;
    } else if (bckt_idx < 0) {
      bckt_idx = 0;
    }
    poly = (struct BucketKindTexturedQuad *)getpoly;
    getpoly += sizeof(struct BucketKindTexturedQuad);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_TextureQuad;
    buckets[bckt_idx] = (struct BasicQ *)poly;

    poly->texture_idx = texture_idx;
    poly->texture_x = x;
    poly->texture_y = y;
    poly->texture_scroll = texture_scroll;
    poly->zoom_x = zoom;
    poly->zoom_y = zoom;
    poly->orient = orient;
    poly->shade_intensity0 = lightness;
    poly->shade_intensity1 = lightness;
    poly->shade_intensity2 = lightness;
    poly->shade_intensity3 = lightness;
    poly->marked_mode = marked_mode;
}

static void add_lgttextrdquad_to_polypool(long x, long y, long texture_idx, long zoom_x, long zoom_y, long orient, long lg0, long lg1, long lg2, long lg3, long bckt_idx)
{
    struct BucketKindTexturedQuad *poly;
    if (bckt_idx >= BUCKETS_COUNT) {
      bckt_idx = BUCKETS_COUNT-1;
    } else if (bckt_idx < 0) {
      bckt_idx = 0;
    }
    poly = (struct BucketKindTexturedQuad *)getpoly;
    getpoly += sizeof(struct BucketKindTexturedQuad);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_TextureQuad;
    buckets[bckt_idx] = (struct BasicQ *)poly;

    poly->texture_idx = texture_idx;
    poly->texture_x = x;
    poly->texture_y = y;
    poly->texture_scroll = texture_scroll;
    poly->zoom_x = zoom_x;
    poly->zoom_y = zoom_y;
    poly->orient = orient;
    poly->shade_intensity0 = lg0;
    poly->shade_intensity1 = lg1;
    poly->shade_intensity2 = lg2;
    poly->shade_intensity3 = lg3;
    poly->marked_mode = 3;
}

static void add_number_to_polypool(long x, long y, long number, long bckt_idx)
{
    struct BucketKindFloatingGoldText *poly;
    if (bckt_idx >= BUCKETS_COUNT) {
      bckt_idx = BUCKETS_COUNT-1;
    } else if (bckt_idx < 0) {
      bckt_idx = 0;
    }
    poly = (struct BucketKindFloatingGoldText *)getpoly;
    getpoly += sizeof(struct BucketKindFloatingGoldText);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_FloatingGoldText;
    buckets[bckt_idx] = (struct BasicQ *)poly;
    if (pixel_size > 0)
    {
      poly->x = x / pixel_size;
      poly->y = y / pixel_size;
    }
    poly->lvl = number;
}

static void add_room_flag_pole_to_polypool(long x, long y, long room_idx, long bckt_idx)
{
    struct BucketKindRoomFlag *poly;
    if (bckt_idx >= BUCKETS_COUNT) {
      bckt_idx = BUCKETS_COUNT-1;
    } else if (bckt_idx < 0) {
      bckt_idx = 0;
    }
    poly = (struct BucketKindRoomFlag *)getpoly;
    getpoly += sizeof(struct BucketKindRoomFlag);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_RoomFlagBottomPole;
    buckets[bckt_idx] = (struct BasicQ *)poly;
    if (pixel_size > 0)
    {
      poly->x = x / pixel_size;
      poly->y = y / pixel_size;
    }
    poly->lvl = room_idx;
}

static void add_room_flag_top_to_polypool(long x, long y, long room_idx, long bckt_idx)
{
    struct BucketKindRoomFlag *poly;
    if (bckt_idx >= BUCKETS_COUNT) {
      bckt_idx = BUCKETS_COUNT-1;
    } else if (bckt_idx < 0) {
      bckt_idx = 0;
    }
    poly = (struct BucketKindRoomFlag *)getpoly;
    getpoly += sizeof(struct BucketKindRoomFlag);
    poly->b.next = buckets[bckt_idx];
    poly->b.kind = QK_RoomFlagStatusBox;
    buckets[bckt_idx] = (struct BasicQ *)poly;
    if (pixel_size > 0)
    {
      poly->x = x / pixel_size;
      poly->y = y / pixel_size;
    }
    poly->lvl = room_idx;
}

static void prepare_lightness_intensity_array(long stl_x, long stl_y, int32_t *arrp, long base_lightness)
{
    long i;
    long n;
    n = 4 * stl_x + 17 * stl_y;
    for (i=0; i < 9; i++)
    {
        long rndi;
        long nval;
        if ((base_lightness <= 256) || (base_lightness > 15872))
        {
            nval = base_lightness;
        } else
        {
            rndi = randomisors[n&RANDOMISORS_MASK];
            n++;
            nval = 32 * (rndi & 0x3F) + base_lightness - 256;
        }
        *arrp = nval << 8;
        arrp++;
    }
}

static void draw_element(struct Map *map, long lightness, long stl_x, long stl_y, long pos_x, long pos_y, long zoom, unsigned char qdrant, int32_t *ymax)
{
    struct PlayerInfo *myplyr;
    TbBool sibrevealed[3][3];
    struct CubeConfigStats *cube_config_stats;
    int32_t lightness_arr[4][9];
    long bckt_idx;
    long cube_itm;
    long delta_y;
    long tc; // top cube index
    long x;
    long y;
    long i;
    myplyr = get_my_player();
    cube_itm = (qdrant + 2) & 3;
    delta_y = (zoom << 7) / 256;
    bckt_idx = local_state.engine_window_height - (pos_y >> 8) + FRONTVIEW_BUCKET_MARGIN;
    // Check if there's enough place to draw
    if (!is_free_space_in_poly_pool(8))
      return;

    // Prepare light intensity array

    for (y=0; y < 3; y++)
        for (x=0; x < 3; x++)
        {
            sibrevealed[y][x] = subtile_revealed(stl_x+x-1, stl_y+y-1, myplyr->id_number);
        }

    for (y = 0; y < 2; y++)
        for (x = 0; x < 2; x++) {
            i = 0;
            if (sibrevealed[y][x + 1] && sibrevealed[y + 1][x] && sibrevealed[y + 1][x + 1] && sibrevealed[y][x]) {
                if ((x == 0) && (y == 0)) {
                    i = lightness;
                } else {
                    i = get_subtile_lightness(&game.lish, stl_x + x, stl_y + y);
                }
            }
            prepare_lightness_intensity_array(stl_x + x, stl_y + y, lightness_arr[(-qdrant + x - y - 2 * x * y) & 3], i);
        }

    // Get column to be drawn on the current subtile

    struct Column *col;
    const TbBool revealed = map_block_revealed(map, my_player_number);
    if (revealed)
      i = get_mapblk_column_index(map);
    else
      i = game.unrevealed_column_idx;
    col = get_column(i);
    const struct Column *wall_col = get_abyss_wall_column(col, map, stl_x, stl_y);
    const TbBool abyss = cube_is_abyss(game.top_cube[wall_col->floor_texture]);
    const int recess = revealed ? map->floor_recess : 0;
    if (abyss)
        lightness_arr[0][0] = lightness_arr[1][0] = lightness_arr[2][0] = lightness_arr[3][0] = TO_FIXED(game.lish.global_ambient_light);
    unsigned short textr_idx;
    // Draw the columns base block

    if (!abyss && (*ymax > pos_y) && (col->floor_texture != 0) && (col->cubes[0] == 0)) {
        *ymax = pos_y;
        if ((map->flags & SlbAtFlg_Unexplored) != 0) {
            add_textruredquad_to_polypool(pos_x, pos_y, engine_remap_texture_blocks(stl_x, stl_y, col->floor_texture), zoom, 0,
                TO_FIXED(32), 0, bckt_idx);
        } else {
            textr_idx = engine_remap_top_texture_blocks(stl_x, stl_y, col->floor_texture);
            add_lgttextrdquad_to_polypool(pos_x, pos_y, textr_idx, zoom, zoom, 0,
                lightness_arr[0][0], lightness_arr[1][0], lightness_arr[2][0], lightness_arr[3][0], bckt_idx);
        }
    }

    // Draw the columns cubes

    long bckt_face = bckt_idx;
    long bckt_top = bckt_idx;
    MapSubtlCoord sstl_x = stl_x + x_step1[qdrant];
    MapSubtlCoord sstl_y = stl_y + y_step1[qdrant];
    struct Map *smapblk = get_map_block_at(sstl_x, sstl_y);
    int32_t cube_id = get_column_top_cube(wall_col);
    TbBool smap_revealed = map_block_revealed(smapblk, my_player_number);
    if (((map->flags & SlbAtFlg_Blocking) != 0)
     && (get_column_floor_filled_subtiles(col) >= 3))
    {
        bckt_face = bckt_idx - (zoom >> 8);
        bckt_top = bckt_face;
        if (((smapblk->flags & SlbAtFlg_Blocking) != 0)
         && (!smap_revealed
          || (get_floor_filled_subtiles_at(sstl_x, sstl_y) >= 3))) {
            bckt_top = bckt_face - 2 * (zoom >> 8);
        }
    }
    const size_t abyss_pool_size = (ABYSS_WALL_RENDER_HEIGHT + 1) * sizeof(struct BucketKindTexturedQuad) + 8 * sizeof(struct BucketKindSlabSelector);
    if (!abyss && smap_revealed && map_block_has_rendered_abyss(smapblk, sstl_x, sstl_y) && !cube_is_abyss(cube_id) && (getpoly + abyss_pool_size <= poly_pool_end)) {
        textr_idx = engine_remap_abyss_wall_texture_blocks(stl_x, stl_y, cube_id, cube_itm);
        for (i = 0; i < ABYSS_WALL_RENDER_HEIGHT; i++) {
            add_lgttextrdquad_to_polypool(pos_x, pos_y + zoom + i * delta_y, textr_idx, zoom, delta_y, 0,
                ABYSS_SHADE(lightness_arr[3][0], i), ABYSS_SHADE(lightness_arr[2][0], i),
                ABYSS_SHADE(lightness_arr[2][0], i + 1), ABYSS_SHADE(lightness_arr[3][0], i + 1), bckt_face);
        }
        add_lgttextrdquad_to_polypool(pos_x, pos_y + zoom + i * delta_y, textr_idx, zoom, (ABYSS_DEPTH - i) * delta_y, 0, 0, 0, 0, 0, bckt_face);
    }

    y = zoom + pos_y + recess * delta_y;
    cube_config_stats = NULL;
    for (tc=0; tc < COLUMN_STACK_HEIGHT; tc++)
    {
      if (col->cubes[tc] == 0)
        break;
      y -= delta_y;
      cube_config_stats = get_cube_model_stats(col->cubes[tc]);
      if (*ymax > y && (recess == 0 || tc != 0))
      {
        *ymax = y;
        textr_idx = engine_remap_texture_blocks(stl_x, stl_y, cube_config_stats->texture_id[cube_itm]);
        add_lgttextrdquad_to_polypool(pos_x, y, textr_idx, zoom, delta_y, 0,
            lightness_arr[3][tc+1], lightness_arr[2][tc+1], lightness_arr[2][tc], lightness_arr[3][tc], bckt_face);
      }
    }

    if (cube_config_stats != NULL)
    {
      if (smap_revealed && smapblk->floor_recess != 0)
      {
        const int floor = tc - recess;
        const int adjacent = get_map_floor_height(smapblk) / COORD_PER_STL;
        textr_idx = engine_remap_texture_blocks(stl_x, stl_y, cube_config_stats->texture_id[cube_itm]);
        for (int band = min(floor, 0); band > adjacent; --band)
        {
          const long face_y = zoom + pos_y - band * delta_y;
          if (*ymax > face_y && is_free_space_in_poly_pool(8))
            add_lgttextrdquad_to_polypool(pos_x, face_y, textr_idx, zoom, delta_y, 0,
                lightness_arr[3][0], lightness_arr[2][0], lightness_arr[2][0], lightness_arr[3][0], bckt_face);
        }
      }
      i = y - zoom;
      if (*ymax > i)
      {
        *ymax = i;
        if ((map->flags & SlbAtFlg_TaggedValuable) != 0)
        {
          add_textruredquad_to_polypool(pos_x, i, engine_remap_texture_blocks(stl_x, stl_y, cube_config_stats->texture_id[4]), zoom, qdrant, TO_FIXED(32), 1, bckt_top);
        } else
        if ((map->flags & SlbAtFlg_Unexplored) != 0)
        {
          add_textruredquad_to_polypool(pos_x, i, engine_remap_texture_blocks(stl_x, stl_y, cube_config_stats->texture_id[4]), zoom, qdrant, TO_FIXED(32), 0, bckt_top);
        } else
        {
          textr_idx = engine_remap_top_texture_blocks(stl_x, stl_y, cube_config_stats->texture_id[4]);
          add_lgttextrdquad_to_polypool(pos_x, i, textr_idx, zoom, zoom, qdrant,
              lightness_arr[0][tc], lightness_arr[1][tc], lightness_arr[2][tc], lightness_arr[3][tc], bckt_top);
        }
      }
    }

    // If there are still some solid cubes higher than tc
    if ((get_column_ceiling_filled_subtiles(col) != 0) && (col->solidmask > (1 << tc)))
    {
        y -= recess * delta_y;
        // Find any top cube separated by empty space
        for (;tc < COLUMN_STACK_HEIGHT; tc++)
        {
            if (col->cubes[tc] != 0)
              break;
            y -= delta_y;
        }

        for (;tc < COLUMN_STACK_HEIGHT; tc++)
        {
            if (col->cubes[tc] == 0)
              break;
            y -= delta_y;
            cube_config_stats = get_cube_model_stats(col->cubes[tc]);
            if (*ymax > y)
            {
              textr_idx = engine_remap_texture_blocks(stl_x, stl_y, cube_config_stats->texture_id[cube_itm]);
              add_lgttextrdquad_to_polypool(pos_x, y, textr_idx, zoom, delta_y, 0,
                  lightness_arr[3][tc+1], lightness_arr[2][tc+1], lightness_arr[2][tc], lightness_arr[3][tc], bckt_face);
            }
        }
        if (cube_config_stats != NULL)
        {
          i = y - zoom;
          if (*ymax > i)
          {
              textr_idx = engine_remap_top_texture_blocks(stl_x, stl_y, cube_config_stats->texture_id[4]);
            add_lgttextrdquad_to_polypool(pos_x, i, textr_idx, zoom, zoom, qdrant,
                lightness_arr[0][tc], lightness_arr[1][tc], lightness_arr[2][tc], lightness_arr[3][tc], bckt_top);
          }
        }
    }

}

static unsigned short get_thing_shade(struct Thing* thing)
{
    MapSubtlCoord stl_x;
    MapSubtlCoord stl_y;
    long minimum_lightness = game.conf.rules[thing->owner].gameplay.thing_minimum_illumination << 8;
    long lgh[2][2]; // the dimensions are lgh[y][x]
    long shval;
    long fract_x;
    long fract_y;
    stl_x = thing->mappos.x.stl.num;
    stl_y = thing->mappos.y.stl.num;
    fract_x = thing->mappos.x.stl.pos;
    fract_y = thing->mappos.y.stl.pos;
    lgh[0][0] = get_subtile_lightness(&game.lish,stl_x,  stl_y);
    lgh[0][1] = get_subtile_lightness(&game.lish,stl_x+1,stl_y);
    lgh[1][0] = get_subtile_lightness(&game.lish,stl_x,  stl_y+1);
    lgh[1][1] = get_subtile_lightness(&game.lish,stl_x+1,stl_y+1);
    shval = (fract_x
        * (lgh[0][1] + (fract_y * (lgh[1][1] - lgh[0][1]) >> 8)
        - (lgh[0][0] + (fract_y * (lgh[1][0] - lgh[0][0]) >> 8))) >> 8)
        + (lgh[0][0] + (fract_y * (lgh[1][0] - lgh[0][0]) >> 8));
    if (shval < minimum_lightness)
    {
        shval += (minimum_lightness >>2);
        if (shval > minimum_lightness)
            shval = minimum_lightness;
    } else
    {
        // Max lightness value - make sure it won't exceed our limits
        if (shval > 64*256+255)
            shval = 64*256+255;
    }
    if (thing_is_creature(thing) && flag_is_set(thing->state_flags, TF1_FallingIntoAbyss)) {
        shval = shval * max(subtile_coord(ABYSS_DEPTH, 0) + thing->mappos.z.val, 0) / subtile_coord(ABYSS_DEPTH, 0);
    }
    return shval;
}

static long load_single_frame(TbSpriteData *data_ptr, unsigned short kspr_idx)
{
    long nlength;
    nlength = creature_table[kspr_idx+1].DataOffset - creature_table[kspr_idx].DataOffset;
    *data_ptr = he_alloc(nlength);

    LbFileSeek(jty_file_handle, creature_table[kspr_idx].DataOffset, 0);
    LbFileRead(jty_file_handle, *data_ptr, nlength);

    keepsprite[kspr_idx] = data_ptr;
    return 1;
}

static long load_keepersprite_if_needed(unsigned short kspr_idx)
{
    int frame_num;
    int frame_count;
    struct KeeperSprite *kspr_arr;
    kspr_arr = &creature_table[kspr_idx];
    if (kspr_arr->Rotable) {
        frame_count = 5 * kspr_arr->FramesCount;
    } else {
        frame_count = kspr_arr->FramesCount;
    }
    for (frame_num=0; frame_num < frame_count; frame_num++)
    {
        TbSpriteData *sprite_data_ptr = &sprite_heap_handle[kspr_idx+frame_num];
        if ((*sprite_data_ptr) == NULL)
        {
            if (!load_single_frame(sprite_data_ptr, kspr_idx+frame_num))
            {
                return 0;
            }
        }
    }
    return 1;
}

static long heap_manage_keepersprite(unsigned short kspr_idx)
{
    long result;
    if (kspr_idx >= KEEPERSPRITE_ADD_OFFSET)
        return 1;
    result = load_keepersprite_if_needed(kspr_idx);
    return result;
}

static void set_sprite_scale(struct SpriteScale *out, long frame_x, long frame_y,
    long frame_src_w, long frame_src_h, long frame_dst_w, long frame_dst_h, long content_x, long content_y)
{
    out->frame_x = (int32_t)frame_x;
    out->frame_y = (int32_t)frame_y;
    out->frame_src_w = (int32_t)frame_src_w;
    out->frame_src_h = (int32_t)frame_src_h;
    out->frame_dst_w = (int32_t)frame_dst_w;
    out->frame_dst_h = (int32_t)frame_dst_h;
    out->content_x = (int32_t)content_x;
    out->content_y = (int32_t)content_y;
    out->window_w = (int32_t)lbDisplay.GraphicsWindowWidth;
    out->window_h = (int32_t)lbDisplay.GraphicsWindowHeight;
}

TbBool resolve_keepersprite_draw_data(unsigned short anim_sprite, short angle,
    unsigned char current_frame, int32_t *out_draw_idx,
    const unsigned char **out_data, int *out_src_w, int *out_src_h,
    const struct KeeperSprite **out_kspr)
{
    struct KeeperSprite *creature_sprites = keepersprite_array(anim_sprite);
    if (creature_sprites == NULL || creature_sprites->FramesCount == 0) {
        return false;
    }
    if (current_frame >= creature_sprites->FramesCount) {
        current_frame = creature_sprites->FramesCount - 1;
    }
    long kspr_idx = keepersprite_index(anim_sprite);
    if (!heap_manage_keepersprite(kspr_idx)) {
        return false;
    }

    struct KeeperSprite *kspr;
    long draw_idx;
    if (creature_sprites->Rotable == 0)
    {
        kspr = &creature_sprites[current_frame];
        draw_idx = current_frame + kspr_idx;
    }
    else if (creature_sprites->Rotable == 2)
    {
        int i = ((angle + DEGREES_22_5) & ANGLE_MASK);
        long quarter = llabs(4 - (i >> 8));
        kspr = &creature_sprites[current_frame + quarter * creature_sprites->FramesCount];
        draw_idx = current_frame + quarter * (long)kspr->FramesCount + kspr_idx;
    }
    else
    {
        return false;
    }

    const TbSpriteData *sprite_data_ptr = NULL;
    if (draw_idx >= 0) {
        if (draw_idx >= KEEPERSPRITE_ADD_OFFSET) {
            if (draw_idx - KEEPERSPRITE_ADD_OFFSET < KEEPERSPRITE_ADD_NUM) {
                sprite_data_ptr = &keepersprite_add[draw_idx - KEEPERSPRITE_ADD_OFFSET];
            }
        } else if (draw_idx < KEEPSPRITE_LENGTH) {
            sprite_data_ptr = keepsprite[draw_idx];
        }
    }
    if (sprite_data_ptr == NULL || *sprite_data_ptr == NULL) {
        return false;
    }

    *out_draw_idx = (int32_t)draw_idx;
    *out_data = *sprite_data_ptr;
    *out_src_w = kspr->SWidth;
    *out_src_h = kspr->SHeight;
    if (out_kspr != NULL)
        *out_kspr = kspr;
    return true;
}

TbBool resolve_keepersprite_cursor_geometry(short x, short y, unsigned short kspr_base,
    short kspr_angle, unsigned char sprgroup, long scale,
    struct SpriteScale *out_scale,
    int32_t *out_draw_idx, const unsigned char **out_data, int *out_src_w, int *out_src_h)
{
    struct KeeperSprite *creature_sprites = keepersprite_array(kspr_base);
    if (creature_sprites == NULL || creature_sprites->FramesCount == 0) {
        return false;
    }

    const struct KeeperSprite *kspr = NULL;
    if (!resolve_keepersprite_draw_data(kspr_base, kspr_angle, sprgroup,
            out_draw_idx, out_data, out_src_w, out_src_h, &kspr))
    {
        return false;
    }

    const TbBool needs_xflip = (((kspr_angle & ANGLE_MASK) <= 1151)
        || ((kspr_angle & ANGLE_MASK) >= 1919)
        || (creature_sprites->Rotable != 2)) ? 0 : 1;

    long scaled_x, scaled_y;
    if (needs_xflip)
    {
        scaled_x = (long)x - ((scale * (long)(creature_sprites->FrameWidth + creature_sprites->offset_x)) >> 5);
    }
    else
    {
        scaled_x = ((scale * (long)creature_sprites->offset_x) >> 5) + (long)x;
    }
    scaled_y = ((scale * (long)creature_sprites->offset_y) >> 5) + (long)y;

    long x_off, y_off;
    if (needs_xflip)
        x_off = (long)creature_sprites->FrameWidth - (long)kspr->FrameOffsW - (long)kspr->SWidth;
    else
        x_off = kspr->FrameOffsW;
    y_off = kspr->FrameOffsH;

    if (creature_sprites->Rotable == 0)
    {
        set_sprite_scale(out_scale, scaled_x, scaled_y, kspr->FrameWidth, kspr->FrameHeight,
            ((long)kspr->FrameWidth * scale) >> 5, ((long)kspr->FrameHeight * scale) >> 5, x_off, y_off);
    }
    else
    {
        set_sprite_scale(out_scale, scaled_x + ((x_off * scale) >> 5), scaled_y + ((y_off * scale) >> 5),
            kspr->SWidth, kspr->SHeight, ((long)kspr->SWidth * scale) >> 5, ((long)kspr->SHeight * scale) >> 5, 0, 0);
    }
    return true;
}

static void draw_keepersprite(const struct SpriteScale *sprite_scale, const struct KeeperSprite * kspr, long kspr_idx)
{
    if ((kspr_idx < 0)
        || ((kspr_idx >= KEEPSPRITE_LENGTH) && (kspr_idx < KEEPERSPRITE_ADD_OFFSET))
        || (kspr_idx > (KEEPERSPRITE_ADD_NUM + KEEPERSPRITE_ADD_OFFSET))) {
        WARNDBG(9,"Invalid KeeperSprite %ld at (%ld,%ld) size (%u,%u) alpha %d",
            kspr_idx, (long)sprite_scale->content_x, (long)sprite_scale->content_y, kspr->SWidth, kspr->SHeight, (int)EngineSpriteDrawUsingAlpha);
        return;
    }
    SYNCDBG(17,"Drawing %ld at (%ld,%ld) size (%u,%u) alpha %d",
        kspr_idx, (long)sprite_scale->content_x, (long)sprite_scale->content_y, kspr->SWidth, kspr->SHeight, (int)EngineSpriteDrawUsingAlpha);
    const long clipped_height = kspr->SHeight - water_source_cutoff;
    if (clipped_height <= 0) {
        return;
    }
    const TbSpriteData * sprite_data_ptr = NULL;
    if (kspr_idx >= 0) {
        if (kspr_idx >= KEEPERSPRITE_ADD_OFFSET) {
            if (kspr_idx - KEEPERSPRITE_ADD_OFFSET < KEEPERSPRITE_ADD_NUM) {
                sprite_data_ptr = &keepersprite_add[kspr_idx - KEEPERSPRITE_ADD_OFFSET];
            }
        } else if (kspr_idx < KEEPSPRITE_LENGTH) {
            sprite_data_ptr = keepsprite[kspr_idx];
        }
    }
    if (sprite_data_ptr == NULL || *sprite_data_ptr == NULL) {
        WARNDBG(9,"Unallocated KeeperSprite %ld can't be drawn at (%ld,%ld)",kspr_idx,(long)sprite_scale->content_x,(long)sprite_scale->content_y);
        return;
    }

    RendererSubmitKeeperSprite(sprite_scale,
            *sprite_data_ptr, kspr->SWidth, kspr->SHeight, (int32_t)clipped_height,
            (unsigned int)RendererGetDrawFlags(),
            (RendererGetDrawFlags() & Lb_SPRITE_REMAP) ? lbSpriteReMapPtr : NULL,
            (int32_t)kspr_idx);
    SYNCDBG(18,"Finished");
}

static void set_thing_pointed_at(struct Thing *thing)
{
    if (thing_pointed_at == NULL) {
        thing_pointed_at = thing;
    }
}

static void draw_single_keepersprite_omni_xflip(long kspos_x, long kspos_y, struct KeeperSprite *kspr, long kspr_idx, long scale)
{
    long src_dy = (long)kspr->FrameHeight;
    long src_dx = (long)kspr->FrameWidth;
    long x = src_dx - (long)kspr->FrameOffsW - (long)kspr->SWidth;
    long y = kspr->FrameOffsH;
    long sp_dy = (src_dy * scale) >> 5;
    long sp_dx = (src_dx * scale) >> 5;
    if ( thing_being_displayed_is_creature )
    {
      if ( (pointer_x >= kspos_x) && (pointer_x <= sp_dx + kspos_x) )
      {
          if ( (pointer_y >= kspos_y) && (pointer_y <= sp_dy + kspos_y) )
          {
              set_thing_pointed_at(thing_being_displayed);
          }
      }
    }
    struct SpriteScale sprite_scale;
    set_sprite_scale(&sprite_scale, kspos_x, kspos_y, src_dx, src_dy, sp_dx, sp_dy, x, y);
    draw_keepersprite(&sprite_scale, kspr, kspr_idx);
}

static void draw_single_keepersprite_omni(long kspos_x, long kspos_y, struct KeeperSprite *kspr, long kspr_idx, long scale)
{
    long src_dy = (long)kspr->FrameHeight;
    long src_dx = (long)kspr->FrameWidth;
    long x = kspr->FrameOffsW;
    long y = kspr->FrameOffsH;
    long sp_dy = (src_dy * scale) >> 5;
    long sp_dx = (src_dx * scale) >> 5;
    if ( thing_being_displayed_is_creature )
    {
      if ( (pointer_x >= kspos_x) && (pointer_x <= sp_dx + kspos_x) )
      {
          if ( (pointer_y >= kspos_y) && (pointer_y <= sp_dy + kspos_y) )
          {
              set_thing_pointed_at(thing_being_displayed);
          }
      }
    }
    struct SpriteScale sprite_scale;
    set_sprite_scale(&sprite_scale, kspos_x, kspos_y, src_dx, src_dy, sp_dx, sp_dy, x, y);
    draw_keepersprite(&sprite_scale, kspr, kspr_idx);
}

static void draw_single_keepersprite_xflip(long kspos_x, long kspos_y, struct KeeperSprite *kspr, long kspr_idx, long scale)
{
    SYNCDBG(18,"Starting");
    long src_dy = (long)kspr->SHeight;
    long src_dx = (long)kspr->SWidth;
    long x = (long)kspr->FrameWidth - (long)kspr->FrameOffsW - src_dx;
    long y = kspr->FrameOffsH;
    long sp_x = kspos_x + ((scale * x) >> 5);
    long sp_y = kspos_y + ((scale * y) >> 5);
    long sp_dy = (src_dy * scale) >> 5;
    long sp_dx = (src_dx * scale) >> 5;
    if ( thing_being_displayed_is_creature )
    {
      if ( (pointer_x >= sp_x) && (pointer_x <= sp_dx + sp_x) )
      {
          if ( (pointer_y >= sp_y) && (pointer_y <= sp_dy + sp_y) )
          {
              set_thing_pointed_at(thing_being_displayed);
          }
      }
    }
    struct SpriteScale sprite_scale;
    set_sprite_scale(&sprite_scale, sp_x, sp_y, src_dx, src_dy, sp_dx, sp_dy, 0, 0);
    draw_keepersprite(&sprite_scale, kspr, kspr_idx);
    SYNCDBG(18,"Finished");
}

static void draw_single_keepersprite(long kspos_x, long kspos_y, struct KeeperSprite *kspr, long kspr_idx, long scale)
{
    SYNCDBG(18,"Starting");
    long src_dy = (long)kspr->SHeight;
    long src_dx = (long)kspr->SWidth;
    long x = kspr->FrameOffsW;
    long y = kspr->FrameOffsH;
    long sp_x = kspos_x + ((scale * x) >> 5);
    long sp_y = kspos_y + ((scale * y) >> 5);
    long sp_dy = (src_dy * scale) >> 5;
    long sp_dx = (src_dx * scale) >> 5;
    if ( thing_being_displayed_is_creature )
    {
        if ( (pointer_x >= x) && (pointer_x <= sp_dx + x) )
        {
            if ( (pointer_y >= y) && (pointer_y <= sp_dy + y) )
            {
                set_thing_pointed_at(thing_being_displayed);
            }
        }
    }
    struct SpriteScale sprite_scale;
    set_sprite_scale(&sprite_scale, sp_x, sp_y, src_dx, src_dy, sp_dx, sp_dy, 0, 0);
    draw_keepersprite(&sprite_scale, kspr, kspr_idx);
    SYNCDBG(18,"Finished");
}

void process_keeper_sprite(short x, short y, unsigned short kspr_base, short kspr_angle, unsigned char sprgroup, long scale)
{
    struct KeeperSprite *creature_sprites;
    struct CreatureControl *cctrl;
    struct KeeperSprite *kspr;
    long kspr_idx;
    long draw_idx;
    short dim_ow;
    short dim_oh;
    short dim_th;
    short dim_tw;
    long scaled_x;
    long scaled_y;
    TbBool needs_xflip;
    long long lltemp;
    long sprite_group;
    long sprite_rot;
    long cutoff;
    SYNCDBG(17, "At (%d,%d) opts %d %d %d %d", (int)x, (int)y, (int)kspr_base, (int)kspr_angle, (int)sprgroup, (int)scale);
    creature_sprites = keepersprite_array(kspr_base);
    if (creature_sprites == NULL) {
        return;
    }
    if (creature_sprites->FramesCount == 0) {
        return;
    }
    if (sprgroup >= creature_sprites->FramesCount) {
        sprgroup = creature_sprites->FramesCount - 1;
    }

    if (((kspr_angle & ANGLE_MASK) <= 1151) || ((kspr_angle & ANGLE_MASK) >= 1919) || (creature_sprites->Rotable != 2) )
        needs_xflip = 0;
    else
        needs_xflip = 1;

    if ( needs_xflip )
      RendererAddDrawFlags(Lb_SPRITE_FLIP_HORIZ);
    else
      RendererClearDrawFlags(Lb_SPRITE_FLIP_HORIZ);
    sprite_group = sprgroup;
    lltemp = 4 - ((((long)kspr_angle + DEGREES_22_5) & ANGLE_MASK) >> 8);
    sprite_rot = llabs(lltemp);
    kspr_idx = keepersprite_index(kspr_base);
    global_scaler = scale;
    if (needs_xflip)
    {
        scaled_x = ((long)x - ((scale * (long)(creature_sprites->FrameWidth + creature_sprites->offset_x)) >> 5));
    }
    else
    {
        scaled_x = ((scale * (long)creature_sprites->offset_x) >> 5) + (long)x;
    }
    scaled_y = ((scale * (long)creature_sprites->offset_y) >> 5) + (long)y;
    SYNCDBG(17,"Scaled (%d,%d)",(int)scaled_x,(int)scaled_y);
    if (thing_is_invalid(thing_being_displayed))
    {
        water_y_offset = 0;
        water_source_cutoff = 0;
    } else
    if ( ((thing_being_displayed->movement_flags & (TMvF_IsOnWater|TMvF_IsOnLava|TMvF_BeingSacrificed)) == 0) || (object_is_buoyant(thing_being_displayed)))
    {
        water_y_offset = 0;
        water_source_cutoff = 0;
    } else
    {
        cutoff = 6;
        if (creature_sprites->shadow_offset > (2 * cutoff))
        {
            cutoff = creature_sprites->shadow_offset / 2;
        }
        if ( (thing_being_displayed->movement_flags & TMvF_BeingSacrificed) != 0 )
        {
            get_keepsprite_unscaled_dimensions(kspr_base, thing_being_displayed->move_angle_xy, sprgroup, &dim_ow, &dim_oh, &dim_tw, &dim_th);
            cctrl = creature_control_get_from_thing(thing_being_displayed);
            lltemp = dim_oh * (48 - (long)cctrl->sacrifice.animation_counter);
            cutoff = ((((lltemp >> 24) & 0x1F) + (long)lltemp) >> 5) / 2;
        }
        if ((get_local_view_type() == PVT_CreatureContrl) || (get_local_view_type() == PVT_CreaturePasngr))
        {
            water_source_cutoff = cutoff;
            water_y_offset = (2 * scale * cutoff) >> 5;
        } else
        {
            water_source_cutoff = 2 * cutoff;
            water_y_offset = (scale * cutoff) >> 5;
        }
    }
    scaled_y += water_y_offset;
    if (creature_sprites->Rotable == 0)
    {
        if (!heap_manage_keepersprite(kspr_idx))
        {
            return;
        }
        kspr = &creature_sprites[sprite_group];
        draw_idx = sprite_group + kspr_idx;
        if ( needs_xflip )
        {
            draw_single_keepersprite_omni_xflip(scaled_x, scaled_y, kspr, draw_idx, scale);
        } else
        {
            draw_single_keepersprite_omni(scaled_x, scaled_y, kspr, draw_idx, scale);
        }
    } else
    if (creature_sprites->Rotable == 2)
    {
        if (!heap_manage_keepersprite(kspr_idx))
        {
            return;
        }
        kspr = &creature_sprites[sprite_group + sprite_rot * (long)creature_sprites->FramesCount];
        draw_idx = sprite_group + sprite_rot * (long)kspr->FramesCount + kspr_idx;
        if ( needs_xflip )
        {
            draw_single_keepersprite_xflip(scaled_x, scaled_y, kspr, draw_idx, scale);
        } else
        {
            draw_single_keepersprite(scaled_x, scaled_y, kspr, draw_idx, scale);
        }
    }
}

static void prepare_jonty_remap_and_scale(int32_t *scale, const struct BucketKindJontySprite *jspr)
{
    long i;
    struct Thing *thing;
    long shade;
    long shade_factor;
    long fade;
    thing = jspr->thing;
    long minimum_lightness = game.conf.rules[thing->owner].gameplay.thing_minimum_illumination << 8;
    if (lens_mode == 0)
    {
        fade = 65536;
        if ((thing->rendering_flags & TRF_Unshaded) == 0)
            i = get_thing_shade(thing);
        else
            i = minimum_lightness;
        shade = i;
    } else
    if (jspr->depth_fade <= lfade_min)
    {
        fade = jspr->depth_fade;
        if ((thing->rendering_flags & TRF_Unshaded) == 0)
            i = get_thing_shade(thing);
        else
            i = minimum_lightness;
        shade = i;
    } else
    if (jspr->depth_fade < lfade_max)
    {
        fade = jspr->depth_fade;
        if ((thing->rendering_flags & TRF_Unshaded) == 0)
            i = get_thing_shade(thing);
        else
            i = minimum_lightness;
        shade = i * (long long)(lfade_max - fade) / fade_mmm;
    } else
    {
        fade = jspr->depth_fade;
        shade = 0;
    }
    shade_factor = shade >> 8;
    *scale = (thelens * (long)thing->sprite_size) / fade;
    if ((thing->rendering_flags & (TRF_Tint_1|TRF_Tint_2)) != 0)
    {
        RendererAddDrawFlags(Lb_SPRITE_REMAP);
        shade_factor = thing->tint_colour;
        lbSpriteReMapPtr = &pixmap.ghost[256 * shade_factor];
    } else
    if (shade_factor == 32)
    {
        RendererClearDrawFlags(Lb_SPRITE_REMAP);
    } else
    {
        RendererAddDrawFlags(Lb_SPRITE_REMAP);
        lbSpriteReMapPtr = &pixmap.fade_tables[256 * shade_factor];
    }
}

static void draw_mapwho_ariadne_path(struct Thing *thing)
{
    // Don't draw debug pathfinding lines in Possession to avoid crash
    if ((get_local_view_type() == PVT_CreatureContrl) || (get_local_view_type() == PVT_CreaturePasngr))
        return;

    struct Ariadne *arid;
    {
        struct CreatureControl *cctrl;
        cctrl = creature_control_get_from_thing(thing);
        arid = &cctrl->arid;
    }
    SYNCDBG(16, "Starting for (%d,%d) to (%d,%d)", (int)arid->startpos.x.val, (int)arid->startpos.y.val, (int)arid->endpos.x.val, (int)arid->endpos.y.val);
    int i;
    struct Coord2d *wp_next;
    struct Coord2d *wp_prev;
    wp_prev = (struct Coord2d *)&arid->startpos;
    for (i = 0; i < arid->stored_waypoints; i++)
    {
        wp_next = &arid->waypoints[i];

        long beg_x;
        long end_x;
        long beg_y;
        long end_y;
        beg_x = (long)wp_prev->x.val - map_x_pos;
        end_x = (long)wp_next->x.val - map_x_pos;
        beg_y = map_y_pos - (long)wp_prev->y.val;
        end_y = map_y_pos - (long)wp_next->y.val;
        create_line_const_z(1, (long)arid->startpos.z.val + COORD_PER_STL / 16 - map_z_pos, beg_x, end_x, beg_y, end_y);
        wp_prev = wp_next;
    }
}

void draw_jonty_mapwho(struct BucketKindJontySprite *jspr, TbBool use_torch_mesh)
{
    unsigned short flg_mem;
    unsigned char alpha_mem;
    const struct PlayerInfo *player = get_displayed_player();
    const struct UserState *ustate = get_user_state(get_displayed_user());
    struct Thing *thing = jspr->thing;
    unsigned short animation_sprite;
    unsigned char current_frame;
    long angle;
    int32_t scaled_size;
    struct ObjectConfigStats* objst;
    RendererBeginWorldSpriteCapture(use_torch_mesh ? jspr->flame_bucket_idx : (int32_t)jspr->bucket_idx);
    flg_mem = RendererGetDrawFlags();
    alpha_mem = EngineSpriteDrawUsingAlpha;
    animation_sprite = get_render_animation_sprite(thing->anim_sprite);
    current_frame = thing->current_frame;
    if (keepersprite_rotable(animation_sprite))
    {
      angle = thing->move_angle_xy - spr_map_angle;
      angle += DEGREES_45 * (long)((thing->flags & TAF_ROTATED_MASK) >> TAF_ROTATED_SHIFT);
    }
    else
      angle = thing->move_angle_xy;
    prepare_jonty_remap_and_scale(&scaled_size, jspr);
    EngineSpriteDrawUsingAlpha = 0;
    switch (thing->rendering_flags & (TRF_Transpar_Flags))
    {
    case TRF_Transpar_8:
        RendererAddDrawFlags(Lb_SPRITE_TRANSPAR8);
        RendererClearDrawFlags(Lb_SPRITE_REMAP);
        break;
    case TRF_Transpar_4:
        RendererAddDrawFlags(Lb_SPRITE_TRANSPAR4);
        RendererClearDrawFlags(Lb_SPRITE_REMAP);
        break;
    case TRF_Transpar_Alpha:
        EngineSpriteDrawUsingAlpha = 1;
        RendererAddDrawFlags(Lb_SPRITE_ALPHA_ADDITIVE);
        RendererClearDrawFlags(Lb_SPRITE_REMAP);
        break;
    }

    if (!thing_is_invalid(thing))
    {
        if (local_hand_shows_flash(thing, LocalHandFlash_Damage)) {
            RendererAddDrawFlags(Lb_SPRITE_REMAP);
            lbSpriteReMapPtr = red_pal;
        } else if ((local_state.local_thing_under_hand == thing->index) && ((get_gameturn() % (4 * gui_blink_rate)) >= 2 * gui_blink_rate)) {
          struct Camera *active_cam = get_local_active_camera();
          if ((active_cam != NULL) && (active_cam->view_mode == PVM_IsoWibbleView || active_cam->view_mode == PVM_IsoStraightView))
          {
              RendererAddDrawFlags(Lb_SPRITE_REMAP);
              lbSpriteReMapPtr = white_pal;
          }
          else if (get_displayed_view_type() == PVT_CreatureContrl || get_displayed_view_type() == PVT_CreaturePasngr)
          {
              struct Thing *creatng = thing_get(ustate->influenced_thing_idx);
              if (thing_is_creature(creatng))
              {
                  struct CreatureControl* cctrl = creature_control_get_from_thing(creatng);
                  struct Thing *dragtng = thing_get(cctrl->dragtng_idx);
                  if (!thing_exists(dragtng))
                  {
                    RendererAddDrawFlags(Lb_SPRITE_REMAP);
                    lbSpriteReMapPtr = white_pal;
                  }
                  else if (thing_is_trap_crate(dragtng))
                  {
                      struct Thing *handthing = thing_get(local_state.local_thing_under_hand);
                      if (thing_exists(handthing))
                      {
                          if (handthing->class_id == TCls_Trap)
                          {
                              RendererAddDrawFlags(Lb_SPRITE_REMAP);
                              lbSpriteReMapPtr = white_pal;
                          }
                      }
                  }
              }
          }
        }
        thing_being_displayed_is_creature = 1;
        thing_being_displayed = thing;
    } else
    {
        thing_being_displayed_is_creature = 0;
        thing_being_displayed = NULL;
    }
    {
        int wants_outline = (g_renderer_settings.creature_outline_class_mask >> thing->class_id) & 1u;
        if ((ustate->view_type == PVT_CreatureContrl) || (ustate->view_type == PVT_CreaturePasngr))
            wants_outline = 0;
        RendererSetCurrentSpriteContext((int)thing->owner, wants_outline);
    }
    if (render_sprite_debug_fn)
    {
        render_sprite_debug_fn(thing, jspr->scr_x, jspr->scr_y);
    }

    if (animation_sprite_id_invalid(animation_sprite))
    {
        ERRORLOG("Invalid graphic Id %d from model %d, class %d", (int)animation_sprite, (int)thing->model, (int)thing->class_id);
    } else
    {
        struct TrapConfigStats *trapst;
        switch (thing->class_id)
        {
        case TCls_Object:
            objst = get_object_model_stats(thing->model);
            if (objst->flame.animation_id > 0)
            {
                process_keeper_flame_on_sprite(jspr, angle, scaled_size, use_torch_mesh);
                break;
            }
            process_keeper_sprite(jspr->scr_x, jspr->scr_y, animation_sprite, angle, current_frame, scaled_size);
            break;
        case TCls_Trap:
            trapst = get_trap_model_stats(thing->model);
            if ((trapst->hidden == 1) && (player->id_number != thing->owner) && (thing->trap.revealed == 0))
            {
                break;
            }
            if ((trapst->flame.animation_id > 0) && (thing->trap.num_shots != 0))
            {
                process_keeper_flame_on_sprite(jspr, angle, scaled_size, false);
                break;
            }
            process_keeper_sprite(jspr->scr_x, jspr->scr_y, animation_sprite, angle, current_frame, scaled_size);
            break;
        default:
            process_keeper_sprite(jspr->scr_x, jspr->scr_y, animation_sprite, angle, current_frame, scaled_size);
            break;
        }
    }
    RendererSetDrawFlags(flg_mem);
    EngineSpriteDrawUsingAlpha = alpha_mem;
    RendererSetCurrentSpriteContext(-1, 0);
}

/** Fills solid area of the sprite in target buffer with color 255.
 *
 * @param sprdata Sprite data.
 * @param outbuf Output buffer to be filled.
 * @param lines_max Max lines to be written into output buffer.
 * @param scanln Length of scanline (length of line in output buffer).
 */
static void sprite_to_sbuff(const TbSpriteData sprdata, unsigned char *outbuf, int lines_max, int scanln)
{
    unsigned char *out_lnstart;
    unsigned char *out;
    int cval;
    const unsigned char *sprd;
    int i;
    sprd = sprdata;
    out = outbuf;
    out_lnstart = outbuf;
    cval = 0;
    while (lines_max > 0)
    {
      while ( 1 )
      {
          // Skip transparent area
          while ( 1 )
          {
              cval = *(char *)sprd;
              sprd++;
              if (cval >= 0)
                break;
              cval = -cval;
              out += cval;
          }
          if (cval == 0)
            break;
          sprd += cval;
          // Fill area per-byte until we get 32bit-aligned position
          while ((ptrdiff_t)out & 3)
          {
              *out = 0xFF;
              out++;
              cval--;
              if (cval <= 0)
                  break;
          }
          // Now fill the area faster - by writing 32-bit values
          for (i = (cval >> 2); i > 0; i--)
          {
              *(uint32_t *)out = 0xFFFFFFFF;
              out += 4;
          }
          // Fill the last unaligned bytes
          cval &= 3;
          while (cval > 0)
          {
            *out = 0xFF;
            out++;
            cval--;
          }
      }
      out_lnstart += scanln;
      out = out_lnstart;
      lines_max--;
    }
}

/** Fills solid area of the sprite in target buffer with color 255, x-flipping the sprite.
 *
 * @param sprdata Sprite data.
 * @param outbuf Output buffer to be filled.
 * @param lines_max Max lines to be written into output buffer.
 * @param scanln Length of scanline (length of line in output buffer).
 */
static void sprite_to_sbuff_xflip(const TbSpriteData sprdata, unsigned char *outbuf, int lines_max, int scanln)
{
    unsigned char *out_lnstart;
    unsigned char *out;
    int cval;
    const unsigned char *sprd;
    int i;
    sprd = sprdata;
    out = outbuf;
    out_lnstart = outbuf;
    cval = 0;
    while (lines_max > 0)
    {
      while ( 1 )
      {
          // Skip transparent area
          while ( 1 )
          {
              cval = *(char *)sprd;
              sprd++;
              if (cval >= 0)
                  break;
              cval = -cval;
              out -= cval;
          }
          if (cval == 0)
            break;
          sprd += cval;
          out++;
          // Fill area per-byte until we get 32bit-aligned position
          while ((uintptr_t)out & 3)
          {
              out--;
              *out = 0xFF;
              cval--;
              if (cval <= 0)
                  break;
          }
          // Now fill the area faster - by writing 32-bit values
          for (i = (cval >> 2); i > 0; i--)
          {
              out -= 4;
              *(uint32_t *)out = 0xFFFFFFFF;
          }
          out--;
          // Fill the last unaligned bytes
          cval &= 3;
          while (cval > 0)
          {
              *out = 0xFF;
              out--;
              cval--;
          }
      }
      out_lnstart += scanln;
      out = out_lnstart;
      lines_max--;
    }
}

static void draw_keepsprite_unscaled_in_buffer(unsigned short kspr_n, short angle, unsigned char current_frame, unsigned char *outbuf)
{
    struct KeeperSprite *kspr_arr;
    unsigned long kspr_idx;
    struct KeeperSprite *kspr;
    TbSpriteData sprite_data;
    unsigned int keepsprite_id;
    unsigned char *tmpbuf;
    int skip_w;
    int skip_h;
    int fill_w;
    int fill_h;
    TbBool flip_range;
    short quarter;
    int i;
    if ( ((angle & ANGLE_MASK) <= 1151) || ((angle & ANGLE_MASK) >= 1919) )
        flip_range = false;
    else
        flip_range = true;
    i = ((angle + DEGREES_22_5) & ANGLE_MASK);
    quarter = abs(4 - (i >> 8)); // i is restricted by "&" so (i>>8) is 0..7
    kspr_arr = keepersprite_array(kspr_n);
    if (kspr_arr == NULL) {
        return;
    }
    if (kspr_arr->FramesCount == 0) {
        return;
    }
    if (current_frame >= kspr_arr->FramesCount) {
        current_frame = kspr_arr->FramesCount - 1;
    }
    kspr_idx = keepersprite_index(kspr_n);

    if (kspr_arr->Rotable == 0)
    {
        if (!heap_manage_keepersprite(kspr_idx))
        {
            return;
        }
        keepsprite_id = current_frame + kspr_idx;
        if (keepsprite_id >= KEEPERSPRITE_ADD_OFFSET)
        {
            sprite_data = keepersprite_add[keepsprite_id - KEEPERSPRITE_ADD_OFFSET];
        }
        else if (keepsprite_id >= KEEPSPRITE_LENGTH)
        {
            ERRORLOG("Sprite %d outside of valid range.", keepsprite_id);
            return;
        }
        else
        {
            sprite_data = *keepsprite[keepsprite_id];
        }
        kspr = &kspr_arr[current_frame];
        fill_w = kspr->FrameWidth;
        fill_h = kspr->FrameHeight;
        if ( flip_range )
        {
            tmpbuf = outbuf;
            skip_w = kspr->FrameWidth - kspr->FrameOffsW;
            skip_h = kspr->FrameOffsH;
            for (i = fill_h; i > 0; i--)
            {
                memset(tmpbuf, 0, fill_w);
                tmpbuf += 256;
            }
            sprite_to_sbuff_xflip(sprite_data, &outbuf[256 * skip_h + skip_w], kspr->SHeight, 256);
        }
        else
        {

            tmpbuf = outbuf;
            skip_w = kspr->FrameOffsW;
            skip_h = kspr->FrameOffsH;
            for (i = fill_h; i > 0; i--)
            {
                memset(tmpbuf, 0, fill_w);
                tmpbuf += 256;
            }
            sprite_to_sbuff(sprite_data, &outbuf[256 * skip_h + skip_w], kspr->SHeight, 256);
        }
    }
    else if (kspr_arr->Rotable == 2)
    {
        if (!heap_manage_keepersprite(kspr_idx))
        {
            return;
        }
        kspr = &kspr_arr[current_frame + quarter * kspr_arr->FramesCount];
        fill_w = kspr->SWidth;
        fill_h = kspr->SHeight;
        keepsprite_id = current_frame + quarter * kspr->FramesCount + kspr_idx;
        if (keepsprite_id >= KEEPERSPRITE_ADD_OFFSET)
        {
            sprite_data = keepersprite_add[keepsprite_id - KEEPERSPRITE_ADD_OFFSET];
        }
        else if (keepsprite_id >= KEEPSPRITE_LENGTH)
        {
            return; // WTF?!!
        }
        else
        {
            sprite_data = *keepsprite[keepsprite_id];
        }
        if ( flip_range )
        {
            tmpbuf = outbuf;
            for (i = fill_h; i > 0; i--)
            {
                memset(tmpbuf, 0, fill_w);
                tmpbuf += 256;
            }
            sprite_to_sbuff_xflip(sprite_data, &outbuf[kspr->SWidth], kspr->SHeight, 256);
        }
        else
        {
            tmpbuf = outbuf;
            for (i = fill_h; i > 0; i--)
            {
                memset(tmpbuf, 0, fill_w);
                tmpbuf += 256;
            }
            sprite_to_sbuff(sprite_data, &outbuf[0], kspr->SHeight, 256);
        }
    }
}

static void update_frontview_pointed_block(long zoom, unsigned char qdrant, long w, long h, long qx, long qy)
{
    TbGraphicsWindow ewnd;
    struct Column *colmn;
    unsigned long mask;
    struct Map *mapblk;
    long pos_x;
    long pos_y;
    long stl_x;
    long stl_y;
    long point_a;
    long point_b;
    long delta;
    long i;
    SYNCDBG(16,"Starting");
    store_engine_window(&ewnd,1);
    point_a = (((GetMouseX() - ewnd.x) << 8) - qx) << 8;
    point_b = (((GetMouseY() - ewnd.y) << 8) - qy) << 8;
    delta = (zoom << 7) / 256 << 8;
    point_b -= DUNGEON_SUBFLOOR_LEVELS * delta;
    for (i=-DUNGEON_SUBFLOOR_LEVELS; i < 8; i++)
    {
        pos_x = (point_a / zoom) * x_step2[qdrant] + (point_b / zoom) * x_step1[qdrant] + (w << 8);
        pos_y = (point_a / zoom) * y_step2[qdrant] + (point_b / zoom) * y_step1[qdrant] + (h << 8);
        stl_x = (pos_x >> 8) + x_offs[qdrant];
        stl_y = (pos_y >> 8) + y_offs[qdrant];

        mapblk = get_map_block_at(stl_x, stl_y);
        if (!map_block_invalid(mapblk))
        {
          const TbBool recessed = mapblk->floor_recess != 0 && map_block_revealed(mapblk, my_player_number);
          if (i <= 0)
          {
            if (recessed ? get_map_floor_height(mapblk) == i * COORD_PER_STL : i == 0)
            {
              floor_pointed_at_x = stl_x;
              floor_pointed_at_y = stl_y;
              block_pointed_at_x = stl_x;
              block_pointed_at_y = stl_y;
              pointed_at_frac_x = pos_x & 0xFF;
              pointed_at_frac_y = pos_y & 0xFF;
              me_pointed_at = mapblk;
            }
          } else
          {
            colmn = get_map_column(mapblk);
            mask = colmn->solidmask;
            if (recessed)
                mask &= ~((1u << get_column_floor_filled_subtiles(colmn)) - 1);
            if ( (1 << (i-1)) & mask )
            {
              pointed_at_frac_x = pos_x & 0xFF;
              pointed_at_frac_y = pos_y & 0xFF;
              block_pointed_at_x = stl_x;
              block_pointed_at_y = stl_y;
              me_pointed_at = mapblk;
            }
            if (((temp_cluedo_mode)  && (i == 2))
             || ((!temp_cluedo_mode) && (i == 5)))
            {
              top_pointed_at_frac_x = pos_x & 0xFF;
              top_pointed_at_frac_y = pos_y & 0xFF;
              top_pointed_at_x = stl_x;
              top_pointed_at_y = stl_y;
            }
          }
        }
        point_b += delta;
    }
}

static long frontview_floor_line_bucket(long floor_z, long row_px, unsigned char stl_width)
{
    return floor_z - row_px - stl_width / 2;
}

void create_frontview_map_volume_box(struct Camera *cam, unsigned char stl_width, long line_color)
{
    unsigned char orient = ((unsigned int)(cam->rotation_angle_x + DEGREES_45) / DEGREES_90) & 0x03;
    long depth = ((5 - map_volume_box.floor_height_z) * ((long)stl_width << 7) / 256);
    struct Coord3d pos;
    int32_t coord_x;
    int32_t coord_y;
    int32_t coord_z;
    long box_width, box_height;
    pos.y.val = map_volume_box.end_y;
    pos.x.val = map_volume_box.end_x;
    pos.z.val = subtile_coord(5,0);
    convert_world_coord_to_front_view_screen_coord(&pos, cam, &coord_x, &coord_y, &coord_z);
    box_width = coord_x;
    box_height = coord_y;
    pos.y.val = map_volume_box.beg_y;
    pos.x.val = map_volume_box.beg_x;
    convert_world_coord_to_front_view_screen_coord(&pos, cam, &coord_x, &coord_y, &coord_z);
    box_width -= coord_x;
    box_height -= coord_y;
    box_width = abs(box_width);
    box_height = abs(box_height);
    switch ( orient )
    {
    //case 0: // North
    case 1: // East
        coord_y -= box_height;
        coord_z += box_height;
        break;
    case 2: // South
        coord_x -= box_width;
        coord_y -= box_height;
        coord_z += box_height;
        break;
    case 3: // West
        coord_x -= box_width;
        break;
    }
    long floor_z = coord_z;
    coord_z -= 7 * stl_width / 2;

    create_line_element(coord_x,             coord_y,                      coord_x + box_width, coord_y,                      coord_z,                          line_color);
    create_line_element(coord_x,             coord_y + box_height,         coord_x + box_width, coord_y + box_height,         coord_z - box_height,             line_color);
    create_line_element(coord_x,             coord_y,                      coord_x,             coord_y + box_height,         coord_z - box_height,             line_color);
    create_line_element(coord_x + box_width, coord_y,                      coord_x + box_width, coord_y + box_height,         coord_z - box_height,             line_color);
    long near_bckt = frontview_floor_line_bucket(floor_z, box_height - stl_width, stl_width);
    create_line_element(coord_x,             coord_y + depth,              coord_x + box_width, coord_y + depth,              frontview_floor_line_bucket(floor_z, 0, stl_width), line_color);
    create_line_element(coord_x,             coord_y + box_height + depth - pixel_size, coord_x + box_width, coord_y + box_height + depth - pixel_size, near_bckt, line_color);
    create_line_element(coord_x,             coord_y + box_height,         coord_x,             coord_y + box_height + depth, near_bckt,                        line_color);
    create_line_element(coord_x + box_width, coord_y + box_height,         coord_x + box_width, coord_y + box_height + depth, near_bckt,                        line_color);
}

void create_fancy_frontview_map_volume_box(struct RoomSpace roomspace, struct Camera *cam, unsigned char stl_width, long color, TbBool show_outer_box)
{
    long line_color = color;
    if (show_outer_box)
    {
        line_color = map_volume_box.color; //  set the "inner" box color to the default colour (usually red/green)
    }
    unsigned char orient = ((unsigned int)(cam->rotation_angle_x + DEGREES_45) / DEGREES_90) & 0x03;
    int floor_height_z = (map_volume_box.floor_height_z == 0) ? 1 : map_volume_box.floor_height_z; // ignore "liquid height", and force it to "floor height". All fancy rooms are on the ground, and this ensures the boundboxes are drawn correctly. A different solution will be required if this function is used to draw fancy rooms over "liquid".
    long depth = ((5 - floor_height_z) * ((long)stl_width << 7) / 256);
    struct Coord3d pos;
    int32_t coord_x;
    int32_t coord_y;
    int32_t coord_z;
    long box_width, box_height;
    struct MapVolumeBox valid_slabs = map_volume_box;
    // get the 'accurate' roomspace shape instead of the outer box
    valid_slabs.beg_x = subtile_coord((roomspace.left * 3), 0);
    valid_slabs.beg_y = subtile_coord((roomspace.top * 3), 0);
    valid_slabs.end_x = subtile_coord((3*1) + (roomspace.right * 3), 0);
    valid_slabs.end_y = subtile_coord(((3*1) + roomspace.bottom * 3), 0);
    pos.y.val = valid_slabs.end_y;
    pos.x.val = valid_slabs.end_x;
    pos.z.val = subtile_coord(5,0);
    convert_world_coord_to_front_view_screen_coord(&pos, cam, &coord_x, &coord_y, &coord_z);
    box_width = coord_x;
    box_height = coord_y;
    pos.y.val = valid_slabs.beg_y;
    pos.x.val = valid_slabs.beg_x;
    convert_world_coord_to_front_view_screen_coord(&pos, cam, &coord_x, &coord_y, &coord_z);
    box_width -= coord_x;
    box_height -= coord_y;
    box_width = abs(box_width);
    box_height = abs(box_height);
    int room_slab_width = roomspace.width;
    int room_slab_height = roomspace.height;
    if (orient % 2 == 1)
    {
        room_slab_width = roomspace.height;
        room_slab_height = roomspace.width;
    }
    TbBool rotated_roomspace[MAX_ROOMSPACE_WIDTH][MAX_ROOMSPACE_WIDTH];
    memcpy(rotated_roomspace,roomspace.slab_grid, sizeof(rotated_roomspace));
    int i, j;
    switch ( orient )
    {
    //case 0: // North
    case 1: // East
        coord_y -= box_height;
        coord_z += box_height;
        for (i = 0; i < roomspace.width; i++)
        {
            for (j = 0; j < roomspace.height; j++)
            {
                rotated_roomspace[j][i] = roomspace.slab_grid[roomspace.width - 1 - i][j];
            }
        }
        break;
    case 2: // South
        coord_x -= box_width;
        coord_y -= box_height;
        coord_z += box_height;
        for (i = 0; i < roomspace.width; i++)
        {
            for (j = 0; j < roomspace.height; j++)
            {
                rotated_roomspace[i][j]  = roomspace.slab_grid[roomspace.width - 1 - i][roomspace.height - 1 - j];
            }
        }
        break;
    case 3: // West
        coord_x -= box_width;
        for (i = 0; i < roomspace.width; i++)
        {
            for (j = 0; j < roomspace.height; j++)
            {
                rotated_roomspace[j][i] = roomspace.slab_grid[i][roomspace.height - 1 - j];
            }
        }
        break;
    }
    long floor_z = coord_z;
    coord_z -= 7 * stl_width / 2;
    for (int roomspace_y = 0; roomspace_y < room_slab_height; roomspace_y += 1)
    {
        int y_start = (box_height * roomspace_y       / room_slab_height) + ((((box_height * roomspace_y)       % room_slab_height) >= room_slab_height) ? 1 : 0);
        int y_end =   (box_height * (roomspace_y + 1) / room_slab_height) + ((((box_height * (roomspace_y + 1)) % room_slab_height) >= room_slab_height) ? 1 : 0);
        int bckt_idx = coord_z - y_end;
        int floor_far_bckt = frontview_floor_line_bucket(floor_z, y_start, stl_width);
        int floor_near_bckt = frontview_floor_line_bucket(floor_z, y_end - stl_width, stl_width);
        for (int roomspace_x = 0; roomspace_x < room_slab_width; roomspace_x += 1)
        {
            int x_start = (box_width * roomspace_x       / room_slab_width) + ((((box_width * roomspace_x)       % room_slab_width) >= room_slab_width) ? 1 : 0);
            int x_end =   (box_width * (roomspace_x + 1) / room_slab_width) + ((((box_width * (roomspace_x + 1)) % room_slab_width) >= room_slab_width) ? 1 : 0);
            TbBool is_in_roomspace = rotated_roomspace[roomspace_x][roomspace_y];
            if (is_in_roomspace)
            {
                TbBool air_left =  (roomspace_x == 0)                    ? true : (rotated_roomspace[roomspace_x-1][roomspace_y] == false);
                TbBool air_right = (roomspace_x == room_slab_width - 1)  ? true : (rotated_roomspace[roomspace_x+1][roomspace_y] == false);
                TbBool air_above = (roomspace_y == 0)                    ? true : (rotated_roomspace[roomspace_x][roomspace_y-1] == false);
                TbBool air_below = (roomspace_y == room_slab_height - 1) ? true : (rotated_roomspace[roomspace_x][roomspace_y+1] == false);
                if (air_left)
                {
                    create_line_element(    coord_x + x_start, coord_y + y_start,         coord_x + x_start, coord_y + y_end,           bckt_idx,             line_color);
                    if (air_below)
                    {
                        create_line_element(coord_x + x_start, coord_y + y_end,           coord_x + x_start, coord_y + y_end + depth,   floor_near_bckt,      line_color);
                    }
                }
                if (air_right)
                {
                    create_line_element(    coord_x + x_end,   coord_y + y_start,         coord_x + x_end,   coord_y + y_end,           bckt_idx,             line_color);
                    if (air_below)
                    {
                        create_line_element(coord_x + x_end,   coord_y + y_end,           coord_x + x_end,   coord_y + y_end + depth,   floor_near_bckt,      line_color);
                    }
                }
                if (air_above)
                {
                    create_line_element(    coord_x + x_start, coord_y + y_start,         coord_x + x_end,   coord_y + y_start,         bckt_idx,             line_color);
                    create_line_element(    coord_x + x_start, coord_y + y_start + depth, coord_x + x_end,   coord_y + y_start + depth, floor_far_bckt,       line_color);
                }
                if (air_below)
                {
                    create_line_element(    coord_x + x_start, coord_y + y_end,           coord_x + x_end,   coord_y + y_end,           bckt_idx,             line_color);
                    create_line_element(    coord_x + x_start, coord_y + y_end + depth - pixel_size, coord_x + x_end, coord_y + y_end + depth - pixel_size, floor_near_bckt, line_color);
                }
            }
            else if (!is_in_roomspace) //this handles "inside corners"
            {
                TbBool room_left =  (roomspace_x == 0)                    ? false : rotated_roomspace[roomspace_x-1][roomspace_y];
                TbBool room_right = (roomspace_x == room_slab_width - 1)  ? false : rotated_roomspace[roomspace_x+1][roomspace_y];
                TbBool room_below = (roomspace_y == room_slab_height - 1) ? false : rotated_roomspace[roomspace_x][roomspace_y+1];
                if (room_left)
                {
                    if (room_below)
                    {
                        create_line_element(coord_x + x_start,  coord_y + y_end,          coord_x + x_start, coord_y + y_end + depth,   floor_near_bckt,      line_color);
                    }
                }
                if (room_right)
                {
                    if (room_below)
                    {
                        create_line_element(coord_x + x_end,   coord_y + y_end,           coord_x + x_end,   coord_y + y_end + depth,   floor_near_bckt,      line_color);
                    }
                }
                if (show_outer_box) // this handles the "outer line" (only when it is not in the roomspace)
                {
                    //draw 2nd line, i.e. the outer line - the one around the edge of the 5x5 cursor, not the valid slabs within the cursor
                    line_color = color; // switch to the "secondary colour" (the one passed as a variable if show_outer_box is true)
                    TbBool left_edge   = (roomspace_x == 0)                    ? true : false;
                    TbBool right_edge  = (roomspace_x == room_slab_width - 1)  ? true : false;
                    TbBool top_edge    = (roomspace_y == 0)                    ? true : false;
                    TbBool bottom_edge = (roomspace_y == room_slab_height - 1) ? true : false;
                    if (left_edge)
                    {
                        create_line_element(    coord_x + x_start, coord_y + y_start,         coord_x + x_start, coord_y + y_end,           bckt_idx,             line_color);
                        if (bottom_edge)
                        {
                            create_line_element(coord_x + x_start, coord_y + y_end,           coord_x + x_start, coord_y + y_end + depth,   floor_near_bckt,      line_color);
                        }
                    }
                    if (right_edge)
                    {
                        create_line_element(    coord_x + x_end,   coord_y + y_start,         coord_x + x_end,   coord_y + y_end,           bckt_idx,             line_color);
                        if (bottom_edge)
                        {
                            create_line_element(coord_x + x_end,   coord_y + y_end,           coord_x + x_end,   coord_y + y_end + depth,   floor_near_bckt,      line_color);
                        }
                    }
                    if (top_edge)
                    {
                        create_line_element(    coord_x + x_start, coord_y + y_start,         coord_x + x_end,   coord_y + y_start,         bckt_idx,             line_color);
                        create_line_element(    coord_x + x_start, coord_y + y_start + depth, coord_x + x_end,   coord_y + y_start + depth, floor_far_bckt,       line_color);
                    }
                    if (bottom_edge)
                    {
                        create_line_element(    coord_x + x_start, coord_y + y_end,           coord_x + x_end,   coord_y + y_end,           bckt_idx,             line_color);
                        create_line_element(    coord_x + x_start, coord_y + y_end + depth - pixel_size, coord_x + x_end, coord_y + y_end + depth - pixel_size, floor_near_bckt, line_color);
                    }
                    line_color = map_volume_box.color; // switch back to default color (red/green) for the inner line
                }
            }
        }
    }
}

static void process_frontview_map_volume_box(struct Camera *cam, unsigned char stl_width, NetUserId user)
{
    unsigned char default_color = map_volume_box.color;
    unsigned char line_color = default_color;
    const struct UserState *ustate = get_user_state_prediction(user);
    const struct RoomSpace *render_roomspace = &ustate->render_roomspace;
    // Check if a roomspace is currently being built
    // and if so feed this back to the user
    if ((get_user_state(user)->roomspace.is_active) && ((ustate->work_state == PSt_Sell) || (ustate->work_state == PSt_BuildRoom)))
    {
        line_color = SLC_REDYELLOW; // change the cursor color to indicate to the user that nothing else can be built or sold at the moment
    }
    line_color = get_user_cursor_box_colour(user, line_color);
    if (render_roomspace->render_roomspace_as_box)
    {
        if (render_roomspace->is_roomspace_a_box)
        {
            // This is a basic square box
             create_frontview_map_volume_box(cam, stl_width, line_color);
        }
        else
        {
            // This is a "2-line" square box
            // i.e. an "accurate" box with an outer square box
            map_volume_box.color = line_color;
            create_fancy_frontview_map_volume_box(*render_roomspace, cam, stl_width, get_user_cursor_box_colour(user, (render_roomspace->slab_count == 0) ? SLC_RED : SLC_BROWN), true);
        }
    }
    else
    {
        // This is an "accurate"/"automagic" box
        create_fancy_frontview_map_volume_box(*render_roomspace, cam, stl_width, line_color, false);
    }
    map_volume_box.color = default_color;
}

static void process_frontview_map_volume_boxes(struct Camera *cam, unsigned char stl_width)
{
    const NetUserId displayed = get_displayed_user();
    if (map_volume_box.visible && should_draw_cursor_box(displayed)) {
        process_frontview_map_volume_box(cam, stl_width, displayed);
    }
    const struct MapVolumeBox own_box = map_volume_box;
    for (NetUserId user = 0; user < MAX_NET_USERS; user++) {
        const struct MapVolumeBox *box = get_visible_co_user_cursor_box(user);
        if (box != NULL) {
            map_volume_box = *box;
            process_frontview_map_volume_box(cam, stl_width, user);
        }
    }
    map_volume_box = own_box;
}

TbBool cursor_on_room(RoomIndex room_index)
{
    const struct UserState *ustate = get_user_state(get_displayed_user());
    MapSubtlCoord stl_x = ustate->cursor_subtile_x;
    MapSubtlCoord stl_y = ustate->cursor_subtile_y;
    const struct Packet *pckt = get_local_packet();
    if (is_my_player(get_displayed_player()) && ((pckt->control_flags & PCtr_MapCoordsValid) != 0)) {
        stl_x = coord_subtile(pckt->pos_x);
        stl_y = coord_subtile(pckt->pos_y);
    }
    struct SlabMap* slb = get_slabmap_for_subtile(stl_x, stl_y);
    if (slabmap_block_invalid(slb)) {
        return false;
    }
    if (slb->room_index != room_index) {
        return false;
    }
    return true;
}
TbBool room_is_damaged(RoomIndex room_index)
{
    struct Room* room = room_get(room_index);
    if (room->health == compute_room_max_health(room->slabs_count, room->efficiency)) {
        return false;
    }
    return true;
}
TbBool placing_same_room_type(RoomIndex room_index)
{
    const struct UserState *ustate = get_user_state_prediction(get_displayed_user());
    if (map_volume_box.visible == 0) {
        return false;
    }
    struct Room* room = room_get(room_index);
    if (ustate->chosen_room_kind != room->kind) {
        return false;
    }
    return true;
}

enum { WallTorchMaxVertices = 480, WallTorchMaxFaces = 512 };

struct WallTorchVertex {
    int16_t sideways, forward, up;
    uint16_t u, v;
};

struct WallTorchFace {
    uint16_t index[3];
    unsigned char shade;
};

static struct {
    unsigned int vertices, faces, flame_forward;
    int height;
    struct WallTorchVertex vertex[WallTorchMaxVertices];
    struct WallTorchFace face[WallTorchMaxFaces];
} wall_torch;

static struct PropMeshPart corridor_lamp;

static TbBool load_wall_torch(void)
{
    static TbBool checked;
    if (checked)
        return wall_torch.faces != 0;
    checked = true;
    const char *path = prepare_file_path(FGrp_FxData, "walltorch.dat");
    static unsigned char data[14 + MeshVertexBytes * WallTorchMaxVertices + MeshFaceBytes * WallTorchMaxFaces];
    const long length = LbFileLoadAtMax(path, data, sizeof(data));
    if (length == LbLoadAtMax_Missing)
        return false;
    if (length >= 14 && memcmp(data, "KNWTRCH1", 8) == 0)
    {
        const unsigned int vertices = mesh_word(data + 8);
        const unsigned int faces = mesh_word(data + 10);
        const unsigned int flame_forward = mesh_word(data + 12);
        if (vertices > 0 && vertices <= WallTorchMaxVertices && faces > 0 && faces <= WallTorchMaxFaces
            && flame_forward <= COORD_PER_STL
            && length == 14 + vertices * MeshVertexBytes + faces * MeshFaceBytes)
        {
            const unsigned char *next = data + 14;
            for (unsigned int i = 0; i < vertices; ++i, next += MeshVertexBytes)
            {
                struct WallTorchVertex *v = &wall_torch.vertex[i];
                *v = (struct WallTorchVertex){
                    (int16_t)mesh_word(next), (int16_t)mesh_word(next + 2),
                    (int16_t)mesh_word(next + 4), mesh_word(next + 6), mesh_word(next + 8),
                };
                if (abs(v->sideways) > COORD_PER_STL || v->forward < 0 || v->forward > COORD_PER_STL
                    || v->up < -COORD_PER_STL || v->up > 0)
                {
                    WARNLOG("Wall torch vertex outside expected bounds: %s", path);
                    return false;
                }
                wall_torch.height = max(wall_torch.height, -v->up);
            }
            for (unsigned int i = 0; i < faces; ++i, next += MeshFaceBytes)
            {
                struct WallTorchFace *face = &wall_torch.face[i];
                for (int corner = 0; corner < 3; ++corner)
                {
                    face->index[corner] = mesh_word(next + corner * 2);
                    if (face->index[corner] >= vertices)
                    {
                        WARNLOG("Wall torch face outside vertex array: %s", path);
                        return false;
                    }
                }
                face->shade = next[6];
            }
            if (corridor_floor_atlas)
            {
                corridor_lamp.vertices = vertices;
                corridor_lamp.faces = faces;
                corridor_lamp.vertex_data = data + 14;
                corridor_lamp.face_data = data + 14 + MeshVertexBytes * vertices;
            }
            wall_torch.vertices = vertices;
            wall_torch.faces = faces;
            wall_torch.flame_forward = flame_forward;
            SYNCLOG("Loaded wall light mesh with %u triangles", faces);
            return true;
        }
    }
    WARNLOG("Invalid wall torch mesh: %s", path);
    return false;
}

static struct EngineCoord project_mesh_point(int x, int y, int z)
{
    struct EngineCoord point = {
        .x = x - map_x_pos, .y = z - map_z_pos, .z = map_y_pos - y,
    };
    if (lens_mode != 0)
        rotpers(&point, &camera_matrix);
    else
        rotpers_parallel(&point, &camera_matrix);
    return point;
}

static struct EngineCoord projected_props[PropMeshVertexLimit];

enum {
    WallPanelVariants = StandardWallVariants + TreasuryWallVariants + 2 * LairPenWallVariants,
    WallPanelSections = WallPanelVariants * WallMeshBands * STL_PER_SLB,
};
static struct PropMeshPart wall_panel_parts[WallPanelSections + 1];

enum {
    ObsidianWallSections = WallMeshBands * STL_PER_SLB,
    ObsidianPartCount = ObsidianWallSections + STL_PER_SLB * STL_PER_SLB,
};
static struct PropMeshPart obsidian_parts[ObsidianPartCount];

static TbBool load_obsidian(void)
{
    static TbBool checked, ready;
    static unsigned char data[32 * 1024];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("obsidian.dat", "KNWOBS01", data, sizeof(data),
            obsidian_parts, ObsidianPartCount, 0, NULL);
        if (ready)
            SYNCLOG("Loaded WFTO Obsidian walls and caps for gem seams");
    }
    return ready;
}

enum WorkRoomPart {
    WorkRoomWallSections = 3 * WorkRoomWallVariants * WallMeshBands * STL_PER_SLB,
    WorkRoomBarracksConnector = WorkRoomWallSections,
    WorkRoomArchivesConnector, WorkRoomFoundryConnector,
    WorkRoomDummyBase, WorkRoomDummy,
    WorkRoomRackA, WorkRoomRackB,
    WorkRoomShelfA, WorkRoomShelfB, WorkRoomShelfC, WorkRoomShelfD,
    WorkRoomAnvilA, WorkRoomAnvilB, WorkRoomBench, WorkRoomFurnace, WorkRoomFire,
    WorkRoomPartCount,
};
static struct PropMeshPart work_room_parts[WorkRoomPartCount];

static TbBool load_work_rooms(void)
{
    static TbBool checked, ready;
    static unsigned char data[512 * 1024];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("work-rooms.dat", "KNWROOM1", data, sizeof(data),
            work_room_parts, WorkRoomPartCount, 0, NULL);
        if (ready)
            SYNCLOG("Loaded WFTO Barracks, Archives and Foundry room meshes");
    }
    return ready;
}

static TbBool load_extra_rooms(void)
{
    static TbBool checked, ready;
    static unsigned char data[1024 * 1024];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("extra-rooms.dat", "KNWROOM2", data, sizeof(data),
            extra_room_parts, ExtraRoomPartCount, 0, NULL);
        for (int theme = 0; ready && theme < ExtraRoomThemes; ++theme)
        {
            const struct PropMeshPart *part = &extra_room_parts[ExtraRoomConnector + theme];
            int top = 1;
            for (unsigned int i = 0; i < part->vertices; ++i)
                top = max(top, (int)(int16_t)mesh_word(part->vertex_data + i * MeshVertexBytes + 4));
            extra_connector_height[theme] = top;
        }
        if (ready)
            SYNCLOG("Loaded WFTO Prison, Torture Chamber, Crypt, Sanctuary, Garrison and Alchemy Lab room meshes");
    }
    return ready;
}

static TbBool load_nexus_rooms(void)
{
    static TbBool checked, ready;
    static unsigned char data[1024 * 1024];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("nexus-rooms.dat", "KNWNXRM2", data, sizeof(data),
            nexus_room_parts, NexusRoomPartCount, 0, NULL);
        for (int theme = 0; ready && theme < NexusRoomCount; ++theme)
        {
            const struct PropMeshPart *part = &nexus_room_parts[NexusRoomConnector + theme];
            int top = 1;
            for (unsigned int i = 0; i < part->vertices; ++i)
                top = max(top, (int)(int16_t)mesh_word(part->vertex_data + i * MeshVertexBytes + 4));
            nexus_connector_height[theme] = top;
        }
        if (ready)
            SYNCLOG("Loaded WFTO Arena, Beast Den, Spirit Chamber, Tavern and corrected Alchemy Lab cauldron meshes");
    }
    return ready;
}

enum NexusRoomSurfacePart {
    NexusRoomSurfaceShapes = 4,
    NexusRoomSurfaceFence = NexusRoomCount * NexusRoomSurfaceShapes,
    NexusRoomSurfaceGate,
    NexusRoomSurfaceOven,
    NexusRoomSurfaceOvenParts = 6,
    NexusRoomSurfaceParts = NexusRoomSurfaceOven + NexusRoomSurfaceOvenParts,
};
static struct PropMeshPart nexus_room_surfaces[NexusRoomSurfaceParts];

static TbBool load_nexus_room_surfaces(void)
{
    static TbBool checked, ready;
    static unsigned char data[512 * 1024];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("nexus-room-surfaces.dat", "KNWRMSF1", data, sizeof(data),
            nexus_room_surfaces, NexusRoomSurfaceParts, 0, NULL);
        if (ready)
            SYNCLOG("Loaded the authored room surfaces, Arena fences, Beast Den gate and Tavern oven");
    }
    return ready;
}

static TbBool load_authored_wall_panels(void)
{
    static TbBool checked, ready;
    static unsigned char data[512 * 1024];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("wall-panels.dat", "KNWPANEL", data, sizeof(data),
            wall_panel_parts, WallPanelSections + 1, 0, NULL);
        if (ready)
        {
            for (int i = 0; i <= WallPanelSections; ++i)
            {
                const struct PropMeshPart *part = &wall_panel_parts[i];
                if (part->frames || part->faces == 0)
                {
                    ready = false;
                    WARNLOG("Missing or animated wall panel section %d", i);
                    return false;
                }
            }
        }
        if (ready)
            SYNCLOG("Loaded %u authored wall variants and the Standard connector mesh", WallPanelVariants);
    }
    return ready;
}

static const struct PropMeshPart *wall_panel_section(unsigned char layer, int segment, int height,
    enum WallTextureLayer *material)
{
    int variant;
    if (layer == WallTextureStandardSide || (layer >= WallTextureStandardSideB && layer <= WallTextureStandardSideF))
    {
        *material = WallTexturePanelStandard;
        variant = layer == WallTextureStandardSide ? 0 : 1 + layer - WallTextureStandardSideB;
    }
    else if (layer >= WallTextureTreasuryWallA && layer <= WallTextureTreasuryWallC)
    {
        *material = WallTexturePanelTreasury;
        variant = StandardWallVariants + layer - WallTextureTreasuryWallA;
    }
    else if (layer >= WallTextureLairWallA && layer <= WallTextureLairWallD)
    {
        *material = WallTexturePanelLair;
        variant = StandardWallVariants + TreasuryWallVariants + layer - WallTextureLairWallA;
    }
    else if (layer >= WallTexturePenWallA && layer <= WallTexturePenWallD)
    {
        *material = WallTexturePanelPen;
        variant = StandardWallVariants + TreasuryWallVariants + LairPenWallVariants + layer - WallTexturePenWallA;
    }
    else
        return NULL;
    return &wall_panel_parts[(variant * WallMeshBands + height - 1) * STL_PER_SLB + segment];
}

static TbBool draw_authored_wall_panel(struct EngineCoord *const corners[4], struct WallTextureRegion region,
    unsigned short texture, int shade, enum WallFaceDirection side, int height,
    const struct RoomTerrainKit *kit, unsigned int variant, TbBool obsidian)
{
    enum WallTextureLayer material;
    const struct PropMeshPart *part;
    if (obsidian)
    {
        material = WallTextureObsidianWall;
        part = &obsidian_parts[(height - 1) * STL_PER_SLB + region.column];
    }
    else if (kit != NULL && kit->extra_theme != 0)
    {
        const int theme = kit->extra_theme - 1;
        const int band = height - 1;
        if (theme >= ExtraRoomThemes)
        {
            const int room = theme - ExtraRoomThemes;
            const int panel = room * WorkRoomWallVariants + variant;
            material = nexus_panel_material[room][variant];
            part = &nexus_room_parts[(panel * WallMeshBands + band) * STL_PER_SLB + region.column];
        }
        else
        {
            const int panel = theme * WorkRoomWallVariants + variant;
            material = kit->wall_layer;
            part = &extra_room_parts[(panel * WallMeshBands + band) * STL_PER_SLB + region.column];
        }
    }
    else if (kit != NULL && kit->profiles == NULL)
    {
        material = kit->wall_layer;
        const int panel = (material - WallTexturePanelBarracks) * WorkRoomWallVariants + variant;
        part = &work_room_parts[(panel * WallMeshBands + height - 1) * STL_PER_SLB + region.column];
    }
    else
        part = wall_panel_section(region.layer, region.column, height, &material);
    const ptrdiff_t triangle_size = sizeof(struct BucketKindTexturedMeshTriangle);
    if (part == NULL || part->faces == 0
        || poly_pool_end - getpoly < (part->faces * 2 + 4) * triangle_size)
        return false;

    if (lens_mode == 0
        && (((corners[0]->clip_flags & corners[1]->clip_flags & corners[2]->clip_flags & corners[3]->clip_flags) & 0x78)
            || !wall_mesh_front_facing(corners[0], corners[1], corners[2])))
        return true;

    // The backing closes open edges/decorative openings on otherwise solid
    // columns. Sort it behind the facing while keeping its grid edges intact.
    const int backing_bias = COORD_PER_STL / 2;
    region.connectors = 0;
    if (lens_mode != 0)
        draw_perspective_quad(corners, texture, shade, region, backing_bias);
    else
    {
        struct EngineCoord backing[4] = {*corners[0], *corners[1], *corners[2], *corners[3]};
        for (int i = 0; i < 4; ++i)
            backing[i].z = min(backing[i].z + backing_bias, Z_DRAW_DISTANCE_MAX - 1);
        set_wall_texture(do_a_gpoly_gourad_tr(&backing[0], &backing[1], &backing[2], texture, shade), region);
        set_wall_texture(do_a_gpoly_gourad_bl(&backing[2], &backing[3], &backing[0], texture, shade), region);
    }
    region.layer = material;

    struct EngineCoord *projected = projected_props;
    const struct EngineCoord *const boundary[4] = {corners[0], corners[1], corners[2], corners[3]};
    float dx = 0, dy = 0, dz = 0;
    if (lens_mode == 0)
        wall_projection(side, 1, 0, &dx, &dy, &dz);
    for (unsigned int i = 0; i < part->vertices; ++i)
    {
        const unsigned char *vertex = part->vertex_data + i * MeshVertexBytes;
        const float u = mesh_word(vertex) / (float)COORD_PER_STL;
        const float v = 1.f - mesh_word(vertex + 4) / (float)COORD_PER_STL;
        const int relief = (int16_t)mesh_word(vertex + 2);
        if (lens_mode != 0)
        {
            projected[i] = perspective_surface_point(boundary, u, v,
                relief * wall_neighbor[side][0], 0, -relief * wall_neighbor[side][1]);
        }
        else
        {
            const float weight[4] = {(1-u)*(1-v), u*(1-v), u*v, (1-u)*v};
            float x = relief * dx, y = relief * dy, z = relief * dz, light = 0;
            for (int j = 0; j < 4; ++j)
            {
                x += weight[j] * boundary[j]->view_width;
                y += weight[j] * boundary[j]->view_height;
                z += weight[j] * boundary[j]->z;
                light += weight[j] * boundary[j]->shade_intensity;
            }
            projected[i] = (struct EngineCoord){.view_width = lroundf(x), .view_height = lroundf(y),
                .z = lroundf(z), .shade_intensity = lroundf(light)};
        }
    }
    for (unsigned int i = 0; i < part->faces; ++i)
    {
        const unsigned char *face = part->face_data + i * MeshFaceBytes;
        const unsigned int index[3] = {mesh_word(face), mesh_word(face + 4), mesh_word(face + 2)};
        const struct EngineCoord *points[] = {&projected[index[0]], &projected[index[1]], &projected[index[2]]};
        struct PolyPoint uv[3];
        for (int j = 0; j < 3; ++j)
        {
            const unsigned char *vertex = part->vertex_data + index[j] * MeshVertexBytes;
            const int light = ((points[j]->shade_intensity * (3 * shade + 81920)) >> 17) * face[6] / 255;
            uv[j] = (struct PolyPoint){.X = points[j]->view_width, .Y = points[j]->view_height,
                .U = mesh_word(vertex + 6) * 32, .V = mesh_word(vertex + 8) * 32,
                .S = lens_mode != 0 ? perspective_mesh_shade(points[j], light) : clamp(light, 0, 16128) << 8};
        }
        const int depth = (points[0]->z + points[1]->z + points[2]->z) / 3;
        if (lens_mode != 0)
            queue_perspective_mesh_triangle(points, uv, region, depth, 0);
        else if (wall_mesh_front_facing(points[0], points[1], points[2]))
        {
            const int bucket = clamp(depth / 16, 1, BUCKETS_COUNT - 1);
            struct BucketKindTexturedMeshTriangle *tri = (struct BucketKindTexturedMeshTriangle *)getpoly;
            getpoly += sizeof(*tri);
            tri->b.kind = QK_TexturedMeshTriangle;
            tri->b.next = buckets[bucket];
            buckets[bucket] = &tri->b;
            tri->affine = true;
            tri->depth_bias = 0;
            tri->material = region;
            for (int j = 0; j < 3; ++j)
            {
                tri->point[j] = uv[j];
                tri->depth[j] = clamp(points[j]->z, 0, UINT16_MAX);
                const unsigned char *vertex = part->vertex_data + index[j] * MeshVertexBytes;
                tri->world[j] = (struct XYZ){0, 0, height * COORD_PER_STL + mesh_word(vertex + 4)};
            }
        }
    }
    return true;
}

enum {
    GoldWallVariants = 3, GoldTopVariants = 4,
    GoldWallPartCount = GoldWallVariants * WallMeshBands * STL_PER_SLB,
    GoldPartCount = GoldWallPartCount + GoldTopVariants * STL_PER_SLB * STL_PER_SLB,
};
static struct PropMeshPart gold_model[GoldPartCount];

enum TreasuryPart {
    TreasuryConnector, TreasuryTallLamp, TreasuryShortLamp, TreasurySmallPile, TreasuryMediumPile, TreasuryLargePile,
    TreasuryPartCount,
};
static struct PropMeshPart treasury_model[TreasuryPartCount];

enum VaultPart {
    VaultBag, VaultBars, VaultChest, VaultFloor, VaultBorder, VaultPlinth,
    VaultPanel, VaultWheel, VaultPier, VaultScales, VaultPartCount,
};
static struct PropMeshPart vault_model[VaultPartCount];

static TbBool load_nexus_treasury(void)
{
    static unsigned char data[512 * 1024];
    if (!heart_kit || !LbFileExists(prepare_file_path(FGrp_FxData, "treasury-pbr.ktx2"))
        || !load_prop_parts("nexus-treasury.dat", "KNTRES02", data, sizeof(data),
        vault_model, VaultPartCount, 0, NULL))
        return false;
    for (int i = 0; i < VaultPartCount; ++i)
        if (!vault_model[i].faces || vault_model[i].frames)
            return false;
    SYNCLOG("Loaded Nexus treasury with five hoard tiers");
    return true;
}

static const struct PropMeshPart *roost_model;

static const struct PropMeshPart *lair_pen_model;

static TbBool load_treasury(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready;
    checked = true;
    static unsigned char data[128 * 1024];
    nexus_treasury = load_nexus_treasury();
    if (nexus_treasury)
    {
        ready = true;
        return ready;
    }
    ready = load_static_room_kit("treasury.dat", "KNWTRES1", data, sizeof(data), treasury_model,
        TreasuryPartCount, treasury_wall_profiles, sizeof(treasury_wall_profiles));
    if (ready)
        SYNCLOG("Loaded Treasury wall profiles, connectors, lamps and gold hoards");
    return ready;
}

static TbBool load_lair_and_pen(void)
{
    if (lair_pen_model == NULL)
    {
        const struct WallMeshProfile *profiles;
        lair_pen_model = get_lair_and_pen_mesh(&profiles);
        if (lair_pen_model != NULL)
            memcpy(lair_pen_wall_profiles, profiles, sizeof(lair_pen_wall_profiles));
    }
    return lair_pen_model != NULL;
}

static TbBool load_gold_deposits(void)
{
    static TbBool checked, ready;
    if (!checked)
    {
        checked = true;
        static unsigned char data[256 * 1024];
        ready = load_prop_parts("gold-deposits.dat", "KNWGOLD1", data, sizeof(data), gold_model, GoldPartCount, 0, NULL);
        if (ready)
            SYNCLOG("Loaded embedded gold deposits for dirt faces and caps");
    }
    return ready;
}

static TbBool room_mesh_footprint(const struct Room *room, int x, int y, SlabKind kind,
    ThingIndex thing, struct RenderedRoomMesh *footprint)
{
    if (room_is_invalid(room) || (room->slabs_count != 9 && room->slabs_count != 1)
        || x % STL_PER_SLB != 1 || y % STL_PER_SLB != 1 || rendered_room_at(x, y) != NULL)
        return false;
    const int radius = room->slabs_count == 9 ? 4 : 1;
    *footprint = (struct RenderedRoomMesh){thing, room->kind, x - radius, y - radius, x + radius + 1, y + radius + 1};
    if (footprint->x0 < 1 || footprint->y0 < 1 || footprint->x1 >= game.map_subtiles_x || footprint->y1 >= game.map_subtiles_y)
        return false;

    const int model_bottom = kind == SlbT_ENTRANCE ? -3 : 1;
    const int model_top = kind == SlbT_ENTRANCE ? 10 : 5;
    unsigned short clip_flags = 0x78;
    for (int sy = footprint->y0; sy <= footprint->y1; sy += footprint->y1 - footprint->y0)
    for (int sx = footprint->x0; sx <= footprint->x1; sx += footprint->x1 - footprint->x0)
    for (int z = model_bottom; z <= model_top; z += model_top - model_bottom)
    {
        const struct EngineCoord corner = project_mesh_point(subtile_coord(sx, 0), subtile_coord(sy, 0), z * COORD_PER_STL);
        clip_flags &= corner.clip_flags;
    }
    if (clip_flags != 0)
        return false;

    for (int sy = footprint->y0; sy < footprint->y1; ++sy)
    for (int sx = footprint->x0; sx < footprint->x1; ++sx)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(sx, sy);
        if (slab->kind != kind || slab->room_index != room->index || !map_block_revealed(get_map_block_at(sx, sy), my_player_number))
            return false;
    }
    return true;
}

static int mesh_coordinate(const unsigned char *first, const unsigned char *second, float blend)
{
    const int a = (int16_t)mesh_word(first), b = (int16_t)mesh_word(second);
    return a + lroundf((b - a) * blend);
}

static void queue_prop_faces(const struct PropMeshPart *part, const struct EngineCoord *projected,
    enum WallTextureLayer material, int shade, int depth_bias, unsigned char team_colour)
{
    for (unsigned int i = 0; i < part->faces; ++i)
    {
        const unsigned char *tri = part->face_data + i * MeshFaceBytes;
        const unsigned int indices[3] = {mesh_word(tri), mesh_word(tri + 4), mesh_word(tri + 2)};
        const struct EngineCoord *points[3] = {&projected[indices[0]], &projected[indices[1]], &projected[indices[2]]};
        if (lens_mode != 0)
        {
            struct PolyPoint uv[3];
            const int light = (tri[6] * shade) / 255;
            for (int corner = 0; corner < 3; ++corner)
            {
                const unsigned char *vertex = part->vertex_data + indices[corner] * MeshVertexBytes;
                uv[corner] = (struct PolyPoint){.U = mesh_word(vertex + 6) * 32, .V = mesh_word(vertex + 8) * 32,
                    .S = perspective_mesh_shade(points[corner], light)};
            }
            const long depth = (points[0]->z + points[1]->z + points[2]->z) / 3 + depth_bias;
            queue_perspective_mesh_triangle(points, uv, (struct WallTextureRegion){.layer = material, .team_colour = team_colour}, depth, 0);
            continue;
        }
        if ((points[0]->clip_flags & points[1]->clip_flags & points[2]->clip_flags & 0x78) != 0
            || !wall_mesh_front_facing(points[0], points[1], points[2]))
            continue;
        const int bucket = clamp((points[0]->z + points[1]->z + points[2]->z) / 48, 1, BUCKETS_COUNT - 1);
        struct BucketKindPropTriangle *prop = (struct BucketKindPropTriangle *)getpoly;
        getpoly += sizeof(*prop);
        prop->b.next = buckets[bucket];
        prop->b.kind = QK_PropTriangle;
        buckets[bucket] = &prop->b;
        prop->layer = material;
        prop->team_colour = team_colour;
        for (int corner = 0; corner < 3; ++corner)
        {
            const unsigned char *vertex = part->vertex_data + indices[corner] * MeshVertexBytes;
            prop->point[corner] = (struct PolyPoint){
                .X = points[corner]->view_width, .Y = points[corner]->view_height,
                .U = mesh_word(vertex + 6) * 32, .V = mesh_word(vertex + 8) * 32,
                .S = ((tri[6] * shade) / 255) << 8,
            };
            prop->depth[corner] = clamp(points[corner]->z + depth_bias, 0, UINT16_MAX);
        }
    }
}

static ptrdiff_t prop_triangle_budget(void)
{
    return lens_mode != 0 ? 2 * (ptrdiff_t)sizeof(struct BucketKindTexturedMeshTriangle)
        : (ptrdiff_t)sizeof(struct BucketKindPropTriangle);
}

static TbBool queue_scaled_prop_tinted(const struct PropMeshPart *part, enum WallTextureLayer material,
    int x, int y, int z, unsigned int rotation, float width_scale, float depth_scale, float height_scale, unsigned char team)
{
    if (poly_pool_end - getpoly < part->faces * prop_triangle_budget()
        + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return false;
    for (unsigned int i = 0; i < part->vertices; ++i)
    {
        const unsigned char *vertex = part->vertex_data + i * MeshVertexBytes;
        const int dx = lroundf((int16_t)mesh_word(vertex) * width_scale);
        const int dy = lroundf((int16_t)mesh_word(vertex + 2) * depth_scale);
        const int offsets_x[4] = {dx, -dy, -dx, dy};
        const int offsets_y[4] = {dy, dx, -dy, -dx};
        projected_props[i] = project_mesh_point(x + offsets_x[rotation], y + offsets_y[rotation],
            z + lroundf((int16_t)mesh_word(vertex + 4) * height_scale));
    }
    const int light = get_subtile_lightness(&game.lish, coord_subtile(x), coord_subtile(y));
    queue_prop_faces(part, projected_props, material, clamp(light + 1600, 5000, 12800), -3, team);
    return true;
}

static TbBool queue_scaled_room_prop(const struct PropMeshPart *part, enum WallTextureLayer material,
    int x, int y, int z, unsigned int rotation, float width_scale, float depth_scale, float height_scale)
{
    return queue_scaled_prop_tinted(part, material, x, y, z, rotation, width_scale, depth_scale, height_scale, 0);
}

static TbBool queue_static_room_prop(const struct PropMeshPart *part, enum WallTextureLayer material,
    int x, int y, int z, unsigned int rotation, float width_scale, float height_scale)
{
    return queue_scaled_room_prop(part, material, x, y, z, rotation, width_scale, width_scale, height_scale);
}

static void queue_corridor_sign(int x, int y, int side)
{
    static unsigned char data[16384];
    static struct PropMeshPart post;
    static TbBool checked, ready;
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("corridor-sign.dat", "KNCFLAG1", data, sizeof(data), &post, 1, 0, NULL);
        if (ready)
            SYNCLOG("Loaded corridor threshold sign");
    }
    if (!ready)
        return;
    // A pennant extends along the threshold, never through the wall.
    const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
    // Follow the perimeter clockwise, avoiding two signs sharing a corner.
    static const unsigned int rotations[4] = {0, 2, 3, 1};
    const int wx = subtile_coord_center(x) + (dx + dy) * COORD_PER_STL;
    const int wy = subtile_coord_center(y) + (dy - dx) * COORD_PER_STL;
    queue_static_room_prop(&post, WallTexturePanelConnector, wx, wy,
        get_map_floor_height(get_map_block_at(x, y)), rotations[side], .90f, .94f);
}

enum { BridgeShapes = 6, BridgeMaterials = 2 };
static struct PropMeshPart bridge_parts[BridgeMaterials * BridgeShapes];
// Keeper Nexus bridges: six fitting shapes per material, then an oak and a basalt deck.
enum { NexusBridgeDecks = BridgeMaterials * BridgeShapes, NexusBridgeParts = NexusBridgeDecks + BridgeMaterials };
static struct PropMeshPart nexus_bridge_parts[NexusBridgeParts];
static void project_fixture_light(int x, int y, int z, int dx, int dy, float radius, float intensity);

static TbBool load_nexus_bridges(void)
{
    static TbBool checked, ready;
    static unsigned char data[768 * 1024];
    if (!checked)
    {
        checked = true;
        ready = dungeon_heart_has_braziers() && LbFileExists(prepare_file_path(FGrp_FxData, "bridges-pbr.ktx2"))
            && load_prop_parts("nexus-bridges.dat", "KNBRDG01", data, sizeof(data),
                nexus_bridge_parts, NexusBridgeParts, 0, NULL);
        for (int i = 0; ready && i < NexusBridgeParts; ++i)
            ready = nexus_bridge_parts[i].faces != 0 && nexus_bridge_parts[i].frames == 0;
        if (ready)
            SYNCLOG("Loaded Nexus oak and basalt bridge kits");
    }
    return ready;
}

static TbBool load_bridge_kits(void)
{
    static TbBool checked, ready;
    static unsigned char data[512 * 1024];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("bridge-kits.dat", "KNWBRDG1", data, sizeof(data),
            bridge_parts, BridgeMaterials * BridgeShapes, 0, NULL);
        if (ready)
            SYNCLOG("Loaded WFTO Wooden Bridge and Stone Bridge mesh kits");
    }
    return ready;
}

// Undo one clockwise placement turn to test the same authored orientation.
static unsigned int rotate_room_edges(unsigned int edges)
{
    return ((edges & 1u) << WallFaceLeft) | ((edges & 2u) << 2)
        | ((edges & 4u) >> 1) | ((edges & 8u) >> WallFaceRight);
}

static TbBool queue_nexus_room_surface(int theme, int x, int y, unsigned char edges)
{
    static const unsigned char shapes[NexusRoomSurfaceShapes] = {0, 4, 5, 15};
    static const enum WallTextureLayer walking_surface[NexusRoomCount] = {
        WallTextureArenaFloorMesh, WallTextureBeastDenFloorMesh, WallTextureSpiritChamberFloorMesh, WallTextureTavernFloorMesh,
    };
    enum { SurfacePending, SurfaceDrawn, SurfaceFallback };
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    unsigned char *state = &room_surface_draw_state[get_slab_number(sx, sy)];
    if (*state != SurfacePending)
        return *state == SurfaceDrawn;
    const int cx = slab_subtile_center(sx), cy = slab_subtile_center(sy);
    const int wx = subtile_coord_center(cx), wy = subtile_coord_center(cy);
    const struct Map *centre = get_map_block_at(cx, cy);
    const unsigned short mask = rendered_column_mask(centre, get_map_column(centre), cx, cy,
        lens_mode == 0 && settings.video_cluedo_mode);
    int z = floor_height_table[mask & 0xff] * COORD_PER_STL;
    const int room = theme - ExtraRoomThemes;
    if (theme == ExtraArena)
    {
        // The original pit floor fits the fully lowered slab. Stairs and
        // walkways use the same stepped surfaces as the collision grid.
        if (centre->floor_recess != 1 + DUNGEON_SUBFLOOR_LEVELS)
        {
            *state = SurfaceFallback;
            return false;
        }
        z = get_map_floor_height(centre);
        edges = 0;
    }
    for (unsigned int rotation = 0; rotation < WallFaceCount; ++rotation)
    {
        for (int shape = 0; shape < NexusRoomSurfaceShapes; ++shape)
        {
            if (edges != shapes[shape])
                continue;
            const enum WallTextureLayer layer = walking_surface[room];
            const struct PropMeshPart *part = &nexus_room_surfaces[room * NexusRoomSurfaceShapes + shape];
            const TbBool drawn = queue_static_room_prop(part, layer, wx, wy, z + 2, rotation, 1.f, 1.f);
            *state = drawn ? SurfaceDrawn : SurfaceFallback;
            return drawn;
        }
        edges = rotate_room_edges(edges);
    }
    *state = SurfaceFallback;
    return false;
}

static TbBool queue_bridge_slab(int x, int y, enum WallTextureLayer liquid)
{
    enum { BridgePending, BridgeDrawn, BridgeFallback };
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    unsigned char *state = &bridge_draw_state[get_slab_number(sx, sy)];
    if (*state != BridgePending)
        return *state == BridgeDrawn;

    const int cx = slab_subtile_center(sx), cy = slab_subtile_center(sy);
    const int z = get_map_floor_height(get_map_block_at(cx, cy));
    unsigned int edges = 0;
    for (int side = 0; side < WallFaceCount; ++side)
    {
        const int nx = cx + 2 * wall_neighbor[side][0], ny = cy + 2 * wall_neighbor[side][1];
        const struct Map *neighbor = get_map_block_at(nx, ny);
        if (!map_block_revealed(neighbor, my_player_number) || (neighbor->flags & SlbAtFlg_Blocking)
            || get_map_floor_height(neighbor) != z)
            edges |= 1u << side;
    }
    // Interior, west edge, northwest corner, north-south crossing, east-facing end, isolated slab.
    static const unsigned char shape_edges[BridgeShapes] = {0, 4, 5, 12, 7, 15};
    const unsigned int original_edges = edges;
    const int stone = liquid == WallTextureLava || liquid == WallTextureToxic;
    const enum WallTextureLayer material = stone ? WallTextureBridgeStoneMesh : WallTextureBridgeWoodMesh;
    for (unsigned int rotation = 0; rotation < WallFaceCount; ++rotation)
    {
        for (int shape = 0; shape < BridgeShapes; ++shape)
        {
            if (edges != shape_edges[shape])
                continue;
            if (nexus_bridges)
            {
                // Deck bits: 64 marks the deck, 16 and 32 pick the plain, edge or junction surface.
                const unsigned char team = mesh_team_colour(slabmap_owner(get_slabmap_block(sx, sy))) | 128;
                const unsigned char surface = shape == 0 ? 2 : shape == 3 ? 0 : 1;
                const int wx = subtile_coord_center(cx), wy = subtile_coord_center(cy);
                const TbBool drawn = queue_scaled_prop_tinted(&nexus_bridge_parts[NexusBridgeDecks + stone], material,
                    wx, wy, z, rotation, 1.f, 1.f, 1.f, team | 64 | (surface << 4))
                    && queue_scaled_prop_tinted(&nexus_bridge_parts[stone * BridgeShapes + shape], material,
                    wx, wy, z, rotation, 1.f, 1.f, 1.f, team);
                *state = drawn ? BridgeDrawn : BridgeFallback;
                if (drawn)
                {
                    // Lanterns light the oak rails. Vents glow below the basalt parapets.
                    for (int side = 0; side < WallFaceCount; ++side)
                        if (original_edges & (1u << side))
                            project_fixture_light(wx + 300 * wall_neighbor[side][0], wy + 300 * wall_neighbor[side][1],
                                z + (stone ? 40 : 180), 0, 0, stone ? 1.2f : 1.45f, stone ? .5f : .62f);
                }
                return drawn;
            }
            const TbBool drawn = queue_static_room_prop(&bridge_parts[stone * BridgeShapes + shape], material,
                subtile_coord_center(cx), subtile_coord_center(cy), z, rotation, 1.f, 1.f);
            *state = drawn ? BridgeDrawn : BridgeFallback;
            return drawn;
        }
        // Rotate the map's edge mask back into the source piece's orientation.
        edges = rotate_room_edges(edges);
    }
    *state = BridgeFallback;
    return false;
}

static void draw_authored_wall_connector(int x, int y, int height)
{
    if (x < 0 || x > MAX_SUBTILES_X || y < 0 || y > MAX_SUBTILES_Y || drawn_wall_connectors[y][x])
        return;
    drawn_wall_connectors[y][x] = queue_static_room_prop(&wall_panel_parts[WallPanelSections],
        WallTexturePanelConnector, subtile_coord(x, 0), subtile_coord(y, 0), COORD_PER_STL,
        0, 1.f, (height - 1) / (float)WallMeshBands);
}

// Bit 4 selects the vault atlas. Paving uses the low nibble for nearby
// walls instead of heraldry, and bit 6 when a plinth is present.
enum { VaultFinish = 16, VaultPaving = 32, VaultOccupied = 64 };
static TbBool queue_vault_piece(enum VaultPart part, int x, int y, int z, unsigned int rotation,
    float scale, float height, unsigned char team)
{
    return queue_scaled_prop_tinted(&vault_model[part], WallTextureHeartSteps, x, y, z,
        rotation, scale, scale, height, team | VaultFinish);
}

static TbBool queue_treasury_prop(enum TreasuryPart piece, int x, int y, int z, unsigned int rotation,
    float width_scale, float height_scale)
{
    const enum WallTextureLayer material = piece == TreasuryLargePile ? WallTextureTreasuryGoldLarge
        : piece >= TreasurySmallPile ? WallTextureTreasuryGold : WallTextureTreasuryTrim;
    return queue_static_room_prop(&treasury_model[piece], material, x, y, z, rotation, width_scale, height_scale);
}

static TbBool queue_lair_pen_prop(enum LairPenPart piece, int x, int y, int z, unsigned int rotation,
    float width_scale, float height_scale)
{
    static const enum WallTextureLayer materials[LairPenPartCount] = {
        WallTextureLairWood, WallTextureLairWood, WallTextureLairLight, WallTextureLairBed, WallTextureLairBed,
        WallTexturePenWood, WallTexturePenProps, WallTexturePenProps, WallTexturePenProps, WallTexturePenProps,
        WallTexturePenProps,
    };
    return queue_static_room_prop(&lair_pen_model[piece], materials[piece], x, y, z, rotation, width_scale, height_scale);
}

static void queue_roost_piece(enum RoostPart part, int x, int y, int z, unsigned int rotation,
    float scale, float height, unsigned char team)
{
    // The low nibble carries ownership. The upper bits select timber and lamp falloff.
    const unsigned char flags = 128 | (part == RoostWall ? 64 : 0);
    queue_scaled_prop_tinted(&roost_model[part], WallTextureHeartSteps, x, y, z,
        rotation, scale, scale, height, team | flags);
}

static void queue_lair_decor(enum LairDecorPart part, int x, int y, int z, unsigned int rotation,
    float scale, float height, unsigned char team)
{
    const unsigned char flags = 32 | (part == LairAlcove || part == LairCurtain ? 64 : 0);
    queue_scaled_prop_tinted(&lair_decor[part], WallTextureHeartSteps, x, y, z,
        rotation, scale, scale, height, team | flags);
}

static void queue_room_spark(int x, int y, int z, float radius, float seed, float age, int style);

static void queue_temple_incense(int x, int y, int z, int rotation)
{
    const int dx[4] = {-44,0,44,0}, dy[4] = {0,-44,0,44};
    const float time = corridor_lights.kit_time;
    for (int i=0; i<12; ++i)
    {
        const float age = fmodf(.51f*time+i/12.f,1.f);
        const float angle = 7.f*age - 2.3f*time + x*.021f;
        queue_room_spark(x+dx[rotation]+lroundf(45*age*sinf(angle)),
            y+dy[rotation]+lroundf(27*age*cosf(angle)),z+391+lroundf(age*354),
            .086f+.231f*age,angle,age,6);
    }
}

static void queue_graveyard_prop(enum GraveyardPart part, int x, int y, int z,
    unsigned int rotation, float depth, float height, unsigned char team)
{
    queue_scaled_prop_tinted(&graveyard_model[part], WallTextureCryptBones, x, y, z,
        rotation, 1.f, depth, height, team | 128);
}

static void queue_barracks_prop(enum BarracksPart part, int x, int y, int z,
    unsigned int rotation, float depth, float height, unsigned char team)
{
    queue_scaled_prop_tinted(&barracks_model[part], WallTextureGarrisonDecor, x, y, z,
        rotation, 1.f, depth, height, team | 128);
}

static void queue_temple_prop(enum TemplePart part, int x, int y, int z,
    unsigned int rotation, float depth, float height, unsigned char team)
{
    queue_scaled_prop_tinted(&temple_model[part], WallTextureSanctuaryProps, x, y, z,
        rotation, 1.f, depth, height, team | 128);
}

static void queue_scavenger_prop(enum ScavengerPart part, int x, int y, int z,
    unsigned int rotation, float depth, float height, unsigned char team)
{
    const unsigned char flags = part == ScavengerWall ? 16 : part == ScavengerBasin ? 32 : 0;
    queue_scaled_prop_tinted(&scavenger_model[part], WallTextureBarracksRack, x, y, z,
        rotation, 1.f, depth, height, team | 128 | flags);
}

static TbBool queue_workshop_prop(enum WorkshopPart part, int x, int y, int z,
    unsigned int rotation, float height, unsigned char team)
{
    const unsigned char flags = part == WorkshopFirebox ? 16 : part == WorkshopForge ? 32 : 0;
    return queue_scaled_prop_tinted(&workshop_model[part], WallTextureFoundryAnvil, x, y, z,
        rotation, 1.f, 1.f, height, team | 128 | flags);
}

static TbBool queue_chamber_prop(enum ChamberPart part, int x, int y, int z,
    unsigned int rotation, float height, unsigned char team)
{
    const unsigned char flags = part == ChamberLamp ? 16 : part == ChamberCoals ? 32 : 0;
    return queue_scaled_prop_tinted(&chamber_model[part], WallTextureTortureConnector, x, y, z,
        rotation, 1.f, 1.f, height, team | 128 | flags);
}

static TbBool queue_prison_prop(enum PrisonPart part, int x, int y, int z,
    unsigned int rotation, float height, unsigned char team)
{
    return queue_scaled_prop_tinted(&prison_model[part], WallTexturePrisonProps, x, y, z,
        rotation, 1.f, 1.f, height, team | 128 | (part == PrisonLamp ? 16 : 0));
}

static TbBool queue_training_prop(enum TrainingPart part, int x, int y, int z,
    unsigned int rotation, float height, unsigned char team)
{
    return queue_scaled_prop_tinted(&training_model[part], WallTextureBarracksDummy, x, y, z,
        rotation, 1.f, 1.f, height, team | 128 | (part == TrainingLamp ? 16 : part == TrainingPanel ? 32 : 0));
}

static TbBool queue_library_prop(enum LibraryPart part, int x, int y, int z,
    unsigned int rotation, float height, unsigned char team)
{
    const float scale = part == LibraryGlobe ? .94f : 1.f;
    const unsigned char lamp = part == LibraryNiche ? 16 : part == LibraryDesk ? 32 : part == LibraryShelf ? 64 : 0;
    return queue_scaled_prop_tinted(&library_model[part], WallTextureArchivesShelf, x, y, z,
        rotation, scale, scale, height, team | 128 | lamp);
}

static void queue_room_kit_support(const struct RoomTerrainKit *kit, TbBool pillar, int x, int y, int z, int height)
{
    if (graveyard_model && kit->floor == SlbT_GRAVEYARD)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x),coord_subtile(y));
        queue_graveyard_prop(GraveyardPier,x,y,z,0,1.f,height/(4.f*COORD_PER_STL),mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (barracks_model && kit->floor == SlbT_BARRACKS)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_barracks_prop(BarracksPier,x,y,z,0,1.f,min(1.f,height/(4.f*COORD_PER_STL)),mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (temple_model && kit->floor == SlbT_TEMPLE)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_temple_prop(TemplePier,x,y,z,0,1.f,min(1.f,height/(4.f*COORD_PER_STL)),mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (kit->floor == SlbT_SCAVENGER)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_scavenger_prop(ScavengerPier,x,y,z,0,1.f,height/(4.f*COORD_PER_STL),mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (workshop_model && kit->floor == SlbT_WORKSHOP)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_workshop_prop(WorkshopPier, x, y, z, 0, height / (4.f*COORD_PER_STL), mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (chamber_model && kit->floor == SlbT_TORTURE)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_chamber_prop(ChamberPier, x, y, z, 0, height / (4.f*COORD_PER_STL), mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (prison_model && kit->floor == SlbT_PRISON)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_prison_prop(PrisonPier, x, y, z, 0, height / (4.f * COORD_PER_STL), mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (kit->extra_theme != 0)
    {
        const int theme = kit->extra_theme - 1;
        const float scale = pillar ? 1.25f : 1.f;
        if (theme >= ExtraRoomThemes)
        {
            const int room = theme - ExtraRoomThemes;
            if (nexus_connector_layer[room] != WallTextureNone)
                queue_static_room_prop(&nexus_room_parts[NexusRoomConnector + room], nexus_connector_layer[room],
                    x, y, z, 0, scale, height / nexus_connector_height[room]);
        }
        else
            queue_static_room_prop(&extra_room_parts[ExtraRoomConnector + theme], extra_connector_layer[theme],
                x, y, z, 0, scale, height / extra_connector_height[theme]);
        return;
    }
    if (training_model && kit->floor == SlbT_TRAINING)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_training_prop(TrainingPier, x, y, z, 0, height / (4.f * COORD_PER_STL), mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (library_model && kit->floor == SlbT_LIBRARY)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_library_prop(LibraryPier, x, y, z, 0, height / (4.f * COORD_PER_STL), mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (kit->profiles == NULL)
    {
        static const float panel_height[] = {809.f, 801.f, 923.f};
        const int index = kit->wall_layer - WallTexturePanelBarracks;
        const float scale = height / panel_height[index];
        const float width = kit->floor == SlbT_LIBRARY && !pillar ? 1.36f : pillar ? 1.25f : 1.f;
        queue_static_room_prop(&work_room_parts[WorkRoomBarracksConnector + index], kit->wall_layer,
            x, y, z, 0, width, scale);
        return;
    }
    if (kit->floor == SlbT_TREASURE)
    {
        if (nexus_treasury)
        {
            queue_vault_piece(VaultPier, x, y, z, 0, 1.f, height / (4.f * COORD_PER_STL), 0);
            return;
        }
        const float scale = height / 813.f;
        queue_treasury_prop(TreasuryConnector, x, y, z, 0, pillar ? 1.34f : 1.f, pillar ? scale : min(scale, 1.f));
        return;
    }
    if (lair_decor && kit->floor == SlbT_LAIR)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_lair_decor(LairJamb, x, y, z, 0, 1.f, height / (4.f * COORD_PER_STL), mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    if (nexus_hatchery && kit->floor == SlbT_GARDEN)
    {
        const struct SlabMap *slab = get_slabmap_for_subtile(coord_subtile(x), coord_subtile(y));
        queue_roost_piece(RoostPier, x, y, z, 0, 1.f, height / (4.f * COORD_PER_STL), mesh_team_colour(slabmap_owner(slab)));
        return;
    }
    const enum LairPenPart piece = kit->floor == SlbT_LAIR ? (pillar ? LairSupport : LairConnector) : PenConnector;
    const float authored = piece == LairSupport ? 786.f : piece == LairConnector ? 828.f : 815.f;
    const float scale = height / authored;
    queue_lair_pen_prop(piece, x, y, z, 0, pillar ? 1.75f : 1.1f, pillar ? scale : min(scale, 1.f));
}

static int visible_wall_height(int x, int y)
{
    if (x < 0 || y < 0 || x >= game.map_subtiles_x || y >= game.map_subtiles_y)
        return 0;
    const struct Map *map = get_map_block_at(x, y);
    if ((map->flags & (SlbAtFlg_Blocking | SlbAtFlg_IsDoor)) != SlbAtFlg_Blocking
        || !map_block_revealed(map, my_player_number))
        return 0;
    const unsigned short mask = rendered_column_mask(map, get_map_column(map), x, y, lens_mode == 0 && settings.video_cluedo_mode);
    return floor_height_table[mask & 0xff];
}

static int room_kit_boundary_wall_height(const struct RoomTerrainKit *kit, int x, int y,
    enum WallFaceDirection side, PlayerNumber owner)
{
    // The slab centre is one subtile in from the edge. Look one beyond it.
    const int nx = x + 2 * wall_neighbor[side][0], ny = y + 2 * wall_neighbor[side][1];
    const struct SlabMap *wall = get_slabmap_for_subtile(nx, ny);
    if (!is_room_kit_wall(kit, wall) || slabmap_owner(wall) != owner)
        return 0;
    return visible_wall_height(nx, ny);
}

static const unsigned char room_wall_prop_rotation[WallFaceCount] = {0, 2, 3, 1};

static void queue_lair_details(int x, int y, int wx, int wy, int z, const int walls[WallFaceCount],
    unsigned char edges, unsigned char team)
{
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x), subtile_slab(y));
    for (int side = 0; side < WallFaceCount; ++side)
    {
        if (!(edges & (1u << side)))
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const unsigned int rotation = room_wall_prop_rotation[side];
        if (!(layout->walls & (1u << side)))
        {
            queue_lair_decor(LairBorder, wx+dx*341, wy+dy*341, z, rotation, 1.f, 1.f, team);
            continue;
        }
        const TbBool table = layout->part == LairTable && layout->side == side;
        if (table)
            queue_lair_decor(LairTable, wx+layout->x, wy+layout->y, z, rotation, layout->scale, .86f, team);
        if ((lens_mode == 0 && settings.video_cluedo_mode) || walls[side]*COORD_PER_STL <= z)
            continue;
        const float height = (walls[side]*COORD_PER_STL-z) / (4.f*COORD_PER_STL);
        queue_lair_decor(table ? LairCurtain : LairAlcove, wx+dx*368, wy+dy*368,
            z, rotation, 1.f, height, team);
    }
}

static void queue_roost_details(int x, int y, int wx, int wy, int z, const int walls[WallFaceCount],
    unsigned char edges, unsigned char team)
{
    const TbBool cutaway = lens_mode == 0 && settings.video_cluedo_mode;
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x), subtile_slab(y));
    for (int side = 0; side < WallFaceCount; ++side)
    {
        if (!(edges & (1u << side)))
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const unsigned int rotation = room_wall_prop_rotation[side];
        const struct Map *edge = get_map_block_at(x+dx, y+dy);
        const int board = floor_height_table[rendered_column_mask(edge, get_map_column(edge), x+dx, y+dy, false)];
        const int rise = board * COORD_PER_STL;
        if (layout->walls & (1u << side))
        {
            // The visible height already includes cutaway. Keep the shelves and
            // their ladder together on the remaining wall.
            if (walls[side] <= board)
                continue;
            const float scale = (walls[side]-board) / 4.f;
            const int px = wx+dx*352, py = wy+dy*352;
            queue_roost_piece(RoostWall, px, py, rise, rotation, 1.f, scale, team);
            if (layout->part == RoostLadder && side == layout->side)
                queue_roost_piece(RoostLadder, px, py, rise, rotation, 1.f, scale, team);
        }
        else
            queue_roost_piece(RoostDrain, wx+dx*329, wy+dy*329, rise, rotation, 1.f, 1.f, team);
    }
    if (layout->part != RoostPartCount && layout->part != RoostLadder)
    {
        const float height = layout->part == RoostCoop ? (cutaway ? .56f : .86f) : layout->scale;
        queue_roost_piece(layout->part, wx+layout->x, wy+layout->y, z,
            room_wall_prop_rotation[layout->side], layout->scale, height, team);
    }
}

static void queue_pen_details(int x, int y, int wx, int wy, int z, const int walls[WallFaceCount],
    unsigned char edges)
{
    const TbBool cutaway = lens_mode == 0 && settings.video_cluedo_mode;
    if (!cutaway)
    {
        const int half_slab = STL_PER_SLB * COORD_PER_STL / 2;
        for (int side = 0; side < WallFaceCount; ++side)
        {
            if (walls[side] == 0)
                continue;
            const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
            // The fixtures sit at the wall's raised boardwalk, which can
            // be a subtile higher than the floor at the centre of this slab.
            const int sx = x + dx, sy = y + dy;
            const struct Map *edge = get_map_block_at(sx, sy);
            const int boardwalk = floor_height_table[rendered_column_mask(edge, get_map_column(edge), sx, sy, false)];
            const int wall_span = walls[side] - boardwalk;
            if (wall_span < 3)
                continue;
            const unsigned int variant = terrain_variant_key(x + 2 * dx, y + 2 * dy, (side ^ 1) + 23) % LairPenWallVariants;
            queue_lair_pen_prop(PenLamp + variant, wx + (half_slab - 75) * dx, wy + (half_slab - 75) * dy,
                boardwalk * COORD_PER_STL, room_wall_prop_rotation[side], 1.f, wall_span * COORD_PER_STL / 800.f);
        }
    }
    if (pen_shelter_at(subtile_slab(x), subtile_slab(y)))
    {
        int side = WallFaceBack;
        for (int next = 0; next < WallFaceCount; ++next)
        {
            if (edges & (1u << next))
            {
                side = next;
                break;
            }
        }
        queue_lair_pen_prop(PenShelter, wx + 94 * wall_neighbor[side][0], wy + 94 * wall_neighbor[side][1],
            z, room_wall_prop_rotation[side], 0.58f, cutaway ? 0.52f : 0.72f);
    }
}

static void project_fixture_light(int x, int y, int z, int dx, int dy, float radius, float intensity);

// The gate is a passable doorway. Slide its grille aside as a creature
// approaches, including a worker carrying a prisoner. No change to routing.
static int prison_grille_slide(int wx, int wy)
{
    const int x = coord_subtile(wx), y = coord_subtile(wy);
    float nearest = COORD_PER_STL;
    for (int row = y-1; row <= y+1; ++row)
    for (int col = x-1; col <= x+1; ++col)
    {
        ThingIndex i = get_mapwho_thing_index(get_map_block_at(col, row));
        for (int guard = 0; i && guard < THINGS_COUNT; ++guard)
        {
            const struct Thing *thing = thing_get(i);
            if (thing_is_invalid(thing))
                break;
            i = thing->next_on_mapblk;
            if (thing->class_id != TCls_Creature)
                continue;
            const float dx = interpolate_synced(thing->previous_mappos.x.val, thing->mappos.x.val) - wx;
            const float dy = interpolate_synced(thing->previous_mappos.y.val, thing->mappos.y.val) - wy;
            nearest = fminf(nearest, fmaxf(fabsf(dx),fabsf(dy)));
        }
    }
    const float f = clamp((COORD_PER_STL-nearest) / (COORD_PER_STL*.43f), 0.f, 1.f);
    return lroundf(1.12f*COORD_PER_STL*f*f*(3.f-2.f*f));
}

static void queue_prison_details(int x, int y, int wx, int wy, int z, const int walls[WallFaceCount],
    unsigned char team)
{
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x), subtile_slab(y));
    const float cage_height = lens_mode == 0 && settings.video_cluedo_mode ? .36f : 1.f;
    if (layout->part == PrisonPallet || layout->part == PrisonPail || layout->part == PrisonHatch)
        queue_prison_prop(layout->part, wx+layout->x, wy+layout->y, z, 0, 1.f, team);
    for (int i = 0; i < 4; ++i)
    {
        if (!(layout->corners & (1u << i)))
            continue;
        const int dx = (i & 1) ? 1 : -1, dy = (i & 2) ? 1 : -1;
        queue_prison_prop(PrisonCorner, wx+dx*COORD_PER_STL, wy+dy*COORD_PER_STL, z, 0, cage_height, team);
    }
    for (int side = 0; side < WallFaceCount; ++side)
    {
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const unsigned rotation = room_wall_prop_rotation[side];
        if (layout->bars & (1u << side))
        {
            const int bx = wx+dx*COORD_PER_STL, by = wy+dy*COORD_PER_STL;
            const TbBool gate = (layout->gates & (1u << side)) != 0;
            queue_prison_prop(gate ? PrisonGate : PrisonBars, bx, by, z, rotation, cage_height, team);
            if (gate)
            {
                const int gx = bx-72*dx, gy = by-72*dy;
                const int slide = prison_grille_slide(gx, gy);
                queue_prison_prop(PrisonDoor, gx-dy*slide, gy+dx*slide, z, rotation, cage_height, team);
            }
        }
        if (!(layout->walls & (1u << side)) || walls[side]*COORD_PER_STL <= z)
            continue;
        const float height = (walls[side]*COORD_PER_STL-z) / (4.f*COORD_PER_STL);
        const int along = subtile_slab(dx ? y : x);
        const enum PrisonPart part = height <= .25f ? PrisonLowWall : along % 3 ? PrisonWindow : PrisonLamp;
        if (queue_prison_prop(part, wx+dx*362, wy+dy*362, z, rotation,
            part == PrisonLowWall ? 4.f*height : height, team) && part == PrisonLamp)
            project_fixture_light(wx+dx*207, wy+dy*207, z+lroundf(505*height), 0, 0, 2.14f, .88f);
    }
}

static void queue_training_details(int x, int y, int wx, int wy, int z, const int walls[WallFaceCount],
    unsigned char team)
{
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x), subtile_slab(y));
    for (int side = 0; side < WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)))
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const unsigned rotation = room_wall_prop_rotation[side];
        if (layout->part == TrainingRack && layout->side == side)
            queue_training_prop(TrainingRack, wx+dx*204, wy+dy*204, z, rotation, 1.f, team);
        if (walls[side]*COORD_PER_STL <= z)
            continue;
        const float height = (walls[side]*COORD_PER_STL-z) / (4.f*COORD_PER_STL);
        const int along = subtile_slab(dx ? y : x);
        const enum TrainingPart part = height <= .25f ? TrainingLowRail : along % 2 ? TrainingLamp : TrainingPanel;
        if (queue_training_prop(part, wx+dx*362, wy+dy*362, z, rotation,
            part == TrainingLowRail ? 4.f*height : height, team) && part == TrainingLamp)
            project_fixture_light(wx+dx*215, wy+dy*215, z+lroundf(551*height), 0, 0, 1.85f, .72f);
    }
}

static void queue_library_details(int x, int y, int wx, int wy, int z, const int walls[WallFaceCount],
    unsigned char team)
{
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x), subtile_slab(y));
    if (layout->part == LibraryDesk || layout->part == LibraryGlobe)
    {
        if (queue_library_prop(layout->part, wx, wy, z, layout->side, 1.f, team) && layout->part == LibraryDesk)
            project_fixture_light(wx + (layout->side ? 11 : -140), wy - (layout->side ? 140 : 11),
                z+389, 0, 0, 1.54f, .64f);
    }
    for (int side = 0; side < WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side]*COORD_PER_STL <= z)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]*COORD_PER_STL-z) / (4.f*COORD_PER_STL);
        const int along = subtile_slab(dx ? y : x);
        const enum LibraryPart part = height <= .25f ? LibraryLowShelf : along % 2 ? LibraryShelf : LibraryNiche;
        if (queue_library_prop(part, wx+dx*362, wy+dy*362, z, room_wall_prop_rotation[side],
            part == LibraryLowShelf ? 4.f*height : height, team) && part == LibraryNiche)
            project_fixture_light(wx+dx*265, wy+dy*265, z+lroundf(401*height), 0, 0, 1.36f, .65f);
    }
}

static void queue_archives_decor(int x, int y, int wx, int wy, int z, unsigned char wall_edges)
{
    if (archives_decor_layer <= 0)
        return;
    const enum WallTextureLayer layer = (enum WallTextureLayer)(WALL_TEXTURE_MODEL_BASE + archives_decor_layer);
    const unsigned int key = terrain_variant_key(x, y, 65);
    if (archives_study_at(subtile_slab(x), subtile_slab(y)))
    {
        queue_static_room_prop(&archives_decor[ArchivesStudy], layer, wx, wy, z, key & 3u, 0.82f, 0.88f);
        return;
    }
    if (key % 3 != 0)
        return;

    // Study supplies belong against a wall. Central study furniture sits on the floor.
    for (int i = 0; i < WallFaceCount; ++i)
    {
        const int side = (key + i) % WallFaceCount;
        if (!(wall_edges & (1u << side)))
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const int along = (key & 8u) ? 164 : -164;
        const int clutter = ArchivesClutterA + ((key >> 4) & 3u);
        queue_static_room_prop(&archives_decor[clutter], layer, wx + 145 * dx + along * dy,
            wy + 145 * dy + along * dx, z, (key >> 6) & 3u, 0.48f, 0.64f);
        break;
    }
}

static TbBool inner_room_slab(SlabCodedCoords room, MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    for (int dy = -1; dy <= 1; ++dy)
    for (int dx = -1; dx <= 1; ++dx)
    {
        const struct SlabMap *slab = get_slabmap_block(slb_x + dx, slb_y + dy);
        if (slabmap_block_invalid(slab) || slab->room_index != room)
            return false;
    }
    return true;
}

/** One slab per 3x3 block of a room's inner slabs, counted from the room's inner edge. */
static TbBool room_centrepiece_slab(MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    const SlabCodedCoords room = get_slabmap_block(slb_x, slb_y)->room_index;
    #define INNER(sx, sy) inner_room_slab(room, sx, sy)
    if (room == 0 || !INNER(slb_x, slb_y))
        return false;
    int west = 0, north = 0;
    while (west < 64 && INNER(slb_x - west - 1, slb_y))
        west++;
    while (north < 64 && INNER(slb_x, slb_y - north - 1))
        north++;
    #undef INNER
    return west % 3 == 0 && north % 3 == 0;
}

static TbBool queue_wfto_prop(enum WftoProp prop, const struct Coord3d *pos,
    int yaw, int pitch, float phase, float scale, unsigned char material_flags, float piglet_stride);

static const struct CreatureMesh *creature_detail(const struct CreatureMesh *base, float pixels, unsigned int *quality);
static float creature_pixels(const struct CreatureMesh *mesh, int x, int y, int z);

/* Creature-specific torture devices. A Dark Mistress being broken is strapped to the rack
 * (models/torture_table.knm); her kinky sessions use the round table (models/torture_machine.knm).
 * Both devices are exported at 280 map units per metre, and her TortureDevice and KinkyDevice
 * clips are authored in each device's frame, so she is drawn at the device's scale
 * with the device's heading and origin. The Archer's conversion chair has its own
 * matched scale and uses the normal torture station only. Other occupants use the shared device. */
#define TORTURE_DEVICE_OCCUPANT_SCALE .74f
// The shared device's surface above its base (144 model units at scale 1.48) plus its 21 unit lift.
#define TORTURE_SHARED_SURFACE 234

static const struct Thing *occupied_torture_station(const struct Thing *occupant)
{
    if (!thing_exists(occupant) || occupant->class_id != TCls_Creature
        || !creature_is_being_tortured_including_kinky(occupant))
        return NULL;
    const struct CreatureControl *ctrl = creature_control_get_from_thing(occupant);
    if (creature_control_invalid(ctrl) || ctrl->tortured.visual_state != CTVS_TortureInDevice)
        return NULL;
    const struct Thing *station = thing_get(ctrl->tortured.assigned_torturer);
    if (!thing_exists(station) || station->class_id != TCls_Object || station->model != ObjMdl_Torturer
        || station->torturer.belongs_to != occupant->index || !(station->rendering_flags & TRF_Invisible))
        return NULL;
    return station;
}

static TbBool is_avatar_actor(const struct Thing *thing)
{
    return thing_is_creature(thing) && strcasecmp(creature_code_name(thing->model), "AVATAR") == 0;
}

static const struct CreatureMesh *room_actor_model(const char *name)
{
    const struct CreatureMesh *mesh = creature_mesh_named(name);
    return mesh && WorldViewRenderer_ModelMaterialLayer(mesh->texture) > 0 ? mesh : NULL;
}

static float avatar_station_turns(const struct Thing *occupant)
{
    const struct CreatureControl *ctrl = creature_control_get_from_thing(occupant);
    const float elapsed = (float)get_gameturn() - ctrl->tortured.state_start_turn;
    return max(0.f, interpolate_synced(elapsed-1.f, elapsed));
}

static const struct CreatureMesh *torture_device_for(const struct Thing *occupant)
{
    if (!render_wall_materials || !thing_exists(occupant) || occupant->class_id != TCls_Creature)
        return NULL;
    if (is_avatar_actor(occupant) && creature_is_being_tortured(occupant))
        return room_actor_model("avatar_braced") ? room_actor_model("avatar_frame") : NULL;
    const char *code = creature_code_name(occupant->model);
    const TbBool archer = strcasecmp(code, "ARCHER") == 0;
    if (!archer && strcasecmp(code, "DARK_MISTRESS") != 0)
        return NULL;
    const TbBool kinky = !creature_is_being_tortured(occupant);
    if (archer && kinky)
        return NULL;
    const struct CreatureMesh *body = creature_mesh_for_model(occupant->model);
    if (body == NULL || creature_mesh_find_clip(body, kinky ? "KinkyDevice" : "TortureDevice") < 0)
        return NULL;
    const struct CreatureMesh *device = creature_mesh_named(archer ? "archer_chair" : (kinky ? "torture_machine" : "torture_table"));
    if (device == NULL || WorldViewRenderer_ModelMaterialLayer(device->texture) <= 0)
        return NULL;
    return device;
}

// A paired chair waits at frame zero until the lift arrives. Both rigs then
// use the same simulation time, including during a pause or a skipped draw.
static float device_phase(const struct CreatureMesh *mesh, int clip, unsigned int seed, float turns)
{
    if (turns < 0.f)
        return creature_mesh_time_progress(mesh, clip, seed);
    const struct CreatureMeshClip *c = &mesh->clip[clip];
    const float frame = turns * c->fps / max(turns_per_second, 1);
    return c->loop ? fmodf(frame / c->frames, 1.f) : min(1.f, frame / max(1, c->frames-1));
}

static TbBool queue_device_model(const struct CreatureMesh *base, int x, int y, int z, int yaw, unsigned int seed,
    float turns)
{
    const int layer = WorldViewRenderer_ModelMaterialLayer(base->texture);
    if (layer <= 0 || WALL_TEXTURE_MODEL_BASE + layer > UINT16_MAX)
        return false;
    unsigned int quality;
    const struct CreatureMesh *mesh = creature_detail(base, creature_pixels(base, x, y, z), &quality);
    if (mesh == NULL)
        return false;
    const int idle = creature_mesh_find_clip(mesh, "Idle");
    static float posed[CreatureMeshMaxVertices][3];
    creature_mesh_pose(mesh, idle < 0 ? 0 : idle, idle < 0 ? 0.f : device_phase(mesh, idle, seed, turns), posed);
    const float angle = (yaw & ANGLE_MASK) * (float)(2.0 * M_PI / DEGREES_360);
    const float sn = sinf(angle), cs = cosf(angle);
    struct EngineCoord *projected = creature_projection;
    for (unsigned int i = 0; i < mesh->vertices; ++i)
    {
        const float px = posed[i][0], py = posed[i][1];
        projected[i] = project_mesh_point(x + lroundf(cs * px - sn * py), y + lroundf(sn * px + cs * py),
            z + lroundf(posed[i][2]));
    }
    if (base->lod_count > 0 && mesh != &base->lods[base->lod_count - 1])
        detailed_creature_faces += mesh->faces;
    unsigned char *faces = creature_faces;
    const float lx = 0.30f, ly = 0.42f, lz = 0.86f;
    for (unsigned int i = 0; i < mesh->faces; ++i)
    {
        const unsigned char *src = mesh->face_data + i * 6;
        unsigned char *dst = faces + i * MeshFaceBytes;
        memcpy(dst, src, 6);
        const float *a = posed[mesh_word(src)], *b = posed[mesh_word(src + 2)], *c = posed[mesh_word(src + 4)];
        const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
        const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
        const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        const float len = sqrtf(nx * nx + ny * ny + nz * nz);
        const float lambert = len > 1e-6f ? fabsf(nx * lx + ny * ly + nz * lz) / len : 1.f;
        dst[6] = (unsigned char)lroundf(255.f * (0.42f + 0.58f * lambert));
    }
    const int light = get_subtile_lightness(&game.lish, coord_subtile(x), coord_subtile(y));
    const int shade = clamp(light + 2400, 6000, 14000);
    const enum WallTextureLayer material = (enum WallTextureLayer)(WALL_TEXTURE_MODEL_BASE + layer);
    struct PropMeshPart part = {mesh->vertices, mesh->faces, 0, mesh->vertex_data, faces, NULL};
    if (strcmp(base->texture, "avatar_frame.png") == 0)
    {
        // Rune faces end each LOD and sample the reserved bottom-right swatches.
        // The enamel and timber use the ordinary room light.
        while (part.faces > 0)
        {
            const unsigned char *face = faces + (part.faces - 1) * MeshFaceBytes;
            const unsigned char *uv = mesh->vertex_data + 10 * mesh_word(face) + 6;
            if (mesh_word(uv) < 64250 || mesh_word(uv + 2) < 65100)
                break;
            --part.faces;
        }
        const unsigned int ordinary = part.faces;
        queue_prop_faces(&part, projected, material, shade, 0, 0);
        part.faces = mesh->faces - ordinary;
        part.face_data = faces + ordinary * MeshFaceBytes;
        const float phase = device_phase(mesh, 0, seed, turns);
        const float pulse = .82f + .18f * cosf(phase * 8.f * (float)M_PI);
        const unsigned char emission = 1 + (unsigned char)(pulse * 12.f * min(1.f, phase * 1.45f));
        queue_prop_faces(&part, projected, material, shade, 0, emission);
    }
    else
        queue_prop_faces(&part, projected, material, shade, 0, 0);
    return true;
}

// A lift is keyed to the native assignment. Derive both transforms from the
// same game turn so pausing, camera cuts and returning to the room stay in sync.
struct ChamberLift {
    int deck;
    int suspension;
    TbBool device;
    float seated;
    float cycle_turns;
};

static float chamber_ease(float t)
{
    t = clamp(t, 0.f, 1.f);
    return t*t*(3.f-2.f*t);
}

static struct ChamberLift chamber_lift(const struct Thing *station)
{
    struct ChamberLift lift = {0};
    if (!thing_exists(station) || station->model != ObjMdl_Torturer || !(station->rendering_flags & TRF_Invisible)
        || !station->torturer.belongs_to)
        return lift;
    const struct Thing *occupant = thing_get(station->torturer.belongs_to);
    if (!thing_exists(occupant) || occupant->class_id != TCls_Creature || !creature_is_being_tortured_including_kinky(occupant))
        return lift;
    const struct CreatureControl *ctrl = creature_control_get_from_thing(occupant);
    if (ctrl->tortured.assigned_torturer != station->index || ctrl->tortured.visual_state != CTVS_TortureInDevice)
        return lift;
    const float elapsed = get_gameturn() - ctrl->tortured.state_start_turn;
    const float t = interpolate_synced(elapsed-1.f, elapsed);
    const float down = chamber_ease((t-9.f)/17.f);
    const float up = chamber_ease((t-30.f)/32.f);
    lift.deck = lroundf(-816.f*(down-up));
    lift.device = t >= 29.f;
    lift.seated = up;
    lift.cycle_turns = max(0.f, t - 62.f);
    // Clear the hatch before it falls, then settle onto the temporary
    // model's centre surface, 144 model units above its base at scale 1.48.
    lift.suspension = lroundf(291.f*chamber_ease(t/10.f) - 57.f*chamber_ease((t-56.f)/10.f));
    return lift;
}

// A reserved station can still be across the room. Keep the walking cycle
// until arrival and show the mounted whip only when its axle is in place.
static int torture_transition_clip(const struct CreatureMesh *mesh, const struct Thing *station, int clip)
{
    const char *name = mesh->clip[clip].name;
    int alternate = -1;
    if (station == NULL)
    {
        if (strcasecmp(name, "Walk") == 0 || strcasecmp(name, "Run") == 0)
            alternate = creature_mesh_find_clip(mesh, "UnarmedWalk");
        else if (strcasecmp(name, "Torture") != 0)
            alternate = creature_mesh_find_clip(mesh, "UnarmedIdle");
    }
    else if (chamber_model && strcasecmp(name, "KinkyDevice") == 0)
    {
        const struct ChamberLift lift = chamber_lift(station);
        if (!lift.device || lift.deck != 0 || lift.suspension != TORTURE_SHARED_SURFACE)
            alternate = creature_mesh_find_clip(mesh, "KinkyLift");
    }
    // All alternates use the same normalized phase. Older packs have none.
    return alternate < 0 ? clip : alternate;
}

static void queue_chamber_details(int x, int y, int wx, int wy, int z, const int walls[WallFaceCount], unsigned char team)
{
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x), subtile_slab(y));
    const struct Thing *station = find_base_thing_on_mapwho(TCls_Object, ObjMdl_Torturer, x, y);
    if (thing_exists(station))
    {
        const struct ChamberLift lift = chamber_lift(station);
        if (lift.deck < 0)
            queue_chamber_prop(ChamberShaft, wx, wy, z, 0, 1.f, team);
        queue_chamber_prop(ChamberTile, wx, wy, z+lift.deck, 0, 1.f, team);
        if (lift.device)
        {
            struct Coord3d pos = station->mappos;
            pos.z.val = z + lift.deck + 21;
            const struct Thing *occupant = thing_get(station->torturer.belongs_to);
            const struct CreatureMesh *device = torture_device_for(occupant);
            const TbBool paired = device && (is_avatar_actor(occupant)
                || creature_mesh_find_clip(creature_mesh_for_model(occupant->model), "TortureLift") >= 0);
            if (device == NULL || !queue_device_model(device, pos.x.val, pos.y.val, pos.z.val, station->move_angle_xy,
                station->torturer.belongs_to, paired ? lift.cycle_turns : -1.f))
                queue_wfto_prop(WftoTorture, &pos, station->move_angle_xy, 0, 0.f, 1.48f, 0, 0.f);
        }
        if (lift.deck < 0)
            project_fixture_light(wx, wy, z+32, 0, 0, 1.38f, min(1.f, -lift.deck/180.f)*.76f);
    }
    else if (layout->part == ChamberBench || layout->part == ChamberCoals)
    {
        const int px = wx+layout->x, py = wy+layout->y;
        if (queue_chamber_prop(layout->part, px, py, z, room_wall_prop_rotation[layout->side], 1.f, team)
            && layout->part == ChamberCoals)
            project_fixture_light(px, py, z+184, 0, 0, 1.82f, .72f);
    }
    for (int side = 0; side < WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side]*COORD_PER_STL <= z)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]*COORD_PER_STL-z) / (4.f*COORD_PER_STL);
        const int along = subtile_slab(dx ? y : x);
        const enum ChamberPart part = height <= .25f ? ChamberLow : along % 2 ? ChamberLamp : ChamberWheel;
        if (queue_chamber_prop(part, wx+dx*362, wy+dy*362, z, room_wall_prop_rotation[side],
            part == ChamberLow ? 4.f*height : height, team) && part == ChamberLamp)
            project_fixture_light(wx+dx*177, wy+dy*177, z+lroundf(512*height), 0, 0, 1.94f, .74f);
    }
}

static void queue_prison_cage(int x, int y, int wx, int wy, int z)
{
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    if (!prison_cage_slab(sx, sy))
        return;
    const int half_slab = STL_PER_SLB * COORD_PER_STL / 2;
    for (int side = 0; side < WallFaceCount; ++side)
    {
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        if (prison_cage_slab(sx + dx, sy + dy))
            continue;
        // A run of bars along each open side of the cage, one per subtile.
        for (int along = -1; along <= 1; ++along)
        {
            struct Coord3d pos = {0};
            pos.x.val = wx + dx * half_slab + along * COORD_PER_STL * (dx == 0);
            pos.y.val = wy + dy * half_slab + along * COORD_PER_STL * (dy == 0);
            pos.z.val = z;
            queue_wfto_prop(WftoPrisonBars, &pos, dx != 0 ? DEGREES_90 : 0, 0, 0.f, 1.f, 0, 0.f);
        }
    }
}

static void queue_extra_room_decor(const struct RoomTerrainKit *kit, int x, int y, int wx, int wy, int z,
    unsigned char wall_edges)
{
    const unsigned int key = terrain_variant_key(x, y, 77);
    const TbBool cutaway = lens_mode == 0 && settings.video_cluedo_mode;
    const int theme = kit->extra_theme - 1;
    if (theme == ExtraPrison)
        queue_prison_cage(x, y, wx, wy, z);
    if (theme == ExtraAlchemy && room_centrepiece_slab(subtile_slab(x), subtile_slab(y)))
    {
        const struct PropMeshPart *cauldron = render_nexus_rooms
            ? &nexus_room_parts[NexusRoomCauldron] : &extra_room_parts[ExtraRoomAlchemyCauldron];
        const enum WallTextureLayer layer = render_nexus_rooms ? WallTextureCauldronRepeat : WallTextureAlchemyCauldron;
        queue_static_room_prop(cauldron, layer, wx, wy, z, key & 3u, 0.72f, cutaway ? 0.55f : 0.8f);
        return;
    }
    if (theme == ExtraSpiritChamber && room_centrepiece_slab(subtile_slab(x), subtile_slab(y)))
    {
        queue_static_room_prop(&nexus_room_parts[NexusRoomSpiritPillar], WallTexturePanelSpiritChamberAlt,
            wx, wy, z, key & 3u, 0.75f, cutaway ? 0.55f : 0.8f);
        queue_static_room_prop(&nexus_room_parts[NexusRoomSpiritShaft], WallTexturePanelSpiritChamberAlt,
            wx, wy, z, key & 3u, 0.75f, cutaway ? 0.55f : 0.8f);
        return;
    }
    if (render_nexus_room_surfaces && (theme == ExtraBeastDen || theme == ExtraTavern))
    {
        const struct Room *room = get_room_xy(x, y);
        if (!room_is_invalid(room) && subtile_slab(room->central_stl_x) == subtile_slab(x)
            && subtile_slab(room->central_stl_y) == subtile_slab(y) && room->slabs_count >= 5)
        {
            if (theme == ExtraBeastDen)
                queue_static_room_prop(&nexus_room_surfaces[NexusRoomSurfaceGate], WallTextureBeastDenGate,
                    wx, wy, z, 0, 0.86f, cutaway ? 0.64f : 0.90f);
            else
                for (int part = 0; part < NexusRoomSurfaceOvenParts; ++part)
                    queue_static_room_prop(&nexus_room_surfaces[NexusRoomSurfaceOven + part], WallTextureTavernOven,
                        wx, wy, z, 0, 0.82f, cutaway ? 0.64f : 0.88f);
            return;
        }
    }
    if (theme == ExtraTavern && room_centrepiece_slab(subtile_slab(x), subtile_slab(y)))
    {
        queue_static_room_prop(&nexus_room_parts[NexusRoomTavernTable], WallTextureTavernTable,
            wx, wy, z, key & 3u, 0.83f, cutaway ? 0.55f : 0.8f);
        return;
    }
    if (theme == ExtraGarrison || theme == ExtraAlchemy)
    {
        // Racks, shelves and glassware stand against one wall of some slabs.
        if (wall_edges == 0 || (key & 1u) == 0)
            return;
        const int base = theme == ExtraGarrison ? ExtraRoomGarrisonDecor : ExtraRoomAlchemyClutter;
        const enum WallTextureLayer layer = theme == ExtraGarrison ? WallTextureGarrisonDecor : WallTextureAlchemyClutter;
        for (int i = 0; i < WallFaceCount; ++i)
        {
            const int side = (key + i) % WallFaceCount;
            if (!(wall_edges & (1u << side)))
                continue;
            const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
            queue_static_room_prop(&extra_room_parts[base + ((key >> 2) & 3u)], layer,
                wx + 250 * dx, wy + 250 * dy, z, room_wall_prop_rotation[side], 0.8f, cutaway ? 0.6f : 0.9f);
            return;
        }
        return;
    }
    // Scattered floor clutter on about a third of the slabs, outside the cage.
    if (key % 3 != 0 || (theme == ExtraPrison && prison_cage_slab(subtile_slab(x), subtile_slab(y))))
        return;
    const int ox = (int)((key >> 3) & 63u) - 32, oy = (int)((key >> 9) & 63u) - 32;
    switch (theme)
    {
    case ExtraPrison:
        queue_static_room_prop(&extra_room_parts[ExtraRoomPrisonClutter + ((key >> 2) & 3u)], WallTexturePrisonProps,
            wx + ox, wy + oy, z, (key >> 15) & 3u, 0.7f, 0.8f);
        break;
    case ExtraTorture:
        queue_static_room_prop(&extra_room_parts[ExtraRoomTortureClutter + (key >> 2) % 3], WallTexturePanelTorture,
            wx + ox, wy + oy, z, (key >> 15) & 3u, 0.7f, 0.8f);
        break;
    case ExtraCrypt:
        // Keep the centre of each slab clear for its functional gravestone.
        for (int i = 0; i < WallFaceCount; ++i)
        {
            const int side = (key + i) % WallFaceCount;
            if (!(wall_edges & (1u << side)))
                continue;
            const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
            queue_static_room_prop(&extra_room_parts[ExtraRoomCryptBones + ((key >> 2) & 1u)], WallTextureCryptBones,
                wx + 234 * dx, wy + 234 * dy, z, room_wall_prop_rotation[side], 0.40f, 0.58f);
            break;
        }
        break;
    default:
        break;
    }
}

// All nine backing quads must use the same depth bias, even those visited
// before the centre. Leave the normal floor in place on mesh budget failure.
static TbBool queue_vault_pavement(const struct RoomTerrainKit *kit, int x, int y, int height, unsigned char edges)
{
    enum { Pending, Drawn, Fallback };
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    unsigned char *state = &room_surface_draw_state[get_slab_number(sx, sy)];
    if (*state != Pending)
        return *state == Drawn;
    x = slab_subtile_center(sx);
    y = slab_subtile_center(sy);
    const PlayerNumber owner = slabmap_owner(get_slabmap_for_subtile(x, y));
    const struct Thing *hoard = find_gold_hoard_at(x, y);
    const TbBool empty = thing_is_invalid(hoard) || hoard->valuable.gold_stored <= 0
        || hoard->owner != owner || (hoard->rendering_flags & TRF_Invisible);
    unsigned char mask = 0;
    for (int side = 0; side < WallFaceCount; ++side)
        if ((edges & (1u << side)) && room_kit_boundary_wall_height(kit, x, y, side, owner) > height)
            mask |= 1u << side;
    const unsigned int paving_rotation = mask ? 0 : terrain_variant_key(x, y, 37) & 3u;
    const TbBool drawn = queue_vault_piece(VaultFloor, subtile_coord_center(x), subtile_coord_center(y),
        height * COORD_PER_STL, paving_rotation, 1.f, 1.f,
        VaultPaving | mask | (empty ? 0 : VaultOccupied));
    *state = drawn ? Drawn : Fallback;
    return drawn;
}

static void queue_vault_slab(int x, int y, int floor_height, unsigned char edges,
    const int walls[WallFaceCount], PlayerNumber owner)
{
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y), z = floor_height * COORD_PER_STL;
    const unsigned char team = mesh_team_colour(owner);
    const struct Thing *hoard = find_gold_hoard_at(x, y);
    const TbBool empty = thing_is_invalid(hoard) || hoard->valuable.gold_stored <= 0
        || hoard->owner != owner || (hoard->rendering_flags & TRF_Invisible);
    if (!edges)
        return;
    const struct Room *room = room_get(get_slabmap_for_subtile(x, y)->room_index);
    if (room_is_invalid(room))
        return;
    TbBool furnished = false;
    for (int side = 0; side < WallFaceCount; ++side)
    {
        if (!(edges & (1u << side)))
            continue;
        const unsigned int rotation = room_wall_prop_rotation[side];
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const int inset = walls[side] > floor_height ? 128 : 0;
        queue_vault_piece(VaultBorder, wx-dx*inset, wy-dy*inset, z, rotation, 1.f, 1.f, team);
        if (walls[side] <= floor_height)
            continue;
        const float scale = (walls[side] - floor_height) * .25f;
        const int px = wx + dx * 339, py = wy + dy * 339;
        queue_vault_piece(VaultPanel, px, py, z, rotation, 1.f, scale, team);
        // Place a lock every four bays, flanked by counters on vacant slabs.
        const int along = dx ? y - room->central_stl_y : x - room->central_stl_x;
        const int bay = (abs(along) / STL_PER_SLB) % 4;
        if (scale > .5f && !furnished && empty && bay == 1)
        {
            queue_vault_piece(VaultScales, wx + dx*171, wy + dy*171, z+20, rotation, 1.f, 1.f, team);
            furnished = true;
        }
        else if (scale > .5f && bay == 0 && !(edges & (dx ? 3 : 12)))
            queue_vault_piece(VaultWheel, px, py, z, rotation, 1.f, scale, team);
    }
}

// Read actual inventories, including bodies moved when a room is resized.
// A delivery in transit does not light the memorial.
static TbBool graveyard_plot_occupied(int x, int y)
{
    for (int j=y-1; j<=y+1; ++j)
    for (int i=x-1; i<=x+1; ++i)
    {
        ThingIndex idx = get_mapwho_thing_index(get_map_block_at(i,j));
        for (int count=0; idx && count<THINGS_COUNT; ++count)
        {
            const struct Thing *body = thing_get(idx);
            if (thing_is_invalid(body))
                break;
            if (body->class_id == TCls_DeadCreature && corpse_laid_to_rest(body))
                return true;
            idx = body->next_on_mapblk;
        }
    }
    return false;
}

static void queue_graveyard_slab(int x, int y, int floor_height, const int *walls, PlayerNumber owner)
{
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x),subtile_slab(y));
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y), z = floor_height*COORD_PER_STL;
    const unsigned char team = mesh_team_colour(owner);
    const float phase = x*.57f+y*1.27f;
    const float time = corridor_lights.kit_time;
    const float flicker = .91f+.06f*sinf(8.3f*time+phase)+.03f*cosf(13.7f*time-phase);
    const TbBool occupied = graveyard_plot_occupied(x,y);
    const unsigned char memorial = team | (occupied ? 64 : 0);
    if (layout->part == GraveyardVault)
    {
        queue_graveyard_prop(GraveyardVault,wx,wy,z,0,1.f,1.f,team);
        for (int i=0; i<2; ++i)
            queue_graveyard_prop(GraveyardFacade,wx,wy,z,2*i,1.f,1.f,team);
        project_fixture_light(wx+244,wy+298,z+249,0,0,1.25f,.62f*flicker);
        project_fixture_light(wx-244,wy-298,z+249,0,0,1.25f,.62f*flicker);
    }
    else if (layout->part >= GraveyardStone && layout->part <= GraveyardTomb)
    {
        queue_graveyard_prop(layout->part,wx,wy,z,0,1.f,1.f,memorial);
        if (occupied)
        {
            for (int i=0; i<6; ++i)
            {
                float age = fmodf(.46f*time+phase+i/6.f,1.f);
                float angle = phase+age*4.f;
                queue_room_spark(wx+lroundf(67*cosf(angle)),wy+lroundf(58*sinf(angle)),
                    z+266+lroundf(232*age),.11f+.13f*age,phase,age,7);
            }
        }
    }
    if (layout->bars)
    {
        int side = layout->side;
        queue_graveyard_prop(GraveyardFence,wx+256*wall_neighbor[side][0],wy+256*wall_neighbor[side][1],
            z,room_wall_prop_rotation[side],1.f,1.f,team);
    }
    for (int side=0; side<WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]-floor_height)*.25f;
        const TbBool corner = (layout->walls & 3) && (layout->walls & 12);
        const TbBool low = height <= .25f;
        queue_graveyard_prop(low ? GraveyardLow : GraveyardWall,wx+dx*366,wy+dy*366,z,
            room_wall_prop_rotation[side],corner ? .56f : 1.f,low ? height*4.f : height,team);
        if (!low)
            project_fixture_light(wx+dx*231,wy+dy*231,z+lroundf(292*height),0,0,1.81f,.56f*flicker);
    }
}

static void queue_barracks_slab(int x, int y, int floor_height, const int *walls, PlayerNumber owner)
{
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x),subtile_slab(y));
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y), z = floor_height*COORD_PER_STL;
    const unsigned char team = mesh_team_colour(owner);
    if (layout->part == BarracksTable)
        queue_barracks_prop(BarracksTable,wx,wy,z,0,1.f,1.f,team);
    else if (layout->part < BarracksPartCount && !layout->walls)
        queue_barracks_prop(layout->part,wx,wy,z,2*layout->side,1.f,1.f,team);
    else if (layout->part == BarracksRack || layout->part == BarracksChest)
    {
        // Back the furniture onto the wall face inside the reserved row.
        const int side = layout->side;
        const int inset = layout->part == BarracksRack ? 240 : 222;
        queue_barracks_prop(layout->part,wx+inset*wall_neighbor[side][0],wy+inset*wall_neighbor[side][1],z,
            room_wall_prop_rotation[side],1.f,1.f,team);
    }
    for (int side=0; side<WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]-floor_height)*.25f;
        const TbBool corner = (layout->walls & 3) && (layout->walls & 12);
        const TbBool low = height <= .25f;
        queue_barracks_prop(low ? BarracksLow : BarracksWall,wx+dx*366,wy+dy*366,z,
            room_wall_prop_rotation[side],corner ? .56f : 1.f,low ? height*4.f : height,team);
    }
}

static void queue_guardpost_prop(enum GuardPostPart part, int x, int y, int z, unsigned int rotation, unsigned char team)
{
    queue_scaled_prop_tinted(&guardpost_model[part], WallTextureGarrisonDecor, x, y, z,
        rotation, 1.f, 1.f, 1.f, team | 128 | 64);
}

static void queue_guardpost_slab(int x, int y, int floor_height, const int *walls, PlayerNumber owner)
{
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x),subtile_slab(y));
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y), z = floor_height*COORD_PER_STL;
    const unsigned char team = mesh_team_colour(owner);
    // The stock flag object is hidden on guard posts. Draw the pennant here.
    if (layout->part == GuardPlatform || layout->part == GuardPennant)
        queue_guardpost_prop(layout->part,wx,wy,z,0,team);
    if (layout->part == GuardBell || layout->part == GuardRack)
    {
        // Against a wall, stand clear of the watch wall panel.
        const int side = layout->side;
        const int inset = (layout->walls & (1u << side)) ? 212 : 300;
        queue_guardpost_prop(layout->part,wx+inset*wall_neighbor[side][0],wy+inset*wall_neighbor[side][1],z,
            room_wall_prop_rotation[side],team);
    }
    else if (layout->part == GuardBeacon)
    {
        const int inset = layout->walls ? 206 : 268;
        const int bx = wx + ((layout->side & 1) ? inset : -inset), by = wy + ((layout->side & 2) ? inset : -inset);
        queue_guardpost_prop(GuardBeacon,bx,by,z,0,team);
        const float flicker = .9f + .1f * sinf(get_gameturn() * .7f + x * 1.3f + y * .7f);
        project_fixture_light(bx,by,z+330,0,0,1.9f,.62f*flicker);
    }
    // Watch wall panels cover the owner's fortified walls, as in the Barracks.
    for (int side=0; side<WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]-floor_height)*.25f;
        const TbBool low = height <= .25f;
        // In an inside corner the north or south panel runs into the corner. An
        // east or west panel stops against its front face, 98 units short of
        // the slab edge, so the two never intersect.
        int cx = wx+dx*366, cy = wy+dy*366, length = 768;
        if (side >= 2)
            for (int end = 0; end < 2; ++end)
                if ((layout->walls & (1u << end)) && walls[end] > floor_height)
                {
                    length -= 98;
                    cy -= 49*wall_neighbor[end][1];
                }
        queue_scaled_prop_tinted(&guardpost_model[low ? GuardLow : GuardWall], WallTextureGarrisonDecor,
            cx, cy, z, room_wall_prop_rotation[side], length/768.f, 1.f,
            low ? height*4.f : height, team | 128 | 64);
    }
}

static void queue_alchemy_prop(enum AlchemyPart part, int x, int y, int z, unsigned int rotation, unsigned char team)
{
    queue_scaled_prop_tinted(&alchemy_model[part], WallTextureAlchemyClutter, x, y, z,
        rotation, 1.f, 1.f, 1.f, team | 128);
}

static void queue_alchemy_slab(int x, int y, int floor_height, const int *walls, PlayerNumber owner)
{
    const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x),subtile_slab(y));
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y), z = floor_height*COORD_PER_STL;
    const unsigned char team = mesh_team_colour(owner);
    const float flicker = .9f + .1f * sinf(get_gameturn() * .6f + x * 1.3f + y * .7f);
    if (layout->part == AlchemyCauldron)
    {
        queue_alchemy_prop(AlchemyCauldron,wx,wy,z,0,team);
        project_fixture_light(wx,wy,z+360,0,0,2.1f,.6f*flicker);
    }
    else if ((layout->part == AlchemyBench || layout->part == AlchemyRack) && layout->walls)
    {
        // Wall furniture needs a standing wall behind it, not a sold or dug one.
        // Stand clear of the wall panel, inside the reserved row.
        const int side = layout->side;
        const int inset = layout->part == AlchemyBench ? 206 : 232;
        if (walls[side] > floor_height)
            queue_alchemy_prop(layout->part,wx+inset*wall_neighbor[side][0],wy+inset*wall_neighbor[side][1],z,
                room_wall_prop_rotation[side],team);
    }
    else if (layout->part == AlchemyMortar && layout->walls)
    {
        // side bit 0 is the east wall (face 3), bit 1 the south wall (face 1).
        const int inset = 180, east = layout->side & 1, south = (layout->side >> 1) & 1;
        if (walls[2 + east] > floor_height && walls[south] > floor_height)
            queue_alchemy_prop(AlchemyMortar,wx + (east ? inset : -inset),wy + (south ? inset : -inset),z,0,team);
    }
    else if (layout->part < AlchemyPartCount)
        queue_alchemy_prop(layout->part,wx,wy,z,0,team);
    // Lab wall panels cover the owner's fortified walls. In an inside corner the
    // north or south panel runs into the corner and an east or west panel stops
    // against its front face, so the two never intersect.
    for (int side=0; side<WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]-floor_height)*.25f;
        const TbBool low = height <= .25f;
        int cx = wx+dx*366, cy = wy+dy*366, length = 768;
        if (side >= 2)
            for (int end = 0; end < 2; ++end)
                if ((layout->walls & (1u << end)) && walls[end] > floor_height)
                {
                    length -= 98;
                    cy -= 49*wall_neighbor[end][1];
                }
        queue_scaled_prop_tinted(&alchemy_model[low ? AlchemyLow : AlchemyWall], WallTextureAlchemyClutter,
            cx, cy, z, room_wall_prop_rotation[side], length/768.f, 1.f,
            low ? height*4.f : height, team | 128);
    }
}

static void queue_arena_prop(enum ArenaPart part, int x, int y, int z, unsigned int rotation, unsigned char team)
{
    queue_scaled_prop_tinted(&arena_model[part], WallTextureArenaConnector, x, y, z,
        rotation, 1.f, 1.f, 1.f, team | 128);
}

// Turn a part about a horizontal hinge along its X axis through its origin,
// then by quarter turns about the vertical, as queue_scaled_prop_tinted does.
// angle is in the engine's 2048-per-turn units.
static TbBool queue_hinged_prop(const struct PropMeshPart *part, enum WallTextureLayer material,
    int x, int y, int z, unsigned int rotation, float angle, unsigned char team)
{
    if (poly_pool_end - getpoly < part->faces * prop_triangle_budget()
        + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return false;
    const float radians = angle * (float)(2.0 * M_PI / 2048.0);
    const float c = cosf(radians), s = sinf(radians);
    for (unsigned int i = 0; i < part->vertices; ++i)
    {
        const unsigned char *vertex = part->vertex_data + i * MeshVertexBytes;
        const int dx = (int16_t)mesh_word(vertex);
        const float vy = (int16_t)mesh_word(vertex + 2), vz = (int16_t)mesh_word(vertex + 4);
        const int dy = lroundf(vy * c - vz * s), dz = lroundf(vy * s + vz * c);
        const int offsets_x[4] = {dx, -dy, -dx, dy};
        const int offsets_y[4] = {dy, dx, -dy, -dx};
        projected_props[i] = project_mesh_point(x + offsets_x[rotation], y + offsets_y[rotation], z + dz);
    }
    const int light = get_subtile_lightness(&game.lish, coord_subtile(x), coord_subtile(y));
    queue_prop_faces(part, projected_props, material, clamp(light + 1600, 5000, 12800), -3, team);
    return true;
}

static void queue_arena_slab(int x, int y, int floor_height, const int *walls, PlayerNumber owner)
{
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
    const unsigned char team = mesh_team_colour(owner);
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y);
    if (arena_slab_role(sx, sy) == ArenaSlab_Ladder)
    {
        // The shaft steps down eastwards from the rim. Its centre subtile is
        // one step down; the trapdoor, ladder and gallery panel stand on the rim.
        floor_height += get_map_block_at(x, y)->floor_recess;
        const int rim = floor_height*COORD_PER_STL;
        queue_arena_prop(ArenaTrapdoor, wx, wy, rim, 0, team);
        queue_arena_prop(ArenaLadder, wx, wy, rim, 0, team);
        struct ArenaLadderMotion motion;
        arena_ladder_motion(sx, sy, &motion);
        const float lift = interpolate_synced(motion.gate_lift[0], motion.gate_lift[1]);
        const float open = interpolate_synced(motion.trapdoor[0], motion.trapdoor[1]);
        // The two leaves hinge on the shaft's north and south edges, a little
        // above the coaming, and swing right over to lie on the rim.
        const float swing = open * 1024.f / 256.f;
        queue_hinged_prop(&arena_model[ArenaTrapdoorLeaf], WallTextureArenaConnector,
            wx + 128, wy - 384, rim + 18, 0, swing, team | 128);
        queue_hinged_prop(&arena_model[ArenaTrapdoorLeaf], WallTextureArenaConnector,
            wx + 128, wy + 384, rim + 18, 2, swing, team | 128);
        // The portcullis rises from the foot of the ladder into its frame,
        // and the winch on the lintel turns with it.
        queue_arena_prop(ArenaGateFrame, wx + 384, wy, rim, 1, team);
        queue_arena_prop(ArenaPortcullis, wx + 384, wy, rim - 2*COORD_PER_STL + lroundf(lift*540/256), 1, team);
        queue_hinged_prop(&arena_model[ArenaWinch], WallTextureArenaConnector,
            wx + 384, wy, rim + 343, 1, lift * 16.f, team | 128);
    }
    const int z = floor_height*COORD_PER_STL;
    if (layout->part == ArenaBleachers || layout->part == ArenaGong || layout->part == ArenaStartGate)
    {
        // Back onto a standing wall, clear of the gallery panel, inside the reserved row.
        const int side = layout->side;
        const int inset = layout->part == ArenaBleachers ? 208 : 232;
        if (walls[side] > floor_height)
            queue_arena_prop(layout->part,wx+inset*wall_neighbor[side][0],wy+inset*wall_neighbor[side][1],z,
                room_wall_prop_rotation[side],team);
    }
    else if (layout->part == ArenaCup)
    {
        // side bit 0 is the east wall (face 3), bit 1 the south wall (face 1).
        const int inset = 180, east = layout->side & 1, south = (layout->side >> 1) & 1;
        if (walls[2 + east] > floor_height && walls[south] > floor_height)
            queue_arena_prop(ArenaCup,wx + (east ? inset : -inset),wy + (south ? inset : -inset),z,0,team);
    }
    // Gallery panels cover the owner's fortified walls, alternating the
    // portcullis arch and the laurel wreath. In an inside corner the north or
    // south panel runs into the corner and an east or west panel stops against
    // its front face, so the two never intersect.
    for (int side=0; side<WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]-floor_height)*.25f;
        const TbBool low = height <= .25f;
        const enum ArenaPart panel = low ? ArenaLow : ((sx + sy) & 1) ? ArenaWreathWall : ArenaGateWall;
        int cx = wx+dx*366, cy = wy+dy*366, length = 768;
        if (side >= 2)
            for (int end = 0; end < 2; ++end)
                if ((layout->walls & (1u << end)) && walls[end] > floor_height)
                {
                    length -= 98;
                    cy -= 49*wall_neighbor[end][1];
                }
        queue_scaled_prop_tinted(&arena_model[panel], WallTextureArenaConnector,
            cx, cy, z, room_wall_prop_rotation[side], length/768.f, 1.f,
            low ? height*4.f : height, team | 128);
    }
}

static void queue_den_prop(enum DenPart part, int x, int y, int z, unsigned int rotation, float scale, unsigned char team)
{
    queue_scaled_prop_tinted(&den_model[part], WallTextureBeastDenGate, x, y, z,
        rotation, scale, scale, scale, team | 128);
}

// The burrow hatch flies open while a creature is in the mouth, which only
// arrivals and departures may enter, and drops shut behind it. The swing
// advances once per game turn.
static float den_hatch_swing(const struct Room *room, MapSubtlCoord cx, MapSubtlCoord cy)
{
    static short swing[ROOMS_COUNT][2];
    static GameTurn turn[ROOMS_COUNT];
    const RoomIndex index = room->index;
    if (turn[index] != game.play_gameturn)
    {
        const TbBool skipped = turn[index] + 1 != game.play_gameturn;
        turn[index] = game.play_gameturn;
        TbBool visitor = false;
        for (long i = get_mapwho_thing_index(get_map_block_at(cx, cy)); i != 0 && !visitor; )
        {
            const struct Thing *thing = thing_get(i);
            i = thing->next_on_mapblk;
            visitor = thing_is_creature(thing);
        }
        swing[index][0] = swing[index][1];
        swing[index][1] = clamp(swing[index][1] + (visitor ? 64 : -20), 0, 256);
        if (skipped)
            swing[index][0] = swing[index][1];
    }
    return interpolate_synced(swing[index][0], swing[index][1]);
}

static void queue_den_slab(int x, int y, int floor_height, unsigned char edges, const int *walls, PlayerNumber owner)
{
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
    const unsigned char team = mesh_team_colour(owner);
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y);
    // The burrow mouth is one step down; everything else stands on the floor.
    floor_height += get_map_block_at(x, y)->floor_recess;
    const int z = floor_height*COORD_PER_STL;
    if (layout->part == DenBurrow)
    {
        // The two hatch leaves hinge on the mouth's north and south edges and
        // swing up to just past upright, clear of the jaw's teeth.
        const struct Room *room = get_room_xy(x, y);
        queue_den_prop(DenBurrow, wx, wy, z, 0, 1.f, team);
        const float open = room_is_invalid(room) ? 0.f : den_hatch_swing(room, x, y);
        const float swing = open * 540.f / 256.f;
        queue_hinged_prop(&den_model[DenHatch], WallTextureBeastDenGate, wx, wy - 128, z + 10, 0, swing, team | 128);
        queue_hinged_prop(&den_model[DenHatch], WallTextureBeastDenGate, wx, wy + 128, z + 10, 2, swing, team | 128);
    }
    else if (layout->part == DenTrough || layout->part == DenScratchPost)
    {
        // Back onto a standing wall, clear of the wall panel, inside the reserved row.
        const int side = layout->side;
        if (walls[side] > floor_height)
            queue_den_prop(layout->part, wx+210*wall_neighbor[side][0], wy+210*wall_neighbor[side][1], z,
                room_wall_prop_rotation[side], 1.f, team);
    }
    else if (layout->part == DenNest)
    {
        // side bit 0 is the east wall (face 3), bit 1 the south wall (face 1).
        const int inset = 236, east = layout->side & 1, south = (layout->side >> 1) & 1;
        if (walls[2 + east] > floor_height && walls[south] > floor_height)
            queue_den_prop(DenNest, wx + (east ? inset : -inset), wy + (south ? inset : -inset), z,
                (layout->side * 3) & 3, .82f, team);
    }
    // A lashed stake marks each outer corner of the log edge, where two open
    // room edges meet.
    const unsigned char open = edges & ~layout->walls;
    for (int corner = 0; corner < 4; ++corner)
    {
        const int south = corner >> 1, east = corner & 1;
        if ((open & (1u << south)) && (open & (1u << (2 + east))))
            queue_den_prop(DenStake, wx + (east ? 340 : -340), wy + (south ? 340 : -340), z, corner, 1.f, team);
    }
    // Barred basalt panels cover the owner's fortified walls. In an inside
    // corner the north or south panel runs into the corner and an east or west
    // panel stops against its front face, so the two never intersect.
    for (int side=0; side<WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]-floor_height)*.25f;
        const TbBool low = height <= .25f;
        int cx = wx+dx*366, cy = wy+dy*366, length = 768;
        if (side >= 2)
            for (int end = 0; end < 2; ++end)
                if ((layout->walls & (1u << end)) && walls[end] > floor_height)
                {
                    length -= 98;
                    cy -= 49*wall_neighbor[end][1];
                }
        queue_scaled_prop_tinted(&den_model[low ? DenLow : DenWall], WallTextureBeastDenGate,
            cx, cy, z, room_wall_prop_rotation[side], length/768.f, 1.f,
            low ? height*4.f : height, team | 128);
    }
}

static void queue_spirit_prop(enum SpiritPart part, int x, int y, int z, unsigned int rotation, float scale, unsigned char team)
{
    queue_scaled_prop_tinted(&spirit_model[part], WallTextureSpiritChamberConnector, x, y, z,
        rotation, scale, scale, scale, team | 128);
}

// Turn a part about the vertical through its origin by angle, in the
// engine's 2048-per-turn units.
static TbBool queue_turned_prop(const struct PropMeshPart *part, enum WallTextureLayer material,
    int x, int y, int z, float angle, unsigned char team)
{
    if (poly_pool_end - getpoly < part->faces * prop_triangle_budget()
        + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return false;
    const float radians = angle * (float)(2.0 * M_PI / 2048.0);
    const float c = cosf(radians), s = sinf(radians);
    for (unsigned int i = 0; i < part->vertices; ++i)
    {
        const unsigned char *vertex = part->vertex_data + i * MeshVertexBytes;
        const float vx = (int16_t)mesh_word(vertex), vy = (int16_t)mesh_word(vertex + 2);
        const int vz = (int16_t)mesh_word(vertex + 4);
        projected_props[i] = project_mesh_point(x + lroundf(vx * c - vy * s), y + lroundf(vx * s + vy * c), z + vz);
    }
    const int light = get_subtile_lightness(&game.lish, coord_subtile(x), coord_subtile(y));
    queue_prop_faces(part, projected_props, material, clamp(light + 1600, 5000, 12800), -3, team);
    return true;
}

static void queue_spirit_slab(int x, int y, int floor_height, const int *walls, PlayerNumber owner)
{
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
    const unsigned char team = mesh_team_colour(owner);
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y);
    const int z = floor_height*COORD_PER_STL;
    if (layout->part == SpiritLantern)
    {
        // The rings turn slowly about the axle and the wisp floats and spins
        // between the vanes, both on game time.
        const float turn = interpolate_synced((float)game.play_gameturn - 1.f, (float)game.play_gameturn);
        queue_spirit_prop(SpiritLantern, wx, wy, z, 0, 1.f, team);
        queue_turned_prop(&spirit_model[SpiritRings], WallTextureSpiritChamberConnector, wx, wy, z,
            turn * 6.f, team | 128);
        const int bob = lroundf(14.f * sinf(turn * .09f));
        queue_turned_prop(&spirit_model[SpiritWisp], WallTextureSpiritChamberConnector, wx, wy, z + bob,
            -turn * 15.f, team | 128);
    }
    else if (layout->part == SpiritBier || layout->part == SpiritUrn)
    {
        // Back onto a standing wall, clear of the wall panel, inside the reserved row.
        const int side = layout->side;
        if (walls[side] > floor_height)
            queue_spirit_prop(layout->part, wx+210*wall_neighbor[side][0], wy+210*wall_neighbor[side][1], z,
                room_wall_prop_rotation[side], 1.f, team);
    }
    else if (layout->part == SpiritCandles)
    {
        // side bit 0 is the east wall (face 3), bit 1 the south wall (face 1).
        const int inset = 236, east = layout->side & 1, south = (layout->side >> 1) & 1;
        if (walls[2 + east] > floor_height && walls[south] > floor_height)
            queue_spirit_prop(SpiritCandles, wx + (east ? inset : -inset), wy + (south ? inset : -inset), z,
                (layout->side * 3) & 3, 1.f, team);
    }
    // Urn niche panels cover the owner's fortified walls. In an inside corner
    // the north or south panel runs into the corner and an east or west panel
    // stops against its front face, so the two never intersect.
    for (int side=0; side<WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]-floor_height)*.25f;
        const TbBool low = height <= .25f;
        int cx = wx+dx*366, cy = wy+dy*366, length = 768;
        if (side >= 2)
            for (int end = 0; end < 2; ++end)
                if ((layout->walls & (1u << end)) && walls[end] > floor_height)
                {
                    length -= 98;
                    cy -= 49*wall_neighbor[end][1];
                }
        queue_scaled_prop_tinted(&spirit_model[low ? SpiritLow : SpiritWall], WallTextureSpiritChamberConnector,
            cx, cy, z, room_wall_prop_rotation[side], length/768.f, 1.f,
            low ? height*4.f : height, team | 128);
    }
}

static void queue_tavern_prop(enum TavernPart part, int x, int y, int z, unsigned int rotation, unsigned char team)
{
    queue_scaled_prop_tinted(&tavern_model[part], WallTextureTavernConnector, x, y, z,
        rotation, 1.f, 1.f, 1.f, team | 128);
}

static void queue_tavern_slab(int x, int y, int floor_height, const int *walls, PlayerNumber owner)
{
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
    const unsigned char team = mesh_team_colour(owner);
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y);
    const int z = floor_height*COORD_PER_STL;
    if (layout->part == TavernBakeOven || layout->part == TavernDiningTable)
        // Tables turn with the slab so a room of them does not look stamped.
        queue_tavern_prop(layout->part, wx, wy, z, layout->part == TavernBakeOven ? 0 : (unsigned)(sx*3+sy) & 3u, team);
    else if (layout->part == TavernBench || layout->part == TavernKeg)
    {
        // Back onto a standing wall, clear of the wall panel, inside the reserved row.
        const int side = layout->side;
        if (walls[side] > floor_height)
            queue_tavern_prop(layout->part, wx+210*wall_neighbor[side][0], wy+210*wall_neighbor[side][1], z,
                room_wall_prop_rotation[side], team);
    }
    else if (layout->part == TavernBasket)
    {
        // side bit 0 is the east wall (face 3), bit 1 the south wall (face 1).
        const int inset = 236, east = layout->side & 1, south = (layout->side >> 1) & 1;
        if (walls[2 + east] > floor_height && walls[south] > floor_height)
            queue_tavern_prop(TavernBasket, wx + (east ? inset : -inset), wy + (south ? inset : -inset), z,
                (layout->side * 3) & 3, team);
    }
    // Keg hatch panels cover the owner's fortified walls. In an inside corner
    // the north or south panel runs into the corner and an east or west panel
    // stops against its front face, so the two never intersect.
    for (int side=0; side<WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]-floor_height)*.25f;
        const TbBool low = height <= .25f;
        int cx = wx+dx*366, cy = wy+dy*366, length = 768;
        if (side >= 2)
            for (int end = 0; end < 2; ++end)
                if ((layout->walls & (1u << end)) && walls[end] > floor_height)
                {
                    length -= 98;
                    cy -= 49*wall_neighbor[end][1];
                }
        queue_scaled_prop_tinted(&tavern_model[low ? TavernLowCourse : TavernWallPanel], WallTextureTavernConnector,
            cx, cy, z, room_wall_prop_rotation[side], length/768.f, 1.f,
            low ? height*4.f : height, team | 128);
    }
}

static void queue_casino_kit_prop(enum CasinoKitPart part, int x, int y, int z, unsigned int rotation, unsigned char team)
{
    queue_scaled_prop_tinted(&casino_model[part], WallTextureCasino + 1, x, y, z, rotation, 1.f, 1.f, 1.f, team | 128);
}

static void queue_casino_kit_slab(int x, int y, int floor_height, const int *walls, PlayerNumber owner)
{
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    const struct RoomDecorLayout *layout = room_decor_layout_at(sx,sy);
    const unsigned char team = mesh_team_colour(owner);
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y);
    const int z = floor_height*COORD_PER_STL;
    if (layout->part == CasinoKitTable)
    {
        // The roulette wheel turns steadily on game time.
        const float turn = interpolate_synced((float)game.play_gameturn - 1.f, (float)game.play_gameturn);
        queue_casino_kit_prop(CasinoKitTable, wx, wy, z, 0, team);
        queue_turned_prop(&casino_model[CasinoKitWheel], WallTextureCasino + 1, wx + CASINO_KIT_WHEEL_X, wy,
            z + CASINO_KIT_TABLE_TOP, turn * 11.f, team | 128);
    }
    else if (layout->part == CasinoKitDice && layout->walls == 0)
    {
        // A freestanding dice table; on an inner slab a stool stands either side.
        queue_casino_kit_prop(CasinoKitDice, wx, wy, z, (unsigned)(sx + 2*sy) & 3u, team);
        if (layout->solid & 0x0aa)
            for (int s = -1; s <= 1; s += 2)
                queue_casino_kit_prop(CasinoKitStool, wx + (layout->side ? 0 : s*200), wy + (layout->side ? s*200 : 0), z, 0, team);
    }
    else if (layout->part == CasinoKitDice || layout->part == CasinoKitStool)
    {
        // Back onto a standing wall, clear of the wall panel, inside the reserved row.
        const int side = layout->side;
        if (walls[side] > floor_height)
        {
            const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
            if (layout->part == CasinoKitDice)
                queue_casino_kit_prop(CasinoKitDice, wx+210*dx, wy+210*dy, z, room_wall_prop_rotation[side], team);
            else
                for (int s = -1; s <= 1; s += 2)
                    queue_casino_kit_prop(CasinoKitStool, wx+210*dx + s*120*dy, wy+210*dy + s*120*dx, z, 0, team);
        }
    }
    else if (layout->part == CasinoKitUrn)
    {
        // side bit 0 is the east wall (face 3), bit 1 the south wall (face 1).
        const int inset = 236, east = layout->side & 1, south = (layout->side >> 1) & 1;
        if (walls[2 + east] > floor_height && walls[south] > floor_height)
            queue_casino_kit_prop(CasinoKitUrn, wx + (east ? inset : -inset), wy + (south ? inset : -inset), z,
                (layout->side * 3) & 3, team);
    }
    // Fan arch panels cover the owner's fortified walls. In an inside corner
    // the north or south panel runs into the corner and an east or west panel
    // stops against its front face, so the two never intersect.
    for (int side=0; side<WallFaceCount; ++side)
    {
        if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
            continue;
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        const float height = (walls[side]-floor_height)*.25f;
        const TbBool low = height <= .25f;
        int cx = wx+dx*366, cy = wy+dy*366, length = 768;
        if (side >= 2)
            for (int end = 0; end < 2; ++end)
                if ((layout->walls & (1u << end)) && walls[end] > floor_height)
                {
                    length -= 98;
                    cy -= 49*wall_neighbor[end][1];
                }
        queue_scaled_prop_tinted(&casino_model[low ? CasinoKitLow : CasinoKitWall], WallTextureCasino + 1,
            cx, cy, z, room_wall_prop_rotation[side], length/768.f, 1.f,
            low ? height*4.f : height, team | 128);
    }
}

static void queue_room_kit_details(const struct RoomTerrainKit *kit, int x, int y, int floor_height, unsigned char edges)
{
    if (kit->floor_only)
        return;
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y), z = floor_height * COORD_PER_STL;
    const int stock_post_height = floor_height_table[get_column_at(x, y)->solidmask];
    const int post_height = lens_mode == 0 && settings.video_cluedo_mode ? min(stock_post_height, floor_height + 1) : stock_post_height;
    // Temple, Barracks and Guard Post floors raise every subtile a little.
    // Only full room pillars become connectors in those kits.
    // The Alchemy Lab keeps the library's bookcase columns, so it skips them entirely.
    const int min_post = kit->extra_theme - 1 == ExtraAlchemy ? INT_MAX
        : kit->extra_theme != 0 ? floor_height + 3 : floor_height + 1;
    if (post_height >= min_post && !archives_floor_replaced_at(x, y))
    {
        // Re-skin the original room posts at the same places players walk around.
        queue_room_kit_support(kit, true, wx, wy, z, (post_height - floor_height) * COORD_PER_STL);
    }
    if (x % STL_PER_SLB != 1 || y % STL_PER_SLB != 1)
        return;
    const PlayerNumber owner = slabmap_owner(get_slabmap_for_subtile(x, y));
    int walls[WallFaceCount] = {0};
    unsigned char wall_edges = 0;
    for (int side = 0; side < WallFaceCount; ++side)
    {
        if (!(edges & (1u << side)))
            continue;
        const int nx = x + 2 * wall_neighbor[side][0], ny = y + 2 * wall_neighbor[side][1];
        const int height = visible_wall_height(nx, ny);
        if (height <= floor_height)
            continue;
        wall_edges |= 1u << side;
        const struct SlabMap *wall = get_slabmap_for_subtile(nx, ny);
        if (is_room_kit_wall(kit, wall) && slabmap_owner(wall) == owner)
            walls[side] = height;
    }

    if (kit->floor == SlbT_TREASURE && nexus_treasury)
    {
        queue_vault_slab(x, y, floor_height, edges, walls, owner);
        return;
    }
    if (graveyard_model && kit->floor == SlbT_GRAVEYARD)
    {
        queue_graveyard_slab(x,y,floor_height,walls,owner);
        return;
    }
    if (barracks_model && kit->floor == SlbT_BARRACKS)
    {
        queue_barracks_slab(x,y,floor_height,walls,owner);
        return;
    }
    if (guardpost_model && kit->floor == SlbT_GUARDPOST)
    {
        queue_guardpost_slab(x,y,floor_height,walls,owner);
        return;
    }
    if (alchemy_model && kit->floor == SlbT_ALCHEMY_AREA)
    {
        queue_alchemy_slab(x,y,floor_height,walls,owner);
        return;
    }
    if (arena_model && kit->floor == SlbT_ARENA)
    {
        queue_arena_slab(x,y,floor_height,walls,owner);
        return;
    }
    if (spirit_model && kit->floor == SlbT_SPIRIT_CHAMBER)
    {
        queue_spirit_slab(x,y,floor_height,walls,owner);
        return;
    }
    if (tavern_model && kit->floor == SlbT_TAVERN)
    {
        queue_tavern_slab(x,y,floor_height,walls,owner);
        return;
    }
    if (casino_model && kit->floor == SlbT_CASINO)
    {
        queue_casino_kit_slab(x,y,floor_height,walls,owner);
        return;
    }
    if (den_model && kit->floor == SlbT_BEAST_DEN)
    {
        queue_den_slab(x,y,floor_height,edges,walls,owner);
        return;
    }
    if (temple_model && kit->floor == SlbT_TEMPLE)
    {
        const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x),subtile_slab(y));
        const unsigned char team = mesh_team_colour(owner);
        if (layout->part >= TempleStatue && layout->part <= TempleCenser)
        {
            const int rotation = room_wall_prop_rotation[layout->side];
            const int px = wx+layout->x, py = wy+layout->y;
            queue_temple_prop(layout->part,px,py,z,rotation,layout->part == TempleAltar ? .55f : 1.f,1.f,team);
            if (layout->part == TempleCenser)
                queue_temple_incense(px,py,z,rotation);
        }
        for (int side=0; side<WallFaceCount; ++side)
        {
            if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
                continue;
            const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
            const float height = (walls[side]-floor_height)*.25f;
            const TbBool low = height <= .25f;
            const TbBool corner = (layout->walls & 3) && (layout->walls & 12);
            const enum TemplePart panel = layout->part == TempleAltar ? TempleBackdrop : TempleWall;
            queue_temple_prop(low ? TempleLow : panel,wx+dx*366,wy+dy*366,z,
                room_wall_prop_rotation[side],corner ? .52f : panel == TempleBackdrop ? .82f : 1.f,low ? height*4.f : height,team);
        }
        return;
    }
    if (kit->floor == SlbT_SCAVENGER)
    {
        const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x),subtile_slab(y));
        const struct Room *room = subtile_room_get(x,y);
        const unsigned char team = mesh_team_colour(owner) | (room_exists(room) && room->creatures_list ? 64 : 0);
        if (layout->part >= ScavengerHorns && layout->part < ScavengerPartCount)
            queue_scavenger_prop(layout->part,wx,wy,z,0,1.f,1.f,team);
        for (int side=0; side<WallFaceCount; ++side)
        {
            if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
                continue;
            const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
            const float height = (walls[side]-floor_height)*.25f;
            const enum ScavengerPart part = height <= .25f ? ScavengerLow : ScavengerWall;
            // Recess both bells where two perpendicular bays meet.
            const TbBool corner = (layout->walls & 3) && (layout->walls & 12);
            const float depth = corner && part == ScavengerWall ? .48f : 1.f;
            queue_scavenger_prop(part,wx+dx*366,wy+dy*366,z,room_wall_prop_rotation[side],depth,
                part == ScavengerLow ? height*4.f : height,team);
        }
        return;
    }
    if (kit->floor == SlbT_WORKSHOP && workshop_model)
    {
        const struct RoomDecorLayout *layout = room_decor_layout_at(subtile_slab(x), subtile_slab(y));
        for (int side = 0; side < WallFaceCount; ++side)
        {
            if (!(layout->walls & (1u << side)) || walls[side] <= floor_height)
                continue;
            const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
            const float height = (walls[side] - floor_height) * .25f;
            const enum WorkshopPart part = height <= .25f ? WorkshopLow : layout->part;
            if (queue_workshop_prop(part, wx+dx*366, wy+dy*366, z, room_wall_prop_rotation[side],
                part == WorkshopLow ? height*4.f : height, mesh_team_colour(owner)) && part == WorkshopFirebox)
            {
                const float pulse = .91f + .08f*sinf(6.7f*corridor_lights.kit_time + x + y);
                project_fixture_light(wx+dx*164, wy+dy*164, z+lroundf(311*height), 0, 0, 2.21f, pulse);
            }
        }
        return;
    }
    if (kit->floor == SlbT_TORTURE && chamber_model)
    {
        queue_chamber_details(x, y, wx, wy, z, walls, mesh_team_colour(owner));
        return;
    }
    if (kit->floor == SlbT_PRISON && prison_model)
    {
        queue_prison_details(x, y, wx, wy, z, walls, mesh_team_colour(owner));
        return;
    }
    if (kit->floor == SlbT_TRAINING && training_model)
    {
        queue_training_details(x, y, wx, wy, z, walls, mesh_team_colour(owner));
        return;
    }
    if (kit->floor == SlbT_LIBRARY && library_model)
    {
        queue_library_details(x, y, wx, wy, z, walls, mesh_team_colour(owner));
        return;
    }
    if (kit->floor == SlbT_LAIR && lair_decor)
    {
        queue_lair_details(x, y, wx, wy, z, walls, edges, mesh_team_colour(owner));
        return;
    }
    if (kit->floor == SlbT_GARDEN && nexus_hatchery)
    {
        queue_roost_details(x, y, wx, wy, z, walls, edges, mesh_team_colour(owner));
        return;
    }
    if (kit->floor == SlbT_GARDEN)
        queue_pen_details(x, y, wx, wy, z, walls, edges);
    if (kit->extra_theme != 0)
        queue_extra_room_decor(kit, x, y, wx, wy, z, wall_edges);
    if (kit->floor == SlbT_LIBRARY)
        queue_archives_decor(x, y, wx, wy, z, wall_edges);
    if (wall_edges == 0)
        return;

    const int half_slab = STL_PER_SLB * COORD_PER_STL / 2;
    for (int cy = -1; cy <= 1; cy += 2)
    for (int cx = -1; cx <= 1; cx += 2)
    {
        const enum WallFaceDirection horizontal = cy < 0 ? WallFaceBack : WallFaceFront;
        const enum WallFaceDirection vertical = cx < 0 ? WallFaceLeft : WallFaceRight;
        const int wall_y = walls[horizontal], wall_x = walls[vertical];
        int top = min(wall_x, wall_y);
        // Each straight joint belongs to the slab on its west or north side.
        if (top <= floor_height && wall_y > floor_height && cx > 0 && !(edges & (1u << vertical)))
            top = min(wall_y, room_kit_boundary_wall_height(kit, x + STL_PER_SLB, y, horizontal, owner));
        if (top <= floor_height && wall_x > floor_height && cy > 0 && !(edges & (1u << horizontal)))
            top = min(wall_x, room_kit_boundary_wall_height(kit, x, y + STL_PER_SLB, vertical, owner));
        if (top > floor_height)
        {
            queue_room_kit_support(kit, false, wx + cx * (half_slab - (wall_x > 0 ? 38 : 0)),
                wy + cy * (half_slab - (wall_y > 0 ? 38 : 0)), z, (top - floor_height) * COORD_PER_STL);
        }
    }

    if (kit->floor == SlbT_GARDEN || kit->extra_theme != 0)
        return;
    if (kit->floor == SlbT_WORKSHOP)
    {
        for (int side = 0; side < WallFaceCount; ++side)
        {
            if (walls[side] <= floor_height + 2)
                continue;
            const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
            const unsigned int variant = terrain_variant_key(x + 2 * dx, y + 2 * dy, (side ^ 1) + 23)
                % WorkRoomWallVariants;
            if (variant == 2)
            {
                const int fx = wx + (half_slab - 98) * dx, fy = wy + (half_slab - 98) * dy;
                if (queue_static_room_prop(&work_room_parts[WorkRoomFurnace], WallTextureFoundryFurnace,
                    fx, fy, z, room_wall_prop_rotation[side], 1.f, 0.96f))
                    queue_static_room_prop(&work_room_parts[WorkRoomFire], WallTextureFoundryFire,
                        fx, fy, z, room_wall_prop_rotation[side], 1.f, 0.96f);
            }
        }
        return;
    }
    if (kit->floor == SlbT_TREASURE)
    {
        const struct Thing *hoard = find_gold_hoard_at(x, y);
        if (!thing_is_invalid(hoard) && get_wealth_size_of_gold_hoard_object(hoard) >= 3)
            return;
    }
    const unsigned int key = terrain_variant_key(x, y, 31);
    int lamp_side = WallFaceCount;
    for (int i = 0; i < WallFaceCount; ++i)
    {
        const int side = (key + i) % WallFaceCount;
        if (wall_edges & (1u << side))
        {
            lamp_side = side;
            break;
        }
    }
    if (lamp_side != WallFaceCount)
    {
        const int dx = wall_neighbor[lamp_side][0], dy = wall_neighbor[lamp_side][1];
        const int along = (key & 4u) ? -287 : 287;
        const int lx = wx + 297 * dx + along * dy, ly = wy + 297 * dy + along * dx;
        if (kit->floor == SlbT_TREASURE)
            queue_treasury_prop((key & 8u) ? TreasuryTallLamp : TreasuryShortLamp, lx, ly, z, key & 3u, 1.f, 1.f);
        else if (kit->profiles == NULL)
        {
            const TbBool library = kit->floor == SlbT_LIBRARY;
            if (library || (key & 1u) != 0)
            {
                const int piece = library ? WorkRoomShelfA + (key % 4) : WorkRoomRackA + ((key >> 1) & 1u);
                const enum WallTextureLayer texture = library ? WallTextureArchivesShelf : WallTextureBarracksRack;
                queue_static_room_prop(&work_room_parts[piece], texture, wx + 260 * dx, wy + 260 * dy, z,
                    room_wall_prop_rotation[lamp_side], 0.80f, settings.video_cluedo_mode && lens_mode == 0 ? 0.62f : 0.92f);
            }
        }
        else if (thing_is_invalid(find_lair_totem_at(coord_subtile(lx), coord_subtile(ly))))
            queue_lair_pen_prop(LairLamp, lx, ly, z, key & 3u, 0.7f, 0.84f);
    }
}

// The upper fittings pivot on contact. Never move a post's base or gameplay footprint.
static TbBool queue_training_post(const struct Thing *post, int x, int y)
{
    const int sx = subtile_slab(x), sy = subtile_slab(y);
    const int variant = (sx + 2*sy) % 5;
    const enum TrainingPart kind = variant == 1 ? TrainingTarget : variant == 3 ? TrainingQuintain : TrainingDummy;
    const enum TrainingPart base = kind == TrainingTarget ? TrainingStand : kind == TrainingQuintain ? TrainingAxle : TrainingPlinth;
    if (poly_pool_end - getpoly < (training_model[kind].faces + training_model[base].faces) * prop_triangle_budget()
        + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return false;

    const float angle = ((sx+sy) & 1 ? 1.5707963f : 0.f) + (sy % 2 ? -.29f : .24f);
    const float ca = cosf(angle), sa = sinf(angle);
    float kick = 0.f;
    int dx = 0, dy = 0;
    for (int side = 0; side < WallFaceCount; ++side)
    {
        const int tx = x + wall_neighbor[side][0], ty = y + wall_neighbor[side][1];
        struct Thing *trainee = get_creature_of_model_training_at_subtile_and_owned_by(tx, ty, CREATURE_ANY, post->owner, -1);
        if (thing_is_invalid(trainee))
            continue;
        const struct CreatureControl *ctrl = creature_control_get_from_thing(trainee);
        if (ctrl->training.mode != CrTrMd_DoTrainWithTrainPost || ctrl->training.pole_stl_x != x
            || ctrl->training.pole_stl_y != y || ctrl->instance_id != CrInst_SWING_WEAPON_SWORD)
            continue;
        const float duration = max(1, (int)ctrl->inst_total_turns - ctrl->inst_action_turns);
        const float elapsed = interpolate_synced(ctrl->inst_turn-1.f, ctrl->inst_turn) - ctrl->inst_action_turns;
        if (elapsed <= 0 || elapsed >= duration)
            continue;
        const float t = elapsed / duration;
        kick = sinf(t * 6.2831853f) * (1.f-t);
        dx = x - tx;
        dy = y - ty;
        break;
    }
    const float spin = kind == TrainingQuintain ? kick * (dy*ca - dx*sa) * 1.04f : 0.f;
    const float tilt = kind == TrainingQuintain ? 0.f : kick * (kind == TrainingTarget ? .132f : .178f);
    const float ct = cosf(tilt), st = sinf(tilt);
    const float pivot = kind == TrainingTarget ? 335.f : 112.f;
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y);
    const int light = get_subtile_lightness(&game.lish, x, y);
    for (int moving = 0; moving <= 1; ++moving)
    {
        const struct PropMeshPart *part = &training_model[moving ? kind : base];
        const float cs = moving ? cosf(angle+spin) : ca, ss = moving ? sinf(angle+spin) : sa;
        for (unsigned int i = 0; i < part->vertices; ++i)
        {
            const unsigned char *vertex = part->vertex_data + i * MeshVertexBytes;
            const float u = (int16_t)mesh_word(vertex), v = (int16_t)mesh_word(vertex+2);
            float h = (int16_t)mesh_word(vertex+4);
            float a = u*cs - v*ss, b = u*ss + v*cs;
            if (moving && tilt != 0.f)
            {
                const float along = dx*a + dy*b;
                const float offset = (ct-1.f)*along + st*(h-pivot);
                a += dx*offset;
                b += dy*offset;
                h = pivot + ct*(h-pivot) - st*along;
            }
            projected_props[i] = project_mesh_point(wx+lroundf(a), wy+lroundf(b), post->mappos.z.val+lroundf(h));
        }
        queue_prop_faces(part, projected_props, WallTextureBarracksDummy, clamp(light + 2000, 5500, 12800), -3,
            128 | mesh_team_colour(post->owner));
    }
    return true;
}

static TbBool draw_work_room_object(const struct Thing *thing)
{
    // Keep the native lights and room markers. The new kit supplies the visible geometry.
    if (temple_model && thing->model == ObjMdl_StatueLit
        && get_slabmap_for_subtile(thing->mappos.x.stl.num,thing->mappos.y.stl.num)->kind == SlbT_TEMPLE)
        return true;
    if (scavenger_model && (thing->model == ObjMdl_ScavangeEye || thing->model == ObjMdl_Torch)
        && get_slabmap_for_subtile(thing->mappos.x.stl.num,thing->mappos.y.stl.num)->kind == SlbT_SCAVENGER)
        return true;
    // The room draws the lift and perimeter fittings, including while the
    // occupied marker is hidden by the original creature state machine.
    if (chamber_model && (thing->model == ObjMdl_Torturer || thing->model == ObjMdl_TortureSpike)
        && get_slabmap_for_subtile(thing->mappos.x.stl.num, thing->mappos.y.stl.num)->kind == SlbT_TORTURE)
        return true;
    if (thing->model == ObjMdl_TrainingPost && training_model && !(thing->rendering_flags & TRF_Invisible))
    {
        const int x = thing->mappos.x.stl.num, y = thing->mappos.y.stl.num;
        const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
        // The Nexus Arena trains on the same dummies, quintains and targets.
        if ((slab->kind == SlbT_TRAINING || (arena_model && slab->kind == SlbT_ARENA))
            && slabmap_owner(slab) == thing->owner)
            return queue_training_post(thing, x, y);
    }
    // A worker drags Hatchery food to the Tavern as a small basket and sack.
    if (thing->model == ObjMdl_TavernSupplies && tavern_model && !(thing->rendering_flags & TRF_Invisible))
        return queue_scaled_prop_tinted(&tavern_model[TavernBasket], WallTextureTavernConnector,
            thing->mappos.x.val, thing->mappos.y.val, thing->mappos.z.val,
            (thing->move_angle_xy / DEGREES_90) & 3u, .75f, .75f, .75f, 128);
    if (thing->model == ObjMdl_ArchivesClutter && library_model && !(thing->rendering_flags & TRF_Invisible))
    {
        static const enum LibraryPart tiers[] = {LibraryFolios, LibraryVolumes, LibraryTomes, LibraryTomes};
        const unsigned int rotation = terrain_variant_key(thing->mappos.x.stl.num, thing->mappos.y.stl.num, 65) & 3u;
        return queue_library_prop(tiers[(thing->move_angle_xy / DEGREES_90) & 3u],
            thing->mappos.x.val, thing->mappos.y.val, thing->mappos.z.val, rotation, 1.f, mesh_team_colour(thing->owner));
    }
    if (thing->model == ObjMdl_ArchivesClutter && archives_decor_layer > 0
        && (thing->rendering_flags & TRF_Invisible) == 0)
    {
        const enum WallTextureLayer layer = (enum WallTextureLayer)(WALL_TEXTURE_MODEL_BASE + archives_decor_layer);
        const unsigned int variant = (thing->move_angle_xy / DEGREES_90) & 3u;
        const unsigned int rotation = terrain_variant_key(thing->mappos.x.stl.num, thing->mappos.y.stl.num, 65) & 3u;
        return queue_static_room_prop(&archives_decor[ArchivesClutterA + variant], layer,
            thing->mappos.x.val, thing->mappos.y.val, thing->mappos.z.val, rotation, 0.52f, 0.62f);
    }
    if (workshop_model && !(thing->rendering_flags & TRF_Invisible)
        && (thing->model == ObjMdl_Anvil || thing->model == ObjMdl_WorkshopMachine || thing_is_workshop_crate(thing)))
    {
        const int x = thing->mappos.x.stl.num, y = thing->mappos.y.stl.num;
        const struct SlabMap *slab = get_slabmap_for_subtile(x,y);
        if (slab->kind == SlbT_WORKSHOP && slabmap_owner(slab) == thing->owner)
        {
            const int wx = thing->mappos.x.val, wy = thing->mappos.y.val, z = thing->mappos.z.val;
            enum WorkshopPart part = WorkshopAnvil;
            if (thing_is_workshop_crate(thing))
                part = thing_is_trap_crate(thing) ? WorkshopGears : WorkshopBoards;
            else if (thing->model == ObjMdl_WorkshopMachine && workshop_forge_at(x,y))
                part = WorkshopForge;
            const unsigned int rotation = terrain_variant_key(x,y,113) & 1u;
            if (part == WorkshopForge)
                project_fixture_light(wx,wy,z+115,0,0,1.18f,.58f);
            return queue_workshop_prop(part,wx,wy,z,rotation,1.f,mesh_team_colour(thing->owner));
        }
    }
    if (!render_work_rooms || (thing->rendering_flags & TRF_Invisible)
        || (thing->model != ObjMdl_TrainingPost && thing->model != ObjMdl_WorkshopMachine
            && thing->model != ObjMdl_Anvil && !thing_is_workshop_crate(thing)))
        return false;
    const int x = thing->mappos.x.stl.num, y = thing->mappos.y.stl.num;
    const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    if (slabmap_owner(slab) != thing->owner)
        return false;
    const int wx = thing->mappos.x.val, wy = thing->mappos.y.val, z = thing->mappos.z.val;
    const unsigned int key = terrain_variant_key(x, y, 42);
    if ((slab->kind == SlbT_TRAINING || (render_nexus_rooms && slab->kind == SlbT_ARENA))
        && thing->model == ObjMdl_TrainingPost)
    {
        const struct PropMeshPart *base = &work_room_parts[WorkRoomDummyBase];
        const struct PropMeshPart *dummy = &work_room_parts[WorkRoomDummy];
        if (poly_pool_end - getpoly < (base->faces + dummy->faces) * prop_triangle_budget()
            + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
            return false;
        return queue_static_room_prop(base, WallTextureBarracksDummy, wx, wy, z, key & 3u, 0.66f, 0.85f)
            && queue_static_room_prop(dummy, WallTextureBarracksDummy, wx, wy, z, key & 3u, 0.66f, 0.85f);
    }
    if (slab->kind == SlbT_WORKSHOP && thing->model != ObjMdl_TrainingPost)
    {
        const struct PropMeshPart *decor = get_foundry_decor_mesh();
        // Choose once from the object's identity so a moved crate keeps its appearance.
        const unsigned int variant = scenery_variant_key(thing->index, thing->creation_turn, thing->model);
        const unsigned int rotation = (variant >> 2) & 3u;
        if (thing_is_workshop_crate(thing))
        {
            return decor != NULL && queue_static_room_prop(&decor[FoundryClutterFirst + variant % FoundryClutterCount],
                WallTextureFoundryAnvil, wx, wy, z + 2, rotation, 0.48f, 0.67f);
        }
        const unsigned int furniture = variant % (decor != NULL ? 4 : 3);
        const struct PropMeshPart *part = furniture == 3 ? &decor[FoundryTableD] : &work_room_parts[WorkRoomAnvilA + furniture];
        return queue_static_room_prop(part, WallTextureFoundryAnvil, wx, wy, z, rotation, 0.62f, 0.85f);
    }
    return false;
}

/** Anchor and footprint from the first settled frame of a sleep clip. */
struct SleepPoseShape {
    const struct CreatureMesh *mesh;
    int clip;
    float head_angle;
    float origin[3];
    float width, length;
};

static int compare_pose_coordinate(const void *lhs, const void *rhs)
{
    const float a = *(const float *)lhs, b = *(const float *)rhs;
    return (a > b) - (a < b);
}

static const struct SleepPoseShape *sleep_pose_shape(const struct CreatureMesh *mesh, int clip)
{
    static struct SleepPoseShape cache[CREATURE_TYPES_MAX];
    static unsigned int used;
    for (unsigned int i = 0; i < used; ++i)
        if (cache[i].mesh == mesh && cache[i].clip == clip)
            return &cache[i];
    static float posed[CreatureMeshMaxVertices][3];
    creature_mesh_pose(mesh, clip, 0.f, posed);
    float lo[3] = {FLT_MAX, FLT_MAX, FLT_MAX}, hi[3] = {-FLT_MAX, -FLT_MAX, -FLT_MAX};
    for (unsigned int i = 0; i < mesh->vertices; ++i)
        for (int axis = 0; axis < 3; ++axis)
        {
            const float rest = (int16_t)mesh_word(mesh->vertex_data + i * MeshVertexBytes + 2 * axis);
            lo[axis] = min(lo[axis], rest);
            hi[axis] = max(hi[axis], rest);
        }

    // Track the spine of a lying humanoid. A silhouette can point across
    // wings, a cloak, or a tail even when the body points along the bed.
    float head_x = 0.f, head_y = -1.f;
    const float rest_height = hi[2] - lo[2];
    if (rest_height > max(hi[0] - lo[0], hi[1] - lo[1]))
    {
        float band[2][3] = {{0}};
        unsigned int counts[2] = {0, 0};
        for (unsigned int i = 0; i < mesh->vertices; ++i)
        {
            const unsigned char *vertex = mesh->vertex_data + i * MeshVertexBytes;
            const float x = (int16_t)mesh_word(vertex);
            const float z = ((int16_t)mesh_word(vertex + 4) - lo[2]) / rest_height;
            if (fabsf(x - (lo[0] + hi[0]) * .5f) > .12f * rest_height)
                continue;
            const int sample = z >= .45f && z <= .55f ? 0 : z >= .70f && z <= .80f ? 1 : -1;
            if (sample < 0)
                continue;
            for (int axis = 0; axis < 3; ++axis)
                band[sample][axis] += posed[i][axis];
            ++counts[sample];
        }
        if (counts[0] && counts[1])
        {
            const float x = band[1][0] / counts[1] - band[0][0] / counts[0];
            const float y = band[1][1] / counts[1] - band[0][1] / counts[0];
            const float z = band[1][2] / counts[1] - band[0][2] / counts[0];
            const float horizontal = hypotf(x, y);
            if (horizontal > fabsf(z) && horizontal > .001f)
            {
                head_x = x / horizontal;
                head_y = y / horizontal;
            }
        }
    }

    // Measure in bed coordinates and trim outlying wing tips, hems and tails.
    // Keep the resulting anchor fixed through the clip so they cannot drag the
    // rest of the body around as they move.
    static float axes[3][CreatureMeshMaxVertices];
    for (unsigned int i = 0; i < mesh->vertices; ++i)
    {
        axes[0][i] = -head_y * posed[i][0] + head_x * posed[i][1];
        axes[1][i] = -head_x * posed[i][0] - head_y * posed[i][1];
        axes[2][i] = posed[i][2];
    }
    for (int axis = 0; axis < 3; ++axis)
        qsort(axes[axis], mesh->vertices, sizeof(axes[axis][0]), compare_pose_coordinate);
    const unsigned int edge = mesh->vertices / 20, opposite = mesh->vertices - edge - 1;
    const float x = (axes[0][edge] + axes[0][opposite]) * .5f;
    const float y = (axes[1][edge] + axes[1][opposite]) * .5f;
    struct SleepPoseShape shape = {
        .mesh = mesh,
        .clip = clip,
        .head_angle = atan2f(head_x, -head_y) * (float)(DEGREES_360 / (2.0 * M_PI)),
        .origin = {-head_y * x - head_x * y, head_x * x - head_y * y, axes[2][edge]},
        .width = axes[0][opposite] - axes[0][edge],
        .length = axes[1][opposite] - axes[1][edge],
    };
    if (used >= sizeof(cache) / sizeof(cache[0]))
        used = 0;
    cache[used] = shape;
    return &cache[used++];
}

static float sleeper_fit(const struct SleepPoseShape *shape, const struct CreatureLairSurface *surface)
{
    float scale = 1.f;
    const int width = surface->max_x - surface->min_x;
    const int length = surface->max_y - surface->min_y;
    if (width >= 48 && shape->width > 0.f)
        scale = min(scale, 1.15f * width / shape->width);
    if (length >= 48 && shape->length > 0.f)
        scale = min(scale, 1.08f * length / shape->length);
    return scale;
}

/** Beds grow to fit their owner and stay the same size awake or asleep. */
static float lair_bed_scale(const struct Thing *creature, const struct CreatureLairSurface *surface)
{
    if (surface->perch)
        return 1.25f;
    const struct CreatureMesh *mesh = creature_mesh_for_model(creature->model);
    const int clip = mesh != NULL ? creature_mesh_sleep_clip(mesh) : -1;
    return clip >= 0 ? min(1.f / sleeper_fit(sleep_pose_shape(mesh, clip), surface), 2.f) : 1.f;
}

static float lair_bed_height_scale(float scale)
{
    // Widening a mattress does not require a canopy or headboard to double in height.
    return 1.f + .45f * (scale - 1.f);
}

// Both costume and occupied bedding were authored around the same bed origin.
static const struct Thing *avatar_sleep_station(const struct Thing *actor)
{
    if (!is_avatar_actor(actor) || !creature_is_sleeping(actor)
        || (actor->rendering_flags & (TRF_Invisible | TRF_Transpar_Flags)))
        return NULL;
    const struct CreatureControl *ctrl = creature_control_get_from_thing(actor);
    if (creature_control_invalid(ctrl))
        return NULL;
    const struct Thing *bed = thing_get(ctrl->lairtng_idx);
    if (!thing_is_lair_totem(bed) || bed->lair.belongs_to != actor->index
        || (bed->rendering_flags & TRF_Invisible) || bed->mappos.x.stl.num != actor->mappos.x.stl.num
        || bed->mappos.y.stl.num != actor->mappos.y.stl.num)
        return NULL;
    const struct SlabMap *slab = get_slabmap_for_subtile(bed->mappos.x.stl.num, bed->mappos.y.stl.num);
    if (!room_role_matches(slab_corresponding_room(slab->kind), RoRoF_LairStorage) || slabmap_owner(slab) != bed->owner)
        return NULL;
    return room_actor_model("avatar_rest") && room_actor_model("avatar_quilt") ? bed : NULL;
}

static TbBool queue_avatar_lair_piece(const char *name, const struct Thing *bed, unsigned int seed)
{
    const struct CreatureMesh *model = room_actor_model(name);
    const float turn = get_gameturn();
    const int yaw = ((bed->move_angle_xy + DEGREES_45) / DEGREES_90) * DEGREES_90;
    return model && queue_device_model(model, bed->mappos.x.val, bed->mappos.y.val, bed->mappos.z.val,
        yaw, seed, max(0.f, interpolate_synced(turn-1.f, turn)) + (seed & 63));
}

static TbBool draw_lair_bed(const struct Thing *thing)
{
    if (!render_wall_materials || !thing_is_lair_totem(thing) || (thing->rendering_flags & TRF_Invisible) != 0)
        return false;
    const int x = thing->mappos.x.stl.num, y = thing->mappos.y.stl.num;
    const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    if (!room_role_matches(slab_corresponding_room(slab->kind), RoRoF_LairStorage)
        || slabmap_owner(slab) != thing->owner)
        return false;
    const unsigned int rotation = ((thing->move_angle_xy + DEGREES_45) / DEGREES_90) & 3u;
    const struct Thing *creature = thing_get(thing->lair.belongs_to);
    if (is_avatar_actor(creature) && queue_avatar_lair_piece(
            avatar_sleep_station(creature) == thing ? "avatar_quilt" : "avatar_bed", thing, creature->index))
        return true;
    unsigned int material;
    struct CreatureLairSurface surface;
    const struct PropMeshPart *mesh = thing_is_creature(creature)
        ? get_creature_lair_mesh(creature_code_name(creature->model), &material, &surface) : NULL;
    if (mesh && WorldViewRenderer_HasLairMaterial(material))
    {
        const float scale = lair_bed_scale(creature, &surface);
        if (queue_static_room_prop(mesh, (enum WallTextureLayer)(WALL_TEXTURE_LAIR_BASE + material),
            thing->mappos.x.val, thing->mappos.y.val, thing->mappos.z.val, rotation, scale, lair_bed_height_scale(scale)))
            return true;
    }
    if (lair_decor || !render_lair_and_pen || slab->kind != SlbT_LAIR)
        return false;
    return queue_lair_pen_prop(LairBedA + (thing->model & 1u), thing->mappos.x.val, thing->mappos.y.val,
        thing->mappos.z.val, rotation, 0.42f, 0.69f);
}

/** The installed bed a creature is asleep on, and its scaled sleeping surface. */
static const struct Thing *sleeping_lair_bed(const struct Thing *creature, unsigned int *rotation,
    struct CreatureLairSurface *surface)
{
    if (!render_wall_materials || !thing_is_creature(creature) || !creature_is_sleeping(creature))
        return NULL;
    const struct CreatureControl *control = creature_control_get_from_thing(creature);
    const struct Thing *bed = thing_get(control->lairtng_idx);
    if (!thing_is_lair_totem(bed) || bed->lair.belongs_to != creature->index || (bed->rendering_flags & TRF_Invisible) != 0
        || bed->mappos.x.stl.num != creature->mappos.x.stl.num || bed->mappos.y.stl.num != creature->mappos.y.stl.num)
        return NULL;
    unsigned int material;
    if (!get_creature_lair_mesh(creature_code_name(creature->model), &material, surface)
        || !WorldViewRenderer_HasLairMaterial(material))
        return NULL;
    *rotation = ((bed->move_angle_xy + DEGREES_45) / DEGREES_90) & 3u;
    const float scale = lair_bed_scale(creature, surface);
    surface->height = lroundf(surface->height * lair_bed_height_scale(scale));
    surface->min_x = lroundf(surface->min_x * scale);
    surface->max_x = lroundf(surface->max_x * scale);
    surface->min_y = lroundf(surface->min_y * scale);
    surface->max_y = lroundf(surface->max_y * scale);
    return bed;
}

/** Position the stable pose anchor at the rotated sleeping surface. */
static void place_sleeper_on_bed(const struct Thing *bed, unsigned int rotation, const struct CreatureLairSurface *surface,
    int *x, int *y, int *z)
{
    const int px = (surface->min_x + surface->max_x) / 2;
    const int py = (surface->min_y + surface->max_y) / 2;
    const int ox[4] = {px, -py, -px, py}, oy[4] = {py, px, -py, -px};
    *x = bed->mappos.x.val + ox[rotation];
    *y = bed->mappos.y.val + oy[rotation];
    *z = bed->mappos.z.val + surface->height;
}

static TbBool draw_vault_hoard(const struct Thing *thing, int tier)
{
    const int x = thing->mappos.x.val, y = thing->mappos.y.val, z = thing->mappos.z.val;
    const unsigned char team = mesh_team_colour(thing->owner);
    // Keep the fronts visible from the starting camera. Each pile is a single
    // gameplay object, even when it has multiple pieces on the same plinth.
    const enum VaultPart main_part = tier >= 4 ? VaultChest : tier == 3 ? VaultBars : VaultBag;
    static const float sizes[] = {1.f, .84f, .83f, .91f, .79f, 1.f};
    // Scale the whole arrangement around the slab centre, including the
    // sub-piles and plinth. Local offsets are in 1/256 subtile units.
    const float scale = .75f;
    const float size = scale * sizes[clamp(tier, 1, 5)];
    const int dx = lroundf(scale * (tier == 2 ? -94 : tier == 4 ? -41 : 0));
    const int dy = tier >= 4 ? lroundf(-44 * scale) : 0;
    const int top = z + 20 + lroundf(24 * scale);
    if (!queue_vault_piece(main_part, x+dx, y+dy, top, 0, size, size, team))
        return false;
    queue_vault_piece(VaultPlinth, x, y, z+20, 0, scale, scale, team);
    if (tier == 2)
        queue_vault_piece(VaultBag, x+lroundf(103*scale), y+lroundf(39*scale), top, 3, .68f*scale, .72f*scale, team);
    if (tier >= 4)
        queue_vault_piece(VaultBars, x+lroundf(115*scale), y+lroundf(170*scale), top, 0, .49f*scale, .49f*scale, team);
    if (tier >= 5)
        queue_vault_piece(VaultBag, x-lroundf(135*scale), y+lroundf(165*scale), top, 0, .58f*scale, .61f*scale, team);
    return true;
}

static TbBool draw_treasury_hoard(const struct Thing *thing)
{
    if (!render_treasury || !object_is_gold_hoard(thing) || thing->valuable.gold_stored <= 0
        || (thing->rendering_flags & TRF_Invisible) != 0)
        return false;
    const int x = thing->mappos.x.stl.num, y = thing->mappos.y.stl.num;
    const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    if (slab->kind != SlbT_TREASURE || slabmap_owner(slab) != thing->owner)
        return false;
    const int size = get_wealth_size_of_gold_hoard_object(thing);
    if (nexus_treasury)
        return draw_vault_hoard(thing, size);
    const enum TreasuryPart piece = size >= 4 ? TreasuryLargePile : size >= 3 ? TreasuryMediumPile : TreasurySmallPile;
    if (!queue_treasury_prop(piece, thing->mappos.x.val, thing->mappos.y.val, thing->mappos.z.val,
        terrain_variant_key(x, y, 41) & 3u, 1.f, 1.f))
        return false;
    if (slab->room_index == 0 || x % STL_PER_SLB != 1 || y % STL_PER_SLB != 1)
        return true;

    // Submit one low coin bed per shared edge, from the north or west hoard.
    static const int offset[2][2] = {{STL_PER_SLB, 0}, {0, STL_PER_SLB}};
    for (unsigned int axis = 0; axis < 2; ++axis)
    {
        const int nx = x + offset[axis][0], ny = y + offset[axis][1];
        if (nx >= game.map_subtiles_x || ny >= game.map_subtiles_y
            || !map_block_revealed(get_map_block_at(nx, ny), my_player_number))
            continue;
        const struct SlabMap *neighbor = get_slabmap_for_subtile(nx, ny);
        if (neighbor->room_index != slab->room_index || slabmap_owner(neighbor) != thing->owner)
            continue;
        const struct Thing *other = find_gold_hoard_at(nx, ny);
        if (thing_is_invalid(other) || other->owner != thing->owner || other->valuable.gold_stored <= 0
            || (other->rendering_flags & TRF_Invisible) || other->mappos.z.val != thing->mappos.z.val)
            continue;
        const int tier = min(size, get_wealth_size_of_gold_hoard_object(other));
        queue_scaled_room_prop(&treasury_model[TreasurySmallPile], WallTextureTreasuryGold,
            (thing->mappos.x.val + other->mappos.x.val) / 2, (thing->mappos.y.val + other->mappos.y.val) / 2,
            thing->mappos.z.val + 3, axis, 1.15f, .40f + .11f * tier, .45f + .10f * tier);
    }
    return true;
}

struct PropPose {
    const unsigned char *first, *second;
    int stride;
    float blend;
};

static struct PropPose prop_pose_at(const struct PropMeshPart *part, float phase)
{
    if (part->frames == 0)
        return (struct PropPose){part->vertex_data, part->vertex_data, MeshVertexBytes, 0.f};
    const float pose = clamp(phase, 0.f, 1.f) * (part->frames - 1);
    const int frame = (int)pose;
    const int stride = 6;
    return (struct PropPose){part->poses + frame * part->vertices * stride,
        part->poses + min(frame + 1, part->frames - 1) * part->vertices * stride, stride, pose - frame};
}

static void prop_pose_vertex(const struct PropPose *pose, unsigned int vertex, int point[3])
{
    const int offset = vertex * pose->stride;
    for (int axis = 0; axis < 3; ++axis)
        point[axis] = mesh_coordinate(pose->first + offset + axis * 2, pose->second + offset + axis * 2, pose->blend);
}

static void queue_scenery_mesh_part(const struct PropMeshPart *part, int world_x, int world_y,
    int divisor, enum WallTextureLayer material, float phase, unsigned char team_colour, TbBool rotate)
{
    const struct PropPose pose = prop_pose_at(part, phase);
    for (unsigned int i = 0; i < part->vertices; ++i)
    {
        int point[3];
        prop_pose_vertex(&pose, i, point);
        const int x = point[0] / divisor, y = point[1] / divisor, z = point[2] / divisor;
        projected_props[i] = project_mesh_point(world_x + (rotate ? -y : x),
            world_y + (rotate ? x : y), COORD_PER_STL + z);
    }
    int shade = material == WallTextureGatewayFloor ? 7500 : 10000;
    if (material == WallTextureHeartCore)
        shade = 6400 + lroundf(4200 * (1.f - fabsf(2.f * phase - 1.f)));
    queue_prop_faces(part, projected_props, material, shade, 0, team_colour);
}

static int wfto_prop_layer(enum WftoProp prop)
{
    static const char *const textures[WftoPropCount] = {
        [WftoGoldSmall] = "gold-small", [WftoGoldMedium] = "gold-medium", [WftoGoldLarge] = "gold-large",
        [WftoPiglet] = "piglet", [WftoHaste] = "haste", [WftoHellfire] = "hellfire", [WftoFreeze] = "freeze",
        [WftoBook] = "book", [WftoSpecial] = "special", [WftoHeroGate] = "hero-gate", [WftoPrisonBars] = "prison-bars",
        [WftoCrypt] = "crypt", [WftoTorture] = "torture", [WftoBanner] = "banner", [WftoAltar] = "altar",
        [WftoBallista] = "ballista", [WftoBolt] = "bolt", [WftoArrow] = "arrow", [WftoLightning] = "lightning",
        [WftoSentry] = "sentry", [WftoSpirit] = "spirit", [WftoWraith] = "wraith",
    };
    if (prop == WftoPropCount)
        return 0;
    char filename[32];
    snprintf(filename, sizeof(filename), "wfto-%s.png", textures[prop]);
    const int layer = WorldViewRenderer_ModelMaterialLayer(filename);
    return layer > 0 && WALL_TEXTURE_MODEL_BASE + layer <= UINT16_MAX ? WALL_TEXTURE_MODEL_BASE + layer : 0;
}

static enum WftoProp wfto_potion_prop(ThingModel model)
{
    const char *code = trap_code_name(model);
    if (strcmp(code, "POTION_HASTE") == 0)
        return WftoHaste;
    if (strcmp(code, "POTION_HELLFIRE") == 0)
        return WftoHellfire;
    if (strcmp(code, "POTION_FREEZE") == 0)
        return WftoFreeze;
    return WftoPropCount;
}

static enum WftoProp wfto_prop_for_thing(const struct Thing *thing)
{
    switch (thing->class_id)
    {
    case TCls_Object:
        switch (thing->model)
        {
        case ObjMdl_ChickenGrowing:
        case ObjMdl_ChickenStb:
        case ObjMdl_ChickenWob:
        case ObjMdl_ChickenCrk:
        case ObjMdl_ChickenMature:
            return WftoPiglet;
        case ObjMdl_Goldl:
            return thing->valuable.gold_stored < 200 ? WftoGoldSmall :
                thing->valuable.gold_stored < 500 ? WftoGoldMedium : WftoGoldLarge;
        case ObjMdl_HeroGate: return WftoHeroGate;
        case ObjMdl_PrisonBar: return WftoPrisonBars;
        case ObjMdl_Gravestone: return WftoCrypt;
        case ObjMdl_TortureSpike: return WftoTorture;
        case ObjMdl_StatueLit: return WftoAltar;
        default: break;
        }
        if (thing_is_spellbook(thing))
            return WftoBook;
        if (thing_is_special_box(thing))
            return WftoSpecial;
        if (object_is_guard_flag(thing))
            return WftoBanner;
        break;
    case TCls_Trap:
        if (thing_is_deployed_trap(thing))
        {
            const char *code = trap_code_name(thing->model);
            if (strcmp(code, "BALLISTA") == 0) return WftoBallista;
            if (strcmp(code, "LIGHTNING") == 0) return WftoLightning;
            if (strcmp(code, "SENTRY") == 0 || strcmp(code, "BOMBARD") == 0) return WftoSentry;
        }
        break;
    case TCls_Shot:
        if (strcmp(shot_code_name(thing->model), "SHOT_BALLISTA") == 0) return WftoBolt;
        if (strcmp(shot_code_name(thing->model), "SHOT_ARROW") == 0) return WftoArrow;
        break;
    case TCls_Creature:
        if (!creature_under_spell_effect(thing, CSAfF_Chicken))
        {
            const char *code = creature_code_name(thing->model);
            if (strcmp(code, "GHOST") == 0) return WftoWraith;
            if (strcmp(code, "FLOATING_SPIRIT") == 0) return WftoSpirit;
        }
        break;
    default: break;
    }
    return WftoPropCount;
}

static void animate_piglet_stride(const struct PropMeshPart *part, unsigned int vertex, int point[3], float stride)
{
    const unsigned char *rest = part->vertex_data + vertex * MeshVertexBytes;
    const int x = (int16_t)mesh_word(rest), y = (int16_t)mesh_word(rest + 2), z = (int16_t)mesh_word(rest + 4);
    // At the piglet's export scale the feet sit below z=44, in four distinct quadrants.
    // Taper each diagonal pair's swing toward the body so the joints stay attached.
    const float leg_weight = clamp((44 - z) / 44.f, 0.f, 1.f);
    const float leg_stride = ((x < 0) == (y < 0)) ? stride : -stride;
    point[1] += lroundf(24.f * leg_stride * leg_weight);
    point[2] += lroundf(17.f * max(0.f, leg_stride) * leg_weight + 5.f * fabsf(stride) * (1.f - leg_weight));
}

static TbBool queue_wfto_prop(enum WftoProp prop, const struct Coord3d *pos,
    int yaw, int pitch, float phase, float scale, unsigned char material_flags, float piglet_stride)
{
    const struct PropMeshPart *parts = get_wfto_props();
    const int layer = parts != NULL ? wfto_prop_layer(prop) : 0;
    if (layer == 0)
        return false;
    const struct PropMeshPart *part = &parts[prop];
    if (poly_pool_end - getpoly < part->faces * prop_triangle_budget()
        + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return false;
    const struct PropPose pose = prop_pose_at(part, phase);
    const float sy = LbSinL(yaw & ANGLE_MASK) / 65536.f, cy = LbCosL(yaw & ANGLE_MASK) / 65536.f;
    const float sp = LbSinL(pitch & ANGLE_MASK) / 65536.f, cp = LbCosL(pitch & ANGLE_MASK) / 65536.f;
    for (unsigned int i = 0; i < part->vertices; ++i)
    {
        int point[3];
        prop_pose_vertex(&pose, i, point);
        if (piglet_stride != 0.f)
            animate_piglet_stride(part, i, point, piglet_stride);
        const float x = point[0] * scale, y = (cp * point[1] + sp * point[2]) * scale;
        const float z = (cp * point[2] - sp * point[1]) * scale;
        projected_props[i] = project_mesh_point(pos->x.val + lroundf(cy * x - sy * y),
            pos->y.val + lroundf(sy * x + cy * y), pos->z.val + lroundf(z));
    }
    const int light = get_subtile_lightness(&game.lish, pos->x.stl.num, pos->y.stl.num);
    queue_prop_faces(part, projected_props, (enum WallTextureLayer)layer, clamp(light + 2000, 5600, 13500), -3, material_flags);
    return true;
}

static TbBool draw_wfto_thing(const struct Thing *thing, const struct Coord3d *pos)
{
    const enum WftoProp prop = wfto_prop_for_thing(thing);
    if (prop == WftoPropCount)
        return false;
    int yaw = thing->move_angle_xy, pitch = 0;
    float phase = 0.f, scale = 1.f, piglet_stride = 0.f;
    unsigned char flags = thing->class_id == TCls_Trap && (thing->rendering_flags & TRF_Transpar_Flags) != 0
        ? MODEL_MATERIAL_TRANSLUCENT : 0;
    switch (prop)
    {
    case WftoPiglet:
        // The exported pig faces +Y, while a heading of zero moves toward -Y.
        yaw += DEGREES_180;
        switch (thing->model)
        {
        case ObjMdl_ChickenGrowing: scale = .32f; break;
        case ObjMdl_ChickenStb: scale = .44f; break;
        case ObjMdl_ChickenWob: scale = .57f; break;
        case ObjMdl_ChickenCrk: scale = .73f; break;
        default: break;
        }
        phase = ((get_gameturn() + thing->index * 7u) % 36) / 36.f;
        if (thing->model == ObjMdl_ChickenMature)
        {
            const MapCoordDelta moved = max(abs(thing->mappos.x.val - thing->previous_mappos.x.val),
                abs(thing->mappos.y.val - thing->previous_mappos.y.val));
            const float step = (get_gameturn() + thing->index * 3u) % 10;
            piglet_stride = clamp(moved / 28.f, 0.f, 1.f) * sinf(interpolate_synced(step - 1.f, step) * .62831853f);
        }
        break;
    case WftoWraith: case WftoSpirit:
        phase = ((get_gameturn() + thing->index * 7u) % 36) / 36.f;
        flags = MODEL_MATERIAL_TRANSLUCENT;
        break;
    case WftoBolt: case WftoArrow:
        pitch = thing->move_angle_z;
        break;
    case WftoPrisonBars:
        // Rooms with a central cage draw their bars around it instead.
        if (room_has_prison_cage(subtile_room_get(thing->mappos.x.stl.num, thing->mappos.y.stl.num)))
            return true;
        if (prison_model && get_slabmap_for_subtile(pos->x.stl.num, pos->y.stl.num)->kind == SlbT_PRISON)
            return queue_prison_prop(PrisonRail, subtile_coord_center(pos->x.stl.num), subtile_coord_center(pos->y.stl.num),
                pos->z.val, pos->y.stl.num % STL_PER_SLB == 1, lens_mode == 0 && settings.video_cluedo_mode ? .36f : 1.f,
                mesh_team_colour(thing->owner));
        if (pos->y.stl.num % STL_PER_SLB == 1 && pos->x.stl.num % STL_PER_SLB != 1)
            yaw += DEGREES_90;
        break;
    case WftoBanner:
        // The guard post kit draws its own pennant on each slab.
        if (guardpost_model && get_slabmap_for_subtile(pos->x.stl.num, pos->y.stl.num)->kind == SlbT_GUARDPOST)
            return true;
        if (thing->owner != game.neutral_player_num)
            flags = MODEL_MATERIAL_TEAM + 1 + get_player_color_idx(thing->owner);
        break;
    case WftoBallista: case WftoSentry:
        if (thing->trap.rearm_turn > get_gameturn())
        {
            const struct TrapConfigStats *stats = get_trap_model_stats(thing->model);
            const GameTurnDelta elapsed = get_gameturn() - (thing->trap.rearm_turn - stats->shots_delay);
            const int duration = clamp(stats->shots_delay, 1, 16);
            phase = clamp(elapsed / (float)duration, 0.f, 1.f);
        }
        break;
    default: break;
    }
    return queue_wfto_prop(prop, pos, yaw, pitch, phase, scale, flags, piglet_stride);
}

static void draw_wfto_potion_impact(const struct Thing *effect)
{
    if (effect->shot_effect.parent_class_id != TCls_Trap)
        return;
    const int age = get_gameturn() - effect->creation_turn;
    if (age < 0 || age >= 7)
        return;
    const enum WftoProp prop = wfto_potion_prop(effect->shot_effect.parent_model);
    if (prop == WftoPropCount)
        return;
    // A brief bottle tumble above the point of impact, alongside the native potion cloud.
    struct Coord3d pos = effect->mappos;
    pos.z.val += 88 - age * 12;
    queue_wfto_prop(prop, &pos, DEGREES_45, age * (DEGREES_90 / 5), 0.f, 1.f - age / 9.f, 0, 0.f);
}


// Only the flame swatch moves. Bend each rising section in model space
// before projection, so the roots stay fixed to the coals at any camera angle.
static void queue_heart_brazier(const struct PropMeshPart *part, int x, int y, int divisor,
    int corner, unsigned char team, float seconds)
{
    if (poly_pool_end - getpoly < part->faces * prop_triangle_budget()
        + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return;
    const float t = seconds + corner * 1.73f;
    const float flicker = .64f*sinf(11.f*t) + .36f*sinf(17.f*t);
    for (unsigned int i = 0; i < part->vertices; ++i)
    {
        const unsigned char *v = part->vertex_data + i * MeshVertexBytes;
        float dx = (int16_t)mesh_word(v), dy = (int16_t)mesh_word(v + 2);
        float dz = (int16_t)mesh_word(v + 4);
        if (mesh_word(v + 6) >= 49152 && mesh_word(v + 8) >= 49152)
        {
            const float h = fmaxf(0.f, (dz - 234.f) / 256.f);
            const int tongue = ((int)mesh_word(v + 6) - 49152) * 7 / 16384;
            const float wave = 8.f*t - 6.5f*h + tongue*1.59f;
            dz += h*(24.f*flicker + 41.f*sinf(13.f*t + tongue*3.5f));
            dx += h*(31.f*sinf(wave) + 18.f*sinf(5.f*t + dy*.026f));
            dy += h*(25.f*cosf(wave + .7f) + 12.f*sinf(14.f*t));
        }
        const float offsets_x[4] = {dx, -dy, -dx, dy};
        const float offsets_y[4] = {dy, dx, -dy, -dx};
        projected_props[i] = project_mesh_point(x + lroundf(offsets_x[corner]/divisor),
            y + lroundf(offsets_y[corner]/divisor), COORD_PER_STL + 21/divisor + lroundf(dz/divisor));
    }
    const int light = get_subtile_lightness(&game.lish, coord_subtile(x), coord_subtile(y));
    queue_prop_faces(part, projected_props, WallTextureHeartSteps, clamp(light + 1600, 5000, 12800), -3, team);
    project_fixture_light(x,y,COORD_PER_STL + 322/divisor,0,0,.83f/divisor,1.08f+.16f*flicker);
}

static void queue_vault_walls(const struct PropMeshPart *panel, enum WallTextureLayer material,
    int cx, int cy, int divisor, PlayerNumber owner, unsigned char team)
{
    // A full face belongs only on an existing fortified wall. The sandbox's
    // open ring and the approaches to other rooms must stay walkable.
    const int half_span = divisor == 1 ? 4 : 1;
    static const int rotation[4] = {0, 2, 3, 1};
    for (int side = 0; side < WallFaceCount; ++side)
    {
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        for (int i = 1-half_span; i < half_span; i += STL_PER_SLB)
        {
            const int sx = cx + dx*(half_span+1) + dy*i;
            const int sy = cy + dy*(half_span+1) + dx*i;
            if (subtile_coords_invalid(sx, sy))
                continue;
            const struct SlabMap *wall = get_slabmap_for_subtile(sx, sy);
            const int h = visible_wall_height(sx, sy);
            if (h < 2 || !slab_kind_is_fortified_wall(wall->kind) || (owner != PLAYER_NEUTRAL && owner != game.neutral_player_num && slabmap_owner(wall) != owner))
                continue;
            queue_scaled_prop_tinted(panel, material,
                subtile_coord_center(sx)-dx*172, subtile_coord_center(sy)-dy*172, COORD_PER_STL,
                rotation[side], 1.f, 1.f, (h-1)/4.f, team);
        }
    }
}

static void queue_heart_fittings(const struct Thing *heart, int divisor, float phase)
{
    static TbBool checked, ready;
    static unsigned char data[64 * 1024];
    static struct PropMeshPart fittings[2];
    if (!checked)
    {
        ready = load_prop_parts("heart-fittings.dat", "KNHRFIT1", data, sizeof(data), fittings, 2, 0, NULL);
        checked = true;
        if (ready)
            SYNCLOG("Loaded Dungeon Heart braziers and wall relief");
    }
    if (!ready)
        return;

    const int x = heart->mappos.x.val, y = heart->mappos.y.val;
    const int cx = coord_subtile(x), cy = coord_subtile(y);
    const int floor = COORD_PER_STL;
    if (!(heart->rendering_flags & TRF_Invisible))
        project_fixture_light(x,y,floor+494/divisor,0,0,1.65f/divisor,
            .68f+.32f*(1.f-fabsf(2.f*phase-1.f)));
    const int offset = HEART_BRAZIER_OFFSET / divisor; // Matches the surface grid in tools/heart/export.py
    for (int j = 0; j < 4; ++j)
    {
        const int bx = x + (j & 1 ? offset : -offset), by = y + (j & 2 ? offset : -offset);
        queue_heart_brazier(&fittings[0], bx, by, divisor, j, mesh_team_colour(heart->owner), corridor_lights.kit_time);
    }

    queue_vault_walls(&fittings[1], WallTextureHeartSteps, cx, cy, divisor, heart->owner, mesh_team_colour(heart->owner));
}

static void queue_dungeon_hearts(void)
{
    const struct PropMeshPart *heart_model = get_dungeon_heart_mesh();
    if (heart_model == NULL || !WorldViewRenderer_HasTerrainMaterial(WallTextureHeartCore))
        return;
    const struct StructureList *objects = get_list_for_thing_class(TCls_Object);
    const ptrdiff_t budget = (heart_model[0].faces + heart_model[1].faces + heart_model[2].faces)
        * prop_triangle_budget();
    unsigned int index = objects->index;
    for (unsigned int visited = 0; index != 0 && visited < THINGS_COUNT; ++visited)
    {
        const struct Thing *thing = thing_get(index);
        if (thing_is_invalid(thing) || poly_pool_end - getpoly < budget)
            break;
        index = thing->next_of_class;
        if (thing->model != ObjMdl_SoulCountainer || !thing_is_dungeon_heart(thing))
            continue;
        const int x = thing->mappos.x.stl.num, y = thing->mappos.y.stl.num;
        const struct Room *room = subtile_room_get(x, y);
        struct RenderedRoomMesh footprint;
        if (thing->mappos.x.val != subtile_coord_center(x) || thing->mappos.y.val != subtile_coord_center(y)
            || !room_exists(room) || room->kind != RoK_DUNGHEART || room->central_stl_x != x || room->central_stl_y != y
            || !room_mesh_footprint(room, x, y, SlbT_DUNGHEART, thing->index, &footprint))
            continue;
        const int divisor = footprint.x1 - footprint.x0 == 9 ? 1 : 3;
        float phase = clamp(thing->anim_time, 0, 2303) / 4606.f;
        if ((int8_t)thing->heart.beat_direction < 0)
            phase = 1.f - phase;
        const unsigned char heraldry = heart_kit ? mesh_team_colour(thing->owner) : 0;
        queue_scenery_mesh_part(&heart_model[0], thing->mappos.x.val, thing->mappos.y.val, divisor, WallTextureHeartFloor, 0, heraldry, false);
        queue_scenery_mesh_part(&heart_model[1], thing->mappos.x.val, thing->mappos.y.val, divisor, WallTextureHeartSteps, 0, heraldry, false);
        if ((thing->rendering_flags & TRF_Invisible) == 0)
            queue_scenery_mesh_part(&heart_model[2], thing->mappos.x.val, thing->mappos.y.val, divisor, WallTextureHeartCore,
                phase, mesh_team_colour(thing->owner), false);
        if (heart_kit)
            queue_heart_fittings(thing, divisor, phase);
        rendered_rooms[rendered_room_count++] = footprint;
    }
}

static int compare_mist_depth(const void *left, const void *right)
{
    const float *a = left, *b = right;
    return (a[2] < b[2]) - (a[2] > b[2]);
}

// Project the moving centres with the same camera as the brass rings. The
// particles belong to the frame only and consume no game things or RNG.
static void queue_portal_mist(int cx, int cy, int divisor, unsigned char colour)
{
    const float time = corridor_lights.kit_time;
    const float unit = COORD_PER_STL / (float)divisor;
    for (int i = 0; i < 64 && corridor_lights.mist_count < PORTAL_MIST_LIMIT; ++i)
    {
        const float seed = i * 2.39996f;
        const int strand = i % 3;
        const float age = time * (strand == 2 ? .391f : .305f) + i * .618034f;
        const float h = age - floorf(age);
        const float swell = sinf(h * 3.141593f);
        const float angle = 8.1f*h - 1.64f*time + 3.141593f*strand + .18f*sinf(seed);
        const float radius = strand == 2 ? .14f*swell : (.12f+.578f*swell) * (1.f+.18f*cosf(seed));
        const int x = cx + lroundf(unit*(radius*cosf(angle) + .12f*sinf(8.f*h+time)*h));
        const int y = cy + lroundf(unit*(radius*sinf(angle) + .15f*cosf(6.f*h-time)*h));
        const int z = COORD_PER_STL + lroundf(unit*(.53f+3.98f*h));
        const struct EngineCoord p = project_mesh_point(x,y,z);
        if (p.z < 32 || p.z >= Z_DRAW_DISTANCE_MAX)
            continue;
        const float scale = lens_mode != 0 ? (float)lens * COORD_PER_STL / p.z
            : (float)(camera_zoom / pixel_size) * COORD_PER_STL / 65536.f;
        const float width = strand == 0 ? 1.14f : (strand == 1 ? .86f : 1.f);
        const float size = (.246f+.392f*swell+.131f*h+.062f*sinf(seed)) * width * scale / divisor;
        if (p.view_width < -size || p.view_width > vec_window_width+size
            || p.view_height < -size || p.view_height > vec_window_height+size)
            continue;
        float *dst = corridor_lights.mist[corridor_lights.mist_count++];
        dst[0]=p.view_width; dst[1]=p.view_height; dst[2]=p.z; dst[3]=size;
        dst[4]=seed; dst[5]=h; dst[6]=strand; dst[7]=colour;
    }
}

// Share the depth-tested instanced particle pass. Styles 0..2 are portal
// mist. Styles 3 and 4 are a gold or blue glint, 5 is the rising halo.
static void queue_room_spark(int x, int y, int z, float radius, float seed, float age, int style)
{
    if (age <= 0.f || age >= 1.f || corridor_lights.mist_count >= PORTAL_MIST_LIMIT)
        return;
    const struct EngineCoord p = project_mesh_point(x,y,z);
    if (p.z < 32 || p.z >= Z_DRAW_DISTANCE_MAX)
        return;
    const float scale = lens_mode ? (float)lens * COORD_PER_STL / p.z
        : (float)(camera_zoom / pixel_size) * COORD_PER_STL / 65536.f;
    const float size = max(2.f, radius*scale);
    if (p.view_width < -size || p.view_width > vec_window_width+size
        || p.view_height < -size || p.view_height > vec_window_height+size)
        return;
    float *dst = corridor_lights.mist[corridor_lights.mist_count++];
    dst[0]=p.view_width; dst[1]=p.view_height; dst[2]=p.z; dst[3]=size;
    dst[4]=seed; dst[5]=age; dst[6]=style; dst[7]=0;
}

static void queue_workshop_strike(const struct Thing *worker)
{
    const struct CreatureControl *ctrl = creature_control_get_from_thing(worker);
    if (ctrl->workshop.job_stage != JobStage_Manufacturing || ctrl->instance_id != CrInst_SWING_WEAPON_SWORD)
        return;
    const int x = ctrl->workshop.stl_x, y = ctrl->workshop.stl_y;
    const float elapsed = interpolate_synced(ctrl->inst_turn-1.f, ctrl->inst_turn) - ctrl->inst_action_turns;
    if (elapsed <= 0.f || elapsed >= 8.f || get_slabmap_for_subtile(x,y)->kind != SlbT_WORKSHOP)
        return;
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y);
    if (abs(worker->mappos.x.val-wx) > 430 || abs(worker->mappos.y.val-wy) > 430)
        return;
    const int z = worker->mappos.z.val + 336;
    for (int i = 0; i < 9; ++i)
    {
        const float age = elapsed/(6.f+i%3);
        const float a = 2.4f*i + worker->index;
        const float r = age*(110+19*(i%5));
        queue_room_spark(wx+lroundf(r*cosf(a)),wy+lroundf(r*sinf(a)),
            z+lroundf(age*(335+55*(i%4)-564*age)),.093f,a,age,3);
    }
}

static void queue_research_burst(const struct Thing *effect)
{
    const float duration = max(1, get_effect_model_stats(effect->model)->start_health);
    const float t = (duration - effect->health + interpolate_time)/duration;
    const int x = effect->mappos.x.val, y = effect->mappos.y.val, z = effect->mappos.z.val;
    queue_room_spark(x,y,z+202,1.18f,0,t,5);
    // Stagger launches along two counter-rotating helices. Their tips
    // separate as they rise, leaving the new book stack visible underneath.
    for (int i=0; i<56; ++i)
    {
        const float seed = i*2.399963f + effect->index*.137f;
        const float age = (t-.58f*(i/55.f)) / (.34f+.08f*cosf(seed));
        if (age <= 0.f || age >= 1.f)
            continue;
        const float turn = seed + (i&1 ? 1.f : -1.f)*age*3.7f;
        const float spread = (.31f+.87f*age+.48f*sinf(3.14159f*age))*(1.f+.32f*sinf(seed));
        const int px = x + lroundf(COORD_PER_STL*spread*cosf(turn));
        const int py = y + lroundf(COORD_PER_STL*spread*sinf(turn));
        const int pz = z + lroundf(COORD_PER_STL*(.39f+age*(2.31f+.72f*cosf(seed))));
        queue_room_spark(px,py,pz,i%5 ? .172f : .32f,seed,age, i%3 ? 3 : 4);
    }
}

static void queue_gateways(void)
{
    const struct PropMeshPart *gateway_model = get_gateway_mesh();
    if (gateway_model == NULL || !WorldViewRenderer_HasTerrainMaterial(WallTextureGatewayStones))
        return;
    const TbBool original = gateway_model[PortalOrrery].faces != 0;
    const int parts = original ? PortalWall : GatewayPartCount;
    ptrdiff_t budget = 0;
    for (int i = 0; i < parts; ++i)
        budget += gateway_model[i].faces * prop_triangle_budget();
    const float phase = original ? fmodf(corridor_lights.kit_time * .19f, 1.f) : (get_gameturn() % 50) / 50.f;
    unsigned int index = game.entrance_room_id;
    for (unsigned int visited = 0; index != 0 && visited < ROOMS_COUNT; ++visited)
    {
        const struct Room *room = room_get(index);
        if (room_is_invalid(room) || poly_pool_end - getpoly < budget)
            break;
        index = room->next_of_kind;
        const int x = room->central_stl_x, y = room->central_stl_y;
        struct RenderedRoomMesh footprint;
        if (room->kind != RoK_ENTRANCE || !room_mesh_footprint(room, x, y, SlbT_ENTRANCE, 0, &footprint))
            continue;
        const int divisor = footprint.x1 - footprint.x0 == 9 ? 1 : 3;
        const unsigned char colour = get_entrance_room_colour(room);
        unsigned char mesh_colour = colour < COLOURS_COUNT && colour != PLAYER_NEUTRAL ? colour + 1 : 0;
        if (original)
        {
            // Low nibble retains the smoke colour. Bits 4/5 select the portal
            // shader and the transition to the next colour while unclaimed.
            mesh_colour |= 16;
            if (room->owner == game.neutral_player_num || room->owner == PLAYER_NEUTRAL)
                mesh_colour |= 32;
        }
        for (int part = 0; part < parts; ++part)
            queue_scenery_mesh_part(&gateway_model[part], subtile_coord_center(x), subtile_coord_center(y), divisor,
                part == 0 ? WallTextureGatewayFloor : WallTextureGatewayStones, phase,
                original || part != 0 ? mesh_colour : 0, false);
        if (original)
        {
            queue_vault_walls(&gateway_model[PortalWall], WallTextureGatewayStones, x, y, divisor, room->owner, mesh_colour);
            queue_portal_mist(subtile_coord_center(x),subtile_coord_center(y),divisor,mesh_colour);
        }
        rendered_rooms[rendered_room_count++] = footprint;
    }
    if (corridor_lights.mist_count > 1)
        qsort(corridor_lights.mist, corridor_lights.mist_count, sizeof(corridor_lights.mist[0]), compare_mist_depth);
}

enum { DoorSceneryParts = 12 };

struct DoorSceneryMesh {
    const char *code, *asset, *texture;
    TbBool checked, ready;
    struct PropMeshPart parts[DoorSceneryParts];
};

static struct DoorSceneryMesh door_scenery_meshes[] = {
    {.code = "WOOD", .asset = "door-wood.dat", .texture = "door-wood.png"},
    {.code = "BRACED", .asset = "door-braced.dat", .texture = "door-braced.png"},
    {.code = "STEEL", .asset = "door-steel.dat", .texture = "door-steel.png"},
    {.code = "MAGIC", .asset = "door-magic.dat", .texture = "door-magic.png"},
    {.code = "SECRET", .asset = "door-secret.dat", .texture = "door-secret.png"},
    {.code = "MIDAS", .asset = "door-midas.dat", .texture = "door-midas.png"},
    {.code = "PORTCULLIS", .asset = "door-steel.dat", .texture = "door-steel.png"},
    {.code = "GLACIAL", .asset = "door-magic.dat", .texture = "door-magic.png"},
};

static const struct DoorSceneryMesh *door_scenery_for_model(ThingModel model)
{
    static unsigned char data[sizeof(door_scenery_meshes) / sizeof(door_scenery_meshes[0])][384 * 1024];
    const char *code = door_code_name(model);
    for (size_t i = 0; i < sizeof(door_scenery_meshes) / sizeof(door_scenery_meshes[0]); ++i)
    {
        struct DoorSceneryMesh *door = &door_scenery_meshes[i];
        if (strcmp(code, door->code) != 0)
            continue;
        if (!door->checked)
        {
            door->checked = true;
            door->ready = load_prop_parts(door->asset, "KNWDOOR1", data[i], sizeof(data[i]),
                door->parts, DoorSceneryParts, 0, NULL) && door->parts[0].faces != 0;
            if (door->ready)
                SYNCLOG("Loaded WFTO door mesh for %s", code);
        }
        return door->ready ? door : NULL;
    }
    return NULL;
}

static void queue_door_meshes(void)
{
    const struct StructureList *doors = get_list_for_thing_class(TCls_Door);
    if (doors->index == 0)
        return;
    memset(rendered_door_slabs, 0, sizeof(rendered_door_slabs));
    unsigned int index = doors->index;
    for (unsigned int visited = 0; index != 0 && visited < THINGS_COUNT; ++visited)
    {
        struct Thing *door = thing_get(index);
        if (thing_is_invalid(door))
            break;
        index = door->next_of_class;
        const int x = door->mappos.x.stl.num, y = door->mappos.y.stl.num;
        if (x <= 1 || y <= 1 || x + 1 >= game.map_subtiles_x || y + 1 >= game.map_subtiles_y
            || door_is_hidden_to_player(door, my_player_number))
            continue;
        TbBool revealed = true;
        for (int sy = y - 1; sy <= y + 1; ++sy)
            for (int sx = x - 1; sx <= x + 1; ++sx)
                revealed &= map_block_revealed(get_map_block_at(sx, sy), my_player_number);
        if (!revealed)
            continue;

        const int wx = door->mappos.x.val, wy = door->mappos.y.val;
        unsigned short clip = 0x78;
        for (int dy = -384; dy <= 384; dy += 768)
        for (int dx = -384; dx <= 384; dx += 768)
        for (int z = 1; z <= 6; z += 5)
        {
            const struct EngineCoord point = project_mesh_point(wx + dx, wy + dy, z * COORD_PER_STL);
            clip &= point.clip_flags;
        }
        if (clip != 0)
            continue;
        const struct DoorSceneryMesh *mesh = door_scenery_for_model(door->model);
        if (mesh == NULL)
            continue;
        const int layer = WorldViewRenderer_ModelMaterialLayer(mesh->texture);
        if (layer <= 0 || WALL_TEXTURE_MODEL_BASE + layer > UINT16_MAX)
            continue;
        ptrdiff_t budget = 0;
        for (int i = 0; i < DoorSceneryParts; ++i)
            budget += mesh->parts[i].faces * prop_triangle_budget();
        if (poly_pool_end - getpoly < budget + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
            continue;
        const float opening = clamp(door->door.closing_counter, 0, 768) / 768.f;
        for (int i = 0; i < DoorSceneryParts; ++i)
        {
            const struct PropMeshPart *part = &mesh->parts[i];
            if (part->faces != 0)
                queue_scenery_mesh_part(part, wx, wy, 1, (enum WallTextureLayer)(WALL_TEXTURE_MODEL_BASE + layer),
                    opening, 0, door->door.orientation != 0);
        }
        rendered_door_slabs[get_slab_number(subtile_slab(x), subtile_slab(y))] = true;
        rendered_doors = true;
    }
}

// Dungeon Keeper 2 Casino pieces, in the order tools/export_dk2_casino.py writes them.
enum CasinoPiece {
    CasinoFloorEdge, CasinoFloorOutsideCorner, CasinoFloorInsideCorner, CasinoFloorQuarter, CasinoFloorInterior,
    CasinoWallA, CasinoWallB, CasinoRoulette, CasinoBarTable, CasinoBarrel, CasinoAlcoveBarrels,
    CasinoPayoutHouseEdge, CasinoPayoutGenerous, CasinoPieceCount,
};
enum { CasinoPartLimit = 64 };
static struct PropMeshPart casino_parts[CasinoPartLimit];
static unsigned char casino_part_piece[CasinoPartLimit], casino_part_layer[CasinoPartLimit];
static unsigned int casino_part_count;
// One DK2 tile is one slab. The original furniture is scaled to the Keeper Nexus creatures.
#define CASINO_SLAB (STL_PER_SLB * COORD_PER_STL)
#define CASINO_PROP_SCALE 0.8f
#define CASINO_PAYOUT_SCALE 0.75f

static TbBool load_casino_surfaces(void)
{
    static TbBool loaded, valid;
    static unsigned char data[96 * 1024];
    if (!loaded)
    {
        loaded = true;
        const unsigned char *owners;
        valid = load_counted_prop_parts("nexus-casino.dat", "KNWCASN2", data, sizeof(data),
            casino_parts, CasinoPartLimit, &casino_part_count, 2, &owners);
        unsigned int pieces_found = 0;
        for (unsigned int i = 0; valid && i < casino_part_count; ++i)
        {
            casino_part_piece[i] = owners[2 * i];
            casino_part_layer[i] = owners[2 * i + 1];
            valid = casino_part_piece[i] < CasinoPieceCount
                && casino_part_layer[i] <= WallTextureCasinoLast - WallTextureCasino;
            pieces_found |= 1u << casino_part_piece[i];
        }
        valid = valid && pieces_found == (1u << CasinoPieceCount) - 1;
        if (valid)
            SYNCLOG("Loaded the Dungeon Keeper 2 Casino kit: %u parts", casino_part_count);
    }
    return valid;
}

static void queue_casino_piece(enum CasinoPiece piece, int x, int y, int z, unsigned int rotation,
    float width_scale, float height_scale)
{
    for (unsigned int i = 0; i < casino_part_count; ++i)
        if (casino_part_piece[i] == piece)
            queue_scaled_room_prop(&casino_parts[i], WallTextureCasino + casino_part_layer[i], x, y, z,
                rotation & 3u, width_scale, width_scale, height_scale);
}

static TbBool casino_slab_in_room(MapSlabCoord sx, MapSlabCoord sy, RoomIndex room)
{
    const struct SlabMap *slab = get_slabmap_block(sx, sy);
    return !slabmap_block_invalid(slab) && slab->kind == SlbT_CASINO && slab->room_index == room;
}

/** Rotation of a corner piece authored for the north-east quarter. */
static unsigned int casino_corner_rotation(int qx, int qy)
{
    if (qy < 0)
        return qx > 0 ? 0 : 3;
    return qx > 0 ? 1 : 2;
}

static void queue_casino_tile(int x, int y, int floor)
{
    if (x % STL_PER_SLB != 1 || y % STL_PER_SLB != 1)
        return;
    const MapSlabCoord sx = subtile_slab(x), sy = subtile_slab(y);
    const RoomIndex room = get_slabmap_block(sx, sy)->room_index;
    const int wx = subtile_coord_center(x), wy = subtile_coord_center(y);
    const int z = floor * COORD_PER_STL;
    const uint32_t key = terrain_variant_key(x, y, 91);
    // Each slab is four DK2 quarter tiles chosen from the room's shape, or one whole
    // interior tile where the room surrounds it.
    TbBool surrounded = true;
    for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
            surrounded = surrounded && casino_slab_in_room(sx + dx, sy + dy, room);
    if (surrounded)
        queue_casino_piece(CasinoFloorInterior, wx, wy, z + 2, key, 1.f, 1.f);
    else
    {
        for (int q = 0; q < 4; ++q)
        {
            const int qx = (q & 1) ? 1 : -1, qy = (q & 2) ? 1 : -1;
            const TbBool across = casino_slab_in_room(sx + qx, sy, room);
            const TbBool along = casino_slab_in_room(sx, sy + qy, room);
            const TbBool diagonal = casino_slab_in_room(sx + qx, sy + qy, room);
            enum CasinoPiece piece = CasinoFloorQuarter;
            unsigned int rotation = (key >> (2 * q)) & 3u;
            if (!across && !along)
                piece = CasinoFloorOutsideCorner, rotation = casino_corner_rotation(qx, qy);
            else if (across && along && !diagonal)
                piece = CasinoFloorInsideCorner, rotation = casino_corner_rotation(qx, qy);
            else if (!along)
                piece = CasinoFloorEdge, rotation = qy < 0 ? 0 : 2;
            else if (!across)
                piece = CasinoFloorEdge, rotation = qx > 0 ? 1 : 3;
            queue_casino_piece(piece, wx + qx * CASINO_SLAB / 4, wy + qy * CASINO_SLAB / 4, z + 2, rotation, 1.f, 1.f);
        }
    }

    // Alcove walls line every wall the room touches, at the height the wall is drawn.
    unsigned char walls = 0;
    for (int side = 0; side < WallFaceCount; ++side)
    {
        const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
        if (casino_slab_in_room(sx + dx, sy + dy, room))
            continue;
        const int top = visible_wall_height(x + 2 * dx, y + 2 * dy);
        if (top <= floor)
            continue;
        walls |= 1u << side;
        const float height = (float)((top - floor) * COORD_PER_STL) / CASINO_SLAB;
        const TbBool alcove_b = ((sx + sy) & 1) != 0;
        const int px = wx + dx * CASINO_SLAB / 2, py = wy + dy * CASINO_SLAB / 2;
        queue_casino_piece(alcove_b ? CasinoWallB : CasinoWallA, px, py, z, room_wall_prop_rotation[side], 1.f, height);
        if (alcove_b && (key % 3) == 0 && height > 0.6f)
            queue_casino_piece(CasinoAlcoveBarrels, px - dx * 40, py - dy * 40, z, room_wall_prop_rotation[side],
                CASINO_PROP_SCALE, CASINO_PROP_SCALE);
    }

    // Gaming tables in the middle, drinks and barrels around the edges.
    if (room_centrepiece_slab(sx, sy))
        queue_casino_piece(CasinoRoulette, wx, wy, z + 2, (key >> 8) & 1u, CASINO_PROP_SCALE, CASINO_PROP_SCALE);
    else if (walls == 0 && (key >> 10) % 3 == 0)
    {
        const int ox = (int)((key >> 12) & 63u) - 32, oy = (int)((key >> 18) & 63u) - 32;
        queue_casino_piece(CasinoBarTable, wx + ox, wy + oy, z + 2, key >> 24, CASINO_PROP_SCALE, CASINO_PROP_SCALE);
    }
    else if (walls != 0 && (key >> 10) % 4 == 1)
    {
        for (int i = 0; i < WallFaceCount; ++i)
        {
            const int side = (key + i) % WallFaceCount;
            if ((walls & (1u << side)) == 0)
                continue;
            const int dx = wall_neighbor[side][0], dy = wall_neighbor[side][1];
            // Stand the barrel off-centre so it does not hide the alcove.
            const int along = ((key >> 16) & 1u) ? 1 : -1;
            queue_casino_piece(CasinoBarrel, wx + dx * 260 + dy * along * 220, wy + dy * 260 - dx * along * 220,
                z + 2, key >> 20, CASINO_PROP_SCALE, CASINO_PROP_SCALE);
            break;
        }
    }
}

static void queue_casino_signs(const struct Camera *camera)
{
    casino_sign_count = 0;
    if (pixel_size <= 0 || (camera->view_mode != PVM_IsoWibbleView && camera->view_mode != PVM_IsoStraightView))
        return;
    const struct Dungeon *dungeon = get_my_dungeon();
    if (dungeon_invalid(dungeon))
        return;
    const int fallback_size = casino_sign_size() * pixel_size;
    for (RoomIndex id = dungeon->room_list_start[RoK_CASINO]; id != 0 && casino_sign_count < ROOMS_COUNT;)
    {
        const struct Room *room = room_get(id);
        if (!room_exists(room))
            break;
        id = room->next_of_owner;
        struct Coord3d anchor;
        if (!casino_payout_anchor(room, &anchor) || !map_block_revealed(get_map_block_at(anchor.x.stl.num, anchor.y.stl.num), dungeon->owner))
            continue;
        if (casino_model)
        {
            // The brass payout chest stands at the open edge, one subtile along
            // from the opening, facing into the room. Its coin drawer stands
            // open, heaped with gold, while the house is generous, and shut and
            // padlocked while it keeps an edge.
            const int cx = subtile_coord_center(slab_subtile_center(subtile_slab(anchor.x.stl.num)));
            const int cy = subtile_coord_center(slab_subtile_center(subtile_slab(anchor.y.stl.num)));
            const int dx = (anchor.x.val > cx) - (anchor.x.val < cx), dy = (anchor.y.val > cy) - (anchor.y.val < cy);
            int side = WallFaceBack;
            for (int i = 0; i < WallFaceCount; ++i)
                if (wall_neighbor[i][0] == dx && wall_neighbor[i][1] == dy)
                    side = i;
            const int px = anchor.x.val - dy * COORD_PER_STL, py = anchor.y.val + dx * COORD_PER_STL;
            queue_casino_kit_prop(room->casino_house_edge ? CasinoKitChestShut : CasinoKitChestOpen, px, py,
                anchor.z.val, room_wall_prop_rotation[side], mesh_team_colour(room->owner));
            // Clicking the chest toggles the payout, as with the original adjuster.
            const struct EngineCoord centre = project_mesh_point(px, py, anchor.z.val + 128);
            const struct EngineCoord end = project_mesh_point(px + abs(dy) * 96, py + abs(dx) * 96, anchor.z.val + 128);
            const int size = max(16 * pixel_size, 2 * (abs(end.view_width - centre.view_width) + abs(end.view_height - centre.view_height)));
            casino_signs[casino_sign_count++] = (struct CasinoSign){
                local_state.engine_window_x + centre.view_width, local_state.engine_window_y + centre.view_height,
                size, room->index};
            continue;
        }
        if (render_casino)
        {
            // The DK2 payout adjuster stands at the open edge facing into the room. Its
            // pointer shows the setting: towards the money for the house, the smile for creatures.
            const int cx = subtile_coord_center(slab_subtile_center(subtile_slab(anchor.x.stl.num)));
            const int cy = subtile_coord_center(slab_subtile_center(subtile_slab(anchor.y.stl.num)));
            const int dx = (anchor.x.val > cx) - (anchor.x.val < cx), dy = (anchor.y.val > cy) - (anchor.y.val < cy);
            int side = WallFaceBack;
            for (int i = 0; i < WallFaceCount; ++i)
                if (wall_neighbor[i][0] == dx && wall_neighbor[i][1] == dy)
                    side = i;
            queue_casino_piece(room->casino_house_edge ? CasinoPayoutHouseEdge : CasinoPayoutGenerous,
                anchor.x.val, anchor.y.val, anchor.z.val, room_wall_prop_rotation[side],
                CASINO_PAYOUT_SCALE, CASINO_PAYOUT_SCALE);
            // Clicking the sign board toggles the payout, as with the original adjuster.
            const int board = lroundf(0.97f * CASINO_SLAB * CASINO_PAYOUT_SCALE);
            const int half = lroundf(0.6f * CASINO_SLAB * CASINO_PAYOUT_SCALE);
            const struct EngineCoord centre = project_mesh_point(anchor.x.val, anchor.y.val, anchor.z.val + board);
            const struct EngineCoord end = project_mesh_point(anchor.x.val + abs(dy) * half, anchor.y.val + abs(dx) * half,
                anchor.z.val + board);
            const int size = max(16 * pixel_size, 2 * (abs(end.view_width - centre.view_width) + abs(end.view_height - centre.view_height)));
            casino_signs[casino_sign_count++] = (struct CasinoSign){
                local_state.engine_window_x + centre.view_width, local_state.engine_window_y + centre.view_height,
                size, room->index};
            continue;
        }
        const struct EngineCoord point = project_mesh_point(anchor.x.val, anchor.y.val, anchor.z.val + 245);
        const int x = point.view_width, y = point.view_height;
        if (x < 0 || x >= local_state.engine_window_width || y < 0 || y >= local_state.engine_window_height
            || poly_pool_end - getpoly < (ptrdiff_t)sizeof(struct BucketKindRoomFlag))
            continue;
        add_room_flag_top_to_polypool(point.view_width, point.view_height, room->index, 1);
        casino_signs[casino_sign_count++] = (struct CasinoSign){
            local_state.engine_window_x + x, local_state.engine_window_y + y, fallback_size, room->index};
    }
}

static void queue_room_meshes(void)
{
    render_casino = WorldViewRenderer_HasTerrainMaterial(WallTextureCasinoLast) && load_casino_surfaces();
    render_gold_deposits = load_gold_deposits() && WorldViewRenderer_HasTerrainMaterial(WallTextureGoldDeposit);
    render_obsidian = WorldViewRenderer_HasTerrainMaterial(WallTextureObsidianCap) && load_obsidian();
    render_lava = WorldViewRenderer_HasTerrainMaterial(WallTextureLava);
    render_blood = render_ground_surfaces && WorldViewRenderer_HasTerrainMaterial(WallTextureBlood);
    render_toxic = render_lava && WorldViewRenderer_HasTerrainMaterial(WallTextureToxic);
    render_wfto_terrain = WorldViewRenderer_HasTerrainMaterial(WallTextureBrimstoneTop);
    render_treasury = WorldViewRenderer_HasTerrainMaterial(WallTextureTreasuryGoldLarge) && load_treasury();
    render_lair_and_pen = WorldViewRenderer_HasTerrainMaterial(WallTexturePenProps) && load_lair_and_pen();
    lair_decor = render_lair_and_pen ? get_lair_decor_mesh() : NULL;
    roost_model = render_lair_and_pen ? get_roost_mesh() : NULL;
    nexus_hatchery = roost_model != NULL;
    render_work_rooms = WorldViewRenderer_HasTerrainMaterial(WallTextureFoundryFire) && load_work_rooms();
    render_extra_rooms = WorldViewRenderer_HasTerrainMaterial(WallTextureAlchemyCauldron) && load_extra_rooms();
    nexus_bridges = WorldViewRenderer_HasTerrainMaterial(WallTextureBridgeStoneMesh) && load_nexus_bridges();
    render_bridge_meshes = WorldViewRenderer_HasTerrainMaterial(WallTextureBridgeStoneMesh) && (nexus_bridges || load_bridge_kits());
    render_nexus_rooms = WorldViewRenderer_HasTerrainMaterial(WallTextureCauldronRepeat) && load_nexus_rooms();
    render_nexus_room_surfaces = render_nexus_rooms && WorldViewRenderer_HasTerrainMaterial(WallTextureTavernOven)
        && load_nexus_room_surfaces();
    if (render_bridge_meshes)
        memset(bridge_draw_state, 0, sizeof(bridge_draw_state));
    if (render_nexus_room_surfaces || nexus_treasury)
        memset(room_surface_draw_state, 0, sizeof(room_surface_draw_state));
    graveyard_model = WorldViewRenderer_HasTerrainMaterial(WallTextureCryptBones) ? get_graveyard_mesh() : NULL;
    barracks_model = WorldViewRenderer_HasTerrainMaterial(WallTextureGarrisonDecor) ? get_barracks_mesh() : NULL;
    guardpost_model = barracks_model && WorldViewRenderer_HasTerrainMaterial(WallTextureBridgeStoneMesh) ? get_guardpost_mesh() : NULL;
    alchemy_model = guardpost_model && WorldViewRenderer_HasTerrainMaterial(WallTextureAlchemyClutter) ? get_alchemy_mesh() : NULL;
    arena_model = alchemy_model && WorldViewRenderer_HasTerrainMaterial(WallTextureArenaConnector)
        && WorldViewRenderer_HasTerrainMaterial(WallTextureArenaFloor) ? get_arena_mesh() : NULL;
    den_model = arena_model && WorldViewRenderer_HasTerrainMaterial(WallTextureBeastDenGate)
        && WorldViewRenderer_HasTerrainMaterial(WallTextureBeastDenFloor) ? get_den_mesh() : NULL;
    spirit_model = den_model && WorldViewRenderer_HasTerrainMaterial(WallTextureSpiritChamberConnector)
        && WorldViewRenderer_HasTerrainMaterial(WallTextureSpiritChamberFloor) ? get_spirit_mesh() : NULL;
    tavern_model = spirit_model && WorldViewRenderer_HasTerrainMaterial(WallTextureTavernConnector)
        && WorldViewRenderer_HasTerrainMaterial(WallTextureTavernFloor) ? get_tavern_mesh() : NULL;
    casino_model = tavern_model && WorldViewRenderer_HasTerrainMaterial(WallTextureCasino)
        && WorldViewRenderer_HasTerrainMaterial(WallTextureCasino + 1) ? get_casino_kit_mesh() : NULL;
    // The Nexus Casino kit replaces the Dungeon Keeper 2 pieces.
    if (casino_model)
        render_casino = false;
    temple_model = WorldViewRenderer_HasTerrainMaterial(WallTextureSanctuaryProps) ? get_temple_mesh() : NULL;
    scavenger_model = WorldViewRenderer_HasTerrainMaterial(WallTextureBarracksRack) ? get_scavenger_mesh() : NULL;
    workshop_model = WorldViewRenderer_HasTerrainMaterial(WallTextureFoundryAnvil) ? get_workshop_mesh() : NULL;
    chamber_model = WorldViewRenderer_HasTerrainMaterial(WallTextureTortureConnector) ? get_chamber_mesh() : NULL;
    prison_model = WorldViewRenderer_HasTerrainMaterial(WallTexturePrisonProps) ? get_prison_mesh() : NULL;
    training_model = WorldViewRenderer_HasTerrainMaterial(WallTextureBarracksDummy) ? get_training_mesh() : NULL;
    library_model = WorldViewRenderer_HasTerrainMaterial(WallTextureArchivesShelf) ? get_library_mesh() : NULL;
    if (render_work_rooms && !library_model)
    {
        const int layer = WorldViewRenderer_ModelMaterialLayer("archives-study.png");
        archives_decor = get_archives_decor_mesh();
        if (layer > 0 && WALL_TEXTURE_MODEL_BASE + layer <= UINT16_MAX && archives_decor != NULL)
        {
            archives_decor_layer = layer;
        }
    }
    queue_dungeon_hearts();
    queue_gateways();
    queue_door_meshes();
}

static void draw_embedded_surface(const struct PropMeshPart *part, struct EngineCoord *const corners[4],
    enum WallFaceDirection side, enum WallTextureLayer material)
{
    const TbBool top = side == WallFaceCount;
    // Leave enough room for the underlying dirt, even when the view is busy.
    if (part->faces == 0 || poly_pool_end - getpoly < part->faces * prop_triangle_budget()
        + (WallMeshTriangleCount + 2) * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return;
    float dx, dy, dz;
    if (top)
        wall_projection(WallFaceBack, 0, 1, &dx, &dy, &dz);
    else
        wall_projection(side, 1, 0, &dx, &dy, &dz);
    for (unsigned int i = 0; i < part->vertices; ++i)
    {
        const unsigned char *v = part->vertex_data + i * MeshVertexBytes;
        const float u = (int16_t)mesh_word(v) / (float)COORD_PER_STL;
        const float w = (int16_t)mesh_word(v + 2) / (float)COORD_PER_STL;
        const int depth = (int16_t)mesh_word(v + 4);
        if (lens_mode != 0)
        {
            const struct EngineCoord *quad[] = {corners[0], corners[1], corners[2], corners[3]};
            projected_props[i] = perspective_surface_point(quad, u, w,
                top ? 0 : depth * wall_neighbor[side][0], top ? depth : 0, top ? 0 : -depth * wall_neighbor[side][1]);
            continue;
        }
        const float weights[4] = {(1-u)*(1-w), u*(1-w), u*w, (1-u)*w};
        float px = depth * dx, py = depth * dy, pz = depth * dz;
        for (int j = 0; j < 4; ++j)
        {
            px += weights[j] * corners[j]->view_width;
            py += weights[j] * corners[j]->view_height;
            pz += weights[j] * corners[j]->z;
        }
        projected_props[i] = (struct EngineCoord){.view_width = lroundf(px), .view_height = lroundf(py), .z = lroundf(pz)};
    }
    const int light = (corners[0]->shade_intensity + corners[1]->shade_intensity
        + corners[2]->shade_intensity + corners[3]->shade_intensity) / 4;
    const int shade = material == WallTextureGoldDeposit ? clamp(light + 1250, 5100, 10500)
        : clamp(light + 300, 2800, 9500);
    queue_prop_faces(part, projected_props, material, shade, -6, 0);
}

static void draw_gold_deposit(struct EngineCoord *const corners[4], int x, int y, int band, enum WallFaceDirection side)
{
    const TbBool top = side == WallFaceCount;
    const int column = x % STL_PER_SLB, row = y % STL_PER_SLB;
    unsigned int index;
    if (top)
    {
        const unsigned int variant = terrain_variant_key(x, y, WallFaceCount + 7) % GoldTopVariants;
        index = GoldWallPartCount + (variant * STL_PER_SLB + row) * STL_PER_SLB + column;
    }
    else
    {
        const int borders[WallFaceCount] = {row, STL_PER_SLB - 1 - row, column, STL_PER_SLB - 1 - column};
        if (borders[side] != 0)
            return;
        const unsigned int variant = terrain_variant_key(x, y, side + WallFaceCount + 2) % GoldWallVariants;
        index = (variant * WallMeshBands + band) * STL_PER_SLB + wall_face_segment(side, x, y);
    }

    draw_embedded_surface(&gold_model[index], corners, side, WallTextureGoldDeposit);
}

static void draw_obsidian_cap(struct EngineCoord *const corners[4], int x, int y)
{
    const int index = ObsidianWallSections + (y % STL_PER_SLB) * STL_PER_SLB + x % STL_PER_SLB;
    draw_embedded_surface(&obsidian_parts[index], corners, WallFaceCount, WallTextureObsidianCap);
}

// The same parallel projection and frame as the cage, including camera zoom.
// Each anchor holds viewport X/Y and bucket depth. The three W components
// hold scale, radial falloff size (zero for wall lamps) and light intensity.
static void project_fixture_light(int x, int y, int z, int dx, int dy, float radius, float intensity)
{
    if (lens_mode != 0 || corridor_lights.count >= CORRIDOR_LIGHT_LIMIT)
        return;
    const int gx = x + dx * (int)wall_torch.flame_forward;
    const int gy = y + dy * (int)wall_torch.flame_forward;
    const struct EngineCoord anchors[] = {
        project_mesh_point(gx, gy, z),
        project_mesh_point(x, y, z),
        project_mesh_point(gx, gy, COORD_PER_STL),
    };
    const struct EngineCoord east = project_mesh_point(gx + COORD_PER_STL, gy, z);
    const struct EngineCoord south = project_mesh_point(gx, gy + COORD_PER_STL, z);
    const float scale = hypotf(east.view_width - anchors[0].view_width, south.view_width - anchors[0].view_width);
    if (scale < 1 || anchors[0].view_width < -scale * 3 || anchors[0].view_width > vec_window_width + scale * 3
        || anchors[0].view_height < -scale * 5 || anchors[0].view_height > vec_window_height + scale * 3)
        return;
    float *dest = corridor_lights.anchors + 12 * corridor_lights.count++;
    for (int i = 0; i < 3; ++i)
    {
        *dest++ = anchors[i].view_width;
        *dest++ = anchors[i].view_height;
        *dest++ = anchors[i].z;
        *dest++ = i == 0 ? scale : (i == 1 ? radius : intensity);
    }
}

static void draw_wall_torch(const struct Coord3d *pos, struct BucketKindJontySprite *sprite)
{
    if (sprite == NULL || !load_wall_torch())
        return;
    // A watch wall or lab wall panel covers the wall. Its lit arrow slit or
    // glowing reservoir replaces the torch. The torch's light object is kept.
    const SlabKind torch_slab = get_slabmap_for_subtile(coord_subtile(pos->x.val), coord_subtile(pos->y.val))->kind;
    if ((guardpost_model && torch_slab == SlbT_GUARDPOST) || (alchemy_model && torch_slab == SlbT_ALCHEMY_AREA)
        || (arena_model && torch_slab == SlbT_ARENA) || (den_model && torch_slab == SlbT_BEAST_DEN)
        || (spirit_model && torch_slab == SlbT_SPIRIT_CHAMBER) || (tavern_model && torch_slab == SlbT_TAVERN)
        || (casino_model && torch_slab == SlbT_CASINO))
    {
        sprite->replacement_mesh = true;
        return;
    }
    // Suppress the fire even if clipping or the polygon budget hides the lamp.
    if (corridor_floor_atlas)
        sprite->replacement_mesh = true;
    if (poly_pool_end - getpoly < wall_torch.faces * prop_triangle_budget())
        return;
    const int x = coord_subtile(pos->x.val), y = coord_subtile(pos->y.val);
    const int dx = pos->x.val - subtile_coord(x, 0), dy = pos->y.val - subtile_coord(y, 0);
    const int distance[4] = {dy, COORD_PER_STL - dy, dx, COORD_PER_STL - dx};
    static const signed char direction[4][2] = {{0,-1}, {0,1}, {-1,0}, {1,0}};
    int mount = -1, nearest = COORD_PER_STL / 2 + 1, wall_height = 0;
    for (int side = 0; side < 4; ++side)
    {
        if (distance[side] >= nearest)
            continue;
        const int nx = x + direction[side][0], ny = y + direction[side][1];
        const int height = visible_wall_height(nx, ny) * COORD_PER_STL;
        if (height < 2 * COORD_PER_STL)
            continue;
        nearest = distance[side];
        wall_height = height;
        mount = side;
    }
    if (mount < 0)
        return;

    const int outward_x = -direction[mount][0], outward_y = -direction[mount][1];
    // Bring the bracket up to the wall and account for the projecting stone
    // relief. Lower the assembly to the visible face in cutaway mode.
    const int wx = x + direction[mount][0], wy = y + direction[mount][1];
    const TbBool authored = render_authored_walls
        && (wall_texture_layer(wx, wy, true) == WallTextureStandardSide || room_kit_wall_face(wx, wy, mount ^ 1) != NULL);
    const int standoff = authored ? 46 : 24;
    const int base_x = pos->x.val - outward_x * (nearest - standoff);
    const int base_y = pos->y.val - outward_y * (nearest - standoff);
    const int cup_z = min(pos->z.val + wall_torch.height, wall_height - 44);
    struct EngineCoord projected[WallTorchMaxVertices];
    for (unsigned int i = 0; i < wall_torch.vertices; ++i)
    {
        const struct WallTorchVertex *v = &wall_torch.vertex[i];
        projected[i] = project_mesh_point(
            base_x + outward_x * v->forward + outward_y * v->sideways,
            base_y + outward_y * v->forward - outward_x * v->sideways,
            cup_z + v->up);
    }
    if (corridor_floor_atlas)
    {
        // The centre of the glass sits half a subtile below the hook.
        project_fixture_light(base_x, base_y, cup_z - COORD_PER_STL / 2, outward_x, outward_y, 0.f, 1.f);
        // Keep per-vertex depth when the camera moves past a pier.
        queue_prop_faces(&corridor_lamp, projected, WallTextureWallTorch, 8192, -16, 0);
        return;
    }
    static const struct WallTextureRegion material = {.layer = WallTextureWallTorch};
    for (unsigned int i = 0; i < wall_torch.faces; ++i)
    {
        const struct WallTorchFace *face = &wall_torch.face[i];
        const struct EngineCoord *a = &projected[face->index[0]], *b = &projected[face->index[1]], *c = &projected[face->index[2]];
        if (lens_mode == 0 && ((a->clip_flags & b->clip_flags & c->clip_flags & 0x78) != 0 || !wall_mesh_front_facing(a, c, b)))
            continue;
        struct PolyPoint points[3];
        long depth = 0;
        for (int corner = 0; corner < 3; ++corner)
        {
            const int index = face->index[corner];
            const struct WallTorchVertex *v = &wall_torch.vertex[index];
            const struct EngineCoord *p = &projected[index];
            points[corner] = (struct PolyPoint){
                .X = p->view_width, .Y = p->view_height,
                .U = v->u * 32, .V = v->v * 32,
                .S = lens_mode != 0 ? perspective_mesh_shade(p, (face->shade * 8192) / 255)
                    : ((face->shade * 8192) / 255) << 8,
            };
            depth += p->z;
        }
        if (lens_mode != 0)
        {
            const struct EngineCoord *triangle[] = {a, c, b};
            const struct PolyPoint uv[] = {points[0], points[2], points[1]};
            queue_perspective_mesh_triangle(triangle, uv, material, depth / 3 - 16, 0);
        }
        else
            queue_wall_triangle(points[0], points[2], points[1], depth / 3 - 16, material, 0);
    }
    struct EngineCoord flame = project_mesh_point(base_x + outward_x * (int)wall_torch.flame_forward,
        base_y + outward_y * (int)wall_torch.flame_forward, cup_z + 4);
    sprite->wall_torch_mesh = true;
    sprite->flame_x = flame.view_width;
    sprite->flame_y = flame.view_height;
    sprite->flame_bucket_idx = clamp((flame.z - 48) / 16, 1, BUCKETS_COUNT - 1);
}

/** Display-only heading for a creature model, in angle units (0..DEGREES_360).
 *  The game turns creatures in steps of up to 35 degrees per tick. Drawing that raw angle makes a model
 *  snap between headings, so this eases toward the game heading every frame and, while the creature walks
 *  forward, toward the direction it is actually travelling. Nothing here feeds back into the simulation. */
/** Smoothed heading for a creature model. A non-negative fixed_yaw holds it there (lying in bed),
 *  and turning eases on from that heading afterwards. */
static float creature_model_yaw(const struct Thing *thing, float fixed_yaw)
{
    static float yaw[THINGS_COUNT];
    static int64_t stamp[THINGS_COUNT];
    static int32_t born[THINGS_COUNT];
    const ThingIndex idx = thing->index;
    if (fixed_yaw >= 0.f)
    {
        if (idx > 0 && idx < THINGS_COUNT)
        {
            yaw[idx] = fixed_yaw;
            stamp[idx] = get_time_tick_ns();
            born[idx] = thing->creation_turn;
        }
        return fixed_yaw;
    }
    float target = thing->move_angle_xy;
    const MapCoordDelta dx = thing->mappos.x.val - thing->previous_mappos.x.val;
    const MapCoordDelta dy = thing->mappos.y.val - thing->previous_mappos.y.val;
    if (thing->class_id == TCls_Creature && dx * dx + dy * dy >= 6 * 6)
    {
        // Follow the path when moving roughly forward; pushes, slaps and backing up keep the game heading.
        const long travel = LbArcTanAngle(dx, dy) & ANGLE_MASK;
        if (get_angle_difference(travel, thing->move_angle_xy) < DEGREES_90)
            target = travel;
    }
    const int64_t now = get_time_tick_ns();
    if (idx <= 0 || idx >= THINGS_COUNT)
        return target;
    if (stamp[idx] == 0 || born[idx] != thing->creation_turn || now - stamp[idx] > 500000000)
    {
        // First sight, a reused slot, or off screen for a while: start at the game heading.
        yaw[idx] = target;
        stamp[idx] = now;
        born[idx] = thing->creation_turn;
        return target;
    }
    const float dt = clamp((now - stamp[idx]) / 1e9f, 0.f, 0.1f);
    stamp[idx] = now;
    float diff = fmodf(target - yaw[idx] + DEGREES_180 * 3.f, (float)DEGREES_360) - DEGREES_180;
    // Ease out with a ~70 ms time constant, capped at 600 degrees per second.
    float step = diff * (1.f - expf(-dt * 14.f));
    const float cap = DEGREES_360 * (600.f / 360.f) * dt;
    step = clamp(step, -cap, cap);
    yaw[idx] = fmodf(yaw[idx] + step + DEGREES_360, (float)DEGREES_360);
    return yaw[idx];
}

// Projected size handles zoom in keeper view and distance in possession.
// The last available level is still eligible after the close-up budget is spent.
static const struct CreatureMesh *creature_detail(const struct CreatureMesh *base,
    float pixels, unsigned int *quality)
{
    unsigned int level = pixels >= 240.f ? 0 : pixels >= 80.f ? 1 : 2;
    if (base->lod_count == 1 && base->faces <= 12000 && pixels >= 80.f)
        level = 0;
    const ptrdiff_t available = poly_pool_end - getpoly - 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard);
    for (level = min(level, base->lod_count); level <= base->lod_count; ++level)
    {
        const struct CreatureMesh *mesh = level == 0 ? base : &base->lods[level - 1];
        if (level < base->lod_count && detailed_creature_faces + mesh->faces > 200000u)
            continue;
        if ((ptrdiff_t)mesh->faces * prop_triangle_budget() <= available)
        {
            *quality = pixels < 80.f || level >= 2 ? 0 : pixels < 240.f || level == 1 ? 1 : 2;
            return mesh;
        }
    }
    return NULL;
}

static float creature_pixels(const struct CreatureMesh *mesh, int x, int y, int z)
{
    if (mesh->height == 0)
        return 0.f;
    if (lens_mode == 0)
        return mesh->height * (float)camera_zoom / (65536.f * pixel_size);
    const struct EngineCoord center = project_mesh_point(x, y, z + (int)mesh->height / 2);
    return mesh->height * (float)lens / max(32L, center.render_distance);
}

/** Draw a creature with its skinned model when it has one and the renderer has its texture.
 *  Returns false to keep the sprite. */
// Keep the engine's food lifecycle and capacity accounting intact. Only the
// visual representation changes, including when a chicken is in the hand.
static const struct CreatureMesh *food_chick_mesh(const struct Thing *thing)
{
    if (nexus_hatchery && thing_is_object(thing)
        && (object_is_growing_food(thing) || object_is_infant_food(thing) || object_is_mature_food(thing)))
        return creature_mesh_named("dk2_motherchick");
    return NULL;
}

static float chick_scale(const struct Thing *thing)
{
    switch (thing->model)
    {
    case ObjMdl_ChickenGrowing: return .22f;
    case ObjMdl_ChickenStb: return .27f;
    case ObjMdl_ChickenWob: return .32f;
    case ObjMdl_ChickenCrk: return .37f;
    default: return .44f;
    }
}

static TbBool draw_creature_model(struct Thing *thing, int x, int y, int z, struct BucketKindJontySprite *sprite,
    const struct CreatureLairSurface *surface, unsigned int bed_rotation, const struct CreatureMesh *food)
{
    if (sprite == NULL || (thing->rendering_flags & TRF_Invisible) != 0)
        return false;
    // Natural translucency (Ghost) uses the same coverage as room spirits.
    // Spell invisibility keeps the renderer's visibility-aware sprite path.
    const TbBool translucent = (thing->rendering_flags & TRF_Transpar_Flags) != 0;
    if (translucent && (thing->class_id != TCls_Creature || creature_is_invisible(thing)
        || !creature_stats_get_from_thing(thing)->transparency_flags))
        return false;
    if (!food && !translucent && is_avatar_actor(thing))
    {
        const struct Thing *bed = avatar_sleep_station(thing);
        if (bed && queue_avatar_lair_piece("avatar_rest", bed, thing->index))
        {
            sprite->replacement_mesh = true;
            return true;
        }
        const struct Thing *station = occupied_torture_station(thing);
        if (station && creature_is_being_tortured(thing) && torture_device_for(thing))
        {
            const struct ChamberLift lift = chamber_lift(station);
            const float turns = chamber_model ? lift.cycle_turns : avatar_station_turns(thing);
            if ((!chamber_model || lift.device) && queue_device_model(room_actor_model("avatar_braced"),
                x, y, z, station->move_angle_xy, thing->index, turns))
            {
                sprite->replacement_mesh = true;
                return true;
            }
        }
    }
    const struct CreatureMesh *mesh = food ? food : creature_mesh_for_model(thing->model);
    if (mesh == NULL)
        return false;
    const int layer = WorldViewRenderer_ModelMaterialLayer(mesh->texture);
    if (layer <= 0 || WALL_TEXTURE_MODEL_BASE + layer > UINT16_MAX)
        return false;
    const struct CreatureMesh *base = mesh;
    unsigned int quality;
    mesh = creature_detail(base, creature_pixels(base, x, y, z), &quality);
    if (mesh == NULL)
        return false;
    float progress;
    int clip;
    if (food)
    {
        const TbBool walking = thing->mappos.x.val != thing->previous_mappos.x.val
            || thing->mappos.y.val != thing->previous_mappos.y.val;
        clip = creature_mesh_find_clip(mesh, walking ? "Walk" : "Idle");
        if (clip < 0)
            return false;
        progress = creature_mesh_time_progress(mesh, clip, thing->index);
    }
    else
        clip = creature_mesh_clip_for_thing(mesh, thing, &progress);
    if (clip < 0)
        return false;
    const struct Thing *station = NULL;
    if (!food && surface == NULL && thing->class_id == TCls_Creature
        && creature_is_being_tortured_including_kinky(thing) && torture_device_for(thing) != NULL)
    {
        station = occupied_torture_station(thing);
        clip = torture_transition_clip(mesh, station, clip);
        if (station && chamber_model && strcasecmp(mesh->clip[clip].name, "TortureDevice") == 0)
        {
            const int mounting = creature_mesh_find_clip(mesh, "TortureLift");
            if (mounting >= 0)
            {
                const struct ChamberLift lift = chamber_lift(station);
                if (lift.seated < 1.f)
                {
                    clip = mounting;
                    progress = lift.seated;
                }
                else
                    progress = device_phase(mesh, clip, thing->index, lift.cycle_turns);
            }
        }
    }
    static float posed[CreatureMeshMaxVertices][3];
    struct EngineCoord *projected = creature_projection;
    unsigned char *faces = creature_faces;
    creature_mesh_pose(mesh, clip, progress, posed);
    float fixed_yaw = -1.f, scale = food ? chick_scale(thing) : 1.f;
    float origin[3] = {0};
    if (surface != NULL)
    {
        const struct SleepPoseShape *shape = sleep_pose_shape(base, clip);
        fixed_yaw = fmodf((bed_rotation + surface->head_turn) * DEGREES_90 - shape->head_angle + DEGREES_360,
            (float)DEGREES_360);
        memcpy(origin, shape->origin, sizeof(origin));
        scale = surface->perch ? .68f : max(.45f, sleeper_fit(shape, surface));
        if (surface->perch)
            origin[2] += 80.f; // The tapered tail hangs down in front of the perch.
    }
    if (station != NULL)
    {
        fixed_yaw = (float)(station->move_angle_xy & ANGLE_MASK);
        scale = TORTURE_DEVICE_OCCUPANT_SCALE;
    }
    // Models face north (negative map Y) at angle zero, like move_angle_xy.
    const float yaw = creature_model_yaw(thing, fixed_yaw) * (float)(2.0 * M_PI / DEGREES_360);
    const float sn = sinf(yaw) * scale, cs = cosf(yaw) * scale;
    for (unsigned int i = 0; i < mesh->vertices; ++i)
    {
        const float px = posed[i][0] - origin[0], py = posed[i][1] - origin[1];
        posed[i][0] = cs * px - sn * py;
        posed[i][1] = sn * px + cs * py;
        posed[i][2] = (posed[i][2] - origin[2]) * scale;
    }
    if (mesh->cloth != NULL && quality > 0 && surface == NULL && thing->index > 0)
        kfx_cloth_step(mesh->cloth, posed, thing->index, thing->creation_turn, get_time_tick_ns(), x, y, z, quality);
    if (base->lod_count > 0 && mesh != &base->lods[base->lod_count - 1])
        detailed_creature_faces += mesh->faces;
    for (unsigned int i = 0; i < mesh->vertices; ++i)
    {
        projected[i] = project_mesh_point(x + lroundf(posed[i][0]), y + lroundf(posed[i][1]), z + lroundf(posed[i][2]));
    }
    // Simple key light from above and in front of the default camera, two-sided.
    const float lx = 0.30f, ly = 0.42f, lz = 0.86f;
    for (unsigned int i = 0; i < mesh->faces; ++i)
    {
        const unsigned char *src = mesh->face_data + i * 6;
        unsigned char *dst = faces + i * MeshFaceBytes;
        memcpy(dst, src, 6);
        const float *a = posed[mesh_word(src)], *b = posed[mesh_word(src + 2)], *c = posed[mesh_word(src + 4)];
        const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
        const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
        const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        const float len = sqrtf(nx * nx + ny * ny + nz * nz);
        const float lambert = len > 1e-6f ? fabsf(nx * lx + ny * ly + nz * lz) / len : 1.f;
        dst[6] = (unsigned char)lroundf(255.f * (0.42f + 0.58f * lambert));
    }
    const struct PropMeshPart part = {mesh->vertices, mesh->faces, 0, mesh->vertex_data, faces, NULL};
    const int light = get_subtile_lightness(&game.lish, coord_subtile(x), coord_subtile(y));
    queue_prop_faces(&part, projected, (enum WallTextureLayer)(WALL_TEXTURE_MODEL_BASE + layer),
        clamp(light + 2400, 6000, 14000), 0, translucent ? MODEL_MATERIAL_TRANSLUCENT : 0);
    sprite->replacement_mesh = true;
    return true;
}

TbBool hand_model_drawn_this_frame(void)
{
    return hand_model_drawn;
}

TbBool hand_pickaxe_model_drawn(void)
{
    return hand_pickaxe_drawn;
}

/** Project a posed model into screen space with a fixed three-quarter view, like a cursor sprite. */
struct ScreenModelView {
    float right[3], up[3], fwd[3];
    float scale, x, y, top, left, near, far;
};

static void screen_model_basis(struct ScreenModelView *view, float vx, float vy, float vz)
{
    const float len = sqrtf(vx * vx + vy * vy + vz * vz);
    const float f[3] = {-vx / len, -vy / len, -vz / len};
    float r[3] = {f[1], -f[0], 0.f}; // f x (0,0,1)
    const float rl = sqrtf(r[0] * r[0] + r[1] * r[1]);
    r[0] /= rl; r[1] /= rl;
    const float u[3] = {r[1] * f[2] - r[2] * f[1], r[2] * f[0] - r[0] * f[2], r[0] * f[1] - r[1] * f[0]};
    memcpy(view->right, r, sizeof(r)); memcpy(view->up, u, sizeof(u)); memcpy(view->fwd, f, sizeof(f));
}

/** Map-space model vertex (x mirrored by the exporter) to view-basis coordinates. */
static void screen_model_point(const struct ScreenModelView *view, const float *p, float *s)
{
    const float b[3] = {-p[0], p[1], p[2]};
    s[0] = b[0] * view->right[0] + b[1] * view->right[1] + b[2] * view->right[2];
    s[1] = b[0] * view->up[0] + b[1] * view->up[1] + b[2] * view->up[2];
    s[2] = b[0] * view->fwd[0] + b[1] * view->fwd[1] + b[2] * view->fwd[2];
}

static void pose_screen_model(const struct CreatureMesh *mesh, int clip, float progress,
    const struct ScreenModelView *view, const struct CreatureMeshBindTransform *transform, float (*posed)[3])
{
    creature_mesh_pose_with_bind_transform(mesh, clip, progress, transform, posed);
    for (unsigned int i = 0; i < mesh->vertices; ++i)
    {
        float point[3];
        screen_model_point(view, posed[i], point);
        memcpy(posed[i], point, sizeof(point));
    }
}

static void extend_screen_model_depth(struct ScreenModelView *view, const float (*posed)[3], unsigned int vertices)
{
    for (unsigned int i = 0; i < vertices; ++i)
    {
        view->near = min(view->near, posed[i][2]);
        view->far = max(view->far, posed[i][2]);
    }
}

static void queue_screen_model(const struct CreatureMesh *mesh, const float (*posed)[3], int layer,
    const struct ScreenModelView *view, unsigned char glow)
{
    struct EngineCoord *projected = creature_projection;
    unsigned char *faces = creature_faces;
    const float span = max(view->far - view->near, 1.f);
    for (unsigned int i = 0; i < mesh->vertices; ++i)
    {
        const float *point = posed[i];
        struct EngineCoord *p = &projected[i];
        memset(p, 0, sizeof(*p));
        p->view_width = lroundf(view->x + (point[0] - view->left) * view->scale);
        p->view_height = lroundf(view->y + (view->top - point[1]) * view->scale);
        // All parts share a depth range in front of the held creature, whose nearest depth is 20.
        p->z = 4 + lroundf(15.f * (point[2] - view->near) / span);
    }
    for (unsigned int i = 0; i < mesh->faces; ++i)
    {
        const unsigned char *src = mesh->face_data + i * 6;
        unsigned char *dst = faces + i * MeshFaceBytes;
        memcpy(dst, src, 6);
        const float *a = posed[mesh_word(src)], *b = posed[mesh_word(src + 2)], *c = posed[mesh_word(src + 4)];
        const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
        const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
        const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        const float len = sqrtf(nx * nx + ny * ny + nz * nz);
        // key light from the upper left, towards the viewer
        const float lambert = len > 1e-6f ? fabsf(-0.45f * nx + 0.55f * ny - 0.70f * nz) / len : 1.f;
        dst[6] = (unsigned char)lroundf(255.f * (0.40f + 0.60f * lambert));
    }
    const struct PropMeshPart part = {mesh->vertices, mesh->faces, 0, mesh->vertex_data, faces, NULL};
    queue_prop_faces(&part, projected, (enum WallTextureLayer)(WALL_TEXTURE_MODEL_BASE + layer), 12500, 0, glow);
}

/** The Keeper's hand cursor as a model: hand gestures follow the power hand state, the pickaxe
 *  appears only over diggable rock and the ring glows while a spell is chosen. */
static TbBool draw_hand_model(void)
{
    static TbBool pick_held, stroke_active;
    static TbClockMSec stroke_started;
    const TbBool was_pick_held = pick_held;
    if (!hand_pickaxe_drawn)
        stroke_active = false;
    pick_held = false;
    hand_pickaxe_drawn = false;
    if (lens_mode != 0 || !render_wall_materials || get_user_view_type(get_displayed_user()) != PVT_DungeonTop)
        return false;
    const NetUserId user = get_displayed_user();
    const struct UserState *ustate = get_user_state_prediction(user);
    if (user_state_invalid(ustate) || is_observer_camera_active() || gameplay_cursor_is_over_gui()
        || mouse_is_over_panel_map() || local_state.display_needs_update || game.small_map_state == 2
        || (ustate->additional_flags & UsrAF_ChosenSubTileIsHigh) != 0)
        return false;
    const struct CreatureMesh *hand = creature_mesh_named("hand_oberon");
    if (hand == NULL)
        return false;
    const int hand_layer = WorldViewRenderer_ModelMaterialLayer(hand->texture);
    if (hand_layer <= 0 || WALL_TEXTURE_MODEL_BASE + hand_layer > UINT16_MAX)
        return false;
    int32_t cursor_x, cursor_y;
    if (!get_gameplay_cursor_position(&cursor_x, &cursor_y))
        return false;
    const struct PlayerStateConfigStats *state = get_player_state_stats(ustate->work_state);
    const char *clip_name = NULL;
    TbBool pickaxe = false, use_hand_clip = false;
    int hand_animation = HndA_None;
    const TbClockMSec now = LbTimerClock();
    unsigned char glow = 0;
    if (state->pointer_group == PsPg_Spell)
    {
        clip_name = "Cast";
        glow = (unsigned char)lroundf(6.f + 5.f * sinf(now * 0.006f));
    }
    else if (state->pointer_group == PsPg_CtrlDungeon)
    {
        const int cursor = ustate->secondary_cursor_state ? ustate->secondary_cursor_state : ustate->primary_cursor_state;
        if (get_hand_instance_animation(ustate->instance_num) != HndA_None || power_hand_is_hovering(user)
            || (ustate->num_things_in_hand > 0 && cursor != CSt_DoorKey))
        {
            use_hand_clip = true;
        }
        else if (cursor == CSt_PickAxe)
        {
            clip_name = "Tag";
            pickaxe = true;
        }
    }
    else if (ustate->work_state == PSt_HoldInHand || ustate->work_state == PSt_Slap)
    {
        use_hand_clip = true;
    }
    static const char *const hand_clips[] = {
        [HndA_Hold] = "Hold", [HndA_HoldGold] = "HoldGold", [HndA_Hover] = "Hover",
        [HndA_Pickup] = "Pickup", [HndA_SideHover] = "SideHover", [HndA_SideSlap] = "SideSlap", [HndA_Slap] = "Slap",
    };
    if (use_hand_clip)
    {
        hand_animation = ustate->hand_animationId;
        if (hand_animation < 0 || hand_animation > HndA_Slap || hand_clips[hand_animation] == NULL)
            hand_animation = ustate->num_things_in_hand > 0 ? HndA_Hold : HndA_Hover;
        clip_name = hand_clips[hand_animation];
    }
    if (!pickaxe)
        stroke_active = false;
    if (clip_name == NULL)
        return false;

    float stroke_progress = 0.f;
    if (pickaxe && (left_button_held || left_button_clicked))
    {
        pick_held = left_button_held;
        if (!was_pick_held)
        {
            stroke_started = now;
            stroke_active = true;
        }
    }
    const int dig_clip = pickaxe ? creature_mesh_find_clip(hand, "Dig") : -1;
    if (dig_clip >= 0 && stroke_active)
    {
        const struct CreatureMeshClip *stroke = &hand->clip[dig_clip];
        const TbClockMSec duration = max(1, (stroke->frames - 1) * 1000 / max(stroke->fps, 1));
        const TbClockMSec elapsed = now - stroke_started;
        stroke_active = elapsed < duration;
        // Complete the stroke after a quick click, even if the button is already up.
        if (stroke_active)
        {
            clip_name = "Dig";
            stroke_progress = elapsed / (float)duration;
        }
    }
    const int clip = creature_mesh_find_clip(hand, clip_name);
    if (clip < 0)
        return false;
    const struct CreatureMesh *pick = pickaxe ? creature_mesh_named("hand_pickaxe") : NULL;
    const int pick_layer = pick != NULL ? WorldViewRenderer_ModelMaterialLayer(pick->texture) : 0;
    const int pick_clip = pick != NULL ? creature_mesh_find_clip(pick, clip_name) : -1;
    const int tag_clip = pick != NULL ? creature_mesh_find_clip(pick, "Tag") : -1;
    if (pickaxe && (pick_clip < 0 || tag_clip < 0 || pick_layer <= 0 || WALL_TEXTURE_MODEL_BASE + pick_layer > UINT16_MAX))
        return false;

    const struct CreatureMesh *ring = creature_mesh_named("hand_ring");
    const int ring_layer = ring != NULL ? WorldViewRenderer_ModelMaterialLayer(ring->texture) : 0;
    const int ring_clip = ring != NULL ? creature_mesh_find_clip(ring, clip_name) : -1;
    const TbBool show_ring = ring_clip >= 0 && ring_layer > 0 && WALL_TEXTURE_MODEL_BASE + ring_layer <= UINT16_MAX;
    const unsigned int faces = hand->faces + (pickaxe ? pick->faces : 0) + (show_ring ? ring->faces : 0);
    if (poly_pool_end - getpoly < faces * prop_triangle_budget() + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return false;

    const TbBool synced = hand_animation == HndA_Pickup || hand_animation == HndA_Slap || hand_animation == HndA_SideSlap;
    float progress = clip == dig_clip ? stroke_progress : creature_mesh_time_progress(hand, clip, 0);
    const struct Thing *hand_thing = get_hand_view(user);
    if (synced && hand_thing != NULL && hand_thing->max_frames > 0)
        progress = clamp((hand_thing->anim_time / 256.f) / hand_thing->max_frames, 0.f, 1.f);

    // Preserve the view of the knuckles and turn the wrist 45 degrees clockwise on screen.
    static const struct ScreenModelView reach_view = {
        .right = {0.56991f, 0.77283f, 0.27918f},
        .up = {-0.81990f, 0.51224f, 0.25572f},
        .fwd = {-0.05463f, 0.37463f, -0.92556f},
    };
    static struct ScreenModelView carry_view;
    static TbBool measured;
    static unsigned int fingertip, grip;
    static float reach_rest[2];
    if (!measured)
    {
        static float rest[CreatureMeshMaxVertices][3];
        screen_model_basis(&carry_view, 0.35f, -1.0f, 0.75f);
        const int hover = max(creature_mesh_find_clip(hand, "Hover"), 0);
        pose_screen_model(hand, hover, 0.f, &carry_view, NULL, rest);
        float l = 1e9f, r = -1e9f, t = -1e9f;
        for (unsigned int i = 0; i < hand->vertices; ++i)
        {
            l = min(l, rest[i][0]); r = max(r, rest[i][0]);
            t = max(t, rest[i][1]);
        }
        carry_view.left = l;
        carry_view.top = t;
        carry_view.scale = 1.f / max(r - l, 1.f);
        pose_screen_model(hand, hover, 0.f, &reach_view, NULL, rest);
        for (unsigned int i = 1; i < hand->vertices; ++i)
            if (rest[i][1] - rest[i][0] > rest[fingertip][1] - rest[fingertip][0])
                fingertip = i;
        reach_rest[0] = rest[fingertip][0];
        reach_rest[1] = rest[fingertip][1];

        const int hold = max(creature_mesh_find_clip(hand, "Hold"), 0);
        pose_screen_model(hand, hold, 0.f, &carry_view, NULL, rest);
        float grip_left = 1e9f, grip_right = -1e9f, grip_bottom = 1e9f;
        for (unsigned int i = 0; i < hand->vertices; ++i)
        {
            grip_left = min(grip_left, rest[i][0]);
            grip_right = max(grip_right, rest[i][0]);
            grip_bottom = min(grip_bottom, rest[i][1]);
        }
        // Select a contact point on the curled fingers, below the palm.
        const float grip_x = grip_left + 0.25f * (grip_right - grip_left);
        const float grip_y = grip_bottom + 0.05f * (grip_right - grip_left);
        float nearest = 1e9f;
        for (unsigned int i = 0; i < hand->vertices; ++i)
        {
            const float dx = rest[i][0] - grip_x, dy = rest[i][1] - grip_y;
            const float distance = dx * dx + dy * dy;
            if (distance < nearest)
            {
                nearest = distance;
                grip = i;
            }
        }
        measured = true;
    }

    const TbBool reaching = !pickaxe && (state->pointer_group == PsPg_Spell
        || (ustate->num_things_in_hand == 0 && hand_animation != HndA_HoldGold && hand_animation != HndA_Hold));
    struct ScreenModelView placed = reaching ? reach_view : carry_view;
    if (pickaxe)
    {
        // Give the digging grip an upright shaft and a shallow view of the blade.
        placed = (struct ScreenModelView){
            .right = {0.80216f, 0.46695f, -0.37215f},
            .up = {-0.54203f, 0.83082f, -0.12576f},
            .fwd = {-0.25044f, -0.30256f, -0.91958f},
        };
    }
    const float width = scale_ui_value((pickaxe ? 56 : reaching ? 50 : 96) * global_hand_scale) / (float)pixel_size;
    const float mouse_x = (cursor_x - local_state.engine_window_x) / (float)pixel_size;
    const float mouse_y = (cursor_y - local_state.engine_window_y) / (float)pixel_size;
    placed.scale = carry_view.scale * width;
    placed.near = 1e9f;
    placed.far = -1e9f;

    static float hand_pose[CreatureMeshMaxVertices][3];
    static float ring_pose[CreatureMeshMaxVertices][3];
    static float pick_pose[CreatureMeshMaxVertices][3];
    pose_screen_model(hand, clip, progress, &placed, NULL, hand_pose);
    extend_screen_model_depth(&placed, hand_pose, hand->vertices);
    if (show_ring)
    {
        // Fit the ring around the index finger in the bind pose so it follows the animated knuckle.
        static const struct CreatureMeshBindTransform ring_fit = {
            .scale = 0.72f,
            .translation = {18.64f, -1.f, 57.04f},
        };
        pose_screen_model(ring, ring_clip, progress, &placed, &ring_fit, ring_pose);
        extend_screen_model_depth(&placed, ring_pose, ring->vertices);
    }

    if (pickaxe)
    {
        static int blade_tip = -1;
        if (blade_tip < 0)
        {
            // In the ready pose the blade tip is the leading edge, to the left of the handle.
            pose_screen_model(pick, tag_clip, 0.f, &carry_view, NULL, pick_pose);
            blade_tip = 0;
            for (unsigned int i = 1; i < pick->vertices; ++i)
                if (pick_pose[i][0] < pick_pose[blade_tip][0])
                    blade_tip = i;
        }

        pose_screen_model(pick, pick_clip, progress, &placed, NULL, pick_pose);
        extend_screen_model_depth(&placed, pick_pose, pick->vertices);
        placed.left = pick_pose[blade_tip][0];
        placed.top = pick_pose[blade_tip][1];
        placed.x = mouse_x;
        placed.y = mouse_y;
    }
    else if (reaching)
    {
        // Aim with the animated fingertip. The slap still swings around its ready position.
        placed.left = synced ? reach_rest[0] : hand_pose[fingertip][0];
        placed.top = synced ? reach_rest[1] : hand_pose[fingertip][1];
        placed.x = mouse_x;
        placed.y = mouse_y;
    }
    else if (held_model_drawn && (hand_animation == HndA_Hold || hand_animation == HndA_Pickup))
    {
        placed.left = hand_pose[grip][0];
        placed.top = hand_pose[grip][1];
        placed.x = held_anchor_x;
        placed.y = held_anchor_y + 0.035f * width;
    }
    else
    {
        placed.x = mouse_x - 0.10f * width;
        placed.y = mouse_y - 0.06f * width;
    }

    queue_screen_model(hand, hand_pose, hand_layer, &placed, 0);
    if (show_ring)
        queue_screen_model(ring, ring_pose, ring_layer, &placed, glow);
    if (pickaxe)
    {
        queue_screen_model(pick, pick_pose, pick_layer, &placed, 0);
        hand_pickaxe_drawn = true;
    }
    return true;
}

TbBool held_thing_model_drawn(void)
{
    return held_model_drawn;
}

static TbBool draw_held_wfto_prop(struct Thing *thing, enum WftoProp prop, int32_t cursor_x, int32_t cursor_y)
{
    const struct PropMeshPart *parts = get_wfto_props();
    const int layer = parts != NULL ? wfto_prop_layer(prop) : 0;
    if (layer == 0)
        return false;
    const struct PropMeshPart *part = &parts[prop];
    if (poly_pool_end - getpoly < part->faces * prop_triangle_budget()
        + 64 * (ptrdiff_t)sizeof(struct BucketKindPolygonStandard))
        return false;

    const struct PickedUpOffset *offset = thing_is_creature(thing) ? get_creature_picked_up_offset(thing)
        : get_object_picked_up_offset(thing);
    const int offset_x = prop == WftoPiglet ? 11 : offset->delta_x;
    const int offset_y = prop == WftoPiglet ? 56 : offset->delta_y;
    held_anchor_x = (cursor_x + scale_ui_value(offset_x * global_hand_scale) - local_state.engine_window_x) / (float)pixel_size;
    held_anchor_y = (cursor_y + scale_ui_value(offset_y * global_hand_scale) - local_state.engine_window_y) / (float)pixel_size;
    const float scale = scale_ui_value(80 * global_hand_scale) / (float)pixel_size / 300.f;
    const float phase = ((get_gameturn() + thing->index * 7u) % 36) / 36.f;
    const struct PropPose pose = prop_pose_at(part, phase);
    int top = INT_MIN;
    for (unsigned int i = 0; i < part->vertices; ++i)
    {
        int point[3];
        prop_pose_vertex(&pose, i, point);
        const float x = .86f * point[0] - .50f * point[1], y = .50f * point[0] + .86f * point[1];
        const int height = lroundf((.94f * point[2] + .34f * y) * scale);
        top = max(top, height);
        projected_props[i] = (struct EngineCoord){
            .view_width = lroundf(held_anchor_x - x * scale),
            .view_height = -height,
            .z = 40 + clamp(lroundf((.94f * y - .34f * point[2]) * .12f), -20, 20),
        };
    }
    // Align the top of the held prop with the grip, as for a held creature.
    for (unsigned int i = 0; i < part->vertices; ++i)
        projected_props[i].view_height += lroundf(held_anchor_y) + top;
    const unsigned char flags = prop == WftoSpirit || prop == WftoWraith ? MODEL_MATERIAL_TRANSLUCENT : 0;
    queue_prop_faces(part, projected_props, (enum WallTextureLayer)layer, 11000, 0, flags);
    return true;
}

/** Draw the thing held by the local Keeper's hand as a model below the hand cursor.
 *  The triangles go in the nearest bucket; the hand sprite is drawn over them afterwards. */
static TbBool draw_held_thing_model(void)
{
    if (lens_mode != 0 || !render_wall_materials || get_user_view_type(get_displayed_user()) != PVT_DungeonTop)
        return false;
    struct Thing *thing = get_held_thing_view(get_displayed_user());
    if (thing == NULL)
        return false;
    const struct CreatureMesh *food = food_chick_mesh(thing);
    // Held food leaves the map and is marked invisible by place_thing_in_limbo.
    if ((thing->rendering_flags & TRF_Invisible) && !(food && (thing->alloc_flags & TAlF_IsInLimbo)))
        return false;
    int32_t cursor_x, cursor_y;
    if (!get_gameplay_cursor_position(&cursor_x, &cursor_y) || local_state.display_needs_update || game.small_map_state == 2
        || is_observer_camera_active() || mouse_is_over_panel_map())
        return false;

    const enum WftoProp prop = wfto_prop_for_thing(thing);
    if (!food && (prop == WftoPiglet || prop == WftoBook || prop == WftoSpecial || prop == WftoSpirit || prop == WftoWraith)
        && draw_held_wfto_prop(thing, prop, cursor_x, cursor_y))
        return true;
    if (!food && (thing->class_id != TCls_Creature || creature_under_spell_effect(thing, CSAfF_Chicken)))
        return false;
    const struct CreatureMesh *mesh = food ? food : creature_mesh_for_model(thing->model);
    if (mesh == NULL)
        return false;
    int clip = creature_mesh_find_clip(mesh, "Grab");
    if (clip < 0)
        clip = creature_mesh_find_clip(mesh, "PowerGrab");
    const int layer = clip < 0 ? 0 : WorldViewRenderer_ModelMaterialLayer(mesh->texture);
    if (layer <= 0 || WALL_TEXTURE_MODEL_BASE + layer > UINT16_MAX)
        return false;
    unsigned int quality;
    const float pixels = mesh->height * (scale_ui_value(80 * global_hand_scale) / 300.f) / pixel_size;
    mesh = creature_detail(mesh, pixels, &quality);
    if (mesh == NULL)
        return false;
    const struct PickedUpOffset *offset = food ? NULL : get_creature_picked_up_offset(thing);
    const float anchor_x = (cursor_x + scale_ui_value((food ? 11 : offset->delta_x) * global_hand_scale) - local_state.engine_window_x) / (float)pixel_size;
    const float anchor_y = (cursor_y + scale_ui_value((food ? 56 : offset->delta_y) * global_hand_scale) - local_state.engine_window_y) / (float)pixel_size;
    static float posed[CreatureMeshMaxVertices][3];
    struct EngineCoord *projected = creature_projection;
    unsigned char *faces = creature_faces;
    // Seen from the front, slightly from above and turned a little, like the held sprites.
    const float yaw = 0.45f, tilt = 0.35f;
    const float cy = cosf(yaw), sy = sinf(yaw), ct = cosf(tilt), st = sinf(tilt);
    struct ScreenModelView view = {
        .right = {cy, sy, 0}, .up = {-sy * st, cy * st, ct}, .fwd = {-sy * ct, cy * ct, -st},
        .near = FLT_MAX, .far = -FLT_MAX,
    };
    static struct {
        const struct CreatureMesh *mesh;
        int clip;
        unsigned int vertex;
        float x, below_top;
    } grip;
    if (grip.mesh != mesh || grip.clip != clip)
    {
        // Pick a central contact in the first grab frame. Wings and antennae can
        // change the silhouette every frame, but the hand should stay on this vertex.
        pose_screen_model(mesh, clip, 0.f, &view, NULL, posed);
        float top = -FLT_MAX, bottom = FLT_MAX;
        for (unsigned int i = 0; i < mesh->vertices; ++i)
        {
            top = max(top, posed[i][1]);
            bottom = min(bottom, posed[i][1]);
        }
        const float grip_height = top - 0.07f * (top - bottom);
        float left = FLT_MAX, right = -FLT_MAX;
        for (unsigned int i = 0; i < mesh->vertices; ++i)
        {
            if (posed[i][1] >= grip_height)
            {
                left = min(left, posed[i][0]);
                right = max(right, posed[i][0]);
            }
        }
        const float center = (left + right) * 0.5f;
        float nearest = FLT_MAX;
        for (unsigned int i = 0; i < mesh->vertices; ++i)
        {
            const float dx = posed[i][0] - center, dy = posed[i][1] - top;
            const float lateral = mesh->unit * (int16_t)mesh_word(mesh->vertex_data + i * MeshVertexBytes);
            const float distance = dx * dx + dy * dy + lateral * lateral;
            if (distance < nearest)
            {
                nearest = distance;
                grip.vertex = i;
            }
        }
        grip.mesh = mesh;
        grip.clip = clip;
        grip.x = posed[grip.vertex][0];
        grip.below_top = top - posed[grip.vertex][1];
    }
    // Imp-sized (300 map units) creatures match the size of their held sprites.
    const float scale = (food ? chick_scale(thing) : 1.f) * scale_ui_value(80 * global_hand_scale) / (float)pixel_size / 300.f;
    held_anchor_x = anchor_x + grip.x * scale;
    held_anchor_y = anchor_y + grip.below_top * scale;
    pose_screen_model(mesh, clip, creature_mesh_time_progress(mesh, clip, thing->index), &view, NULL, posed);
    extend_screen_model_depth(&view, posed, mesh->vertices);
    const float span = max(view.far - view.near, 1.f);
    const float *contact = posed[grip.vertex];
    for (unsigned int i = 0; i < mesh->vertices; ++i)
    {
        struct EngineCoord *p = &projected[i];
        memset(p, 0, sizeof(*p));
        p->view_width = lroundf(held_anchor_x + (posed[i][0] - contact[0]) * scale);
        p->view_height = lroundf(held_anchor_y + (contact[1] - posed[i][1]) * scale);
        p->z = 20 + lroundf(40.f * (posed[i][2] - view.near) / span);
    }
    const float lx = -0.35f, ly = 0.55f, lz = -0.76f; // light from upper left, toward the screen
    for (unsigned int i = 0; i < mesh->faces; ++i)
    {
        const unsigned char *src = mesh->face_data + i * 6;
        unsigned char *dst = faces + i * MeshFaceBytes;
        memcpy(dst, src, 6);
        const float *a = posed[mesh_word(src)], *b = posed[mesh_word(src + 2)], *c = posed[mesh_word(src + 4)];
        const float ux = b[0] - a[0], uy = b[1] - a[1], uz = b[2] - a[2];
        const float vx = c[0] - a[0], vy = c[1] - a[1], vz = c[2] - a[2];
        const float nx = uy * vz - uz * vy, ny = uz * vx - ux * vz, nz = ux * vy - uy * vx;
        const float len = sqrtf(nx * nx + ny * ny + nz * nz);
        const float lambert = len > 1e-6f ? fabsf(nx * lx + ny * ly + nz * lz) / len : 1.f;
        dst[6] = (unsigned char)lroundf(255.f * (0.45f + 0.55f * lambert));
    }
    const struct PropMeshPart part = {mesh->vertices, mesh->faces, 0, mesh->vertex_data, faces, NULL};
    queue_prop_faces(&part, projected, (enum WallTextureLayer)(WALL_TEXTURE_MODEL_BASE + layer), 11000, 0, 0);
    return true;
}

static void do_map_who_for_thing(struct Thing *thing)
{
    int bckt_idx;
    struct EngineCoord ecor;
    struct NearestLights nearlgt;

    const struct ThingInterpolateResult interp = interpolate_thing(thing);
    int render_pos_x = interp.mappos.x.val;
    int render_pos_y = interp.mappos.z.val;
    int render_pos_z = interp.mappos.y.val;
    if (chamber_model && thing->class_id == TCls_Creature && creature_is_being_tortured_including_kinky(thing))
    {
        const struct CreatureControl *ctrl = creature_control_get_from_thing(thing);
        const struct Thing *station = thing_get(ctrl->tortured.assigned_torturer);
        if (thing_exists(station) && station->class_id == TCls_Object && station->model == ObjMdl_Torturer
            && station->torturer.belongs_to == thing->index && (station->rendering_flags & TRF_Invisible))
        {
            render_pos_x = station->mappos.x.val;
            render_pos_z = station->mappos.y.val;
            const struct ChamberLift lift = chamber_lift(station);
            render_pos_y = interp.floor_height + lift.suspension;
            // Device clips carry the deck height: settle onto the device's base, not its surface.
            if (torture_device_for(thing) != NULL && occupied_torture_station(thing) == station)
            {
                const struct CreatureMesh *actor = creature_mesh_for_model(thing->model);
                if (is_avatar_actor(thing) && lift.device)
                    render_pos_y = interp.floor_height + lift.deck + 21;
                else if (actor && creature_mesh_find_clip(actor, "TortureLift") >= 0)
                {
                    // The bow on the actor rig follows the rising deck relative to this suspension.
                    render_pos_y = interp.floor_height + lroundf((lift.device ? 291.f : lift.suspension) * (1.f - lift.seated) + 21.f * lift.seated);
                }
                else
                    render_pos_y += 21 - TORTURE_SHARED_SURFACE;
            }
        }
    }
    else if (!chamber_model && thing->class_id == TCls_Creature)
    {
        // Without the Nexus chamber the device stands on the floor at the station.
        const struct Thing *station = occupied_torture_station(thing);
        const struct CreatureMesh *device = station ? torture_device_for(thing) : NULL;
        if (device != NULL && queue_device_model(device, station->mappos.x.val, station->mappos.y.val,
            interp.floor_height, station->move_angle_xy, thing->index, is_avatar_actor(thing) ? avatar_station_turns(thing) : -1.f))
        {
            render_pos_x = station->mappos.x.val;
            render_pos_z = station->mappos.y.val;
            render_pos_y = interp.floor_height;
        }
    }
    int render_floorpos = interp.floor_height;
    // rendered_column_mask flattens native Temple, Barracks and Guard Post steps to one subtile.
    // Preserve the creature's height above the floor, including during a drop.
    const SlabKind standing_on = get_slabmap_for_subtile(coord_subtile(render_pos_x),coord_subtile(render_pos_z))->kind;
    if (thing->class_id == TCls_Creature && render_floorpos > COORD_PER_STL
        && ((temple_model && standing_on == SlbT_TEMPLE) || (barracks_model && standing_on == SlbT_BARRACKS)
            || (guardpost_model && standing_on == SlbT_GUARDPOST)))
    {
        render_pos_y -= render_floorpos - COORD_PER_STL;
        render_floorpos = COORD_PER_STL;
    }
    unsigned int bed_rotation = 0;
    struct CreatureLairSurface surface;
    const struct Thing *bed = sleeping_lair_bed(thing, &bed_rotation, &surface);
    if (bed != NULL)
        place_sleeper_on_bed(bed, bed_rotation, &surface, &render_pos_x, &render_pos_z, &render_pos_y);
    switch (thing->draw_class)
    {
    case ODC_Default:
        ecor.clip_flags = 0;
        ecor.x = (render_pos_x - map_x_pos);
        ecor.z = (map_y_pos - render_pos_z);
        ecor.y = (render_floorpos - map_z_pos); // For shadows

        // Shadows
        if ((thing->class_id == TCls_Creature) && ((thing->movement_flags & TMvF_BeingSacrificed) == 0))
        {
            int count;
            int i;

            unsigned short animation_sprite = get_render_animation_sprite(thing->anim_sprite);
            struct KeeperSprite *spr = keepersprite_array(animation_sprite);
            if ((spr != NULL) && ((spr->frame_flags & FFL_NoShadows) == 0))
            {
                count = find_closest_lights(&thing->mappos, &nearlgt);
                for (i = 0; i < count; i++)
                {
                    create_shadows(thing, &ecor, &nearlgt.coord[i]);
                }
            }
        }
        // Height movement, falling or going up steps. This is applied after shadows, because shadows are always drawn at the floor height.
        ecor.y = (render_pos_y - map_z_pos);

        if (thing->class_id == TCls_Creature)
        {
            add_draw_status_box(thing, &ecor);
            // Draw path the creature is following
            if ((start_params.debug_flags & DFlg_CreatrPaths) != 0) {
                draw_mapwho_ariadne_path(thing);
            }
        }
        rotpers(&ecor, &camera_matrix);
        if (poly_pool_end - getpoly >= (ptrdiff_t)sizeof(struct BucketKindJontySprite))
        {
            if ( lens_mode )
              bckt_idx = (ecor.z - 64) / 16;
            else
              bckt_idx = (ecor.z - 64) / 16 - 6;
            struct BucketKindJontySprite *sprite = add_thing_sprite_to_polypool(thing,
                ecor.view_width, ecor.view_height, ecor.z, bckt_idx);
            if (render_wall_materials && thing_is_object(thing) && thing->model == ObjMdl_Torch
                && get_object_model_stats(thing->model)->flame.animation_id > 0)
                draw_wall_torch(&interp.mappos, sprite);
            const struct CreatureMesh *food = render_wall_materials && sprite != NULL ? food_chick_mesh(thing) : NULL;
            if (food != NULL)
                draw_creature_model(thing, render_pos_x, render_pos_z, render_pos_y, sprite, NULL, 0, food);
            else if (render_wall_materials && sprite != NULL && draw_wfto_thing(thing, &interp.mappos))
                sprite->replacement_mesh = true;
            else if (thing->class_id == TCls_Creature || thing->class_id == TCls_DeadCreature)
                draw_creature_model(thing, render_pos_x, render_pos_z, render_pos_y, sprite, bed ? &surface : NULL, bed_rotation, NULL);
        }
        break;
    case ODC_DrawAtOrigin:
        ecor.clip_flags = 0;
        ecor.x = (render_pos_x - map_x_pos);
        ecor.z = (map_y_pos - render_pos_z);
        ecor.y = (render_pos_y - map_z_pos);
        memcpy(&object_origin, &ecor, sizeof(struct EngineCoord));
        object_origin.x = 0;
        object_origin.y = 0;
        object_origin.z = 0;
        break;
    case ODC_RoomPrice:
        ecor.x = (render_pos_x - map_x_pos);
        ecor.z = (map_y_pos - render_pos_z);
        ecor.y = (render_pos_y - map_z_pos);
        rotpers(&ecor, &camera_matrix);
        if (getpoly < poly_pool_end)
        {
            add_number_to_polypool(ecor.view_width, ecor.view_height, thing->price_effect.number, 1);
        }
        break;
    case ODC_RoomStatusFlag:
        // Hide status flags when full zoomed out, for atmospheric overview
        if (hud_scale == 0) {
            break;
        }

        RoomIndex flag_room_index = thing->lair.belongs_to;
        if (cursor_on_room(flag_room_index) == false && room_is_damaged(flag_room_index) == false && placing_same_room_type(flag_room_index) == false) {
            break;
        }

        ecor.x = (render_pos_x - map_x_pos);
        ecor.z = (map_y_pos - render_pos_z);
        ecor.y = (render_pos_y - map_z_pos);
        rotpers(&ecor, &camera_matrix);
        if (getpoly < poly_pool_end)
        {
            if (get_gameturn() - thing->roomflag.last_turn_drawn == 1)
            {
                if (thing->roomflag.display_timer < 10) {
                    thing->roomflag.display_timer++;
                }
            } else {
                if (get_gameturn() - thing->roomflag.last_turn_drawn > 1) {
                    thing->roomflag.display_timer = 0;
                }
            }
            thing->roomflag.last_turn_drawn = get_gameturn();
            if (thing->roomflag.display_timer == 10)
            {
                bckt_idx = (ecor.z - 64) / 16 - 6;
                add_room_flag_pole_to_polypool(ecor.view_width, ecor.view_height, thing->roomflag.room_idx, bckt_idx);
                if (getpoly < poly_pool_end)
                {
                    add_room_flag_top_to_polypool(ecor.view_width, ecor.view_height, thing->roomflag.room_idx, 1);
                }
            }
        }
        break;
    case ODC_SpinningKey:
        ecor.x = (render_pos_x - map_x_pos);
        ecor.z = (map_y_pos - render_pos_z);
        ecor.y = (render_pos_y - map_z_pos);
        rotpers(&ecor, &camera_matrix);
        if (poly_pool_end - getpoly >= (ptrdiff_t)sizeof(struct BucketKindJontySprite)) {
            add_spinning_key_to_polypool(thing, ecor.view_width, ecor.view_height, ecor.z, 1);
        }
        break;
    default:
        break;
    }
    thing->last_turn_drawn = get_gameturn();
}

static void draw_frontview_thing_on_element(struct Thing *thing, struct Map *map, struct Camera *cam)
{
    // The draw_frontview_thing_on_element() function is the FrontView equivalent of do_map_who_for_thing()
    struct ThingInterpolateResult interp = interpolate_thing(thing);

    int32_t cx;
    int32_t cy;
    int32_t cz;
    if ((thing->rendering_flags & TRF_Invisible) != 0)
        return;
    switch (thing->draw_class)
    {
    case ODC_Default: // Things
        convert_world_coord_to_front_view_screen_coord(&interp.mappos, cam, &cx, &cy, &cz);
        if (poly_pool_end - getpoly >= (ptrdiff_t)sizeof(struct BucketKindJontySprite))
        {
            int size_on_screen = thing->sprite_size * (int)((((int64_t)camera_zoom << 13) / 0x10000) / pixel_size) / 0x10000;
            add_thing_sprite_to_polypool(thing, cx, cy, cy, cz - 3 - (size_on_screen >> 1));
            if ((thing->class_id == TCls_Creature) && is_free_space_in_poly_pool(1))
            {
                create_status_box_element(thing, cx, cy, cy, 1);
            }
        }
        break;
    case ODC_RoomPrice: // Floating gold text when buying and selling
        convert_world_coord_to_front_view_screen_coord(&interp.mappos, cam, &cx, &cy, &cz);
        if (is_free_space_in_poly_pool(1))
        {
            add_number_to_polypool(cx, cy, thing->creature.gold_carried, 1);
        }
        break;
    case ODC_RoomStatusFlag: // Room Status flags
        // Hide status flags when full zoomed out, for atmospheric overview
        if (hud_scale == 0) {
            break;
        }

        RoomIndex flag_room_index = thing->lair.belongs_to;
        if (cursor_on_room(flag_room_index) == false && room_is_damaged(flag_room_index) == false && placing_same_room_type(flag_room_index) == false) {
            break;
        }

        convert_world_coord_to_front_view_screen_coord(&interp.mappos, cam, &cx, &cy, &cz);
        if (is_free_space_in_poly_pool(1))
        {
            if (get_gameturn() - thing->roomflag.last_turn_drawn == 1)
            {
                if (thing->roomflag.display_timer < 10) {
                    thing->roomflag.display_timer++;
                }
            } else {
                if (get_gameturn() - thing->roomflag.last_turn_drawn > 1) {
                    thing->roomflag.display_timer = 0;
                }
            }
            thing->roomflag.last_turn_drawn = get_gameturn();
            if (thing->roomflag.display_timer == 10)
            {
                add_room_flag_pole_to_polypool(cx, cy, thing->roomflag.room_idx, cz-3);
                if (is_free_space_in_poly_pool(1))
                {
                    add_room_flag_top_to_polypool(cx, cy, thing->roomflag.room_idx, 1);
                }
            }
        }
        break;
    case ODC_SpinningKey:
        convert_world_coord_to_front_view_screen_coord(&interp.mappos, cam, &cx, &cy, &cz);
        if (poly_pool_end - getpoly >= (ptrdiff_t)sizeof(struct BucketKindJontySprite))
        {
            add_spinning_key_to_polypool(thing, cx, cy, cy, cz - 3 - 4 * (camera_zoom >> 11));
        }
        break;
    default:
        break;
    }
    thing->last_turn_drawn = get_gameturn();
}

static void draw_thing_on_map_block(struct Thing *thing, struct Map *mapblk, struct Camera *frontview_cam)
{
    if ((render_extra_rooms || render_nexus_rooms) && thing->class_id == TCls_EffectElem)
    {
        const struct Thing *source = thing_get(thing->parent_idx);
        if (thing_exists(source) && source->class_id == TCls_EffectGen)
        {
            const SlabKind floor = get_slabmap_for_subtile(source->mappos.x.stl.num, source->mappos.y.stl.num)->kind;
            if (((render_extra_rooms && floor == SlbT_GRAVEYARD) || (render_nexus_rooms && floor == SlbT_SPIRIT_CHAMBER))
                && strcmp(effectgenerator_code_name(source->model), "EFFECTGENERATOR_DRY_ICE") == 0)
                return;
        }
    }
    // A buried creature remains part of the room inventory. Render its
    // memorial instead of leaving the corpse above ground beside the stone.
    if (graveyard_model && frontview_cam == NULL
        && ((thing->class_id == TCls_Object && (thing->model == ObjMdl_Gravestone || thing->model == ObjMdl_Torch))
            || (thing->class_id == TCls_DeadCreature && corpse_laid_to_rest(thing)))
        && get_slabmap_for_subtile(thing->mappos.x.stl.num,thing->mappos.y.stl.num)->kind == SlbT_GRAVEYARD)
        return;
    if (render_nexus_rooms && thing->class_id == TCls_Object && thing->model == ObjMdl_Gravestone
        && get_slabmap_for_subtile(thing->mappos.x.stl.num, thing->mappos.y.stl.num)->kind == SlbT_SPIRIT_CHAMBER)
        return;
    if (frontview_cam != NULL) {
        draw_frontview_thing_on_element(thing, mapblk, frontview_cam);
        return;
    }
    if (workshop_model && thing->class_id == TCls_Creature && thing->active_state == CrSt_Manufacturing)
        queue_workshop_strike(thing);
    if (library_model && thing->class_id == TCls_Effect && thing->model == TngEff_ResearchComplete)
    {
        queue_research_burst(thing);
        return;
    }
    if (library_model && thing->class_id == TCls_EffectElem && thing->shot_effect.parent_class_id == TCls_Effect
        && thing->model >= TngEffElm_WhiteSparklesSmall && thing->model <= TngEffElm_BlueSparklesLarge)
    {
        const ThingModel source = thing->shot_effect.parent_model;
        if (source == TngEff_ResearchComplete)
            return;
        if (source >= TngEff_RoomSparkeSmall && source <= TngEff_RoomSparkeLarge)
        {
            const struct ThingInterpolateResult interp = interpolate_thing(thing);
            const float turns = get_gameturn()-thing->creation_turn + interpolate_time;
            queue_room_spark(interp.mappos.x.val,interp.mappos.y.val,interp.mappos.z.val+80,
                .147f,thing->index,turns/max(1.f,turns+thing->health),3+(thing->index&1));
            return;
        }
    }
    if (render_wall_materials && thing->class_id == TCls_Effect)
        draw_wfto_potion_impact(thing);
    if (thing_is_object(thing))
    {
        if (draw_treasury_hoard(thing) || draw_lair_bed(thing) || draw_work_room_object(thing))
            return;
        const struct RenderedRoomMesh *heart = rendered_room_at(thing->mappos.x.stl.num, thing->mappos.y.stl.num);
        if (heart != NULL && heart->kind == RoK_DUNGHEART && (heart->thing == thing->index || thing->model == ObjMdl_HeartFlameRed
            || get_coloured_object_base_model(thing->model) == ObjMdl_HeartFlameRed))
            return;
    }
    if (thing->class_id == TCls_EffectElem)
    {
        const int x = thing->mappos.x.stl.num, y = thing->mappos.y.stl.num;
        const struct RenderedRoomMesh *room = rendered_room_at(x, y);
        if (thing->model != 0 && ((room != NULL && (room->kind == RoK_ENTRANCE
            || (heart_kit && room->kind == RoK_DUNGHEART)))
            || room_kit_for_floor(get_slabmap_for_subtile(x, y)->kind) != NULL))
        {
            for (int color = 0; color < COLOURS_COUNT; ++color)
                if (thing->model == room_effect_elements[color])
                    return;
        }
    }
    if ((thing->rendering_flags & TRF_Invisible) == 0) {
        do_map_who_for_thing(thing);
    }
}

static void draw_things_on_map_block(struct Map *mapblk, MapSubtlCoord stl_x, MapSubtlCoord stl_y, struct Camera *frontview_cam)
{
    int32_t i = get_mapwho_thing_index(mapblk);
    uint32_t k = 0;
    while (i != 0) {
        struct Thing *thing = thing_get(i);
        TRACE_THING(thing);
        if (thing_is_invalid(thing)) {
            ERRORLOG("Jump to invalid thing detected");
            break;
        }
        i = thing->next_on_mapblk;
        if (!local_hand_hides_thing(thing)) {
            draw_thing_on_map_block(thing, mapblk, frontview_cam);
        }
        k++;
        if (k > THINGS_COUNT) {
            ERRORLOG("Infinite loop detected when sweeping things list");
            break_mapwho_infinite_chain(mapblk);
            break;
        }
    }
    int32_t view_idx = 0;
    struct Thing *viewtng;
    while ((viewtng = find_local_dropped_view(stl_x, stl_y, &view_idx)) != NULL) {
        draw_thing_on_map_block(viewtng, mapblk, frontview_cam);
    }
}

void draw_frontview_engine(struct Camera *cam)
{
    long zoom_mem;
    struct PlayerInfo *player;
    TbGraphicsWindow grwnd;
    TbGraphicsWindow ewnd;
    unsigned char qdrant;
    long px;
    long py;
    long qx;
    long qy;
    long w;
    long h;
    long pos_x;
    long pos_y;
    MapSubtlCoord stl_x;
    MapSubtlCoord stl_y;
    long lim_x;
    long lim_y;
    long cam_x;
    long cam_y;
    long long zoom;
    long long lbbb;
    int32_t i;
    SYNCDBG(9,"Starting");
    player = get_my_player();
    if (cam->zoom > FRONTVIEW_CAMERA_ZOOM_MAX)
        cam->zoom = FRONTVIEW_CAMERA_ZOOM_MAX;
    calculate_hud_scale(cam);
    camera_zoom = scale_camera_zoom_to_screen(cam->zoom);
    frame_wibble_generate();
    zoom_mem = cam->zoom;//TODO [zoom] remove when all cam->zoom will be changed to camera_zoom
    cam->zoom = camera_zoom;//TODO [zoom] remove when all cam->zoom will be changed to camera_zoom
    cam_x = cam->mappos.x.val;
    cam_y = cam->mappos.y.val;
    pointer_x = (GetMouseX() - local_state.engine_window_x) / pixel_size;
    pointer_y = (GetMouseY() - local_state.engine_window_y) / pixel_size;
    LbScreenStoreGraphicsWindow(&grwnd);
    store_engine_window(&ewnd,pixel_size);
    LbScreenSetGraphicsWindow(ewnd.x, ewnd.y, ewnd.width, ewnd.height);
    WorldViewRenderer_BeginWorldPass(ewnd.width, ewnd.height, ewnd.x, ewnd.y);
    RendererSetGameViewport(ewnd.x, ewnd.y, ewnd.width, ewnd.height);
    clear_fast_bucket_list();
    store_engine_window(&ewnd,1);
    setup_engine_window(ewnd.x, ewnd.y, ewnd.width, ewnd.height);
    qdrant = ((unsigned int)(cam->rotation_angle_x + DEGREES_45) / DEGREES_90) & 0x03;
    zoom = camera_zoom >> 3;
    w = (ewnd.width << 16) / zoom >> 1;
    h = (ewnd.height << 16) / zoom >> 1;
    switch (qdrant)
    {
    case 0:
        px = ((cam_x - w) >> 8);
        py = ((cam_y - h) >> 8);
        lbbb = cam_x - (px << 8);
        qx = (ewnd.width << 7)  - ((zoom * lbbb) >> 8);
        lbbb = cam_y - (py << 8);
        qy = (ewnd.height << 7) - ((zoom * lbbb) >> 8);
        break;
    case 1:
        px = ((cam_x + h) >> 8);
        py = ((cam_y - w) >> 8);
        lbbb = cam_y - (py << 8);
        qx = (ewnd.width << 7)  - ((zoom * lbbb) >> 8);
        lbbb = (px << 8) - cam_x;
        qy = (ewnd.height << 7) - ((zoom * lbbb) >> 8);
        px--;
        break;
    case 2:
        px = ((cam_x + w) >> 8) + 1;
        py = ((cam_y + h) >> 8);
        lbbb = (px << 8) - cam_x;
        qx = (ewnd.width << 7)  - ((zoom * lbbb) >> 8);
        lbbb = (py << 8) - cam_y;
        qy = (ewnd.height << 7) - ((zoom * lbbb) >> 8);
        px--;
        py--;
        break;
    case 3:
        px = ((cam_x - h) >> 8);
        py = ((cam_y + w) >> 8) + 1;
        lbbb = (py << 8) - cam_y;
        qx = (ewnd.width << 7)  - ((zoom * lbbb) >> 8);
        lbbb = cam_x - (px << 8);
        qy = (ewnd.height << 7) - ((zoom * lbbb) >> 8);
        py--;
        break;
    default:
        ERRORLOG("Illegal quadrant, %d.",qdrant);
        LbScreenLoadGraphicsWindow(&grwnd);
        return;
    }

    update_frontview_pointed_block(zoom, qdrant, px, py, qx, qy);
    update_local_mouse_light();
    process_frontview_map_volume_boxes(cam, ((zoom >> 8) & 0xFF));


    h = (8 * (zoom + 32 * ewnd.height) - qy) / zoom;
    w = (8 * (zoom + 32 * ewnd.height) - qy) / zoom;
    qy += zoom * h;
    px += x_step1[qdrant] * w;
    stl_x = x_step1[qdrant] * w + px;
    stl_y = y_step1[qdrant] * h + py;
    py += y_step1[qdrant] * h;
    lim_x = ewnd.width << 8;
    lim_y = -zoom - ABYSS_WALL_RENDER_HEIGHT * (zoom >> 1);
    SYNCDBG(19,"Range (%ld,%ld) to (%ld,%ld), quadrant %d",px,py,qx,qy,(int)qdrant);
    for (pos_x=qx; pos_x < lim_x; pos_x += zoom)
    {
        i = (ewnd.height << 8);
        // Initialize the stl_? which will be swept by second loop
        if (x_step1[qdrant] != 0)
          stl_x = px;
        else
          stl_y = py;
        for (pos_y=qy; pos_y > lim_y; pos_y -= zoom)
        {
            struct Map *mapblk;
            mapblk = get_map_block_at(stl_x, stl_y);
            if (!map_block_invalid(mapblk))
            {
                if (get_mapblk_column_index(mapblk) > 0)
                {
                    draw_element(mapblk, get_subtile_lightness(&game.lish,stl_x,stl_y), stl_x, stl_y, pos_x, pos_y, zoom, qdrant, &i);
                }
                if ( subtile_revealed(stl_x, stl_y, player->id_number) )
                {
                    draw_things_on_map_block(mapblk, stl_x, stl_y, cam);
                }
            }
            stl_x -= x_step1[qdrant];
            stl_y -= y_step1[qdrant];
        }
        stl_x += x_step2[qdrant];
        stl_y += y_step2[qdrant];
    }

    WorldViewRenderer_DrawFrontView(cam);
    LbScreenLoadGraphicsWindow(&grwnd);
    cam->zoom = zoom_mem;//TODO [zoom] remove when all cam->zoom will be changed to camera_zoom
    SYNCDBG(9,"Finished");
}

static void render_sprite_debug_id(struct Thing* thing, long scr_x, long scr_y)
{
    if (render_sprite_debug_level < 2)
    {
        if (thing->class_id != TCls_Creature)
            return;
    }
    ushort flg_mem = RendererGetDrawFlags();
    RendererSetDrawFlags(Lb_TEXT_ONE_COLOR);
    const struct TbSprite *spr = get_button_sprite(GBS_fontchars_number_dig0);
    long w = scale_ui_value(spr->SWidth);
    long h = scale_ui_value(spr->SHeight);

    long digit_counter, value = thing->index;

    // Count digits to be displayed
    int ndigits=0;
    for (digit_counter = value; digit_counter > 0; digit_counter /= 10)
        ndigits++;
    // Show the digits
    scr_y -= h;
    long pos_x = w * (ndigits - 1) / 2 + scr_x;
    for (digit_counter = value; digit_counter > 0; digit_counter /= 10)
    {
        spr = get_button_sprite((digit_counter%10) + GBS_fontchars_number_dig0);
        LbSpriteDrawScaled(pos_x, scr_y - h, spr, w, h);

        pos_x -= w;
    }
    RendererSetDrawFlags(flg_mem);
}

void render_set_sprite_debug(int level)
{
    render_sprite_debug_level = level;
    switch (level)
    {
        case 0:
            render_sprite_debug_fn = NULL;
            break;
        default:
            render_sprite_debug_fn = &render_sprite_debug_id;
    }
}
/******************************************************************************/
