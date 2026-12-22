/******************************************************************************/
/** @file room_arena.c
 *     Keeper Nexus Arena.
 * @par Purpose:
 *     The Arena is built as one 5x5 block. Its outer ring is the walkway with
 *     the bleachers, and the inner 3x3 is a sunken pit. A trapdoor in the
 *     middle of the west rim opens onto a ladder into the pit, and a
 *     portcullis at the foot of the ladder gates it.
 *
 *     Training needs two creatures. Waiting trainees watch from the bleachers.
 *     Two of them go down the ladder, the portcullis drops, and they fight
 *     until one gives up or is knocked out. A prisoner, or any enemy, in the
 *     pit keeps the portcullis shut, and the creatures in the pit fight it to
 *     the death. Idle creatures come and watch while a fight is on.
 */
/******************************************************************************/
#include "pre_inc.h"
#include "room_arena.h"

#include "globals.h"
#include "bflib_basics.h"
#include "ariadne_update.h"
#include "bflib_planar.h"
#include "config_creature.h"
#include "config_rules.h"
#include "config_terrain.h"
#include "creature_control.h"
#include "creature_instances.h"
#include "creature_states.h"
#include "creature_states_combt.h"
#include "dungeon_data.h"
#include "game_legacy.h"
#include "game_merge.h"
#include "map_data.h"
#include "player_data.h"
#include "player_utils.h"
#include "room_data.h"
#include "slab_data.h"
#include "thing_creature.h"
#include "thing_data.h"
#include "thing_effects.h"
#include "thing_list.h"
#include "thing_navigate.h"
#include "thing_stats.h"
#include "creature_states_train.h"
#include "post_inc.h"

enum ArenaPhase {
    ArenaPhase_None = 0,
    ArenaPhase_Enter,   // both duellists walking down to their marks
    ArenaPhase_Fight,
};

struct NexusArena {
    GameTurn room_creation;
    MapSlabCoord left, top;
    TbBool valid;
    TbBool gate_closed;
    short gate_lift;            // 0 shut, 256 fully raised
    short gate_lift_before;     // last turn's, so drawing can interpolate
    short gate_speed;           // the portcullis falls faster and faster
    short trapdoor;             // 0 shut over the shaft, 256 folded open
    short trapdoor_before;
    TbBool fight_on;            // duel or prisoner fight, for cheering
    unsigned char phase;
    GameTurn phase_turn;
    GameTurn cost_turn;
    ThingIndex duel[2];
    GameTurn duel_creation[2];
    unsigned char spectators_called;
};

#define ARENA_GATE_RAISE_STEP 10
#define ARENA_GATE_FALL_ACCEL 4
#define ARENA_GATE_FALL_MAX 48
#define ARENA_TRAPDOOR_STEP 24
#define ARENA_ENTER_TIMEOUT 900
#define ARENA_BYSTANDER_WAIT 300
#define ARENA_FIGHT_TIMEOUT 2400
#define ARENA_PAIR_PERIOD 32
#define ARENA_MAX_CALLED_SPECTATORS 8
#define ARENA_SPECTATOR_RANGE 30

static struct NexusArena arenas[ROOMS_COUNT];
static GameTurn last_fight_turn[THINGS_COUNT];

void nexus_arena_reset(void)
{
    memset(arenas, 0, sizeof(arenas));
    memset(last_fight_turn, 0, sizeof(last_fight_turn));
    for (int i = 0; i < ROOMS_COUNT; ++i)
        arenas[i].gate_lift = arenas[i].gate_lift_before = 256;
}

TbBool arena_room_box(const struct Room *room, MapSlabCoord *left, MapSlabCoord *top)
{
    if (!room_exists(room) || room->kind != RoK_ARENA || room->slabs_count != ARENA_SIZE * ARENA_SIZE)
        return false;
    MapSlabCoord min_x = SHRT_MAX, min_y = SHRT_MAX, max_x = SHRT_MIN, max_y = SHRT_MIN;
    SlabCodedCoords i = room->slabs_list;
    for (int n = 0; i != 0 && n < ARENA_SIZE * ARENA_SIZE; ++n)
    {
        const MapSlabCoord x = slb_num_decode_x(i), y = slb_num_decode_y(i);
        min_x = min(min_x, x); max_x = max(max_x, x);
        min_y = min(min_y, y); max_y = max(max_y, y);
        i = get_next_slab_number_in_room(i);
    }
    // 25 slabs inside a 5x5 bounding box fill it.
    if (max_x - min_x != ARENA_SIZE - 1 || max_y - min_y != ARENA_SIZE - 1)
        return false;
    if (left) *left = min_x;
    if (top) *top = min_y;
    return true;
}

static enum ArenaSlabRole role_in_box(MapSlabCoord left, MapSlabCoord top, MapSlabCoord x, MapSlabCoord y)
{
    const int dx = x - left, dy = y - top;
    if (dx < 0 || dy < 0 || dx >= ARENA_SIZE || dy >= ARENA_SIZE)
        return ArenaSlab_None;
    if (dx >= 1 && dx <= 3 && dy >= 1 && dy <= 3)
        return ArenaSlab_Pit;
    if (dx == 0 && dy == 2)
        return ArenaSlab_Ladder;
    return ArenaSlab_Rim;
}

enum ArenaSlabRole arena_slab_role(MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    const struct SlabMap *slb = get_slabmap_block(slb_x, slb_y);
    if (slabmap_block_invalid(slb) || slb->kind != SlbT_ARENA || slb->room_index == 0)
        return ArenaSlab_None;
    MapSlabCoord left, top;
    if (!arena_room_box(room_get(slb->room_index), &left, &top))
        return ArenaSlab_None;
    return role_in_box(left, top, slb_x, slb_y);
}

TbBool arena_box_buildable(PlayerNumber plyr_idx, MapSlabCoord left, MapSlabCoord top)
{
    // Another Arena next to the box would merge with it into a bigger room.
    for (int i = -1; i <= ARENA_SIZE; ++i)
    {
        const MapSlabCoord edge[4][2] = {{left + i, top - 1}, {left + i, top + ARENA_SIZE},
                                         {left - 1, top + i}, {left + ARENA_SIZE, top + i}};
        for (int k = 0; k < 4; ++k)
        {
            if (i < 0 || i >= ARENA_SIZE)
                continue;
            const struct SlabMap *slb = get_slabmap_block(edge[k][0], edge[k][1]);
            if (!slabmap_block_invalid(slb) && slb->kind == SlbT_ARENA && slabmap_owner(slb) == plyr_idx)
                return false;
        }
    }
    return true;
}

static struct NexusArena *arena_for_slab(MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    const struct SlabMap *slb = get_slabmap_block(slb_x, slb_y);
    if (slabmap_block_invalid(slb) || slb->kind != SlbT_ARENA || slb->room_index <= 0 || slb->room_index >= ROOMS_COUNT)
        return NULL;
    struct NexusArena *arena = &arenas[slb->room_index];
    return arena->valid ? arena : NULL;
}

static MapSubtlCoord gate_stl_x(const struct NexusArena *arena)
{
    return slab_subtile(arena->left, STL_PER_SLB - 1);
}

static MapSubtlCoord gate_stl_y(const struct NexusArena *arena)
{
    return slab_subtile(arena->top + 2, 0);
}

TbBool arena_gate_blocks_subtile(MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    const struct NexusArena *arena = arena_for_slab(subtile_slab(stl_x), subtile_slab(stl_y));
    if (arena == NULL || !arena->gate_closed)
        return false;
    return stl_x == gate_stl_x(arena) && stl_y >= gate_stl_y(arena) && stl_y < gate_stl_y(arena) + STL_PER_SLB;
}

int arena_gate_lift(MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    const struct NexusArena *arena = arena_for_slab(slb_x, slb_y);
    return arena ? arena->gate_lift : 256;
}

TbBool arena_ladder_motion(MapSlabCoord slb_x, MapSlabCoord slb_y, struct ArenaLadderMotion *motion)
{
    const struct NexusArena *arena = arena_for_slab(slb_x, slb_y);
    if (arena == NULL)
    {
        *motion = (struct ArenaLadderMotion){{256, 256}, {0, 0}};
        return false;
    }
    motion->gate_lift[0] = arena->gate_lift_before;
    motion->gate_lift[1] = arena->gate_lift;
    motion->trapdoor[0] = arena->trapdoor_before;
    motion->trapdoor[1] = arena->trapdoor;
    return true;
}

TbBool arena_fight_on_slab(MapSlabCoord slb_x, MapSlabCoord slb_y)
{
    const struct NexusArena *arena = arena_for_slab(slb_x, slb_y);
    return arena && arena->fight_on;
}

static TbBool stl_in_pit(const struct NexusArena *arena, MapSubtlCoord stl_x, MapSubtlCoord stl_y)
{
    return role_in_box(arena->left, arena->top, subtile_slab(stl_x), subtile_slab(stl_y)) == ArenaSlab_Pit;
}

static TbBool thing_in_pit(const struct NexusArena *arena, const struct Thing *thing)
{
    return stl_in_pit(arena, thing->mappos.x.stl.num, thing->mappos.y.stl.num);
}

static struct Thing *duellist(const struct NexusArena *arena, int i)
{
    if (arena->phase == ArenaPhase_None || arena->duel[i] == 0)
        return INVALID_THING;
    struct Thing *thing = thing_get(arena->duel[i]);
    if (!thing_is_creature(thing) || thing->creation_turn != arena->duel_creation[i] || creature_is_dying(thing))
        return INVALID_THING;
    return thing;
}

static struct NexusArena *arena_of_duellist(const struct Thing *thing)
{
    if (!thing_is_creature(thing))
        return NULL;
    const struct SlabMap *slb = get_slabmap_for_subtile(thing->mappos.x.stl.num, thing->mappos.y.stl.num);
    struct NexusArena *arena = arena_for_slab(subtile_slab(thing->mappos.x.stl.num), subtile_slab(thing->mappos.y.stl.num));
    (void)slb;
    if (arena == NULL || arena->phase == ArenaPhase_None)
        return NULL;
    for (int i = 0; i < 2; ++i)
        if (arena->duel[i] == thing->index && arena->duel_creation[i] == thing->creation_turn)
            return arena;
    return NULL;
}

TbBool arena_duel_partners(const struct Thing *fightng, const struct Thing *enmtng)
{
    const struct NexusArena *arena = arena_of_duellist(fightng);
    if (arena == NULL || arena->phase != ArenaPhase_Fight)
        return false;
    return (arena->duel[0] == fightng->index && arena->duel[1] == enmtng->index)
        || (arena->duel[1] == fightng->index && arena->duel[0] == enmtng->index);
}

TbBool arena_knockout_instead_of_death(const struct Thing *creatng)
{
    const struct NexusArena *arena = arena_of_duellist(creatng);
    return arena != NULL && arena->phase == ArenaPhase_Fight;
}

TbBool arena_fight_to_the_death(const struct Thing *creatng)
{
    if (!thing_is_creature(creatng))
        return false;
    const struct SlabMap *slb = get_slabmap_for_subtile(creatng->mappos.x.stl.num, creatng->mappos.y.stl.num);
    const struct NexusArena *arena = arena_for_slab(subtile_slab(creatng->mappos.x.stl.num), subtile_slab(creatng->mappos.y.stl.num));
    return arena != NULL && thing_in_pit(arena, creatng) && players_are_enemies(slabmap_owner(slb), creatng->owner);
}

/******************************************************************************/

static TbBool creature_can_fight_now(const struct Thing *thing)
{
    return thing_is_creature(thing) && !creature_is_dying(thing) && !creature_is_being_unconscious(thing)
        && !thing_is_picked_up(thing) && !creature_is_being_dropped(thing);
}

static void arena_attack(struct Thing *fightng, struct Thing *enmtng)
{
    struct CreatureControl *cctrl = creature_control_get_from_thing(fightng);
    if (creature_control_invalid(cctrl) || cctrl->combat_flags != 0 || !creature_can_fight_now(fightng) || !creature_can_fight_now(enmtng))
        return;
    CrAttackType attack_type = creature_can_have_combat_with_creature(fightng, enmtng, get_combat_distance(fightng, enmtng), 0, 0);
    if (attack_type <= AttckT_Unset)
        attack_type = AttckT_Melee;
    set_creature_in_combat_to_the_death(fightng, enmtng, attack_type);
}

static void set_gate(struct Room *room, struct NexusArena *arena, TbBool closed)
{
    if (arena->gate_closed == closed)
        return;
    arena->gate_closed = closed;
    const MapSubtlCoord x = gate_stl_x(arena), y = gate_stl_y(arena);
    update_navigation_triangulation(x - 1, y - 1, x + 1, y + STL_PER_SLB);
    SYNCDBG(6, "Arena %d portcullis %s", (int)room->index, closed ? "drops" : "rises");
}

static TbBool gate_occupied(const struct NexusArena *arena)
{
    const MapCoord gx0 = subtile_coord(gate_stl_x(arena), 0), gx1 = gx0 + COORD_PER_STL;
    const MapCoord gy0 = subtile_coord(gate_stl_y(arena), 0), gy1 = gy0 + STL_PER_SLB * COORD_PER_STL;
    for (MapSubtlCoord y = gate_stl_y(arena) - 1; y <= gate_stl_y(arena) + STL_PER_SLB; ++y)
    for (MapSubtlCoord x = gate_stl_x(arena) - 1; x <= gate_stl_x(arena) + 1; ++x)
    {
        const struct Map *mapblk = get_map_block_at(x, y);
        if (map_block_invalid(mapblk))
            continue;
        unsigned long k = 0;
        for (ThingIndex i = get_mapwho_thing_index(mapblk); i != 0;)
        {
            const struct Thing *thing = thing_get(i);
            if (thing_is_invalid(thing) || ++k > THINGS_COUNT)
                break;
            i = thing->next_on_mapblk;
            if (!thing_is_creature(thing))
                continue;
            const int r = thing_nav_sizexy(thing) / 2;
            if (thing->mappos.x.val + r > gx0 && thing->mappos.x.val - r < gx1
                && thing->mappos.y.val + r > gy0 && thing->mappos.y.val - r < gy1)
                return true;
        }
    }
    return false;
}

static TbBool subtile_has_creature(MapSubtlCoord x, MapSubtlCoord y, const struct Thing *except);

static TbBool ladder_in_use(const struct NexusArena *arena)
{
    // The shaft and the rim subtiles either side of it; not the pit floor.
    const MapSubtlCoord x0 = slab_subtile(arena->left, 0), x1 = slab_subtile(arena->left, STL_PER_SLB - 1);
    const MapSubtlCoord y0 = slab_subtile(arena->top + 2, 0) - 1, y1 = slab_subtile(arena->top + 2, STL_PER_SLB - 1) + 1;
    for (MapSubtlCoord y = y0; y <= y1; ++y)
    for (MapSubtlCoord x = x0; x <= x1; ++x)
        if (subtile_has_creature(x, y, NULL))
            return true;
    return false;
}

static void end_duel(struct NexusArena *arena, struct Thing *winner)
{
    for (int i = 0; i < 2; ++i)
    {
        struct Thing *thing = duellist(arena, i);
        if (thing_is_invalid(thing))
            continue;
        last_fight_turn[thing->index] = get_gameturn();
        struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
        if (!creature_is_being_unconscious(thing))
        {
            const CrtrStateId state = get_creature_state_besides_move(thing);
            if (state == CrSt_CreatureInCombat || state == CrSt_Training)
                set_start_state(thing);
        }
        cctrl->training.mode = CrTrMd_Unused;
    }
    arena->phase = ArenaPhase_None;
    arena->duel[0] = arena->duel[1] = 0;
    if (!thing_is_invalid(winner) && creature_can_fight_now(winner))
    {
        if (external_set_thing_state(winner, CrSt_CreatureBeHappy))
            creature_control_get_from_thing(winner)->countdown = 60;
    }
}

static void duel_marks(const struct NexusArena *arena, int i, struct Coord3d *pos)
{
    // Face each other across the middle of the pit.
    pos->x.val = subtile_coord_center(slab_subtile(arena->left + 2, i ? 2 : 0));
    pos->y.val = subtile_coord_center(slab_subtile(arena->top + 2, 1));
    pos->z.val = 0;
}

static TbBool waiting_trainee(const struct Thing *thing)
{
    if (!creature_can_fight_now(thing) || get_creature_state_besides_move(thing) != CrSt_Training)
        return false;
    const struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
    if (cctrl->training.mode != CrTrMd_ArenaWait && cctrl->training.mode != CrTrMd_ArenaWatch)
        return false;
    // Badly hurt creatures sit this one out.
    return thing->health * 5 >= cctrl->max_health * 3 && player_can_afford_to_train_creature(thing);
}

static void pair_duellists(struct Room *room, struct NexusArena *arena)
{
    struct Thing *best[2] = {INVALID_THING, INVALID_THING};
    unsigned long k = 0;
    for (ThingIndex i = room->creatures_list; i != 0;)
    {
        struct Thing *thing = thing_get(i);
        struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
        if (thing_is_invalid(thing) || creature_control_invalid(cctrl) || ++k > THINGS_COUNT)
            break;
        i = cctrl->next_in_room;
        if (!waiting_trainee(thing))
            continue;
        // The two who have waited longest since their last fight go next.
        for (int b = 0; b < 2; ++b)
        {
            if (thing_is_invalid(best[b]) || last_fight_turn[thing->index] < last_fight_turn[best[b]->index])
            {
                if (b == 0)
                    best[1] = best[0];
                best[b] = thing;
                break;
            }
        }
    }
    if (thing_is_invalid(best[0]) || thing_is_invalid(best[1]))
        return;
    arena->phase = ArenaPhase_Enter;
    arena->phase_turn = get_gameturn();
    arena->cost_turn = get_gameturn();
    for (int b = 0; b < 2; ++b)
    {
        struct CreatureControl *cctrl = creature_control_get_from_thing(best[b]);
        arena->duel[b] = best[b]->index;
        arena->duel_creation[b] = best[b]->creation_turn;
        duel_marks(arena, b, &cctrl->moveto_pos);
        cctrl->training.mode = CrTrMd_ArenaEnter;
        cctrl->training.partner_idx = best[!b]->index;
        cctrl->training.partner_creation = best[!b]->creation_turn;
    }
    SYNCDBG(6, "Arena %d duel: %s index %d against %s index %d", (int)room->index,
        thing_model_name(best[0]), (int)best[0]->index, thing_model_name(best[1]), (int)best[1]->index);
}

static void train_duellist(struct Room *room, struct NexusArena *arena, struct Thing *thing, TbBool pay)
{
    struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
    struct Dungeon *dungeon = get_dungeon(thing->owner);
    if (pay)
    {
        const GoldAmount cost = calculate_correct_creature_training_cost(thing);
        if (take_money_from_dungeon(thing->owner, cost, 1) >= 0)
            create_price_effect(&thing->mappos, thing->owner, cost);
    }
    if (!creature_can_be_trained(thing))
        return;
    // A real fight teaches more than a training dummy.
    long work_value = compute_creature_work_value_for_room_role(thing, RoRoF_CrTrainExp, room->efficiency);
    work_value += work_value / 2;
    cctrl->exp_points += work_value;
    dungeon->total_experience_creatures_gained += work_value;
    if (check_experience_upgrade(thing))
        dungeon->lvstats.creatures_trained++;
}

static void process_duel(struct Room *room, struct NexusArena *arena, int in_pit, TbBool *want_closed)
{
    struct Thing *fighter[2] = {duellist(arena, 0), duellist(arena, 1)};
    for (int i = 0; i < 2; ++i)
    {
        if (thing_is_invalid(fighter[i]) || fighter[i]->owner != room->owner)
        {
            end_duel(arena, fighter[!i]);
            return;
        }
    }
    if (arena->phase == ArenaPhase_Enter)
    {
        TbBool ready = true;
        for (int i = 0; i < 2; ++i)
        {
            const struct CreatureControl *cctrl = creature_control_get_from_thing(fighter[i]);
            if (get_creature_state_besides_move(fighter[i]) != CrSt_Training
                || (cctrl->training.mode != CrTrMd_ArenaEnter && cctrl->training.mode != CrTrMd_ArenaReady)
                || !creature_can_fight_now(fighter[i]))
            {
                end_duel(arena, INVALID_THING);
                return;
            }
            ready &= cctrl->training.mode == CrTrMd_ArenaReady && thing_in_pit(arena, fighter[i]);
        }
        if (get_gameturn() - arena->phase_turn > ARENA_ENTER_TIMEOUT)
        {
            end_duel(arena, INVALID_THING);
            return;
        }
        if (!ready)
            return;
        // Give anyone else in the pit a while to climb out before the gate drops.
        if (in_pit > 2 && get_gameturn() - arena->phase_turn < ARENA_BYSTANDER_WAIT)
            return;
        // Shut the portcullis behind them before the first blow.
        *want_closed = true;
        if (!arena->gate_closed)
            return;
        arena->phase = ArenaPhase_Fight;
        arena->phase_turn = get_gameturn();
        arena_attack(fighter[0], fighter[1]);
        arena_attack(fighter[1], fighter[0]);
        return;
    }
    // ArenaPhase_Fight
    *want_closed = true;
    arena->fight_on = true;
    for (int i = 0; i < 2; ++i)
    {
        const struct CreatureControl *cctrl = creature_control_get_from_thing(fighter[i]);
        // Knocked out, or gives up at a quarter of its health.
        if (creature_is_being_unconscious(fighter[i]) || fighter[i]->health * 4 <= cctrl->max_health)
        {
            SYNCDBG(6, "Arena %d: %s index %d gives up", (int)room->index, thing_model_name(fighter[i]), (int)fighter[i]->index);
            end_duel(arena, fighter[!i]);
            return;
        }
        if (thing_is_picked_up(fighter[i]) || !thing_in_pit(arena, fighter[i]))
        {
            end_duel(arena, INVALID_THING);
            return;
        }
    }
    const GameTurnDelta frequency = max(1, game.conf.rules[room->owner].rooms.train_cost_frequency);
    const TbBool pay = get_gameturn() - arena->cost_turn >= (GameTurn)frequency;
    if (pay)
        arena->cost_turn = get_gameturn();
    for (int i = 0; i < 2; ++i)
    {
        if (pay && !player_can_afford_to_train_creature(fighter[i]))
        {
            end_duel(arena, INVALID_THING);
            return;
        }
        train_duellist(room, arena, fighter[i], pay);
        if (get_creature_state_besides_move(fighter[i]) != CrSt_CreatureInCombat)
            arena_attack(fighter[i], fighter[!i]);
    }
    if (get_gameturn() - arena->phase_turn > ARENA_FIGHT_TIMEOUT)
        end_duel(arena, INVALID_THING);
}

static TbBool spectator_spot(const struct NexusArena *arena, int n, MapSubtlCoord *stl_x, MapSubtlCoord *stl_y)
{
    // The rim row that looks over the pit: 3 slabs on each side, less the ladder.
    static const signed char rims[11][4] = {
        {1,0, 0,2}, {2,0, 0,2}, {3,0, 0,2},
        {1,4, 0,0}, {2,4, 0,0}, {3,4, 0,0},
        {4,1, 0,0}, {4,2, 0,0}, {4,3, 0,0},
        {0,1, 2,0}, {0,3, 2,0},
    };
    const int slab = n / STL_PER_SLB, along = n % STL_PER_SLB;
    if (slab >= 11)
        return false;
    const signed char *r = rims[slab];
    const TbBool vertical = r[0] == 0 || r[0] == 4;
    *stl_x = slab_subtile(arena->left + r[0], vertical ? r[2] : along);
    *stl_y = slab_subtile(arena->top + r[1], vertical ? along : r[3]);
    return true;
}

static TbBool subtile_has_creature(MapSubtlCoord x, MapSubtlCoord y, const struct Thing *except)
{
    unsigned long k = 0;
    for (ThingIndex i = get_mapwho_thing_index(get_map_block_at(x, y)); i != 0;)
    {
        const struct Thing *thing = thing_get(i);
        if (thing_is_invalid(thing) || ++k > THINGS_COUNT)
            break;
        i = thing->next_on_mapblk;
        if (thing_is_creature(thing) && thing != except)
            return true;
    }
    return false;
}

static TbBool pick_spectator_spot(const struct NexusArena *arena, struct Thing *thing, struct Coord3d *pos)
{
    const int count = 11 * STL_PER_SLB;
    const int start = THING_RANDOM(thing, count);
    for (int n = 0; n < count; ++n)
    {
        MapSubtlCoord x, y;
        if (!spectator_spot(arena, (start + n) % count, &x, &y) || subtile_has_creature(x, y, thing))
            continue;
        pos->x.val = subtile_coord_center(x);
        pos->y.val = subtile_coord_center(y);
        pos->z.val = 0;
        return true;
    }
    return false;
}

static void call_spectators(struct Room *room, struct NexusArena *arena)
{
    if (arena->spectators_called >= ARENA_MAX_CALLED_SPECTATORS || ((get_gameturn() + room->index) % 64) != 0)
        return;
    struct Dungeon *dungeon = get_players_num_dungeon(room->owner);
    if (dungeon_invalid(dungeon))
        return;
    struct Coord3d centre;
    centre.x.val = subtile_coord_center(slab_subtile_center(arena->left + 2));
    centre.y.val = subtile_coord_center(slab_subtile_center(arena->top + 2));
    centre.z.val = 0;
    unsigned long k = 0;
    for (ThingIndex i = dungeon->creatr_list_start; i != 0;)
    {
        struct Thing *thing = thing_get(i);
        struct CreatureControl *cctrl = creature_control_get_from_thing(thing);
        if (thing_is_invalid(thing) || creature_control_invalid(cctrl) || ++k > THINGS_COUNT)
            break;
        i = cctrl->players_next_creature_idx;
        if (!creature_can_fight_now(thing) || thing_is_creature_digger(thing)
            || (get_creature_state_besides_move(thing) != CrSt_CreatureDoingNothing
                && get_creature_state_besides_move(thing) != CrSt_CreatureCannotFindAnythingToDo)
            || get_chessboard_distance(&thing->mappos, &centre) > subtile_coord(ARENA_SPECTATOR_RANGE * STL_PER_SLB, 0))
            continue;
        struct Coord3d pos;
        if (!pick_spectator_spot(arena, thing, &pos))
            return;
        if (setup_person_move_to_coord(thing, &pos, NavRtF_Default))
        {
            thing->continue_state = CrSt_CreatureBeHappy;
            cctrl->countdown = 240;
            if (++arena->spectators_called >= ARENA_MAX_CALLED_SPECTATORS)
                return;
        }
    }
}

void process_nexus_arena(struct Room *room)
{
    if (room->index <= 0 || room->index >= ROOMS_COUNT)
        return;
    struct NexusArena *arena = &arenas[room->index];
    if (arena->room_creation != room->creation_turn)
    {
        // A new room in this slot: nothing carries over from the old one.
        const TbBool closed = arena->gate_closed && arena->valid;
        memset(arena, 0, sizeof(*arena));
        arena->room_creation = room->creation_turn;
        arena->gate_lift = arena->gate_lift_before = 256;
        if (closed)
            update_navigation_triangulation(0, 0, game.map_subtiles_x, game.map_subtiles_y);
    }
    MapSlabCoord left, top;
    if (!arena_room_box(room, &left, &top))
    {
        if (arena->valid)
        {
            end_duel(arena, INVALID_THING);
            set_gate(room, arena, false);
            arena->valid = false;
        }
        return;
    }
    if (arena->valid && (arena->left != left || arena->top != top))
        set_gate(room, arena, false);
    arena->valid = true;
    arena->left = left;
    arena->top = top;
    const TbBool was_fighting = arena->fight_on;
    arena->fight_on = false;

    // Anyone in the pit: an enemy keeps the portcullis shut until it dies.
    struct Thing *enemy = INVALID_THING;
    struct Thing *own[16];
    int own_count = 0;
    for (MapSubtlCoord y = slab_subtile(top + 1, 0); y < slab_subtile(top + 4, 0); ++y)
    for (MapSubtlCoord x = slab_subtile(left + 1, 0); x < slab_subtile(left + 4, 0); ++x)
    {
        unsigned long k = 0;
        for (ThingIndex i = get_mapwho_thing_index(get_map_block_at(x, y)); i != 0;)
        {
            struct Thing *thing = thing_get(i);
            if (thing_is_invalid(thing) || ++k > THINGS_COUNT)
                break;
            i = thing->next_on_mapblk;
            if (!creature_can_fight_now(thing))
                continue;
            if (players_are_enemies(room->owner, thing->owner))
            {
                if (thing_is_invalid(enemy))
                    enemy = thing;
            }
            else if (thing->owner == room->owner && own_count < (int)(sizeof(own) / sizeof(own[0])))
                own[own_count++] = thing;
        }
    }
    TbBool want_closed = false;
    if (!thing_is_invalid(enemy))
    {
        want_closed = true;
        arena->fight_on = own_count > 0;
        if (arena->phase != ArenaPhase_None)
            end_duel(arena, INVALID_THING);
        for (int i = 0; i < own_count; ++i)
            arena_attack(own[i], enemy);
        if (own_count > 0)
            arena_attack(enemy, own[0]);
    }
    else if (arena->phase != ArenaPhase_None)
    {
        process_duel(room, arena, own_count, &want_closed);
    }
    else if (((get_gameturn() + room->index) % ARENA_PAIR_PERIOD) == 0)
    {
        pair_duellists(room, arena);
    }
    if (arena->phase != ArenaPhase_Fight && thing_is_invalid(enemy))
    {
        // Duels are not saved: after a load, stop a fight between two of the
        // owner's creatures so it cannot go on to the death.
        for (int i = 0; i < own_count; ++i)
        {
            const struct CreatureControl *cctrl = creature_control_get_from_thing(own[i]);
            const struct Thing *foe = thing_get(cctrl->combat.battle_enemy_idx);
            if (get_creature_state_besides_move(own[i]) == CrSt_CreatureInCombat && cctrl->fight_til_death
                && thing_is_creature(foe) && foe->owner == own[i]->owner)
                set_start_state(own[i]);
        }
    }

    if (arena->fight_on)
        call_spectators(room, arena);
    else if (was_fighting)
        arena->spectators_called = 0;

    if (want_closed != arena->gate_closed && !(want_closed && gate_occupied(arena)))
        set_gate(room, arena, want_closed);
    // The winch cranks the portcullis up steadily; let go, it drops faster
    // and faster until it slams shut.
    arena->gate_lift_before = arena->gate_lift;
    if (!arena->gate_closed)
    {
        arena->gate_speed = 0;
        arena->gate_lift = min(256, arena->gate_lift + ARENA_GATE_RAISE_STEP);
    }
    else if (arena->gate_lift > 0)
    {
        arena->gate_speed = min(ARENA_GATE_FALL_MAX, arena->gate_speed + ARENA_GATE_FALL_ACCEL);
        arena->gate_lift = max(0, arena->gate_lift - arena->gate_speed);
    }
    // The trapdoor folds open while anyone is at or on the ladder, or a duel
    // is called, and swings shut over the shaft once it is clear.
    const TbBool trapdoor_open = arena->phase == ArenaPhase_Enter || ladder_in_use(arena);
    arena->trapdoor_before = arena->trapdoor;
    arena->trapdoor = trapdoor_open ? min(256, arena->trapdoor + ARENA_TRAPDOOR_STEP)
        : max(0, arena->trapdoor - ARENA_TRAPDOOR_STEP);
}

/******************************************************************************/

TbBool arena_setup_trainee(struct Thing *creatng, struct Room *room)
{
    if (room->index <= 0 || room->index >= ROOMS_COUNT || !arena_room_box(room, NULL, NULL))
        return false;
    struct NexusArena *arena = &arenas[room->index];
    if (!arena->valid)
        arena_room_box(room, &arena->left, &arena->top);
    struct CreatureControl *cctrl = creature_control_get_from_thing(creatng);
    if (arena_of_duellist(creatng) != NULL)
        return true;
    cctrl->training.mode = CrTrMd_ArenaWait;
    cctrl->training.partner_idx = 0;
    struct Coord3d pos;
    if (pick_spectator_spot(arena, creatng, &pos))
        cctrl->moveto_pos = pos;
    else
        cctrl->moveto_pos = creatng->mappos;
    return true;
}

TbBool arena_process_trainee(struct Thing *creatng, struct Room *room)
{
    if (room->index <= 0 || room->index >= ROOMS_COUNT || !arena_room_box(room, NULL, NULL))
        return false;
    struct NexusArena *arena = &arenas[room->index];
    struct CreatureControl *cctrl = creature_control_get_from_thing(creatng);
    cctrl->annoy_untrained_turn = 0;
    const TbBool in_duel = arena_of_duellist(creatng) != NULL;
    switch (cctrl->training.mode)
    {
    case CrTrMd_ArenaEnter:
    case CrTrMd_ArenaReady:
        if (!in_duel)
        {
            arena_setup_trainee(creatng, room);
            break;
        }
        if (cctrl->training.mode == CrTrMd_ArenaEnter)
        {
            const long arrived = creature_move_to(creatng, &cctrl->moveto_pos, get_creature_speed(creatng), 0, 0);
            if (arrived == 1)
                cctrl->training.mode = CrTrMd_ArenaReady;
            else if (arrived == -1)
            {
                end_duel(arena, INVALID_THING);
                arena_setup_trainee(creatng, room);
            }
        }
        else
        {
            const struct Thing *partner = thing_get(cctrl->training.partner_idx);
            if (thing_is_creature(partner))
                creature_turn_to_face(creatng, &partner->mappos);
        }
        break;
    case CrTrMd_ArenaWait:
    {
        const long arrived = creature_move_to(creatng, &cctrl->moveto_pos, get_creature_speed(creatng), 0, 0);
        if (arrived == 1)
            cctrl->training.mode = CrTrMd_ArenaWatch;
        else if (arrived == -1)
            arena_setup_trainee(creatng, room);
        break;
    }
    case CrTrMd_ArenaWatch:
    {
        struct Coord3d centre;
        centre.x.val = subtile_coord_center(slab_subtile_center(arena->left + 2));
        centre.y.val = subtile_coord_center(slab_subtile_center(arena->top + 2));
        centre.z.val = 0;
        creature_turn_to_face(creatng, &centre);
        // Cheer the fighters on.
        if (arena->fight_on && cctrl->instance_id == CrInst_NULL && THING_RANDOM(creatng, 48) == 0)
            set_creature_instance(creatng, CrInst_CELEBRATE_SHORT, 0, 0);
        break;
    }
    default:
        arena_setup_trainee(creatng, room);
        break;
    }
    return true;
}
