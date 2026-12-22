/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file engine_buckets.h
 *     Depth-bucket draw-list item types, shared between engine_render.c's
 *     own bucket walk (display_drawlist()/display_fast_drawlist()) and any
 *     renderer backend that needs to walk the same list itself 
 *     from these same bucket kinds instead of rasterizing them immediately.
 * @par Comment:
 *     engine_render should be the only producer of these items, shoot me if it's not.
 */
/******************************************************************************/
#ifndef DK_ENGNBUCKETS_H
#define DK_ENGNBUCKETS_H

#include "engine_render.h"  // BUCKETS_COUNT, struct PolyPoint, struct XYZ, struct Coord3d

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/

struct Thing;

typedef unsigned char QKind;

enum QKinds {
    QK_PolygonStandard = 0,
    QK_PolygonNearFP,
    QK_JontySprite,
    QK_CreatureShadow,
    QK_SlabSelector,
    QK_CreatureStatus,
    QK_TextureQuad,
    QK_FloatingGoldText,
    QK_RoomFlagBottomPole,
    QK_JontyISOSprite,
    QK_RoomFlagStatusBox,
    QK_PropTriangle,
    QK_TexturedMeshTriangle,
    QK_ListEnd,
};

struct BasicQ { // sizeof = 5
  struct BasicQ *next;
  QKind kind;
};

enum WallTextureLayer {
    WallTextureNone = 0,
    WallTextureEarthSide,
    WallTextureRockSide,
    WallTextureReinforcedSide,
    WallTextureEarthTop,
    WallTextureRockTop,
    WallTextureReinforcedTop,
    WallTextureStandardSide,
    WallTextureStandardTop,
    WallTextureStandardSideB,
    WallTextureStandardSideC,
    WallTextureStandardSideD,
    WallTextureStandardSideE,
    WallTextureStandardSideF,
    WallTextureStandardConnectorSide,
    WallTextureStandardConnectorTop,
    WallTextureStandardFloorA,
    WallTextureStandardFloorB,
    WallTextureWallTorch,
    WallTextureHeartFloor,
    WallTextureHeartSteps,
    WallTextureHeartCore,
    WallTextureGatewayFloor,
    WallTextureGatewayStones,
    WallTextureGoldDeposit,
    WallTextureDirtPathA,
    WallTextureDirtPathB,
    WallTextureWater,
    WallTextureWaterFoam,
    WallTextureTreasuryWallA,
    WallTextureTreasuryWallB,
    WallTextureTreasuryWallC,
    WallTextureTreasuryFloor,
    WallTextureTreasuryFloorEdge,
    WallTextureTreasuryFloorCorner,
    WallTextureTreasuryFloorSingle,
    WallTextureTreasuryTrim,
    WallTextureTreasuryGold,
    WallTextureTreasuryGoldLarge,
    WallTextureLairWallA,
    WallTextureLairWallB,
    WallTextureLairWallC,
    WallTextureLairWallD,
    WallTextureLairFloor,
    WallTextureLairFloorEdge,
    WallTextureLairFloorCorner,
    WallTextureLairFloorSingle,
    WallTextureLairWood,
    WallTextureLairLight,
    WallTextureLairBed,
    WallTexturePenWallA,
    WallTexturePenWallB,
    WallTexturePenWallC,
    WallTexturePenWallD,
    WallTexturePenFloor,
    WallTexturePenFloorEdge,
    WallTexturePenFloorCorner,
    WallTexturePenFloorSingle,
    WallTexturePenWood,
    WallTexturePenProps,
    WallTexturePenPropCoverage,
    WallTextureCeilingRock,
    WallTexturePanelStandard,
    WallTexturePanelTreasury,
    WallTexturePanelLair,
    WallTexturePanelPen,
    WallTexturePanelConnector,
    WallTexturePanelBarracks,
    WallTexturePanelArchives,
    WallTexturePanelFoundry,
    WallTextureBarracksFloor,
    WallTextureBarracksFloorEdge,
    WallTextureBarracksFloorCorner,
    WallTextureBarracksFloorSingle,
    WallTextureArchivesFloor,
    WallTextureArchivesFloorEdge,
    WallTextureArchivesFloorCorner,
    WallTextureArchivesFloorSingle,
    WallTextureFoundryFloor,
    WallTextureFoundryFloorEdge,
    WallTextureFoundryFloorCorner,
    WallTextureFoundryFloorSingle,
    WallTextureBarracksDummy,
    WallTextureBarracksRack,
    WallTextureArchivesShelf,
    WallTextureFoundryAnvil,
    WallTextureFoundryFurnace,
    WallTextureFoundryFire,
    WallTextureObsidianWall,
    WallTextureObsidianTop,
    WallTextureObsidianCap,
    WallTextureLava,
    // Prison, Torture Chamber, Graveyard, Temple and Barracks kits (WFTO
    // Prison, Torture Chamber, Crypt, Sanctuary and Garrison), then bridges.
    WallTexturePanelPrison,
    WallTexturePanelTorture,
    WallTexturePanelCrypt,
    WallTexturePanelSanctuary,
    WallTexturePanelGarrison,
    WallTexturePanelAlchemy,
    WallTexturePrisonFloor,
    WallTexturePrisonFloorEdge,
    WallTexturePrisonFloorCorner,
    WallTexturePrisonFloorSingle,
    WallTextureTortureFloor,
    WallTextureTortureFloorEdge,
    WallTextureTortureFloorCorner,
    WallTextureTortureFloorSingle,
    WallTextureCryptFloor,
    WallTextureCryptFloorEdge,
    WallTextureCryptFloorCorner,
    WallTextureCryptFloorSingle,
    WallTextureSanctuaryFloor,
    WallTextureSanctuaryFloorEdge,
    WallTextureSanctuaryFloorCorner,
    WallTextureSanctuaryFloorSingle,
    WallTextureGarrisonFloor,
    WallTextureGarrisonFloorEdge,
    WallTextureGarrisonFloorCorner,
    WallTextureGarrisonFloorSingle,
    WallTextureAlchemyFloor,
    WallTextureAlchemyFloorEdge,
    WallTextureAlchemyFloorCorner,
    WallTextureAlchemyFloorSingle,
    WallTextureBridgeWoodFloor,
    WallTextureBridgeWoodFloorEdge,
    WallTextureBridgeWoodFloorCorner,
    WallTextureBridgeWoodFloorSingle,
    WallTextureBridgeStoneFloor,
    WallTextureBridgeStoneFloorEdge,
    WallTextureBridgeStoneFloorCorner,
    WallTextureBridgeStoneFloorSingle,
    WallTexturePrisonProps,
    WallTextureTortureConnector,
    WallTextureSanctuaryProps,
    WallTextureGarrisonDecor,
    WallTextureCryptBones,
    WallTextureAlchemyClutter,
    WallTextureAlchemyCauldron,
    WallTextureBlood,        // WFTO blood shore texture; the surface reuses the water layers
    WallTextureToxic,        // Green toxic waste derived from the lava layer
    WallTexturePermafrostSide,
    WallTexturePermafrostTop,
    WallTextureBrimstoneSide,
    WallTextureBrimstoneTop,
    WallTextureBridgeWoodMesh,
    WallTextureBridgeStoneMesh,
    WallTexturePanelArena,
    WallTexturePanelBeastDen,
    WallTexturePanelBeastDenAlt,
    WallTexturePanelSpiritChamber,
    WallTexturePanelSpiritChamberAlt,
    WallTexturePanelTavern,
    WallTextureArenaFloor,
    WallTextureArenaFloorEdge,
    WallTextureArenaFloorCorner,
    WallTextureArenaFloorSingle,
    WallTextureBeastDenFloor,
    WallTextureBeastDenFloorEdge,
    WallTextureBeastDenFloorCorner,
    WallTextureBeastDenFloorSingle,
    WallTextureSpiritChamberFloor,
    WallTextureSpiritChamberFloorEdge,
    WallTextureSpiritChamberFloorCorner,
    WallTextureSpiritChamberFloorSingle,
    WallTextureTavernFloor,
    WallTextureTavernFloorEdge,
    WallTextureTavernFloorCorner,
    WallTextureTavernFloorSingle,
    WallTextureArenaConnector,
    WallTextureSpiritChamberConnector,
    WallTextureTavernConnector,
    WallTextureTavernTable,
    WallTextureCauldronRepeat,
    WallTextureArenaFloorMesh,
    WallTextureArenaStands,
    WallTextureBeastDenFloorMesh,
    WallTextureSpiritChamberFloorMesh,
    WallTextureTavernFloorMesh,
    WallTextureBeastDenGate,
    WallTextureTavernOven,
    // Dungeon Keeper 2 Casino materials, four original textures per layer (see tools/export_dk2_casino.py).
    WallTextureCasino,
    WallTextureCasinoLast = WallTextureCasino + 5,
    WallTextureLayerCount,
};

// Material layers at and above this value select a creature model texture:
// layer - WALL_TEXTURE_MODEL_BASE is the one-based model albedo layer.
#define WALL_TEXTURE_MODEL_BASE 192
#define WALL_TEXTURE_MODEL_HD_BASE 384
#define WALL_TEXTURE_LAIR_BASE 512

// Model-only values in the team_colour byte. Lower values are emission strengths.
#define MODEL_MATERIAL_TEAM 64
#define MODEL_MATERIAL_TRANSLUCENT 128
#ifdef __cplusplus
static_assert(WallTextureLayerCount < WALL_TEXTURE_MODEL_BASE, "terrain layers overlap creature model materials");
#else
_Static_assert(WallTextureLayerCount < WALL_TEXTURE_MODEL_BASE, "terrain layers overlap creature model materials");
#endif

// UVs for flowing liquids repeat over this many subtiles in both directions.
#define WATER_TEXTURE_PERIOD 60

struct WallTextureRegion {
    uint16_t layer; // WallTextureLayer, 0 keeps the original tile material
    unsigned char column;
    unsigned char row;
    unsigned char exposed_edges; // Cap or shoreline, bits in WallFaceDirection order
    unsigned char connectors; // Standard cap corners, face ends or diagonal shoreline corners
    unsigned char team_colour; // Player colour index plus one, zero for uncoloured materials
};

#define WALL_TEXTURE_HEIGHT_BANDS 4

struct BucketKindPolygonStandard {
    struct BasicQ b;
    unsigned short block;
    struct PolyPoint vertex_first;
    struct PolyPoint vertex_second;
    struct PolyPoint vertex_third;
    struct WallTextureRegion wall_texture;
};

struct BucketKindPropTriangle {
    struct BasicQ b;
    struct PolyPoint point[3];
    uint16_t depth[3];
    uint16_t layer;
    unsigned char team_colour;
};

struct BucketKindTexturedMeshTriangle {
    struct BasicQ b;
    struct PolyPoint point[3];
    uint16_t depth[3];
    struct WallTextureRegion material;
    struct XYZ world[3];
    TbBool affine;
    unsigned char depth_bias;
};

struct BucketKindPolygonNearFP {
    struct BasicQ b;
    unsigned char subtype;
    unsigned short block;
    struct PolyPoint vertex_first;
    struct PolyPoint vertex_second;
    struct PolyPoint vertex_third;
    struct XYZ coordinate_first;
    struct XYZ coordinate_second;
    struct XYZ coordinate_third;
};

struct BucketKindJontySprite {
    struct BasicQ b;
    struct Thing *thing;
    long scr_x;
    long scr_y;
    long depth_fade;
    long bucket_idx;
    TbBool wall_torch_mesh;
    TbBool replacement_mesh; // The thing was queued as model triangles; skip its sprite
    int flame_x, flame_y, flame_bucket_idx;
};

struct BucketKindCreatureShadow {
    struct BasicQ b;
    unsigned short color_value;
    struct PolyPoint vertex_first;
    struct PolyPoint vertex_second;
    struct PolyPoint vertex_third;
    struct PolyPoint vertex_fourth;
    long angle;
    unsigned short anim_sprite;
    unsigned char current_frame;
    long bucket_idx;
};

struct BucketKindSlabSelector {
    struct BasicQ b;
    unsigned short color_value;
    struct PolyPoint p;
};

struct BucketKindCreatureStatus { // sizeof = 24
    struct BasicQ b;
    unsigned char padding[3];
    struct Thing *thing;
    long x;
    long y;
    long z;
};

#define SHADOW_SOURCES_MAX_COUNT 4
struct NearestLights {
    struct Coord3d coord[SHADOW_SOURCES_MAX_COUNT];
};

struct BucketKindTexturedQuad { // sizeof = 54
    struct BasicQ b;
    unsigned char orient;
    long texture_idx;
    long texture_x;
    long texture_y;
    struct Coord2d texture_scroll;
    long zoom_x;
    long zoom_y;
    long shade_intensity0;
    long shade_intensity1;
    long shade_intensity2;
    long shade_intensity3;
    long marked_mode;
};

struct BucketKindFloatingGoldText { // BasicQ type 16
    struct BasicQ b;
    long x;
    long y;
    long lvl;
};

struct BucketKindRoomFlag { // BasicQ type 17,19
    struct BasicQ b;
    unsigned short lvl;
    long x;
    long y;
};

extern struct BasicQ *buckets[BUCKETS_COUNT];

/******************************************************************************/
#ifdef __cplusplus
}
#endif
#endif // DK_ENGNBUCKETS_H
