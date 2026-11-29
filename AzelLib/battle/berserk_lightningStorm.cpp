#include "PDS.h"
#include "berserkEffects.h"
#include "berserkShared.h"
#include "battleManager.h"
#include "battleOverlay.h"
#include "battleEngine.h"
#include "battleDragon.h"
#include "battleGrid.h"
#include "battleOverlay_C.h"
#include "battleEngineSub1.h"
#include "battleTargetable.h"
#include "battleGenericData.h"
#include "battleDamageDisplay.h"
#include "kernel/fade.h"
#include "kernel/graphicalObject.h"
#include "kernel/vdp1Allocator.h"
#include "audio/systemSounds.h"
#include "gunShotRootTask.h"
#include "battleIntro.h"
#include "battleResultScreen.h"
#include "homingLaser.h"
#include "BTL_A3/BTL_A3_UrchinFormation.h"
#include "mainMenuDebugTasks.h"
#include "trigo.h"
#include "kernel/animation.h"

struct sLightningStormTargetEntry
{
    sVec3_FP m0_position;
    s16 mC_timer;
    // size 0x10
};

struct sLightningStormTask : public s_workAreaTemplate<sLightningStormTask>
{
    s8 m0_state;
    s16 m2_boltsFired;
    s16 m4_frameCounter;
    u32 m8_flags;
    s16 mC_numDecoyTargets;
    s16 mE_numEnemyTargets;
    s16 m10_boltIntensity;
    sVec3_FP m14;
    sVec3_FP m20;
    sVec3_FP m2C_cameraPosition;
    sVec3_FP m38_cameraAccel;
    sVec3_FP m44_cameraVelocity;
    sVec3_FP m50_cameraTarget;
    sLightningStormTargetEntry* m5C_decoyTargets;
    sLightningStormTargetEntry* m60_enemyTargets;
    // size 0x64
};

struct sLightningBoltTask : public s_workAreaTemplateWithCopy<sLightningBoltTask>
{
    sHomingLaserTrailData m84_trail;
    sVec3_FP mA0_force;
    sVec3_FP mAC_velocity;
    sVec3_FP mB8_position;
    s32 mC4_targetIndex;
    s16 mC8_state;
    s16 mCC_timer;
    sVec3_FP mD0_savedPosition;
    sVec3_FP mDC_direction;
    std::array<sVec3_FP, 4> mE8_jitterPoints;
    sVec3_FP m118_targetPosition;
    s32 m124_hitFlag;
    s16 m128_damage;
    s32 m12C_trackFactor;
    s32 m130_radius;
    s32 m134_attackType;
    // size 0x138
};

// 0602ccfc
static void drawProjectedLine(std::array<sVec3_FP, 2>& segment, u16 color, s32 depth)
{
    Unimplemented();
}

// 0602ceea
static void drawLightningSegment(std::array<sVec3_FP, 2>& segment, u16 color)
{
    std::array<sVec3_FP, 2> transformed;
    transformAndAddVecByCurrentMatrix(&segment[0], &transformed[0]);
    transformAndAddVecByCurrentMatrix(&segment[1], &transformed[1]);
    drawProjectedLine(transformed, color, ((s32)segment[0][2] + (s32)segment[1][2]) / 2);
}

// BTL_A3::060689e4
static void drawLightningArc(sVec3_FP* pStart, sVec3_FP* pEnd, u32 numSubdivisionsLog2, s32 jitter, u16 color)
{
    sVec3_FP step;
    step[0] = (s32)rotateRightR0ByR1((*pEnd)[0] - (*pStart)[0], numSubdivisionsLog2);
    step[1] = (s32)rotateRightR0ByR1((*pEnd)[1] - (*pStart)[1], numSubdivisionsLog2);
    step[2] = (s32)rotateRightR0ByR1((*pEnd)[2] - (*pStart)[2], numSubdivisionsLog2);
    sVec3_FP accumulated = step;

    std::array<sVec3_FP, 2> segment;
    segment[0] = *pStart;
    segment[1] = *pStart + step;
    s32 jitterRange = jitter * 2;
    segment[1][0] += MTH_Mul(randomNumber() >> 16, jitterRange) - jitter;
    segment[1][1] += MTH_Mul(randomNumber() >> 16, jitterRange) - jitter;
    segment[1][2] += MTH_Mul(randomNumber() >> 16, jitterRange) - jitter;

    s32 numSegments = shiftLeft32(1, numSubdivisionsLog2);
    for (s32 i = 0; i < numSegments; i++)
    {
        drawLightningSegment(segment, color);
        segment[0] = segment[1];
        accumulated += step;
        segment[1] = *pStart + accumulated;
        segment[1][0] += MTH_Mul(randomNumber() >> 16, jitterRange) - jitter;
        segment[1][1] += MTH_Mul(randomNumber() >> 16, jitterRange) - jitter;
        segment[1][2] += MTH_Mul(randomNumber() >> 16, jitterRange) - jitter;
    }
    segment[1] = *pEnd;
    drawLightningSegment(segment, color);
}

// BTL_A3::06094278
static void sLightningBoltTask_Update(sLightningBoltTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    bool applyJitter = true;
    sVec3_FP delta;
    sVec3_FP jitter = randomSphericalOffset(pThis->m130_radius);
    pThis->m118_targetPosition += pEngine->m1A0_battleAutoScrollDelta;

    switch (pThis->mC8_state)
    {
    case 0:
    {
        pThis->mAC_velocity += pThis->mA0_force;
        sVec3_FP damping;
        damping[0] = MTH_Mul(pThis->mAC_velocity[0], 0x3333);
        damping[1] = MTH_Mul(pThis->mAC_velocity[1], 0x3333);
        damping[2] = MTH_Mul(pThis->mAC_velocity[2], 0x3333);
        pThis->mAC_velocity -= damping;
        pThis->mB8_position += pThis->mAC_velocity;
        pThis->mA0_force.zeroize();
        pThis->mB8_position -= pEngine->m1A0_battleAutoScrollDelta;
        pThis->mC8_state++;
        break;
    }
    case 1:
    {
        pThis->mB8_position += pEngine->m1A0_battleAutoScrollDelta;
        pThis->mAC_velocity += pThis->mA0_force;
        sVec3_FP damping;
        damping[0] = MTH_Mul(pThis->mAC_velocity[0], 0x3333);
        damping[1] = MTH_Mul(pThis->mAC_velocity[1], 0x3333);
        damping[2] = MTH_Mul(pThis->mAC_velocity[2], 0x3333);
        pThis->mAC_velocity -= damping;
        pThis->mB8_position += pThis->mAC_velocity;
        pThis->mA0_force.zeroize();
        if (--pThis->mCC_timer < 0)
        {
            pThis->mC8_state = 2;
        }
        break;
    }
    case 4:
        pThis->mD0_savedPosition += pEngine->m1A0_battleAutoScrollDelta;
        pThis->mD0_savedPosition += pThis->mDC_direction;
        pThis->m12C_trackFactor -= 0xCCC;
        delta = pThis->m118_targetPosition - pThis->mD0_savedPosition;
        delta[0] = MTH_Mul(delta[0], pThis->m12C_trackFactor);
        delta[1] = MTH_Mul(delta[1], pThis->m12C_trackFactor);
        delta[2] = MTH_Mul(delta[2], pThis->m12C_trackFactor);
        pThis->mB8_position = pThis->mD0_savedPosition + delta;
        if (--pThis->mCC_timer < 0)
        {
            pThis->getTask()->markFinished();
        }
        break;
    case 2:
        pThis->mD0_savedPosition = pThis->mB8_position;
        pThis->mC8_state++;
        pThis->mCC_timer = 0x36;
        pThis->m124_hitFlag = 0;
        [[fallthrough]];
    case 3:
        pThis->mD0_savedPosition += pEngine->m1A0_battleAutoScrollDelta;
        pThis->mD0_savedPosition += pThis->mDC_direction;
        if (0xFFFF < pThis->m12C_trackFactor && pThis->m124_hitFlag == 0)
        {
            pThis->m124_hitFlag = 1;
            applyJitter = false;
            if (pThis->m128_damage == 0)
            {
                pThis->getTask()->markFinished();
            }
            else
            {
                s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
                if (pThis->m134_attackType != 1 || (pDragon->m1C0_statusModifiers & 0x400) == 0)
                {
                    if (pThis->m134_attackType == 0)
                    {
                        s_battleEnemy* pEnemy = gBattleManager->m10_battleOverlay->mC_targetSystem->m0_enemyTargetables[pThis->mC4_targetIndex];
                        if (pEnemy->m4_targetable != nullptr && (pEnemy->m4_targetable->m50_flags & 0x140003) == 0 && pEnemy->m0_isActive > 0)
                        {
                            pThis->m128_damage = phantomSlasher_getBaseDamage(pThis->m128_damage);
                            pThis->m128_damage = computeResistanceDamage(pEnemy->m4_targetable, pThis->m128_damage, 2);
                            applyDamageToEnnemy(pEnemy->m4_targetable, pThis->m128_damage, &pThis->mB8_position, 3, pThis->mDC_direction, fixedPoint(0x2000));
                        }
                    }
                    else if (pThis->m134_attackType == 1)
                    {
                        applyDamageToDragon(pDragon->m8C, pThis->m128_damage, pThis->mB8_position, 2, pThis->mDC_direction, 0x1000);
                    }
                    urchinFormation_createFadeTask(pThis, 0xC210, 0xA94E, 1, 0xA94E, 0xC210, 10);
                    createHitSparkTask(pThis, dramAllocatorEnd[0].mC_fileBundle, &BTL_GenericData::m_0x60ae454_animatedQuad,
                        &pThis->mB8_position, 0x5000, 2, 0x14, &BTL_GenericData::m_0x60ad792_gouraudColors);
                    pThis->getTask()->markFinished();
                    break;
                }
                applyDamageToDragon(pDragon->m8C, pThis->m128_damage, pThis->mB8_position, 2, pThis->mDC_direction, 0x1000);
                urchinFormation_createFadeTask(pThis, 0xC210, 0xE210, 1, 0xE210, 0xC210, 10);
                pThis->m12C_trackFactor -= 0xCCC;
                delta = pThis->m118_targetPosition - pThis->mD0_savedPosition;
                delta[0] = MTH_Mul(delta[0], pThis->m12C_trackFactor);
                delta[1] = MTH_Mul(delta[1], pThis->m12C_trackFactor);
                delta[2] = MTH_Mul(delta[2], pThis->m12C_trackFactor);
                pThis->mB8_position = pThis->mD0_savedPosition + delta;
                pThis->mC8_state++;
                break;
            }
        }
        delta = pThis->m118_targetPosition - pThis->mD0_savedPosition;
        delta[0] = MTH_Mul(delta[0], pThis->m12C_trackFactor);
        delta[1] = MTH_Mul(delta[1], pThis->m12C_trackFactor);
        delta[2] = MTH_Mul(delta[2], pThis->m12C_trackFactor);
        pThis->mB8_position = pThis->mD0_savedPosition + delta;
        pThis->m12C_trackFactor += 0xCCC;
        if (--pThis->mCC_timer < 0)
        {
            pThis->getTask()->markFinished();
        }
        break;
    default:
        break;
    }

    sVec3_FP head = pThis->mB8_position;
    if (applyJitter)
    {
        head += jitter;
    }
    s32 jitterIndex = MTH_Mul(randomNumber() >> 16, 4);
    pThis->mE8_jitterPoints[(s8)jitterIndex] = head;
    sHomingLaserTask_shiftTrailSegments(&pThis->m84_trail, &head, &pEngine->m1A0_battleAutoScrollDelta);

    for (int i = 0; i < 4; i++)
    {
        pThis->mE8_jitterPoints[i] += pEngine->m1A0_battleAutoScrollDelta;
        if ((randomNumber() & 1) == 0)
        {
            sVec3_FP offset = randomSphericalOffset(0xF000);
            sVec3_FP arcEnd = pThis->mE8_jitterPoints[i] + offset;
            drawLightningArc(&pThis->mE8_jitterPoints[i], &arcEnd, 2, 0x1000, 0x837F);
        }
    }
}

// BTL_A3::06094F44
static void sLightningBoltTask_Draw(sLightningBoltTask* pThis)
{
    sHomingLaserTask_DrawSub1(&pThis->m84_trail);
}

// BTL_A3::06094F52
static void sLightningBoltTask_Delete(sLightningBoltTask* pThis)
{
}

// BTL_A3::06093f4c
static sLightningBoltTask* lightningStorm_createBolt(sLightningStormTask* pThis, sVec3_FP* pSourcePosition, s32 radius, s16 damage, const sVec3_FP& targetPosition, s32 targetIndex, s32 attackType)
{
    static const sLightningBoltTask::TypedTaskDefinition definition = {
        nullptr,
        &sLightningBoltTask_Update,
        &sLightningBoltTask_Draw,
        &sLightningBoltTask_Delete,
    };

    sLightningBoltTask* pNewTask = createSiblingTask<sLightningBoltTask>(pThis, &definition);
    pNewTask->m4_vd1Allocation = dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation;
    pNewTask->mCC_timer = 7;
    pNewTask->m12C_trackFactor = 0;
    pNewTask->mC8_state = 0;
    pNewTask->m128_damage = damage;
    pNewTask->m134_attackType = attackType;
    pNewTask->m130_radius = radius;
    pNewTask->mDC_direction = randomSphericalOffset(0x4000);
    pNewTask->mC4_targetIndex = targetIndex;
    pNewTask->m118_targetPosition = targetPosition;
    pNewTask->mA0_force.zeroize();
    pNewTask->mAC_velocity.zeroize();
    pNewTask->mB8_position = *pSourcePosition;

    sVec3_FP offset = randomSphericalOffset(0x5000);
    if (offset[2] >= 0)
    {
        offset[2] -= 0xA000;
    }
    pNewTask->mA0_force += offset;

    sHomingLaserTask_InitSub0(&pNewTask->m84_trail, pNewTask, &pNewTask->mB8_position, pNewTask->m4_vd1Allocation->m4_vdp1Memory, &BTL_GenericData::mBoltLaserData2);
    for (int i = 0; i < 4; i++)
    {
        pNewTask->mE8_jitterPoints[i] = pNewTask->mB8_position;
    }
    return pNewTask;
}

// BTL_A3::0609289e
static void sLightningStormTask_Delete(sLightningStormTask* pThis)
{
    if (pThis->m8_flags & 0x20)
    {
        battleEngine_restoreCameraAfterEnemyAttack();
    }
    gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
}

// BTL_A3::06092866
static void sLightningStormTask_Draw(sLightningStormTask* pThis)
{
    if (pThis->m8_flags & 1)
    {
        sVec3_FP position;
        transformAndAddVecByCurrentMatrix(&gBattleManager->m10_battleOverlay->m18_dragon->mFC_hotpoints[2], &position);
        dragonFieldTaskDrawSub1Sub1(position.m0_X, position.m4_Y, position.m8_Z, 0x1E000);
    }
}

// BTL_A3::060920c0
static void sLightningStormTask_Update(sLightningStormTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    s_battleGrid* pGrid = gBattleManager->m10_battleOverlay->m8_gridTask;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;

    for (int i = 0; i < (u16)pThis->mE_numEnemyTargets; i++)
    {
        s_battleEnemy* pEnemy = pTargetSystem->m0_enemyTargetables[i];
        sVec3_FP& position = pThis->m60_enemyTargets[i].m0_position;
        if (pEnemy->m4_targetable == nullptr || (pEnemy->m4_targetable->m50_flags & 0x140003) != 0 || pEnemy->m0_isActive < 1)
        {
            position += pEngine->m1A0_battleAutoScrollDelta;
        }
        else
        {
            position = *getBattleTargetablePosition(*pEnemy->m4_targetable);
            sVec3_FP transformed;
            transformAndAddVecByCurrentMatrix(&position, &transformed);
            transformAndAddVec(transformed, position, cameraProperties2.m28[1]);
        }
    }

    for (int i = 0; i < (u16)pThis->mC_numDecoyTargets; i++)
    {
        pThis->m5C_decoyTargets[i].m0_position += pEngine->m1A0_battleAutoScrollDelta;
    }

    switch (pThis->m0_state)
    {
    case 0:
    {
        pEngine->m188_flags.m20000 = 1;
        pThis->m8_flags |= 1;
        syncM68KSoundCPU();
        sVec3_FP color;
        battleResultScreen_updateSub0(0x1F, 0x1F, 0, &color);
        battleGrid_setupLightInterpolation(0, pGrid->m1CC_lightColor, color);
        battleResultScreen_updateSub0(0, 0, 0, &color);
        battleGrid_setupLightInterpolation2(0, pGrid->m1E4_lightFalloff0, color);
        pThis->m0_state++;
        pThis->m4_frameCounter = 0;
    }
        [[fallthrough]];
    case 1:
        pThis->m0_state++;
        break;
    case 2:
        for (int i = 0; i < (u16)pThis->mE_numEnemyTargets; i++)
        {
            if (pThis->m60_enemyTargets[i].mC_timer == pThis->m4_frameCounter)
            {
                lightningStorm_createBolt(pThis, &pDragon->mFC_hotpoints[2], 0x5000, pThis->m10_boltIntensity, pThis->m60_enemyTargets[i].m0_position, i, 0);
                if (pThis->m10_boltIntensity < 6)
                {
                    pThis->m10_boltIntensity = 5;
                }
                else
                {
                    pThis->m10_boltIntensity = (s16)intDivide(6, pThis->m10_boltIntensity * 5).asS32();
                }
                pThis->m2_boltsFired++;
            }
        }
        for (int i = 0; i < (u16)pThis->mC_numDecoyTargets; i++)
        {
            if (pThis->m5C_decoyTargets[i].mC_timer == pThis->m4_frameCounter)
            {
                lightningStorm_createBolt(pThis, &pDragon->mFC_hotpoints[2], 0x5000, 0, pThis->m5C_decoyTargets[i].m0_position, i, 0);
                pThis->m2_boltsFired++;
            }
        }
        if ((u16)pThis->m2_boltsFired != (u16)pThis->mC_numDecoyTargets + (u16)pThis->mE_numEnemyTargets)
        {
            pThis->m4_frameCounter++;
            break;
        }
        pThis->m4_frameCounter = 0;
        pThis->m0_state++;
        [[fallthrough]];
    case 3:
        pThis->m8_flags &= ~1;
        battleGrid_setupLightInterpolation2(10, pGrid->m1E4_lightFalloff0, pGrid->m1F0);
        battleGrid_setupLightInterpolation(10, pGrid->m1CC_lightColor, pGrid->m1D8_newLightColor);
        resetProjectVector();
        pThis->m0_state++;
        [[fallthrough]];
    case 4:
        if ((u16)pThis->m4_frameCounter++ > 0x78)
        {
            pThis->getTask()->markFinished();
        }
        break;
    default:
        break;
    }

    if (pThis->m8_flags & 0x20)
    {
        sVec3_FP cameraOffset = readOverlayCameraOffset2(pEngine);
        pThis->m50_cameraTarget += pEngine->m1A0_battleAutoScrollDelta;
        sVec3_FP pull = (cameraOffset + pEngine->mC_battleCenter) - pThis->m50_cameraTarget;
        pull[0] = MTH_Mul(pull[0], 0x28F);
        pull[1] = MTH_Mul(pull[1], 0x28F);
        pull[2] = MTH_Mul(pull[2], 0x28F);
        pThis->m38_cameraAccel += pull;
        pThis->m2C_cameraPosition += pEngine->m1A0_battleAutoScrollDelta;
        battleEngine_resetCameraInterpolation();
        pThis->m44_cameraVelocity += pThis->m38_cameraAccel;
        sVec3_FP damping;
        damping[0] = MTH_Mul(pThis->m44_cameraVelocity[0], 0x3333);
        damping[1] = MTH_Mul(pThis->m44_cameraVelocity[1], 0x3333);
        damping[2] = MTH_Mul(pThis->m44_cameraVelocity[2], 0x3333);
        pThis->m44_cameraVelocity -= damping;
        pThis->m50_cameraTarget += pThis->m44_cameraVelocity;
        pThis->m38_cameraAccel.zeroize();
    }
}

// BTL_A3::06091998
void berserk_createLightningStorm(s_battleEngine* pThis)
{
    static const sLightningStormTask::TypedTaskDefinition definition = {
        nullptr,
        &sLightningStormTask_Update,
        &sLightningStormTask_Draw,
        &sLightningStormTask_Delete,
    };

    sLightningStormTask* pNewTask = createSubTask<sLightningStormTask>(pThis, &definition);
    if (pNewTask == nullptr)
    {
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
        return;
    }

    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    pNewTask->m8_flags = 0;
    pNewTask->mE_numEnemyTargets = pTargetSystem->m20A_numSelectableEnemies;
    pNewTask->m0_state = 0;
    pNewTask->m2_boltsFired = 0;
    pNewTask->m10_boltIntensity = 0x195;
    pNewTask->mC_numDecoyTargets = ((u16)pNewTask->mE_numEnemyTargets < 0xF) ? (0xF - pNewTask->mE_numEnemyTargets) : 0;

    if (pNewTask->mC_numDecoyTargets != 0)
    {
        pNewTask->m5C_decoyTargets = (sLightningStormTargetEntry*)allocateHeapForTask(pNewTask, (u16)pNewTask->mC_numDecoyTargets * sizeof(sLightningStormTargetEntry));
        if (pNewTask->m5C_decoyTargets == nullptr)
        {
            pNewTask->getTask()->markFinished();
            return;
        }
        for (int i = 0; i < (u16)pNewTask->mC_numDecoyTargets; i++)
        {
            sVec3_FP position = pThis->mC_battleCenter;
            sVec3_FP offset = randomSphericalOffset(0x64000);
            switch ((u8)pThis->m22C_dragonCurrentQuadrant)
            {
            case 0:
                if (offset[2] > 0)
                {
                    offset[2] = 0;
                }
                position[2] -= 0x32000;
                break;
            case 1:
                if (offset[0] > 0)
                {
                    offset[0] = 0;
                }
                position[0] -= 0x32000;
                break;
            case 2:
                if (offset[2] < 0)
                {
                    offset[2] = 0;
                }
                position[2] += 0x32000;
                break;
            case 3:
                if (offset[0] < 0)
                {
                    offset[0] = 0;
                }
                position[0] += 0x32000;
                break;
            default:
                break;
            }
            pNewTask->m5C_decoyTargets[i].m0_position = position + offset;
            pNewTask->m5C_decoyTargets[i].mC_timer = MTH_Mul(randomNumber() >> 16, 0x1E);
        }
    }

    if (pNewTask->mE_numEnemyTargets != 0)
    {
        pNewTask->m60_enemyTargets = (sLightningStormTargetEntry*)allocateHeapForTask(pNewTask, (u16)pNewTask->mE_numEnemyTargets * sizeof(sLightningStormTargetEntry));
        if (pNewTask->m60_enemyTargets == nullptr)
        {
            pNewTask->getTask()->markFinished();
            return;
        }
        for (int i = 0; i < (u16)pNewTask->mE_numEnemyTargets; i++)
        {
            s_battleEnemy* pEnemy = pTargetSystem->m0_enemyTargetables[i];
            if (pEnemy->m4_targetable != nullptr && (pEnemy->m4_targetable->m50_flags & 0x140003) == 0 && pEnemy->m0_isActive > 0)
            {
                pNewTask->m60_enemyTargets[i].m0_position = *getBattleTargetablePosition(*pEnemy->m4_targetable);
            }
            else
            {
                pNewTask->m60_enemyTargets[i].m0_position = pThis->mC_battleCenter;
            }
            pNewTask->m60_enemyTargets[i].mC_timer = MTH_Mul(randomNumber() >> 16, 0x14);
        }
    }

    if (!getOverlayCameraData(pThis).isNull())
    {
        sVec3_FP cameraOffset = readOverlayCameraOffset(pThis, performModulo(4, pThis->m22C_dragonCurrentQuadrant + 1));
        if (MTH_Mul(cameraOffset[0], cameraOffset[0]) + MTH_Mul(cameraOffset[1], cameraOffset[1]) + MTH_Mul(cameraOffset[2], cameraOffset[2]) > 0)
        {
            cameraOffset += pThis->mC_battleCenter;
            pNewTask->m14.zeroize();
            pNewTask->m20.zeroize();
            pNewTask->m2C_cameraPosition = cameraOffset;
            pNewTask->m38_cameraAccel.zeroize();
            pNewTask->m44_cameraVelocity.zeroize();
            pNewTask->m50_cameraTarget = gBattleManager->m10_battleOverlay->m18_dragon->m8_position;
            pNewTask->m8_flags |= 0x20;
            battleEngine_enableAttackCamera();
            battleEngine_setCurrentCameraPositionPointer(&pNewTask->m2C_cameraPosition);
            battleEngine_setDesiredCameraPositionPointer(&pNewTask->m50_cameraTarget);
            battleEngine_resetCameraInterpolation();
        }
    }
}
