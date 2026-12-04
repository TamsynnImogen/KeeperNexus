#ifndef DK_NEXUS_ASPECTS_H
#define DK_NEXUS_ASPECTS_H

#include "config_magic.h"

#ifdef __cplusplus
extern "C" {
#endif

struct Dungeon;
struct Thing;

enum NexusPower {
    NexusAnnex = 30, NexusUnclaim, NexusVolcanicBridge, NexusWorkerRally, NexusImpasse,
    NexusRecall, NexusForge, NexusShackle, NexusEnrage, NexusShockwave, NexusMagicalMeat,
    NexusBloodMoney, NexusGild, NexusChill, NexusCauterize, NexusPowerEnd
};

enum NexusTrap {
    NexusBombard = 10, NexusBladeLotus, NexusAlchemine, NexusRampart, NexusAugrumWall,
    NexusWellOfSouls, NexusSentinel, NexusDefenceEnd,
    NexusWorkALot = 1903, NexusWisdomJuice, NexusTransmutation, NexusSpiritWorkers,
    NexusFrostWeaver, NexusThunderling, NexusReanimation, NexusWormhole, NexusPotionEnd
};

enum { NexusPortcullis = 7, NexusGlacialDoor = 8 };
enum { NexusGoldStatue = 194, NexusTransmutationZone, NexusWormholeZone };

TbResult nexus_use_power(PowerKind power, PlayerNumber owner, NetUserId user, struct Thing *target,
    MapSubtlCoord x, MapSubtlCoord y, KeepPwrLevel level, unsigned long flags);
TbBool nexus_power_can_target(PowerKind power, PlayerNumber owner, const struct Thing *target);
TbBool nexus_impasse_blocks(MapSlabCoord x, MapSlabCoord y);
TbBool nexus_rally_prioritises(const struct Dungeon *dungeon, MapSubtlCoord x, MapSubtlCoord y);
HitPoints nexus_terrain_damage(MapSlabCoord x, MapSlabCoord y, HitPoints damage);
TbBool nexus_activate_trap(struct Thing *trap, struct Thing *target);
TbBool nexus_slap_trap(struct Thing *trap);
TbBool nexus_release_potion(ThingModel recipe, PlayerNumber owner, const struct Coord3d *pos);
TngUpdateRet nexus_update_potion_zone(struct Thing *effect);
struct Thing *nexus_summon_at(const struct Coord3d *pos, ThingModel model, PlayerNumber owner, int level, int seconds);
TbBool nexus_update_summon(struct Thing *summon);
TbBool nexus_load_alchemine(struct Thing *mine, ThingModel potion);
TbBool nexus_trap_suppressed(const struct Thing *trap);
HitPoints nexus_rampart_damage(const struct Thing *trap, HitPoints damage);
HitPoints nexus_magic_door_absorb(struct Thing *door, HitPoints damage);
int32_t nexus_magic_door_reserved(const struct Dungeon *dungeon);
void nexus_release_door_mana(struct Dungeon *dungeon);
void nexus_update_glacial_door(struct Thing *door);

#ifdef __cplusplus
}
#endif
#endif
