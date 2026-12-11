#include "PDS.h"
#include "battleGrid.h"
#include "battleManager.h"
#include "battleOverlay.h"
#include "battleEngine.h"
#include "battleDebug.h"
#include "battleOverlay_C.h"
#include "town/town.h" // todo: clean
#include "kernel/debug/trace.h"
#include "battleGenericData.h"

void battleGrid_setCameraFov(fixedPoint fov)
{
    gBattleManager->m10_battleOverlay->m8_gridTask->m218_halfFov = fov / 2;
    gBattleManager->m10_battleOverlay->m8_gridTask->m1C8_flags |= 0x20;
}

void battleGrid_initSub1(s_battleGrid* pThis)
{
    pThis->m214_debugCameraMode = 0;
    battleGrid_setCameraFov(DEG_50); // 50 deg
}

void battleGrid_init(s_battleGrid* pThis)
{
    gBattleManager->m10_battleOverlay->m8_gridTask = pThis;

    pThis->m0 = 1;
    pThis->m1 = 0;
    pThis->m2 = 4;

    pThis->m4 = 0;
    pThis->mC = 0;
    pThis->m10.zeroize();
    pThis->m64_cameraRotationTarget.zeroize();
    pThis->m70.zeroize();
    pThis->mE4_currentCameraReferenceCenter.zeroize();
    pThis->mF0_currentCameraReferenceForward.zeroize();
    pThis->mFC_cameraReferenceUp.zeroize();
    pThis->m108_deltaCameraPosition.zeroize();
    pThis->m114_deltaCameraTarget.zeroize();
    pThis->m12C_cameraInterpolationSpeed = 0x1999;
    pThis->m130_cameraInterpolationSpeed2 = 0x6666;

    pThis->m134_desiredCameraPosition = readSaturnVec3(g_BTL_GenericData->getSaturnPtr(0x60ac478) + pThis->m1 * 0x24);
    pThis->m140_desiredCameraTarget = readSaturnVec3(g_BTL_GenericData->getSaturnPtr(0x60ac478) + pThis->m1 * 0x24 + 0xC);
    pThis->mFC_cameraReferenceUp = readSaturnVec3(g_BTL_GenericData->getSaturnPtr(0x60ac478) + pThis->m1 * 0x24 + 0x18);

    pThis->mB4_cameraRotation.zeroize();
    pThis->mC0_cameraRotationInterpolation.zeroize();

    pThis->mCC_cameraInterpolationRotationFactor[0] = 0x6666;
    pThis->mCC_cameraInterpolationRotationFactor[1] = 0x2666;
    pThis->mCC_cameraInterpolationRotationFactor[2] = 0x4CCC;

    pThis->mD8_cameraInterpolationRotationFactor2[0] = 0x6666;
    pThis->mD8_cameraInterpolationRotationFactor2[1] = 0x4CCC;
    pThis->mD8_cameraInterpolationRotationFactor2[2] = 0x8000;

    pThis->m198[0] = 0x3333;
    pThis->m198[1] = 0x3333;
    pThis->m198[2] = 0x3333;

    pThis->m1A4[0] = 0x8000;
    pThis->m1A4[1] = 0x8000;
    pThis->m1A4[2] = 0x8000;

    pThis->m14C = 0;
    pThis->m320 = 0;
    pThis->m318 = 0;

    pThis->m314 = 0;

    pThis->m31C = 1;

    pThis->m2F8 = 0;
    pThis->m2FC = 0;
    pThis->m300 = 0;
    pThis->m304 = 0;
    pThis->m308 = 0;
    pThis->m30C = 0;

    for (int i = 0; i < 4; i++)
    {
        pThis->m298[i].zeroize();
        pThis->m2C8[i].zeroize();
    }

    battleGrid_initSub1(pThis);
}

void battleGrid_updateSub0(s_battleGrid* pThis)
{
    pThis->m8 = pThis->mC;
    pThis->mC = 0;
    pThis->m64_cameraRotationTarget[0] = gBattleManager->m10_battleOverlay->m4_battleEngine->m1C8;
    pThis->m64_cameraRotationTarget[1] = gBattleManager->m10_battleOverlay->m4_battleEngine->m1CC;

    pThis->m1B4 = 0;
    pThis->m1B0 = 0;
}

void battleGrid_updateSub1Sub0(s_battleGrid* pThis)
{
    pThis->m40 += MTH_Mul(0x3333, -pThis->m28);
    pThis->m40 -= MTH_Mul(0x8000, pThis->m40);
    pThis->m28 += pThis->m40;

    pThis->m90 += MTH_Mul(0x3333, -pThis->m84_cameraRotationDelta);
    pThis->m90 -= MTH_Mul(0x8000, pThis->m90);
    pThis->m84_cameraRotationDelta += pThis->m90;
}

void battleGrid_updateSub1Sub1(s_battleGrid* pThis)
{
    pThis->m108_deltaCameraPosition[0] += MTH_Mul(pThis->m134_desiredCameraPosition[0] - pThis->mE4_currentCameraReferenceCenter[0], pThis->m12C_cameraInterpolationSpeed);
    pThis->m108_deltaCameraPosition[0] -= MTH_Mul(pThis->m108_deltaCameraPosition[0], pThis->m130_cameraInterpolationSpeed2);
    pThis->mE4_currentCameraReferenceCenter[0] += pThis->m108_deltaCameraPosition[0];

    pThis->m108_deltaCameraPosition[1] += MTH_Mul(pThis->m134_desiredCameraPosition[1] - pThis->mE4_currentCameraReferenceCenter[1], pThis->m12C_cameraInterpolationSpeed);
    pThis->m108_deltaCameraPosition[1] -= MTH_Mul(pThis->m108_deltaCameraPosition[1], pThis->m130_cameraInterpolationSpeed2);
    pThis->mE4_currentCameraReferenceCenter[1] += pThis->m108_deltaCameraPosition[1];

    pThis->m108_deltaCameraPosition[2] += MTH_Mul(pThis->m134_desiredCameraPosition[2] - pThis->mE4_currentCameraReferenceCenter[2], pThis->m12C_cameraInterpolationSpeed);
    pThis->m108_deltaCameraPosition[2] -= MTH_Mul(pThis->m108_deltaCameraPosition[2], pThis->m130_cameraInterpolationSpeed2);
    pThis->mE4_currentCameraReferenceCenter[2] += pThis->m108_deltaCameraPosition[2];

    pThis->m114_deltaCameraTarget[0] += MTH_Mul(pThis->m140_desiredCameraTarget[0] - pThis->mF0_currentCameraReferenceForward[0], pThis->m12C_cameraInterpolationSpeed);
    pThis->m114_deltaCameraTarget[0] -= MTH_Mul(pThis->m114_deltaCameraTarget[0], pThis->m130_cameraInterpolationSpeed2);
    pThis->mF0_currentCameraReferenceForward[0] += pThis->m114_deltaCameraTarget[0];

    pThis->m114_deltaCameraTarget[1] += MTH_Mul(pThis->m140_desiredCameraTarget[1] - pThis->mF0_currentCameraReferenceForward[1], pThis->m12C_cameraInterpolationSpeed);
    pThis->m114_deltaCameraTarget[1] -= MTH_Mul(pThis->m114_deltaCameraTarget[1], pThis->m130_cameraInterpolationSpeed2);
    pThis->mF0_currentCameraReferenceForward[1] += pThis->m114_deltaCameraTarget[1];

    pThis->m114_deltaCameraTarget[2] += MTH_Mul(pThis->m140_desiredCameraTarget[2] - pThis->mF0_currentCameraReferenceForward[2], pThis->m12C_cameraInterpolationSpeed);
    pThis->m114_deltaCameraTarget[2] -= MTH_Mul(pThis->m114_deltaCameraTarget[2], pThis->m130_cameraInterpolationSpeed2);
    pThis->mF0_currentCameraReferenceForward[2] += pThis->m114_deltaCameraTarget[2];
}

void battleGrid_updateSub1Sub2(s_battleGrid* pThis)
{
    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0xA] == 0)
    {
        if (!gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m400000)
        {
            pThis->m198[0] = 0x3333;
            pThis->m198[1] = 0x3333;
            pThis->m198[2] = 0x3333;
        }
        else
        {
            pThis->m198[0] = 0x4000;
            pThis->m198[1] = 0x4000;
            pThis->m198[2] = 0x4000;
        }

        pThis->m1A4[0] = 0x8000;
        pThis->m1A4[1] = 0x8000;
        pThis->m1A4[2] = 0x8000;
    }
    else
    {
        s32 k = pThis->m198[0];
        s32 m = pThis->m1A4[0];
        if ((graphicEngineStatus.m4514.mD8_buttonConfig[0][4] & graphicEngineStatus.m4514.m0_inputDevices[0].m0_current.mC_newButtonDown2) && (k += 0x28F, k > 0xFFFF))
            k = 0xFD70;
        if ((graphicEngineStatus.m4514.mD8_buttonConfig[0][5] & graphicEngineStatus.m4514.m0_inputDevices[0].m0_current.mC_newButtonDown2) && (k -= 0x28F, k < 0))
            k = 0;
        if ((graphicEngineStatus.m4514.mD8_buttonConfig[0][7] & graphicEngineStatus.m4514.m0_inputDevices[0].m0_current.mC_newButtonDown2) && (m += 0x28F, m > 0xFFFF))
            m = 0xFD70;
        if ((graphicEngineStatus.m4514.mD8_buttonConfig[0][6] & graphicEngineStatus.m4514.m0_inputDevices[0].m0_current.mC_newButtonDown2) && (m -= 0x28F, m < 0))
            m = 0;
        pThis->m198[0] = k; pThis->m198[1] = k; pThis->m198[2] = k;
        pThis->m1A4[0] = m; pThis->m1A4[1] = m; pThis->m1A4[2] = m;

        vdp2PrintStatus.m14_oldPalette = vdp2PrintStatus.m10_palette;
        vdp2PrintStatus.m10_palette = 0xC000;
        vdp2DebugPrintSetPosition(1, 10);
        vdp2PrintfSmallFont("K=0.%2d:U/D", (s16)((u32)(pThis->m198[0] * 100) >> 16));
        vdp2DebugPrintSetPosition(1, 11);
        vdp2PrintfSmallFont("M=0.%2d:R/L", (s16)((u32)(pThis->m1A4[0] * 100) >> 16));
        vdp2PrintStatus.m10_palette = vdp2PrintStatus.m14_oldPalette;
    }

    if (isTraceEnabled())
    {
        addTraceLog(gBattleManager->m10_battleOverlay->m4_battleEngine->m104_dragonPosition, "m104_dragonStartPosition");
        addTraceLog(pThis->m1C, "pThis->m1C");
        addTraceLog(pThis->m28, "pThis->m28");
    }

    pThis->m34_cameraPosition = gBattleManager->m10_battleOverlay->m4_battleEngine->m104_dragonPosition + pThis->m1C + pThis->m28;

    pThis->m180_cameraTranslation[0] = (*pThis->m1B8_pCameraTranslationSource)[0];
    pThis->m180_cameraTranslation[1] = (*pThis->m1B8_pCameraTranslationSource)[1];
    
    if (gBattleManager->m10_battleOverlay->mC_targetSystem->m204_cameraMaxAltitude + 0x1000 < pThis->m180_cameraTranslation[1])
    {
        if (gBattleManager->m10_battleOverlay->mC_targetSystem->m200_cameraMinAltitude - 0x1000 <= pThis->m180_cameraTranslation[1])
        {
            pThis->m180_cameraTranslation[1] = gBattleManager->m10_battleOverlay->mC_targetSystem->m200_cameraMinAltitude - 0x1000;
        }
    }
    else
    {
        pThis->m180_cameraTranslation[1] = gBattleManager->m10_battleOverlay->mC_targetSystem->m204_cameraMaxAltitude + 0x1000;
    }
    
    pThis->m180_cameraTranslation[2] = (*pThis->m1B8_pCameraTranslationSource)[2];

    if (isTraceEnabled())
    {
        addTraceLog((*pThis->m1B8_pCameraTranslationSource), "cameraTranslationSource");
        addTraceLog(pThis->m180_cameraTranslation, "cameraTranslation");
    }
}

void battleGrid_updateSub1Sub3(s_battleGrid* pThis)
{
    if (isTraceEnabled())
    {
        addTraceLog(pThis->m64_cameraRotationTarget, "m64_cameraRotationTarget");
        addTraceLog(pThis->m1BC_cameraRotationStep, "m1BC_cameraRotationStep");
        addTraceLog(pThis->m84_cameraRotationDelta, "m84_cameraRotationDelta");
        addTraceLog(pThis->mB4_cameraRotation, "mB4_cameraRotation");
        addTraceLog(pThis->mC0_cameraRotationInterpolation, "mC0_cameraRotationInterpolation");
    }

    pThis->m64_cameraRotationTarget[0] += pThis->m1BC_cameraRotationStep[0];
    pThis->m64_cameraRotationTarget[1] += pThis->m1BC_cameraRotationStep[1];

    pThis->mCC_cameraInterpolationRotationFactor[0] = 0x1999;
    pThis->mCC_cameraInterpolationRotationFactor[1] = 0x1999;
    pThis->mCC_cameraInterpolationRotationFactor[2] = 0x1999;

    pThis->mD8_cameraInterpolationRotationFactor2[0] = 0x8000;
    pThis->mD8_cameraInterpolationRotationFactor2[1] = 0x8000;
    pThis->mD8_cameraInterpolationRotationFactor2[2] = 0x8000;

    pThis->mB4_cameraRotation += pThis->m84_cameraRotationDelta;

    pThis->mC0_cameraRotationInterpolation[0] += MTH_Mul(fixedPoint(std::min(int(pThis->m64_cameraRotationTarget[0]), 0x382d82d) - pThis->mB4_cameraRotation[0]).normalized(), pThis->mCC_cameraInterpolationRotationFactor[0]);
    pThis->mC0_cameraRotationInterpolation[0] -= MTH_Mul(pThis->mC0_cameraRotationInterpolation[0], pThis->mD8_cameraInterpolationRotationFactor2[0]);
    pThis->mB4_cameraRotation[0] += pThis->mC0_cameraRotationInterpolation[0];

    pThis->mC0_cameraRotationInterpolation[1] += MTH_Mul(fixedPoint(pThis->m64_cameraRotationTarget[1] - pThis->mB4_cameraRotation[1]).normalized(), pThis->mCC_cameraInterpolationRotationFactor[1]);
    pThis->mC0_cameraRotationInterpolation[1] -= MTH_Mul(pThis->mC0_cameraRotationInterpolation[1], pThis->mD8_cameraInterpolationRotationFactor2[1]);
    pThis->mB4_cameraRotation[1] += pThis->mC0_cameraRotationInterpolation[1];

    pThis->mC0_cameraRotationInterpolation[2] += MTH_Mul(fixedPoint(pThis->m64_cameraRotationTarget[2] - pThis->mB4_cameraRotation[2]).normalized(), pThis->mCC_cameraInterpolationRotationFactor[2]);
    pThis->mC0_cameraRotationInterpolation[2] -= MTH_Mul(pThis->mC0_cameraRotationInterpolation[2], pThis->mD8_cameraInterpolationRotationFactor2[2]);
    pThis->mB4_cameraRotation[2] += pThis->mC0_cameraRotationInterpolation[2];

    if (isTraceEnabled())
    {
        addTraceLog(pThis->mB4_cameraRotation, "mB4_cameraRotation");
    }
}

void battleGrid_updateSub1(s_battleGrid* pThis)
{
    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0xB] == 0)
    {
        battleGrid_updateSub1Sub0(pThis);
        battleGrid_updateSub1Sub1(pThis);
        initMatrixToIdentity(&pThis->m150_cameraMatrix);
        battleGrid_updateSub1Sub2(pThis);
        translateMatrix(&pThis->m180_cameraTranslation, &pThis->m150_cameraMatrix);
        if ((pThis->m1C8_flags & 2) == 0)
        {
            battleGrid_updateSub1Sub3(pThis);
        }
        else
        {
            Unimplemented(); // battleGrid_updateSub1Sub4 - alternate camera mode (flags & 2)
        }
        rotateMatrixYXZ(&pThis->mB4_cameraRotation, &pThis->m150_cameraMatrix);

        if (isTraceEnabled())
        {
            //addTraceLog(pThis->m180_cameraTranslation, "cameraTranslation");
            //addTraceLog(pThis->mB4_cameraRotation, "cameraRotation");
        }
    }
}

void battleGrid_updateLightColorInterpolations(s_battleGrid* pThis)
{
    if (pThis->m1C8_flags & 4)
    {
        if (pThis->m264_lightInterpolateNumSteps-- < 1)
        {
            pThis->m1CC_lightColor = pThis->m234_lightInterpolateFinalValue;
            pThis->m1C8_flags &= ~4;
        }
        else
        {
            pThis->m21C_lightInterpolateCurrentValue += pThis->m24C_lightInterpolateStep;
            pThis->m1CC_lightColor = pThis->m21C_lightInterpolateCurrentValue;
        }
    }
    if (pThis->m1C8_flags & 8)
    {
        if (pThis->m266_lightInterpolate2NumSteps-- < 1)
        {
            pThis->m1E4_lightFalloff0 = pThis->m240_lightInterpolate2FinalValue;
            pThis->m1C8_flags &= ~8;
        }
        else
        {
            pThis->m228_lightInterpolate2CurrentValue += pThis->m258_lightInterpolate2Step;
            pThis->m1E4_lightFalloff0 = pThis->m228_lightInterpolate2CurrentValue;
        }
    }
}

void battleGrid_update(s_battleGrid* pThis)
{
    pThis->m4++;

    battleGrid_updateSub0(pThis);
    battleGrid_updateSub1(pThis);
    battleGrid_updateLightColorInterpolations(pThis);

    if ((pThis->m1C8_flags & 0x10) && !(pThis->m1C8_flags & 0x40))
    {
        updateWorldGrid(pThis->m180_cameraTranslation[0], pThis->m180_cameraTranslation[2]);
    }
}

void battleGrid_draw(s_battleGrid* pThis)
{
    if (isTraceEnabled())
    {
        addTraceLog(pThis->m150_cameraMatrix, "pThis->m150_cameraMatrix");
        addTraceLog(pThis->mFC_cameraReferenceUp, "up");
        addTraceLog(pThis->mF0_currentCameraReferenceForward, "forward");
        addTraceLog(pThis->mE4_currentCameraReferenceCenter, "center");
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0xB])
    {
        battleGrid_updateSub1Sub1(pThis);
        initMatrixToIdentity(&pThis->m150_cameraMatrix);
        Unimplemented(); // battleGrid_debugCamera - controller 2 camera adjustment
        translateMatrix(&pThis->m180_cameraTranslation, &pThis->m150_cameraMatrix);
        Unimplemented(); // battleGrid_debugCamera2 - controller 2 camera orbit
        rotateMatrixYXZ(&pThis->mB4_cameraRotation, &pThis->m150_cameraMatrix);
        Unimplemented(); // battleGrid_debugCamera3 - debug camera display text

        if (readKeyboardToggle(0xA1))
            pThis->m1C8_flags ^= 0x800; // toggle debug draw
        if (readKeyboardToggle(0xA3))
            pThis->m1C8_flags |= 0x1000; // reset debug state
    }
    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0xC])
    {
        if (readKeyboardTable1(0x109))
            pThis->m134_desiredCameraPosition[2] += 0x1000;
        else if (readKeyboardTable1(0x10A))
            pThis->m134_desiredCameraPosition[2] -= 0x1000;

        if (readKeyboardToggle(0x107))
        {
            Unimplemented(); // reset m13C from data table by subfield index
        }

        vdp2PrintStatus.m14_oldPalette = vdp2PrintStatus.m10_palette;
        vdp2PrintStatus.m10_palette = 0xC000;
        vdp2DebugPrintSetPosition(1, 0xC);
        vdp2PrintfSmallFont("EYE=%03dm:U/D", pThis->m134_desiredCameraPosition[2] >> 12);
        vdp2PrintStatus.m10_palette = vdp2PrintStatus.m14_oldPalette;
    }

    sVec3_FP transformedCameraUp;
    sVec3_FP transformedCameraTarget;
    sVec3_FP transformedCameraPosition;
    transformAndAddVec(pThis->mFC_cameraReferenceUp, transformedCameraUp, pThis->m150_cameraMatrix);
    transformAndAddVec(pThis->mF0_currentCameraReferenceForward, transformedCameraTarget, pThis->m150_cameraMatrix);
    transformAndAddVec(pThis->mE4_currentCameraReferenceCenter, transformedCameraPosition, pThis->m150_cameraMatrix);

    fixedPoint iVar3 = transformedCameraPosition[1] - 0x1000;
    if (iVar3 < gBattleManager->m10_battleOverlay->mC_targetSystem->m204_cameraMaxAltitude)
    {
        transformedCameraTarget[1] -= iVar3 - gBattleManager->m10_battleOverlay->mC_targetSystem->m204_cameraMaxAltitude;
        transformedCameraPosition[1] -= iVar3 - gBattleManager->m10_battleOverlay->mC_targetSystem->m204_cameraMaxAltitude;
    }

    if (gBattleManager->m10_battleOverlay->mC_targetSystem->m200_cameraMinAltitude + pThis->m134_desiredCameraPosition[2] < transformedCameraPosition[1])
    {
        transformedCameraTarget[1] -= (transformedCameraPosition[1] - gBattleManager->m10_battleOverlay->mC_targetSystem->m200_cameraMinAltitude) - pThis->m134_desiredCameraPosition[2];
        transformedCameraPosition[1] = gBattleManager->m10_battleOverlay->mC_targetSystem->m200_cameraMinAltitude + pThis->m134_desiredCameraPosition[2];
    }

    generateCameraMatrix(&cameraProperties2, transformedCameraPosition, transformedCameraTarget, transformedCameraUp);

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x12])
    {
        // 0607c93c - cycle debug camera mode (0-4) with controller 2 L/R
        if (graphicEngineStatus.m4514.m0_inputDevices[1].m0_current.m8_newButtonDown & 0x800)
        {
            pThis->m214_debugCameraMode--;
            if ((u8)pThis->m214_debugCameraMode > 4) pThis->m214_debugCameraMode = 4;
        }
        if ((u16)graphicEngineStatus.m4514.m0_inputDevices[1].m0_current.m8_newButtonDown & 0x8000)
        {
            pThis->m214_debugCameraMode++;
            if ((u8)pThis->m214_debugCameraMode > 4) pThis->m214_debugCameraMode = 0;
        }

        // 0607c9b8 - display debug camera info (mode-dependent)
        Unimplemented(); // VDP2 text display of camera parameters per debug mode

        // 0607cb64 - adjust light angles in mode 4
        if (pThis->m214_debugCameraMode == 4)
        {
            if (graphicEngineStatus.m4514.m0_inputDevices[1].m0_current.mC_newButtonDown2 & 0x4000)
                pThis->m280_lightAngle1 = fixedPoint((s32)pThis->m280_lightAngle1 + 0xB60B6);
            if (graphicEngineStatus.m4514.m0_inputDevices[1].m0_current.mC_newButtonDown2 & 4)
                pThis->m280_lightAngle1 = fixedPoint((s32)pThis->m280_lightAngle1 - 0xB60B6);
            if (graphicEngineStatus.m4514.m0_inputDevices[1].m0_current.mC_newButtonDown2 & 0x2000)
                pThis->m284_lightAngle2 = fixedPoint((s32)pThis->m284_lightAngle2 + 0xB60B6);
            if (graphicEngineStatus.m4514.m0_inputDevices[1].m0_current.mC_newButtonDown2 & 1)
                pThis->m284_lightAngle2 = fixedPoint((s32)pThis->m284_lightAngle2 - 0xB60B6);
        }
        pThis->m280_lightAngle1 = fixedPoint((u32)pThis->m280_lightAngle1 & 0xFFFFFFF);
        pThis->m284_lightAngle2 = fixedPoint((u32)pThis->m284_lightAngle2 & 0xFFFFFFF);
    }

    sVec3_FP lightVector;
    lightVector[0] = -MTH_Mul_5_6(0x10000, getCos(pThis->m280_lightAngle1.getInteger()), getSin(pThis->m284_lightAngle2.getInteger()));
    lightVector[1] = MTH_Mul(0x10000, getSin(pThis->m280_lightAngle1.getInteger()));
    lightVector[2] = -MTH_Mul_5_6(0x10000, getCos(pThis->m280_lightAngle1.getInteger()), getCos(pThis->m284_lightAngle2.getInteger()));

    sVec3_FP lightVectorWorld;
    transformVecByCurrentMatrix(lightVector, lightVectorWorld);
    setupLight(lightVectorWorld[0], lightVectorWorld[1], lightVectorWorld[2], s_RGB8::fromVector(pThis->m1CC_lightColor).toU32());
    generateLightFalloffMap(
        s_RGB8::fromVector(pThis->m1E4_lightFalloff0).toU32(),
        s_RGB8::fromVector(pThis->m1FC_lightFalloff1).toU32(),
        s_RGB8::fromVector(pThis->m208_lightFalloff2).toU32()
    );

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0xD])
    {
        vdp2PrintStatus.m14_oldPalette = vdp2PrintStatus.m10_palette;
        vdp2PrintStatus.m10_palette = 0xC000;
        vdp2DebugPrintSetPosition(1, 0x13);
        vdp2PrintfSmallFont("LGT A1:%3d A2:%3d",
            pThis->m280_lightAngle1.getInteger() * 0x168 >> 12,
            pThis->m284_lightAngle2.getInteger() * 0x168 >> 12);
        vdp2PrintStatus.m10_palette = vdp2PrintStatus.m14_oldPalette;
    }

    if (pThis->m1C8_flags & 0x20)
    {
        initVDP1Projection(pThis->m218_halfFov, 0);
        pThis->m1C8_flags &= ~0x20;
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x12])
    {
        // light angle display already handled above (flag 0x12 block)
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x11])
    {
        vdp2PrintStatus.m14_oldPalette = vdp2PrintStatus.m10_palette;
        vdp2PrintStatus.m10_palette = 0xC000;
        vdp2DebugPrintSetPosition(1, 0x14);
        vdp2PrintfSmallFont("FOV:%5d", (s32)pThis->m218_halfFov);
        vdp2PrintStatus.m10_palette = vdp2PrintStatus.m14_oldPalette;
    }
}

// BTL_A3::0607af7c
void battleGrid_addCameraDeltas(const sVec3_FP* pPositionDelta, const sVec3_FP* pRotationDelta)
{
    s_battleGrid* pGrid = gBattleManager->m10_battleOverlay->m8_gridTask;
    if (pPositionDelta)
    {
        pGrid->m28 += *pPositionDelta;
    }
    if (pRotationDelta)
    {
        pGrid->m84_cameraRotationDelta += *pRotationDelta;
        for (int i = 0; i < 3; i++)
        {
            if (pGrid->m84_cameraRotationDelta[i] < 0x16c16c)
            {
                if (pGrid->m84_cameraRotationDelta[i] < -0x16c16b)
                {
                    pGrid->m84_cameraRotationDelta[i] = -0x16c16c;
                }
            }
            else
            {
                pGrid->m84_cameraRotationDelta[i] = 0x16c16c;
            }
        }
        if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x17])
        {
            vdp2PrintStatus.m14_oldPalette = vdp2PrintStatus.m10_palette;
            vdp2PrintStatus.m10_palette = 0xb000;
            vdp2DebugPrintSetPosition(0x14, 0x19);
            vdp2PrintfSmallFont("%4d : %4d : %4d ",
                (s16)(pGrid->m84_cameraRotationDelta[0].asS32() >> 16) * 0x168 >> 0xc,
                (s16)(pGrid->m84_cameraRotationDelta[1].asS32() >> 16) * 0x168 >> 0xc,
                (s16)(pGrid->m84_cameraRotationDelta[2].asS32() >> 16) * 0x168 >> 0xc);
            vdp2PrintStatus.m10_palette = vdp2PrintStatus.m14_oldPalette;
        }
    }
}

// BTL_A3::0607deec
void battleGrid_delete(s_battleGrid* pThis)
{
    pThis->m218_halfFov = 0x1c71c71;
    initVDP1Projection(pThis->m218_halfFov, 0);
}

p_workArea createBattleEnvironmentGridTask(p_workArea parent)
{
    static const s_battleGrid::TypedTaskDefinition definition = {
        &battleGrid_init,
        &battleGrid_update,
        &battleGrid_draw,
        &battleGrid_delete
    };

    return createSubTask<s_battleGrid>(parent, &definition);
}

#ifndef SHIPPING_BUILD

static const std::vector<s_memberDefinitions> members = {
    MEMBER_TYPE(s_battleGrid, m0),
    MEMBER_TYPE(s_battleGrid, m1),
    MEMBER_TYPE(s_battleGrid, m2),
    MEMBER_TYPE(s_battleGrid, m4),
    MEMBER_TYPE(s_battleGrid, m8),
    MEMBER_TYPE(s_battleGrid, mC),
    MEMBER_TYPE(s_battleGrid, m10),
    MEMBER_TYPE(s_battleGrid, m1C),
    MEMBER_TYPE(s_battleGrid, m28),
    MEMBER_TYPE(s_battleGrid, m34_cameraPosition),
    MEMBER_TYPE(s_battleGrid, m40),
    MEMBER_TYPE(s_battleGrid, m64_cameraRotationTarget),
    MEMBER_TYPE(s_battleGrid, m70),
    MEMBER_TYPE(s_battleGrid, m84_cameraRotationDelta),
    MEMBER_TYPE(s_battleGrid, m90),
    MEMBER_TYPE(s_battleGrid, mB4_cameraRotation),
    MEMBER_TYPE(s_battleGrid, mC0_cameraRotationInterpolation),
    MEMBER_TYPE(s_battleGrid, mCC_cameraInterpolationRotationFactor),
    MEMBER_TYPE(s_battleGrid, mD8_cameraInterpolationRotationFactor2),
    MEMBER_TYPE(s_battleGrid, mE4_currentCameraReferenceCenter),
    MEMBER_TYPE(s_battleGrid, mF0_currentCameraReferenceForward),
    MEMBER_TYPE(s_battleGrid, mFC_cameraReferenceUp),
    MEMBER_TYPE(s_battleGrid, m108_deltaCameraPosition),
    MEMBER_TYPE(s_battleGrid, m114_deltaCameraTarget),
};

void s_battleGrid::Inspect()
{
    InspectTask(str(s_battleGrid), this, members);
}
#endif
