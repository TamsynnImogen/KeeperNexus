// SPDX-License-Identifier: GPL-2.0-or-later
// Compare the real KeeperFX searches using identical controlled map services.
#include "kfx/rust_bridge.h"
#include "pre_inc.h"
#include "spdigger_stack.h"
#include "game_legacy.h"
#include "map_utils.h"
#include "map_blocks.h"
#include "map_data.h"
#include "thing_navigate.h"
#include "thing_physics.h"
#include "thing_list.h"
#include "post_inc.h"
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { mid = 16 };
static struct SlabMap slab;
static int first, samples, occupied, incoming, invalid, full, unreachable, destination;
static int cell(int x, int y)
{
    x -= mid;
    y -= mid;
    assert((abs(x) == 2 && abs(y) <= 1) || (abs(y) == 2 && abs(x) <= 1));
    if (y == -2) return 1 << (1 + x);
    if (x == 2) return 1 << (4 + y);
    if (y == 2) return 1 << (7 + x);
    return 1 << (10 + y);
}

MapSubtlCoord stl_num_decode_x(SubtlCodedCoords n) { return mid; }
MapSubtlCoord stl_num_decode_y(SubtlCodedCoords n) { return mid; }
TbBool block_has_diggable_side(MapSlabCoord x, MapSlabCoord y) { return true; }
struct SlabMap *get_slabmap_for_subtile(MapSubtlCoord x, MapSubtlCoord y) { return &slab; }
TbBool gold_pile_with_maximum_at_xy(MapSubtlCoord x, MapSubtlCoord y) { return !!(full & cell(x,y)); }
TbBool valid_dig_position(PlayerNumber owner, long x, long y) { return !(invalid & cell(x,y)); }
TbBool imp_already_digging_at_excluding(struct Thing *t, MapSubtlCoord x, MapSubtlCoord y)
{ return !!(occupied & cell(x,y)); }
TbBool imp_will_soon_be_working_at_excluding(const struct Thing *t, MapSubtlCoord x, MapSubtlCoord y)
{ return !!(incoming & cell(x,y)); }
long get_thing_height_at(const struct Thing *t, const struct Coord3d *p) { return 0; }
TbBool creature_can_navigate_to_with_storage_f(const struct Thing *t, const struct Coord3d *p,
    NaviRouteFlags f, const char *s) { return !(unreachable & destination); }
TbBool set_coords_to_subtile_center(struct Coord3d *p, MapSubtlCoord x, MapSubtlCoord y, MapSubtlCoord z)
{ destination = cell(x,y); return true; }

#undef PLAYER_RANDOM
#define PLAYER_RANDOM(player, range) (samples++, first)
#undef INVALID_THING
#define INVALID_THING NULL
#define check_place_to_dig_and_get_position original_walk
#define check_place_to_dig_and_get_drop_position original_drop
#include "original.inc"
#undef check_place_to_dig_and_get_position
#undef check_place_to_dig_and_get_drop_position
#include "current.inc"

int main(void)
{
    struct Thing worker = {0};
    int cases = 0;
    for (int dy = -2; dy <= 2; ++dy)
    for (int dx = -2; dx <= 2; ++dx)
    for (occupied = 0; occupied < 4096; ++occupied)
    for (int variant = 0; variant < 2; ++variant)
    {
        worker.mappos.x.val = subtile_coord_center(mid + dx);
        worker.mappos.y.val = subtile_coord_center(mid + dy);
        slab.kind = variant ? SlbT_GEMS : SlbT_GOLD;
        first = occupied % 4;
        invalid = variant ? (occupied * 17) & 0x221 : 0;
        incoming = variant ? (occupied * 19) & 0x884 : 0;
        full = variant ? (occupied * 23) & 0x452 : 0;
        unreachable = variant ? (occupied * 29) & 0x128 : 0;
        MapSubtlCoord a = -1, b = -1, x = -1, y = -1;
        samples = 0;
        long expected = original_walk(&worker, 0, &a, &b);
        long actual = check_place_to_dig_and_get_position(&worker, 0, &x, &y);
        assert(expected == actual && x == a && y == b && samples == 0);
        a = b = x = y = -1;
        expected = original_drop(0, 0, &a, &b);
        assert(samples == 1);
        actual = check_place_to_dig_and_get_drop_position(0, 0, &x, &y);
        assert(expected == actual && x == a && y == b && samples == 2);
        cases++;
    }
    printf("%d walks and %d drops matched KeeperFX\n", cases, cases);
}
