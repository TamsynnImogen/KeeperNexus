/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file creature_states_gardn.c
 *     Creature state machine functions for their job in various rooms.
 * @par Purpose:
 *     Defines elements of states[] array, containing valid creature states.
 * @par Comment:
 *     None.
 * @author   KeeperFX Team
 * @date     23 Sep 2009 - 05 Jan 2011
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "creature_states_gardn.h"
#include "globals.h"

#include "bflib_math.h"
#include "bflib_planar.h"
#include "config_sounds.h"
#include "config_creature.h"
#include "config_rules.h"
#include "config_terrain.h"
#include "creature_control.h"
#include "creature_instances.h"
#include "creature_states.h"
#include "creature_states_prisn.h"
#include "creature_states_mood.h"
#include "game_legacy.h"
#include "gui_soundmsgs.h"
#include "lua_triggers.h"
#include "player_instances.h"
#include "power_hand.h"
#include "room_data.h"
#include "room_mesh.h"
#include "room_jobs.h"
#include "room_list.h"
#include "thing_creature.h"
#include "thing_effects.h"
#include "thing_list.h"
#include "thing_navigate.h"
#include "thing_objects.h"
#include "thing_stats.h"

#include "nexus_tavern.h"
#include "post_inc.h"

#ifdef __cplusplus
extern "C" {
#endif
/******************************************************************************/
/******************************************************************************/
#ifdef __cplusplus
}
#endif
/******************************************************************************/
/**
 * Returns if given creature has the ability to eat.
 */
TbBool creature_able_to_eat(const struct Thing *creatng)
{
    struct CreatureModelConfig* crconf = creature_stats_get_from_thing(creatng);
    if (creature_stats_invalid(crconf))
        return false;
    return ((crconf->hunger_rate > 0) || (crconf->hunger_fill > 0));
}

TbBool hunger_is_creature_hungry(const struct Thing *creatng)
{
    struct CreatureControl* cctrl = creature_control_get_from_thing(creatng);
    struct CreatureModelConfig* crconf = creature_stats_get_from_thing(creatng);
    if (creature_control_invalid(cctrl) || creature_stats_invalid(crconf))
        return false;
    return ((crconf->hunger_rate != 0) && (cctrl->hunger_level > crconf->hunger_rate));
}

/*
 * Creatures actively feeding in the Hatchery
 */
void person_eat_food(struct Thing *creatng, struct Thing *foodtng, struct Room *room)
{
    struct CreatureControl* cctrl = creature_control_get_from_thing(creatng);
    long old_hunger_level = cctrl->hunger_level;
    if (thing_is_creature(foodtng) || get_wfto_props() == NULL)
        thing_play_sample(creatng, snd_chicken_cluck + SOUND_RANDOM(snd_chicken_cluck_count), NORMAL_PITCH, 0, 3, 0, 2, FULL_LOUDNESS);
    internal_set_thing_state(creatng, CrSt_CreatureEat);
    set_creature_instance(creatng, CrInst_EAT, 0, 0);
    creatng->continue_state = CrSt_CreatureToGarden;
    {
        anger_set_creature_anger(creatng, 0, AngR_Hungry);
        struct CreatureModelConfig *crconf = creature_stats_get_from_thing(creatng);
        if (crconf->annoy_eat_food > 0 || old_hunger_level > (long)crconf->hunger_rate) {
            // As food(It means <0), happiness can only be obtained when a creature is hungry. But for those who dislike it(It means >0), every time is torture.
            anger_apply_anger_to_creature(creatng, crconf->annoy_eat_food, AngR_Other, 1);
        }
    }
    if (room->kind == RoK_TAVERN)
        anger_apply_anger_to_creature(creatng, -20, AngR_Other, 1);
    if (thing_is_creature(foodtng))
    {
        thing_death_flesh_explosion(foodtng);
    } else
    {
        int required_cap = get_required_room_capacity_for_object(RoRoF_FoodStorage, foodtng->model, 0);
        lua_on_object_destroyed(foodtng);
        if (room->used_capacity >= required_cap)
        {
            room->used_capacity -= required_cap;
            delete_thing_structure(foodtng, 0);
        } else
        {
            ERRORLOG("Trying to remove some food not in room");
            delete_thing_structure(foodtng, 0);
            update_room_contents(room);
        }
    }
    struct Dungeon* dungeon = get_dungeon(creatng->owner);
    dungeon->lvstats.chickens_eaten++;
}

static TbBool head_for_food_in_room(struct Thing *creatng, struct Room *room)
{
    struct Thing *food = INVALID_THING;
    struct Coord3d destination;
    MapCoordDelta best_distance = INT32_MAX;
    SlabCodedCoords slab = room->slabs_list;
    for (int visited = 0; slab != 0 && visited < room->slabs_count; ++visited)
    {
        const MapSlabCoord sx = slb_num_decode_x(slab), sy = slb_num_decode_y(slab);
        slab = get_next_slab_number_in_room(slab);
        for (int dy = 0; dy < STL_PER_SLB; ++dy)
        for (int dx = 0; dx < STL_PER_SLB; ++dx)
        {
            const MapSubtlCoord x = slab_subtile(sx, dx), y = slab_subtile(sy, dy);
            struct Thing *candidate = get_food_at_subtile_available_to_eat_and_owned_by(x, y, -1);
            if (thing_is_invalid(candidate))
                continue;
            const MapCoordDelta distance = get_chessboard_distance(&creatng->mappos, &candidate->mappos);
            struct Coord3d approach;
            if (distance < best_distance && find_reachable_position_near_in_room(creatng, room, &approach, x, y, NavRtF_Default))
            {
                best_distance = distance;
                food = candidate;
                destination = approach;
            }
        }
    }

    if (thing_is_invalid(food) || !setup_person_move_to_coord(creatng, &destination, NavRtF_Default))
        return false;
    struct CreatureControl *control = creature_control_get_from_thing(creatng);
    control->eating.foodtng_idx = food->index;
    control->target_room_id = room->index;
    creatng->continue_state = CrSt_CreatureEatingAtGarden;
    return true;
}

static TbBool person_search_for_food_again(struct Thing *creatng, struct Room *room)
{
    if (room_exists(room) && head_for_food_in_room(creatng, room))
        return true;

    const RoomRole role = get_room_role_for_job(Job_TAKE_FEED);
    const struct Dungeon *dungeon = get_dungeon(creatng->owner);
    for (int kind = 1; kind < game.conf.slab_conf.room_types_count; ++kind)
    {
        if (!room_role_matches(kind, role))
            continue;

        struct Room *other = room_get(dungeon->room_list_start[kind]);
        for (int visited = 0; !room_is_invalid(other) && visited < ROOMS_COUNT; ++visited)
        {
            if (other != room && other->used_capacity > 0 && head_for_food_in_room(creatng, other))
                return true;
            other = room_get(other->next_of_owner);
        }
    }

    struct CreatureControl *control = creature_control_get_from_thing(creatng);
    control->eating.foodtng_idx = 0;
    control->target_room_id = 0;
    control->garden_eat_check_turn = get_gameturn();
    event_create_event_or_update_nearby_existing_event(0, 0, EvKind_CreatrHungry, creatng->owner, 0);
    output_room_message(creatng->owner, find_first_roomkind_with_role(role), OMsg_RoomTooSmall);
    set_start_state(creatng);
    return false;
}

short creature_arrived_at_garden(struct Thing *thing)
{
    struct CreatureControl* cctrl = creature_control_get_from_thing(thing);
    cctrl->target_room_id = 0;
    struct Room* room = get_room_thing_is_on(thing);
    if (!room_initially_valid_as_type_for_thing(room, get_room_role_for_job(Job_TAKE_FEED), thing))
    {
        WARNLOG("Room %s owned by player %d is invalid for %s index %d",
            room_code_name(room->kind),(int)room->owner,thing_model_name(thing),(int)thing->index);
        set_start_state(thing);
        return 0;
    }
    if (!creature_able_to_eat(thing)){
        set_start_state(thing);
        return 0;
    }
    person_search_for_food_again(thing, room);
    return 1;
}

short creature_eat(struct Thing *thing)
{
    struct CreatureControl* cctrl = creature_control_get_from_thing(thing);
    if (cctrl->instance_id != CrInst_EAT)
        internal_set_thing_state(thing, thing->continue_state);
    return 1;
}

short creature_eating_at_garden(struct Thing *creatng)
{
    struct CreatureControl* cctrl = creature_control_get_from_thing(creatng);
    struct Thing *food = thing_get(cctrl->eating.foodtng_idx);
    struct Room *room = get_room_thing_is_on(creatng);
    const RoomRole role = get_room_role_for_job(Job_TAKE_FEED);
    if (!room_initially_valid_as_type_for_thing(room, role, creatng))
    {
        set_start_state(creatng);
        return 0;
    }

    if (!thing_exists(food) || !thing_can_be_eaten(food) || get_room_thing_is_on(food) != room
        || get_chessboard_distance(&creatng->mappos, &food->mappos) > COORD_PER_STL * 3 / 2)
        return person_search_for_food_again(creatng, room);

    cctrl->eating.foodtng_idx = 0;
    cctrl->target_room_id = 0;
    person_eat_food(creatng, food, room);
    return 1;
}

short creature_to_garden(struct Thing *creatng)
{
    struct Room *nroom;
    struct CreatureControl* cctrl = creature_control_get_from_thing(creatng);
    if (cctrl->hunger_amount == 0) {
        set_start_state(creatng);
        return 0;
    }
    // Sit down to a Tavern meal while one is in store, before any Hatchery.
    if (creature_head_for_tavern_meal(creatng))
        return 1;
    RoomRole job_rrole = get_room_role_for_job(Job_TAKE_FEED);
    struct CreatureModelConfig* crconf = creature_stats_get_from_thing(creatng);
    if (!player_has_room_of_role(creatng->owner, job_rrole))
    {
        // No room for feeding creatures
        event_create_event_or_update_nearby_existing_event(0, 0, EvKind_CreatrHungry, creatng->owner, 0);
        output_room_message(creatng->owner, find_first_roomkind_with_role(job_rrole), OMsg_RoomNeeded);
        nroom = INVALID_ROOM;
    } else
    {
        // Try to find one which has plenty of food
        nroom = find_nearest_room_of_role_for_thing_with_used_capacity(creatng, creatng->owner, job_rrole, NavRtF_Default, crconf->hunger_fill+1);
        if (room_is_invalid(nroom)) {
            // If not found, maybe at least one chicken?
            nroom = find_nearest_room_of_role_for_thing_with_used_capacity(creatng, creatng->owner, job_rrole, NavRtF_Default, 1);
        }
        if (room_is_invalid(nroom)) {
            // No correct room - but check what exactly is the problem
            nroom = find_nearest_room_of_role_for_thing(creatng, creatng->owner, job_rrole, NavRtF_Default);
            if (room_is_invalid(nroom)) {
                // There seem to be a correct room, but we can't reach it
                output_room_message(creatng->owner, find_first_roomkind_with_role(job_rrole), OMsg_RoomNoRoute);
            } else
            {
                // The room is reachable, so it probably has just no food
                event_create_event_or_update_nearby_existing_event(0, 0, EvKind_CreatrHungry, creatng->owner, 0);
                output_room_message(creatng->owner, find_first_roomkind_with_role(job_rrole), OMsg_RoomTooSmall);
            }
        }
    }
    // Apply anger if there's no room (note that anger isn't applied if room is just empty)
    if (room_is_invalid(nroom))
    {
        anger_apply_anger_to_creature(creatng, crconf->annoy_no_hatchery, AngR_Hungry, 1);
        set_start_state(creatng);
        return 0;
    }
    return person_search_for_food_again(creatng, nroom);
}

/******************************************************************************/
