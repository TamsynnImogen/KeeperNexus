/******************************************************************************/
// Free implementation of Bullfrog's Dungeon Keeper strategy game.
/******************************************************************************/
/** @file room_entrance.c
 *     Entrance maintain functions.
 * @par Purpose:
 *     Functions to create and use entrances.
 * @par Comment:
 *     None.
 * @author   Tomasz Lis
 * @date     07 Apr 2011 - 19 Nov 2012
 * @par  Copying and copyrights:
 *     This program is free software; you can redistribute it and/or modify
 *     it under the terms of the GNU General Public License as published by
 *     the Free Software Foundation; either version 2 of the License, or
 *     (at your option) any later version.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "room_entrance.h"
#include "room_mesh.h"
#include "room_jobs.h"
#include "keeperfx.hpp"
#include "globals.h"
#include "bflib_basics.h"
#include "bflib_math.h"
#include "creature_control.h"
#include "room_data.h"
#include "room_lair.h"
#include "player_data.h"
#include "player_instances.h"
#include "map_utils.h"
#include "dungeon_data.h"
#include "dungeon_stats.h"
#include "player_utils.h"
#include "thing_data.h"
#include "thing_effects.h"
#include "thing_navigate.h"
#include "creature_states.h"
#include "config_creature.h"
#include "config_terrain.h"
#include "gui_soundmsgs.h"
#include "game_legacy.h"
#include "post_inc.h"
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/******************************************************************************/
/******************************************************************************/
#ifdef __cplusplus
}
#endif
/******************************************************************************/
unsigned char get_entrance_room_colour(const struct Room *room)
{
    if (room->owner != game.neutral_player_num && room->owner != PLAYER_NEUTRAL)
        return get_player_color_idx(room->owner);

    // Each team has one second at the normal 20 turns per second.
    enum { PortalColourTurns = 20 };
    unsigned char colour = (get_gameturn() / PortalColourTurns) % (COLOURS_COUNT - 1);
    return colour >= PLAYER_NEUTRAL ? colour + 1 : colour;
}

void process_entrance_smoke(const struct Room *room)
{
    enum { SmokeSpawnInterval = 3 };
    const GameTurn turn = get_gameturn() + room->index;
    if (turn % SmokeSpawnInterval != 0)
        return;

    const struct Around *source = &small_around[(turn / SmokeSpawnInterval) % SMALL_AROUND_LENGTH];
    const int radius = room->slabs_count == 1 ? 55 : 160;
    struct Coord3d pos;
    set_coords_to_subtile_center(&pos, room->central_stl_x, room->central_stl_y, 1);
    pos.x.val += source->delta_x * radius;
    pos.y.val += source->delta_y * radius;
    pos.z.val += COORD_PER_STL / 2;
    const struct PropMeshPart *mesh = get_gateway_mesh();
    if (mesh && mesh[PortalOrrery].faces && (room->slabs_count == 9 || room->slabs_count == 1))
        return; // The original kit renders its own mist in the current team colour.
    create_team_smoke(&pos, room->owner, get_entrance_room_colour(room), room->slabs_count == 1 ? 70 : 128);
}

struct Thing *create_creature_at_entrance(struct Room * room, ThingModel crkind)
{
    struct Coord3d pos;
    pos.x.val = subtile_coord_center(room->central_stl_x);
    pos.y.val = subtile_coord_center(room->central_stl_y);
    pos.z.val = get_floor_height_at(&pos);
    struct Thing* creatng = create_creature(&pos, crkind, room->owner);
    if (thing_is_invalid(creatng)) {
        ERRORLOG("Cannot create creature %s for player %d entrance",creature_code_name(crkind),(int)room->owner);
        return INVALID_THING;
    }
    struct Dungeon* dungeon = get_dungeon(room->owner);
    if (!dungeon_invalid(dungeon))
    {
        if (dungeon->creature_entrance_level > 0)
        {
            set_creature_level(creatng, dungeon->creature_entrance_level);
        }
    }
    mark_creature_joined_dungeon(creatng);
    if (room->owner != game.neutral_player_num)
    {
        dungeon->lvstats.creatures_attracted++;
    }
    struct Thing* heartng = get_player_soul_container(room->owner);
    TRACE_THING(heartng);
    if (thing_exists(heartng))
    {
        const TbBool uses_portal = scenery_mesh_passage_at(room->central_stl_x, room->central_stl_y) == SceneryPassage_Portal;
        if (setup_person_move_to_heart(creatng, heartng, uses_portal ? NavRtF_UsePortal : NavRtF_Default)) {
            creatng->continue_state = CrSt_CreaturePresentToDungeonHeart;
        } else {
            heartng = INVALID_THING;
        }
    }
    if (!thing_exists(heartng))
    {
        set_start_state(creatng);
    }
    return creatng;
}

TbBool setup_creature_portal_departure(struct Thing *creature, struct Room *room)
{
    if (scenery_mesh_passage_at(room->central_stl_x, room->central_stl_y) == SceneryPassage_Portal)
        return setup_person_move_to_position(creature, room->central_stl_x, room->central_stl_y, NavRtF_UsePortal);
    return creature_setup_random_move_for_job_in_room(creature, room, Job_EXEMPT, NavRtF_Default);
}

TbBool generation_due_for_dungeon(struct Dungeon * dungeon)
{
    if (!creature_count_below_map_limit(0))
    {
        SYNCDBG(9, "At map limit");
        return false;
    }

    if ( (game.armageddon_cast_turn == 0) || (game.conf.rules[game.armageddon_caster_idx].magic.armageddon_count_down + game.armageddon_cast_turn > get_gameturn()) )
    {
        if ( (dungeon->turns_between_entrance_generation != -1) &&
             (get_gameturn() - dungeon->last_entrance_generation_gameturn >= dungeon->turns_between_entrance_generation) ) {
            SYNCDBG(9,"Due confirmed");
            return true;
        }
    }
    SYNCDBG(9,"Due negative");
    return false;
}

static TbBool generation_available_to_dungeon(const struct Dungeon *dungeon, RoomRole spawn_role)
{
    SYNCDBG(9,"Starting");
    if (!dungeon_has_room_of_role(dungeon, spawn_role))
        return false;
    if (((game.conf.rules[game.armageddon_caster_idx].magic.armageddon_count_down + game.armageddon_cast_turn) > get_gameturn()) && (game.armageddon_cast_turn > 0)) //No new creatures during armageddon
        return false;
    return ((long)dungeon->num_active_creatrs < (long)dungeon->max_creatures_attracted);
}

long calculate_attractive_room_quantity(RoomKind room_kind, PlayerNumber plyr_idx, int crmodel)
{
    struct Dungeon* dungeon = get_dungeon(plyr_idx);
    long slabs_count = get_room_slabs_count(plyr_idx, room_kind);
    long used_fraction;
    switch (room_kind)
    {
    case RoK_LAIR:
    case RoK_BEAST_DEN:
        // Add one attractiveness per 2 unused slabs in the room
        used_fraction = get_room_kind_used_capacity_fraction(plyr_idx, room_kind);
        return (slabs_count * (256-used_fraction)) / 256 / 2 - (long)dungeon->owned_creatures_of_model[crmodel];
    case RoK_DUNGHEART:
    case RoK_BRIDGE:
        // Add one attractiveness per 9 slabs of such room
        return slabs_count / 9 - (long)dungeon->owned_creatures_of_model[crmodel];
    case RoK_ENTRANCE:
    case RoK_LIBRARY:
    case RoK_PRISON:
    case RoK_TORTURE:
    case RoK_TRAINING:
    case RoK_SCAVENGER:
    case RoK_TEMPLE:
    case RoK_GRAVEYARD:
    case RoK_BARRACKS:
    case RoK_GUARDPOST:
        // Add one attractiveness per 3 slabs of such room
        return slabs_count / 3 - (long)dungeon->owned_creatures_of_model[crmodel];
    case RoK_WORKSHOP:
    case RoK_GARDEN:
        // Add one attractiveness per 4 slabs of such room
        return slabs_count / 4 - (long)dungeon->owned_creatures_of_model[crmodel];
    case RoK_TREASURE:
        // Add one attractiveness per 3 used slabs in the room
        used_fraction = get_room_kind_used_capacity_fraction(plyr_idx, room_kind);
        return (slabs_count * used_fraction) / 256 / 3;
    case RoK_NONE:
    default:
        return 0;
    }
}

static long calculate_excess_attraction_for_creature(ThingModel crmodel, PlayerNumber plyr_idx)
{
    SYNCDBG(11, "Starting");

    struct CreatureModelConfig* stats = creature_stats_get(crmodel);
    long excess_attraction = 0;
    for (int i = 0; i < ENTRANCE_ROOMS_COUNT; i++)
    {
        RoomKind room_kind = stats->entrance_rooms[i];
        if ((room_kind != RoK_NONE) && (stats->entrance_slabs_req[i] > 0)) {
            // First room adds fully to attraction, second adds only 1/2, third adds 1/3
            excess_attraction += calculate_attractive_room_quantity(room_kind, plyr_idx, crmodel) / (i+1);
        }
    }
    return excess_attraction;
}

static TbBool creature_meets_attraction_requirements(const struct Dungeon *dungeon, ThingModel crmodel)
{
    SYNCDBG(11, "Starting for creature model %s", creature_code_name(crmodel));

    // Not allowed creatures can never be attracted
    if (!dungeon->creature_allowed[crmodel]) {
        SYNCDBG(11, "The %s is not allowed for player %d", creature_code_name(crmodel),(int)dungeon->owner);
        return false;
    }

    // Enabled creatures don't need additional conditions to be met
    if (dungeon->creature_force_enabled[crmodel] > dungeon->creature_models_joined[crmodel]) {
        SYNCDBG(11, "The %s is forced for player %d", creature_code_name(crmodel),(int)dungeon->owner);
        return true;
    }

    // Typical way is to allow creatures which meet attraction conditions
    struct CreatureModelConfig* stats = creature_stats_get(crmodel);

    // Check if we've got rooms of enough size for attraction
    for (int i = 0; i < ENTRANCE_ROOMS_COUNT; ++i)
    {
        RoomKind room_kind = stats->entrance_rooms[i];

        if (room_kind != RoK_NONE) {
            int slabs_count = get_room_slabs_count(dungeon->owner, room_kind);
            if (room_kind == RoK_LAIR && creature_model_is_beast(crmodel))
                slabs_count += get_room_slabs_count(dungeon->owner, RoK_BEAST_DEN);

            if (slabs_count < stats->entrance_slabs_req[i]) {
                SYNCDBG(11, "The %s needs more %s space for player %d", creature_code_name(crmodel),room_code_name(room_kind),(int)dungeon->owner);
                return false;
            }
        }
    }

    return true;
}

long count_player_available_creatures_of_model(PlayerNumber plyr_idx, ThingModel crmodel)
{
    const struct Dungeon *dungeon = get_dungeon(plyr_idx);
    const TbBool has_pit = dungeon_has_room_of_role(dungeon, RoRoF_CrPitSpawn);
    int64_t count = 0;
    for (ThingModel kind = 1; kind < game.conf.crtr_conf.model_count; kind++)
    {
        const int32_t pit_count = has_pit && creature_model_is_beast(kind) ? game.pit_pool.crtr_kind[kind] : 0;
        const int32_t portal_count = game.pool.crtr_kind[kind];
        if ((portal_count > 0 || pit_count > 0) && creature_model_matches_model(kind, plyr_idx, crmodel)
            && creature_meets_attraction_requirements(dungeon, kind))
        {
            count += (int64_t)max(portal_count, 0) + max(pit_count, 0);
        }
    }
    return min(count, dungeon->max_creatures_attracted - (long)dungeon->num_active_creatrs);
}

TbBool remove_creature_from_generate_pool(ThingModel crmodel)
{
    if (game.pool.crtr_kind[crmodel] > INT32_MIN)
    {
        game.pool.crtr_kind[crmodel]--;
        return true;
    }
    WARNLOG("Could not remove creature %s from the creature pool", creature_code_name(crmodel));
    return false;
}

static int calculate_creature_to_generate_for_dungeon(const struct Dungeon *dungeon, const struct CreaturePool *pool, TbBool pit)
{
    //cumulative frequency
    long crmodel;

    SYNCDBG(9,"Starting");

    long cum_freq = 0;
    long gen_count = 0;
    long crtr_freq[CREATURE_TYPES_MAX];
    crtr_freq[0] = 0;
    for (crmodel = 1; crmodel < game.conf.crtr_conf.model_count; crmodel++)
    {
        if (pool->crtr_kind[crmodel] > 0 && (!pit || creature_model_is_beast(crmodel))
            && creature_meets_attraction_requirements(dungeon, crmodel))
        {
            struct CreatureModelConfig* crconf = creature_stats_get(crmodel);

            gen_count += 1;

            long score = (long)crconf->entrance_score + calculate_excess_attraction_for_creature(crmodel, dungeon->owner);
            if (score < 1) {
                score = 1;
            }
            cum_freq += score;
            crtr_freq[crmodel] = cum_freq;
        } else
        {
            crtr_freq[crmodel] = 0;
        }
    }

    SYNCDBG(19,"Getting random out of %d creature models",(int)gen_count);
    // Select a creature kind to generate based on score we've got for every kind
    // Scores define a chance of being generated.
    if (gen_count > 0)
    {
        if (cum_freq > 0)
        {
            long rnd = PLAYER_RANDOM(dungeon->owner, cum_freq);

            crmodel = 1;
            while (rnd >= crtr_freq[crmodel])
            {
                crmodel++;
                if (crmodel >= game.conf.crtr_conf.model_count) {
                    ERRORLOG("Internal problem; got outside of cummulative range.");
                    return 0;
                }
            }

            return crmodel;
        } else
        {
            ERRORLOG("Bad configuration; creature available but no scores for randomization.");
        }
    }

    return 0;
}

static void generate_creature_at_random_entrance(struct Dungeon *dungeon, ThingModel crmodel, RoomRole spawn_role, struct CreaturePool *pool)
{
    SYNCDBG(9,"Starting");

    struct Room* room = pick_random_room_of_role(dungeon->owner, spawn_role);
    if (room_is_invalid(room))
    {
        ERRORLOG("Could not get a random entrance for player %d",(int)dungeon->owner);
        return;
    }
    struct Thing* creatng = create_creature_at_entrance(room, crmodel);
    if (thing_is_invalid(creatng))
        return;
    if (spawn_role == RoRoF_CrPitSpawn)
        set_flag(creature_control_get_from_thing(creatng)->creature_control_flags, CCFlg_PitRecruit);
    pool->crtr_kind[crmodel]--;
}

static void generate_creature_for_dungeon(struct Dungeon *dungeon, RoomRole spawn_role, struct CreaturePool *pool)
{
    SYNCDBG(9,"Starting");
    ThingModel crmodel = calculate_creature_to_generate_for_dungeon(dungeon, pool, spawn_role == RoRoF_CrPitSpawn);

    if (crmodel > 0)
    {
        struct CreatureModelConfig* crconf = creature_stats_get(crmodel);
        long lair_space = calculate_free_lair_space_for_model(dungeon, crmodel);

        // Creature cannot enter dungeon unless player has enough gold
        if ((long)crconf->pay > dungeon->total_money_owned)
        {
            SYNCDBG(8,"The %s will not come as player %d has less than %d gold",creature_code_name(crmodel),(int)dungeon->owner,(int)crconf->pay);
            output_player_message(dungeon->owner, SMsg_GoldLow, MESSAGE_DURATION_TREASURY);
        }
        else if (lair_space >= 0)
        {
            // Creatures can only enter the dungeon if your Lair has space for them. But one homeless creature is also allowed.
            if (lair_space > 0) {
                SYNCDBG(8,"The %s will come to player %d",creature_code_name(crmodel),(int)dungeon->owner);
            } else {
                SYNCDBG(8,"The %s will come to player %d even though lair is full",creature_code_name(crmodel),(int)dungeon->owner);
            }
            generate_creature_at_random_entrance(dungeon, crmodel, spawn_role, pool);
        }
        else
        {
            // Lair is over capacity
            SYNCDBG(8,"The %s will not come as player %d has lair capacity exceeded",creature_code_name(crmodel),(int)dungeon->owner);
        }
        // Notify player they're out of lair space and play important EvKind_NoMoreLivingSet event for Computer Player.
        if (lair_space <= 0)
        {
            RoomKind rkind = find_first_available_roomkind_with_role(dungeon->owner, RoRoF_LairStorage);
            if (rkind == RoK_NONE) {
                rkind = find_first_roomkind_with_role(RoRoF_LairStorage);
            }
            if (dungeon_has_room_of_role(dungeon, RoRoF_LairStorage)) {
                event_create_event_or_update_nearby_existing_event(0, 0, EvKind_NoMoreLivingSet, dungeon->owner, 0);
                output_room_message(dungeon->owner, rkind, OMsg_RoomTooSmall);
            } else {
                output_room_message(dungeon->owner, rkind, OMsg_RoomNeeded);
            }
        }
    }
    else
    {
        SYNCDBG(9,"There is no creature for player %d",(int)dungeon->owner);
    }
}

void process_entrance_generation(void)
{
    SYNCDBG(8,"Starting");
    TbBool due = false;
    for (long i = 0; i < PLAYERS_COUNT; i++)
    {
        struct PlayerInfo* plyr = get_player(i);
        if (!player_exists(plyr)) {
            continue;
        }
        struct Dungeon* dungeon = get_players_dungeon(plyr);
        if (!dungeon_invalid(dungeon))
        {
            if (generation_due_for_dungeon(dungeon))
            {
                due = true;
                if (is_active_keeper(plyr) && (plyr->victory_state != VicS_LostLevel) )
                {
                    if (generation_available_to_dungeon(dungeon, RoRoF_CrPoolSpawn)) {
                        generate_creature_for_dungeon(dungeon, RoRoF_CrPoolSpawn, &game.pool);
                    }
                    if (generation_available_to_dungeon(dungeon, RoRoF_CrPitSpawn) && creature_count_below_map_limit(false)) {
                        generate_creature_for_dungeon(dungeon, RoRoF_CrPitSpawn, &game.pit_pool);
                    }
                    dungeon->last_entrance_generation_gameturn = get_gameturn();
                    dungeon->portal_scavenge_boost = 0;
                }
            }
        }
    }
    if (due)
    {
        if (game.armageddon_cast_turn == 0)
        {
            update_dungeons_scores();
            update_dungeon_generation_speeds();
        }
    }
}
/******************************************************************************/
static TbBool creature_pool_is_empty(const struct CreaturePool *pool)
{
    for (ThingModel kind = 1; kind < game.conf.crtr_conf.model_count; kind++)
    {
        if (pool->crtr_kind[kind] > 0)
            return false;
    }
    return true;
}

TbBool update_creature_pool_state(void)
{
    game.pool.is_empty = creature_pool_is_empty(&game.pool);
    game.pit_pool.is_empty = creature_pool_is_empty(&game.pit_pool);
    return true;
}

static void add_to_creature_pool(struct CreaturePool *pool, ThingModel kind, int32_t amount)
{
    pool->crtr_kind[kind] = clamp((int64_t)pool->crtr_kind[kind] + amount, INT32_MIN, INT32_MAX);
}

void add_creature_to_pool(ThingModel kind, int32_t amount)
{
    kind %= game.conf.crtr_conf.model_count;
    add_to_creature_pool(&game.pool, kind, amount);
}

TbBool add_creature_to_pit(ThingModel kind, int32_t amount)
{
    if (kind <= 0 || kind >= game.conf.crtr_conf.model_count || (amount > 0 && !creature_model_is_beast(kind)))
        return false;

    add_to_creature_pool(&game.pit_pool, kind, amount);
    return true;
}

void return_creature_to_recruitment_pool(const struct Thing *creature)
{
    const struct CreatureControl *control = creature_control_get_from_thing(creature);
    struct CreaturePool *pool = flag_is_set(control->creature_control_flags, CCFlg_PitRecruit) ? &game.pit_pool : &game.pool;
    add_to_creature_pool(pool, creature->model, 1);
}

void clear_creature_pool(void)
{
    memset(&game.pool,0,sizeof(struct CreaturePool));
    game.pool.is_empty = true;
}

void clear_creature_pit(void)
{
    memset(&game.pit_pool, 0, sizeof(game.pit_pool));
    game.pit_pool.is_empty = true;
}
