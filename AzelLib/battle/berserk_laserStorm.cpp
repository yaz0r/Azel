#include "PDS.h"
#include "berserkEffects.h"
#include "homingLaser.h"
#include "kernel/graphicalObject.h"
#include "kernel/vdp1Allocator.h"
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
#include "audio/systemSounds.h"
#include "gunShotRootTask.h"
#include "battleIntro.h"
#include "battleResultScreen.h"
#include "mainMenuDebugTasks.h"
#include "trigo.h"
#include "kernel/animation.h"

// FIXME audit findings:
// 8. [MEDIUM] Struct m28/m2C/m30 layout wrong (3 separate s32, not sVec3_FP + separate)

//=============================================================================
// Laser Storm
//=============================================================================

// BTL_A3::0608e7a2
static void sLaserStormBeamTask_Init(sHomingLaserTask* pThis, sHomingLaserRootTask::sHomingLaserRootTask_sub* pTarget)
{
    pThis->m4_vd1Allocation = dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation;
    pThis->m84_targetable = pTarget->m0_targetable;
    if (pThis->m84_targetable == nullptr || (pThis->m84_targetable->m50_flags & 0x140003) != 0)
    {
        pThis->getTask()->markFinished();
        return;
    }

    pThis->m8C_laserSource = pTarget->m4_pLaserSource;
    pThis->m88_targetablePosition = getBattleTargetablePosition(*pThis->m84_targetable);
    pThis->m80_laserIndexInGroup = pTarget->m8_pLaserId;
    pThis->m90_dragonPosition = &gBattleManager->m10_battleOverlay->m18_dragon->m8_position;
    pThis->m10_laserPosition = *pThis->m8C_laserSource;
    pThis->m6C_numFramesToDestination = 10;
    pThis->m70_totalLaserNumFrames = 10;
    pThis->m74 = (u8)pThis->m80_laserIndexInGroup * 3 + 0x3C;
    pThis->m60.resize(10);
    pThis->m64_laserTrajectory.resize(10);
    pThis->m58.resize(1);
    pThis->m5C_laserArc.resize(1);
    pThis->m58[0] = 0;
    pThis->m5C_laserArc[0] = 0;
    for (int i = 0; i < 10; i++)
    {
        pThis->m64_laserTrajectory[i].zeroize();
    }
    sHomingLaserTask_InitSub0(&pThis->mF0, pThis, pThis->m90_dragonPosition, pThis->m4_vd1Allocation->m4_vdp1Memory, &g_BTL_GenericData->mLaserData);
}

// BTL_A3::0608e8ec
static void sLaserStormBeamTask_Update(sHomingLaserTask* pThis)
{
    switch (pThis->m7E_status)
    {
    case 0:
        if (pThis->m74-- < 0)
        {
            pThis->m74 = 0;
            pThis->m7E_status++;
            pThis->m_DrawMethod = &sHomingLaserTask_Draw;
            playSystemSoundEffect(8);
        }
        break;
    case 1:
        if (pThis->m84_targetable == nullptr || (pThis->m84_targetable->m50_flags & 0x140003) != 0)
        {
            pThis->m7E_status = 2;
            pThis->m34_laserDelta = pThis->m64_laserTrajectory[0] - pThis->m64_laserTrajectory[1];
            pThis->m6C_numFramesToDestination = 10;
            break;
        }
        for (int i = 8; i >= 0; i--)
        {
            pThis->m64_laserTrajectory[i + 1] = pThis->m64_laserTrajectory[i];
        }
        if (pThis->m6C_numFramesToDestination < 1)
        {
            pThis->m64_laserTrajectory[0] = *pThis->m88_targetablePosition - *pThis->m8C_laserSource;
            s16 damage = 0xB4;
            pThis->m34_laserDelta = pThis->m64_laserTrajectory[0] - pThis->m64_laserTrajectory[1];
            pThis->m6C_numFramesToDestination = 10;
            pThis->m5C_laserArc[0] = 0x10000;
            pThis->m7E_status++;
            for (int i = 0; i < (u8)pThis->m80_laserIndexInGroup; i++)
            {
                damage = (s16)((u32)(setDividend((s32)damage << 16, 0x50000, 0x60000) + 0x8000) >> 16);
            }
            damage = computeSprScaledDamage(damage);
            damage = computeResistanceDamage(pThis->m84_targetable, damage, 2);
            applyDamageToEnnemy(pThis->m84_targetable, damage, pThis->m88_targetablePosition, 3, pThis->m34_laserDelta, fixedPoint(0x2000));
        }
        else
        {
            sVec3_FP delta = *pThis->m88_targetablePosition - *pThis->m8C_laserSource;
            fixedPoint t = FP_Div((pThis->m70_totalLaserNumFrames - pThis->m6C_numFramesToDestination) * 0x10000, pThis->m70_totalLaserNumFrames << 16);
            delta[0] = MTH_Mul(t, delta[0]);
            delta[1] = MTH_Mul(t, delta[1]);
            delta[2] = MTH_Mul(t, delta[2]);
            pThis->m10_laserPosition = delta + *pThis->m8C_laserSource;
            pThis->m64_laserTrajectory[0] = delta;
            pThis->m6C_numFramesToDestination--;
        }
        break;
    case 2:
        for (int i = 8; i >= 0; i--)
        {
            pThis->m64_laserTrajectory[i + 1] = pThis->m64_laserTrajectory[i];
        }
        pThis->m64_laserTrajectory[0] += pThis->m34_laserDelta;
        if (gBattleManager->m10_battleOverlay->mC_targetSystem->m204_cameraMaxAltitude < pThis->m60[0][1])
        {
            if (pThis->m6C_numFramesToDestination-- < 0)
            {
                pThis->getTask()->markFinished();
            }
        }
        else
        {
            pThis->getTask()->markFinished();
        }
        break;
    default:
        break;
    }
}

struct sLaserStormTask : public s_workAreaTemplateWithCopy<sLaserStormTask>
{
    // 0x00: m0_fileBundle (inherited)
    // 0x04: m4_vd1Allocation (inherited)
    sHomingLaserRootTask::sHomingLaserRootTask_sub* m8_targets; // 0x08 -- allocated target array
    u8 mC_pad[0x10];                   // 0x0C..0x1B
    sVec3_FP m1C_beamPosition;         // 0x1C -- computed beam origin
    sVec3_FP m28_positionOffset;       // 0x28 -- offset from m234
    sVec3_FP m2C_altitudeOffset;       // 0x2C -- Y offset
    sVec3_FP m40_cameraPosition;       // 0x40
    sVec3_FP m4C_cameraAngle;          // 0x4C
    u8 m54_pad[4];
    sVec3_FP m58_cameraRotation;       // 0x58
    s16 m64_timer1;                    // 0x64
    s16 m66_totalDuration;             // 0x66
    u8 m68_pad[4];
    s16 m6C_state;                     // 0x6C
    s16 m6E_numTargets;                // 0x6E
    // size 0x70
};

// BTL_A3::0608ed20
static void sLaserStormTask_Update(sLaserStormTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;

    s16 state = pThis->m6C_state;
    if (state == 0)
    {
        // State 0: init -- compute beam height, create beam sub-tasks for each enemy
        if (pThis->m6E_numTargets < 0)
            pThis->m6E_numTargets = 1;

        // Compute Y position for beam -- max of dragon altitude or enemy altitude + offsets
        s32 dragonAltY = ((s32)pDragon->m8_position[1] - (s32)pEngine->m234[1]) + 0x1E000;
        s32 enemyAltY = (s32)pEngine->m234[1] + 0x64000;
        s32 beamY = (dragonAltY > enemyAltY) ? dragonAltY : enemyAltY;
        pThis->m2C_altitudeOffset = sVec3_FP(0, fixedPoint(beamY), 0);

        // Compute beam position = m234 + offsets
        pThis->m1C_beamPosition[0] = pEngine->m234[0] + pThis->m28_positionOffset[0];
        pThis->m1C_beamPosition[1] = pEngine->m234[1] + (s32)pThis->m2C_altitudeOffset[1];
        pThis->m1C_beamPosition[2] = pEngine->m234[2] + pThis->m28_positionOffset[2];

        // Create beam sub-tasks for each valid target
        for (s32 i = 0; i < pThis->m6E_numTargets; i++)
        {
            if ((pTargetSystem->m0_enemyTargetables[i]->m4_targetable->m50_flags & 0x40000) == 0)
            {
                pThis->m8_targets[i].m0_targetable = pTargetSystem->m0_enemyTargetables[i]->m4_targetable;
                pThis->m8_targets[i].m4_pLaserSource = &pThis->m1C_beamPosition;
                pThis->m8_targets[i].m8_pLaserId = (s8)i;
                // Create beam sub-task (0x10C WithCopy, def at 060ad570)
                static const sHomingLaserTask::TypedTaskDefinition beamDef = {
                    &sLaserStormBeamTask_Init,
                    &sLaserStormBeamTask_Update,
                    nullptr,
                    nullptr,
                };
                createSubTaskWithArgWithCopy<sHomingLaserTask, sHomingLaserRootTask::sHomingLaserRootTask_sub*>(pThis, &pThis->m8_targets[i], &beamDef);
            }
        }

        // Camera setup
        battleEngine_enableAttackCamera();
        pThis->m4C_cameraAngle.m4_Y = 0xA000;
        battleEngineSub1_UpdateSub2(&pThis->m40_cameraPosition, pDragon->m8_position,
            pThis->m4C_cameraAngle, pThis->m58_cameraRotation);
        battleEngine_setCurrentCameraPositionPointer(&pThis->m40_cameraPosition);
        battleEngine_setDesiredCameraPositionPointer(&pThis->m1C_beamPosition);

        pThis->m6C_state++;
        s16 totalDuration = pThis->m6E_numTargets * 3 + 0x46;
        pThis->m66_totalDuration = totalDuration;
        pThis->m64_timer1 = totalDuration;

        createParticleCloudTask(pThis, dramAllocatorEnd[0].mC_fileBundle, &BTL_GenericData::m_0x60ae454_animatedQuad,
            &pThis->m1C_beamPosition, 0x5000, 0, 0x3C, &BTL_GenericData::m_0x60ad4f6_gouraudColors);
        createParticleCloudTask(pThis, dramAllocatorEnd[0].mC_fileBundle, &BTL_GenericData::m_0x60ae454_animatedQuad,
            &pThis->m1C_beamPosition, 0xA000, 0, 0x3C, &BTL_GenericData::m_0x60ad4f6_gouraudColors);
        createParticleCloudTask(pThis, dramAllocatorEnd[0].mC_fileBundle, &BTL_GenericData::m_0x60ae454_animatedQuad,
            &pThis->m1C_beamPosition, 0xF000, 0, 0x3C, &BTL_GenericData::m_0x60ad4f6_gouraudColors);
    }
    else if (state == 1)
    {
        // State 1: wait for beams to complete
        battleEngineSub1_UpdateSub2(&pThis->m40_cameraPosition, pDragon->m8_position,
            pThis->m4C_cameraAngle, pThis->m58_cameraRotation);

        s16 timer = pThis->m64_timer1;
        pThis->m64_timer1 = timer - 1;
        if (timer < 0)
        {
            pThis->m6C_state++;
            pThis->m64_timer1 = 0x2D;
        }
        else
        {
            // Switch camera target partway through
            if ((s32)pThis->m64_timer1 == pThis->m66_totalDuration - 0x3C)
            {
                battleEngine_setDesiredCameraPositionPointer(&pEngine->m234);
            }
            // Update beam position
            pThis->m1C_beamPosition[0] = pEngine->m234[0] + pThis->m28_positionOffset[0];
            pThis->m1C_beamPosition[1] = pEngine->m234[1] + (s32)pThis->m2C_altitudeOffset[1];
            pThis->m1C_beamPosition[2] = pEngine->m234[2] + pThis->m28_positionOffset[2];
        }
    }
    else if (state == 2)
    {
        // State 2: fade out and finish
        battleEngineSub1_UpdateSub2(&pThis->m40_cameraPosition, pDragon->m8_position,
            pThis->m4C_cameraAngle, pThis->m58_cameraRotation);

        s16 timer = pThis->m64_timer1 - 1;
        pThis->m64_timer1 = timer;
        if (timer < 0)
        {
            battleEngine_restoreCameraDefault();
            pEngine->m188_flags.m100_attackAnimationFinished = 1;
            pThis->getTask()->markFinished();
        }
    }
}

// BTL_A3::0608f100
void berserk_createLaserStorm(s_battleEngine* pThis)
{
    static const sLaserStormTask::TypedTaskDefinition definition = {
        nullptr,
        &sLaserStormTask_Update,
        nullptr,
        nullptr, // no delete -- update handles finish + m100
    };

    sLaserStormTask* pNewTask = createSubTaskWithCopy<sLaserStormTask>(pThis, &definition);
    if (pNewTask == nullptr)
    {
        pThis->m188_flags.m100_attackAnimationFinished = 1;
        return;
    }

    s32 numEnemies = battleEngine_getNumActiveEnemies();
    pNewTask->m6E_numTargets = (s16)numEnemies;

    // Allocate target array
    sHomingLaserRootTask::sHomingLaserRootTask_sub* targets = (sHomingLaserRootTask::sHomingLaserRootTask_sub*)allocateHeapForTask(
        pNewTask, (s16)pNewTask->m6E_numTargets * sizeof(sHomingLaserRootTask::sHomingLaserRootTask_sub));
    pNewTask->m8_targets = targets;
}
