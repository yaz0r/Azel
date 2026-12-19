#pragma once

#include "battle/battleFormationBase.h"

struct sBTL_A7_2_FormationTask;

p_workArea BTL_A7_2_createFlagship(sBTL_A7_2_FormationTask* pFormation, sEntityGroup* pGroup, s32 entityIndex);
p_workArea BTL_A7_2_createPunisher(sBTL_A7_2_FormationTask* pFormation, sEntityGroup* pGroup, s32 entityIndex, s32 param4);
