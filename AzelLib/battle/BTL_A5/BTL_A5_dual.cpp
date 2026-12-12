#include "PDS.h"
#include "BTL_A5_dual.h"
#include "BTL_A5_data.h"
#include "BTL_A5_enemy.h"
#include "BTL_A5_single.h"
#include "BTL_A5_formation.h"
#include "battle/battleManager.h"
#include "battle/battleOverlay.h"
#include "battle/battleEngine.h"
#include "battle/battleEngineSub0.h"
#include "battle/battleDragon.h"
#include "battle/battleEnemyModels.h"
#include "battle/battleDebug.h"
#include "battle/battleTextDisplay.h"
#include "kernel/graphicalObject.h"
#include "audio/systemSounds.h"
#include "town/town.h"
#include "commonOverlay.h"

void battleEngine_UpdateSub1Sub0(s32 param_1);
void battleEngine_displayAttackName(int param1, int param2, int param3);

// TUP swarm (group 1) with SUNA leaders (group 2)
struct sBTL_A5_DualFormation : public s_workAreaTemplateWithArgAndBase<sBTL_A5_DualFormation, sBTL_A5_FormationTask>
{
    sBTL_A5_SingleGroup m1D0_group2;
    sFormationPositionBlock m1FC_posBlock2;
    s8 m278_attackCounter;
    s8 m27C_variant;
    s32 m280_attackCameraActive;
    s32 m284_allSwarmDead;
    s32 m288_allSingleDead;
    // size 0x28C
};

// 0605f922
static void BTL_A5_dualFormation_spreadSingleGroup(sBTL_A5_DualFormation* pThis)
{
    sBTL_A5_SingleGroup& group = pThis->m1D0_group2;
    for (s8 i = 0; i < group.mE_numEntities; i++)
    {
        p_workArea pEntityI = group.m0_entityArray[i];
        if ((group.m14_isDead[i] != 0) || (pEntityI == nullptr) || pEntityI->getTask()->isFinished())
            continue;
        for (s8 j = 0; j < group.mE_numEntities; j++)
        {
            p_workArea pEntityJ = group.m0_entityArray[j];
            if ((group.m14_isDead[j] != 0) || (pEntityJ == nullptr) || pEntityJ->getTask()->isFinished())
                continue;

            // The positions live in the overlay's formation table, which the original edits in place
            u8* pPositionJ = getSaturnPtr(group.m8_dataTable + j * 0xC);
            if (i == j)
            {
                if ((j == 0) || (j == 1))
                {
                    WRITE_BE_U32(pPositionJ, READ_BE_S32(pPositionJ) + (s32)(randomNumber() & 0x1fff) - 0x1000);
                    WRITE_BE_U32(pPositionJ + 8, READ_BE_S32(pPositionJ + 8) + (s32)(randomNumber() & 0x1fff) - 0x1000);
                }
            }
            else
            {
                sVec3_FP positionI = readSaturnVec3(group.m8_dataTable + i * 0xC);
                sVec3_FP positionJ = readSaturnVec3(group.m8_dataTable + j * 0xC);
                s32 distance = vecDistance(positionI, positionJ).asS32();
                if (distance < 0xa000)
                {
                    if ((s32)positionI.m0_X - (s32)positionJ.m0_X < 0)
                        WRITE_BE_U32(pPositionJ, READ_BE_S32(pPositionJ) + 0x1000);
                    else
                        WRITE_BE_U32(pPositionJ, READ_BE_S32(pPositionJ) - 0x1000);
                    if ((s32)positionI.m8_Z - (s32)positionJ.m8_Z < 0)
                        WRITE_BE_U32(pPositionJ + 8, READ_BE_S32(pPositionJ + 8) + 0x1000);
                    else
                        WRITE_BE_U32(pPositionJ + 8, READ_BE_S32(pPositionJ + 8) - 0x1000);
                }
                else if (distance < 0x32000)
                {
                    WRITE_BE_U32(pPositionJ, READ_BE_S32(pPositionJ) + (s32)(randomNumber() & 0x1fff) - 0x1000);
                    WRITE_BE_U32(pPositionJ + 8, READ_BE_S32(pPositionJ + 8) + (s32)(randomNumber() & 0x1fff) - 0x1000);
                }
                else
                {
                    if ((s32)positionI.m0_X - (s32)positionJ.m0_X < 0)
                        WRITE_BE_U32(pPositionJ, READ_BE_S32(pPositionJ) - 0x2000);
                    else
                        WRITE_BE_U32(pPositionJ, READ_BE_S32(pPositionJ) + 0x2000);
                    if ((s32)positionI.m8_Z - (s32)positionJ.m8_Z < 0)
                        WRITE_BE_U32(pPositionJ + 8, READ_BE_S32(pPositionJ + 8) - 0x4000);
                    else
                        WRITE_BE_U32(pPositionJ + 8, READ_BE_S32(pPositionJ + 8) + 0x4000);
                }
            }
            if (READ_BE_S32(pPositionJ) > 0x18fff)
                WRITE_BE_U32(pPositionJ, 0x19000);
            if (READ_BE_S32(pPositionJ) < -0x18fff)
                WRITE_BE_U32(pPositionJ, (u32)-0x19000);
            if (READ_BE_S32(pPositionJ + 8) > 0x13fff)
                WRITE_BE_U32(pPositionJ + 8, 0x14000);
            if (READ_BE_S32(pPositionJ + 8) < -0x13fff)
                WRITE_BE_U32(pPositionJ + 8, (u32)-0x14000);
        }
    }
}

// 0605fbf4
static void BTL_A5_dualFormation_updateTrail(sBTL_A5_DualFormation* pThis)
{
    pThis->mF4_trailPositions[0] = pThis->m2C_posBlock.m0_position;
    for (int i = 16; i >= 0; i--)
    {
        pThis->mF4_trailPositions[i + 1] = pThis->mF4_trailPositions[0];
    }
}

// 0605fc2a
static void BTL_A5_dualFormation_chooseAttack(sBTL_A5_DualFormation* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    bool fromQuadrant1 = false;
    bool anyReady = false;

    u8 quadrant = pEngine->m22C_dragonCurrentQuadrant;
    if (quadrant == 0)
    {
        if (gBattleManager->m10_battleOverlay->m18_dragon->m1C0_statusModifiers & (1 << eDragonStatus_stun))
        {
            battleEngine_initiateEnemyMoveDragon(((randomNumber() & 1) == 0) ? 1 : 2, 0x3c);
            pThis->m28_state = 1;
            pEngine->m3CC->m8 = 0;
            pEngine->m3CC->m0 = 0;
            return;
        }
        if (pThis->m288_allSingleDead != 0)
        {
            battleEngine_initiateEnemyMoveDragon(((randomNumber() & 1) == 0) ? 1 : 2, 0x3c);
            pThis->m28_state = 1;
            pEngine->m3CC->m8 = 0;
            pEngine->m3CC->m0 = 0;
            return;
        }
        sBTL_A5_SingleGroup& group = pThis->m1D0_group2;
        for (int i = 0; i < group.mE_numEntities; i++)
        {
            if (group.m14_isDead[i] != 0)
                continue;
            p_workArea pEntity = group.m0_entityArray[i];
            if ((pEntity == nullptr) || pEntity->getTask()->isFinished())
            {
                group.m0_entityArray[i] = nullptr;
            }
            else if ((shiftLeft32(1, i) & group.m13_attackingMask) == 0)
            {
                anyReady = true;
            }
        }
        if (!anyReady)
        {
            pThis->m28_state = 0;
            pEngine->m3CC->m8 = 0;
            pEngine->m3CC->m0 = 0;
            return;
        }
        for (int i = 0; i < group.mE_numEntities; i++)
        {
            if (group.m14_isDead[i] == 0)
            {
                battleGenericEnemyGroup_startEntityAttack2(&group, i);
            }
        }
        battleEngine_SetBattleMode(eBattleModes::m9);
        battleEngine_FlagQuadrantBitForAttack(1);
        pThis->m28_state = 6;
        return;
    }

    if (quadrant == 1)
    {
        fromQuadrant1 = true;
    }
    else if (quadrant == 2)
    {
        if (pThis->m284_allSwarmDead != 0)
        {
            battleEngine_initiateEnemyMoveDragon(((randomNumber() & 1) == 0) ? 1 : 2, 0x3c);
            pThis->m28_state = 1;
            pEngine->m3CC->m8 = 0;
            pEngine->m3CC->m0 = 0;
            return;
        }
        playSystemSoundEffect(0x68);
        if (battleGenericEnemyGroup_startAttack2(&pThis->mE0_entityGroup, pThis->mE0_entityGroup.mE_numEntities) == 1)
        {
            pThis->mE0_entityGroup.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060b12b8 + ((((s32)pThis->m27C_variant & 0xFFFF) * 0x78) & 0xFF));
            battleEngine_initiateRetreatMove(0x3c);
            battleEngine_FlagQuadrantBitForAttack(4);
            pThis->m28_state = 4;
            return;
        }
        battleEngine_initiateEnemyMoveDragon(((randomNumber() & 1) == 0) ? 1 : 2, 0x3c);
        pThis->m28_state = 1;
        pEngine->m3CC->m8 = 0;
        pEngine->m3CC->m0 = 0;
        return;
    }
    else if (quadrant != 3)
    {
        return;
    }

    if (pThis->m278_attackCounter++ > 1)
    {
        pThis->m278_attackCounter = 0;
        battleEngine_initiateEnemyMoveDragon(fromQuadrant1 ? 2 : 1, 0x3c);
        pEngine->m3CC->m8 = 0;
        pEngine->m3CC->m0 = 0;
        pThis->m28_state = 1;
        return;
    }
    if (pThis->m284_allSwarmDead != 0)
    {
        battleEngine_initiateEnemyMoveDragon(((randomNumber() & 1) == 0) ? 1 : 2, 0x3c);
        pThis->m28_state = 1;
        pEngine->m3CC->m8 = 0;
        pEngine->m3CC->m0 = 0;
        return;
    }
    playSystemSoundEffect(0x68);
    battleGenericEnemyGroup_startAttack(&pThis->mE0_entityGroup, 3);
    if (battleGenericEnemyGroup_isAnyAttacking(&pThis->mE0_entityGroup) != 1)
    {
        battleEngine_initiateEnemyMoveDragon(((randomNumber() & 1) == 0) ? 1 : 2, 0x3c);
        pThis->m28_state = 1;
        pEngine->m3CC->m8 = 0;
        pEngine->m3CC->m0 = 0;
        return;
    }
    battleEngine_SetBattleMode(eBattleModes::m7);
    battleEngine_FlagQuadrantBitForAttack((pEngine->m22C_dragonCurrentQuadrant == 3) ? 8 : 2);
    pThis->m28_state = 2;
}

// 0605f3a4
static void BTL_A5_dualFormation_Update(sBTL_A5_DualFormation* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    pEngine->m3B2_numBattleFormationRunning++;
    formationCleanupEntityArray(&pThis->mE0_entityGroup);
    formationCleanupEntityArray(&pThis->m1D0_group2);
    if (formationAreAllEntitiesDead(&pThis->mE0_entityGroup) == 1)
    {
        pThis->m284_allSwarmDead = 1;
        battleEngine_FlagQuadrantBitForSafety(0);
        battleEngine_FlagQuadrantBitForSafety(1);
        battleEngine_FlagQuadrantBitForDanger(0xE);
    }
    if (formationAreAllEntitiesDead(&pThis->m1D0_group2) == 1)
    {
        pThis->m288_allSingleDead = 1;
        battleEngine_FlagQuadrantBitForSafety(0);
        battleEngine_FlagQuadrantBitForSafety(4);
        battleEngine_FlagQuadrantBitForDanger(1);
    }
    if ((pThis->m288_allSingleDead == 1) && (pThis->m284_allSwarmDead == 1))
    {
        pThis->m28_state = 10;
        pEngine->m3CC->m8 = 0;
        pEngine->m3CC->m0 = 0;
        pEngine->m3CC->m2 = 0;
        pEngine->m3CC->m4 = 0;
    }
    BTL_A5_dualFormation_spreadSingleGroup(pThis);
    formationUpdatePosition(&pThis->m2C_posBlock, &pEngine->mC_battleCenter);
    formationUpdatePosition(&pThis->m1FC_posBlock2, &pEngine->mC_battleCenter);
    BTL_A5_dualFormation_updateTrail(pThis);

    if (pThis->m280_attackCameraActive == 0)
    {
        pThis->mA8_position.m0_X += pEngine->m1A0_battleAutoScrollDelta.m0_X;
        pThis->mA8_position.m4_Y += pEngine->m1A0_battleAutoScrollDelta.m4_Y;
        pThis->mA8_position.m8_Z += pEngine->m1A0_battleAutoScrollDelta.m8_Z;
        pThis->mC0_position2 = pThis->m2C_posBlock.m0_position;
        pThis->mC0_position2.m8_Z -= 0x12000;
    }
    else
    {
        pThis->mA8_position.m0_X += pEngine->m1A0_battleAutoScrollDelta.m0_X;
        pThis->mA8_position.m4_Y += pEngine->m1A0_battleAutoScrollDelta.m4_Y;
        pThis->mA8_position.m8_Z += pEngine->m1A0_battleAutoScrollDelta.m8_Z;
        pThis->mC0_position2.m0_X += pEngine->m1A0_battleAutoScrollDelta.m0_X;
        pThis->mC0_position2.m4_Y += pEngine->m1A0_battleAutoScrollDelta.m4_Y;
        pThis->mC0_position2.m8_Z += pEngine->m1A0_battleAutoScrollDelta.m8_Z;
    }

    switch (pThis->m28_state)
    {
    case 0:
        if (battleEngine_isPlayerTurnActive() != 0)
            return;
        if ((pEngine->m3CC->m8 == 1) && (pThis->m1D0_group2.m13_attackingMask == 0))
        {
            BTL_A5_dualFormation_chooseAttack(pThis);
        }
        break;
    case 1:
        if (!pEngine->m188_flags.m400000)
        {
            pThis->m28_state = 0;
            pEngine->m3CC->m8 = 0;
            pEngine->m3CC->m0 = 0;
        }
        break;
    case 2:
        if (pEngine->m188_flags.m2000)
        {
            battleEngine_displayAttackName(1, 0x1E, 0);
            battleGenericEnemyGroup_launchAttack(&pThis->mE0_entityGroup);
            pThis->m28_state = 3;
        }
        break;
    case 3:
        if (pThis->m24_counter1++ > 0xF)
        {
            pThis->m24_counter1 = 0;
            pEngine->m188_flags.m100_attackAnimationFinished = 1;
            pThis->m28_state = 1;
        }
        break;
    case 4:
        if (pEngine->m188_flags.m2000)
        {
            battleEngine_displayAttackName(2, 0x23, 0);
            battleGenericEnemyGroup_launchAttack(&pThis->mE0_entityGroup);
            pThis->m28_state = 5;
        }
        break;
    case 5:
        if (pThis->m24_counter1++ > 0x3C)
        {
            pThis->m24_counter1 = 0;
            pThis->mE0_entityGroup.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060b11c8 + ((((s32)pThis->m27C_variant & 0xFFFF) * 0x78) & 0xFF));
            pEngine->m188_flags.m100_attackAnimationFinished = 1;
            pThis->m28_state = 1;
        }
        break;
    case 6:
        if (pEngine->m188_flags.m2000)
        {
            battleEngine_displayAttackName(8, 0x23, 0);
            pThis->m28_state = 7;
        }
        break;
    case 7:
        if (pThis->m24_counter1++ > 0x2D)
        {
            pThis->m24_counter1 = 0;
            pThis->mC0_position2 = gBattleManager->m10_battleOverlay->m18_dragon->mF0;
            pThis->mA8_position = pThis->m2C_posBlock.m0_position;
            pThis->mA8_position.m0_X += 0xA000;
            pThis->mA8_position.m4_Y -= 0x1000;
            pThis->mA8_position.m8_Z -= 0x14000;
            pThis->m280_attackCameraActive = 1;
            formationEnableAttackCamera(pThis);
            battleGenericEnemyGroup_launchAttack(&pThis->m1D0_group2);
            pThis->m28_state = 8;
        }
        break;
    case 8:
        if (pThis->m24_counter1++ > 0x1B)
        {
            pThis->m24_counter1 = 0;
            pEngine->m188_flags.m100_attackAnimationFinished = 1;
            battleEngine_restoreCameraAfterEnemyAttack();
            pThis->m28_state = 9;
        }
        break;
    case 9:
        if (battleEngine_isPlayerTurnActive() == 0)
        {
            pThis->m28_state = 0;
            pEngine->m3CC->m8 = 0;
            pEngine->m3CC->m0 = 0;
            pThis->m280_attackCameraActive = 0;
            battleEngine_restoreCameraDefault();
        }
        break;
    case 10:
        if (pThis->m26_counter2++ > 0x4B)
        {
            pThis->m26_counter2 = 0;
            decreaseNPCRefCount(2);
            decreaseNPCRefCount(0xC);
            pThis->getTask()->markFinished();
        }
        break;
    default:
        pThis->m28_state = 10;
        break;
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A])
    {
        formationDrawDebug(pThis, g_BTL_A5->getSaturnPtr(0x060b119c));
        vdp2DebugPrintSetPosition(0xB, 5);
        vdp2PrintfSmallFont("%1d", (gBattleManager->m10_battleOverlay->m18_dragon->m1C0_statusModifiers & 1) != 0);
        formationPositionBlockDrawDebug(&pThis->m1FC_posBlock2, 0x10);
    }
}

// 0605f10c
static void BTL_A5_dualFormation_Init(sBTL_A5_DualFormation* pThis)
{
    // Always true in the original
    bool variant = (randomNumber() & 1) != 7;
    allocateNPC(pThis, 2);
    allocateNPC(pThis, 0xC);
    pThis->mE0_entityGroup.mC_formationNameIndex = 0xF;
    pThis->m1D0_group2.mC_formationNameIndex = 0x11;
    gBattleManager->m10_battleOverlay->m4_battleEngine->m3CC->m2 = 0x78;
    battleEngine_UpdateSub1Sub0(0);
    sSaturnPtr nameTableEntry = gCommonFile->getSaturnPtr(0x0020179c) + pThis->mE0_entityGroup.mC_formationNameIndex * 8;
    displayFormationName(0xD, readSaturnS8(nameTableEntry + 3), readSaturnS8(nameTableEntry + 2));
    pThis->m27C_variant = variant ? 1 : 0;
    pThis->m280_attackCameraActive = 0;
    pThis->mE0_entityGroup.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060b11c8 + ((((s32)pThis->m27C_variant & 0xFFFF) * 0x78) & 0xFF));
    pThis->m1CC_dataTable2 = g_BTL_A5->getSaturnPtr(0x060b13a8);
    for (int i = 16; i >= 0; i--)
    {
        pThis->mF4_trailPositions[i] = pThis->m2C_posBlock.m0_position;
    }
    pThis->mF0_flag = 0;

    pThis->mE0_entityGroup.m4_positionBlock = &pThis->m2C_posBlock;
    pThis->mE0_entityGroup.mE_numEntities = 10;
    pThis->mE0_entityGroup.mF_deadCount = 0;
    pThis->mE0_entityGroup.m0_entityArray = (p_workArea*)allocateHeapForTask(pThis, pThis->mE0_entityGroup.mE_numEntities * sizeof(p_workArea));
    for (int i = 0; i < pThis->mE0_entityGroup.mE_numEntities; i++)
    {
        pThis->mE0_entityGroup.m0_entityArray[i] = BTL_A5_createEnemy(pThis, &pThis->mE0_entityGroup, i, 0);
        if (pThis->mE0_entityGroup.m0_entityArray[i] == nullptr)
        {
            pThis->mE0_entityGroup.mF_deadCount++;
        }
        // The original clears 0x1E4 + i * 4 for all 10 swarm entities: entries 6-9 land in
        // m1FC_posBlock2, which is still zero here
        if (i < 6)
        {
            pThis->m1D0_group2.m14_isDead[i] = 0;
        }
    }
    pThis->m284_allSwarmDead = 0;

    pThis->m1FC_posBlock2.m0_position.m4_Y = -0x13000;
    pThis->m1FC_posBlock2.m60_currentInterp.m4_Y = -0x13000;
    pThis->m1FC_posBlock2.m30_target.m4_Y = -0x13000;
    pThis->m1D0_group2.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060b13b4 + (s8)(variant * 0x24));
    pThis->m1D0_group2.m13_attackingMask = 0;
    pThis->m1D0_group2.m4_positionBlock = &pThis->m1FC_posBlock2;
    pThis->m1D0_group2.mE_numEntities = 3;
    pThis->m1D0_group2.mF_deadCount = 0;
    pThis->m1D0_group2.m0_entityArray = (p_workArea*)allocateHeapForTask(pThis, pThis->m1D0_group2.mE_numEntities * sizeof(p_workArea));
    for (int i = 0; i < pThis->m1D0_group2.mE_numEntities; i++)
    {
        pThis->m1D0_group2.m0_entityArray[i] = BTL_A5_createEnemySingle(pThis, &pThis->m1D0_group2, i, 1);
        if (pThis->m1D0_group2.m0_entityArray[i] == nullptr)
        {
            pThis->m1D0_group2.mF_deadCount++;
        }
    }
    pThis->m288_allSingleDead = 0;
}

// 0605f31a
void BTL_A5_createFormation_dual(s_workAreaCopy* pParent, u32 arg0)
{
    static const sBTL_A5_DualFormation::TypedTaskDefinition def = {
        nullptr,
        &BTL_A5_dualFormation_Update,
        nullptr,
        nullptr,
    };

    sBTL_A5_DualFormation* pTask = createSubTaskWithCopy<sBTL_A5_DualFormation>(pParent, &def);
    if (pTask == nullptr)
        return;

    BTL_A5_dualFormation_Init(pTask);
    battleEngine_FlagQuadrantBitForSafety(5);
    pTask->m2C_posBlock.m78_interpRate = 0xA3D;
    pTask->m2C_posBlock.m0_position.m4_Y = 0x13000;
    pTask->m2C_posBlock.m60_currentInterp.m4_Y = 0x13000;
    pTask->m2C_posBlock.m30_target.m4_Y = 0x13000;
    pTask->m1FC_posBlock2.m78_interpRate = 0xA3D;
    pTask->m1FC_posBlock2.m0_position.m4_Y = 0;
    pTask->m1FC_posBlock2.m60_currentInterp.m4_Y = 0;
    pTask->m1FC_posBlock2.m30_target.m4_Y = 0;
    pTask->m28_state = 0;
}
