#pragma once

// Animated model spawned on a hit; grows until it bursts into bone debris
struct sBattleHitModelArgs
{
    s_workAreaCopy* m0_parent;
    sVec3_FP m4_position;
    sVec3_FP m10_direction;
    fixedPoint m1C_maxScale;
    fixedPoint m20_scaleStep;
    s16 m24_bundleIndex;
    s16 m26_modelOffset;
    s16 m28_animationOffset;
    s16 m2A_poseOffset;
    s16 m2C_debrisLifetime;
    // size 0x30
};

p_workArea createBattleHitModel(sBattleHitModelArgs* pArgs);
