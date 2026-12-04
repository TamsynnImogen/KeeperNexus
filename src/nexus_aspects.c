#include "pre_inc.h"
#include "nexus_aspects.h"
#include "config.h"

#include "bflib_math.h"
#include "bflib_planar.h"
#include "config_creature.h"
#include "config_terrain.h"
#include "config_trapdoor.h"
#include "creature_control.h"
#include "creature_states.h"
#include "creature_states_mood.h"
#include "dungeon_data.h"
#include "game_legacy.h"
#include "magic_powers.h"
#include "map_blocks.h"
#include "map_columns.h"
#include "map_data.h"
#include "player_data.h"
#include "player_utils.h"
#include "power_hand.h"
#include "room_data.h"
#include "room_util.h"
#include "slab_data.h"
#include "terrain_wfto.h"
#include "thing_creature.h"
#include "thing_corpses.h"
#include "thing_data.h"
#include "thing_effects.h"
#include "thing_list.h"
#include "thing_navigate.h"
#include "thing_objects.h"
#include "thing_physics.h"
#include "thing_shots.h"
#include "thing_stats.h"
#include "thing_traps.h"
#include "post_inc.h"

enum { NexusSecond = 20 };

static const signed char cardinal[4][2] = {{0,-1}, {1,0}, {0,1}, {-1,0}};

static TbBool hostile(PlayerNumber owner, const struct Thing *thing)
{
    return thing->owner != owner && thing->owner != game.neutral_player_num
        && !players_are_mutual_allies(owner, thing->owner);
}

static TbBool within_zone(GameTurn until, int32_t pos, int x, int y, int radius)
{
    return until > get_gameturn() && abs(subtile_slab(stl_num_decode_x(pos)) - x) <= radius
        && abs(subtile_slab(stl_num_decode_y(pos)) - y) <= radius;
}

TbBool nexus_rally_prioritises(const struct Dungeon *dungeon, MapSubtlCoord x, MapSubtlCoord y)
{
    return within_zone(dungeon->nexus_rally_until, dungeon->nexus_rally_pos, subtile_slab(x), subtile_slab(y), 2);
}

TbBool nexus_impasse_blocks(MapSlabCoord x, MapSlabCoord y)
{
    for (PlayerNumber i = 0; i < PLAYERS_COUNT; ++i)
    {
        const struct Dungeon *d = get_dungeon(i);
        if (!dungeon_invalid(d) && within_zone(d->nexus_impasse_until, d->nexus_impasse_pos, x, y, 1))
            return true;
    }
    return false;
}

HitPoints nexus_terrain_damage(MapSlabCoord x, MapSlabCoord y, HitPoints damage)
{
    TbBool hot = false, cold = false;
    for (PlayerNumber i = 0; i < PLAYERS_COUNT; ++i)
    {
        const struct Dungeon *d = get_dungeon(i);
        if (dungeon_invalid(d))
            continue;
        hot |= within_zone(d->nexus_heat_until, d->nexus_heat_pos, x, y, 1);
        cold |= within_zone(d->nexus_chill_until, d->nexus_chill_pos, x, y, 1);
    }
    for (int i = 0; i < 4 && !cold; ++i)
    {
        const int nx = x + cardinal[i][0], ny = y + cardinal[i][1];
        const struct Thing *door = get_door_for_position(slab_subtile_center(nx), slab_subtile_center(ny));
        cold = thing_exists(door) && door->model == NexusGlacialDoor && door->door.is_locked
            && door->owner == slabmap_owner(get_slabmap_block(x, y));
    }
    if (hot == cold)
        return damage;
    return hot ? min((int64_t)damage * 2, INT32_MAX) : (damage + 1) / 2;
}

static void centre_ground(struct Coord3d *pos, int x, int y)
{
    set_coords_to_subtile_center(pos, x, y, 0);
    pos->z.val = get_floor_height_at(pos);
}

static void teleport_home(struct Thing *thing, PlayerNumber owner)
{
    struct Coord3d pos = *dungeon_get_essential_pos(owner);
    pos.z.val = get_floor_height_at(&pos);
    move_thing_in_map(thing, &pos);
    if (thing_in_wall_at(thing, &thing->mappos))
        move_creature_to_nearest_valid_position(thing);
    reset_interpolation_of_thing(thing);
    set_start_state(thing);
}

static ThingModel summon_model(const char *name, const char *fallback)
{
    const long model = creature_model_id(name);
    return model > 0 ? model : creature_model_id(fallback);
}

struct Thing *nexus_summon_at(const struct Coord3d *pos, ThingModel model, PlayerNumber owner, int level, int seconds)
{
    if (model <= 0 || !creature_count_below_map_limit(false))
        return INVALID_THING;
    struct Coord3d location = *pos;
    struct Thing *creature = create_creature(&location, model, owner);
    if (!thing_exists(creature))
        return INVALID_THING;
    init_creature_level(creature, level);
    if (thing_in_wall_at(creature, &creature->mappos) && !move_creature_to_nearest_valid_position(creature))
    {
        delete_thing_structure(creature, 0);
        return INVALID_THING;
    }
    if (seconds > 0)
    {
        struct CreatureControl *control = creature_control_get_from_thing(creature);
        add_creature_to_summon_list(get_dungeon(owner), creature->index);
        remove_first_creature(creature);
        control->summoner_idx = creature->index;
        control->unsummon_turn = get_gameturn() + seconds * NexusSecond;
        control->creature_state_flags |= TF2_SummonedCreature;
    }
    return creature;
}

static TbBool available_target(const struct Thing *thing)
{
    return thing_exists(thing) && thing->health > 0 && !thing_is_picked_up(thing);
}

TbBool nexus_power_can_target(PowerKind power, PlayerNumber owner, const struct Thing *target)
{
    if (!available_target(target))
        return false;
    if (power == NexusForge)
        return owner == target->owner && ((target->class_id == TCls_Trap) || (target->class_id == TCls_Door));
    if (power == NexusShackle)
        return (target->class_id == TCls_Trap) && hostile(owner, target);
    if (!thing_is_creature(target))
        return false;
    switch (power)
    {
    case NexusBloodMoney:
        return (target->owner == owner && !creature_is_kept_in_custody(target))
            || creature_is_kept_in_custody_by_player(target, owner);
    case NexusEnrage: case NexusRecall: case NexusGild:
        return target->owner == owner && !creature_is_kept_in_custody(target)
            && !creature_is_being_unconscious(target);
    default: return false;
    }
}

static void knockback(PlayerNumber owner, const struct Coord3d *pos, int radius, int damage, TbBool all)
{
    for (ThingIndex i = get_thing_class_list_head(TCls_Creature); i != 0;)
    {
        struct Thing *thing = thing_get(i);
        i = thing->next_of_class;
        if (!available_target(thing) || (!all && !hostile(owner, thing))
            || get_2d_distance(pos, &thing->mappos) > radius)
            continue;
        const long angle = get_angle_xy_to(pos, &thing->mappos);
        struct ComponentVector push = {
            distance_with_angle_to_coord_x(112, angle), distance_with_angle_to_coord_y(112, angle), 32,
        };
        apply_transitive_velocity_to_thing(thing, &push);
        if (damage > 0)
            apply_damage_to_thing_and_display_health(thing, damage, owner);
    }
}

static void change_temperature(struct Dungeon *dungeon, MapSubtlCoord x, MapSubtlCoord y, TbBool heat)
{
    const GameTurn until = get_gameturn() + 10 * NexusSecond;
    const int32_t pos = get_subtile_number(x, y);
    if (heat)
    {
        dungeon->nexus_heat_pos = pos;
        dungeon->nexus_heat_until = until;
    }
    else
    {
        dungeon->nexus_chill_pos = pos;
        dungeon->nexus_chill_until = until;
    }
    for (int sy = subtile_slab(y) - 1; sy <= subtile_slab(y) + 1; ++sy)
    for (int sx = subtile_slab(x) - 1; sx <= subtile_slab(x) + 1; ++sx)
    {
        struct SlabMap *slab = get_slabmap_block(sx, sy);
        if (slabmap_block_invalid(slab))
            continue;
        if (heat)
            thaw_permafrost_slab(sx, sy);
        else if (slab_kind_is_brimstone(slab->kind))
            place_slab_type_on_map(SlbT_EARTH, slab_subtile_center(sx), slab_subtile_center(sy), game.neutral_player_num, 0);
    }
}

static TbBool power_target_valid(PowerKind power, PlayerNumber owner, struct Thing *thing, int x, int y)
{
    const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    const PlayerNumber land_owner = slabmap_owner(slab);
    switch (power)
    {
    case NexusAnnex:
        return land_owner == game.neutral_player_num && (slab->kind == SlbT_PATH || slab->kind == SlbT_EARTH
            || slab->kind == SlbT_TORCHDIRT || slab->kind == SlbT_GOLD)
            && slab_by_players_land(owner, subtile_slab(x), subtile_slab(y))
            && !nexus_impasse_blocks(subtile_slab(x), subtile_slab(y));
    case NexusUnclaim:
        return land_owner == owner && (slab->kind == SlbT_CLAIMED || slab_kind_is_fortified_wall(slab->kind));
    case NexusVolcanicBridge:
        return room_can_build_on_bridge_slab(RoK_BRIDGE, slab->kind) && i_can_allocate_free_room_structure();
    case NexusShockwave: return land_owner == owner;
    case NexusMagicalMeat:
        return (get_map_block_at(x, y)->flags & SlbAtFlg_Blocking) == 0 && !subtile_is_liquid(x, y)
            && i_can_allocate_free_thing_structure(TCls_Object);
    case NexusRecall:
        return nexus_power_can_target(power, owner, thing) && thing_exists(get_player_soul_container(owner));
    case NexusBloodMoney:
        return nexus_power_can_target(power, owner, thing) && i_can_allocate_free_thing_structure(TCls_Object);
    case NexusForge: case NexusShackle: case NexusEnrage: case NexusGild:
        return nexus_power_can_target(power, owner, thing);
    case NexusImpasse: case NexusWorkerRally: case NexusChill: case NexusCauterize:
        return true;
    default: return false;
    }
}

static struct Thing *create_gold_statue(const struct Coord3d *pos, GoldAmount value)
{
    struct Thing *statue = create_object(pos, NexusGoldStatue, game.neutral_player_num, -1);
    if (thing_exists(statue))
        statue->valuable.gold_stored = value;
    return statue;
}

TbResult nexus_use_power(PowerKind power, PlayerNumber owner, NetUserId user, struct Thing *target,
    MapSubtlCoord x, MapSubtlCoord y, KeepPwrLevel level, unsigned long flags)
{
    struct Dungeon *dungeon = get_dungeon(owner);
    if (dungeon_invalid(dungeon) || subtile_coords_invalid(x, y))
        return Lb_FAIL;
    if (!thing_exists(target) && (power == NexusForge || power == NexusShackle))
    {
        target = get_trap_for_position(x, y);
        if (!thing_exists(target) && power == NexusForge)
            target = get_door_for_position(x, y);
    }
    if (!power_target_valid(power, owner, target, x, y))
        return Lb_FAIL;
    if (power == NexusForge && (((target->class_id == TCls_Door) && target->health >= get_door_model_stats(target->model)->health)
        || ((target->class_id == TCls_Trap) && target->health >= get_trap_model_stats(target->model)->health
            && target->trap.num_shots == get_trap_model_stats(target->model)->shots)))
        return Lb_OK;
    if (power == NexusShackle && nexus_trap_suppressed(target))
        return Lb_OK;
    if (power == NexusGild && dungeon->total_money_owned < 500)
        return Lb_FAIL;
    if (!(flags & PwMod_CastForFree) && !pay_for_spell(owner, power, level))
        return Lb_FAIL;

    struct Coord3d pos;
    centre_ground(&pos, x, y);
    struct SlabMap *slab = get_slabmap_for_subtile(x, y);
    switch (power)
    {
    case NexusAnnex:
        if (slab->kind == SlbT_PATH)
        {
            place_slab_type_on_map(SlbT_CLAIMED, x, y, owner, 0);
            increase_dungeon_area(owner, 1);
        }
        else if (slab->kind == SlbT_GOLD && slab->health > 200)
            slab->health -= 200;
        else
            dig_out_block(x, y, owner);
        break;
    case NexusUnclaim:
        if (slab->kind == SlbT_CLAIMED)
            decrease_dungeon_area(owner, 1);
        place_slab_type_on_map(slab->kind == SlbT_CLAIMED ? SlbT_PATH : SlbT_EARTH, x, y, game.neutral_player_num, 0);
        break;
    case NexusVolcanicBridge:
        if (!room_exists(place_room(game.neutral_player_num, RoK_BRIDGE, x, y)))
            return Lb_FAIL;
        break;
    case NexusWorkerRally:
        dungeon->digger_stack_update_turn = get_gameturn() - 128;
        dungeon->nexus_rally_pos = get_subtile_number(x, y);
        dungeon->nexus_rally_until = get_gameturn() + 60 * NexusSecond;
        break;
    case NexusImpasse:
        dungeon->nexus_impasse_pos = get_subtile_number(x, y);
        dungeon->nexus_impasse_until = get_gameturn() + 60 * NexusSecond;
        break;
    case NexusRecall: teleport_home(target, owner); break;
    case NexusForge:
        if ((target->class_id == TCls_Trap))
        {
            target->health = get_trap_model_stats(target->model)->health;
            if (target->trap.num_shots == 0)
                rearm_trap(target);
        }
        else
            target->health = get_door_model_stats(target->model)->health;
        break;
    case NexusShackle:
        target->trap.nexus_shackled_until = get_gameturn() + 10 * NexusSecond;
        target->trap.nexus_shackled_by = owner + 1;
        break;
    case NexusEnrage: creature_control_get_from_thing(target)->nexus_enrage_until = get_gameturn() + 12 * NexusSecond; break;
    case NexusShockwave: knockback(owner, &pos, 2 * COORD_PER_SLB, 0, true); break;
    case NexusMagicalMeat:
        for (int i = 0; i < 3; ++i)
        {
            struct Thing *food = create_object(&pos, ObjMdl_ChickenMature, owner, -1);
            if (thing_exists(food))
                food->food.life_remaining = 25 * NexusSecond;
        }
        break;
    case NexusBloodMoney:
    {
        struct Coord3d location = target->mappos;
        const long value = 350 * (1 + creature_control_get_from_thing(target)->exp_level);
        if (!thing_exists(create_gold_statue(&location, value)))
            return Lb_FAIL;
        create_effect(&location, TngEff_CoinFountain, owner);
        kill_creature(target, INVALID_THING, owner, CrDed_NoUnconscious | CrDed_NoRebirth | CrDed_NoEffects);
        break;
    }
    case NexusGild:
    {
        take_money_from_dungeon(owner, 500, true);
        struct CreatureControl *control = creature_control_get_from_thing(target);
        if (control->nexus_summon == 1)
        {
            set_creature_health_to_max_with_heal_effect(target);
            anger_apply_anger_to_creature_all_types(target, -50);
        }
        else if (control->paydays_owed > 0)
            --control->paydays_owed;
        else if (control->paydays_advanced < SCHAR_MAX)
            ++control->paydays_advanced;
        create_effect(&target->mappos, TngEff_CoinFountain, owner);
        break;
    }
    case NexusChill: case NexusCauterize: change_temperature(dungeon, x, y, power == NexusCauterize); break;
    default: return Lb_FAIL;
    }
    return Lb_SUCCESS;
}

static void transmute_casualty(struct Thing *thing, PlayerNumber owner)
{
    struct Coord3d pos = thing->mappos;
    if (!thing_exists(create_gold_statue(&pos, 500)))
        return;
    create_effect(&pos, TngEff_CoinFountain, owner);
    if (thing_is_creature(thing))
        kill_creature(thing, INVALID_THING, owner, CrDed_NoUnconscious | CrDed_NoRebirth | CrDed_NoEffects);
    else
    {
        if (corpse_laid_to_rest(thing))
            remove_body_from_graveyard(thing);
        delete_thing_structure(thing, 0);
    }
}

TbBool nexus_release_potion(ThingModel model, PlayerNumber owner, const struct Coord3d *pos)
{
    const struct TrapConfigStats *recipe = get_trap_model_stats(model);
    if (model == NexusTransmutation || model == NexusWormhole)
    {
        const ThingModel zone_model = model == NexusTransmutation ? NexusTransmutationZone : NexusWormholeZone;
        struct Thing *zone = create_object(pos, zone_model, owner, -1);
        if (!thing_exists(zone))
            return false;
        zone->health = 5 * NexusSecond;
        zone->rendering_flags |= TRF_Invisible;
        create_effect(pos, recipe->created_itm_model, owner);
    }
    else
    {
        struct Thing *effect = create_effect(pos, recipe->created_itm_model, owner);
        if (!thing_exists(effect) && (model < NexusWorkALot || model >= NexusPotionEnd))
            return false;
        if (thing_exists(effect))
        {
            effect->shot_effect.hit_type = recipe->hit_type;
            effect->shot_effect.parent_class_id = TCls_Trap;
            effect->shot_effect.parent_model = model;
        }
        if (model < NexusWorkALot || model >= NexusPotionEnd)
            return true;
    }

    switch (model)
    {
    case NexusSpiritWorkers:
        for (int i = 0; i < 5; ++i)
        {
            struct Thing *worker = nexus_summon_at(pos, get_players_special_digger_model(owner), owner, 0, 45);
            if (thing_exists(worker))
            {
                struct CreatureControl *control = creature_control_get_from_thing(worker);
                control->nexus_summon = 5;
                control->nexus_work_until = get_gameturn() + 45 * NexusSecond;
            }
        }
        return true;
    case NexusFrostWeaver:
    case NexusThunderling:
    {
        const ThingModel creature = model == NexusFrostWeaver
            ? summon_model("WFTO_FROST_WEAVER", "TENTACLE") : summon_model("WFTO_THUNDERLING", "DRAGON");
        struct Thing *summon = nexus_summon_at(pos, creature, owner, 3, 45);
        if (thing_exists(summon))
            creature_control_get_from_thing(summon)->nexus_summon = model == NexusFrostWeaver ? 2 : 3;
        if (model == NexusThunderling)
            knockback(owner, pos, 2 * COORD_PER_SLB, 220, false);
        return true;
    }
    case NexusTransmutation:
        for (int dy = -1; dy <= 1; ++dy)
        for (int dx = -1; dx <= 1; ++dx)
        {
            const int sx = pos->x.stl.num / STL_PER_SLB + dx, sy = pos->y.stl.num / STL_PER_SLB + dy;
            struct SlabMap *slab = get_slabmap_block(sx, sy);
            if (slabmap_owner(slab) == game.neutral_player_num && (slab->kind == SlbT_EARTH || slab->kind == SlbT_TORCHDIRT))
                place_slab_type_on_map(SlbT_GOLD, slab_subtile_center(sx), slab_subtile_center(sy), game.neutral_player_num, 0);
        }
        return true;
    case NexusWormhole:
        if (thing_exists(get_player_soul_container(owner)))
        {
            const struct Coord3d *home = dungeon_get_essential_pos(owner);
            for (int i = 0; i < 4; ++i)
            {
                const int x = subtile_slab(home->x.stl.num) + 2 * cardinal[i][0];
                const int y = subtile_slab(home->y.stl.num) + 2 * cardinal[i][1];
                const struct SlabMap *slab = get_slabmap_block(x, y);
                if (slabmap_owner(slab) == owner && slab_kind_is_fortified_wall(slab->kind))
                    dig_out_block(slab_subtile_center(x), slab_subtile_center(y), owner);
            }
        }
        else
            return true;
        return true;
    default: break;
    }
    const int radius = (3 * COORD_PER_SLB) / 2;
    if (model == NexusReanimation)
    {
        for (ThingIndex i = get_thing_class_list_head(TCls_DeadCreature); i != 0;)
        {
            struct Thing *corpse = thing_get(i);
            i = corpse->next_of_class;
            if (thing_is_picked_up(corpse) || get_2d_distance(pos, &corpse->mappos) > radius)
                continue;
            struct Thing *spirit = nexus_summon_at(&corpse->mappos, creature_model_id("GHOST"), owner, 2, 35);
            if (thing_exists(spirit))
            {
                creature_control_get_from_thing(spirit)->nexus_summon = 4;
                if (corpse_laid_to_rest(corpse))
                    remove_body_from_graveyard(corpse);
                delete_thing_structure(corpse, 0);
            }
        }
    }
    for (ThingIndex i = get_thing_class_list_head(TCls_Creature); i != 0;)
    {
        struct Thing *unit = thing_get(i);
        i = unit->next_of_class;
        if (!available_target(unit) || get_2d_distance(pos, &unit->mappos) > radius)
            continue;
        struct CreatureControl *control = creature_control_get_from_thing(unit);
        switch (model)
        {
        case NexusWorkALot:
            if (unit->owner == owner)
                control->nexus_work_until = get_gameturn() + 10 * NexusSecond;
            break;
        case NexusWisdomJuice:
            if (unit->owner == owner && creature_can_gain_experience(unit))
                control->exp_points = min((int64_t)control->exp_points + (400 << 8), INT32_MAX);
            break;
        case NexusReanimation:
            if (creature_is_being_unconscious(unit) || creature_is_kept_in_custody_by_player(unit, owner))
            {
                struct Thing *spirit = nexus_summon_at(&unit->mappos, creature_model_id("GHOST"), owner, 2, 35);
                if (thing_exists(spirit))
                {
                    creature_control_get_from_thing(spirit)->nexus_summon = 4;
                    kill_creature(unit, INVALID_THING, owner, CrDed_NoUnconscious | CrDed_NoRebirth | CrDed_NoEffects);
                }
            }
            break;
        default: break;
        }
    }
    return true;
}

TngUpdateRet nexus_update_potion_zone(struct Thing *zone)
{
    if (zone->health <= 0)
    {
        delete_thing_structure(zone, 0);
        return TUFRet_Deleted;
    }
    const PlayerNumber owner = zone->owner;
    const TbBool wormhole = zone->model == NexusWormholeZone;
    const TbBool damage_tick = zone->health-- % NexusSecond == 0;
    if (wormhole ? !thing_exists(get_player_soul_container(owner)) : !damage_tick)
        return TUFRet_Modified;

    const struct Coord3d *pos = &zone->mappos;
    const int radius = wormhole ? 2 * COORD_PER_SLB : (3 * COORD_PER_SLB) / 2;
    if (!wormhole)
    {
        for (ThingIndex i = get_thing_class_list_head(TCls_DeadCreature); i != 0;)
        {
            struct Thing *corpse = thing_get(i);
            i = corpse->next_of_class;
            if (!thing_is_picked_up(corpse) && get_2d_distance(pos, &corpse->mappos) <= radius)
                transmute_casualty(corpse, owner);
        }
    }
    for (ThingIndex i = get_thing_class_list_head(TCls_Creature); i != 0;)
    {
        struct Thing *unit = thing_get(i);
        i = unit->next_of_class;
        if (!available_target(unit) || get_2d_distance(pos, &unit->mappos) > radius)
            continue;
        if (wormhole)
        {
            if (!creature_is_kept_in_custody(unit) && !creature_is_being_unconscious(unit)
                && get_2d_distance(dungeon_get_essential_pos(owner), &unit->mappos) > COORD_PER_STL)
                teleport_home(unit, owner);
        }
        else
        {
            if (creature_is_being_unconscious(unit))
                transmute_casualty(unit, owner);
            else if (hostile(owner, unit))
                apply_damage_to_thing_and_display_health(unit, 120, owner);
        }
    }
    return TUFRet_Modified;
}

TbBool nexus_update_summon(struct Thing *summon)
{
    const int kind = creature_control_get_from_thing(summon)->nexus_summon;
    if (kind < 2 || kind > 4 || !available_target(summon) || creature_is_kept_in_custody(summon)
        || (get_gameturn() + summon->index) % NexusSecond != 0)
        return false;
    if (kind == 4)
    {
        const struct Thing *heart = INVALID_THING;
        int distance = INT32_MAX;
        for (PlayerNumber i = 0; i < PLAYERS_COUNT; ++i)
        {
            const struct Thing *candidate = get_player_soul_container(i);
            if (!available_target(candidate) || !hostile(summon->owner, candidate))
                continue;
            const int candidate_distance = get_2d_distance(&summon->mappos, &candidate->mappos);
            if (candidate_distance < distance)
            {
                heart = candidate;
                distance = candidate_distance;
            }
        }
        if (!thing_exists(heart))
            return false;
        if (distance <= 2 * COORD_PER_STL)
        {
            struct Coord3d pos = summon->mappos;
            create_effect(&pos, TngEff_Explosion3, summon->owner);
            explosion_affecting_area(summon, &pos, 2 * COORD_PER_SLB, 500, 48, HitTF_EnemyCreatures | HitTF_EnemySoulContainer);
            kill_creature(summon, INVALID_THING, -1, CrDed_NotReallyDying | CrDed_NoEffects);
            return true;
        }
        if (setup_person_move_to_coord(summon, &heart->mappos, NavRtF_NoOwner))
            summon->continue_state = CrSt_CreatureDoingNothing;
        return false;
    }
    for (ThingIndex i = get_thing_class_list_head(TCls_Creature); i != 0;)
    {
        struct Thing *enemy = thing_get(i);
        i = enemy->next_of_class;
        if (!available_target(enemy) || !hostile(summon->owner, enemy)
            || get_2d_distance(&summon->mappos, &enemy->mappos) > COORD_PER_SLB)
            continue;
        if (kind == 2)
        {
            const SpellKind slow = get_id(spell_desc, "SPELL_SLOW");
            if (slow > 0)
                apply_spell_effect_to_thing(enemy, slow, 0, summon->owner);
        }
        else
            apply_damage_to_thing_and_display_health(enemy, 70, summon->owner);
    }
    return false;
}

TbBool nexus_load_alchemine(struct Thing *mine, ThingModel potion)
{
    if (!thing_exists(mine) || mine->class_id != TCls_Trap || mine->model != NexusAlchemine || mine->trap.nexus_payload != 0
        || mine->trap.num_shots == 0 || mine->health <= 0)
        return false;
    mine->trap.nexus_payload = potion;
    return true;
}

TbBool nexus_trap_suppressed(const struct Thing *trap)
{
    return trap->trap.nexus_shackled_until > get_gameturn()
        || (trap->model == NexusAlchemine && trap->trap.nexus_payload == 0);
}

TbBool nexus_slap_trap(struct Thing *trap)
{
    if (trap->model == NexusBombard && !nexus_trap_suppressed(trap))
    {
        trap->trap.nexus_overdrive = !trap->trap.nexus_overdrive;
        return true;
    }
    return false;
}

TbBool nexus_activate_trap(struct Thing *trap, struct Thing *target)
{
    switch (trap->model)
    {
    case NexusBladeLotus:
        knockback(trap->owner, &trap->mappos, COORD_PER_SLB, 110, false);
        return true;
    case NexusAlchemine:
        if (trap->trap.nexus_payload != 0
            && nexus_release_potion(trap->trap.nexus_payload, trap->owner, &trap->mappos))
            trap->trap.nexus_payload = 0;
        return true;
    case NexusAugrumWall:
        trap->health = -1;
        place_slab_type_on_map(SlbT_AUGRUM_WALL, trap->mappos.x.stl.num, trap->mappos.y.stl.num, trap->owner, 0);
        return true;
    case NexusWellOfSouls:
        if (thing_is_creature(target) && hostile(trap->owner, target) && target->health > 0)
        {
            const HitPoints dealt = apply_damage_to_thing_and_display_health(target, 45, trap->owner);
            trap->trap.nexus_payload = min(trap->trap.nexus_payload + dealt, 450);
        }
        if (trap->trap.nexus_payload >= 150 && (!thing_is_creature(target) || trap->trap.nexus_payload >= 450))
        {
            const int available = trap->trap.nexus_payload / 150;
            for (int n = 0; n < available; ++n)
            {
                if (thing_exists(nexus_summon_at(&trap->mappos, summon_model("WFTO_REVENANT", "SKELETON"), trap->owner, 1, 45)))
                    trap->trap.nexus_payload -= 150;
            }
        }
        return true;
    case NexusSentinel:
    {
        struct Thing *sentinel = nexus_summon_at(&trap->mappos, creature_model_id("KNIGHT"), trap->owner, 3, 0);
        if (thing_exists(sentinel))
        {
            creature_control_get_from_thing(sentinel)->nexus_summon = 1;
            trap->health = -1;
        }
        return true;
    }
    default: return false;
    }
}

HitPoints nexus_rampart_damage(const struct Thing *trap, HitPoints damage)
{
    if (trap->model == NexusRampart || damage <= 1)
        return damage;
    for (ThingIndex i = get_thing_class_list_head(TCls_Trap); i != 0;)
    {
        const struct Thing *other = thing_get(i);
        i = other->next_of_class;
        if (other->model == NexusRampart && other->owner == trap->owner && other->health > 0
            && other->trap.num_shots != 0 && !nexus_trap_suppressed(other)
            && get_2d_distance(&other->mappos, &trap->mappos) <= COORD_PER_SLB)
            return (damage + 1) / 2;
    }
    return damage;
}

int32_t nexus_magic_door_reserved(const struct Dungeon *dungeon)
{
    return max(0, dungeon->nexus_door_mana);
}

void nexus_release_door_mana(struct Dungeon *dungeon)
{
    if (dungeon->nexus_door_mana <= 0 || dungeon->nexus_door_mana_until > get_gameturn())
        return;
    const int32_t held = dungeon->nexus_door_mana;
    dungeon->nexus_door_mana = 0;
    dungeon->nexus_door_mana_until = 0;
    dungeon->mana = min((int64_t)dungeon->mana + held, dungeon_mana_capacity(dungeon));
}

HitPoints nexus_magic_door_absorb(struct Thing *door, HitPoints damage)
{
    if (damage <= 0 || door->owner >= PLAYERS_COUNT || !door->door.is_locked
        || !game.conf.rules[door->owner].magic.mana_enabled
        || !(get_door_model_stats(door->model)->model_flags & DoMF_ManaShield))
        return 0;
    struct Dungeon *dungeon = get_dungeon(door->owner);
    if (dungeon_invalid(dungeon))
        return 0;
    nexus_release_door_mana(dungeon);
    enum { ManaPerDamage = 20 };
    const HitPoints absorbed = min(damage, get_dungeon_mana(dungeon).available / ManaPerDamage);
    if (absorbed > 0)
    {
        const int32_t reserved = absorbed * ManaPerDamage;
        dungeon->mana -= reserved;
        dungeon->nexus_door_mana += reserved;
        dungeon->nexus_door_mana_until = get_gameturn() + 4 * NexusSecond;
    }
    return absorbed;
}

void nexus_update_glacial_door(struct Thing *door)
{
    if (door->model != NexusGlacialDoor || !door->door.is_locked || get_gameturn() % NexusSecond != 0)
        return;
    const HitPoints maximum = get_door_model_stats(door->model)->health;
    if (door->health > 0)
        door->health = min(door->health + 16, maximum * 3 / 2);
}
