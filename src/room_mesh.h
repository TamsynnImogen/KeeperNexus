/******************************************************************************/
/** Shared scenery mesh data and the Dungeon Heart room's collision surface. */
#ifndef DK_ROOM_MESH_H
#define DK_ROOM_MESH_H

#include "globals.h"
#include "engine_buckets.h"
#include "map_data.h"

#ifdef __cplusplus
extern "C" {
#endif

enum { MeshVertexBytes = 10, MeshFaceBytes = 7, PropMeshFaceLimit = 4096,
    PropMeshVertexLimit = 3 * PropMeshFaceLimit, PropPoseLimit = 25 };

struct PropMeshPart
{
    unsigned int vertices, faces, frames;
    const unsigned char *vertex_data, *face_data, *poses;
};

enum { WallMeshBands = WALL_TEXTURE_HEIGHT_BANDS, WallMeshInnerVertices = 4 };
struct WallMeshProfile {
    unsigned char depth[WallMeshBands][STL_PER_SLB][WallMeshInnerVertices];
};

enum LairPenPart {
    LairConnector, LairSupport, LairLamp, LairBedA, LairBedB,
    PenConnector, PenLamp, PenFixtureB, PenFixtureC, PenFixtureD, PenShelter,
    LairPenPartCount,
};
enum { LairPenWallVariants = 4 };

static inline uint16_t mesh_word(const unsigned char *bytes)
{
    return bytes[0] | (bytes[1] << 8);
}

TbBool load_prop_parts(const char *filename, const char *magic, unsigned char *data, size_t capacity,
    struct PropMeshPart *parts, unsigned int count, size_t trailer_size, const unsigned char **trailer);
/** Like load_prop_parts, for a file whose magic is followed by its u16 part count.
 * The trailer holds trailer_per_part bytes for each part. */
TbBool load_counted_prop_parts(const char *filename, const char *magic, unsigned char *data, size_t capacity,
    struct PropMeshPart *parts, unsigned int capacity_parts, unsigned int *count, size_t trailer_per_part,
    const unsigned char **trailer);
TbBool load_static_room_kit(const char *filename, const char *magic, unsigned char *data, size_t capacity,
    struct PropMeshPart *model, unsigned int count, struct WallMeshProfile *wall_profiles, size_t profile_bytes);
const struct PropMeshPart *get_lair_and_pen_mesh(const struct WallMeshProfile **profiles);
/** Where a sleeper lies on a creature's bed, in unrotated prop space. */
struct CreatureLairSurface {
    int height;              // mattress top at the bed anchor
    int min_x, max_x;        // mattress extent across the bed
    int min_y, max_y;        // mattress extent along the bed
    unsigned int head_turn;  // heading toward the headboard, in quarter-turns
    TbBool perch;            // anchor at the swing or perch, without lying across it
};
const struct PropMeshPart *get_creature_lair_mesh(const char *creature_code, unsigned int *material,
    struct CreatureLairSurface *surface);
const struct PropMeshPart *get_dungeon_heart_mesh(void);
enum { GatewayPartCount = 2 };
const struct PropMeshPart *get_gateway_mesh(void);

enum SceneryPassage {
    SceneryPassage_Open,
    SceneryPassage_Solid,
    SceneryPassage_Portal,
};
enum SceneryPassage scenery_mesh_passage_at(MapSubtlCoord x, MapSubtlCoord y);
TbBool dungeon_heart_core_at(MapSubtlCoord x, MapSubtlCoord y);

enum { ArchivesStudy, ArchivesClutterA, ArchivesClutterB, ArchivesClutterC, ArchivesClutterD, ArchivesDecorParts };
const struct PropMeshPart *get_archives_decor_mesh(void);
enum { FoundryTableD, FoundryClutterFirst, FoundryClutterCount = 4, FoundryDecorParts = FoundryClutterFirst + FoundryClutterCount };
const struct PropMeshPart *get_foundry_decor_mesh(void);
TbBool refresh_room_fixture_locations(void);
TbBool archives_study_at(MapSlabCoord x, MapSlabCoord y);
TbBool pen_shelter_at(MapSlabCoord x, MapSlabCoord y);
TbBool archives_floor_replaced_at(MapSubtlCoord x, MapSubtlCoord y);

enum WftoProp {
    WftoGoldSmall, WftoGoldMedium, WftoGoldLarge, WftoPiglet,
    WftoHaste, WftoHellfire, WftoFreeze, WftoBook, WftoSpecial, WftoHeroGate,
    WftoPrisonBars, WftoCrypt, WftoTorture, WftoBanner, WftoAltar,
    WftoBallista, WftoBolt, WftoArrow, WftoLightning, WftoSentry, WftoSpirit, WftoWraith,
    WftoPropCount,
};
const struct PropMeshPart *get_wfto_props(void);

/** Returns a floor height only inside a scenery footprint with a replacement floor. */
TbBool scenery_mesh_floor_at(MapCoord x, MapCoord y, MapCoord *height);

/** Returns the highest surface in the overlap of the rectangle and the specified subtile. */
TbBool scenery_mesh_floor_in_subtile(MapSubtlCoord stl_x, MapSubtlCoord stl_y,
    MapCoord x0, MapCoord y0, MapCoord x1, MapCoord y1, MapCoord *height);

#ifdef __cplusplus
}
#endif
#endif
