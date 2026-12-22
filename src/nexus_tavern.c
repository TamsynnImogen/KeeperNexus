/******************************************************************************/
/** @file nexus_tavern.c
 *     Keeper Nexus Tavern: meals in store, restocked from the Hatchery by
 *     workers and from prisoners roasted on the spit.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "nexus_tavern.h"

#include "bflib_planar.h"
#include "config_creature.h"
#include "config_objects.h"
#include "config_rules.h"
#include "config_terrain.h"
#include "creature_control.h"
#include "creature_instances.h"
#include "creature_states.h"
#include "creature_states_mood.h"
#include "creature_states_spdig.h"
#include "dungeon_data.h"
#include "game_legacy.h"
#include "lua_triggers.h"
#include "map_data.h"
#include "player_utils.h"
#include "room_data.h"
#include "room_list.h"
#include "room_mesh.h"
#include "slab_data.h"
#include "spdigger_stack.h"
#include "thing_creature.h"
#include "thing_effects.h"
#include "thing_list.h"
#include "thing_navigate.h"
#include "thing_objects.h"
#include "thing_physics.h"
#include "thing_stats.h"
#include "post_inc.h"

// Defined in creature_states_spdig.c without a header declaration.
long digger_work_experience(struct Thing *spdigtng);

/******************************************************************************/
// Meals

static TbBool room_is_players_tavern(const struct Room *room, PlayerNumber owner)
{
    return room_exists(room) && room_role_matches(room->kind, RoRoF_Tavern) && room->owner == owner;
}

TbBool tavern_has_meal_for(struct Thing *creatng)
{
    if (!player_has_room_of_role(creatng->owner, RoRoF_Tavern))
        return false;
    struct Room *room = find_nearest_room_of_role_for_thing_with_used_capacity(creatng, creatng->owner,
        RoRoF_Tavern, NavRtF_Default, 1);
    return !room_is_invalid(room);
}

/** Send a hungry creature to sit down somewhere in the nearest stocked Tavern. */
TbBool creature_head_for_tavern_meal(struct Thing *creatng)
{
    if (!player_has_room_of_role(creatng->owner, RoRoF_Tavern))
        return false;
    struct Room *room = find_nearest_room_of_role_for_thing_with_used_capacity(creatng, creatng->owner,
        RoRoF_Tavern, NavRtF_Default, 1);
    struct Coord3d pos;
    if (room_is_invalid(room) || !find_random_valid_position_for_thing_in_room(creatng, room, &pos)
        || !setup_person_move_to_coord(creatng, &pos, NavRtF_Default))
        return false;
    struct CreatureControl *cctrl = creature_control_get_from_thing(creatng);
    cctrl->target_room_id = room->index;
    creatng->continue_state = CrSt_CreatureEatingAtTavern;
    return true;
}

short creature_eating_at_tavern(struct Thing *creatng)
{
    struct CreatureControl *cctrl = creature_control_get_from_thing(creatng);
    cctrl->target_room_id = 0;
    struct Room *room = get_room_thing_is_on(creatng);
    if (!room_is_players_tavern(room, creatng->owner) || room->used_capacity == 0)
    {
        // The meals ran out on the way: look again, which may mean the Hatchery.
        internal_set_thing_state(creatng, CrSt_CreatureToGarden);
        return CrStRet_Modified;
    }
    room->used_capacity--;
    const long old_hunger_level = cctrl->hunger_level;
    internal_set_thing_state(creatng, CrSt_CreatureEat);
    set_creature_instance(creatng, CrInst_EAT, 0, 0);
    creatng->continue_state = CrSt_CreatureToGarden;
    anger_set_creature_anger(creatng, 0, AngR_Hungry);
    const struct CreatureModelConfig *crconf = creature_stats_get_from_thing(creatng);
    if (crconf->annoy_eat_food > 0 || old_hunger_level > (long)crconf->hunger_rate)
        anger_apply_anger_to_creature(creatng, crconf->annoy_eat_food, AngR_Other, 1);
    // A sit-down meal cheers a creature up more than a chicken in the Hatchery.
    anger_apply_anger_to_creature(creatng, -20, AngR_Other, 1);
    get_dungeon(creatng->owner)->lvstats.chickens_eaten++;
    return CrStRet_Modified;
}

/******************************************************************************/
// Restocking from the Hatchery

static TbBool chicken_in_players_hatchery(const struct Thing *thing, PlayerNumber owner)
{
    if (!thing_exists(thing) || thing->class_id != TCls_Object || !object_is_mature_food(thing)
        || thing_is_dragged_or_pulled(thing) || thing->owner != owner)
        return false;
    const struct Room *room = get_room_thing_is_on(thing);
    return room_exists(room) && room_role_matches(room->kind, RoRoF_FoodStorage) && room->owner == owner;
}

static struct Thing *hatchery_chicken_at(MapSubtlCoord x, MapSubtlCoord y, PlayerNumber owner)
{
    const struct Map *mapblk = get_map_block_at(x, y);
    long i = get_mapwho_thing_index(mapblk);
    for (unsigned long k = 0; i != 0 && k <= THINGS_COUNT; ++k)
    {
        struct Thing *thing = thing_get(i);
        if (thing_is_invalid(thing))
            break;
        i = thing->next_on_mapblk;
        if (chicken_in_players_hatchery(thing, owner))
            return thing;
    }
    return INVALID_THING;
}

/** Whether another worker is already heading for this chicken. */
static TbBool chicken_claimed_by_other_worker(const struct Thing *creatng, const struct Thing *chicken)
{
    const struct Dungeon *dungeon = get_dungeon(creatng->owner);
    long i = dungeon->digger_list_start;
    for (unsigned long k = 0; i != 0 && k <= CREATURES_COUNT; ++k)
    {
        const struct Thing *thing = thing_get(i);
        if (!thing_is_creature(thing))
            break;
        const struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
        i = cctrl->players_next_creature_idx;
        if (thing != creatng && cctrl->pickup_object_id == chicken->index
            && (thing->active_state == CrSt_ImpTakesTavernFood || thing->continue_state == CrSt_ImpTakesTavernFood))
            return true;
    }
    return false;
}

/** Workers already on their way with food, or about to fetch it. */
static int tavern_food_in_transit(const struct Dungeon *dungeon)
{
    int count = 0;
    long i = dungeon->digger_list_start;
    for (unsigned long k = 0; i != 0 && k <= CREATURES_COUNT; ++k)
    {
        const struct Thing *thing = thing_get(i);
        if (!thing_is_creature(thing))
            break;
        const struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
        i = cctrl->players_next_creature_idx;
        const CrtrStateId state = get_creature_state_besides_interruptions(thing);
        if (state == CrSt_ImpDeliversTavernFood || state == CrSt_ImpTakesTavernFood
            || thing->continue_state == CrSt_ImpTakesTavernFood)
            count++;
    }
    return count;
}

/** Meals wanted across the player's Taverns. A Tavern asks for food once it
 *  is half empty, and then for enough to fill it. */
static int tavern_meals_wanted(const struct Dungeon *dungeon)
{
    int wanted = 0;
    for (RoomKind kind = 1; kind < game.conf.slab_conf.room_types_count; ++kind)
    {
        if (!room_role_matches(kind, RoRoF_Tavern))
            continue;
        struct Room *room = room_get(dungeon->room_list_start[kind]);
        for (int visited = 0; room_exists(room) && visited < ROOMS_COUNT; ++visited)
        {
            if (room->used_capacity * 2 <= room->total_capacity)
                wanted += room->total_capacity - room->used_capacity;
            room = room_get(room->next_of_owner);
        }
    }
    return wanted - tavern_food_in_transit(dungeon);
}

int add_tavern_food_to_imp_stack(struct Dungeon *dungeon, int max_tasks)
{
    int wanted = min(tavern_meals_wanted(dungeon), max_tasks);
    const struct StructureList *slist = get_list_for_thing_class(TCls_Object);
    long i = slist->index;
    for (unsigned long k = 0; i != 0 && wanted > 0 && k <= slist->count; ++k)
    {
        if (dungeon->digger_stack_length >= DIGGER_TASK_MAX_COUNT)
            break;
        struct Thing *thing = thing_get(i);
        if (thing_is_invalid(thing))
            break;
        i = thing->next_of_class;
        if (!chicken_in_players_hatchery(thing, dungeon->owner))
            continue;
        const SubtlCodedCoords stl_num = get_subtile_number(thing->mappos.x.stl.num, thing->mappos.y.stl.num);
        if (!add_to_dungeon_imp_stack_using_pos(stl_num, DigTsk_FetchTavernFood, dungeon))
            break;
        wanted--;
    }
    return wanted;
}

long check_out_worker_fetch_tavern_food(struct Thing *creatng, struct DiggerStack *dstack)
{
    const MapSubtlCoord x = stl_num_decode_x(dstack->stl_num), y = stl_num_decode_y(dstack->stl_num);
    if (tavern_meals_wanted(get_dungeon(creatng->owner)) <= 0)
    {
        dstack->task_type = DigTsk_None;
        return -1;
    }
    struct Thing *chicken = hatchery_chicken_at(x, y, creatng->owner);
    if (thing_is_invalid(chicken))
    {
        dstack->task_type = DigTsk_None;
        return -1;
    }
    if (imp_will_soon_be_working_at_excluding(creatng, x, y) || chicken_claimed_by_other_worker(creatng, chicken))
        return 0;
    if (!setup_person_move_to_position(creatng, x, y, NavRtF_Default))
        return 0;
    struct CreatureControl *cctrl = creature_control_get_from_thing(creatng);
    cctrl->pickup_object_id = chicken->index;
    cctrl->turns_at_job = 0;
    creatng->continue_state = CrSt_ImpTakesTavernFood;
    return 1;
}

/** At the Hatchery: bag the chicken and drag the sack to a Tavern. */
short imp_takes_tavern_food(struct Thing *creatng)
{
    struct CreatureControl *cctrl = creature_control_get_from_thing(creatng);
    struct Thing *chicken = thing_get(cctrl->pickup_object_id);
    if (!chicken_in_players_hatchery(chicken, creatng->owner))
    {
        set_start_state(creatng);
        return CrStRet_ResetFail;
    }
    // Chickens wander, so follow one a few times before giving up.
    if (get_chessboard_distance(&creatng->mappos, &chicken->mappos) >= subtile_coord(2, 0))
    {
        if (++cctrl->turns_at_job < 4 && setup_person_move_to_coord(creatng, &chicken->mappos, NavRtF_Default))
        {
            creatng->continue_state = CrSt_ImpTakesTavernFood;
            return CrStRet_Modified;
        }
        set_start_state(creatng);
        return CrStRet_ResetFail;
    }
    struct Room *destination = find_nearest_room_of_role_for_thing_with_spare_capacity(creatng, creatng->owner,
        RoRoF_Tavern, NavRtF_Default, 1);
    struct Coord3d pos;
    if (room_is_invalid(destination) || !find_random_valid_position_for_thing_in_room_avoiding_object(creatng, destination, &pos))
    {
        set_start_state(creatng);
        return CrStRet_ResetFail;
    }
    // Take the chicken out of the Hatchery's count, as eating it would.
    struct Room *hatchery = get_room_thing_is_on(chicken);
    const int required = get_required_room_capacity_for_object(RoRoF_FoodStorage, chicken->model, 0);
    if (hatchery->used_capacity >= required)
        hatchery->used_capacity -= required;
    create_effect(&chicken->mappos, TngEff_FeatherPuff, creatng->owner);
    lua_on_object_destroyed(chicken);
    delete_thing_structure(chicken, 0);
    cctrl->pickup_object_id = 0;

    struct Thing *sack = create_object(&creatng->mappos, ObjMdl_TavernSupplies, creatng->owner, -1);
    if (thing_is_invalid(sack))
    {
        set_start_state(creatng);
        return CrStRet_ResetFail;
    }
    if (!setup_person_move_backwards_to_coord(creatng, &pos, NavRtF_Default))
    {
        // The sack spills back into a chicken where it lies.
        set_start_state(creatng);
        return CrStRet_ResetFail;
    }
    creature_drag_object(creatng, sack);
    creatng->continue_state = CrSt_ImpDeliversTavernFood;
    return CrStRet_Modified;
}

short imp_delivers_tavern_food(struct Thing *creatng)
{
    struct CreatureControl *cctrl = creature_control_get_from_thing(creatng);
    struct Thing *sack = thing_get(cctrl->dragtng_idx);
    if (!thing_exists(sack) || sack->model != ObjMdl_TavernSupplies)
    {
        set_start_state(creatng);
        return CrStRet_ResetFail;
    }
    struct Room *room = get_room_thing_is_on(creatng);
    if (!room_is_players_tavern(room, creatng->owner) || room->used_capacity >= room->total_capacity)
    {
        if (!room_is_invalid(room) && creature_drop_thing_to_another_room(creatng, room, RoRoF_Tavern))
        {
            creatng->continue_state = CrSt_ImpDeliversTavernFood;
            return CrStRet_Modified;
        }
        // Nowhere to take it: drop the sack, which spills back into a chicken.
        creature_drop_dragged_object(creatng, sack);
        set_start_state(creatng);
        return CrStRet_ResetFail;
    }
    creature_drop_dragged_object(creatng, sack);
    delete_thing_structure(sack, 0);
    room->used_capacity++;
    create_effect_element(&creatng->mappos, TngEffElm_YellowTwinkle, creatng->owner);
    set_start_state(creatng);
    if (game.conf.rules[creatng->owner].workers.digger_work_experience != 0)
    {
        cctrl->exp_points += digger_work_experience(creatng);
        check_experience_upgrade(creatng);
    }
    return CrStRet_ResetOk;
}

/** A sack nobody is dragging spills back into a live chicken. */
TngUpdateRet nexus_update_tavern_supplies(struct Thing *sack)
{
    if (thing_is_dragged_or_pulled(sack))
        return TUFRet_Unchanged;
    const struct SlabMap *slab = get_slabmap_for_subtile(sack->mappos.x.stl.num, sack->mappos.y.stl.num);
    const PlayerNumber owner = slabmap_owner(slab);
    struct Thing *chicken = create_object(&sack->mappos, ObjMdl_ChickenMature, owner, -1);
    if (!thing_is_invalid(chicken))
        chicken->food.life_remaining = game.conf.rules[owner].gameplay.food_life_out_of_hatchery;
    create_effect(&sack->mappos, TngEff_FeatherPuff, owner);
    delete_thing_structure(sack, 0);
    return TUFRet_Deleted;
}

/******************************************************************************/
// The spit

/** The spit stands at the mouth of the bread oven, which faces +y from the
 *  centre slab. Rooms too small for an oven roast at their centre. */
TbBool tavern_spit_position(const struct Room *room, struct Coord3d *pos, struct Coord3d *oven)
{
    if (!room_exists(room))
        return false;
    const MapSubtlCoord cx = room->central_stl_x, cy = room->central_stl_y;
    oven->x.val = subtile_coord_center(cx);
    oven->y.val = subtile_coord_center(cy);
    oven->z.val = 0;
    *pos = *oven;
    if (room_decor_layout_at(subtile_slab(cx), subtile_slab(cy))->part == TavernBakeOven)
        pos->y.val = subtile_coord_center(cy + 2) - 48;
    pos->z.val = get_floor_height_at(pos);
    oven->z.val = pos->z.val;
    return true;
}

short creature_to_tavern_spit(struct Thing *creatng)
{
    struct Room *room = get_room_thing_is_on(creatng);
    struct Coord3d pos, oven;
    if (!room_exists(room) || !room_role_matches(room->kind, RoRoF_Tavern) || !tavern_spit_position(room, &pos, &oven))
    {
        set_start_state(creatng);
        return CrStRet_ResetFail;
    }
    creatng->movement_flags &= ~TMvF_Flying;
    struct CreatureControl *cctrl = creature_control_get_from_thing(creatng);
    // Close is close enough: a large prisoner cannot squeeze right up to the oven.
    // One that cannot get there at all is roasted where it stands.
    if (get_chessboard_distance(&creatng->mappos, &pos) > subtile_coord(1, 0)
        && ++cctrl->turns_at_job < 200 && creature_move_to(creatng, &pos, cctrl->max_speed, 0, 0) == 0)
        return CrStRet_Unchanged;
    creature_turn_to_face(creatng, &oven);
    creature_set_speed(creatng, 0);
    cctrl->turns_at_job = 0;
    creatng->creature.gold_carried = 0;
    internal_set_thing_state(creatng, CrSt_RoastingAtTavern);
    return CrStRet_Modified;
}

short roasting_at_tavern(struct Thing *creatng)
{
    struct Room *room = get_room_thing_is_on(creatng);
    if (!room_exists(room) || !room_role_matches(room->kind, RoRoF_Tavern))
    {
        set_start_state(creatng);
        return CrStRet_ResetFail;
    }
    struct CreatureControl *cctrl = creature_control_get_from_thing(creatng);
    struct Coord3d pos, oven;
    tavern_spit_position(room, &pos, &oven);
    creature_turn_to_face(creatng, &oven);
    creatng->movement_flags &= ~TMvF_Flying;
    cctrl->turns_at_job++;
    if (cctrl->turns_at_job % 4 == 0)
    {
        // Flames lick round the prisoner, and smoke rises from the oven. The small
        // coloured flames are reserved for room ownership and hidden on kit floors.
        struct Coord3d flame = creatng->mappos;
        flame.x.val += (cctrl->turns_at_job * 37) % 96 - 48;
        flame.y.val += (cctrl->turns_at_job * 53) % 96 - 48;
        flame.z.val += 32 + (cctrl->turns_at_job * 29) % 160;
        create_effect_element(&flame, TngEffElm_RedFlameBig, room->owner);
        if (cctrl->turns_at_job % 16 == 0)
        {
            struct Coord3d smoke = oven;
            smoke.z.val += 320;
            create_effect_element(&smoke, TngEffElm_RedSmokePuff, room->owner);
        }
    }
    if (cctrl->turns_at_job < TAVERN_ROAST_TURNS)
        return CrStRet_Unchanged;

    const int meals = TAVERN_ROAST_MEALS_BASE + cctrl->exp_level / 2;
    room->used_capacity = min((int)room->total_capacity, (int)room->used_capacity + meals);
    struct Coord3d at = creatng->mappos;
    kill_creature(creatng, INVALID_THING, -1, CrDed_NoEffects | CrDed_NoUnconscious | CrDed_NotReallyDying);
    create_effect(&at, TngEff_BallPuffOrange, room->owner);
    return CrStRet_Deleted;
}
