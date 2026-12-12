#pragma once

struct sBTL_A5_FormationTask;
struct sEntityGroup;
void BTL_A5_countEnemyKilled();
p_workArea BTL_A5_createEnemy(sBTL_A5_FormationTask* pParent, sEntityGroup* pGroup, s32 entityIndex, s32 isLead);
