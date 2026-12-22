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
enum { GatewayPartCount = 2, PortalOrrery = GatewayPartCount, PortalFixtures, PortalWall, PortalPartCount };
const struct PropMeshPart *get_gateway_mesh(void);

enum RoostPart {
    RoostWall, RoostPier, RoostLadder, RoostCoop, RoostTrough, RoostNest,
    RoostBasket, RoostDrain, RoostGate, RoostPartCount,
};
enum LairDecorPart {
    LairAlcove, LairCurtain, LairJamb, LairTable, LairBorder, LairDecorCount,
};
const struct PropMeshPart *get_lair_decor_mesh(void);

enum GraveyardPart {
    GraveyardWall, GraveyardLow, GraveyardPier, GraveyardStone, GraveyardBroken,
    GraveyardTomb, GraveyardFence, GraveyardVault, GraveyardFacade, GraveyardPartCount,
};
const struct PropMeshPart *get_graveyard_mesh(void);

enum BarracksPart {
    BarracksWall, BarracksLow, BarracksPier, BarracksTable, BarracksStandard,
    BarracksRack, BarracksChest, BarracksPartCount,
};
const struct PropMeshPart *get_barracks_mesh(void);

enum GuardPostPart {
    GuardPennant, GuardPlatform, GuardBell, GuardRack, GuardBeacon, GuardWall, GuardLow, GuardPostPartCount,
};
const struct PropMeshPart *get_guardpost_mesh(void);

enum AlchemyPart {
    AlchemyWall, AlchemyLow, AlchemyCauldron, AlchemyBench, AlchemyRack, AlchemyMortar, AlchemyPartCount,
};
const struct PropMeshPart *get_alchemy_mesh(void);

enum ArenaPart {
    ArenaGateWall, ArenaWreathWall, ArenaLow, ArenaBleachers, ArenaStartGate, ArenaGong, ArenaCup,
    ArenaTrapdoor, ArenaLadder, ArenaPortcullis, ArenaGateFrame,
    ArenaTrapdoorLeaf, ArenaWinch, ArenaPartCount,
};
const struct PropMeshPart *get_arena_mesh(void);

enum DenPart {
    DenWall, DenLow, DenBurrow, DenHatch, DenNest, DenTrough, DenScratchPost, DenStake, DenPartCount,
};
const struct PropMeshPart *get_den_mesh(void);
TbBool den_hollow_slab(MapSlabCoord x, MapSlabCoord y);
TbBool den_burrow_at(MapSubtlCoord x, MapSubtlCoord y);
struct Room;
void process_nexus_den(struct Room *room);
void nexus_den_reset(void);

enum SpiritPart {
    SpiritWall, SpiritLow, SpiritLantern, SpiritRings, SpiritWisp, SpiritBier, SpiritUrn, SpiritCandles, SpiritPartCount,
};
const struct PropMeshPart *get_spirit_mesh(void);

enum TavernPart {
    TavernWallPanel, TavernLowCourse, TavernBakeOven, TavernDiningTable, TavernBench, TavernKeg, TavernBasket,
    TavernPartCount,
};
const struct PropMeshPart *get_tavern_mesh(void);

enum CasinoKitPart {
    CasinoKitWall, CasinoKitLow, CasinoKitTable, CasinoKitWheel, CasinoKitDice, CasinoKitStool,
    CasinoKitChestOpen, CasinoKitChestShut, CasinoKitUrn, CasinoKitPartCount,
};
// The roulette wheel turns on the gaming table, west of its centre, at table height.
#define CASINO_KIT_WHEEL_X (-189)
#define CASINO_KIT_TABLE_TOP 169
const struct PropMeshPart *get_casino_kit_mesh(void);

enum TemplePart {
    TempleWall, TempleLow, TemplePier, TempleStatue, TempleFont, TempleAltar, TempleCenser, TempleBackdrop, TemplePartCount,
};
const struct PropMeshPart *get_temple_mesh(void);

enum ScavengerPart {
    ScavengerWall, ScavengerLow, ScavengerPier, ScavengerHorns, ScavengerChimes,
    ScavengerBasin, ScavengerSeat, ScavengerPartCount,
    ScavengerSpiral, ScavengerInlay, ScavengerPlain,
};
const struct PropMeshPart *get_scavenger_mesh(void);

enum WorkshopPart {
    WorkshopFirebox, WorkshopTools, WorkshopLow, WorkshopPier, WorkshopAnvil,
    WorkshopForge, WorkshopGears, WorkshopBoards, WorkshopPartCount,
};
const struct PropMeshPart *get_workshop_mesh(void);

enum ChamberPart {
    ChamberWheel, ChamberLamp, ChamberLow, ChamberPier, ChamberBench, ChamberCoals,
    ChamberTile, ChamberShaft, ChamberPartCount,
};
const struct PropMeshPart *get_chamber_mesh(void);

enum PrisonPart {
    PrisonWindow, PrisonLamp, PrisonLowWall, PrisonPier, PrisonCorner, PrisonBars, PrisonGate,
    PrisonRail, PrisonPallet, PrisonPail, PrisonHatch, PrisonDoor, PrisonPartCount,
};
const struct PropMeshPart *get_prison_mesh(void);

enum TrainingPart {
    TrainingPanel, TrainingLamp, TrainingLowRail, TrainingPier, TrainingRack,
    TrainingPlinth, TrainingAxle, TrainingStand,
    TrainingDummy, TrainingQuintain, TrainingTarget, TrainingPartCount,
};
const struct PropMeshPart *get_training_mesh(void);

enum LibraryPart {
    LibraryShelf, LibraryNiche, LibraryPier, LibraryDesk, LibraryGlobe, LibraryFolios, LibraryLowShelf,
    LibraryVolumes, LibraryTomes, LibraryPartCount,
};
const struct PropMeshPart *get_library_mesh(void);

// Nine occupancy bits in subtile order. Offsets are relative to the slab centre.
struct RoomDecorLayout {
    unsigned short solid;
    unsigned char walls, side, part;
    unsigned char bars, gates, corners;
    short x, y;
    float scale;
};
const struct PropMeshPart *get_roost_mesh(void);
const struct RoomDecorLayout *room_decor_layout_at(MapSlabCoord x, MapSlabCoord y);
TbBool room_decoration_at(MapSubtlCoord x, MapSubtlCoord y);

enum SceneryPassage {
    SceneryPassage_Open,
    SceneryPassage_Solid,
    SceneryPassage_Portal,
};
enum SceneryPassage scenery_mesh_passage_at(MapSubtlCoord x, MapSubtlCoord y);
#define HEART_BRAZIER_OFFSET 878
TbBool dungeon_heart_has_braziers(void);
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
