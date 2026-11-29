#include "PDS.h"
#include "berserkEffects.h"
#include "berserkShared.h"
#include "battleManager.h"
#include "battleOverlay.h"
#include "battleEngine.h"
#include "battleDragon.h"
#include "battleGrid.h"
#include "battleOverlay_C.h"
#include "battleTargetable.h"
#include "battleGenericData.h"
#include "battleResultScreen.h"
#include "battleDebug.h"
#include "gunShotRootTask.h"
#include "itemVisualEffect.h"
#include "audio/systemSounds.h"
#include "kernel/animation.h"
#include "kernel/fileBundle.h"
#include "kernel/vdp1Allocator.h"
#include "trigo.h"
#include "BTL_A3/BTL_A3_UrchinFormation.h"

struct sItemSphereEntry
{
    u32 m0_flags;
    s16 m4_startFrame;
    u8 m6_status;
    sVec3_FP m8_position;
    // size 0x18
};

struct sItemSphereTask : public s_workAreaTemplateWithCopy<sItemSphereTask>
{
    sItemSphereEntry* m8_spheres;
    sVec3_FP mC_lightPosition;
    sVec3_FP m18_effectPosition;
    s32 m24_lightRadius;
    fixedPoint m28_scale;
    u16 m2C_modelIndex;
    u16 m2E_animationOffset;
    u16 m30_poseOffset;
    u8 m32_kind;
    s16 m34_state;
    s16 m36;
    s16 m3A_timer;
    s32 m3C_isLowAltitude;
    u8 m40_type;
    u8 m41_numSpheres;
    s_fileBundle* m_fileBundle;
    // size 0x44
};

struct sItemSphereModelTask : public s_workAreaTemplateWithCopy<sItemSphereModelTask>
{
    sItemSphereTask* m8_parent;
    s_3dModel m10_model;
    u16 m60_state;
    u16 m62_numFrames;
    u16 m64_frame;
    s32 m68_index;
    u8 m6C_previousStatus;
    // size 0x7C
};

// BTL_A3::06080b14
static s32 itemSphereTask_isSpecialOverlay()
{
    sSaturnPtr pTable = g_BTL_GenericData->getSaturnPtr(0x060acd84);
    do
    {
        if ((s32)gBattleManager->m2_currentBattleOverlayId == readSaturnS32(pTable))
        {
            return 1;
        }
        pTable = pTable + 4;
    } while (pTable.m_offset < 0x060acd8c);
    return 0;
}

// BTL_A3::0608095c
static void itemSphereTask_damageEnemy(sBattleTargetable* pTargetable, s16 damage)
{
    if ((pTargetable != nullptr) && ((pTargetable->m50_flags & 0x140003) == 0))
    {
        s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
        sVec3_FP direction = *getBattleTargetablePosition(*pTargetable) - pDragon->m8_position;
        if (gBattleManager->m10_battleOverlay->m4_battleEngine->m38C_battleMode != (eBattleModes)1)
        {
            damage = phantomSlasher_getBaseDamage(damage);
        }
        if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1D] != 0)
        {
            damage = phantomSlasher_getBaseDamage(9000);
        }
        damage = computeResistanceDamage(pTargetable, damage, 2);
        applyDamageToEnnemy(pTargetable, damage, getBattleTargetablePosition(*pTargetable), 3, direction, fixedPoint(0x2000));
    }
}

// BTL_A3::06080a70
static void itemSphereTask_damageDragon(s16 damage)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    sVec3_FP direction = pDragon->m8_position - gBattleManager->m10_battleOverlay->m4_battleEngine->mC_battleCenter;
    applyDamageToDragon(pDragon->m8C, damage, pDragon->m8_position, 2, direction, 0x1000);
}

// BTL_A3::0608064c
static void itemSphereModel_draw(sItemSphereModelTask* pThis)
{
    s_battleGrid* pGrid = gBattleManager->m10_battleOverlay->m8_gridTask;
    sItemSphereEntry& entry = pThis->m8_parent->m8_spheres[pThis->m68_index];

    sVec3_FP lightDir = {};
    if (entry.m0_flags & 1)
    {
        pushProjectionStack();
        battleEngine_UpdateSub7Sub1Sub0(&pGrid->m280_lightAngle1, lightDir);
        setupLight(lightDir.m0_X, lightDir.m4_Y, lightDir.m8_Z, 0);
        generateLightFalloffMap(0x101010, 0, 0);
    }

    pushCurrentMatrix();
    translateCurrentMatrix(&entry.m8_position);
    pushCurrentMatrix();
    scaleCurrentMatrixRow0(pThis->m8_parent->m28_scale);
    scaleCurrentMatrixRow1(pThis->m8_parent->m28_scale);
    scaleCurrentMatrixRow2(pThis->m8_parent->m28_scale);
    pThis->m10_model.m18_drawFunction(&pThis->m10_model);
    popMatrix();
    popMatrix();

    if (pThis->m8_parent->m8_spheres[pThis->m68_index].m0_flags & 1)
    {
        u32 lightColorRGB =
            (u32)fpToColorByte(pGrid->m1CC_lightColor.m8_Z) << 16 |
            (u32)fpToColorByte(pGrid->m1CC_lightColor.m4_Y) << 8 |
            (u32)fpToColorByte(pGrid->m1CC_lightColor.m0_X);
        setupLight(lightDir.m0_X, lightDir.m4_Y, lightDir.m8_Z, lightColorRGB);

        u32 falloff0RGB =
            (u32)fpToColorByte(pGrid->m1E4_lightFalloff0.m8_Z) << 16 |
            (u32)fpToColorByte(pGrid->m1E4_lightFalloff0.m4_Y) << 8 |
            (u32)fpToColorByte(pGrid->m1E4_lightFalloff0.m0_X);
        u32 falloff1RGB =
            (u32)fpToColorByte(pGrid->m1FC_lightFalloff1.m8_Z) << 16 |
            (u32)fpToColorByte(pGrid->m1FC_lightFalloff1.m4_Y) << 8 |
            (u32)fpToColorByte(pGrid->m1FC_lightFalloff1.m0_X);
        u32 falloff2RGB =
            (u32)fpToColorByte(pGrid->m208_lightFalloff2.m8_Z) << 16 |
            (u32)fpToColorByte(pGrid->m208_lightFalloff2.m4_Y) << 8 |
            (u32)fpToColorByte(pGrid->m208_lightFalloff2.m0_X);
        generateLightFalloffMap(falloff0RGB, falloff1RGB, falloff2RGB);
        dragonFieldTaskDrawSub3Sub1();
    }
}

// BTL_A3::06080866
static void itemSphereModel_animate(sItemSphereModelTask* pThis)
{
    if (pThis->m60_state == 0)
    {
        pThis->m0_fileBundle = pThis->m8_parent->m_fileBundle;
        s_fileBundle* pBundle = pThis->m0_fileBundle;
        sItemSphereTask* pParent = pThis->m8_parent;
        if (!init3DModelRawData(pThis, &pThis->m10_model, 0, pBundle, pParent->m2C_modelIndex,
            pBundle->getAnimation(pParent->m2E_animationOffset),
            pBundle->getStaticPose(pParent->m30_poseOffset, pBundle->getModelHierarchy(pParent->m2C_modelIndex)->countNumberOfBones()),
            nullptr, nullptr))
        {
            pThis->getTask()->markFinished();
            return;
        }
        pThis->m_DrawMethod = &itemSphereModel_draw;
        if (pThis->m10_model.m30_pCurrentAnimation == nullptr)
        {
            pThis->m62_numFrames = 0;
        }
        else
        {
            pThis->m62_numFrames = pThis->m10_model.m30_pCurrentAnimation->m4_numFrames;
        }
        pThis->m60_state++;
    }
    else if (pThis->m60_state != 1)
    {
        return;
    }

    pThis->m64_frame++;
    if (pThis->m62_numFrames <= pThis->m64_frame)
    {
        pThis->getTask()->markFinished();
        return;
    }
    stepAnimation(&pThis->m10_model);
}

// BTL_A3::060805ce
static void itemSphereModel_update(sItemSphereModelTask* pThis)
{
    u8 status = pThis->m8_parent->m8_spheres[pThis->m68_index].m6_status;
    if (status == 1)
    {
        if (pThis->m6C_previousStatus != 1)
        {
            pThis->m60_state = 0;
        }
        itemSphereModel_animate(pThis);
    }
    pThis->m6C_previousStatus = pThis->m8_parent->m8_spheres[pThis->m68_index].m6_status;
}

// BTL_A3::0608084a
static void itemSphereModel_delete(sItemSphereModelTask* pThis)
{
    pThis->m8_parent->m8_spheres[pThis->m68_index].m0_flags |= 2;
}

// BTL_A3::060805a4
static sItemSphereModelTask* itemSphereTask_createSphere(sItemSphereTask* pThis, s32 index)
{
    static const sItemSphereModelTask::TypedTaskDefinition definition = {
        nullptr,
        &itemSphereModel_update,
        nullptr,
        &itemSphereModel_delete,
    };

    sItemSphereModelTask* pNewTask = createSubTaskWithCopy<sItemSphereModelTask>(pThis, &definition);
    if (pNewTask != nullptr)
    {
        pNewTask->m8_parent = pThis;
        pNewTask->m68_index = index;
    }
    return pNewTask;
}

// BTL_A3::06080558
static void itemSphereTask_draw(sItemSphereTask* pThis)
{
    sVec3_FP transformed;
    transformAndAddVecByCurrentMatrix(&pThis->mC_lightPosition, &transformed);
    setupPointLight(transformed.m0_X, transformed.m4_Y, transformed.m8_Z, pThis->m24_lightRadius);
}

// BTL_A3::0607fe8c
static void itemSphereTask_update(sItemSphereTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    s_battleGrid* pGrid = gBattleManager->m10_battleOverlay->m8_gridTask;

    for (int i = 0; i < pThis->m41_numSpheres; i++)
    {
        pThis->m8_spheres[i].m8_position += pEngine->m1A0_battleAutoScrollDelta;
    }
    pThis->mC_lightPosition += pEngine->m1A0_battleAutoScrollDelta;
    pThis->m18_effectPosition += pEngine->m1A0_battleAutoScrollDelta;

    switch (pThis->m34_state)
    {
    case 0:
    {
        if (fileInfoStruct.m2C_allocatedHead != nullptr)
        {
            return;
        }
        pThis->m_fileBundle = new s_fileBundle(pEngine->mA9C_berzerkCustomModel);
        pThis->m_fileBundle->setPatchFilePointers(pEngine->mAA0_berzerkCustomTexture->m4_vdp1Memory);
        pThis->m0_fileBundle = pThis->m_fileBundle;
        pThis->m34_state++;
        pThis->m36 = 0;
        pThis->m3A_timer = 0;
        urchinFormation_createFadeTask(pThis, 0xC210, 0xFBDE, 0x37, 0xFBDE, 0xC210, pThis->m41_numSpheres * 0x14 + 0x6E);
        pThis->m_DrawMethod = &itemSphereTask_draw;

        u16 effectIndex = 0;
        sSaturnPtr effectTable = g_BTL_GenericData->getSaturnPtr(0x060acd0c) + (s8)(pThis->m3C_isLowAltitude * 6) + (s8)((pThis->m32_kind != 0) * 0xC);
        if (itemSphereTask_isSpecialOverlay() == 0)
        {
            s8 battleType = getBattleTypeId();
            if ((battleType == 3) || (battleType == 6) || (battleType == 7) || (battleType == 8))
            {
                if (pThis->m3C_isLowAltitude == 0)
                {
                    if (pThis->m32_kind == 0)
                    {
                        effectIndex = 0x58;
                    }
                    else if (MTH_Mul(randomNumber() >> 16, 2) == 0)
                    {
                        effectIndex = 0x58;
                    }
                    else
                    {
                        effectIndex = 0x54;
                    }
                }
                else
                {
                    effectIndex = readSaturnU16(effectTable + MTH_Mul(randomNumber() >> 16, 3) * 2);
                }
            }
            else
            {
                effectIndex = readSaturnU16(effectTable + MTH_Mul(randomNumber() >> 16, 3) * 2);
            }
        }
        else if (pThis->m32_kind == 0)
        {
            if (pThis->m3C_isLowAltitude == 0)
            {
                effectIndex = 0x54;
            }
            else if (pThis->m3C_isLowAltitude == 1)
            {
                effectIndex = 0x78;
            }
        }
        else
        {
            if (pThis->m3C_isLowAltitude == 0)
            {
                effectIndex = 0x54;
            }
            else if (pThis->m3C_isLowAltitude == 1)
            {
                effectIndex = 0x6C;
            }
        }

        createItemVisualEffect(pThis, (u8)effectIndex, &pThis->m18_effectPosition, &pThis->mC_lightPosition, 1, 1);
        battleGrid_setCameraFov(0x471c71c);
        [[fallthrough]];
    }
    case 1:
    {
        u32 numStarted = 0;
        for (int i = 0; i < pThis->m41_numSpheres; i++)
        {
            if (pThis->m3A_timer == pThis->m8_spheres[i].m4_startFrame)
            {
                pThis->m8_spheres[i].m6_status = 1;
                pThis->m8_spheres[i].m0_flags |= 4;
                playSystemSoundEffect(0x13);
            }
            if (pThis->m8_spheres[i].m0_flags & 4)
            {
                numStarted++;
            }
        }
        pThis->m3A_timer++;
        if (numStarted == pThis->m41_numSpheres)
        {
            pThis->m34_state++;
            pThis->m3A_timer = 0;
        }
        break;
    }
    case 2:
    {
        u16 timer = pThis->m3A_timer;
        pThis->m3A_timer = timer + 1;
        if ((s32)timer == readSaturnS16(g_BTL_GenericData->getSaturnPtr(0x060acd3c) + pThis->m32_kind * 2))
        {
            s16 damage = readSaturnS16(g_BTL_GenericData->getSaturnPtr(0x060acd34) + pThis->m32_kind * 2);
            if (pThis->m32_kind == 3)
            {
                itemSphereTask_damageDragon(damage);
            }
            else
            {
                sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
                for (int i = 0; i < pTargetSystem->m20A_numSelectableEnemies; i++)
                {
                    itemSphereTask_damageEnemy(pTargetSystem->m0_enemyTargetables[i]->m4_targetable, damage);
                }
            }
        }

        u32 numFinished = 0;
        for (int i = 0; i < pThis->m41_numSpheres; i++)
        {
            if (pThis->m8_spheres[i].m0_flags & 2)
            {
                numFinished++;
            }
        }
        if (numFinished != pThis->m41_numSpheres)
        {
            return;
        }

        battleGrid_setupLightInterpolation(0x1E, pGrid->m1CC_lightColor, pGrid->m1D8_newLightColor);
        resetProjectVector();
        battleGrid_setupLightInterpolation2(0x1E, pGrid->m1E4_lightFalloff0, pGrid->m1F0);
        battleGrid_setCameraFov(0x238e38e);
        if (pEngine->m3D0 != nullptr)
        {
            pEngine->m3D0->getTask()->markFinished();
        }
        pThis->m3A_timer = 0;
        pThis->m34_state++;
        break;
    }
    case 3:
    {
        u16 timer = pThis->m3A_timer;
        pThis->m3A_timer = timer + 1;
        if (timer >= 0x13)
        {
            pThis->getTask()->markFinished();
        }
        break;
    }
    default:
        break;
    }
}

// BTL_A3::0608057e
static void itemSphereTask_delete(sItemSphereTask* pThis)
{
    if (pThis->m32_kind != 3)
    {
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
    }
    delete pThis->m_fileBundle;
}

// BTL_A3::0607f7e4
p_workArea useItem_applyHealing(s_battleEngine* pThis, u8 kind)
{
    static const sItemSphereTask::TypedTaskDefinition definition = {
        nullptr,
        &itemSphereTask_update,
        nullptr,
        &itemSphereTask_delete,
    };

    sItemSphereTask* pNewTask = createSubTaskWithCopy<sItemSphereTask>(pThis, &definition);
    if (pNewTask == nullptr)
    {
        return nullptr;
    }

    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;

    pNewTask->m32_kind = kind;
    switch (pNewTask->m32_kind)
    {
    case 0:
        pNewTask->m3C_isLowAltitude = (pEngine->mC_battleCenter.m4_Y <= pTargetSystem->m204_cameraMaxAltitude + 0x23000);
        pNewTask->m40_type = (pNewTask->m3C_isLowAltitude != 0);
        pNewTask->m41_numSpheres = 1;
        pNewTask->m28_scale = 0x10000;
        break;
    case 1:
        pNewTask->m3C_isLowAltitude = (pEngine->mC_battleCenter.m4_Y <= pTargetSystem->m204_cameraMaxAltitude + 0x23000);
        pNewTask->m40_type = (pNewTask->m3C_isLowAltitude == 0) ? 2 : 3;
        pNewTask->m41_numSpheres = 2;
        pNewTask->m28_scale = 0x10000;
        break;
    case 2:
    case 3:
        pNewTask->m3C_isLowAltitude = (pEngine->mC_battleCenter.m4_Y <= pTargetSystem->m204_cameraMaxAltitude + 0x23000);
        pNewTask->m40_type = (pNewTask->m3C_isLowAltitude == 0) ? 4 : 5;
        pNewTask->m41_numSpheres = 3;
        pNewTask->m28_scale = 0x10000;
        break;
    default:
        break;
    }

    pNewTask->m2C_modelIndex = readSaturnU16(g_BTL_GenericData->getSaturnPtr(0x060acce8) + pNewTask->m40_type * 2);
    pNewTask->m2E_animationOffset = readSaturnU16(g_BTL_GenericData->getSaturnPtr(0x060accf4) + pNewTask->m40_type * 2);
    pNewTask->m30_poseOffset = readSaturnU16(g_BTL_GenericData->getSaturnPtr(0x060acd00) + pNewTask->m40_type * 2);
    pNewTask->m34_state = 0;

    pNewTask->m8_spheres = (sItemSphereEntry*)allocateHeapForTask(pNewTask, pNewTask->m41_numSpheres * sizeof(sItemSphereEntry));
    if (pNewTask->m8_spheres == nullptr)
    {
        pNewTask->getTask()->markFinished();
        return pNewTask;
    }

    sVec3_FP center;
    s32 angle = 0;
    for (int i = 0; i < pNewTask->m41_numSpheres; i++)
    {
        sItemSphereEntry& entry = pNewTask->m8_spheres[i];
        entry.m6_status = 0;
        entry.m0_flags = 0;
        entry.m4_startFrame = readSaturnS16(g_BTL_GenericData->getSaturnPtr(0x060acd44) + i * 2);
        entry.m0_flags &= ~2;
        entry.m0_flags &= ~4;
        entry.m0_flags |= 1;

        if (pNewTask->m32_kind == 0)
        {
            center = pEngine->mC_battleCenter;
            entry.m8_position = pEngine->mC_battleCenter;
        }
        else if ((pNewTask->m32_kind == 1) || (pNewTask->m32_kind == 2) || (pNewTask->m32_kind == 3))
        {
            if (i == 0)
            {
                angle = 0x1555555 + MTH_Mul(randomNumber() >> 16, 0x5555555);
            }
            else if (i == 1)
            {
                if (pNewTask->m32_kind == 1)
                {
                    angle += 0x8000000;
                }
                else
                {
                    angle += 0x5555555;
                }
            }
            else if ((i == 2) || (i == 3))
            {
                angle += 0x5555555;
            }

            s32 angleIndex = ((u32)angle >> 16) & 0xFFF;
            s32 offsetX = MTH_Mul(getSin(angleIndex), 0x28000 + MTH_Mul(randomNumber() >> 16, 0xA000));
            s32 offsetZ = MTH_Mul(getCos(angleIndex), 0x28000 + MTH_Mul(randomNumber() >> 16, 0xA000));
            s32 offsetY = -0x14000 + MTH_Mul(randomNumber() >> 16, 0x28000);

            if (getBattleTypeId() == 1)
            {
                center = readOverlayCameraOffset2(pEngine) + pEngine->mC_battleCenter;
            }
            else if (pNewTask->m32_kind == 3)
            {
                center = gBattleManager->m10_battleOverlay->m18_dragon->m8_position;
            }
            else
            {
                center = pEngine->mC_battleCenter;
            }

            entry.m8_position[0] = center[0] + offsetX;
            entry.m8_position[1] = center[1] + offsetY;
            entry.m8_position[2] = center[2] + offsetZ;
        }

        if ((pNewTask->m3C_isLowAltitude == 1) && (getBattleTypeId() == 0xE))
        {
            entry.m8_position[1] = pTargetSystem->m204_cameraMaxAltitude;
        }

        if (itemSphereTask_createSphere(pNewTask, i) == nullptr)
        {
            pNewTask->getTask()->markFinished();
        }
    }

    pEngine->m188_flags.m20000 = 1;
    pNewTask->mC_lightPosition = center;
    pNewTask->m18_effectPosition = center;
    if (getBattleTypeId() == 1)
    {
        pNewTask->m18_effectPosition[1] += 0x1E000;
        pNewTask->mC_lightPosition[1] += 0xA000;
    }
    else if (pNewTask->m3C_isLowAltitude == 1)
    {
        pNewTask->mC_lightPosition[1] = pTargetSystem->m204_cameraMaxAltitude;
    }
    pNewTask->m24_lightRadius = readSaturnS32(g_BTL_GenericData->getSaturnPtr(0x060acd24) + pNewTask->m40_type * 4);

    syncM68KSoundCPU();

    s_battleGrid* pGrid = gBattleManager->m10_battleOverlay->m8_gridTask;
    sVec3_FP lightColor;
    battleResultScreen_updateSub0(0x1F, -0x1F, -0x1F, &lightColor);
    battleGrid_setupLightInterpolation(10, pGrid->m1CC_lightColor, lightColor);
    sVec3_FP lightFalloff;
    battleResultScreen_updateSub0(0x08, 0x08, 0x0A, &lightFalloff);
    battleGrid_setupLightInterpolation2(10, pGrid->m1E4_lightFalloff0, lightFalloff);

    return pNewTask;
}
