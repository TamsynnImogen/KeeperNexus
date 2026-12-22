/******************************************************************************/
/** @file room_arena.h
 *     Keeper Nexus Arena: 5x5 fighting pit with a gated ladder and bleachers.
 */
/******************************************************************************/
#ifndef KN_ROOM_ARENA_H
#define KN_ROOM_ARENA_H

#include "globals.h"
#include "bflib_basics.h"

#ifdef __cplusplus
extern "C" {
#endif

#define ARENA_SIZE 5

struct Room;
struct Thing;

enum ArenaSlabRole {
    ArenaSlab_None = 0,
    ArenaSlab_Rim,
    ArenaSlab_Pit,
    ArenaSlab_Ladder,
};

/** Top-left slab of a complete 5x5 Arena; false for any other Arena shape. */
TbBool arena_room_box(const struct Room *room, MapSlabCoord *left, MapSlabCoord *top);
/** What a slab is inside a complete Arena, from the slab's room. */
enum ArenaSlabRole arena_slab_role(MapSlabCoord slb_x, MapSlabCoord slb_y);
/** True if a whole 5x5 Arena can be placed at the box, without merging into another. */
TbBool arena_box_buildable(PlayerNumber plyr_idx, MapSlabCoord left, MapSlabCoord top);

void nexus_arena_reset(void);
void process_nexus_arena(struct Room *room);

/** The closed portcullis at the foot of the ladder. */
TbBool arena_gate_blocks_subtile(MapSubtlCoord stl_x, MapSubtlCoord stl_y);
/** How far the portcullis on this ladder slab is raised, 0 (shut) to 256 (open). */
int arena_gate_lift(MapSlabCoord slb_x, MapSlabCoord slb_y);

struct ArenaLadderMotion {
    short gate_lift[2];     // previous and current turn, 0 shut to 256 raised
    short trapdoor[2];      // previous and current turn, 0 shut to 256 folded open
};
/** The moving parts of the ladder on this slab, for drawing between turns. */
TbBool arena_ladder_motion(MapSlabCoord slb_x, MapSlabCoord slb_y, struct ArenaLadderMotion *motion);
/** True while a fight (duel or prisoner) is on in the room on this slab. */
TbBool arena_fight_on_slab(MapSlabCoord slb_x, MapSlabCoord slb_y);

TbBool arena_duel_partners(const struct Thing *fightng, const struct Thing *enmtng);
/** A duellist beaten to zero health is knocked out, not killed. */
TbBool arena_knockout_instead_of_death(const struct Thing *creatng);
/** A prisoner or invader in the pit fights to the death: it cannot be stunned. */
TbBool arena_fight_to_the_death(const struct Thing *creatng);

/** Training in a complete Arena: wait in the bleachers, walk in to duel. */
TbBool arena_process_trainee(struct Thing *creatng, struct Room *room);
TbBool arena_setup_trainee(struct Thing *creatng, struct Room *room);

#ifdef __cplusplus
}
#endif
#endif
