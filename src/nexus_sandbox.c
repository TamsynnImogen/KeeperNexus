#include "pre_inc.h"
#include "nexus_sandbox.h"
#include "nexus_aspects.h"

#include "config_campaigns.h"
#include "config_creature.h"
#include "config_magic.h"
#include "config_terrain.h"
#include "config_trapdoor.h"
#include "creature_states_rsrch.h"
#include "dungeon_data.h"
#include "game_legacy.h"
#include "map_blocks.h"
#include "map_columns.h"
#include "map_data.h"
#include "net_game.h"
#include "room_library.h"
#include "room_entrance.h"
#include "room_lair.h"
#include "slab_data.h"
#include "thing_creature.h"
#include "thing_data.h"
#include "thing_list.h"
#include "thing_navigate.h"
#include "thing_physics.h"
#include "thing_stats.h"
#include "post_inc.h"

TbBool nexus_sandbox_active(void)
{
    const LevelNumber level = get_loaded_level_number();
    // Level 30001 only remains as an identifier for existing Hero Sandbox saves.
    return (level == 30000 || level == 30001) && strcmp(campaign.fname, "nexus_sandbox.cfg") == 0;
}

enum NexusFaction nexus_sandbox_creature_faction(int model)
{
    if (model <= 0 || model >= game.conf.crtr_conf.model_count)
        return NexusFaction_None;
    const char *code = creature_code_name(model);
    if (strcmp(code, "INVALID") == 0)
        return NexusFaction_None;
    if (strncmp(code, "SHF_", 4) == 0)
        return NexusFaction_SilentHill;
    return (creature_stats_get(model)->model_flags & CMF_IsEvil) != 0 ? NexusFaction_Keeper : NexusFaction_Hero;
}

static void enable_sandbox_workshop(PlayerNumber owner)
{
    for (ThingModel trap = 1; trap < game.conf.trapdoor_conf.trap_types_count; ++trap)
    {
        const struct TrapConfigStats *stats = get_trap_model_stats(trap);
        if (!stats->potion && stats->panel_tab_idx > 0 && stats->panel_tab_idx <= 32)
            set_trap_buildable_and_add_to_amount(owner, trap, true, 0);
    }
    for (ThingModel door = 1; door < game.conf.trapdoor_conf.door_types_count; ++door)
    {
        const int slot = get_door_model_stats(door)->panel_tab_idx;
        if (slot > 0 && slot <= 32)
            set_door_buildable_and_add_to_amount(owner, door, true, 0);
    }
}

static void enable_sandbox_recruits(struct Dungeon *dungeon)
{
    for (ThingModel model = 1; model < game.conf.crtr_conf.model_count; ++model)
    {
        const struct CreatureModelConfig *stats = creature_stats_get(model);
        if (dungeon->creature_allowed[model] || strncmp(creature_code_name(model), "WFTO_", 5) != 0
            || !(stats->model_flags & CMF_IsEvil) || stats->entrance_rooms[0] == RoK_NONE)
            continue;
        if (creature_model_is_beast(model))
            add_creature_to_pit(model, 6);
        else
            add_creature_to_pool(model, 6);
        set_creature_available(dungeon->owner, model, true, 0);
    }
}

void nexus_sandbox_setup(PlayerNumber owner)
{
    if (!nexus_sandbox_active())
        return;
    struct Dungeon *dungeon = get_dungeon(owner);
    if (dungeon_invalid(dungeon))
        return;

    remove_all_research_from_player(owner);
    for (RoomKind room = 1; room < game.conf.slab_conf.room_types_count; ++room)
    {
        if (get_room_kind_stats(room)->panel_tab_idx <= 0)
            continue;
        const TbBool starter = room == RoK_TREASURE || room == RoK_LAIR || room == RoK_GARDEN || room == RoK_LIBRARY;
        set_room_available(owner, room, true, starter);
        if (!starter)
            add_research_to_player(owner, RsCat_Room, room, 1200);
    }
    for (PowerKind power = 1; power < game.conf.magic_conf.power_types_count; ++power)
    {
        const struct PowerConfigStats *stats = get_power_model_stats(power);
        const TbBool starter = power == PwrK_HAND || power == PwrK_SLAP;
        if (!starter && (stats->parent_power != 0 || (stats->panel_tab_idx == 0 && stats->artifact_model <= 0)))
            continue;
        set_power_available(owner, power, true, starter);
        if (!starter)
            add_research_to_player(owner, RsCat_Power, power, 1000);
    }
    enable_sandbox_workshop(owner);
    enable_sandbox_recruits(dungeon);
}

void nexus_sandbox_upgrade_research(PlayerNumber owner)
{
    if (!nexus_sandbox_active())
        return;
    struct Dungeon *dungeon = get_dungeon(owner);
    if (dungeon_invalid(dungeon) || dungeon->research_num > DUNGEON_RESEARCH_COUNT)
        return;

    // Retire legacy Workshop and Alchemy research entries from Sandbox saves.
    int remaining = 0;
    int current = -1;
    for (int i = 0; i < dungeon->research_num; ++i)
    {
        const struct ResearchVal item = dungeon->research[i];
        if (item.rtyp == RsCat_Trap || item.rtyp == RsCat_Door)
            continue;
        if (dungeon->current_research_idx == i)
            current = remaining;
        dungeon->research[remaining++] = item;
    }
    dungeon->research_num = remaining;
    enable_sandbox_workshop(owner);
    enable_sandbox_recruits(dungeon);
    for (RoomKind room = RoK_ARENA; room <= RoK_CASINO; ++room)
    {
        if (!dungeon->room_resrchable[room] && set_room_available(owner, room, true, false))
            add_research_to_player(owner, RsCat_Room, room, 1200);
    }
    for (PowerKind power = NexusAnnex; power < NexusPowerEnd; ++power)
    {
        if (!dungeon->magic_resrchable[power] && set_power_available(owner, power, true, false))
            add_research_to_player(owner, RsCat_Power, power, 1000);
    }
    if (current < 0 && dungeon->current_research_idx >= 0)
        dungeon->research_progress = 0;
    dungeon->current_research_idx = current >= 0 ? current : get_next_research_item(dungeon);
}

TbBool nexus_sandbox_summon(PlayerNumber owner, int model, int level, enum NexusFaction faction)
{
    const enum NexusFaction creature_faction = nexus_sandbox_creature_faction(model);
    // Older Sandbox summon packets only stored the creature and level.
    if (!nexus_sandbox_active() || network_is_active() || owner != my_player_number
        || creature_faction == NexusFaction_None || (faction != NexusFaction_None && faction != creature_faction)
        || level < 1 || level > CREATURE_MAX_LEVEL || !creature_count_below_map_limit(false))
        return false;

    const struct Thing *heart = get_player_soul_container(owner);
    if (!thing_exists(heart))
        return false;

    // Start beside the Heart and work outwards if nearby floor tiles are occupied.
    const int hx = heart->mappos.x.stl.num, hy = heart->mappos.y.stl.num;
    for (int radius = 5; radius <= 15; ++radius)
    for (int y = hy - radius; y <= hy + radius; ++y)
    for (int x = hx - radius; x <= hx + radius; ++x)
    {
        if (max(abs(x - hx), abs(y - hy)) != radius || subtile_coords_invalid(x, y))
            continue;
        const struct SlabMap *slab = get_slabmap_for_subtile(x, y);
        const struct Map *block = get_map_block_at(x, y);
        if (slabmap_owner(slab) != owner || slab->kind == SlbT_DUNGHEART || slab_kind_is_liquid(slab->kind)
            || (block->flags & (SlbAtFlg_Blocking | SlbAtFlg_IsDoor)) != 0
            || thing_exists(find_base_thing_on_mapwho(TCls_Creature, 0, x, y)))
            continue;

        struct Coord3d pos;
        set_coords_to_subtile_center(&pos, x, y, 1);
        pos.z.val = get_floor_height_at(&pos);
        struct Thing *creature = create_creature(&pos, model, owner);
        if (!thing_exists(creature))
            return false;
        init_creature_level(creature, level - 1);
        if (thing_in_wall_at(creature, &creature->mappos) && !move_creature_to_nearest_valid_position(creature))
        {
            delete_thing_structure(creature, 0);
            return false;
        }
        return true;
    }
    return false;
}
