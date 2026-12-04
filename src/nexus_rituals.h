#ifndef NEXUS_RITUALS_H
#define NEXUS_RITUALS_H

#include "globals.h"

struct Dungeon;
struct Thing;
struct Room;
struct Coord3d;

/* IDs are shared by the save schema, player packets and the icon atlas. */
enum NexusRitual {
    Ritual_None = 0,
    Ritual_Fortify, Ritual_Assembly, Ritual_Construction, Ritual_Avarice,
    Ritual_Prospector, Ritual_Revelation, Ritual_Overload, Ritual_Besiege,
    Ritual_Uprising, Ritual_Sacrifice, Ritual_Vampire, Ritual_Armageddon,
    Ritual_Count,
};

enum { RitualTurnsPerSecond = 20, RitualOfferings = 3 };

enum NexusRitualAction {
    RitualAction_Prepare = 1,
    RitualAction_Activate,
    RitualAction_Cancel,
};

struct RitualRecipe {
    const char *name;
    const char *effect;
    int research;
    int work;
    int mana;
    int seconds;
};

#ifdef __cplusplus
extern "C" {
#endif

const struct RitualRecipe *nexus_ritual_recipe(int ritual);
int nexus_ritual_id(const char *name);
void nexus_ritual_set_known(PlayerNumber owner, int ritual, TbBool known);
int nexus_ritual_research_target(const struct Dungeon *dungeon);
TbBool nexus_ritual_workers_researching(const struct Dungeon *dungeon);
TbBool nexus_ritual_researched(const struct Dungeon *dungeon, int ritual);
int nexus_ritual_required_work(const struct Dungeon *dungeon);
int nexus_ritual_active(const struct Dungeon *dungeon);
const char *nexus_ritual_status(const struct Dungeon *dungeon);
const char *nexus_ritual_unavailable(const struct Dungeon *dungeon, int ritual);
const char *nexus_ritual_activation_blocked(const struct Dungeon *dungeon);
void nexus_ritual_action(PlayerNumber owner, int action, int ritual);
void nexus_ritual_temple_work(struct Thing *worshipper, const struct Room *room);
void nexus_ritual_update(struct Dungeon *dungeon);
TbBool nexus_ritual_accepts_offering(PlayerNumber owner);
void nexus_ritual_offer(PlayerNumber owner, int level, const struct Coord3d *pos);

#ifdef __cplusplus
}
#endif
#endif
