#ifndef NEXUS_TAVERN_H
#define NEXUS_TAVERN_H

#include "globals.h"

struct Dungeon;
struct DiggerStack;
struct Room;
struct Thing;
struct Coord3d;

/** Meals a roasted prisoner adds before experience, and per two levels. */
#define TAVERN_ROAST_MEALS_BASE 4
/** Game turns a prisoner spends on the spit. */
#define TAVERN_ROAST_TURNS 120

/* The Tavern keeps meals rather than live food. Its used capacity counts the
 * meals in store and its total capacity, one per slab with efficiency, caps
 * them. Workers restock it with chickens from the Hatchery once it is half
 * empty, and the keeper can drop prisoners on its spit. */
TbBool creature_head_for_tavern_meal(struct Thing *creatng);
TbBool tavern_has_meal_for(struct Thing *creatng);
short creature_eating_at_tavern(struct Thing *creatng);

int add_tavern_food_to_imp_stack(struct Dungeon *dungeon, int max_tasks);
long check_out_worker_fetch_tavern_food(struct Thing *creatng, struct DiggerStack *dstack);
short imp_takes_tavern_food(struct Thing *creatng);
short imp_delivers_tavern_food(struct Thing *creatng);
TngUpdateRet nexus_update_tavern_supplies(struct Thing *sack);

short creature_to_tavern_spit(struct Thing *creatng);
short roasting_at_tavern(struct Thing *creatng);
TbBool tavern_spit_position(const struct Room *room, struct Coord3d *pos, struct Coord3d *oven);

#endif
