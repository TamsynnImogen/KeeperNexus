#include "pre_inc.h"
#include "nexus_casino.h"

#include "config_creature.h"
#include "config_terrain.h"
#include "creature_control.h"
#include "creature_states.h"
#include "creature_states_mood.h"
#include "dungeon_data.h"
#include "game_legacy.h"
#include "game_merge.h"
#include "map_data.h"
#include "player_utils.h"
#include "room_data.h"
#include "room_jobs.h"
#include "slab_data.h"
#include "thing_creature.h"
#include "thing_effects.h"
#include "thing_navigate.h"
#include "thing_stats.h"
#include "post_inc.h"

TbBool casino_payout_anchor(const struct Room *room, struct Coord3d *position)
{
    if (!room_exists(room) || room->kind != RoK_CASINO)
        return false;
    static const int outward[][2] = {{0, 1}, {1, 0}, {0, -1}, {-1, 0}};
    SlabCodedCoords nearest = 0;
    SlabCodedCoords slab = room->slabs_list;
    for (int i = 0; slab != 0 && i < room->slabs_count; ++i, slab = get_next_slab_number_in_room(slab))
    {
        if (nearest != 0 && slab >= nearest)
            continue;
        const int sx = slb_num_decode_x(slab);
        const int sy = slb_num_decode_y(slab);
        for (int side = 0; side < 4; ++side)
        {
            const int dx = outward[side][0], dy = outward[side][1];
            const struct SlabMap *neighbor = get_slabmap_block(sx + dx, sy + dy);
            if (slabmap_block_invalid(neighbor) || neighbor->room_index == room->index
                || slab_kind_is_liquid(neighbor->kind))
                continue;
            const struct Map *block = get_map_block_at(slab_subtile_center(sx) + 2 * dx,
                slab_subtile_center(sy) + 2 * dy);
            if (block->flags & (SlbAtFlg_Blocking | SlbAtFlg_IsDoor))
                continue;
            position->x.val = subtile_coord_center(slab_subtile_center(sx)) + 295 * dx;
            position->y.val = subtile_coord_center(slab_subtile_center(sy)) + 295 * dy;
            position->z.val = get_floor_height_at(position);
            nearest = slab;
            break;
        }
    }
    return nearest != 0;
}

TbBool casino_toggle_payout(PlayerNumber owner, RoomIndex index, GameTurn created)
{
    struct Room *room = room_get(index);
    struct Coord3d anchor;
    if (!room_exists(room) || room->owner != owner || room->creation_turn != created
        || !casino_payout_anchor(room, &anchor))
        return false;
    room->casino_house_edge = !room->casino_house_edge;
    return true;
}

static TbBool creature_can_gamble(const struct Thing *creature)
{
    return !is_neutral_thing(creature) && !thing_is_creature_digger(creature)
        && creature->creature.gold_carried > 0;
}

TbBool creature_try_visiting_casino(struct Thing *creature)
{
    if (!creature_can_gamble(creature) || (get_gameturn() + creature->index) % 128 != 0
        || !player_has_room_of_role(creature->owner, RoRoF_Casino))
        return false;

    struct Room *room = find_nearest_room_of_role_for_thing_with_spare_capacity(creature, creature->owner,
        RoRoF_Casino, NavRtF_Default, 1);
    if (room_is_invalid(room) || room->used_capacity >= room->total_capacity
        || (room->casino_house_edge && THING_RANDOM(creature, 4) != 0)
        || !creature_setup_random_move_for_job_in_room(creature, room, Job_CASINO, NavRtF_Default))
        return false;
    creature_control_get_from_thing(creature)->target_room_id = room->index;
    creature->continue_state = CrSt_AtCasinoRoom;
    return true;
}

short at_casino_room(struct Thing *creature)
{
    struct CreatureControl *control = creature_control_get_from_thing(creature);
    control->target_room_id = 0;
    struct Room *room = get_room_thing_is_on(creature);
    if (!creature_can_gamble(creature) || !room_initially_valid_as_type_for_thing(room, RoRoF_Casino, creature)
        || !add_creature_to_work_room(creature, room, Job_CASINO))
    {
        set_start_state(creature);
        return CrStRet_ResetFail;
    }
    internal_set_thing_state(creature, CrSt_GamblingInCasino);
    control->turns_at_job = 0;
    return CrStRet_Modified;
}

short gambling_in_casino(struct Thing *creature)
{
    struct Room *room = get_room_thing_is_on(creature);
    if (!creature_can_gamble(creature) || creature_job_in_room_no_longer_possible(room, Job_CASINO, creature))
    {
        set_start_state(creature);
        return CrStRet_ResetOk;
    }

    struct CreatureControl *control = creature_control_get_from_thing(creature);
    if (++control->turns_at_job < 100)
        return CrStRet_Unchanged;

    const struct CreatureModelConfig *stats = creature_stats_get_from_thing(creature);
    const GoldAmount stake = min(creature->creature.gold_carried, clamp(stats->pay / 4, 10, 100));
    const int roll = THING_RANDOM(creature, 100);
    const TbBool wins = roll < (room->casino_house_edge ? 22 : 62);
    if (wins)
    {
        const TbBool jackpot = roll < (room->casino_house_edge ? 2 : 5);
        const struct Dungeon *dungeon = get_dungeon(room->owner);
        const GoldAmount payout = min(stake * (jackpot ? 4 : 1),
            min(dungeon->total_money_owned, stats->gold_hold - creature->creature.gold_carried));
        const GoldAmount paid = payout > 0 ? take_money_from_dungeon(room->owner, payout, false) : 0;
        if (paid > 0)
        {
            creature->creature.gold_carried += paid;
            create_price_effect(&creature->mappos, creature->owner, paid);
        }
    }
    else
    {
        creature->creature.gold_carried -= stake;
        player_add_offmap_gold(room->owner, stake);
    }

    const int mood = max(1, stats->annoy_level / 8);
    anger_apply_anger_to_creature(creature, room->casino_house_edge && !wins ? mood : -mood, AngR_Other, 1);
    set_start_state(creature);
    return CrStRet_ResetOk;
}
