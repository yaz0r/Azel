#pragma once

struct sBattleTargetable;

// Launch parameters of an enemy projectile, filled in by the enemy that fires it
struct sBattleProjectileParams
{
    u8 m0_fileBundleIndex;
    s16 m2_modelOffset; // 0: animated sprite
    u16 m4_poseOffset;
    u16 m6_animationOffset;
    const std::vector<sVdp1Quad>* m8_sprite;
    s16 mC_travelTime;
    s16 mE_lifetime;
    s32 m10_speed;
    s32 m14_accelerationY;
    s16 m18_damage;
    u8 m1A_damageType;
    const std::vector<sVdp1Quad>* m1C_launchEffect;
    const std::vector<sVdp1Quad>* m20_trailEffect;
    const std::vector<sVdp1Quad>* m24_hitEffect;
    s16 m28_trailFrequencyMask;
    u8 m2A_launchEffectBundleIndex;
    u8 m2B_trailEffectBundleIndex;
    u8 m2C_hitEffectBundleIndex;
    s8 m2D_hitSound;
    // size 0x30
};

p_workArea battleProjectile_create(sVec3_FP* pSource, sVec3_FP* pTarget, sBattleProjectileParams* pParams);
void createEnemyBeamVolley(s_workAreaCopy* pParent, sVec3_FP* pSource, s16 damage, s8 count, s16 sound);
