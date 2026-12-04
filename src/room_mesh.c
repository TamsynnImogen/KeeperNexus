/******************************************************************************/
/** Scenery mesh loading and Dungeon Heart terrain collision. */
#include "pre_inc.h"
#include "room_mesh.h"
#include <limits.h>
#include "bflib_dernc.h"
#include "config.h"
#include "game_legacy.h"
#include "map_columns.h"
#include "map_data.h"
#include "room_data.h"
#include "slab_data.h"
#include "thing_list.h"
#include "thing_objects.h"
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
        static unsigned char data[256 * 1024];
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
            SYNCLOG("Loaded Heart of Gold with %u authored beating poses", model[HeartPartCount - 1].frames);
        }
    }
    return ready ? model : NULL;
}

const struct PropMeshPart *get_gateway_mesh(void)
{
    static TbBool checked, ready;
    static struct PropMeshPart model[GatewayPartCount];
    if (!checked)
    {
        checked = true;
        static unsigned char data[256 * 1024];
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

enum RoomFixture { RoomFixture_None, RoomFixture_ArchivesStudy, RoomFixture_PenShelter };
static unsigned char room_fixtures[MAX_TILES_X * MAX_TILES_Y];

TbBool refresh_room_fixture_locations(void)
{
    static unsigned char fixtures[MAX_TILES_X * MAX_TILES_Y];
    memset(fixtures, 0, sizeof(fixtures));
    const TbBool has_study = get_archives_decor_mesh() != NULL;
    const TbBool has_shelter = get_lair_and_pen_mesh(NULL) != NULL;
    // Scan whole rooms in map order so moving the camera cannot move the furniture.
    for (int y = 0; y < game.map_tiles_y; ++y)
    for (int x = 0; x < game.map_tiles_x; ++x)
    {
        const SlabCodedCoords start = get_slab_number(x, y);
        const struct SlabMap *slab = get_slabmap_direct(start);
        if (has_shelter && slab->kind == SlbT_GARDEN && slab->room_index != 0)
        {
            const struct Room *room = room_get(slab->room_index);
            if (room_exists(room) && room->slabs_list == start)
                fixtures[start] = RoomFixture_PenShelter;
        }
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
        if (fits)
            fixtures[get_slab_number(x + 1, y + 1)] = RoomFixture_ArchivesStudy;
    }
    const TbBool changed = memcmp(room_fixtures, fixtures, sizeof(fixtures)) != 0;
    memcpy(room_fixtures, fixtures, sizeof(fixtures));
    return changed;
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
    if (slab->kind == SlbT_GARDEN && x % STL_PER_SLB == 1 && y % STL_PER_SLB == 1
        && pen_shelter_at(subtile_slab(x), subtile_slab(y)))
        return SceneryPassage_Solid;
    TbBool occupied;
    switch (slab->kind)
    {
    case SlbT_TRAINING:
        occupied = room_object_at(ObjMdl_TrainingPost, x, y);
        break;
    case SlbT_WORKSHOP:
        occupied = room_object_at(ObjMdl_WorkshopMachine, x, y) || room_object_at(ObjMdl_Anvil, x, y);
        break;
    case SlbT_PRISON:
        occupied = modeled_room_object_at(WftoPrisonBars, ObjMdl_PrisonBar, x, y);
        break;
    case SlbT_GRAVEYARD:
        occupied = modeled_room_object_at(WftoCrypt, ObjMdl_Gravestone, x, y);
        break;
    case SlbT_TORTURE:
        occupied = modeled_room_object_at(WftoTorture, ObjMdl_TortureSpike, x, y);
        break;
    case SlbT_TEMPLE:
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
    return (height == 4 * COORD_PER_STL || height == 5 * COORD_PER_STL) && get_archives_decor_mesh() != NULL;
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
