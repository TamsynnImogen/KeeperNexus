#ifndef KFX_NEXUS_SANDBOX_H
#define KFX_NEXUS_SANDBOX_H

#include "globals.h"

#ifdef __cplusplus
extern "C" {
#endif

enum NexusFaction {
    NexusFaction_None,
    NexusFaction_Keeper,
    NexusFaction_Hero,
    NexusFaction_SilentHill,
    NexusFaction_Count,
};

// Summon packets store the level in the low byte and the creature faction above it.
enum { NexusSandboxSummonLevelBits = 8, NexusSandboxSummonLevelMask = (1 << NexusSandboxSummonLevelBits) - 1 };

TbBool nexus_sandbox_active(void);
enum NexusFaction nexus_sandbox_creature_faction(int model);
void nexus_sandbox_setup(PlayerNumber owner);
void nexus_sandbox_upgrade_research(PlayerNumber owner);
TbBool nexus_sandbox_summon(PlayerNumber owner, int model, int level, enum NexusFaction faction);

#ifdef __cplusplus
}
#endif
#endif
