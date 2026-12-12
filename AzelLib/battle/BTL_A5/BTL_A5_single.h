#pragma once

#include "battle/battleFormationBase.h"

// Entity group of the SUNA enemies, followed by the group state they share
struct sBTL_A5_SingleGroup : public sEntityGroup
{
    u8 m10;
    s8 m11_formationIndex;
    u8 m12_reformCounter;
    u8 m13_attackingMask; // bit per entity
    std::array<s32, 6> m14_isDead;
    // size 0x2C
};

p_workArea BTL_A5_createEnemySingle(p_workArea pParent, sBTL_A5_SingleGroup* pGroup, s32 entityIndex, s32 isLead);
void BTL_A5_createFormation_single(s_workAreaCopy* pParent, u32 arg0);
