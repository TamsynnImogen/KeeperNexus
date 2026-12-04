/******************************************************************************/
/** Permafrost and Brimstone terrain from War for the Overworld.
 *
 * Permafrost cannot be dug until heat thaws it into ordinary earth: an
 * explosion, a fire shot striking it, or lava placed beside it.
 * Brimstone cannot be dug either. An explosion ignites it, which destroys
 * the diggable earth around it and sets off any Brimstone it touches.
 */
#ifndef DK_TERRAIN_WFTO_H
#define DK_TERRAIN_WFTO_H

#include "globals.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Thing;
struct Coord3d;

TbBool slab_kind_is_permafrost(SlabKind kind);
TbBool slab_kind_is_brimstone(SlabKind kind);
/** Turns a Permafrost slab into earth. Returns false for other slabs. */
TbBool thaw_permafrost_slab(MapSlabCoord slb_x, MapSlabCoord slb_y);
/** Thaws any Permafrost next to the slab, after lava is placed there. */
void thaw_permafrost_around_slab(MapSlabCoord slb_x, MapSlabCoord slb_y);
/** Ignites Brimstone at the slab and every Brimstone slab connected to it. */
int detonate_brimstone_slab(MapSlabCoord slb_x, MapSlabCoord slb_y, PlayerNumber plyr_idx);
/** An explosion with knockback ignites Brimstone and thaws Permafrost within reach. */
void wfto_terrain_explosion(const struct Coord3d *pos, MapCoordDelta max_dist, PlayerNumber plyr_idx);
/** A fire shot that strikes Permafrost thaws it. */
void wfto_terrain_shot_hit(const struct Thing *shotng, MapSubtlCoord stl_x, MapSubtlCoord stl_y);

#ifdef __cplusplus
}
#endif
#endif
