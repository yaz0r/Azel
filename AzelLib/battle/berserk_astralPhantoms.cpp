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
#include "audio/systemSounds.h"
#include "trigo.h"
#include "kernel/animation.h"
#include "kernel/graphicalObject.h"
#include "kernel/fileBundle.h"
#include "particleEffect.h"
#include "mainMenuDebugTasks.h"
#include "kernel/vdp1Allocator.h"
#include "gunShotRootTask.h"
#include "battleIntro.h"

struct sAstralPhantom
{
    s32 m0_ready;
    s32 m4_trailActive;
    s32 m8_hitRegistered;
    s32 mC_attackDone;
    s32 m10_finished;
    sVec3_FP m14_targetPosition;
    u16 m20_targetIndex;
    u8 m22_state;
    // size 0x24
};

struct sAstralPhantomsTask : public s_workAreaTemplate<sAstralPhantomsTask>
{
    std::array<sAstralPhantom, 3> m0_phantoms;
    u8 m6C_cameraPhantom;
    sVec3_FP m70_cameraPosition;
    sVec3_FP* m7C_pCameraTarget;
    u16 m80_power;
    s16 m82_frameCounter;
    u8 m85_state;
    u8 m86;
    s32 m88_scale;
    s32* m8C_targets;
    u8* m90_hits;
    s32 m94_attackDetected;
    s32 m98_setAttackFinished;
    s32 m9C_hasCamera;
    s32 mA0_destroy;
    s32 mA4_fullPower;
    // size 0xA8
};

struct sAstralPhantomTask : public s_workAreaTemplateWithCopy<sAstralPhantomTask>
{
    sAstralPhantomsTask* mC_parent;
    s_3dModel m10_model;
    s32 m60_orbitRadius;
    sVec3_FP m64_rotationAcceleration;
    sVec3_FP m70_rotationVelocity;
    sVec3_FP m7C_rotation;
    sVec3_FP m88_acceleration;
    sVec3_FP m94_velocity;
    sVec3_FP mA0_position;
    sVec3_FP mAC_orbitAcceleration;
    sVec3_FP mB8_orbitVelocity;
    sVec3_FP mC4_orbitRotation;
    sVec3_FP mD0_orbitCenter;
    sVec3_FP mDC_orbitPoint;
    sVec3_FP mE8_strikePosition;
    s32 mF4_strikeProgress;
    s32 mF8_strikeSpeed;
    s32 mFC_waitDuration;
    u8 m100_previousState;
    u8 m101_index;
    u8 m102_subState;
    u16 m104_kickTimer;
    u16 m106_timer;
    sVec3_FP m10C_trailHead;
    sBeamTrail m118_trail;
    // size 0x130
};

// BTL_A3::06098b20
static void astralPhantom_updatePhysics(sAstralPhantomTask* pThis, s32 rollOverride, sVec3_FP targetRotation)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    battleEngineSub1_UpdateSub2(&pThis->mDC_orbitPoint, pThis->mD0_orbitCenter, sVec3_FP(0, 0, pThis->m60_orbitRadius), pThis->mC4_orbitRotation);
    pThis->mA0_position += pEngine->m1A0_battleAutoScrollDelta;
    {
        s32 x = MTH_Mul(pThis->mDC_orbitPoint.m0_X - pThis->mA0_position.m0_X, 0x28F);
        s32 y = MTH_Mul(pThis->mDC_orbitPoint.m4_Y - pThis->mA0_position.m4_Y, 0x28F);
        s32 z = MTH_Mul(pThis->mDC_orbitPoint.m8_Z - pThis->mA0_position.m8_Z, 0x28F);
        pThis->m88_acceleration.m0_X += x;
        pThis->m88_acceleration.m4_Y += y;
        pThis->m88_acceleration.m8_Z += z;
    }
    pThis->m64_rotationAcceleration.m0_X += MTH_Mul(signExtend28((s32)targetRotation.m0_X - (s32)pThis->m7C_rotation.m0_X), 0x28F);
    pThis->m64_rotationAcceleration.m4_Y += MTH_Mul(signExtend28((s32)targetRotation.m4_Y - (s32)pThis->m7C_rotation.m4_Y), 0x28F);
    if (rollOverride == 0)
    {
        pThis->m64_rotationAcceleration.m8_Z = (s32)pThis->m64_rotationAcceleration.m8_Z + (s32)MTH_Mul(signExtend28((s32)targetRotation.m8_Z - (s32)pThis->m7C_rotation.m8_Z), 0x28F);
    }
    else
    {
        pThis->m64_rotationAcceleration.m8_Z = (s32)pThis->m64_rotationAcceleration.m8_Z + rollOverride;
    }
    if (pThis->m104_kickTimer++ > 0xF)
    {
        s32 speedSquared = (s32)MTH_Mul(pThis->mB8_orbitVelocity.m0_X, pThis->mB8_orbitVelocity.m0_X) + (s32)MTH_Mul(pThis->mB8_orbitVelocity.m4_Y, pThis->mB8_orbitVelocity.m4_Y) + (s32)MTH_Mul(pThis->mB8_orbitVelocity.m8_Z, pThis->mB8_orbitVelocity.m8_Z);
        if (speedSquared < 0x71C71C)
        {
            s32 radius = MTH_Mul(randomNumber() >> 16, 0xAAAAAA);
            s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            s32 kickY = MTH_Mul(getSin((u32)angle >> 16), radius);
            radius = MTH_Mul(randomNumber() >> 16, 0xAAAAAA);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            s32 horizontal = MTH_Mul(getCos((u32)angle >> 16), radius);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            s32 kickZ = MTH_Mul(getSin((u32)angle >> 16), horizontal);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            s32 kickX = MTH_Mul(getCos((u32)angle >> 16), horizontal);
            pThis->mAC_orbitAcceleration.m0_X += kickX;
            pThis->mAC_orbitAcceleration.m4_Y += kickY;
            pThis->mAC_orbitAcceleration.m8_Z += kickZ;
            pThis->m104_kickTimer = 0;
        }
    }
    {
        pThis->m94_velocity += pThis->m88_acceleration;
        s32 x = MTH_Mul(pThis->m94_velocity.m0_X, 0x3333);
        s32 y = MTH_Mul(pThis->m94_velocity.m4_Y, 0x3333);
        s32 z = MTH_Mul(pThis->m94_velocity.m8_Z, 0x3333);
        pThis->m94_velocity.m0_X -= x;
        pThis->m94_velocity.m4_Y -= y;
        pThis->m94_velocity.m8_Z -= z;
        pThis->mA0_position += pThis->m94_velocity;
        pThis->m88_acceleration.m8_Z = 0;
        pThis->m88_acceleration.m4_Y = 0;
        pThis->m88_acceleration.m0_X = 0;
    }
    {
        pThis->m70_rotationVelocity += pThis->m64_rotationAcceleration;
        s32 x = MTH_Mul(pThis->m70_rotationVelocity.m0_X, 0x3333);
        s32 y = MTH_Mul(pThis->m70_rotationVelocity.m4_Y, 0x3333);
        s32 z = MTH_Mul(pThis->m70_rotationVelocity.m8_Z, 0x3333);
        pThis->m70_rotationVelocity.m0_X -= x;
        pThis->m70_rotationVelocity.m4_Y -= y;
        pThis->m70_rotationVelocity.m8_Z -= z;
        pThis->m7C_rotation += pThis->m70_rotationVelocity;
        pThis->m7C_rotation.m0_X = (s32)pThis->m7C_rotation.m0_X & 0xFFFFFFF;
        pThis->m7C_rotation.m4_Y = (s32)pThis->m7C_rotation.m4_Y & 0xFFFFFFF;
        pThis->m7C_rotation.m8_Z = (s32)pThis->m7C_rotation.m8_Z & 0xFFFFFFF;
        pThis->m64_rotationAcceleration.m8_Z = 0;
        pThis->m64_rotationAcceleration.m4_Y = 0;
        pThis->m64_rotationAcceleration.m0_X = 0;
    }
    {
        pThis->mB8_orbitVelocity += pThis->mAC_orbitAcceleration;
        s32 x = MTH_Mul(pThis->mB8_orbitVelocity.m0_X, 6);
        s32 y = MTH_Mul(pThis->mB8_orbitVelocity.m4_Y, 6);
        s32 z = MTH_Mul(pThis->mB8_orbitVelocity.m8_Z, 6);
        pThis->mB8_orbitVelocity.m0_X -= x;
        pThis->mB8_orbitVelocity.m4_Y -= y;
        pThis->mB8_orbitVelocity.m8_Z -= z;
        pThis->mC4_orbitRotation += pThis->mB8_orbitVelocity;
        pThis->mC4_orbitRotation.m0_X = (s32)pThis->mC4_orbitRotation.m0_X & 0xFFFFFFF;
        pThis->mC4_orbitRotation.m4_Y = (s32)pThis->mC4_orbitRotation.m4_Y & 0xFFFFFFF;
        pThis->mC4_orbitRotation.m8_Z = (s32)pThis->mC4_orbitRotation.m8_Z & 0xFFFFFFF;
        pThis->mAC_orbitAcceleration.m8_Z = 0;
        pThis->mAC_orbitAcceleration.m4_Y = 0;
        pThis->mAC_orbitAcceleration.m0_X = 0;
    }
    stepAnimation(&pThis->m10_model);
}

// BTL_A3::06097c6c
static void sAstralPhantomTask_DrawOrbit(sAstralPhantomTask* pThis)
{
    pushCurrentMatrix();
    translateCurrentMatrix(&pThis->mA0_position);
    rotateCurrentMatrixYXZ(&pThis->m7C_rotation);
    scaleCurrentMatrixRow0(pThis->mC_parent->m88_scale);
    scaleCurrentMatrixRow1(pThis->mC_parent->m88_scale);
    scaleCurrentMatrixRow2(pThis->mC_parent->m88_scale);
    pThis->m10_model.m18_drawFunction(&pThis->m10_model);
    popMatrix();
    if (pThis->mC_parent->m0_phantoms[pThis->m101_index].m4_trailActive != 0)
    {
        laserBerserk_drawTrail(&pThis->m118_trail);
    }
    pThis->mE8_strikePosition = pThis->mA0_position;
}

// BTL_A3::06097cf2
static void sAstralPhantomTask_DrawStrike(sAstralPhantomTask* pThis)
{
    pushCurrentMatrix();
    translateCurrentMatrix(&pThis->mE8_strikePosition);
    rotateCurrentMatrixYXZ(&pThis->m7C_rotation);
    scaleCurrentMatrixRow0(pThis->mC_parent->m88_scale);
    scaleCurrentMatrixRow1(pThis->mC_parent->m88_scale);
    scaleCurrentMatrixRow2(pThis->mC_parent->m88_scale);
    pThis->m10_model.m18_drawFunction(&pThis->m10_model);
    popMatrix();
    if (pThis->mC_parent->m0_phantoms[pThis->m101_index].m4_trailActive != 0)
    {
        laserBerserk_drawTrail(&pThis->m118_trail);
    }
}

// BTL_A3::06097dc4
static void astralPhantom_updateGather(sAstralPhantomTask* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    pThis->mD0_orbitCenter = pDragon->m8_position;
    if (pThis->m102_subState == 0)
    {
        allocateNPC(pThis, 2);
        pThis->m0_fileBundle = dramAllocatorEnd[2].mC_fileBundle->m0_fileBundle;
        s_fileBundle* pBundle = pThis->m0_fileBundle;
        if (!init3DModelRawData(pThis, &pThis->m10_model, 0, pBundle, 4, pBundle->getAnimation(0x34),
            pBundle->getStaticPose(0x2C, pBundle->getModelHierarchy(4)->countNumberOfBones()), nullptr, nullptr))
        {
            pThis->mC_parent->mA0_destroy = 1;
            pThis->getTask()->markFinished();
            return;
        }
        s32 x = pDragon->m8_position.m0_X;
        s32 offsetX = MTH_Mul(randomNumber() >> 16, 0x14000);
        s32 y = pDragon->m8_position.m4_Y;
        s32 offsetY = MTH_Mul(randomNumber() >> 16, 0x28000);
        s32 z = pDragon->m8_position.m8_Z;
        pThis->m60_orbitRadius = 0xA000;
        pThis->mAC_orbitAcceleration = sVec3_FP(0, 0, 0);
        pThis->mB8_orbitVelocity = sVec3_FP(0, 0, 0);
        pThis->mC4_orbitRotation = sVec3_FP(0, 0, 0);
        pThis->m64_rotationAcceleration = sVec3_FP(0, 0, 0);
        pThis->m70_rotationVelocity = sVec3_FP(0, 0, 0);
        pThis->m7C_rotation = sVec3_FP(0, 0x8000000, 0);
        pThis->m88_acceleration = sVec3_FP(0, 0, 0);
        pThis->m94_velocity = sVec3_FP(0, 0, 0);
        pThis->mA0_position.m0_X = offsetX + x - 0xA000;
        pThis->mA0_position.m4_Y = offsetY + y;
        pThis->mA0_position.m8_Z = z + 0xC8000;
        pThis->m_DrawMethod = &sAstralPhantomTask_DrawOrbit;
        pThis->m106_timer = 0;
        s32 numSteps = MTH_Mul(randomNumber() >> 16, 8);
        for (s32 i = 0; i < numSteps; i++)
        {
            stepAnimation(&pThis->m10_model);
        }
        pThis->m102_subState++;
    }
    else if (pThis->m102_subState != 1)
    {
        return;
    }

    sVec3_FP targetRotation = pDragon->m14_rotation;
    targetRotation.m4_Y = (s32)targetRotation.m4_Y + 0x8000000;
    astralPhantom_updatePhysics(pThis, 0, targetRotation);
    pThis->m60_orbitRadius = 0xA000 + (s32)MTH_Mul(pThis->mC_parent->m88_scale, 0xA000);
    if (pThis->m106_timer++ == 0x5A)
    {
        pThis->mC_parent->m0_phantoms[pThis->m101_index].m0_ready = 1;
    }
}

// BTL_A3::0609809e
static void astralPhantom_updateAttack(sAstralPhantomTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    sAstralPhantomsTask* pParent = pThis->mC_parent;
    sAstralPhantom& phantom = pParent->m0_phantoms[pThis->m101_index];
    switch (pThis->m102_subState)
    {
    case 0:
        pThis->mF8_strikeSpeed = (s32)MTH_Mul(randomNumber() >> 16, -0x666) + 0xCCC;
        if (pParent->mA4_fullPower == 0)
        {
            pThis->mFC_waitDuration = (s32)MTH_Mul(randomNumber() >> 16, 0xE) + 1;
        }
        else
        {
            pThis->mFC_waitDuration = (s32)MTH_Mul(randomNumber() >> 16, 0x14) + 0x28;
        }
        if ((pParent->m6C_cameraPhantom == pThis->m101_index) && (getOverlayCameraData(pEngine).m_offset != 0))
        {
            sVec3_FP cameraOffset = readOverlayCameraOffset(pEngine, (s8)performModulo(4, (u8)pEngine->m22C_dragonCurrentQuadrant));
            if ((s32)MTH_Mul(cameraOffset.m0_X, cameraOffset.m0_X) + (s32)MTH_Mul(cameraOffset.m4_Y, cameraOffset.m4_Y) + (s32)MTH_Mul(cameraOffset.m8_Z, cameraOffset.m8_Z) > 0)
            {
                if (getBattleTypeId() == 1)
                {
                    cameraOffset.m4_Y = (s32)cameraOffset.m4_Y + 0x64000;
                    cameraOffset.m8_Z = (s32)cameraOffset.m8_Z - 0x1E000;
                }
                cameraOffset.m4_Y = (s32)cameraOffset.m4_Y + (s32)pEngine->mC_battleCenter.m4_Y;
                cameraOffset.m8_Z = (s32)cameraOffset.m8_Z + (s32)pEngine->mC_battleCenter.m8_Z;
                pParent->m70_cameraPosition.m0_X = (s32)cameraOffset.m0_X + (s32)pEngine->mC_battleCenter.m0_X;
                pParent->m70_cameraPosition.m4_Y = cameraOffset.m4_Y;
                pParent->m70_cameraPosition.m8_Z = cameraOffset.m8_Z;
                pParent->m7C_pCameraTarget = &pThis->mE8_strikePosition;
                pParent->m9C_hasCamera = 1;
                battleEngine_enableAttackCamera();
                battleEngine_setCurrentCameraPositionPointer(&pParent->m70_cameraPosition);
                battleEngine_setDesiredCameraPositionPointer(pParent->m7C_pCameraTarget);
                battleEngine_resetCameraInterpolation();
            }
        }
        pThis->m102_subState++;
        [[fallthrough]];
    case 1:
    {
        sVec3_FP toCenter = pEngine->mC_battleCenter - pDragon->m8_position;
        sVec2_FP lookAt;
        computeLookAt(toCenter, lookAt);
        sVec3_FP targetRotation(lookAt[0], (s32)lookAt[1] + 0x8000000, 0);
        s32 roll;
        if (pParent->mA4_fullPower == 0)
        {
            roll = 0;
        }
        else
        {
            if (phantom.m4_trailActive == 0)
            {
                pThis->m10C_trailHead = pThis->mA0_position;
                pThis->m4_vd1Allocation = dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation;
                laserBerserk_initTrailBuffer(&pThis->m118_trail, pThis, &pThis->m10C_trailHead, pThis->m4_vd1Allocation->m4_vdp1Memory, g_BTL_GenericData->getSaturnPtr(0x060adb24));
                phantom.m4_trailActive = 1;
            }
            roll = 0x71C71C;
        }
        astralPhantom_updatePhysics(pThis, roll, targetRotation);
        if (pThis->m106_timer++ > pThis->mFC_waitDuration)
        {
            pThis->mE8_strikePosition = pThis->mA0_position;
            pThis->m_DrawMethod = &sAstralPhantomTask_DrawStrike;
            pThis->m106_timer = 0;
            playSystemSoundEffect(0x11);
            pThis->m102_subState++;
        }
        break;
    }
    case 2:
        pThis->mF4_strikeProgress += pThis->mF8_strikeSpeed;
        if ((pThis->mF4_strikeProgress > 0x10000) && (phantom.m8_hitRegistered == 0))
        {
            phantom.m8_hitRegistered = 1;
            pParent->m90_hits[phantom.m20_targetIndex]++;
        }
        if (pThis->mF4_strikeProgress < 0x18001)
        {
            pThis->mD0_orbitCenter = pDragon->m8_position;
            sVec3_FP toCenter = pEngine->mC_battleCenter - pDragon->m8_position;
            sVec2_FP lookAt;
            computeLookAt(toCenter, lookAt);
            sVec3_FP targetRotation(lookAt[0], (s32)lookAt[1] + 0x8000000, 0);
            astralPhantom_updatePhysics(pThis, (pParent->mA4_fullPower == 0) ? 0 : 0x38E38E, targetRotation);
            s32 x = MTH_Mul(phantom.m14_targetPosition.m0_X - pThis->mA0_position.m0_X, pThis->mF4_strikeProgress);
            s32 y = MTH_Mul(phantom.m14_targetPosition.m4_Y - pThis->mA0_position.m4_Y, pThis->mF4_strikeProgress);
            s32 z = MTH_Mul(phantom.m14_targetPosition.m8_Z - pThis->mA0_position.m8_Z, pThis->mF4_strikeProgress);
            pThis->mE8_strikePosition.m0_X = pThis->mA0_position.m0_X + x;
            pThis->mE8_strikePosition.m4_Y = pThis->mA0_position.m4_Y + y;
            pThis->mE8_strikePosition.m8_Z = pThis->mA0_position.m8_Z + z;
            break;
        }
        phantom.mC_attackDone = 1;
        {
            s32 x = MTH_Mul(phantom.m14_targetPosition.m0_X - pDragon->m8_position.m0_X, pThis->mF4_strikeProgress);
            s32 y = MTH_Mul(phantom.m14_targetPosition.m4_Y - pDragon->m8_position.m4_Y, pThis->mF4_strikeProgress);
            s32 z = MTH_Mul(phantom.m14_targetPosition.m8_Z - pDragon->m8_position.m8_Z, pThis->mF4_strikeProgress);
            pThis->mD0_orbitCenter.m0_X = pDragon->m8_position.m0_X + x;
            pThis->mD0_orbitCenter.m4_Y = pDragon->m8_position.m4_Y + y;
            pThis->mD0_orbitCenter.m8_Z = pDragon->m8_position.m8_Z + z;
        }
        pThis->mA0_position = pThis->mE8_strikePosition;
        pThis->m_DrawMethod = &sAstralPhantomTask_DrawOrbit;
        pThis->m102_subState++;
        break;
    case 3:
        pThis->mD0_orbitCenter += pEngine->m1A0_battleAutoScrollDelta;
        astralPhantom_updatePhysics(pThis, 0, sVec3_FP(0, 0, 0));
        break;
    default:
        break;
    }
}

// BTL_A3::06098a0a
static void astralPhantom_updateVanish(sAstralPhantomTask* pThis)
{
    sAstralPhantom& phantom = pThis->mC_parent->m0_phantoms[pThis->m101_index];
    if (pThis->m102_subState == 0)
    {
        pThis->m102_subState++;
    }
    else if (pThis->m102_subState != 1)
    {
        goto trail;
    }
    pThis->mD0_orbitCenter.m0_X = (s32)pThis->mD0_orbitCenter.m0_X + (s32)MTH_Mul(randomNumber() >> 16, 0x2000) - 0x1000;
    pThis->mD0_orbitCenter.m4_Y = (s32)pThis->mD0_orbitCenter.m4_Y + (s32)MTH_Mul(randomNumber() >> 16, 0x1000) + 0x1800;
    pThis->mD0_orbitCenter.m8_Z = (s32)pThis->mD0_orbitCenter.m8_Z + 0x8000;
    astralPhantom_updatePhysics(pThis, 0, sVec3_FP(0, 0, 0));
    if (pThis->m106_timer++ > 0x42)
    {
        phantom.m10_finished = 1;
        pThis->getTask()->markFinished();
    }
trail:
    if (phantom.m4_trailActive != 0)
    {
        pThis->m118_trail.mC_growthStep = 1;
    }
}

// BTL_A3::06099178
static void astralPhantom_emitParticles(sAstralPhantomTask* pThis)
{
    static const quadColor particleColors[3] = { // BTL_A3::060ad850
        { 0xD3FE, 0xD3FE, 0xD3FE, 0xD3FE },
        { 0xFFEA, 0xFFEA, 0xFFEA, 0xFFEA },
        { 0xE7F9, 0xE7F9, 0xE7F9, 0xE7F9 },
    };
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    for (s32 i = 0; i < 3; i++)
    {
        sVec3_FP position;
        s32 radius = MTH_Mul(randomNumber() >> 16, 0x1800);
        s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        position.m4_Y = MTH_Mul(getSin((u32)angle >> 16), radius);
        radius = MTH_Mul(randomNumber() >> 16, 0x1800);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 horizontal = MTH_Mul(getCos((u32)angle >> 16), radius);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        position.m8_Z = MTH_Mul(getSin((u32)angle >> 16), horizontal);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        position.m0_X = MTH_Mul(getCos((u32)angle >> 16), horizontal);
        position.m4_Y = 0;
        position.m0_X = MTH_Mul(position.m0_X, pThis->mC_parent->m88_scale + 0x8000);
        position.m4_Y = MTH_Mul(position.m4_Y, pThis->mC_parent->m88_scale + 0x8000);
        position.m8_Z = MTH_Mul(position.m8_Z, pThis->mC_parent->m88_scale + 0x8000);
        position += pThis->mE8_strikePosition;

        sVec3_FP velocity;
        radius = MTH_Mul(randomNumber() >> 16, 0x1400);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        velocity.m4_Y = MTH_Mul(getSin((u32)angle >> 16), radius);
        radius = MTH_Mul(randomNumber() >> 16, 0x1400);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        horizontal = MTH_Mul(getCos((u32)angle >> 16), radius);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        velocity.m8_Z = MTH_Mul(getSin((u32)angle >> 16), horizontal);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        velocity.m0_X = MTH_Mul(getCos((u32)angle >> 16), horizontal);
        velocity.m4_Y = 0;
        velocity.m0_X = MTH_Mul(velocity.m0_X, pThis->mC_parent->m88_scale);
        velocity.m4_Y = MTH_Mul(velocity.m4_Y, pThis->mC_parent->m88_scale);
        velocity.m8_Z = MTH_Mul(velocity.m8_Z, pThis->mC_parent->m88_scale);
        velocity += pEngine->m1A0_battleAutoScrollDelta;

        sVec3_FP acceleration(0, -0x66, 0);
        createParticleEffect(dramAllocatorEnd[0].mC_fileBundle, &BTL_GenericData::m_0x60af4a0_animatedQuad, &position, &velocity, &acceleration, 0x4000, &particleColors[i], 4);
    }
}

// BTL_A3::06097a72
static void sAstralPhantomTask_Update(sAstralPhantomTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sAstralPhantomsTask* pParent = pThis->mC_parent;
    sAstralPhantom& phantom = pParent->m0_phantoms[pThis->m101_index];
    if (phantom.m22_state != pThis->m100_previousState)
    {
        pThis->m102_subState = 0;
        pThis->m106_timer = 0;
    }
    if ((pParent->m9C_hasCamera != 0) && (pParent->m6C_cameraPhantom == pThis->m101_index))
    {
        pParent->m70_cameraPosition += pEngine->m1A0_battleAutoScrollDelta;
    }
    switch (phantom.m22_state)
    {
    case 1:
        astralPhantom_updateGather(pThis);
        break;
    case 2:
        astralPhantom_updateAttack(pThis);
        break;
    case 3:
        astralPhantom_updateVanish(pThis);
        break;
    default:
        break;
    }
    pThis->m100_previousState = phantom.m22_state;
    if (phantom.m0_ready != 0)
    {
        battleEngineSub1_UpdateSub2(&pThis->m10C_trailHead, pThis->mE8_strikePosition, sVec3_FP(0, 0x3000, 0), pThis->m7C_rotation);
        astralPhantom_emitParticles(pThis);
    }
    if (phantom.m4_trailActive != 0)
    {
        laserBerserk_pushTrailSegment(&pThis->m118_trail, &pThis->m10C_trailHead);
    }
}

// BTL_A3::06097d64
static void sAstralPhantomTask_Delete(sAstralPhantomTask* pThis)
{
    if ((pThis->mC_parent->m6C_cameraPhantom == pThis->m101_index) && (pThis->mC_parent->m9C_hasCamera != 0))
    {
        battleEngine_restoreCameraAfterEnemyAttack();
        pThis->mC_parent->m9C_hasCamera = 0;
    }
}

// BTL_A3::06097a18
static void astralPhantom_clear(sAstralPhantom* pPhantom)
{
    pPhantom->m0_ready = 0;
    pPhantom->m4_trailActive = 0;
    pPhantom->m8_hitRegistered = 0;
    pPhantom->mC_attackDone = 0;
    pPhantom->m10_finished = 0;
    pPhantom->m22_state = 0;
}

// BTL_A3::06097a34
static void astralPhantom_create(sAstralPhantomsTask* pParent, u8 index)
{
    static const sAstralPhantomTask::TypedTaskDefinition definition = {
        nullptr,
        &sAstralPhantomTask_Update,
        nullptr,
        &sAstralPhantomTask_Delete,
    };
    sAstralPhantomTask* pNewTask = createSubTask<sAstralPhantomTask>(pParent, &definition);
    if (pNewTask == nullptr)
    {
        return;
    }
    pNewTask->mC_parent = pParent;
    pNewTask->m100_previousState = 0;
    pNewTask->m101_index = index;
    pNewTask->m104_kickTimer = 0;
    pNewTask->mF4_strikeProgress = 0;
}

// BTL_A3::06097988
static void sAstralPhantomsTask_Delete(sAstralPhantomsTask* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    if (pThis->m98_setAttackFinished != 0)
    {
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
    }
    if (pThis->m9C_hasCamera != 0)
    {
        battleEngine_restoreCameraAfterEnemyAttack();
    }
    if ((pDragon->m1C0_statusModifiers & 0x400) != 0)
    {
        pDragon->m1C0_statusModifiers &= ~0x400;
    }
    pDragon->m1EC_shieldDuration = 0;
}

// BTL_A3::06097098
static void sAstralPhantomsTask_Update(sAstralPhantomsTask* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    s32 readyCount = 0;

    pThis->m82_frameCounter++;
    if (pThis->mA0_destroy != 0)
    {
        pThis->getTask()->markFinished();
    }

    switch (pThis->m85_state)
    {
    case 0:
        for (s32 i = 0; i < 3; i++)
        {
            pThis->m0_phantoms[i].m22_state = 1;
        }
        pThis->m85_state++;
        [[fallthrough]];
    case 1:
        for (s32 i = 0; i < 3; i++)
        {
            if (pThis->m0_phantoms[i].m0_ready != 0)
            {
                readyCount++;
            }
        }
        if ((readyCount != 3) || (pThis->m98_setAttackFinished == 0))
        {
            goto epilogue;
        }
        pEngine->m188_flags.m100_attackAnimationFinished = 1;
        pThis->m98_setAttackFinished = 0;
        pThis->m85_state++;
        [[fallthrough]];
    case 2:
        if ((pDragon->m1C0_statusModifiers & 0x400) == 0)
        {
            for (s32 i = 0; i < 3; i++)
            {
                pThis->m0_phantoms[i].m22_state = 3;
                pThis->m85_state = 6;
            }
            goto epilogue;
        }
        if (battleEngine_isPlayerTurnActive() == 0)
        {
            if (pThis->m88_scale < 0x14000)
            {
                pThis->m88_scale += 0x106;
                pThis->m80_power += 3;
            }
            else
            {
                pThis->mA4_fullPower = 1;
            }
        }
        if (pDragon->m8C.m50_flags & 0x80000)
        {
            pThis->m94_attackDetected = 1;
        }
        if ((pThis->m94_attackDetected == 0) || !battleEngine_isBattleIntroFinished())
        {
            goto epilogue;
        }
        pThis->m94_attackDetected = 0;
        pThis->m98_setAttackFinished = 1;
        battleEngine_SetBattleMode(m5);
        pThis->m85_state++;
        [[fallthrough]];
    case 3:
    {
        for (s32 i = 0; i < 3; i++)
        {
            pThis->m0_phantoms[i].m22_state = 2;
        }
        if (pTargetSystem->m20A_numSelectableEnemies != 0)
        {
            pThis->m8C_targets = (s32*)allocateHeapForTask(pThis, pTargetSystem->m20A_numSelectableEnemies * sizeof(s32));
            pThis->m90_hits = (u8*)allocateHeapForTask(pThis, pTargetSystem->m20A_numSelectableEnemies);
        }
        if ((pThis->m8C_targets == nullptr) || (pThis->m90_hits == nullptr) || (pTargetSystem->m20A_numSelectableEnemies == 0))
        {
            for (s32 i = 0; i < 3; i++)
            {
                pThis->m0_phantoms[i].m22_state = 3;
            }
        }
        else
        {
            s32 numValid = 0;
            s32 remaining = pTargetSystem->m20A_numSelectableEnemies;
            for (s32 i = 0; i < pTargetSystem->m20A_numSelectableEnemies; i++)
            {
                pThis->m8C_targets[i] = i;
                pThis->m90_hits[i] = 0;
            }
            do
            {
                while (true)
                {
                    sBattleTargetable* pTargetable = pTargetSystem->m0_enemyTargetables[pThis->m8C_targets[numValid]]->m4_targetable;
                    if ((pTargetable != nullptr) && ((pTargetable->m50_flags & 0x140003) == 0))
                    {
                        break;
                    }
                    remaining--;
                    if (remaining <= numValid)
                    {
                        goto compacted;
                    }
                    s32 temp = pThis->m8C_targets[numValid];
                    pThis->m8C_targets[numValid] = pThis->m8C_targets[remaining];
                    pThis->m8C_targets[remaining] = temp;
                }
                numValid++;
            } while (numValid < remaining);
        compacted:
            if (numValid == 0)
            {
                for (s32 i = 0; i < 3; i++)
                {
                    pThis->m0_phantoms[i].m22_state = 3;
                }
            }
            else
            {
                for (s32 i = 0; i < numValid; i++)
                {
                    s32 j = i + (s32)MTH_Mul(randomNumber() >> 16, numValid - i);
                    s32 temp = pThis->m8C_targets[i];
                    pThis->m8C_targets[i] = pThis->m8C_targets[j];
                    pThis->m8C_targets[j] = temp;
                }
                for (s32 i = 0; i < 3; i++)
                {
                    sAstralPhantom& phantom = pThis->m0_phantoms[i];
                    phantom.m20_targetIndex = (u16)pThis->m8C_targets[performModulo(numValid, i)];
                    sBattleTargetable* pTargetable = pTargetSystem->m0_enemyTargetables[phantom.m20_targetIndex]->m4_targetable;
                    phantom.m14_targetPosition.m0_X = getBattleTargetablePosition(*pTargetable)->m0_X;
                    phantom.m14_targetPosition.m4_Y = getBattleTargetablePosition(*pTargetable)->m4_Y;
                    phantom.m14_targetPosition.m8_Z = getBattleTargetablePosition(*pTargetable)->m8_Z;
                }
            }
        }
        pThis->m85_state++;
    }
        [[fallthrough]];
    case 4:
        for (s32 i = 0; i < pTargetSystem->m20A_numSelectableEnemies; i++)
        {
            if (pThis->m90_hits[i] != 0)
            {
                sBattleTargetable* pTargetable = pTargetSystem->m0_enemyTargetables[i]->m4_targetable;
                if ((pTargetable != nullptr) && ((pTargetable->m50_flags & 0x140003) == 0))
                {
                    u16 power = (pThis->mA4_fullPower == 0) ? (u16)(pThis->m80_power >> 1) : pThis->m80_power;
                    s16 damage = phantomSlasher_getBaseDamage(power * pThis->m90_hits[i]);
                    damage = computeResistanceDamage(pTargetable, damage, 2);
                    sVec3_FP direction;
                    direction.m0_X = getBattleTargetablePosition(*pTargetable)->m0_X - pDragon->m8_position.m0_X;
                    direction.m4_Y = getBattleTargetablePosition(*pTargetable)->m4_Y - pDragon->m8_position.m4_Y;
                    direction.m8_Z = getBattleTargetablePosition(*pTargetable)->m8_Z - pDragon->m8_position.m8_Z;
                    applyDamageToEnnemy(pTargetable, damage, getBattleTargetablePosition(*pTargetable), 3, direction, 0x2000);
                }
                pThis->m90_hits[i] = 0;
            }
        }
        for (s32 i = 0; i < 3; i++)
        {
            sAstralPhantom& phantom = pThis->m0_phantoms[i];
            sBattleTargetable* pTargetable = pTargetSystem->m0_enemyTargetables[phantom.m20_targetIndex]->m4_targetable;
            if (phantom.mC_attackDone != 0)
            {
                phantom.m22_state = 3;
            }
            if ((pTargetable == nullptr) || ((pTargetable->m50_flags & 0x140003) != 0))
            {
                phantom.m14_targetPosition += pEngine->m1A0_battleAutoScrollDelta;
            }
            else
            {
                phantom.m14_targetPosition.m0_X = getBattleTargetablePosition(*pTargetable)->m0_X;
                phantom.m14_targetPosition.m4_Y = getBattleTargetablePosition(*pTargetable)->m4_Y;
                phantom.m14_targetPosition.m8_Z = getBattleTargetablePosition(*pTargetable)->m8_Z;
            }
        }
        if (readyCount == 3)
        {
            pThis->getTask()->markFinished();
        }
        break;
    default:
        break;
    }

epilogue:
    s32 finishedCount = 0;
    for (s32 i = 0; i < 3; i++)
    {
        if (pThis->m0_phantoms[i].m10_finished != 0)
        {
            finishedCount++;
        }
    }
    if (finishedCount == 3)
    {
        pThis->getTask()->markFinished();
    }
}

// BTL_A3::06096f8c
void berserk_createAstralPhantomsShield(s_battleEngine* pThis)
{
    static const sAstralPhantomsTask::TypedTaskDefinition definition = {
        nullptr,
        &sAstralPhantomsTask_Update,
        nullptr,
        &sAstralPhantomsTask_Delete,
    };

    sAstralPhantomsTask* pNewTask = createSubTask<sAstralPhantomsTask>(pThis, &definition);
    if (pNewTask == nullptr)
    {
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
        return;
    }
    pNewTask->m86 = 0;
    pNewTask->m80_power = 0;
    pNewTask->m85_state = 0;
    pNewTask->m88_scale = 0x1999;
    pNewTask->m6C_cameraPhantom = (u8)(s32)MTH_Mul(randomNumber() >> 16, 3);
    pNewTask->m94_attackDetected = 0;
    pNewTask->m98_setAttackFinished = 0;
    pNewTask->m9C_hasCamera = 0;
    pNewTask->mA0_destroy = 0;
    pNewTask->mA4_fullPower = 0;
    for (s32 i = 0; i < 3; i++)
    {
        astralPhantom_clear(&pNewTask->m0_phantoms[i]);
        astralPhantom_create(pNewTask, i);
    }
    pNewTask->m98_setAttackFinished = 1;
    playSystemSoundEffect(0xC);
}
