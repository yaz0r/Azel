#include "PDS.h"
#include "BTL_A5_formation.h"
#include "BTL_A5_data.h"
#include "BTL_A5_enemy.h"
#include "battle/battleManager.h"
#include "battle/battleOverlay.h"
#include "battle/battleEngine.h"
#include "battle/battleEngineSub0.h"
#include "battle/battleEnemyModels.h"
#include "battle/battleDebug.h"
#include "battle/battleTextDisplay.h"
#include "kernel/graphicalObject.h"
#include "audio/systemSounds.h"
#include "town/town.h"

void battleEngine_UpdateSub1Sub0(s32 param_1);
void battleEngine_displayAttackName(int param1, int param2, int param3);

// 0605c9dc
static void BTL_A5_initFormation_20(sBTL_A5_FormationTask* pThis)
{
    allocateNPC(pThis, 2);
    pThis->mE0_entityGroup.mC_formationNameIndex = 0xF;
    gBattleManager->m10_battleOverlay->m4_battleEngine->m3CC->m2 = 0x78;
    battleEngine_UpdateSub1Sub0(0);
    displayFormationName(0, 1, 9);

    pThis->mE0_entityGroup.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060b0d24);
    pThis->m1CC_dataTable2 = g_BTL_A5->getSaturnPtr(0x060b0f04);
    for (int i = 16; i >= 0; i--)
    {
        pThis->mF4_trailPositions[i] = pThis->m2C_posBlock.m0_position;
    }

    pThis->mF0_flag = 0;
    pThis->m1D4_flag = 0;
    pThis->mE0_entityGroup.m4_positionBlock = &pThis->m2C_posBlock;
    pThis->mE0_entityGroup.mE_numEntities = 0x14;
    pThis->mE0_entityGroup.mF_deadCount = 0;
    pThis->mE0_entityGroup.m0_entityArray = (p_workArea*)allocateHeapForTask(pThis, pThis->mE0_entityGroup.mE_numEntities * sizeof(p_workArea));

    s8 quadrant = gBattleManager->m10_battleOverlay->m4_battleEngine->m22C_dragonCurrentQuadrant;
    s32 leadIdx;
    if (quadrant == 1) leadIdx = 7;
    else if (quadrant == 3) leadIdx = 6;
    else leadIdx = 5;

    for (int i = 0; i < pThis->mE0_entityGroup.mE_numEntities; i++)
    {
        pThis->mE0_entityGroup.m0_entityArray[i] = BTL_A5_createEnemy(pThis, &pThis->mE0_entityGroup, i, (leadIdx == i) ? 1 : 0);
        if (pThis->mE0_entityGroup.m0_entityArray[i] == nullptr)
        {
            pThis->mE0_entityGroup.mF_deadCount++;
        }
    }
}

// 0605cb54
static void BTL_A5_initFormation_10(sBTL_A5_FormationTask* pThis)
{
    allocateNPC(pThis, 2);
    pThis->mE0_entityGroup.mC_formationNameIndex = 0xF;
    gBattleManager->m10_battleOverlay->m4_battleEngine->m3CC->m2 = 0x78;
    battleEngine_UpdateSub1Sub0(0);
    displayFormationName(0, 1, 9);

    pThis->mE0_entityGroup.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060b0f18);
    pThis->m1CC_dataTable2 = g_BTL_A5->getSaturnPtr(0x060b0f04);
    for (int i = 16; i >= 0; i--)
    {
        pThis->mF4_trailPositions[i] = pThis->m2C_posBlock.m0_position;
    }

    pThis->mF0_flag = 0;
    pThis->m1D4_flag = 1;
    pThis->mE0_entityGroup.m4_positionBlock = &pThis->m2C_posBlock;
    pThis->mE0_entityGroup.mE_numEntities = 10;
    pThis->mE0_entityGroup.mF_deadCount = 0;
    pThis->mE0_entityGroup.m0_entityArray = (p_workArea*)allocateHeapForTask(pThis, pThis->mE0_entityGroup.mE_numEntities * sizeof(p_workArea));

    for (int i = 0; i < pThis->mE0_entityGroup.mE_numEntities; i++)
    {
        pThis->mE0_entityGroup.m0_entityArray[i] = BTL_A5_createEnemy(pThis, &pThis->mE0_entityGroup, i, 1);
        if (pThis->mE0_entityGroup.m0_entityArray[i] == nullptr)
        {
            pThis->mE0_entityGroup.mF_deadCount++;
        }
    }
}

// 0605d1b2
static void BTL_A5_formation_updateTrail(sBTL_A5_FormationTask* pThis)
{
    pThis->mF4_trailPositions[0] = pThis->m2C_posBlock.m0_position;
    for (int i = 16; i >= 0; i--)
    {
        pThis->mF4_trailPositions[i + 1] = pThis->mF4_trailPositions[i];
    }
}

// 0605d1f4
static void BTL_A5_formation_chooseAttack(sBTL_A5_FormationTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    bool fromQuadrant1 = false;
    s8 quadrant = pEngine->m22C_dragonCurrentQuadrant;
    if (quadrant == 0)
    {
        battleEngine_initiateEnemyMoveDragon(((randomNumber() & 1) == 0) ? 1 : 2, 0x3c);
        pThis->m28_state = 4;
    }
    else if (quadrant == 2)
    {
        playSystemSoundEffect(0x68);
        battleGenericEnemyGroup_startAttack2(&pThis->mE0_entityGroup, pThis->mE0_entityGroup.mE_numEntities);
        if (pThis->m1D4_flag == 0)
        {
            pThis->mE0_entityGroup.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060b0e14);
        }
        else
        {
            pThis->mE0_entityGroup.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060b0f90);
        }
        battleEngine_initiateRetreatMove(0x3c);
        pThis->m28_state = 7;
    }
    else if ((quadrant == 1) || (quadrant == 3))
    {
        if (quadrant == 1)
        {
            fromQuadrant1 = true;
        }
        if (pThis->m1D0_attackCount++ < 2)
        {
            playSystemSoundEffect(0x68);
            battleGenericEnemyGroup_startAttack(&pThis->mE0_entityGroup, 3);
            if (battleGenericEnemyGroup_isAnyAttacking(&pThis->mE0_entityGroup) != 1)
            {
                pThis->m28_state = 3;
            }
            else
            {
                battleEngine_SetBattleMode(eBattleModes::m7);
                quadrant = pEngine->m22C_dragonCurrentQuadrant;
                if (quadrant == 1)
                {
                    battleEngine_FlagQuadrantBitForAttack(2);
                }
                else if (quadrant == 3)
                {
                    battleEngine_FlagQuadrantBitForAttack(8);
                }
                pThis->m28_state = 5;
            }
        }
        else
        {
            pThis->m1D0_attackCount = 0;
            battleEngine_initiateEnemyMoveDragon(fromQuadrant1 ? 2 : 1, 0x3c);
            pThis->m28_state = 4;
        }
    }
    pEngine->m3CC->m8 = 0;
    pEngine->m3CC->m0 = 0;
}

// 06070e0e
static void BTL_A5_createVoiceText(p_workArea pParent, s16 textIndex, s16 duration, const char* pcmName)
{
    Unimplemented();
}

// 060a40d2
static void BTL_A5_formation_drawDebug(sBTL_A5_FormationTask* pThis, sSaturnPtr stateNames)
{
    Unimplemented();
}

// 0605cd10
static void BTL_A5_formationTask_Update(sBTL_A5_FormationTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    pEngine->m3B2_numBattleFormationRunning++;
    formationCleanupEntityArray(&pThis->mE0_entityGroup);
    if (formationAreAllEntitiesDead(&pThis->mE0_entityGroup) == 1)
    {
        pThis->m28_state = 0xB;
        pEngine->m3CC->m8 = 0;
        pEngine->m3CC->m0 = 0;
        pEngine->m3CC->m2 = 0;
        pEngine->m3CC->m4 = 0;
        pThis->m1D4_flag = 1;
    }
    formationUpdatePosition(&pThis->m2C_posBlock, &pEngine->mC_battleCenter);
    BTL_A5_formation_updateTrail(pThis);
    pThis->mA8_position.m0_X += pEngine->m1A0_battleAutoScrollDelta.m0_X;
    pThis->mA8_position.m4_Y += pEngine->m1A0_battleAutoScrollDelta.m4_Y;
    pThis->mA8_position.m8_Z += pEngine->m1A0_battleAutoScrollDelta.m8_Z;
    pThis->mC0_position2 = pThis->m2C_posBlock.m0_position;
    pThis->mC0_position2.m8_Z -= 0x12000;

    if (!battleEngine_isBattleIntroFinished() || (pThis->m1D4_flag != 0) || (pThis->mF0_flag == 0))
    {
        switch (pThis->m28_state)
        {
        case 0:
            if (battleEngine_isBattleIntroFinished())
            {
                battleEngine_SetBattleMode(eBattleModes::m7);
                battleEngine_setupAttackCamera(&pThis->m2C_posBlock.m0_position, 0x50000, 0);
                pThis->m28_state = 1;
            }
            break;
        case 1:
            if (pEngine->m188_flags.m2000)
            {
                BTL_A5_createVoiceText(pThis, 4, 0xF, "B_A5_00.PCM");
                battleEngine_restoreCameraDefault();
                pThis->m28_state = 2;
            }
            break;
        case 2:
            if (pThis->m24_counter1++ > 0x54)
            {
                pThis->m24_counter1 = 0;
                pEngine->m188_flags.m100_attackAnimationFinished = 1;
                pThis->m28_state = 4;
            }
            break;
        case 3:
            if (battleEngine_isPlayerTurnActive())
            {
                return;
            }
            if (pEngine->m3CC->m8 == 1)
            {
                BTL_A5_formation_chooseAttack(pThis);
            }
            break;
        case 4:
            if (!pEngine->m188_flags.m400000)
            {
                pThis->m28_state = 3;
                pEngine->m3CC->m8 = 0;
                pEngine->m3CC->m0 = 0;
            }
            break;
        case 5:
            if (pEngine->m188_flags.m2000)
            {
                battleEngine_displayAttackName(1, 0x1E, 0);
                battleGenericEnemyGroup_launchAttack(&pThis->mE0_entityGroup);
                pThis->m28_state = 6;
            }
            break;
        case 6:
            if (pThis->m24_counter1++ > 0xF)
            {
                pThis->m24_counter1 = 0;
                pEngine->m188_flags.m100_attackAnimationFinished = 1;
                pThis->m28_state = 4;
            }
            break;
        case 7:
            if (pEngine->m188_flags.m2000)
            {
                battleEngine_displayAttackName(2, 0x23, 0);
                battleEngine_FlagQuadrantBitForAttack(4);
                battleGenericEnemyGroup_launchAttack(&pThis->mE0_entityGroup);
                pThis->m28_state = 8;
            }
            break;
        case 8:
            if (pThis->m24_counter1++ > 0x3C)
            {
                pThis->m24_counter1 = 0;
                pThis->mE0_entityGroup.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060b0d24);
                pEngine->m188_flags.m100_attackAnimationFinished = 1;
                pThis->m28_state = 4;
            }
            break;
        case 9:
            if (pEngine->m188_flags.m2000)
            {
                for (int i = 0; i < pThis->mE0_entityGroup.mE_numEntities; i++)
                {
                    p_workArea pEntity = pThis->mE0_entityGroup.m0_entityArray[i];
                    if (pEntity == nullptr || pEntity->getTask()->isFinished())
                    {
                        pThis->mE0_entityGroup.m0_entityArray[i] = nullptr;
                    }
                    else
                    {
                        static_cast<sBattleGenericEnemy*>(pEntity)->m14_flags |= 8;
                    }
                }
                battleEngine_displayAttackName(3, 0x28, 0);
                pEngine->m188_flags.m10000 = 1;
                pEngine->m188_flags.m100_attackAnimationFinished = 1;
                pThis->m28_state = 0xB;
            }
            break;
        case 0xB:
            if (pThis->m26_counter2++ > 0x4B)
            {
                pThis->m26_counter2 = 0;
                decreaseNPCRefCount(2);
                pThis->getTask()->markFinished();
            }
            break;
        default:
            pThis->m28_state = 0xB;
            break;
        }
        if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1a])
        {
            BTL_A5_formation_drawDebug(pThis, g_BTL_A5->getSaturnPtr(0x060b0cfc));
        }
    }
    else
    {
        pThis->m1D4_flag = 1;
        battleEngine_SetBattleMode(eBattleModes::m7);
        pEngine->m3CC->m8 = 0;
        pEngine->m3CC->m0 = 0;
        pEngine->m3CC->m2 = 0;
        pEngine->m3CC->m4 = 0;
        pThis->m28_state = 9;
    }
}

// 0605cc8c
void BTL_A5_createFormation(s_workAreaCopy* pParent, u32 arg0)
{
    static const sBTL_A5_FormationTask::TypedTaskDefinition def = {
        nullptr,
        &BTL_A5_formationTask_Update,
        nullptr,
        nullptr,
    };

    sBTL_A5_FormationTask* pTask = createSubTaskWithCopy<sBTL_A5_FormationTask>(pParent, &def);
    if (!pTask)
        return;

    s16 subBattleId = gBattleManager->m6_subBattleId;
    if (subBattleId == 2)
    {
        pTask->m28_state = 3;
        BTL_A5_initFormation_20(pTask);
    }
    else if (subBattleId == 3)
    {
        pTask->m28_state = 3;
        BTL_A5_initFormation_10(pTask);
    }
    else
    {
        pTask->m28_state = 0;
        BTL_A5_initFormation_20(pTask);
    }

    battleEngine_FlagQuadrantBitForSafety(4);
    battleEngine_FlagQuadrantBitForDanger(1);
    pTask->m2C_posBlock.m78_interpRate = 0xA3D;
}
