#include "PDS.h"
#include "battleEnemyModels.h"
#include "battleTargetable.h"
#include "kernel/graphicalObject.h"
#include "kernel/animation.h"
#include "kernel/fileBundle.h"
#include "mainMenuDebugTasks.h"
#include "battleFormationBase.h"
#include "battleEnemyLifeMeter.h"
#include "battleDamageDisplay.h"
#include "battleManager.h"
#include "battleOverlay.h"
#include "battleEngine.h"
#include "battleDragon.h"

void createExplosionAtPosition(sVec3_FP* param_1, sVec3_FP* param_2, int param_3, u8 param_4);
void setupConditionalLightColor(int param_1);
void clearLightColor();

// Reads a Saturn model table into host entries
s32 createBattleEnemyModels(s_workArea* pOwner, s_fileBundle* pBundle, u8& modelCount, std::vector<s_3dModel>& models, sSaturnPtr dataTable, u8 count)
{
    std::vector<sBattleEnemyModelEntry> entries(count);
    for (int i = 0; i < count; i++)
    {
        sSaturnPtr entry = dataTable + i * 8;
        entries[i].m0_modelOffset = readSaturnU16(entry);
        entries[i].m2_poseOffset = readSaturnU16(entry + 2);
        entries[i].m4_hotpoints = readSaturnEA(entry + 4);
    }
    return createBattleEnemyModels(pOwner, pBundle, modelCount, models, entries.data(), count);
}

// 060a33a2 (BTL_A5) / 0609c5b2 (BTL_A3) - shared across all battle overlays
s32 createBattleEnemyModels(s_workArea* pOwner, s_fileBundle* pBundle, u8& modelCount, std::vector<s_3dModel>& models, const sBattleEnemyModelEntry* pEntries, u8 count)
{
    modelCount = count;
    models.resize(count);

    for (int i = 0; i < count; i++)
    {
        u16 modelOffset = pEntries[i].m0_modelOffset;
        u16 poseOffset = pEntries[i].m2_poseOffset;
        sSaturnPtr hotspotDataEA = pEntries[i].m4_hotpoints;
        s_3dModel* pModel = &models[i];

        sModelHierarchy* pHierarchy = pBundle->getModelHierarchy(modelOffset);
        u32 numBones = pHierarchy->countNumberOfBones();

        sHotpointBundle* pHotSpotsData = nullptr;
        if (!hotspotDataEA.isNull())
        {
            pModel->m_hotpointBundles.reserve(numBones);
            for (u32 b = 0; b < numBones; b++)
                pModel->m_hotpointBundles.emplace_back(hotspotDataEA + b * 8);
            pHotSpotsData = pModel->m_hotpointBundles.data();
        }

        s32 result = init3DModelRawData(pOwner, pModel, 0, pBundle, modelOffset,
                                         nullptr, pBundle->getStaticPose(poseOffset, numBones),
                                         nullptr, pHotSpotsData);
        if (result == 0)
        {
            pOwner->getTask()->markFinished();
            return 0;
        }
        stepAnimation(pModel);
    }
    return 1;
}

// 060a2450 (BTL_A5)
void battleGenericEnemy_springPosition(sBattleGenericEnemyMotion* pMotion, sVec3_FP* pAnchor, s32 stiffness, s32 damping)
{
    u32 dx = (u32)((s32)pMotion->m30_targetPosition.m0_X - (s32)pMotion->m60_positionOffset.m0_X);
    u32 dy = (u32)((s32)pMotion->m30_targetPosition.m4_Y - (s32)pMotion->m60_positionOffset.m4_Y);
    u32 dz = (u32)((s32)pMotion->m30_targetPosition.m8_Z - (s32)pMotion->m60_positionOffset.m8_Z);
    if ((dx & 0x8000000) == 0)
    {
        dx = dx & 0xfffffff;
    }
    else
    {
        dx = dx | 0xf0000000;
    }
    pMotion->m24_acceleration.m0_X += MTH_Mul((s32)dx, stiffness);
    pMotion->m24_acceleration.m0_X -= MTH_Mul(pMotion->m18_velocity.m0_X, damping);
    if ((dy & 0x8000000) == 0)
    {
        dy = dy & 0xfffffff;
    }
    else
    {
        dy = dy | 0xf0000000;
    }
    pMotion->m24_acceleration.m4_Y += MTH_Mul((s32)dy, stiffness);
    pMotion->m24_acceleration.m4_Y -= MTH_Mul(pMotion->m18_velocity.m4_Y, damping);
    if ((dz & 0x8000000) == 0)
    {
        dz = dz & 0xfffffff;
    }
    else
    {
        dz = dz | 0xf0000000;
    }
    pMotion->m24_acceleration.m8_Z += MTH_Mul((s32)dz, stiffness);
    pMotion->m24_acceleration.m8_Z -= MTH_Mul(pMotion->m18_velocity.m8_Z, damping);
    pMotion->m18_velocity.m0_X = pMotion->m24_acceleration.m0_X + pMotion->m18_velocity.m0_X;
    pMotion->m18_velocity.m4_Y = pMotion->m24_acceleration.m4_Y + pMotion->m18_velocity.m4_Y;
    pMotion->m18_velocity.m8_Z = pMotion->m24_acceleration.m8_Z + pMotion->m18_velocity.m8_Z;
    pMotion->m60_positionOffset.m0_X = pMotion->m18_velocity.m0_X + pMotion->m60_positionOffset.m0_X;
    pMotion->m60_positionOffset.m4_Y = pMotion->m18_velocity.m4_Y + pMotion->m60_positionOffset.m4_Y;
    pMotion->m60_positionOffset.m8_Z = pMotion->m18_velocity.m8_Z + pMotion->m60_positionOffset.m8_Z;
    pMotion->m0_position.m0_X = pAnchor->m0_X + pMotion->m60_positionOffset.m0_X;
    pMotion->m0_position.m4_Y = pAnchor->m4_Y + pMotion->m60_positionOffset.m4_Y;
    pMotion->m0_position.m8_Z = pAnchor->m8_Z + pMotion->m60_positionOffset.m8_Z;
    pMotion->m24_acceleration.zeroize();
}

// 060a262a (BTL_A5)
void battleGenericEnemy_springRotation(sBattleGenericEnemyMotion* pMotion, sVec3_FP* pAnchor, s32 stiffness, s32 damping)
{
    u32 dx = (u32)((s32)pMotion->m54_targetRotation.m0_X - (s32)pMotion->m6C_rotationOffset.m0_X);
    u32 dy = (u32)((s32)pMotion->m54_targetRotation.m4_Y - (s32)pMotion->m6C_rotationOffset.m4_Y);
    u32 dz = (u32)((s32)pMotion->m54_targetRotation.m8_Z - (s32)pMotion->m6C_rotationOffset.m8_Z);
    if ((dx & 0x8000000) == 0)
    {
        dx = dx & 0xfffffff;
    }
    else
    {
        dx = dx | 0xf0000000;
    }
    pMotion->m48_rotationAcceleration.m0_X += MTH_Mul((s32)dx, stiffness);
    pMotion->m48_rotationAcceleration.m0_X -= MTH_Mul(pMotion->m3C_rotationVelocity.m0_X, damping);
    if ((dy & 0x8000000) == 0)
    {
        dy = dy & 0xfffffff;
    }
    else
    {
        dy = dy | 0xf0000000;
    }
    pMotion->m48_rotationAcceleration.m4_Y += MTH_Mul((s32)dy, stiffness);
    pMotion->m48_rotationAcceleration.m4_Y -= MTH_Mul(pMotion->m3C_rotationVelocity.m4_Y, damping);
    if ((dz & 0x8000000) == 0)
    {
        dz = dz & 0xfffffff;
    }
    else
    {
        dz = dz | 0xf0000000;
    }
    pMotion->m48_rotationAcceleration.m8_Z += MTH_Mul((s32)dz, stiffness);
    pMotion->m48_rotationAcceleration.m8_Z -= MTH_Mul(pMotion->m3C_rotationVelocity.m8_Z, damping);
    pMotion->m3C_rotationVelocity.m0_X = pMotion->m48_rotationAcceleration.m0_X + pMotion->m3C_rotationVelocity.m0_X;
    pMotion->m3C_rotationVelocity.m4_Y = pMotion->m48_rotationAcceleration.m4_Y + pMotion->m3C_rotationVelocity.m4_Y;
    pMotion->m3C_rotationVelocity.m8_Z = pMotion->m48_rotationAcceleration.m8_Z + pMotion->m3C_rotationVelocity.m8_Z;
    pMotion->m6C_rotationOffset.m0_X = (s32)(pMotion->m3C_rotationVelocity.m0_X + pMotion->m6C_rotationOffset.m0_X) & 0xfffffff;
    pMotion->m6C_rotationOffset.m4_Y = (s32)(pMotion->m3C_rotationVelocity.m4_Y + pMotion->m6C_rotationOffset.m4_Y) & 0xfffffff;
    pMotion->m6C_rotationOffset.m8_Z = (s32)(pMotion->m3C_rotationVelocity.m8_Z + pMotion->m6C_rotationOffset.m8_Z) & 0xfffffff;
    pMotion->mC_rotation.m0_X = pAnchor->m0_X + pMotion->m6C_rotationOffset.m0_X;
    pMotion->mC_rotation.m4_Y = pAnchor->m4_Y + pMotion->m6C_rotationOffset.m4_Y;
    pMotion->mC_rotation.m8_Z = pAnchor->m8_Z + pMotion->m6C_rotationOffset.m8_Z;
    pMotion->m48_rotationAcceleration.zeroize();
}

// 060a28a4 (BTL_A5)
s32 battleGenericEnemyGroup_isAnyAttacking(sEntityGroup* pGroup)
{
    s32 result = 0;
    for (int i = 0; i < pGroup->mE_numEntities; i++)
    {
        p_workArea pEntity = pGroup->m0_entityArray[i];
        if (pEntity == nullptr || pEntity->getTask()->isFinished())
        {
            pGroup->m0_entityArray[i] = nullptr;
        }
        else if (static_cast<sBattleGenericEnemy*>(pEntity)->m14_flags & 0x4000000)
        {
            result = 1;
        }
    }
    return result;
}

// 060a28fe (BTL_A5)
s32 battleGenericEnemyGroup_startAttack(sEntityGroup* pGroup, s8 count)
{
    s32 result = 0;
    s32 numStarted = 0;
    for (int i = 0; i < pGroup->mE_numEntities; i++)
    {
        p_workArea pEntity = pGroup->m0_entityArray[i];
        if (pEntity == nullptr || pEntity->getTask()->isFinished())
        {
            pGroup->m0_entityArray[i] = nullptr;
        }
        else
        {
            sBattleGenericEnemy* pEnemy = static_cast<sBattleGenericEnemy*>(pEntity);
            pEnemy->m14_flags &= ~0x8000000;
            if (numStarted++ < count)
            {
                pEnemy->m14_flags |= 0x4000000;
                result = 1;
            }
        }
    }
    return result;
}

// 060a29e8 (BTL_A5)
s32 battleGenericEnemyGroup_startAttack2(sEntityGroup* pGroup, s8 count)
{
    s32 result = 0;
    s32 numStarted = 0;
    for (int i = 0; i < pGroup->mE_numEntities; i++)
    {
        p_workArea pEntity = pGroup->m0_entityArray[i];
        if (pEntity == nullptr || pEntity->getTask()->isFinished())
        {
            pGroup->m0_entityArray[i] = nullptr;
        }
        else if (numStarted++ < count)
        {
            sBattleGenericEnemy* pEnemy = static_cast<sBattleGenericEnemy*>(pEntity);
            pEnemy->m14_flags |= 0x8000000;
            pEnemy->m14_flags |= 0x4000000;
            result = 1;
        }
    }
    return result;
}

// 060a2ab0 (BTL_A5)
s32 battleGenericEnemyGroup_launchAttack(sEntityGroup* pGroup)
{
    s32 result = 0;
    for (int i = 0; i < pGroup->mE_numEntities; i++)
    {
        p_workArea pEntity = pGroup->m0_entityArray[i];
        if (pEntity == nullptr || pEntity->getTask()->isFinished())
        {
            pGroup->m0_entityArray[i] = nullptr;
        }
        else
        {
            sBattleGenericEnemy* pEnemy = static_cast<sBattleGenericEnemy*>(pEntity);
            if (pEnemy->m14_flags & 0x4000000)
            {
                pEnemy->m14_flags &= ~0x4000000;
                pEnemy->m14_flags |= 0x2000000;
                result = 1;
            }
        }
    }
    return result;
}

// 060a2a62 (BTL_A5)
s32 battleGenericEnemyGroup_startEntityAttack2(sEntityGroup* pGroup, s8 entityIndex)
{
    p_workArea pEntity = pGroup->m0_entityArray[entityIndex];
    if (pEntity == nullptr || pEntity->getTask()->isFinished())
    {
        pGroup->m0_entityArray[entityIndex] = nullptr;
        return 0;
    }
    sBattleGenericEnemy* pEnemy = static_cast<sBattleGenericEnemy*>(pEntity);
    pEnemy->m14_flags |= 0x8000000;
    pEnemy->m14_flags |= 0x4000000;
    return 1;
}

// 060a3a4c (BTL_A5)
static void battleGenericEnemy_onHit0(sBattleGenericEnemy* pThis, sBattleTargetable* pTargetable)
{
}

// 060a3a50 (BTL_A5)
static void battleGenericEnemy_onHit1(sBattleGenericEnemy* pThis, sBattleTargetable* pTargetable)
{
    createExplosionAtPosition(pTargetable->mC, &gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta, 0x20000, 1);
}

// 060a3a74 (BTL_A5)
static void battleGenericEnemy_onHit2(sBattleGenericEnemy* pThis, sBattleTargetable* pTargetable)
{
    createExplosionAtPosition(pTargetable->mC, &gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta, 0x20000, 0);
}

// 060a3a98 (BTL_A5)
static void battleGenericEnemy_onHit3(sBattleGenericEnemy* pThis, sBattleTargetable* pTargetable)
{
    createExplosionAtPosition(pTargetable->mC, &gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta, 0x20000, 0);
}

// 060a344e (BTL_A5)
static void initBattleEnemyTargetableData(sBattleGenericEnemy* pThis)
{
    pThis->mB4_minHealth = 0;
    pThis->mB8_hitCallbacks[0] = &battleGenericEnemy_onHit0;
    pThis->mB8_hitCallbacks[1] = &battleGenericEnemy_onHit1;
    pThis->mB8_hitCallbacks[2] = &battleGenericEnemy_onHit2;
    pThis->mB8_hitCallbacks[3] = &battleGenericEnemy_onHit3;
    pThis->m144_quadrantLightColors[0] = 10;
    pThis->m144_quadrantLightColors[1] = 10;
    pThis->m144_quadrantLightColors[2] = 10;
    pThis->m144_quadrantLightColors[3] = 10;
    pThis->m150_numLightOverrides = 0;
    pThis->m154_lightOverrides = sSaturnPtr::getNull();
}

// 060a35bc (BTL_A5)
static void initModelTargetables(sBattleGenericEnemy* pThis, s_3dModel* pModel)
{
    pModel->m50_targetBoneCount = pModel->m12_numBones;
    pModel->m52_targetableCount = 0;
    for (int i = 0; i < (s16)pModel->m50_targetBoneCount; i++)
    {
        pModel->m52_targetableCount += (s16)(*pModel->m40)[i].m4_count;
    }
    pModel->m54_targetables = (sBattleTargetable*)allocateHeapForTask(pThis, (s16)pModel->m52_targetableCount * sizeof(sBattleTargetable));
    pModel->m58_targetablePositions = (sVec3_FP*)allocateHeapForTask(pThis, (s16)pModel->m52_targetableCount * sizeof(sVec3_FP));

    int idx = 0;
    for (int i = 0; i < (s16)pModel->m50_targetBoneCount; i++)
    {
        if (pModel->m44_hotpointData[i].size() != 0)
        {
            for (int j = 0; j < (s32)(*pModel->m40)[i].m4_count; j++)
            {
                s_hotpoinEntry& entry = (*pModel->m40)[i].m0[j];
                initTargetable(&pModel->m54_targetables[idx], pThis, &pModel->m58_targetablePositions[idx], entry.m10, entry.m0, pThis->m1C_entityIndex, 0, 10);
                idx++;
            }
        }
    }
}

// 060a3488 (BTL_A5)
void initBattleEnemyTargetables(sBattleGenericEnemy* pThis)
{
    initBattleEnemyTargetableData(pThis);

    for (int i = 0; i < (s8)pThis->m29_modelCount; i++)
    {
        s_3dModel* pModel = &pThis->m2C_models[i];
        if (pModel->m40 == nullptr)
        {
            pModel->m52_targetableCount = 0;
            pModel->m50_targetBoneCount = pModel->m12_numBones;
            pModel->m54_targetables = nullptr;
            pModel->m58_targetablePositions = nullptr;
        }
        else
        {
            initModelTargetables(pThis, pModel);
        }
    }
}

// 060a3868 (BTL_A5)
static void battleGenericEnemy_copyTargetablePositions(s_3dModel* pModel)
{
    int idx = 0;
    for (int i = 0; i < (s16)pModel->m50_targetBoneCount; i++)
    {
        if (pModel->m44_hotpointData[i].size() != 0)
        {
            for (int j = 0; j < (s32)(*pModel->m40)[i].m4_count; j++)
            {
                pModel->m58_targetablePositions[idx] = pModel->m44_hotpointData[i][j];
                idx++;
            }
        }
    }
}

// 060a38f4 (BTL_A5)
static void battleGenericEnemy_applyQuadrantLightColor(sBattleGenericEnemy* pThis, s_3dModel* pModel)
{
    for (int i = 0; i < (s16)pModel->m52_targetableCount; i++)
    {
        pModel->m54_targetables[i].m60 = (s8)pThis->m144_quadrantLightColors[gBattleManager->m10_battleOverlay->m4_battleEngine->m22C_dragonCurrentQuadrant];
    }
}

// 060a3954 (BTL_A5)
static void battleGenericEnemy_dispatchHit(sBattleGenericEnemy* pThis, sBattleTargetable* pTargetable)
{
    pThis->m14_flags |= 0x800000;
    pThis->m14C_lightColor = (u8)pTargetable->m60;
    s8 impact = pTargetable->m5E_impactForce;
    if ((impact >= 0) && (impact <= 3) && pThis->mB8_hitCallbacks[impact])
    {
        pThis->mB8_hitCallbacks[impact](pThis, pTargetable);
    }
}

// 060a39ce (BTL_A5)
static void battleGenericEnemy_displayPendingDamage(sBattleGenericEnemy* pThis)
{
    if (pThis->mB2_health < 1)
    {
        createDamageDisplayTask(pThis, pThis->mB6_pendingDamage, &pThis->m30_motion.m0_position, 1);
        pThis->mB6_pendingDamage = 0;
    }
    else if (gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m1000 && (pThis->mB6_pendingDamage > 0))
    {
        createDamageDisplayTask(pThis, pThis->mB6_pendingDamage, &pThis->m30_motion.m0_position, 1);
        pThis->mB6_pendingDamage = 0;
    }
}

// 060a36d6 (BTL_A5)
s32 battleGenericEnemy_updateDamage(sBattleGenericEnemy* pThis)
{
    s32 damaged = 0;
    if (pThis->m14_flags & 0x10000000)
    {
        return 0;
    }

    for (int i = 0; i < (s8)pThis->m29_modelCount; i++)
    {
        s_3dModel* pModel = &pThis->m2C_models[i];
        if (pModel->m52_targetableCount != 0)
        {
            battleGenericEnemy_copyTargetablePositions(pModel);
            battleGenericEnemy_applyQuadrantLightColor(pThis, pModel);
            if (pThis->m150_numLightOverrides != 0)
            {
                for (int j = 0; j < (s8)pThis->m150_numLightOverrides; j++)
                {
                    sSaturnPtr entry = pThis->m154_lightOverrides + j * 10;
                    if (readSaturnS8(entry) == i)
                    {
                        pModel->m54_targetables[readSaturnS8(entry + 1)].m60 = readSaturnS8(entry + gBattleManager->m10_battleOverlay->m4_battleEngine->m22C_dragonCurrentQuadrant * 2 + 3);
                    }
                }
            }
            if ((pThis->m14_flags & 0x80000000) == 0)
            {
                for (int j = 0; j < (s16)pModel->m52_targetableCount; j++)
                {
                    sBattleTargetable* pTargetable = &pModel->m54_targetables[j];
                    if (pTargetable->m50_flags & 0x80000)
                    {
                        pTargetable->m50_flags &= ~0x80000;
                        pTargetable->m50_flags &= ~0x20000;
                        damaged = 1;
                        battleGenericEnemy_dispatchHit(pThis, pTargetable);
                        pThis->mB2_health -= pTargetable->m58;
                        if (pThis->mB2_health >= 0)
                        {
                            createHitSparkEffect(pThis, *pTargetable, 0);
                        }
                        if ((pThis->mB4_minHealth != 0) && (pThis->mB2_health <= pThis->mB4_minHealth))
                        {
                            pThis->mB2_health = pThis->mB4_minHealth;
                        }
                        pThis->mAC_lifeMeter->m31 |= 2;
                        pThis->mB6_pendingDamage += pTargetable->m58;
                    }
                }
            }
        }
    }
    battleGenericEnemy_displayPendingDamage(pThis);
    return damaged;
}

// 060a3abc (BTL_A5)
void battleGenericEnemy_cleanup(sBattleGenericEnemy* pThis, void (*callback)(sBattleGenericEnemy*))
{
    pThis->m14_flags |= 0x80000000;
    pThis->m14_flags &= ~0x40000000;
    if (callback)
    {
        callback(pThis);
    }
    if ((pThis->m14_flags & 0x10000000) == 0)
    {
        pThis->m14_flags |= 0x10000000;
        for (int i = 0; i < (s8)pThis->m29_modelCount; i++)
        {
            s_3dModel* pModel = &pThis->m2C_models[i];
            for (int j = 0; j < (s16)pModel->m52_targetableCount; j++)
            {
                deleteTargetable(&pModel->m54_targetables[j]);
            }
        }
    }
}

// 060a3b74 (BTL_A5)
void battleGenericEnemy_startHitReaction(sBattleGenericEnemy* pThis, void (*callback)(sBattleGenericEnemy*))
{
    if ((pThis->m14_flags & 0x40000000) == 0)
    {
        pThis->m14_flags |= 0x40000000;
        if (callback)
        {
            callback(pThis);
        }
    }
}

// 060a3bc0 (BTL_A5)
void battleGenericEnemy_draw(sBattleGenericEnemy* pThis)
{
    if (pThis->m14_flags & 0x800000)
    {
        setupConditionalLightColor(pThis->m14C_lightColor);
    }

    for (int i = 0; i < (s8)pThis->m29_modelCount; i++)
    {
        pushCurrentMatrix();
        translateCurrentMatrix(&pThis->m30_motion.m0_position);
        rotateCurrentMatrixYXZ(&pThis->m30_motion.mC_rotation);
        s_3dModel* pModel = &pThis->m2C_models[i];
        pModel->m18_drawFunction(pModel);
        popMatrix();
    }

    if (pThis->m14_flags & 0x800000)
    {
        pThis->m14_flags &= ~0x800000;
        clearLightColor();
    }
}

// 060a2580 (BTL_A5)
void battleGenericEnemy_followRotation(sBattleGenericEnemyMotion* pMotion, sVec3_FP* pAnchor)
{
    // the interp rate follows the motion block, as in sFormationPositionBlock
    fixedPoint interpRate = reinterpret_cast<sFormationPositionBlock*>(pMotion)->m78_interpRate;
    pMotion->m3C_rotationVelocity = pMotion->m54_targetRotation - pMotion->m6C_rotationOffset;
    pMotion->m3C_rotationVelocity.m0_X = MTH_Mul(interpRate, pMotion->m3C_rotationVelocity.m0_X);
    pMotion->m3C_rotationVelocity.m4_Y = MTH_Mul(interpRate, pMotion->m3C_rotationVelocity.m4_Y);
    pMotion->m3C_rotationVelocity.m8_Z = MTH_Mul(interpRate, pMotion->m3C_rotationVelocity.m8_Z);
    pMotion->m6C_rotationOffset += pMotion->m3C_rotationVelocity;
    pMotion->mC_rotation = *pAnchor + pMotion->m6C_rotationOffset;
}

// 060a3b96 (BTL_A5)
void battleGenericEnemy_endHitReaction(sBattleGenericEnemy* pThis)
{
    if (pThis->m140_hitReactionState != 0)
    {
        if (pThis->m140_hitReactionState == 1)
        {
            pThis->m14_flags &= ~0x20000000;
            pThis->m14_flags &= ~0x40000000;
        }
        pThis->m140_hitReactionState = 0;
    }
}

// 060a3c8c (BTL_A5)
void battleGenericEnemy_faceFromDragon(sVec3_FP* pPosition, sVec3_FP* pRotation)
{
    sVec3_FP delta = *pPosition - gBattleManager->m10_battleOverlay->m18_dragon->m8_position;
    sVec2_FP angles;
    computeLookAt(delta, angles);
    pRotation->m0_X = angles[0];
    pRotation->m4_Y = angles[1];
    pRotation->m8_Z = 0;
}

// 060a3d02 (BTL_A5)
sVec3_FP* battleGenericEnemy_getHotpoint(s_3dModel* pModel, s32 boneIndex, s32 hotpointIndex, sVec3_FP* pOut)
{
    if (pModel->m44_hotpointData[boneIndex].size() != 0)
    {
        transformAndAddVec(pModel->m44_hotpointData[boneIndex][hotpointIndex], *pOut, cameraProperties2.m28[0]);
        return pOut;
    }
    return nullptr;
}

// 060a411c (BTL_A5)
void battleGenericEnemy_drawDebug(sBattleGenericEnemy* pThis, sSaturnPtr stateNames, s32 row)
{
    Unimplemented();
}

// 060a3c88 (BTL_A5)
void battleGenericEnemy_delete(sBattleGenericEnemy* pThis)
{
    battleGenericEnemy_cleanup(pThis, nullptr);
}
