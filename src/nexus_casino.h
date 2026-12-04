#ifndef NEXUS_CASINO_H
#define NEXUS_CASINO_H

#include "globals.h"

struct Room;
struct Thing;
struct Coord3d;

TbBool casino_payout_anchor(const struct Room *room, struct Coord3d *position);
TbBool casino_toggle_payout(PlayerNumber owner, RoomIndex index, GameTurn created);
TbBool creature_try_visiting_casino(struct Thing *creature);
short at_casino_room(struct Thing *creature);
short gambling_in_casino(struct Thing *creature);

#endif
