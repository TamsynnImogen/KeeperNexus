#include "pre_inc.h"
#include "nexus_rituals.h"
#include <string.h>

#include "config_magic.h"
#include "config_terrain.h"
#include "config_trapdoor.h"
#include "creature_control.h"
#include "creature_states.h"
#include "dungeon_data.h"
#include "game_legacy.h"
#include "gui_topmsg.h"
#include "magic_powers.h"
#include "map_blocks.h"
#include "map_data.h"
#include "nexus_aspects.h"
#include "player_data.h"
#include "player_utils.h"
#include "power_hand.h"
#include "room_data.h"
#include "slab_data.h"
#include "spdigger_stack.h"
#include "thing_corpses.h"
#include "thing_data.h"
#include "thing_creature.h"
#include "thing_list.h"
#include "thing_stats.h"
#include "post_inc.h"

static const struct RitualRecipe recipes[Ritual_Count] = {
    [Ritual_Fortify]      = {"Fortify",      "Reinforces exposed dirt walls.",       300,  700,  2500,  0},
    [Ritual_Assembly]     = {"Assembly",     "Doubles Workshop output for 30s.",      500, 1000,  6500, 30},
    [Ritual_Construction] = {"Construction", "Speeds digging and repairs for 25s.",   500,  900,  5000, 25},
    [Ritual_Avarice]      = {"Avarice",      "Transmutes mana into 1,500 gold.",      600, 1200, 12000,  0},
    [Ritual_Prospector]   = {"Prospector",   "Reveals gold and gem deposits.",        350,  600,  1800,  0},
    [Ritual_Revelation]   = {"Revelation",   "Reveals the area around enemy Hearts.", 800, 1300,  8500,  0},
    [Ritual_Overload]     = {"Overload",     "Doubles mana generation for 30s.",      600, 1100,  1500, 30},
    [Ritual_Besiege]      = {"Besiege",      "Boosts damage to enemy defences.",     600, 1100,  6500, 25},
    [Ritual_Uprising]     = {"Uprising",     "Raises up to 6 unburied corpses.",       650, 1150,  6500,  0},
    [Ritual_Sacrifice]    = {"Sacrifice",    "Offer 3 creatures for gold.",           500,  850,  2500,  0},
    [Ritual_Vampire]      = {"Vampire",      "Offer 3 creatures to summon a Vampire.", 800, 1400, 9000, 0},
    [Ritual_Armageddon]   = {"Armageddon",   "Calls armies to your Dungeon Heart.", 1500, 2800, 26000,  0},
};

const struct RitualRecipe *nexus_ritual_recipe(int ritual)
{
    return ritual > Ritual_None && ritual < Ritual_Count ? &recipes[ritual] : NULL;
}

int nexus_ritual_id(const char *name)
{
    for (int ritual = Ritual_Fortify; ritual < Ritual_Count; ++ritual)
        if (strcasecmp(name, recipes[ritual].name) == 0)
            return ritual;
    return Ritual_None;
}

TbBool nexus_ritual_researched(const struct Dungeon *dungeon, int ritual)
{
    return nexus_ritual_recipe(ritual) != NULL && (dungeon->ritual_researched & (1u << ritual)) != 0;
}

int nexus_ritual_required_work(const struct Dungeon *dungeon)
{
    const struct RitualRecipe *recipe = nexus_ritual_recipe(dungeon->ritual_preparing);
    return recipe != NULL ? recipe->work : 0;
}

int nexus_ritual_research_target(const struct Dungeon *dungeon)
{
    if (nexus_ritual_recipe(dungeon->ritual_researching) != NULL
        && !nexus_ritual_researched(dungeon, dungeon->ritual_researching))
        return dungeon->ritual_researching;
    for (int ritual = Ritual_Fortify; ritual < Ritual_Count; ++ritual)
        if (!nexus_ritual_researched(dungeon, ritual))
            return ritual;
    return Ritual_None;
}

TbBool nexus_ritual_workers_researching(const struct Dungeon *dungeon)
{
    return dungeon->ritual_progress >= nexus_ritual_required_work(dungeon)
        && nexus_ritual_research_target(dungeon) != Ritual_None;
}

static TbBool has_offerings(int ritual)
{
    return ritual == Ritual_Sacrifice || ritual == Ritual_Vampire;
}

int nexus_ritual_active(const struct Dungeon *dungeon)
{
    const int ritual = dungeon->ritual_active;
    return has_offerings(ritual) || dungeon->ritual_until > get_gameturn() ? ritual : Ritual_None;
}

const char *nexus_ritual_status(const struct Dungeon *dungeon)
{
    if (!dungeon_has_room_of_role(dungeon, RoRoF_CrHappyPray))
        return "No Temple";
    if (!nexus_ritual_workers_researching(dungeon))
    {
        if (dungeon->ritual_preparing == Ritual_None)
        {
            const int active = nexus_ritual_active(dungeon);
            return active == Ritual_None ? "Complete" : has_offerings(active) ? "Offerings" : "Active";
        }
        if (dungeon->ritual_progress >= nexus_ritual_required_work(dungeon))
            return "Ready";
    }
    if (dungeon->ritual_last_work == 0 || get_gameturn() - dungeon->ritual_last_work >= RitualTurnsPerSecond)
        return "Needs worshippers";
    return NULL;
}

const char *nexus_ritual_unavailable(const struct Dungeon *dungeon, int ritual)
{
    if (dungeon_invalid(dungeon) || !player_has_heart(dungeon->owner))
        return "You need a Dungeon Heart";
    if (!dungeon_has_room_of_role(dungeon, RoRoF_CrHappyPray))
        return "Build a Temple";
    if (!game.conf.rules[dungeon->owner].magic.mana_enabled && (ritual == Ritual_Avarice || ritual == Ritual_Overload))
        return "Mana is disabled";
    if (ritual == Ritual_Armageddon && !is_power_available(dungeon->owner, PwrK_ARMAGEDDON))
        return "Unlock Armageddon in Magic";
    return NULL;
}

static TbBool fortify_wall_at(PlayerNumber owner, MapSlabCoord x, MapSlabCoord y)
{
    const struct SlabMap *slab = get_slabmap_block(x, y);
    if (slab->kind != SlbT_EARTH && slab->kind != SlbT_TORCHDIRT)
        return false;
    const MapSubtlCoord sx = slab_subtile_center(x);
    const MapSubtlCoord sy = slab_subtile_center(y);
    return map_block_revealed(get_map_block_at(sx, sy), owner)
        && slab_by_players_land(owner, x, y)
        && find_dig_from_task_list(owner, get_subtile_number(sx, sy)) < 0;
}

static TbBool fortify_walls(PlayerNumber owner)
{
    TbBool found = false;
    for (MapSlabCoord y = 1; y + 1 < game.map_tiles_y; ++y)
    {
        for (MapSlabCoord x = 1; x + 1 < game.map_tiles_x; ++x)
        {
            if (!fortify_wall_at(owner, x, y))
                continue;
            reinforce_slab_for_player(owner, slab_subtile_center(x), slab_subtile_center(y));
            found = true;
        }
    }
    return found;
}

static TbBool reveal_deposits(PlayerNumber owner)
{
    TbBool found = false;
    for (MapSlabCoord y = 0; y < game.map_tiles_y; ++y)
    {
        for (MapSlabCoord x = 0; x < game.map_tiles_x; ++x)
        {
            const SlabKind kind = get_slabmap_block(x, y)->kind;
            if (kind != SlbT_GOLD && kind != SlbT_GEMS && kind != SlbT_GOLD_WALL)
                continue;
            const MapSubtlCoord sx = slab_subtile_center(x);
            const MapSubtlCoord sy = slab_subtile_center(y);
            if (map_block_revealed(get_map_block_at(sx, sy), owner))
                continue;
            player_reveal_map_area(owner, sx, sy, STL_PER_SLB, STL_PER_SLB);
            found = true;
        }
    }
    return found;
}

static TbBool reveal_enemy_hearts(PlayerNumber owner)
{
    TbBool found = false;
    for (PlayerNumber enemy = 0; enemy < PLAYERS_COUNT; ++enemy)
    {
        if (enemy == game.neutral_player_num || !players_are_enemies(owner, enemy) || !player_has_heart(enemy))
            continue;
        const struct Thing *heart = get_player_soul_container(enemy);
        player_reveal_map_area(owner, heart->mappos.x.stl.num, heart->mappos.y.stl.num, 21, 21);
        found = true;
    }
    return found;
}

static TbBool raise_dead(PlayerNumber owner)
{
    const ThingModel model = creature_model_id("GHOST");
    if (model <= 0)
        return false;
    int raised = 0;
    for (ThingIndex i = get_thing_class_list_head(TCls_DeadCreature); i != 0 && raised < 6;)
    {
        struct Thing *corpse = thing_get(i);
        i = corpse->next_of_class;
        if (thing_is_picked_up(corpse) || (corpse->alloc_flags & TAlF_IsDragged) || corpse_laid_to_rest(corpse))
            continue;
        if (slabmap_owner(get_slabmap_for_subtile(corpse->mappos.x.stl.num, corpse->mappos.y.stl.num)) != owner)
            continue;
        struct Thing *ghost = nexus_summon_at(&corpse->mappos, model, owner, 2, 35);
        if (thing_exists(ghost))
        {
            creature_control_get_from_thing(ghost)->nexus_summon = 4;
            delete_thing_structure(corpse, 0);
            ++raised;
        }
    }
    return raised > 0;
}

const char *nexus_ritual_activation_blocked(const struct Dungeon *dungeon)
{
    const int ritual = dungeon->ritual_preparing;
    const struct RitualRecipe *recipe = nexus_ritual_recipe(ritual);
    if (recipe == NULL || dungeon->ritual_progress < recipe->work || !nexus_ritual_researched(dungeon, ritual))
        return "Still preparing";
    if (nexus_ritual_active(dungeon) != Ritual_None)
        return "Another ritual is active";
    const char *reason = nexus_ritual_unavailable(dungeon, ritual);
    if (reason != NULL)
        return reason;
    const PlayerNumber owner = dungeon->owner;
    if (game.conf.rules[owner].magic.mana_enabled)
    {
        if (get_dungeon_mana(dungeon).available < recipe->mana)
            return "Not enough mana";
    }
    else if (dungeon->total_money_owned < recipe->mana / 10)
        return "Not enough gold";
    if (ritual == Ritual_Avarice && !dungeon_has_room_of_role(dungeon, RoRoF_GoldStorage))
        return "Build a Treasury";
    if (ritual == Ritual_Assembly && !dungeon_has_room_of_role(dungeon, RoRoF_CratesManufctr))
        return "Build a Workshop";
    if (ritual == Ritual_Uprising && !creature_count_below_map_limit(true))
        return "Creature limit reached";
    if (ritual == Ritual_Vampire && creature_model_id("VAMPIRE") <= 0)
        return "Vampires unavailable";
    if (ritual == Ritual_Armageddon && game.armageddon_cast_turn != 0)
        return "Armageddon is already active";
    return NULL;
}

static TbBool activate(const struct Dungeon *dungeon, int ritual)
{
    const PlayerNumber owner = dungeon->owner;
    switch (ritual)
    {
    case Ritual_Fortify: return fortify_walls(owner);
    case Ritual_Avarice: player_add_offmap_gold(owner, 1500); return true;
    case Ritual_Prospector: return reveal_deposits(owner);
    case Ritual_Revelation: return reveal_enemy_hearts(owner);
    case Ritual_Uprising: return raise_dead(owner);
    case Ritual_Armageddon:
        return magic_use_power_on_level(owner, get_player_primary_user(get_player(owner)), PwrK_ARMAGEDDON, 0, PwMod_CastForFree) > Lb_OK;
    default: return true;
    }
}

static void clear_preparation(struct Dungeon *dungeon)
{
    dungeon->ritual_preparing = Ritual_None;
    dungeon->ritual_progress = 0;
    dungeon->ritual_last_work = 0;
}

void nexus_ritual_set_known(PlayerNumber owner, int ritual, TbBool known)
{
    if (nexus_ritual_recipe(ritual) == NULL)
        return;
    struct Dungeon *dungeon = get_dungeon(owner);
    if (dungeon_invalid(dungeon))
        return;
    if (known)
    {
        dungeon->ritual_researched |= 1u << ritual;
        if (dungeon->ritual_researching == ritual)
        {
            dungeon->ritual_researching = Ritual_None;
            dungeon->ritual_research_progress = 0;
        }
    }
    else
    {
        dungeon->ritual_researched &= ~(1u << ritual);
        if (dungeon->ritual_preparing == ritual)
            clear_preparation(dungeon);
    }
}

static void clear_effect(struct Dungeon *dungeon)
{
    dungeon->ritual_active = Ritual_None;
    dungeon->ritual_until = 0;
    dungeon->ritual_offerings = 0;
    dungeon->ritual_offering_gold = 0;
}

static void ritual_message(PlayerNumber owner, const char *message)
{
    if (is_my_player_number(owner))
        show_onscreen_msg(60, "%s", message);
}

void nexus_ritual_action(PlayerNumber owner, int action, int ritual)
{
    struct PlayerInfo *player = get_player(owner);
    if (!player_exists(player) || !is_active_keeper(player) || player->victory_state == VicS_LostLevel)
        return;
    struct Dungeon *dungeon = get_players_dungeon(player);
    const struct RitualRecipe *recipe = nexus_ritual_recipe(ritual);
    if (recipe == NULL)
        return;
    switch (action)
    {
    case RitualAction_Prepare:
    {
        if (dungeon->ritual_preparing != Ritual_None || nexus_ritual_active(dungeon) == ritual)
            return;
        if (!nexus_ritual_researched(dungeon, ritual))
        {
            ritual_message(owner, "Temple worshippers must discover this ritual first");
            return;
        }
        const char *reason = nexus_ritual_unavailable(dungeon, ritual);
        if (reason != NULL)
        {
            ritual_message(owner, reason);
            return;
        }
        dungeon->ritual_preparing = ritual;
        break;
    }
    case RitualAction_Cancel:
        if (dungeon->ritual_preparing == ritual)
            clear_preparation(dungeon);
        else if (dungeon->ritual_active == ritual && has_offerings(ritual))
            clear_effect(dungeon);
        break;
    case RitualAction_Activate:
    {
        if (ritual != dungeon->ritual_preparing)
            return;
        const char *reason = nexus_ritual_activation_blocked(dungeon);
        if (reason != NULL)
        {
            ritual_message(owner, reason);
            return;
        }
        if (!activate(dungeon, ritual))
        {
            ritual_message(owner, "No eligible targets for this ritual");
            return;
        }
        if (game.conf.rules[owner].magic.mana_enabled)
            dungeon->mana -= recipe->mana;
        else
            take_money_from_dungeon(owner, recipe->mana / 10, true);
        clear_preparation(dungeon);
        if (recipe->seconds > 0 || has_offerings(ritual) || ritual == Ritual_Armageddon)
        {
            dungeon->ritual_active = ritual;
            dungeon->ritual_until = ritual == Ritual_Armageddon ? game.armageddon_over_turn
                : recipe->seconds > 0 ? get_gameturn() + recipe->seconds * RitualTurnsPerSecond : 0;
        }
        if (has_offerings(ritual))
            ritual_message(owner, "Drop three creatures on the Temple altar");
        else if (is_my_player_number(owner))
            show_onscreen_msg(60, "%s activated", recipe->name);
        break;
    }
    }
}

void nexus_ritual_temple_work(struct Thing *worshipper, const struct Room *room)
{
    struct Dungeon *dungeon = get_dungeon(worshipper->owner);
    if (room->owner != dungeon->owner || !player_has_heart(dungeon->owner))
        return;

    const int prepare_work = nexus_ritual_required_work(dungeon);
    const TbBool preparing = dungeon->ritual_progress < prepare_work;
    const int researching = preparing ? Ritual_None : nexus_ritual_research_target(dungeon);
    if (!preparing && researching == Ritual_None)
        return;

    const int level = creature_control_get_from_thing(worshipper)->exp_level;
    const long base_work = process_work_speed_on_work_value(worshipper, 3 + level / 3);
    const int work = max(1, (base_work * room->efficiency + ROOM_EFFICIENCY_MAX - 1) / ROOM_EFFICIENCY_MAX);
    dungeon->ritual_last_work = get_gameturn();
    if (preparing)
    {
        dungeon->ritual_progress = min(prepare_work, dungeon->ritual_progress + work);
        return;
    }

    dungeon->ritual_researching = researching;
    dungeon->ritual_research_progress += work;
    const struct RitualRecipe *recipe = nexus_ritual_recipe(researching);
    if (dungeon->ritual_research_progress >= recipe->research)
    {
        nexus_ritual_set_known(dungeon->owner, researching, true);
        if (is_my_player_number(dungeon->owner))
            show_onscreen_msg(60, "Ritual discovered: %s", recipe->name);
    }
}

static void repair_defences(PlayerNumber owner, ThingClass kind)
{
    for (ThingIndex i = get_thing_class_list_head(kind); i != 0;)
    {
        struct Thing *thing = thing_get(i);
        i = thing->next_of_class;
        if (thing->owner != owner || thing->health <= 0)
            continue;
        const struct TrapConfigStats *trap = kind == TCls_Trap ? get_trap_model_stats(thing->model) : NULL;
        if (trap != NULL && trap->potion)
            continue;
        const HitPoints maximum = trap != NULL ? trap->health : get_door_model_stats(thing->model)->health;
        if (thing->health < maximum)
            thing->health = min((int64_t)thing->health + max(1, maximum / 20), maximum);
    }
}

static void finish_offerings(struct Dungeon *dungeon, const struct Coord3d *pos)
{
    if (dungeon->ritual_active == Ritual_Sacrifice)
    {
        player_add_offmap_gold(dungeon->owner, dungeon->ritual_offering_gold);
        ritual_message(dungeon->owner, "The Temple has accepted your offerings");
    }
    else
    {
        const ThingModel model = creature_model_id("VAMPIRE");
        if (!thing_exists(nexus_summon_at(pos, model, dungeon->owner, 2, 0)))
            return;
        ritual_message(dungeon->owner, "A Vampire has answered your summons");
    }
    clear_effect(dungeon);
}

TbBool nexus_ritual_accepts_offering(PlayerNumber owner)
{
    const struct Dungeon *dungeon = get_dungeon(owner);
    return !dungeon_invalid(dungeon) && has_offerings(dungeon->ritual_active)
        && dungeon->ritual_offerings < RitualOfferings;
}

void nexus_ritual_offer(PlayerNumber owner, int level, const struct Coord3d *pos)
{
    if (!nexus_ritual_accepts_offering(owner))
        return;
    struct Dungeon *dungeon = get_dungeon(owner);
    dungeon->ritual_offerings++;
    if (dungeon->ritual_active == Ritual_Sacrifice)
        dungeon->ritual_offering_gold += 350 * (level + 1);
    if (dungeon->ritual_offerings == RitualOfferings)
        finish_offerings(dungeon, pos);
}

void nexus_ritual_update(struct Dungeon *dungeon)
{
    // Older saves could queue an undiscovered ritual to research it. Restore that work to the research slot.
    const int queued = dungeon->ritual_preparing;
    if (nexus_ritual_recipe(queued) != NULL && !nexus_ritual_researched(dungeon, queued))
    {
        if (queued == Ritual_Fortify)
            nexus_ritual_set_known(dungeon->owner, queued, true);
        else
        {
            dungeon->ritual_researching = queued;
            dungeon->ritual_research_progress = dungeon->ritual_progress;
            clear_preparation(dungeon);
        }
    }

    const int active = nexus_ritual_active(dungeon);
    if (active == Ritual_None)
    {
        if (dungeon->ritual_active != Ritual_None)
            clear_effect(dungeon);
        return;
    }
    if (get_gameturn() % RitualTurnsPerSecond != 0)
        return;
    if (active == Ritual_Construction)
    {
        repair_defences(dungeon->owner, TCls_Door);
        repair_defences(dungeon->owner, TCls_Trap);
    }
    if (active == Ritual_Vampire && dungeon->ritual_offerings == RitualOfferings)
        finish_offerings(dungeon, dungeon_get_essential_pos(dungeon->owner));
}
