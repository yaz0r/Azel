#pragma once

#include "BTL_A3_UrchinFormation.h"
#include "battle/battleTargetable.h"

struct sUrchin : public s_workAreaTemplateWithArgWithCopy<sUrchin, sGenericFormationPerTypeData*>
{
    sVec3_FP m8;
    sVec3_FP m14_positionCurrent;
    sVec3_FP m20_positionTarget;
    sVec3_FP m2C_positionDelta;
    sVec3_FP m38_rotationCurrent;
    sVec3_FP m44_rotationTarget;
    sVec3_FP m50_rotationDelta;
    s_3dModel m5C_model;
    s8 mAC;
    s8 mAD;
    s8 mAE;
    s8 mAF;
    s8 mB0_flags;
    s8 mB1;
    s8 mB2;
    s16 mB4;
    s16 mB6_numTargetables;
    s16 mB8_delay;
    s16 mBC_damage;
    std::vector<sBattleTargetable> mC0_targetable;
    std::vector<sVec3_FP> mC4_position;
    p_workArea mC8;
    sGenericFormationPerTypeData* mCC;
    sSharedFormationState* mD0;
    p_workArea mD4;
    p_workArea mD8;
    //size 0xDC
};

void createUrchin(struct sGenericFormationPerTypeData* pConfig, struct sSharedFormationState&, int, int);
