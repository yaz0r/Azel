#pragma once

#include "battleTargetable.h"

// Status ailment index: bit (1 << index) in m1C0_statusModifiers, slot in m1D8_statusTimers
enum eDragonStatus
{
    eDragonStatus_stun = 0, // gun only (Revive)
    eDragonStatus_poison = 1, // (Antidote)
    eDragonStatus_slow = 2, // slower gauge (Restore Speed)
    eDragonStatus_stop = 3, // cannot move around (Free Action)
    eDragonStatus_pain = 4, // double damage taken (Anesthetic)
    eDragonStatus_bind = 5, // fewer gauges (Unbind)
    eDragonStatus_count = 6,
};

struct s_battleDragon : public s_workAreaTemplateWithCopy<s_battleDragon>
{
    //0/4 are copy
    sVec3_FP m8_position;
    sVec3_FP m14_rotation;
    sVec3_FP m44_deltaRotation;
    sVec3_FP m5C_deltaPosition;
    sVec3_FP m74_targetRotation;
    s32 m84; // 1: play homing laser animation
    s32 m88;
    sBattleTargetable m8C;
    sVec3_FP mF0;
    std::array<sVec3_FP, 6> mFC_hotpoints;
    sVec3_FP m144; // not sure of type yet
    sVec3_FP m1A4;
    u32 m1C0_statusModifiers;
    u32 m1C4; // 0x01=animUpdatePending, 0x02=riderIdleAnim, 0x04=riderReactAnim, 0x08=dead, 0x10=takingDamage, 0x40=forceAnimRefresh, 0x80=rider1AnimDelay, 0x100=rider2AnimDelay, 0x200=rider1SpecialAnim
    s32 m1C8;
    s16 m1CC_currentAnimation;
    s16 m1CE_positionInAnimList;
    s16 m1D0;
    s16 m1D4_damageTaken;
    s16 m1D6;
    std::array<s16, eDragonStatus_count> m1D8_statusTimers; // indexed by eDragonStatus
    s16 m1E4;
    s16 m1E6_attackBuffTimer;
    s16 m1E8_defenseBuffTimer;
    s16 m1EA_agilityBuffTimer;
    s16 m1EC_shieldDuration;
    s16 m1EE;
    s16 m1F0;
    s16 m1F2;
    s16 m1F4;
    s16 m1F6;
    s16 m1F8;
    s16 m1FA;
    s16 m1FC;
    s16 m1FE;
    s16 m200;
    s16 m202;
    s16 m204;
    s16 m206;
    fixedPoint m208;
    s32 m20C;
    s16 m210;
    std::array<s8, 4> m244;
    std::array<s8, 4> m248;
    p_workArea m24C_lightWingEffectTask;
    // size 0x250
};

void battleEngine_createDragonTask(s_workAreaCopy* parent);

