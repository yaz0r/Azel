#include "PDS.h"
#include "battleEnemyProjectile.h"
#include "battleManager.h"
#include "battleOverlay.h"
#include "battleEngine.h"
#include "battleDragon.h"
#include "battleTargetable.h"
#include "particleEffect.h"
#include "gunShotRootTask.h"
#include "kernel/vdp1AnimatedQuad.h"
#include "kernel/vdp1Allocator.h"
#include "kernel/graphicalObject.h"
#include "kernel/animation.h"
#include "kernel/fileBundle.h"
#include "kernel/rayDisplay.h"
#include "audio/systemSounds.h"
#include "mainMenuDebugTasks.h"

void createExplosionAtPosition(sVec3_FP* param_1, sVec3_FP* param_2, int param_3, u8 param_4);

// Addresses are the BTL_A7_2 copies; every battle overlay carries this code.

struct sBattleProjectile : public s_workAreaTemplateWithCopy<sBattleProjectile>
{
    sVec3_FP m8_position;
    sVec3_FP m14_velocity;
    sVec3_FP m20_acceleration;
    void* m2C_visual; // sAnimatedQuad* or s_3dModel*
    u8 m30_isModel;
    s16 m32_lifetime;
    s16 m34_damage;
    u8 m36_damageType;
    const std::vector<sVdp1Quad>* m38_trailEffect;
    u8 m3C_trailEffectBundleIndex;
    const std::vector<sVdp1Quad>* m40_hitEffect;
    u8 m44_hitEffectBundleIndex;
    s16 m46_trailFrequencyMask;
    s8 m48_hitSound;
    // size 0x4C
};

// 060a3daa
static void battleProjectile_update(sBattleProjectile* pThis)
{
    pThis->m8_position += pThis->m14_velocity;
    pThis->m14_velocity += pThis->m20_acceleration;
    if (pThis->m30_isModel == 0)
    {
        sGunShotTask_UpdateSub4((sAnimatedQuad*)pThis->m2C_visual);
    }
    else
    {
        stepAnimation((s_3dModel*)pThis->m2C_visual);
    }

    if (pThis->m38_trailEffect)
    {
        if (((s32)pThis->m46_trailFrequencyMask & randomNumber()) == 0)
        {
            createParticleEffect(dramAllocatorEnd[pThis->m3C_trailEffectBundleIndex].mC_fileBundle, pThis->m38_trailEffect, &pThis->m8_position, nullptr, nullptr, 0x10000, nullptr, 0);
        }
    }

    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    sVec3_FP projectileView;
    transformAndAddVecByCurrentMatrix(&pThis->m8_position, &projectileView);
    sVec3_FP dragonView;
    transformAndAddVecByCurrentMatrix(&pDragon->m8_position, &dragonView);
    sVec3_FP hitPosition;
    if (sGunShotTask_UpdateSub0(&projectileView, 0, &dragonView, 0x5000, &hitPosition) > 0)
    {
        applyDamageToDragon(pDragon->m8C, pThis->m34_damage, pDragon->m8_position, 3, pThis->m14_velocity, pThis->m36_damageType);
        if (pThis->m40_hitEffect)
        {
            createParticleEffect(dramAllocatorEnd[pThis->m44_hitEffectBundleIndex].mC_fileBundle, pThis->m40_hitEffect, &pThis->m8_position, nullptr, nullptr, 0x10000, nullptr, 0);
        }
        pThis->m32_lifetime = 0;
    }

    if (--pThis->m32_lifetime < 0)
    {
        if (pThis->m40_hitEffect)
        {
            createParticleEffect(dramAllocatorEnd[pThis->m44_hitEffectBundleIndex].mC_fileBundle, pThis->m40_hitEffect, &pThis->m8_position, nullptr, nullptr, 0x10000, nullptr, 0);
        }
        if (pThis->m48_hitSound >= 0)
        {
            playSystemSoundEffect(pThis->m48_hitSound);
        }
        pThis->getTask()->markFinished();
    }
}

// 060a3f94
static void battleProjectile_drawModel(sBattleProjectile* pThis)
{
    if (pThis->m32_lifetime >= 0)
    {
        sVec2_FP angles;
        computeLookAt(pThis->m14_velocity, angles);
        sVec3_FP rotation;
        rotation.m0_X = -angles[0];
        rotation.m4_Y = angles[1] + fixedPoint(0x8000000);
        rotation.m8_Z = 0;
        pushCurrentMatrix();
        translateCurrentMatrix(&pThis->m8_position);
        rotateCurrentMatrixYXZ(&rotation);
        ((s_3dModel*)pThis->m2C_visual)->m18_drawFunction((s_3dModel*)pThis->m2C_visual);
        popMatrix();
    }
}

// 060a3fec
static void battleProjectile_drawParticle(sBattleProjectile* pThis)
{
    if (pThis->m32_lifetime >= 0)
    {
        drawProjectedParticle((sAnimatedQuad*)pThis->m2C_visual, &pThis->m8_position);
    }
}

// 060a4008
static void battleProjectile_computeVelocity(sBattleProjectile* pThis, sVec3_FP* pSource, sVec3_FP* pTarget, sBattleProjectileParams* pParams)
{
    s16 travelTime = pParams->mC_travelTime;
    sVec3_FP delta = *pTarget - *pSource;
    sVec2_FP angles;
    computeLookAt(delta, angles);
    pThis->m20_acceleration.m0_X = MTH_Mul(pParams->m10_speed, getCos(angles[1].getInteger() & 0xFFF));
    pThis->m20_acceleration.m4_Y = pParams->m14_accelerationY;
    pThis->m20_acceleration.m8_Z = MTH_Mul(pParams->m10_speed, getSin(angles[1].getInteger() & 0xFFF));

    fixedPoint time = fixedPoint((s32)travelTime << 16);
    pThis->m14_velocity.m0_X = FP_Div(delta.m0_X, time) - ((pThis->m20_acceleration.m0_X.m_value >> 1) * (s32)travelTime);
    pThis->m14_velocity.m4_Y = FP_Div(delta.m4_Y, time) - ((pThis->m20_acceleration.m4_Y.m_value >> 1) * (s32)travelTime);
    pThis->m14_velocity.m8_Z = FP_Div(delta.m8_Z, time) - ((pThis->m20_acceleration.m8_Z.m_value >> 1) * (s32)travelTime);
    pThis->m14_velocity += gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta;
}

// 060a4380
p_workArea battleProjectile_create(sVec3_FP* pSource, sVec3_FP* pTarget, sBattleProjectileParams* pParams)
{
    static const sBattleProjectile::TypedTaskDefinition particleDefinition = { nullptr, &battleProjectile_update, &battleProjectile_drawParticle, nullptr }; // 060ae074
    static const sBattleProjectile::TypedTaskDefinition modelDefinition = { nullptr, &battleProjectile_update, &battleProjectile_drawModel, nullptr }; // 060ae064

    npcFileDeleter* pBundle = dramAllocatorEnd[pParams->m0_fileBundleIndex].mC_fileBundle;
    sBattleProjectile* pThis;
    if (pParams->m2_modelOffset == 0)
    {
        pThis = createSubTaskWithCopy<sBattleProjectile>(pBundle, &particleDefinition);
        pThis->m0_fileBundle = pBundle->m0_fileBundle;
        pThis->m4_vd1Allocation = pBundle->m4_vd1Allocation;
        pThis->m30_isModel = 0;
        sAnimatedQuad* pQuad = new (allocateHeapForTask(pThis, sizeof(sAnimatedQuad))) sAnimatedQuad();
        pThis->m2C_visual = pQuad;
        particleInitSub(pQuad, pBundle->m4_vd1Allocation->m4_vdp1Memory, pParams->m8_sprite);
        for (u32 frames = randomNumber() & 0xF; frames != 0; frames--)
        {
            sGunShotTask_UpdateSub4(pQuad);
        }
    }
    else
    {
        pThis = createSubTask<sBattleProjectile>(gBattleManager->m10_battleOverlay->m18_dragon, &modelDefinition);
        pThis->m0_fileBundle = pBundle->m0_fileBundle;
        pThis->m4_vd1Allocation = pBundle->m4_vd1Allocation;
        pThis->m30_isModel = 1;
        s_3dModel* pModel = new (allocateHeapForTask(pThis, sizeof(s_3dModel))) s_3dModel();
        pThis->m2C_visual = pModel;
        s_fileBundle* pFile = pThis->m0_fileBundle;
        sAnimationData* pAnimation = nullptr;
        if (pParams->m6_animationOffset != 0)
        {
            pAnimation = pFile->getAnimation(pParams->m6_animationOffset);
        }
        sStaticPoseData* pPose = pFile->getStaticPose(pParams->m4_poseOffset, pFile->getModelHierarchy(pParams->m2_modelOffset)->countNumberOfBones());
        init3DModelRawData(pThis, pModel, 0, pFile, pParams->m2_modelOffset, pAnimation, pPose, nullptr, nullptr);
    }

    pThis->m8_position = *pSource;
    battleProjectile_computeVelocity(pThis, pSource, pTarget, pParams);
    pThis->m32_lifetime = pParams->mE_lifetime;
    pThis->m34_damage = pParams->m18_damage;
    pThis->m36_damageType = pParams->m1A_damageType;
    if (pParams->m1C_launchEffect)
    {
        createParticleEffect(dramAllocatorEnd[pParams->m2A_launchEffectBundleIndex].mC_fileBundle, pParams->m1C_launchEffect, pSource, nullptr, nullptr, 0x10000, nullptr, 0);
    }
    pThis->m38_trailEffect = pParams->m20_trailEffect;
    if (pThis->m38_trailEffect)
    {
        pThis->m3C_trailEffectBundleIndex = pParams->m2B_trailEffectBundleIndex;
        pThis->m46_trailFrequencyMask = pParams->m28_trailFrequencyMask;
    }
    pThis->m40_hitEffect = pParams->m24_hitEffect;
    if (pThis->m40_hitEffect)
    {
        pThis->m44_hitEffectBundleIndex = pParams->m2C_hitEffectBundleIndex;
    }
    if (pParams->m2D_hitSound >= 0)
    {
        pThis->m48_hitSound = pParams->m2D_hitSound;
    }
    return pThis;
}

struct sEnemyBeamArg
{
    sBattleTargetable* m0_target;
    sVec3_FP* m4_source;
    u8 m8;
    s16 mA_damage;
    s16 mC_sound;
    // size 0x10
};

struct sEnemyBeam : public s_workAreaTemplateWithArgWithCopy<sEnemyBeam, sEnemyBeamArg*>
{
    const quadColor* m10_colors;
    sVec3_FP m14_position;
    sVec3_FP m20_previousPosition;
    sVec3_FP m2C_velocity;
    s32 m44_width;
    s32 m58_timer;
    u8 m60_state;
    u8 m61;
    sBattleTargetable* m64_target;
    sVec3_FP* m68_targetPosition;
    s16 m70_damage;
    // size 0x74
};

static const quadColor enemyBeamColors = { 0x821F, 0x821F, 0x821F, 0x821F }; // 060ae000
static const s8 enemyBeamDragonHotpoints[3] = { 0, 4, 5 }; // 060ae020

// 060a37e8
static void enemyBeam_init(sEnemyBeam* pThis, sEnemyBeamArg* pArg)
{
    pThis->m4_vd1Allocation = dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation;
    pThis->m64_target = pArg->m0_target;
    if ((pThis->m64_target == nullptr) || (pThis->m64_target->m50_flags & 0x40000))
    {
        pThis->getTask()->markFinished();
        return;
    }
    pThis->m14_position = *pArg->m4_source;
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    pThis->m68_targetPosition = &pDragon->mFC_hotpoints[enemyBeamDragonHotpoints[performModulo2(3, randomNumber())]];
    pThis->m61 = pArg->m8;
    pThis->m58_timer = 0xE;
    pThis->m44_width = 0x3000;
    pThis->m70_damage = pArg->mA_damage;
    if (pArg->mC_sound != -1)
    {
        playSystemSoundEffect(pArg->mC_sound);
    }
    pThis->m10_colors = &enemyBeamColors;
}

// 060a38a2
static void enemyBeam_update(sEnemyBeam* pThis)
{
    sVec3_FP& autoScroll = gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta;
    sVec3_FP oldPosition = pThis->m14_position;
    if (pThis->m60_state == 0)
    {
        if ((pThis->m64_target == nullptr) || (pThis->m64_target->m50_flags & 0x140000))
        {
            pThis->m60_state = 1;
            pThis->m2C_velocity = pThis->m14_position - pThis->m20_previousPosition;
            pThis->m2C_velocity = autoScroll + pThis->m2C_velocity;
            pThis->m14_position = pThis->m2C_velocity + pThis->m14_position;
            pThis->m58_timer = 10;
        }
        else
        {
            sVec3_FP delta = *pThis->m68_targetPosition - pThis->m14_position;
            if (pThis->m58_timer < 1)
            {
                pThis->m14_position = *pThis->m68_targetPosition;
                pThis->m14_position = autoScroll + pThis->m14_position;
                pThis->m58_timer = 0;
                s16 damage = computeResistanceDamage(pThis->m64_target, pThis->m70_damage, 0);
                sVec3_FP hitPosition;
                transformAndAddVec(*pThis->m64_target->m4_pPosition, hitPosition, cameraProperties2.m28[1]);
                applyDamageToDragon(*pThis->m64_target, damage, hitPosition, 1, pThis->m2C_velocity, 0x800);
                createExplosionAtPosition(&pThis->m14_position, &autoScroll, 0x10000, 1);
                pThis->getTask()->markFinished();
            }
            else
            {
                fixedPoint step = FP_Div(0x10000, fixedPoint(pThis->m58_timer << 16));
                delta.m0_X = MTH_Mul(step, delta.m0_X);
                delta.m4_Y = MTH_Mul(step, delta.m4_Y);
                delta.m8_Z = MTH_Mul(step, delta.m8_Z);
                pThis->m58_timer--;
                pThis->m14_position = delta + pThis->m14_position;
                pThis->m14_position = autoScroll + pThis->m14_position;
                pThis->m2C_velocity = pThis->m14_position - oldPosition;
            }
        }
    }
    else if (pThis->m60_state == 1)
    {
        if (pThis->m58_timer-- < 0)
        {
            createExplosionAtPosition(&pThis->m14_position, &autoScroll, 0x10000, 1);
            pThis->getTask()->markFinished();
        }
        else
        {
            pThis->m14_position = pThis->m2C_velocity + pThis->m14_position;
            if (pThis->m14_position.m4_Y < 1)
            {
                createExplosionAtPosition(&pThis->m14_position, &autoScroll, 0x10000, 1);
                pThis->getTask()->markFinished();
            }
        }
    }
    pThis->m20_previousPosition = oldPosition + autoScroll;
}

// 060a3c7c
static void enemyBeam_draw(sEnemyBeam* pThis)
{
    if (pThis->m10_colors == nullptr)
    {
        pThis->m10_colors = &enemyBeamColors;
    }
    std::array<sVec3_FP, 2> line;
    line[0] = pThis->m14_position;
    line[1] = pThis->m20_previousPosition;
    u16 vdp1Memory = pThis->m4_vd1Allocation->m4_vdp1Memory;
    displayRaySegment(line, 0x800, vdp1Memory + 0x10B0, 0x318, vdp1Memory + 0x2F0C, pThis->m10_colors, 8);
}

struct sEnemyBeamVolley : public s_workAreaTemplateWithCopy<sEnemyBeamVolley>
{
    sEnemyBeamArg m8_beamArg;
    s16 m18_count;
    s16 m1A_delay;
    // size 0x1C
};

// 060a3d5c
static void enemyBeamVolley_update(sEnemyBeamVolley* pThis)
{
    if (pThis->m1A_delay-- < 0)
    {
        pThis->m1A_delay = 2;
        if (pThis->m18_count-- < 1)
        {
            pThis->getTask()->markFinished();
        }
        else
        {
            static const sEnemyBeam::TypedTaskDefinition beamDefinition = { &enemyBeam_init, &enemyBeam_update, &enemyBeam_draw, nullptr }; // 060ae024
            createSiblingTaskWithArg<sEnemyBeam, sEnemyBeamArg*>(pThis, &pThis->m8_beamArg, &beamDefinition);
        }
    }
}

// 060a3ce8
void createEnemyBeamVolley(s_workAreaCopy* pParent, sVec3_FP* pSource, s16 damage, s8 count, s16 sound)
{
    static const sEnemyBeamVolley::TypedTaskDefinition definition = { nullptr, &enemyBeamVolley_update, nullptr, nullptr }; // 060ae034
    sEnemyBeamVolley* pThis = createSubTaskWithCopy<sEnemyBeamVolley>(pParent, &definition);
    pThis->m8_beamArg.m0_target = &gBattleManager->m10_battleOverlay->m18_dragon->m8C;
    pThis->m8_beamArg.m4_source = pSource;
    pThis->m8_beamArg.m8 = 0;
    pThis->m8_beamArg.mA_damage = damage;
    pThis->m8_beamArg.mC_sound = sound;
    pThis->m18_count = count;
    pThis->m1A_delay = 2;
}
