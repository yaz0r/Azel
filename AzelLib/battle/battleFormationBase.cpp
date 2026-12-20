#include "PDS.h"
#include "battleEnemyModels.h"
#include "battleFormationBase.h"
#include "battleManager.h"
#include "battleOverlay.h"
#include "battleEngine.h"
#include "battleEngineSub0.h"
#include "battleDebug.h"
#include "battleTextDisplay.h"
#include "battleIntro.h"

void battleEngine_displayAttackName(int param1, int param2, int param3);
void battleEngine_PlayAttackCamera(int param1);

// 0609b740
void formationCleanupEntityArray(sEntityGroup* pGroup)
{
    for (int i = 0; i < pGroup->mE_numEntities; i++)
    {
        p_workArea entity = pGroup->m0_entityArray[i];
        if (entity == nullptr || (entity->getTask()->m14_flags & TASK_FLAGS_FINISHED))
        {
            pGroup->m0_entityArray[i] = nullptr;
        }
    }
}

// 0609b72c
s32 formationAreAllEntitiesDead(sEntityGroup* pGroup)
{
    if (pGroup->mF_deadCount >= pGroup->mE_numEntities)
    {
        return 1;
    }
    return 0;
}

// 0609b6cc
s32 formationCheckEntityFlag(sEntityGroup* pGroup, u32 flagBit)
{
    u32 mask = 1 << (flagBit & 0xFF);
    for (int i = 0; i < pGroup->mE_numEntities; i++)
    {
        p_workArea entity = pGroup->m0_entityArray[i];
        if (entity == nullptr || (entity->getTask()->m14_flags & TASK_FLAGS_FINISHED))
        {
            pGroup->m0_entityArray[i] = nullptr;
        }
        else if ((static_cast<sBattleGenericEnemy*>(entity)->m14_flags & mask) != 0)
        {
            return 1;
        }
    }
    return 0;
}

// 0609ae9c
void formationUpdatePosition(sFormationPositionBlock* pBlock, sVec3_FP* pBattleCenter)
{
    pBlock->m18_velocity.m0_X = pBlock->m30_target.m0_X - pBlock->m60_currentInterp.m0_X;
    pBlock->m18_velocity.m4_Y = pBlock->m30_target.m4_Y - pBlock->m60_currentInterp.m4_Y;
    pBlock->m18_velocity.m8_Z = pBlock->m30_target.m8_Z - pBlock->m60_currentInterp.m8_Z;

    pBlock->m18_velocity.m0_X = MTH_Mul(pBlock->m78_interpRate, pBlock->m18_velocity.m0_X);
    pBlock->m18_velocity.m4_Y = MTH_Mul(pBlock->m78_interpRate, pBlock->m18_velocity.m4_Y);
    pBlock->m18_velocity.m8_Z = MTH_Mul(pBlock->m78_interpRate, pBlock->m18_velocity.m8_Z);

    pBlock->m60_currentInterp += pBlock->m18_velocity;

    pBlock->m0_position.m0_X = pBattleCenter->m0_X + pBlock->m60_currentInterp.m0_X;
    pBlock->m0_position.m4_Y = pBattleCenter->m4_Y + pBlock->m60_currentInterp.m4_Y;
    pBlock->m0_position.m8_Z = pBattleCenter->m8_Z + pBlock->m60_currentInterp.m8_Z;
}

// 060a27dc (BTL_A5)
void formationEnableAttackCamera(sFormationTaskBase* pThis)
{
    battleEngine_enableAttackCamera();
    battleEngine_setDesiredCameraPositionPointer(&pThis->mC0_position2);
    battleEngine_setCurrentCameraPositionPointer(&pThis->mA8_position);
    battleEngine_resetCameraInterpolation();
}

// 060a40d2 (BTL_A5)
void formationDrawDebug(p_workArea pThis, sSaturnPtr stateNames)
{
    Unimplemented();
}

// 060a3d58 (BTL_A5)
void formationPositionBlockDrawDebug(sFormationPositionBlock* pBlock, s32 row)
{
    Unimplemented();
}

// 0609b2fc
void formationApplyAutoScroll(sFormationTaskBase* pThis)
{
    sVec3_FP& autoScroll = gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta;
    pThis->mA8_position += autoScroll;
    pThis->mC0_position2 += autoScroll;
}

// 0609b60a
void formationTriggerAttack(sEntityGroup* pGroup, s8 attackType)
{
    u32 attackBit = 1 << ((u8)attackType);
    for (s32 i = 0; i < pGroup->mE_numEntities; i++)
    {
        p_workArea pEntity = pGroup->m0_entityArray[i];
        if (pEntity == nullptr || pEntity->getTask()->isFinished())
        {
            pGroup->m0_entityArray[i] = nullptr;
        }
        else
        {
            static_cast<sBattleGenericEnemy*>(pEntity)->m14_flags |= attackBit;
        }
    }
}

// 0609b65e
void formationTriggerAttackFollowup(sEntityGroup* pGroup, s8 attackType)
{
    u32 attackBit = 1 << ((u8)attackType);
    for (s32 i = 0; i < pGroup->mE_numEntities; i++)
    {
        p_workArea pEntity = pGroup->m0_entityArray[i];
        if (pEntity == nullptr || pEntity->getTask()->isFinished())
        {
            pGroup->m0_entityArray[i] = nullptr;
        }
        else
        {
            static_cast<sBattleGenericEnemy*>(pEntity)->m14_flags &= ~attackBit;
        }
    }
}

// 060698e6
// formationCreateIntroEffect is defined in battleFormationIntroEffect.cpp
// (shared across BTL_X0 / BTL_A7_2 etc.) - delegates to
// formationCreateIntroEffectImpl with flag = 0, matching every known call site.

struct sFormationTransitionTask : public s_workAreaTemplate<sFormationTransitionTask>
{
    s32 m0_dragonYDelta;
    s32 m4_dragonYTarget;
    s32 m8_enemyAltitudeDelta;
    s32 mC_enemyAltitudeTarget;
    std::array<s32, 4> m10_speedDelta;
    std::array<s32, 4> m20_speedTarget;
    s32 m30_centerYDelta;
    s32 m34_centerYTarget;
    fixedPoint m38_remaining;
    fixedPoint m3C_step;
    // size 0x40
};

// 0609bb4c (BTL_A7_2)
static void formationTransitionTask_update(sFormationTransitionTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    pThis->m38_remaining -= pThis->m3C_step;
    if (pThis->m38_remaining < 0)
    {
        pThis->m38_remaining = 0;
        pThis->getTask()->markFinished();
    }
    pEngine->m104_dragonPosition.m4_Y = pThis->m4_dragonYTarget - MTH_Mul(pThis->m38_remaining, pThis->m0_dragonYDelta);
    pEngine->m270_enemyAltitude.m4_Y = pThis->mC_enemyAltitudeTarget - MTH_Mul(pThis->m38_remaining, pThis->m8_enemyAltitudeDelta);
    pEngine->m234.m4_Y = pThis->m34_centerYTarget - MTH_Mul(pThis->m38_remaining, pThis->m30_centerYDelta);
    for (int i = 0; i < 4; i++)
    {
        pEngine->m45C_perQuadrantDragonSpeed[i] = pThis->m20_speedTarget[i] - MTH_Mul(pThis->m38_remaining, pThis->m10_speedDelta[i]);
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A] != 0)
    {
        vdp2DebugPrintSetPosition(1, 0x13);
        vdp2PrintfSmallFont("%3d", pEngine->m104_dragonPosition.m4_Y.asS32() >> 0xC);
        vdp2DebugPrintSetPosition(5, 0x13);
        vdp2PrintfSmallFont("%3d", pThis->m4_dragonYTarget >> 0xC);
        vdp2DebugPrintSetPosition(5, 0x13);
        vdp2PrintfSmallFont("%3d", pThis->m0_dragonYDelta >> 0xC);
        vdp2DebugPrintSetPosition(0xE, 0x13);
        vdp2PrintfSmallFont("%3d", MTH_Mul(pThis->m38_remaining, pThis->m0_dragonYDelta).asS32() >> 0xC);
        vdp2DebugPrintSetPosition(1, 0x14);
        vdp2PrintfSmallFont("%3d", pEngine->m270_enemyAltitude.m4_Y.asS32() >> 0xC);
        vdp2DebugPrintSetPosition(5, 0x14);
        vdp2PrintfSmallFont("%3d", pThis->mC_enemyAltitudeTarget >> 0xC);
        vdp2DebugPrintSetPosition(9, 0x14);
        vdp2PrintfSmallFont("%3d", pThis->m8_enemyAltitudeDelta >> 0xC);
        vdp2DebugPrintSetPosition(0xE, 0x14);
        vdp2PrintfSmallFont("%3d", MTH_Mul(pThis->m38_remaining, pThis->m8_enemyAltitudeDelta).asS32() >> 0xC);
        vdp2DebugPrintSetPosition(1, 0x15);
        vdp2PrintfSmallFont("%3d", pEngine->m234.m4_Y.asS32() >> 0xC);
        vdp2DebugPrintSetPosition(5, 0x15);
        vdp2PrintfSmallFont("%3d", pThis->m34_centerYTarget >> 0xC);
        vdp2DebugPrintSetPosition(9, 0x15);
        vdp2PrintfSmallFont("%3d", pThis->m30_centerYDelta >> 0xC);
        vdp2DebugPrintSetPosition(0xE, 0x15);
        vdp2PrintfSmallFont("%3d", MTH_Mul(pThis->m38_remaining, pThis->m30_centerYDelta).asS32() >> 0xC);
    }
}

// 0609b9a0 (BTL_A7_2)
void formationCreateTransitionTask(sFormationTaskBase* pThis, sSaturnPtr data)
{
    static const sFormationTransitionTask::TypedTaskDefinition definition = {
        nullptr,
        &formationTransitionTask_update,
        nullptr,
        nullptr,
    };
    sFormationTransitionTask* pTask = createSubTask<sFormationTransitionTask>(pThis, &definition);
    if (pTask == nullptr)
        return;

    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    u8 quadrant = pEngine->m22C_dragonCurrentQuadrant;
    pTask->m4_dragonYTarget = readSaturnS32(data + 0x10 + quadrant * 4);
    pTask->m0_dragonYDelta = pTask->m4_dragonYTarget - pEngine->m104_dragonPosition.m4_Y.asS32();
    pTask->mC_enemyAltitudeTarget = readSaturnS32(data + quadrant * 4);
    pTask->m8_enemyAltitudeDelta = pTask->mC_enemyAltitudeTarget - pEngine->m270_enemyAltitude.m4_Y.asS32();
    for (int i = 0; i < 4; i++)
    {
        pTask->m20_speedTarget[i] = readSaturnS32(data + 0x20 + i * 4);
        pTask->m10_speedDelta[i] = pTask->m20_speedTarget[i] - pEngine->m45C_perQuadrantDragonSpeed[i].asS32();
        pEngine->m364_perQuadrantDragonAltitude[i] = readSaturnS32(data + 0x10 + i * 4);
        pEngine->m374_perQuadrantEnemyAltitude[i] = readSaturnS32(data + i * 4);
    }
    pTask->m34_centerYTarget = readSaturnS32(data + 0x30);
    pTask->m30_centerYDelta = pTask->m34_centerYTarget - pEngine->m234.m4_Y.asS32();
    pTask->m38_remaining = 0x10000;
    pTask->m3C_step = FP_Div(0x10000, readSaturnS32(data + 0x34) * 0x10000);
}

// 060698ea
static void formationCreateAttackDisplay(sFormationTaskBase* pThis, s16 nameIndex, s16 param3, s32 param4)
{
    Unimplemented();
}

// 0609b776
void formationSubStateMachine(sFormationTaskBase* pThis, sEntityGroup* pGroup)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;

    switch (pThis->m28_state)
    {
    case 0:
    {
        s32 active = battleEngine_isPlayerTurnActive();
        if (active != 0)
            return;
        if (pEngine->m3CC->m8 == 1)
        {
            pThis->mD8_updateCallback(pThis);
        }
        break;
    }
    case 1:
    {
        s32 active = battleEngine_isPlayerTurnActive();
        if (active == 0)
        {
            battleEngine_restoreCameraDefault();
            pThis->m28_state = 0;
        }
        break;
    }
    case 2:
        if (pEngine->m188_flags.m2000)
        {
            if (pThis->mCD_displayMode == 1)
            {
                battleEngine_displayAttackName(pThis->mD0_attackNameIndex, pThis->mCE_attackDuration, 0);
            }
            else if (pThis->mCD_displayMode == 2)
            {
                formationCreateAttackDisplay(pThis, pThis->mD0_attackNameIndex, pThis->m20, pThis->mD4_attackFlag);
            }
            formationTriggerAttack(pGroup, pThis->mCC_attackType);
            pThis->m28_state++;
        }
        break;
    case 3:
        formationTriggerAttackFollowup(pGroup, pThis->mCC_attackType);
        pThis->m28_state++;
        // fallthrough
    case 4:
    {
        s16 count = pThis->m24_counter1;
        pThis->m24_counter1 = count + 1;
        if (count > pThis->mCE_attackDuration)
        {
            pThis->m24_counter1 = 0;
            pEngine->m188_flags.m100_attackAnimationFinished = 1;
            pThis->m28_state = 1;
        }
        break;
    }
    case 5:
        if (pEngine->m188_flags.m2000)
        {
            battleEngine_initiateEnemyMoveDragon(pThis->mDD_moveDirection, pThis->mDE_moveAgility);
            pThis->m28_state = 6;
        }
        break;
    case 6:
    {
        s32 finished = battleEngine_isBattleIntroFinished();
        if (finished != 0)
        {
            if (pThis->mDC_attackCamera == -1)
            {
                battleEngine_SetBattleMode(eBattleModes::m9);
            }
            else
            {
                battleEngine_PlayAttackCamera(pThis->mDC_attackCamera);
            }
            pThis->m28_state = 2;
        }
        break;
    }
    case 7:
    {
        s16 count = pThis->m26_counter2;
        pThis->m26_counter2 = count + 1;
        if (count > 0x3C)
        {
            pThis->m26_counter2 = 0;
            pThis->getTask()->markFinished();
        }
        break;
    }
    default:
        pThis->m28_state = 7;
        break;
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A] != 0)
    {
        vdp2PrintStatus.m14_oldPalette = vdp2PrintStatus.m10_palette;
        vdp2PrintStatus.m10_palette = 0xC000;
        vdp2DebugPrintSetPosition(1, 2);
        vdp2PrintfSmallFont("FRM ST:%1d", pThis->m28_state);
        vdp2DebugPrintSetPosition(1, 3);
        vdp2PrintfSmallFont("FRM CT:%3d", pThis->m26_counter2);
        vdp2PrintStatus.m10_palette = vdp2PrintStatus.m14_oldPalette;
    }
}
