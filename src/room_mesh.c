/******************************************************************************/
/** Scenery mesh loading and Dungeon Heart terrain collision. */
#include "pre_inc.h"
#include "room_mesh.h"
#include <limits.h>
#include "bflib_dernc.h"
#include "bflib_fileio.h"
#include "config.h"
#include "config_terrain.h"
#include "creature_states_prisn.h"
#include "game_legacy.h"
#include "map_columns.h"
#include "map_data.h"
#include "room_data.h"
#include "slab_data.h"
#include "thing_list.h"
#include "thing_objects.h"
#include "room_arena.h"
#include "ariadne_update.h"
#include "post_inc.h"

static TbBool parse_prop_parts(const char *path, const unsigned char *next, const unsigned char *end,
    struct PropMeshPart *parts, unsigned int count, size_t trailer_size, const unsigned char **trailer);

TbBool load_prop_parts(const char *filename, const char *magic, unsigned char *data, size_t capacity,
    struct PropMeshPart *parts, unsigned int count, size_t trailer_size, const unsigned char **trailer)
{
    const char *path = prepare_file_path(FGrp_FxData, filename);
    const long length = LbFileLoadAtMax(path, data, capacity);
    if (length == LbLoadAtMax_Missing)
        return false;
    if (length < 8 || memcmp(data, magic, 8) != 0)
    {
        WARNLOG("Invalid scenery mesh: %s", path);
        return false;
    }
    return parse_prop_parts(path, data + 8, data + length, parts, count, trailer_size, trailer);
}

TbBool load_counted_prop_parts(const char *filename, const char *magic, unsigned char *data, size_t capacity,
    struct PropMeshPart *parts, unsigned int capacity_parts, unsigned int *count, size_t trailer_per_part,
    const unsigned char **trailer)
{
    const char *path = prepare_file_path(FGrp_FxData, filename);
    const long length = LbFileLoadAtMax(path, data, capacity);
    if (length == LbLoadAtMax_Missing)
        return false;
    if (length < 10 || memcmp(data, magic, 8) != 0 || mesh_word(data + 8) == 0 || mesh_word(data + 8) > capacity_parts)
    {
        WARNLOG("Invalid scenery mesh: %s", path);
        return false;
    }
    *count = mesh_word(data + 8);
    return parse_prop_parts(path, data + 10, data + length, parts, *count, *count * trailer_per_part, trailer);
}

static TbBool parse_prop_parts(const char *path, const unsigned char *next, const unsigned char *end,
    struct PropMeshPart *parts, unsigned int count, size_t trailer_size, const unsigned char **trailer)
{
    for (unsigned int i = 0; i < count; ++i)
    {
        if (end - next < 6)
            goto invalid;
        struct PropMeshPart *part = &parts[i];
        part->vertices = mesh_word(next);
        part->faces = mesh_word(next + 2);
        part->frames = mesh_word(next + 4);
        next += 6;
        const size_t vertices_size = part->vertices * MeshVertexBytes;
        const size_t faces_size = part->faces * MeshFaceBytes;
        const size_t poses_size = part->frames * part->vertices * 6;
        if (part->vertices > PropMeshVertexLimit || part->faces > PropMeshFaceLimit || part->frames > PropPoseLimit
            || (part->vertices == 0 && (part->faces != 0 || part->frames != 0))
            || (size_t)(end - next) < vertices_size + faces_size + poses_size)
            goto invalid;
        part->vertex_data = next;
        part->face_data = next + vertices_size;
        part->poses = part->face_data + faces_size;
        next = part->poses + poses_size;
        for (unsigned int face = 0; face < part->faces; ++face)
        {
            const unsigned char *tri = part->face_data + face * MeshFaceBytes;
            for (int vertex = 0; vertex < 3; ++vertex)
                if (mesh_word(tri + vertex * 2) >= part->vertices)
                    goto invalid;
        }
    }
    if ((size_t)(end - next) != trailer_size)
        goto invalid;
    if (trailer != NULL)
        *trailer = next;
    return true;

invalid:
    WARNLOG("Invalid scenery mesh: %s", path);
    return false;
}

TbBool load_static_room_kit(const char *filename, const char *magic, unsigned char *data, size_t capacity,
    struct PropMeshPart *model, unsigned int count, struct WallMeshProfile *wall_profiles, size_t profile_bytes)
{
    const unsigned char *profiles;
    if (!load_prop_parts(filename, magic, data, capacity, model, count, profile_bytes, &profiles))
        return false;
    for (unsigned int i = 0; i < count; ++i)
        if (model[i].faces == 0 || model[i].frames != 0)
            return false;
    for (size_t i = 0; i < profile_bytes; ++i)
        if (profiles[i] < 44 || profiles[i] > 116)
            return false;
    memcpy(wall_profiles, profiles, profile_bytes);
    return true;
}

const struct PropMeshPart *get_lair_and_pen_mesh(const struct WallMeshProfile **profiles)
{
    static TbBool checked, ready;
    static struct PropMeshPart model[LairPenPartCount];
    static struct WallMeshProfile wall_profiles[2 * LairPenWallVariants];
    if (!checked)
    {
        checked = true;
        static unsigned char data[128 * 1024];
        ready = load_static_room_kit("lair-and-pen.dat", "KNWLAIR1", data, sizeof(data), model,
            LairPenPartCount, wall_profiles, sizeof(wall_profiles));
        if (ready)
            SYNCLOG("Loaded Lair and Slaughterpen walls, furnishings and shelter");
    }
    if (ready && profiles != NULL)
        *profiles = wall_profiles;
    return ready ? model : NULL;
}

enum { LairNameBytes = 32, LairLegacyRecordBytes = LairNameBytes + 2,
    LairRecordBytes = LairLegacyRecordBytes + 12, LairMaterialLimit = 128 };

/** Top of the sleeping surface at one point: high canopies and headboards are
 *  decorative, so ignore any intersection well above a mattress. */
static int lair_surface_at(const struct PropMeshPart *mesh, int px, int py)
{
    int height = -1;
    for (unsigned int i = 0; i < mesh->faces; ++i)
    {
        const unsigned char *face = mesh->face_data + i * MeshFaceBytes;
        int64_t x[3], y[3], z[3];
        for (int j = 0; j < 3; ++j)
        {
            const unsigned char *vertex = mesh->vertex_data + mesh_word(face + j * 2) * MeshVertexBytes;
            x[j] = (int16_t)mesh_word(vertex) - px;
            y[j] = (int16_t)mesh_word(vertex + 2) - py;
            z[j] = (int16_t)mesh_word(vertex + 4);
        }
        const int64_t a = x[1] * y[2] - x[2] * y[1];
        const int64_t b = x[2] * y[0] - x[0] * y[2];
        const int64_t c = x[0] * y[1] - x[1] * y[0];
        const int64_t area = a + b + c;
        if (!area || ((a < 0 || b < 0 || c < 0) && (a > 0 || b > 0 || c > 0)))
            continue;
        const int surface = (int)((a * z[0] + b * z[1] + c * z[2]) / area);
        if (surface <= 3 * COORD_PER_STL / 4)
            height = max(height, surface);
    }
    return height;
}

/** Walk out from the anchor while the surface stays near mattress height.
 *  Pillows may rise above it; a drop means the edge of the bed. */
static int lair_surface_reach(const struct PropMeshPart *mesh, int height, int dx, int dy)
{
    enum { Step = 8, Limit = 200 };
    int reach = 0;
    for (int d = Step; d <= Limit; d += Step)
    {
        const int h = lair_surface_at(mesh, dx * d, dy * d);
        if (h < height - max(16, height / 5) || h > height + 48)
            break;
        reach = d;
    }
    return reach;
}

static void measure_lair_surface(const struct PropMeshPart *mesh, struct CreatureLairSurface *surface)
{
    surface->height = max(0, lair_surface_at(mesh, 0, 0));
    surface->min_x = -lair_surface_reach(mesh, surface->height, -1, 0);
    surface->max_x = lair_surface_reach(mesh, surface->height, 1, 0);
    surface->min_y = -lair_surface_reach(mesh, surface->height, 0, -1);
    surface->max_y = lair_surface_reach(mesh, surface->height, 0, 1);
    // The headboard is the taller end. Beds come from several sources that disagree on which way is front.
    int lo = INT_MAX, hi = INT_MIN;
    for (unsigned int i = 0; i < mesh->vertices; ++i)
    {
        const int y = (int16_t)mesh_word(mesh->vertex_data + i * MeshVertexBytes + 2);
        lo = min(lo, y); hi = max(hi, y);
    }
    int top[2] = {0, 0};
    for (unsigned int i = 0; i < mesh->vertices; ++i)
    {
        const unsigned char *vertex = mesh->vertex_data + i * MeshVertexBytes;
        const int y = (int16_t)mesh_word(vertex + 2), z = (int16_t)mesh_word(vertex + 4);
        if (4 * (y - lo) < hi - lo)
            top[0] = max(top[0], z);
        else if (4 * (hi - y) < hi - lo)
            top[1] = max(top[1], z);
    }
    surface->head_turn = top[1] > top[0] ? 2 : 0;
}

const struct PropMeshPart *get_creature_lair_mesh(const char *creature_code, unsigned int *material,
    struct CreatureLairSurface *surface)
{
    static TbBool checked;
    static unsigned int count;
    static unsigned int record_bytes;
    static const unsigned char *records;
    static struct PropMeshPart meshes[CREATURE_TYPES_MAX];
    static struct CreatureLairSurface surfaces[CREATURE_TYPES_MAX];
    if (!checked)
    {
        checked = true;
        static unsigned char data[16 * 1024 * 1024];
        const char *path = prepare_file_path(FGrp_FxData, "creature-lairs.dat");
        const long bytes = LbFileLoadAtMax(path, data, sizeof(data));
        if (bytes == LbLoadAtMax_Missing)
            return NULL;
        if (bytes < 10 || memcmp(data, "KNLAIRS", 7) != 0 || (data[7] != '1' && data[7] != '2'))
        {
            WARNLOG("Invalid creature lair pack: %s", path);
            return NULL;
        }
        const unsigned int length = mesh_word(data + 8);
        record_bytes = data[7] == '2' ? LairRecordBytes : LairLegacyRecordBytes;
        if (length > 0 && length <= CREATURE_TYPES_MAX
            && parse_prop_parts(path, data + 10, data + bytes, meshes, length, length * record_bytes, &records))
        {
            for (unsigned int i = 0; i < length; ++i)
            {
                const unsigned char *record = records + i * record_bytes;
                const unsigned int layer = mesh_word(record + LairNameBytes);
                if (!record[0] || !memchr(record, 0, LairNameBytes)
                    || layer == 0 || layer > LairMaterialLimit || !meshes[i].faces || meshes[i].frames
                    || (i > 0 && strcmp((const char *)record - record_bytes, (const char *)record) >= 0))
                {
                    WARNLOG("Invalid creature lair entry in creature-lairs.dat");
                    return NULL;
                }
                const unsigned char *rest = record + LairLegacyRecordBytes;
                if (record_bytes == LairRecordBytes && rest[0] != 0)
                {
                    struct CreatureLairSurface *shape = &surfaces[i];
                    shape->perch = rest[0] == 2;
                    shape->head_turn = rest[1];
                    shape->min_x = (int16_t)mesh_word(rest + 2);
                    shape->max_x = (int16_t)mesh_word(rest + 4);
                    shape->min_y = (int16_t)mesh_word(rest + 6);
                    shape->max_y = (int16_t)mesh_word(rest + 8);
                    shape->height = (int16_t)mesh_word(rest + 10);
                    if (rest[0] > 2 || shape->head_turn > 3 || shape->height < 0 || shape->height > 512
                        || shape->min_x < -512 || shape->min_x > shape->max_x || shape->max_x > 512
                        || shape->min_y < -512 || shape->min_y > shape->max_y || shape->max_y > 512)
                    {
                        WARNLOG("Invalid sleeping surface in creature-lairs.dat");
                        return NULL;
                    }
                }
                else
                    measure_lair_surface(&meshes[i], &surfaces[i]);
            }
            count = length;
            SYNCLOG("Loaded scenery meshes for %u creature lairs", count);
        }
    }
    for (unsigned int lo = 0, hi = count; lo < hi;)
    {
        const unsigned int middle = (lo + hi) / 2;
        const unsigned char *record = records + middle * record_bytes;
        const int comparison = strcmp(creature_code, (const char *)record);
        if (comparison == 0)
        {
            *material = mesh_word(record + LairNameBytes);
            if (surface)
                *surface = surfaces[middle];
            return &meshes[middle];
        }
        if (comparison < 0)
            hi = middle;
        else
            lo = middle + 1;
    }
    return NULL;
}

enum { HeartPartCount = 3, HeartSurfaceSamples = 49, HeartRoomSubtiles = 3 * STL_PER_SLB,
    HeartSampleSpacing = HeartRoomSubtiles * COORD_PER_STL / (HeartSurfaceSamples - 1) };
static int16_t heart_surface[HeartSurfaceSamples][HeartSurfaceSamples];
static TbBool heart_post_subtiles[HeartRoomSubtiles][HeartRoomSubtiles];

const struct PropMeshPart *get_dungeon_heart_mesh(void)
{
    static TbBool checked, ready;
    static struct PropMeshPart model[HeartPartCount];
    if (!checked)
    {
        checked = true;
        static unsigned char data[512 * 1024];
        const unsigned char *surface;
        ready = load_prop_parts("dungeon-heart.dat", "KNWHART2", data, sizeof(data),
            model, HeartPartCount, sizeof(heart_surface), &surface)
            && model[0].faces != 0 && model[1].faces != 0 && model[2].faces != 0;
        if (ready)
        {
            for (int y = 0; y < HeartSurfaceSamples; ++y)
                for (int x = 0; x < HeartSurfaceSamples; ++x, surface += 2)
                    heart_surface[y][x] = (int16_t)mesh_word(surface);
            // Give navigation and physical movement the same obstacle for each tall post.
            for (int y = 0; y < HeartSurfaceSamples - 1; ++y)
                for (int x = 0; x < HeartSurfaceSamples - 1; ++x)
                    if (heart_surface[y][x] > COORD_PER_STL)
                        heart_post_subtiles[y * HeartSampleSpacing / COORD_PER_STL][x * HeartSampleSpacing / COORD_PER_STL] = true;
            SYNCLOG("Loaded Dungeon Heart with %u authored beating poses", model[HeartPartCount - 1].frames);
        }
    }
    return ready ? model : NULL;
}

const struct PropMeshPart *get_gateway_mesh(void)
{
    static TbBool checked, ready;
    static struct PropMeshPart model[PortalPartCount];
    if (!checked)
    {
        checked = true;
        static unsigned char data[512 * 1024];
        // Keep the installed entrance when the preview mesh or its own
        // material sheet is absent.
        if (dungeon_heart_has_braziers() && LbFileExists(prepare_file_path(FGrp_FxData, "portal-pbr.ktx2"))
            && load_prop_parts("nexus-portal.dat", "KNPORT01", data, sizeof(data), model, PortalPartCount, 0, NULL))
        {
            ready = true;
            for (int i = 0; i < PortalPartCount; ++i)
                ready = ready && model[i].faces != 0;
            if (ready)
            {
                SYNCLOG("Loaded Nexus portal with %u orbit poses", model[PortalOrrery].frames);
                return model;
            }
        }
        memset(model, 0, sizeof(model));
        ready = load_prop_parts("underworld-gateway.dat", "KNWGATE1", data, sizeof(data),
            model, GatewayPartCount, 0, NULL) && model[0].faces != 0 && model[1].faces != 0;
        if (ready)
            SYNCLOG("Loaded Underworld Gateway with %u authored idle poses", model[1].frames);
    }
    return ready ? model : NULL;
}

struct HeartMeshGrid
{
    MapCoord x, y;
    int spacing, divisor;
};

static TbBool heart_mesh_grid_at(MapSubtlCoord stl_x, MapSubtlCoord stl_y, struct HeartMeshGrid *grid)
{
    const struct SlabMap *current_slab = get_slabmap_for_subtile(stl_x, stl_y);
    if (current_slab->kind != SlbT_DUNGHEART)
        return false;
    const struct Room *room = room_get(current_slab->room_index);
    if (!room_exists(room) || room->kind != RoK_DUNGHEART || (room->slabs_count != 1 && room->slabs_count != 9))
        return false;

    const MapSubtlCoord cx = room->central_stl_x;
    const MapSubtlCoord cy = room->central_stl_y;
    const MapSubtlCoord radius = room->slabs_count == 9 ? 4 : 1;
    if (cx % STL_PER_SLB != 1 || cy % STL_PER_SLB != 1 || abs(stl_x - cx) > radius || abs(stl_y - cy) > radius
        || cx - radius < 1 || cy - radius < 1
        || cx + radius + 1 >= game.map_subtiles_x || cy + radius + 1 >= game.map_subtiles_y)
        return false;

    const struct Thing *heart = find_base_thing_on_mapwho(TCls_Object, ObjMdl_SoulCountainer, cx, cy);
    if (!thing_is_dungeon_heart(heart) || heart->mappos.x.val != subtile_coord_center(cx)
        || heart->mappos.y.val != subtile_coord_center(cy) || get_dungeon_heart_mesh() == NULL)
        return false;

    for (MapSubtlCoord y = cy - radius; y <= cy + radius; y += STL_PER_SLB)
    {
        for (MapSubtlCoord x = cx - radius; x <= cx + radius; x += STL_PER_SLB)
        {
            const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
            if (slab->kind != SlbT_DUNGHEART || slab->room_index != room->index)
                return false;
        }
    }

    grid->x = subtile_coord(cx - radius, 0);
    grid->y = subtile_coord(cy - radius, 0);
    grid->spacing = (2 * radius + 1) * COORD_PER_STL / (HeartSurfaceSamples - 1);
    grid->divisor = room->slabs_count == 9 ? 1 : 3;
    return true;
}

static MapCoord sample_heart_surface(const struct HeartMeshGrid *grid, MapCoord x, MapCoord y)
{
    int u = x - grid->x;
    int v = y - grid->y;
    const int step = grid->spacing;
    const int px = min(u / step, HeartSurfaceSamples - 2);
    const int py = min(v / step, HeartSurfaceSamples - 2);
    u -= px * step;
    v -= py * step;
    const int top = heart_surface[py][px] * (step - u) + heart_surface[py][px + 1] * u;
    const int bottom = heart_surface[py + 1][px] * (step - u) + heart_surface[py + 1][px + 1] * u;
    return COORD_PER_STL + (top * (step - v) + bottom * v) / (step * step * grid->divisor);
}

static struct PropMeshPart roost_model[RoostPartCount];

const struct PropMeshPart *get_roost_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? roost_model : NULL;
    checked = true;
    static unsigned char data[512 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "hatchery-pbr.ktx2"))
        || !load_prop_parts("nexus-hatchery.dat", "KNHATCH1", data, sizeof(data),
            roost_model, RoostPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < RoostPartCount; ++i)
        if (!roost_model[i].faces || roost_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Hatchery with nesting boxes and coop");
    ready = true;
    return roost_model;
}

static struct PropMeshPart lair_decor_model[LairDecorCount];

const struct PropMeshPart *get_lair_decor_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? lair_decor_model : NULL;
    checked = true;
    static unsigned char data[192 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "lair-pbr.ktx2"))
        || !load_prop_parts("nexus-lair.dat", "KNLAIR01", data, sizeof(data),
            lair_decor_model, LairDecorCount, 0, NULL))
        return NULL;
    for (int i = 0; i < LairDecorCount; ++i)
        if (!lair_decor_model[i].faces || lair_decor_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Lair with velvet alcoves and lanterns");
    ready = true;
    return lair_decor_model;
}

static struct PropMeshPart library_model[LibraryPartCount];

const struct PropMeshPart *get_library_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? library_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "library-pbr.ktx2"))
        || !load_prop_parts("nexus-library.dat", "KNLIBR02", data, sizeof(data),
            library_model, LibraryPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < LibraryPartCount; ++i)
        if (!library_model[i].faces || library_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Library with illuminated desks and book vaults");
    ready = true;
    return library_model;
}

static struct PropMeshPart training_model[TrainingPartCount];

const struct PropMeshPart *get_training_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? training_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "training-pbr.ktx2"))
        || !load_prop_parts("nexus-training.dat", "KNTRAI01", data, sizeof(data),
            training_model, TrainingPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < TrainingPartCount; ++i)
        if (!training_model[i].faces || training_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Training Room with practice gear and padded bays");
    ready = true;
    return training_model;
}

static struct PropMeshPart prison_model[PrisonPartCount];

const struct PropMeshPart *get_prison_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? prison_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "prison-pbr.ktx2"))
        || !load_prop_parts("nexus-prison.dat", "KNPRIS01", data, sizeof(data),
            prison_model, PrisonPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < PrisonPartCount; ++i)
        if (!prison_model[i].faces || prison_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Prison with cell bars, pallets and ironwork");
    ready = true;
    return prison_model;
}

static struct PropMeshPart graveyard_model[GraveyardPartCount];

const struct PropMeshPart *get_graveyard_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? graveyard_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "graveyard-pbr.ktx2"))
        || !load_prop_parts("nexus-graveyard.dat", "KNGRAV01", data, sizeof(data),
            graveyard_model, GraveyardPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < GraveyardPartCount; ++i)
        if (!graveyard_model[i].faces || graveyard_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Graveyard with moth stones and mausoleum");
    ready = true;
    return graveyard_model;
}

static struct PropMeshPart barracks_model[BarracksPartCount];

const struct PropMeshPart *get_barracks_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? barracks_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "barracks-pbr.ktx2"))
        || !load_prop_parts("nexus-barracks.dat", "KNBARR01", data, sizeof(data),
            barracks_model, BarracksPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < BarracksPartCount; ++i)
        if (!barracks_model[i].faces || barracks_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Barracks with command table and company standards");
    ready = true;
    return barracks_model;
}

static struct PropMeshPart guardpost_model[GuardPostPartCount];

const struct PropMeshPart *get_guardpost_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? guardpost_model : NULL;
    checked = true;
    static unsigned char data[256 * 1024];
    // The renderer stores the guard post textures after the bridge sets.
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "guardpost-pbr.ktx2"))
        || !LbFileExists(prepare_file_path(FGrp_FxData, "bridges-pbr.ktx2"))
        || !load_prop_parts("nexus-guardpost.dat", "KNGARD01", data, sizeof(data),
            guardpost_model, GuardPostPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < GuardPostPartCount; ++i)
        if (!guardpost_model[i].faces || guardpost_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Guard Post with watch platform, alarm bell and beacons");
    ready = true;
    return guardpost_model;
}

static struct PropMeshPart alchemy_model[AlchemyPartCount];

const struct PropMeshPart *get_alchemy_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? alchemy_model : NULL;
    checked = true;
    static unsigned char data[256 * 1024];
    // The renderer stores the Alchemy Lab textures after the guard post sets.
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "alchemy-pbr.ktx2"))
        || !LbFileExists(prepare_file_path(FGrp_FxData, "guardpost-pbr.ktx2"))
        || !load_prop_parts("nexus-alchemy.dat", "KNALCH01", data, sizeof(data),
            alchemy_model, AlchemyPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < AlchemyPartCount; ++i)
        if (!alchemy_model[i].faces || alchemy_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Alchemy Lab with brewing cauldron, still bench and potion racks");
    ready = true;
    return alchemy_model;
}

static struct PropMeshPart arena_model[ArenaPartCount];

const struct PropMeshPart *get_arena_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? arena_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    // The renderer stores the Arena textures after the Alchemy Lab sets.
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "arena-pbr.ktx2"))
        || !LbFileExists(prepare_file_path(FGrp_FxData, "alchemy-pbr.ktx2"))
        || !load_prop_parts("nexus-arena.dat", "KNAREN01", data, sizeof(data),
            arena_model, ArenaPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < ArenaPartCount; ++i)
        if (!arena_model[i].faces || arena_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Arena with gallery walls, bleachers, gong, victory cups, trapdoor, ladder and portcullis");
    ready = true;
    return arena_model;
}

static struct PropMeshPart den_model[DenPartCount];

const struct PropMeshPart *get_den_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? den_model : NULL;
    checked = true;
    static unsigned char data[256 * 1024];
    // The renderer stores the Beast Den textures after the Arena sets.
    if (get_arena_mesh() == NULL || !LbFileExists(prepare_file_path(FGrp_FxData, "den-pbr.ktx2"))
        || !load_prop_parts("nexus-den.dat", "KNBDEN01", data, sizeof(data),
            den_model, DenPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < DenPartCount; ++i)
        if (!den_model[i].faces || den_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Beast Den with barred walls, beast gate, nests, troughs and scratching posts");
    ready = true;
    return den_model;
}

/** Moss sleeping hollows: about one Den slab in five, never the gate's slab. */
TbBool den_hollow_slab(MapSlabCoord x, MapSlabCoord y)
{
    const struct SlabMap *slab = get_slabmap_block(x, y);
    const struct Room *room = room_get(slab->room_index);
    if (slab->kind != SlbT_BEAST_DEN || !room_exists(room))
        return false;
    const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
    return ((dx + 2*dy) % 5 + 5) % 5 == 2;
}

/** The burrow mouth: a Den's central subtile, when that is a slab centre.
 * Recruits climb out of it, and only arrivals and departures may enter. */
TbBool den_burrow_at(MapSubtlCoord x, MapSubtlCoord y)
{
    if (x % STL_PER_SLB != 1 || y % STL_PER_SLB != 1)
        return false;
    const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    if (slab->kind != SlbT_BEAST_DEN || get_den_mesh() == NULL)
        return false;
    const struct Room *room = room_get(slab->room_index);
    return room_exists(room) && room->kind == RoK_BEAST_DEN
        && room->central_stl_x == x && room->central_stl_y == y;
}

static MapSubtlCoord den_burrow_cell[ROOMS_COUNT][2];

void nexus_den_reset(void)
{
    memset(den_burrow_cell, 0, sizeof(den_burrow_cell));
}

static void set_burrow_recess(MapSubtlCoord x, MapSubtlCoord y, int recess)
{
    struct Map *map = get_map_block_at(x, y);
    if (map->floor_recess == recess)
        return;
    map->floor_recess = recess;
    update_navigation_triangulation(x - 1, y - 1, x + 1, y + 1);
}

/** Keep the burrow one step deep under the Den's centre. Rebuilt slabs lose
 * their recess, and the centre moves when the room grows or shrinks. */
void process_nexus_den(struct Room *room)
{
    MapSubtlCoord *last = den_burrow_cell[room->index];
    const MapSubtlCoord cx = room->central_stl_x, cy = room->central_stl_y;
    const TbBool burrow = den_burrow_at(cx, cy);
    if ((last[0] || last[1]) && (!burrow || last[0] != cx || last[1] != cy))
    {
        if (get_slabmap_for_subtile(last[0], last[1])->kind == SlbT_BEAST_DEN && !den_burrow_at(last[0], last[1]))
            set_burrow_recess(last[0], last[1], 0);
        last[0] = last[1] = 0;
    }
    if (!burrow)
        return;
    set_burrow_recess(cx, cy, 1);
    last[0] = cx;
    last[1] = cy;
}

static struct PropMeshPart spirit_model[SpiritPartCount];

const struct PropMeshPart *get_spirit_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? spirit_model : NULL;
    checked = true;
    static unsigned char data[256 * 1024];
    // The renderer stores the Spirit Chamber textures after the Beast Den sets.
    if (get_den_mesh() == NULL || !LbFileExists(prepare_file_path(FGrp_FxData, "spirit-pbr.ktx2"))
        || !load_prop_parts("nexus-spirit.dat", "KNSPIR01", data, sizeof(data),
            spirit_model, SpiritPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < SpiritPartCount; ++i)
        if (!spirit_model[i].faces || spirit_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Spirit Chamber with urn niches, soul lantern, biers, soul urns and candles");
    ready = true;
    return spirit_model;
}

static struct PropMeshPart tavern_model[TavernPartCount];

const struct PropMeshPart *get_tavern_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? tavern_model : NULL;
    checked = true;
    static unsigned char data[512 * 1024];
    // The renderer stores the Tavern textures after the Spirit Chamber sets.
    if (get_spirit_mesh() == NULL || !LbFileExists(prepare_file_path(FGrp_FxData, "tavern-pbr.ktx2"))
        || !load_prop_parts("nexus-tavern.dat", "KNTAVR01", data, sizeof(data),
            tavern_model, TavernPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < TavernPartCount; ++i)
        if (!tavern_model[i].faces || tavern_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Tavern with keg hatch walls, bread oven, dining tables, benches, kegs and bread baskets");
    ready = true;
    return tavern_model;
}

static struct PropMeshPart casino_kit_model[CasinoKitPartCount];

const struct PropMeshPart *get_casino_kit_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? casino_kit_model : NULL;
    checked = true;
    static unsigned char data[512 * 1024];
    // The renderer stores the Casino textures after the Tavern sets.
    if (get_tavern_mesh() == NULL || !LbFileExists(prepare_file_path(FGrp_FxData, "casino-pbr.ktx2"))
        || !load_prop_parts("nexus-casino-kit.dat", "KNCASI01", data, sizeof(data),
            casino_kit_model, CasinoKitPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < CasinoKitPartCount; ++i)
        if (!casino_kit_model[i].faces || casino_kit_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Casino with fan arch walls, gaming table, roulette wheel, dice tables, stools, payout chests and coin urns");
    ready = true;
    return casino_kit_model;
}

static struct PropMeshPart temple_model[TemplePartCount];

const struct PropMeshPart *get_temple_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? temple_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "temple-pbr.ktx2"))
        || !load_prop_parts("nexus-temple.dat", "KNTEMP01", data, sizeof(data),
            temple_model, TemplePartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < TemplePartCount; ++i)
        if (!temple_model[i].faces || temple_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Temple with votives and fountains");
    ready = true;
    return temple_model;
}

static struct PropMeshPart scavenger_model[ScavengerPartCount];

const struct PropMeshPart *get_scavenger_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? scavenger_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "scavenger-pbr.ktx2"))
        || !load_prop_parts("nexus-scavenger.dat", "KNSCAV01", data, sizeof(data),
            scavenger_model, ScavengerPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < ScavengerPartCount; ++i)
        if (!scavenger_model[i].faces || scavenger_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Scavenger Room with brass horns and chimes");
    ready = true;
    return scavenger_model;
}

static struct PropMeshPart workshop_model[WorkshopPartCount];

const struct PropMeshPart *get_workshop_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? workshop_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "workshop-pbr.ktx2"))
        || !load_prop_parts("nexus-workshop.dat", "KNWORK01", data, sizeof(data),
            workshop_model, WorkshopPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < WorkshopPartCount; ++i)
        if (!workshop_model[i].faces || workshop_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Workshop with anvils and bellows forges");
    ready = true;
    return workshop_model;
}

static struct PropMeshPart chamber_model[ChamberPartCount];

const struct PropMeshPart *get_chamber_mesh(void)
{
    static TbBool checked, ready;
    if (checked)
        return ready ? chamber_model : NULL;
    checked = true;
    static unsigned char data[384 * 1024];
    if (!dungeon_heart_has_braziers() || !LbFileExists(prepare_file_path(FGrp_FxData, "torture-pbr.ktx2"))
        || !load_prop_parts("nexus-torture.dat", "KNTORT01", data, sizeof(data),
            chamber_model, ChamberPartCount, 0, NULL))
        return NULL;
    for (int i = 0; i < ChamberPartCount; ++i)
        if (!chamber_model[i].faces || chamber_model[i].frames)
            return NULL;
    SYNCLOG("Loaded Nexus Torture Chamber with recessed lifts");
    ready = true;
    return chamber_model;
}

static struct RoomDecorLayout room_decor_layouts[MAX_TILES_X * MAX_TILES_Y];

const struct RoomDecorLayout *room_decor_layout_at(MapSlabCoord x, MapSlabCoord y)
{
    return &room_decor_layouts[get_slab_number(x, y)];
}

TbBool room_decoration_at(MapSubtlCoord x, MapSubtlCoord y)
{
    if (x < 0 || y < 0 || x >= game.map_tiles_x*STL_PER_SLB || y >= game.map_tiles_y*STL_PER_SLB)
        return false;
    const unsigned bit = (y % STL_PER_SLB) * STL_PER_SLB + x % STL_PER_SLB;
    return (room_decor_layout_at(subtile_slab(x), subtile_slab(y))->solid & (1u << bit)) != 0;
}

// Match WallFaceDirection. Decide from the map, never camera visibility or cutaway.
static const signed char facing[4][2] = {{0,-1},{0,1},{-1,0},{1,0}};
static const unsigned short edge_row[4] = {0x007,0x1c0,0x049,0x124};

// Put the bars just outside the cage so even a single interior slab retains
// all nine walking positions. A gate removes the middle bit of its run.
static void plan_prison(struct RoomDecorLayout *plan, int x, int y, const struct Room *room)
{
    plan->part = PrisonPartCount;
    if (prison_cage_slab(x, y))
    {
        if (subtile_slab(room->central_stl_x) == x && subtile_slab(room->central_stl_y) == y)
            plan->part = PrisonHatch;
        // Furnish only corners of a spacious cell. Keep the centre and the
        // approaches to each gateway clear, even with an irregular outline.
        for (int dy = -1; dy <= 1; dy += 2)
        for (int dx = -1; dx <= 1; dx += 2)
        {
            if (prison_cage_slab(x+dx,y) || prison_cage_slab(x,y+dy)
                || !prison_cage_slab(x-dx,y) || !prison_cage_slab(x,y-dy)
                || !prison_cage_slab(x-2*dx,y) || !prison_cage_slab(x,y-2*dy))
                continue;
            const int bit = 4+dx+3*dy;
            plan->solid |= 1u << bit;
            plan->part = dx == dy ? PrisonPallet : PrisonPail;
            plan->x = dx * COORD_PER_STL;
            plan->y = dy * COORD_PER_STL;
            if (plan->part == PrisonPallet)
            {
                plan->solid |= 1u << (bit-dx);
                plan->x /= 2;
            }
            return;
        }
        return;
    }
    for (int side = 0; side < 4; ++side)
    {
        const int dx = facing[side][0], dy = facing[side][1];
        if (!prison_cage_slab(x+dx,y+dy))
            continue;
        plan->bars |= 1u << side;
        // The second bay of each run is open, with further openings every
        // four slabs. An isolated bay gets its own opening.
        const int ax = dy != 0, ay = dx != 0;
        int back = 0;
        while (back < 4 && prison_cage_slab(x+dx-ax*(back+1),y+dy-ay*(back+1))
            && !prison_cage_slab(x-ax*(back+1),y-ay*(back+1)))
            ++back;
        const TbBool end = !prison_cage_slab(x+dx+ax,y+dy+ay) || prison_cage_slab(x+ax,y+ay);
        const int along = ax ? x : y;
        const TbBool gate = back == 1 || (!back && end) || (back == 4 && along % 4 == 0);
        if (gate)
            plan->gates |= 1u << side;
        plan->solid |= edge_row[side] & ~(gate ? 1u << (4+dx+3*dy) : 0);
    }
    for (int i = 0; i < 4; ++i)
    {
        const int dx = (i & 1) ? 1 : -1, dy = (i & 2) ? 1 : -1;
        const int bit = 4+dx+3*dy;
        if (!(plan->solid & (1u << bit)) && prison_cage_slab(x+dx,y+dy))
        {
            plan->corners |= 1u << i;
            plan->solid |= 1u << bit;
        }
    }
}

static struct RoomDecorLayout plan_room_decor(MapSlabCoord x, MapSlabCoord y, const struct SlabMap *slab,
    const struct Room *room, TbBool shelter)
{
    const TbBool lair = slab->kind == SlbT_LAIR;
    const TbBool library = slab->kind == SlbT_LIBRARY;
    const TbBool training = slab->kind == SlbT_TRAINING;
    const TbBool prison = slab->kind == SlbT_PRISON;
    const TbBool chamber = slab->kind == SlbT_TORTURE;
    const TbBool workshop = slab->kind == SlbT_WORKSHOP;
    const TbBool scavenger = slab->kind == SlbT_SCAVENGER;
    const TbBool temple = slab->kind == SlbT_TEMPLE;
    const TbBool graveyard = slab->kind == SlbT_GRAVEYARD;
    const TbBool barracks = slab->kind == SlbT_BARRACKS;
    const TbBool alchemy = slab->kind == SlbT_ALCHEMY_AREA;
    const TbBool arena = slab->kind == SlbT_ARENA;
    const TbBool den = slab->kind == SlbT_BEAST_DEN;
    const TbBool spirit = slab->kind == SlbT_SPIRIT_CHAMBER;
    const TbBool tavern = slab->kind == SlbT_TAVERN;
    const TbBool casino = slab->kind == SlbT_CASINO;
    const SlabKind wall = casino ? SlbT_CASINO_WALL : tavern ? SlbT_TAVERN_WALL : spirit ? SlbT_SPIRIT_CHAMBER_WALL : den ? SlbT_BEAST_DEN_WALL : arena ? SlbT_ARENA_WALL : alchemy ? SlbT_ALCHEMY_WALL : barracks ? SlbT_BARRACKS_WALL : graveyard ? SlbT_GRAVEYARD_WALL : temple ? SlbT_TEMPLE_WALL : scavenger ? SlbT_SCAVENGER_WALL : workshop ? SlbT_WORKSHOP_WALL : chamber ? SlbT_TORTURE_WALL : prison ? SlbT_PRISON_WALL : training ? SlbT_TRAINING_WALL
        : library ? SlbT_LIBRARY_WALL : lair ? SlbT_LAIR_WALL : SlbT_GARDEN_WALL;
    struct RoomDecorLayout plan = {.part = lair ? LairDecorCount : RoostPartCount};
    unsigned edges = 0, exposed = 0;
    int side = 0;
    for (int i = 0; i < 4; ++i)
    {
        const struct SlabMap *next = get_slabmap_block(x+facing[i][0], y+facing[i][1]);
        if (next->room_index == slab->room_index && next->kind == slab->kind)
            continue;
        ++edges;
        exposed |= 1u << i;
        side = i;
        if ((slab_kind_is_fortified_wall(next->kind) || next->kind == wall)
            && slabmap_owner(next) == slabmap_owner(slab))
        {
            plan.solid |= edge_row[i];
            plan.walls |= 1u << i;
            plan.side = i;
        }
    }
    if (slab->kind == SlbT_GUARDPOST)
    {
        // The watch platform stands on the centre slab. Beacons mark the outer
        // corners. Bells and crossbow racks stand at the middle of the outer
        // edges, every third slab. Each piece takes one subtile.
        const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
        // Pennants stand on alternate slabs, like a chequerboard.
        plan.part = ((dx + dy) & 1) == 0 ? GuardPennant : GuardPostPartCount;
        // Keep the outer row clear for a creature's path, except along a wall,
        // where the watch wall panel stands.
        plan.solid = 0;
        for (int i = 0; i < 4; ++i)
            if (plan.walls & (1u << i))
                plan.solid |= edge_row[i];
        if (dx == 0 && dy == 0)
        {
            plan.part = GuardPlatform;
            plan.solid = 0x010;
        }
        else if (edges == 2 && (exposed & 3) && (exposed & 12))
        {
            plan.part = GuardBeacon;
            plan.side = ((exposed & 2) ? 2 : 0) + ((exposed & 8) ? 1 : 0);
            plan.solid |= 1u << (4 + ((exposed & 8) ? 1 : -1) + 3 * ((exposed & 2) ? 1 : -1));
        }
        else if (edges == 1)
        {
            const int along = facing[side][0] ? dy : dx;
            if (along % 3 == 0)
            {
                plan.part = facing[side][1] ? GuardBell : GuardRack;
                plan.side = side;
                plan.solid |= 1u << (4 + facing[side][0] + 3 * facing[side][1]);
            }
        }
        return plan;
    }
    if (casino)
    {
        // The gaming table fills the centre slab where the room surrounds it
        // on all four sides; elsewhere a dice table takes the centre. Dice
        // tables with a stool either side take a row or column of three
        // subtiles on inner slabs an odd step from the centre on both axes.
        // Along straight walls, pairs of stools and dice tables alternate,
        // with every third slab left clear, and coin urns fill walled corners.
        const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
        plan.part = CasinoKitPartCount;
        if (dx == 0 && dy == 0)
        {
            plan.part = edges == 0 ? CasinoKitTable : CasinoKitDice;
            plan.solid |= edges == 0 ? 0x1ff : 0x010;
        }
        else if (edges == 0 && (dx & 1) && (dy & 1))
        {
            plan.part = CasinoKitDice;
            plan.side = (x + y) & 1;
            plan.solid |= plan.side ? 0x092 : 0x038;
        }
        else if (edges == 1 && plan.walls)
        {
            const int along = facing[side][0] ? dy : dx;
            const int phase = ((along % 3) + 3) % 3;
            if (phase != 2)
                plan.part = phase == 0 ? CasinoKitStool : CasinoKitDice;
            plan.side = side;
        }
        else if (edges == 2 && (plan.walls & 3) && (plan.walls & 12))
        {
            // side holds the corner: bit 0 east, bit 1 south.
            plan.part = CasinoKitUrn;
            plan.side = ((plan.walls & 2) ? 2 : 0) + ((plan.walls & 8) ? 1 : 0);
        }
        return plan;
    }
    if (tavern)
    {
        // The bread oven fills the centre slab, where the room surrounds it on
        // all four sides, so it never cuts a narrow room in two. Dining tables
        // with their stools take a plus of five subtiles on inner slabs an odd
        // step from it on both axes, leaving the corner subtiles free.
        // Benches and kegs back onto straight walls, with every third slab
        // left clear, and bread baskets fill walled inside corners. Food only
        // appears on subtiles these leave free.
        const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
        plan.part = TavernPartCount;
        if (dx == 0 && dy == 0 && edges == 0)
        {
            plan.part = TavernBakeOven;
            plan.solid |= 0x1ff;
        }
        else if (edges == 0 && (dx & 1) && (dy & 1))
        {
            plan.part = TavernDiningTable;
            plan.solid |= 0x0ba;
        }
        else if (edges == 1 && plan.walls)
        {
            const int along = facing[side][0] ? dy : dx;
            const int phase = ((along % 3) + 3) % 3;
            if (phase != 2)
                plan.part = phase == 0 ? TavernBench : TavernKeg;
            plan.side = side;
        }
        else if (edges == 2 && (plan.walls & 3) && (plan.walls & 12))
        {
            // side holds the corner: bit 0 east, bit 1 south.
            plan.part = TavernBasket;
            plan.side = ((plan.walls & 2) ? 2 : 0) + ((plan.walls & 8) ? 1 : 0);
        }
        return plan;
    }
    if (spirit)
    {
        // The soul lantern stands on the centre slab's middle subtile. Biers
        // and soul urns back onto straight walls, with every third slab left
        // clear, and candles fill walled inside corners.
        const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
        plan.part = SpiritPartCount;
        if (dx == 0 && dy == 0)
        {
            plan.part = SpiritLantern;
            plan.solid |= 0x010;
        }
        else if (edges == 1 && plan.walls)
        {
            const int along = facing[side][0] ? dy : dx;
            const int phase = ((along % 3) + 3) % 3;
            if (phase != 2)
                plan.part = phase == 0 ? SpiritBier : SpiritUrn;
            plan.side = side;
        }
        else if (edges == 2 && (plan.walls & 3) && (plan.walls & 12))
        {
            // side holds the corner: bit 0 east, bit 1 south.
            plan.part = SpiritCandles;
            plan.side = ((plan.walls & 2) ? 2 : 0) + ((plan.walls & 8) ? 1 : 0);
        }
        return plan;
    }
    if (den)
    {
        // The burrow takes the centre slab, where recruits climb out. Its
        // tusk boulders take the corner subtiles and the mouth the middle one;
        // the four sides stay open. Troughs and scratching posts back onto
        // straight walls, and nests fill walled inside corners.
        const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
        plan.part = DenPartCount;
        if (dx == 0 && dy == 0 && den_burrow_at(room->central_stl_x, room->central_stl_y))
        {
            plan.part = DenBurrow;
            plan.solid = 0x155;
        }
        else if (edges == 1 && plan.walls)
        {
            const int along = facing[side][0] ? dy : dx;
            const int phase = ((along % 3) + 3) % 3;
            if (phase != 2)
                plan.part = phase == 0 ? DenTrough : DenScratchPost;
            plan.side = side;
        }
        else if (edges == 2 && (plan.walls & 3) && (plan.walls & 12))
        {
            // side holds the corner: bit 0 east, bit 1 south.
            plan.part = DenNest;
            plan.side = ((plan.walls & 2) ? 2 : 0) + ((plan.walls & 8) ? 1 : 0);
        }
        return plan;
    }
    if (arena)
    {
        // The pit and its stairs stay clear for training. On the rim, bleachers,
        // gongs and starting gates back onto straight walls, and victory cups
        // fill walled inside corners.
        plan.part = ArenaPartCount;
        for (int i = 0; i < STL_PER_SLB * STL_PER_SLB; ++i)
            if (get_map_block_at(slab_subtile(x, i % STL_PER_SLB), slab_subtile(y, i / STL_PER_SLB))->floor_recess != 0)
            {
                plan.solid = 0;
                return plan;
            }
        const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
        const TbBool complete = arena_slab_role(x, y) != ArenaSlab_None;
        if (edges == 1 && plan.walls)
        {
            static const unsigned char rhythm[4] = {ArenaBleachers, ArenaGong, ArenaBleachers, ArenaStartGate};
            const int along = facing[side][0] ? dy : dx;
            // A complete Arena seats its audience all round, with the gong
            // in the middle of the north side.
            plan.part = complete ? (side == 0 && along == 0 ? ArenaGong : ArenaBleachers)
                : rhythm[((along % 4) + 4) % 4];
            plan.side = side;
        }
        else if (edges == 2 && (plan.walls & 3) && (plan.walls & 12))
        {
            // side holds the corner: bit 0 east, bit 1 south.
            plan.part = ArenaCup;
            plan.side = ((plan.walls & 2) ? 2 : 0) + ((plan.walls & 8) ? 1 : 0);
        }
        return plan;
    }
    if (alchemy)
    {
        // The cauldron stands on the centre slab. Benches and potion racks back
        // onto straight walls, and mortars fill walled inside corners. Open
        // approaches stay clear. Larger labs get mortars and racks on the
        // diagonals of the inner ring.
        const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
        plan.part = AlchemyPartCount;
        if (dx == 0 && dy == 0)
        {
            plan.part = AlchemyCauldron;
            plan.solid |= !edges && room->slabs_count >= 9 && slab_is_area_inner_fill(x,y) ? 0x0ba : 0x010;
        }
        else if (!edges && abs(dx) == 1 && abs(dy) == 1 && room->slabs_count >= 25)
        {
            plan.part = dx == dy ? AlchemyMortar : AlchemyRack;
            plan.side = 0;
            plan.solid |= 0x010;
        }
        else if (edges == 1 && plan.walls)
        {
            const int along = facing[side][0] ? dy : dx;
            const int phase = ((along % 4) + 4) % 4;
            if (phase == 0)
                plan.part = AlchemyBench;
            else if (phase == 1)
                plan.part = AlchemyRack;
            plan.side = side;
        }
        else if (edges == 2 && (plan.walls & 3) && (plan.walls & 12))
        {
            // side holds the corner: bit 0 east, bit 1 south.
            plan.part = AlchemyMortar;
            plan.side = ((plan.walls & 2) ? 2 : 0) + ((plan.walls & 8) ? 1 : 0);
        }
        return plan;
    }
    if (barracks)
    {
        // The muster floor stays open. Furniture never blocks a doorway
        // or the centre row of an open approach.
        const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
        plan.part = BarracksPartCount;
        if (!edges && room->slabs_count >= 9 && slab_is_area_inner_fill(x,y))
        {
            if (dx == 0 && dy == 0)
            {
                // The hex table covers the centre and its four neighbours.
                plan.part = BarracksTable;
                plan.solid = 0x0ba;
            }
            else if (abs(dx) == 1 && abs(dy) == 1 && room->slabs_count >= 25)
            {
                plan.part = dx == dy ? BarracksChest : BarracksStandard;
                plan.side = (dy < 0) ? 0 : 1;
                plan.solid |= 0x010;
            }
        }
        else if (edges == 1 && plan.walls)
        {
            // Racks and chests stand in the reserved row in front of a wall.
            const int along = facing[side][0] ? dy : dx;
            const int phase = ((along % 4) + 4) % 4;
            if (phase == 0 || phase == 2)
                plan.part = BarracksRack;
            else if (phase == 1)
                plan.part = BarracksChest;
            plan.side = side;
        }
        return plan;
    }
    if (graveyard)
    {
        const int dx = x-subtile_slab(room->central_stl_x), dy = y-subtile_slab(room->central_stl_y);
        // Every slab has a plot. Reserve the large pieces only within a
        // complete block of graves, where carriers can walk round both ends.
        plan.part = ((x*17+y*7+x*y)%5 < 2) ? GraveyardBroken : GraveyardStone;
        plan.solid |= 0x010;
        if (!edges && room->slabs_count >= 9 && slab_is_area_inner_fill(x,y))
        {
            if (dx == 0 && dy == 0)
            {
                plan.part = GraveyardVault;
                plan.solid = 0x1ff;
            }
            else if (abs(dx)==1 && abs(dy)==1)
            {
                plan.part = GraveyardTomb;
                plan.solid |= 0x092;
            }
        }
        else if (edges == 1 && !plan.walls && room->slabs_count >= 16
            && abs(facing[side][0] ? dy : dx)==1)
        {
            // Short rails flank the opening. Leave doorways and the main approach clear.
            const struct SlabMap *next = get_slabmap_block(x+facing[side][0],y+facing[side][1]);
            if (next->kind == SlbT_CLAIMED || next->kind == SlbT_PATH)
            {
                plan.bars = 1u << side;
                plan.side = side;
                plan.solid |= edge_row[side];
            }
        }
        return plan;
    }
    if (temple)
    {
        plan.part = TemplePartCount;
        // Never obstruct a sacrifice centre or a summoning destination.
        if (subtile_has_sacrificial_on_top(slab_subtile_center(x), slab_subtile_center(y)))
        {
            plan.solid = plan.walls = 0;
            return plan;
        }
        if ((exposed & 3) && (exposed & 12) && edges == 2)
        {
            // A central statue between a fountain and the corner post
            // seals the prayer aisle. Use the free edge or the wall relief.
            if (exposed == plan.walls)
                return plan;
            plan.part = TempleStatue;
            plan.side = (exposed & 2) ? 1 : 0;
            const unsigned open = exposed & ~plan.walls;
            const int dx = (open & 4) ? -1 : (open & 8) ? 1 : 0;
            const int dy = (open & 1) ? -1 : (open & 2) ? 1 : 0;
            plan.x = COORD_PER_STL*dx;
            plan.y = COORD_PER_STL*dy;
            plan.solid |= 1u << (4+dx+3*dy);
        }
        else if (edges == 1 && room->slabs_count >= 16)
        {
            const int dx = facing[side][0], dy = facing[side][1];
            const int along = dx ? y-subtile_slab(room->central_stl_y) : x-subtile_slab(room->central_stl_x);
            plan.side = side;
            if (plan.walls && !along)
            {
                // The offering table occupies the same outer row as its backdrop.
                plan.part = TempleAltar;
                plan.x = 194*dx;
                plan.y = 194*dy;
            }
            else if (!plan.walls && abs(along) == 1)
            {
                // Leave the centre of each open approach clear.
                plan.part = (along > 0) == (side < 2) ? TempleFont : TempleCenser;
                plan.x = COORD_PER_STL*dx;
                plan.y = COORD_PER_STL*dy;
                plan.solid |= 1u << (4+dx+3*dy);
            }
        }
        return plan;
    }
    if (scavenger)
    {
        // Scavengers roam the room. Keep a clear aisle across the spiral,
        // and require a complete ring of floor around every instrument.
        const int cx = subtile_slab(room->central_stl_x), cy = subtile_slab(room->central_stl_y);
        const int dx = x-cx, dy = y-cy;
        plan.part = ScavengerPlain;
        if (edges || abs(dx)>1 || abs(dy)>1)
            return plan;
        for (int j=-1; j<=1; j+=2)
        for (int i=-1; i<=1; i+=2)
            if (get_slabmap_block(x+i,y+j)->room_index != slab->room_index)
                return plan;
        if (dx == 0 && dy == 0)
        {
            // A compact 3x3 has only one interior cell.
            plan.part = ScavengerHorns;
            if (cy >= 2 && get_slabmap_block(cx,cy-2)->room_index == slab->room_index
                && get_slabmap_block(cx-1,cy-2)->room_index == slab->room_index
                && get_slabmap_block(cx+1,cy-2)->room_index == slab->room_index)
                plan.part = ScavengerSpiral;
        }
        else if (dy == -1)
            plan.part = dx == 0 ? ScavengerHorns : ScavengerChimes;
        else if (dx != 0)
            plan.part = dy == 0 ? ScavengerBasin : ScavengerSeat;
        else
            plan.part = ScavengerInlay;
        if (plan.part == ScavengerHorns || plan.part == ScavengerChimes)
            plan.solid |= 0x038;
        else if (plan.part == ScavengerBasin || plan.part == ScavengerSeat)
            plan.solid |= 0x010;
        return plan;
    }
    if (workshop)
    {
        // Wall-mounted benches occupy the outer row. The work cells are
        // native equipment objects, including when a room changes shape.
        plan.part = edges == 1 && plan.walls && (facing[side][0] ? y : x) % 2 == 0
            ? WorkshopTools : WorkshopFirebox;
        return plan;
    }
    if (chamber)
    {
        plan.part = ChamberPartCount;
        // Only furnish the outer row. Native station centres remain navigable.
        if (edges == 1 && plan.walls && (facing[side][0] ? y : x) % 2 == 0)
        {
            plan.part = ChamberBench;
            plan.x = 218*facing[side][0];
            plan.y = 218*facing[side][1];
        }
        else if (edges == 2 && room->slabs_count >= 9)
        {
            const int dx = (get_slabmap_block(x+1,y)->room_index != slab->room_index)
                - (get_slabmap_block(x-1,y)->room_index != slab->room_index);
            const int dy = (get_slabmap_block(x,y+1)->room_index != slab->room_index)
                - (get_slabmap_block(x,y-1)->room_index != slab->room_index);
            if (dx && dy)
            {
                plan.part = ChamberCoals;
                plan.x = dx * (plan.walls & 12 ? 0 : COORD_PER_STL);
                plan.y = dy * (plan.walls & 3 ? 0 : COORD_PER_STL);
                plan.solid |= 1u << (4 + plan.x/COORD_PER_STL + 3*(plan.y/COORD_PER_STL));
            }
        }
        return plan;
    }
    if (prison)
    {
        plan_prison(&plan, x, y, room);
        return plan;
    }
    if (training)
    {
        // Fit racks only in a straight bay, inside its solid padded wall strip.
        const int along = facing[side][0] ? y : x;
        plan.part = edges == 1 && plan.walls && along % 2 == 0 ? TrainingRack : TrainingPartCount;
        return plan;
    }
    if (library)
    {
        plan.part = LibraryPartCount;
        return plan;
    }
    if (lair)
    {
        // Alternate the lamp niche with a table. Both stay on the wall strip,
        // leaving the centre free for the resident's own lair totem.
        if (edges == 1 && plan.walls && ((facing[side][0] ? y : x) % 2 == 0))
        {
            plan.part = LairTable;
            plan.scale = .76f;
            plan.x = 205 * facing[side][0];
            plan.y = 205 * facing[side][1];
        }
        return plan;
    }
    // Fit the coop and ramp in a two-by-two footprint, facing into the room.
    // Avoid filling the last route through a tiny pen or an enclosed corner.
    if (shelter && room->slabs_count >= 4 && !(plan.walls & (plan.walls-1)))
    {
        if (!plan.walls)
            plan.side = side;
        const int dx = facing[plan.side][0], dy = facing[plan.side][1];
        const int lateral = dx ? (y & 1 ? 1 : -1) : (x & 1 ? 1 : -1);
        plan.part = RoostCoop;
        plan.scale = .61f;
        plan.x = 128 * (dx ? -dx : lateral);
        plan.y = 128 * (dy ? -dy : lateral);
        plan.solid |= (plan.x < 0 ? 0x01b : 0x036) << (plan.y > 0 ? 3 : 0);
    }
    else if (edges == 1)
    {
        const int dx = facing[side][0], dy = facing[side][1];
        const int variant = (dx ? y : x) % 5;
        plan.side = side;
        if (plan.walls && (variant == 0 || variant == 2 || variant == 3))
        {
            plan.part = variant == 3 ? RoostLadder : variant == 2 ? RoostBasket : RoostTrough;
            plan.scale = variant == 0 ? .63f : .83f;
            plan.solid |= 1u << 4;
        }
        else if (!plan.walls && (variant == 0 || variant == 3))
        {
            // Keep an opening at one end of the gate or nest.
            plan.part = variant ? RoostNest : RoostGate;
            plan.scale = variant ? .49f : .84f;
            plan.x = dx*256 - (variant ? 0 : dy*128);
            plan.y = dy*256 + (variant ? 0 : dx*128);
            const int bit = 4+dx+3*dy;
            plan.solid |= 1u << bit;
            if (!variant)
                plan.solid |= 1u << (bit-dy+3*dx);
        }
    }
    return plan;
}

enum RoomFixture { RoomFixture_None, RoomFixture_ArchivesStudy, RoomFixture_PenShelter };
static unsigned char room_fixtures[MAX_TILES_X * MAX_TILES_Y];

TbBool refresh_room_fixture_locations(void)
{
    static unsigned char fixtures[MAX_TILES_X * MAX_TILES_Y];
    memset(fixtures, 0, sizeof(fixtures));
    const TbBool graveyard = get_graveyard_mesh() != NULL;
    const TbBool barracks = get_barracks_mesh() != NULL;
    const TbBool guardpost = get_guardpost_mesh() != NULL;
    const TbBool alchemy = get_alchemy_mesh() != NULL;
    const TbBool arena = get_arena_mesh() != NULL;
    const TbBool den = get_den_mesh() != NULL;
    const TbBool spirit = get_spirit_mesh() != NULL;
    const TbBool tavern = get_tavern_mesh() != NULL;
    const TbBool casino = get_casino_kit_mesh() != NULL;
    const TbBool temple = get_temple_mesh() != NULL;
    const TbBool scavenger = get_scavenger_mesh() != NULL;
    const TbBool workshop = get_workshop_mesh() != NULL;
    const TbBool chamber = get_chamber_mesh() != NULL;
    const TbBool prison = get_prison_mesh() != NULL;
    const TbBool training = get_training_mesh() != NULL;
    const TbBool library = get_library_mesh() != NULL;
    const TbBool has_study = library || get_archives_decor_mesh() != NULL;
    unsigned short studies[ROOMS_COUNT] = {0};
    const TbBool has_shelter = get_lair_and_pen_mesh(NULL) != NULL;
    const TbBool roost = has_shelter && get_roost_mesh() != NULL;
    const TbBool lair = has_shelter && get_lair_decor_mesh() != NULL;
    TbBool moved = false;
    TbBool coop_placed[ROOMS_COUNT] = {false};
    // Scan whole rooms in map order so moving the camera cannot move the furniture.
    for (int y = 0; y < game.map_tiles_y; ++y)
    for (int x = 0; x < game.map_tiles_x; ++x)
    {
        const SlabCodedCoords start = get_slab_number(x, y);
        const struct SlabMap *slab = get_slabmap_direct(start);
        struct RoomDecorLayout plan = {.part = RoostPartCount};
        if (((lair && slab->kind == SlbT_LAIR) || (library && slab->kind == SlbT_LIBRARY)
            || (training && slab->kind == SlbT_TRAINING) || (prison && slab->kind == SlbT_PRISON)
            || (graveyard && slab->kind == SlbT_GRAVEYARD)
            || (barracks && slab->kind == SlbT_BARRACKS)
            || (guardpost && slab->kind == SlbT_GUARDPOST)
            || (alchemy && slab->kind == SlbT_ALCHEMY_AREA)
            || (arena && slab->kind == SlbT_ARENA)
            || (den && slab->kind == SlbT_BEAST_DEN)
            || (spirit && slab->kind == SlbT_SPIRIT_CHAMBER)
            || (tavern && slab->kind == SlbT_TAVERN)
            || (casino && slab->kind == SlbT_CASINO)
            || (temple && slab->kind == SlbT_TEMPLE)
            || (scavenger && slab->kind == SlbT_SCAVENGER)
            || (workshop && slab->kind == SlbT_WORKSHOP) || (chamber && slab->kind == SlbT_TORTURE)) && slab->room_index != 0)
        {
            const struct Room *room = room_get(slab->room_index);
            if (room_exists(room))
            {
                plan = plan_room_decor(x, y, slab, room, false);
                // The 3x3 fit scan below marks centres a row ahead of this pass.
                if (library && fixtures[start] == RoomFixture_ArchivesStudy)
                {
                    const unsigned index = studies[room->index]++;
                    plan.part = index % 4 == 1 ? LibraryGlobe : LibraryDesk;
                    plan.side = (index / 2) % 2;
                    // Rotate the centre row and the stool together by one quarter-turn.
                    plan.solid |= plan.part == LibraryGlobe ? 0x010 : plan.side ? 0x09a : 0x0b8;
                }
            }
        }
        if (has_shelter && slab->kind == SlbT_GARDEN && slab->room_index != 0)
        {
            const struct Room *room = room_get(slab->room_index);
            if (room_exists(room))
            {
                if (roost)
                {
                    // A fully walled room usually starts at a corner. Keep looking
                    // for a suitable bay if the coop would seal that corner.
                    plan = plan_room_decor(x, y, slab, room, !coop_placed[room->index]);
                    if (plan.part == RoostCoop)
                    {
                        fixtures[start] = RoomFixture_PenShelter;
                        coop_placed[room->index] = true;
                    }
                }
                else if (room->slabs_list == start)
                    fixtures[start] = RoomFixture_PenShelter;
            }
        }
        moved |= room_decor_layouts[start].solid != plan.solid;
        room_decor_layouts[start] = plan;
        if (!has_study || slab->kind != SlbT_LIBRARY || slab->room_index == 0
            || x + 2 >= game.map_tiles_x || y + 2 >= game.map_tiles_y)
            continue;
        TbBool fits = true;
        for (int dy = 0; dy < 3 && fits; ++dy)
        for (int dx = 0; dx < 3; ++dx)
        {
            const SlabCodedCoords tile = get_slab_number(x + dx, y + dy);
            // Study areas may share their edges. Leave one clear slab between centres.
            if (fixtures[tile] == RoomFixture_ArchivesStudy || get_slabmap_direct(tile)->room_index != slab->room_index)
            {
                fits = false;
                break;
            }
        }
        // A later expansion can turn a shelf bay into an interior study.
        // Do not put the new desk or its stool through an existing pile.
        if (fits && library && thing_exists(find_base_thing_on_mapwho(TCls_Object, ObjMdl_ArchivesClutter,
                slab_subtile_center(x+1), slab_subtile_center(y+1))))
            fits = false;
        if (fits)
            fixtures[get_slab_number(x + 1, y + 1)] = RoomFixture_ArchivesStudy;
    }
    const TbBool changed = memcmp(room_fixtures, fixtures, sizeof(fixtures)) != 0;
    memcpy(room_fixtures, fixtures, sizeof(fixtures));
    return moved || changed;
}

TbBool archives_study_at(MapSlabCoord x, MapSlabCoord y)
{
    return room_fixtures[get_slab_number(x, y)] == RoomFixture_ArchivesStudy;
}

TbBool pen_shelter_at(MapSlabCoord x, MapSlabCoord y)
{
    return room_fixtures[get_slab_number(x, y)] == RoomFixture_PenShelter;
}

static const struct Room *scenery_central_room_at(const struct SlabMap *slab, MapSubtlCoord x, MapSubtlCoord y)
{
    const struct Room *room = room_get(slab->room_index);
    if (!room_exists(room) || (room->slabs_count != 1 && room->slabs_count != 9))
        return NULL;
    const int radius = room->slabs_count == 9 ? 1 : 0;
    if (abs(x - room->central_stl_x) > radius || abs(y - room->central_stl_y) > radius)
        return NULL;
    return room;
}

static TbBool gateway_core_at(MapSubtlCoord x, MapSubtlCoord y)
{
    const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    if (slab->kind != SlbT_ENTRANCE)
        return false;
    const struct Room *room = scenery_central_room_at(slab, x, y);
    if (room == NULL || room->kind != RoK_ENTRANCE || get_gateway_mesh() == NULL)
        return false;

    const MapSubtlCoord cx = room->central_stl_x, cy = room->central_stl_y;
    const int radius = room->slabs_count == 9 ? 4 : 1;
    if (cx % STL_PER_SLB != 1 || cy % STL_PER_SLB != 1 || cx - radius < 1 || cy - radius < 1
        || cx + radius + 1 >= game.map_subtiles_x || cy + radius + 1 >= game.map_subtiles_y)
        return false;
    for (MapSubtlCoord sy = cy - radius; sy <= cy + radius; sy += STL_PER_SLB)
    for (MapSubtlCoord sx = cx - radius; sx <= cx + radius; sx += STL_PER_SLB)
    {
        const struct SlabMap *tile = get_slabmap_for_subtile(sx, sy);
        if (tile->kind != SlbT_ENTRANCE || tile->room_index != room->index)
            return false;
    }
    return true;
}

TbBool dungeon_heart_has_braziers(void)
{
    static TbBool checked, enabled;
    if (!checked)
    {
        enabled = LbFileExists(prepare_file_path(FGrp_FxData, "corridor-v2.flag"))
            && LbFileExists(prepare_file_path(FGrp_FxData, "heart-v1.flag"))
            && LbFileExists(prepare_file_path(FGrp_FxData, "heart-fittings.dat"));
        checked = true;
    }
    return enabled;
}

TbBool dungeon_heart_core_at(MapSubtlCoord x, MapSubtlCoord y)
{
    const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    if (slab->kind != SlbT_DUNGHEART || scenery_central_room_at(slab, x, y) == NULL)
        return false;
    struct HeartMeshGrid grid;
    return heart_mesh_grid_at(x, y, &grid);
}

static TbBool room_object_at(ThingModel model, MapSubtlCoord x, MapSubtlCoord y)
{
    const struct Thing *thing = find_base_thing_on_mapwho(TCls_Object, model, x, y);
    return !thing_is_invalid(thing) && !(thing->rendering_flags & TRF_Invisible);
}

static TbBool modeled_room_object_at(enum WftoProp mesh, ThingModel model, MapSubtlCoord x, MapSubtlCoord y)
{
    const struct PropMeshPart *props = get_wfto_props();
    return props != NULL && props[mesh].faces != 0 && room_object_at(model, x, y);
}

enum SceneryPassage scenery_mesh_passage_at(MapSubtlCoord x, MapSubtlCoord y)
{
    const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    if (slab->kind == SlbT_DUNGHEART)
    {
        struct HeartMeshGrid grid;
        if (heart_mesh_grid_at(x, y, &grid) && (scenery_central_room_at(slab, x, y) != NULL
            || (grid.divisor == 1 && heart_post_subtiles[y - coord_subtile(grid.y)][x - coord_subtile(grid.x)])))
            return SceneryPassage_Solid;
    }
    if (slab->kind == SlbT_ENTRANCE && gateway_core_at(x, y))
        return SceneryPassage_Portal;
    if (slab->kind == SlbT_LIBRARY && x % STL_PER_SLB == 1 && y % STL_PER_SLB == 1
        && archives_study_at(subtile_slab(x), subtile_slab(y)))
        return SceneryPassage_Solid;
    // The burrow is marked as decoration too, so no bed is laid in it.
    if (slab->kind == SlbT_BEAST_DEN && den_burrow_at(x, y))
        return SceneryPassage_Portal;
    if (room_decoration_at(x, y))
        return SceneryPassage_Solid;
    if (slab->kind == SlbT_ARENA && arena_gate_blocks_subtile(x, y))
        return SceneryPassage_Solid;
    if (slab->kind == SlbT_GARDEN && x % STL_PER_SLB == 1 && y % STL_PER_SLB == 1
        && pen_shelter_at(subtile_slab(x), subtile_slab(y)))
        return SceneryPassage_Solid;
    TbBool occupied;
    switch (slab->kind)
    {
    case SlbT_LIBRARY:
        occupied = get_library_mesh() != NULL && room_object_at(ObjMdl_ArchivesClutter, x, y);
        break;
    case SlbT_TRAINING:
        occupied = room_object_at(ObjMdl_TrainingPost, x, y);
        break;
    case SlbT_WORKSHOP:
        occupied = room_object_at(ObjMdl_WorkshopMachine, x, y) || room_object_at(ObjMdl_Anvil, x, y);
        if (!occupied && get_workshop_mesh())
        {
            const struct Thing *box = find_base_thing_on_mapwho(TCls_Object, 0, x, y);
            occupied = thing_exists(box) && thing_is_workshop_crate(box)
                && !(box->rendering_flags & TRF_Invisible) && box->owner == slabmap_owner(slab);
        }
        break;
    case SlbT_PRISON:
        // Native perimeter bars are hidden once the room has an inner cage.
        occupied = get_prison_mesh() ? room_object_at(ObjMdl_PrisonBar, x, y)
            && !room_has_prison_cage(room_get(slab->room_index))
            : modeled_room_object_at(WftoPrisonBars, ObjMdl_PrisonBar, x, y);
        break;
    case SlbT_GRAVEYARD:
        occupied = !get_graveyard_mesh() && modeled_room_object_at(WftoCrypt, ObjMdl_Gravestone, x, y);
        break;
    case SlbT_TORTURE:
        // The chamber layout replaces perimeter spikes with wall furniture.
        occupied = !get_chamber_mesh() && modeled_room_object_at(WftoTorture, ObjMdl_TortureSpike, x, y);
        break;
    case SlbT_TEMPLE:
        if (get_temple_mesh())
            return SceneryPassage_Open;
        // fall through
    case SlbT_GARDEN:
        occupied = modeled_room_object_at(WftoAltar, ObjMdl_StatueLit, x, y);
        break;
    default:
        occupied = false;
        break;
    }
    return occupied ? SceneryPassage_Solid : SceneryPassage_Open;
}

const struct PropMeshPart *get_archives_decor_mesh(void)
{
    static TbBool checked, ready;
    static unsigned char data[192 * 1024];
    static struct PropMeshPart parts[ArchivesDecorParts];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("archives-decor.dat", "KNWARCH1", data, sizeof(data),
            parts, ArchivesDecorParts, 0, NULL) && parts[ArchivesStudy].faces != 0;
        if (ready)
            SYNCLOG("Loaded WFTO Archives study and clutter");
    }
    return ready ? parts : NULL;
}

const struct PropMeshPart *get_foundry_decor_mesh(void)
{
    static TbBool checked, ready;
    static unsigned char data[128 * 1024];
    static struct PropMeshPart parts[FoundryDecorParts];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("foundry-decor.dat", "KNWFRY01", data, sizeof(data), parts, FoundryDecorParts, 0, NULL);
        if (ready)
            SYNCLOG("Loaded WFTO Foundry table and clutter");
    }
    return ready ? parts : NULL;
}

const struct PropMeshPart *get_wfto_props(void)
{
    static TbBool checked, ready;
    static unsigned char data[2 * 1024 * 1024];
    static struct PropMeshPart parts[WftoPropCount];
    if (!checked)
    {
        checked = true;
        ready = load_prop_parts("wfto-props.dat", "KNWPROP1", data, sizeof(data), parts, WftoPropCount, 0, NULL);
        if (ready)
            SYNCLOG("Loaded WFTO world props, food and defences");
    }
    return ready ? parts : NULL;
}

TbBool archives_floor_replaced_at(MapSubtlCoord x, MapSubtlCoord y)
{
    if (get_slabmap_for_subtile(x, y)->kind != SlbT_LIBRARY)
        return false;
    // Stock desks and corner pillars rise to four and five subtiles respectively.
    const MapCoord height = get_map_floor_height(get_map_block_at(x, y));
    return (height == 4 * COORD_PER_STL || height == 5 * COORD_PER_STL)
        && (get_library_mesh() != NULL || get_archives_decor_mesh() != NULL);
}

TbBool scenery_mesh_floor_at(MapCoord x, MapCoord y, MapCoord *height)
{
    if (archives_floor_replaced_at(coord_subtile(x), coord_subtile(y)) || gateway_core_at(coord_subtile(x), coord_subtile(y)))
    {
        *height = COORD_PER_STL;
        return true;
    }
    struct HeartMeshGrid grid;
    if (!heart_mesh_grid_at(coord_subtile(x), coord_subtile(y), &grid))
        return false;
    *height = sample_heart_surface(&grid, x, y);
    return true;
}

TbBool scenery_mesh_floor_in_subtile(MapSubtlCoord stl_x, MapSubtlCoord stl_y,
    MapCoord x0, MapCoord y0, MapCoord x1, MapCoord y1, MapCoord *height)
{
    if (archives_floor_replaced_at(stl_x, stl_y) || gateway_core_at(stl_x, stl_y))
    {
        *height = COORD_PER_STL;
        return true;
    }
    struct HeartMeshGrid grid;
    if (!heart_mesh_grid_at(stl_x, stl_y, &grid))
        return false;

    x0 = max(x0, subtile_coord(stl_x, 0));
    y0 = max(y0, subtile_coord(stl_y, 0));
    x1 = min(x1, subtile_coord(stl_x, COORD_PER_STL - 1));
    y1 = min(y1, subtile_coord(stl_y, COORD_PER_STL - 1));
    if (x0 > x1 || y0 > y1)
        return false;
    *height = 0;
    // A bilinear patch reaches its maximum at a corner of the clipped patch.
    // Check the rectangle edges and all sample lines through the creature's footprint.
    for (MapCoord y = y0;; y = min(y1, y + grid.spacing - (y - grid.y) % grid.spacing))
    {
        for (MapCoord x = x0;; x = min(x1, x + grid.spacing - (x - grid.x) % grid.spacing))
        {
            const MapCoord sample = sample_heart_surface(&grid, x, y);
            *height = max(*height, sample);
            if (x == x1)
                break;
        }
        if (y == y1)
            break;
    }
    return true;
}
