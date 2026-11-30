#include "PDS.h"
#include "berserkEffects.h"
#include "BTL_A3/BTL_A3_UrchinFormation.h"
#include "particleEffect.h"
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
#include "menu_dragonMorph.h"
#include "kernel/fileBundle.h"
#include "kernel/vdp1AnimatedQuad.h"
#include "kernel/vdp1Allocator.h"
#include "homingLaser.h"
#include "kernel/graphicalObject.h"
#include "kernel/rayDisplay.h"
#include "battleDebug.h"

//=============================================================================
// Shared helpers used by all berserk effect files
//=============================================================================

// BTL_A3::060a2fc8 - inner camera orbit computation
// param_1 = output position, param_2 = 28-bit angle, param_3 = per-quadrant altitude array
void berserkCameraOrbitInner(sVec3_FP* pOut, u32 angle, s32* pPerQuadrantAltitude)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;

    angle = angle & 0xFFFFFFF;
    u8 cosSpeedIdx;
    u8 sinSpeedIdx;
    s32 quadrantIdx;
    if (angle < 0x4000000)
    {
        cosSpeedIdx = 0; sinSpeedIdx = 1; quadrantIdx = 0;
    }
    else if (angle < 0x8000000)
    {
        cosSpeedIdx = 2; sinSpeedIdx = 1; quadrantIdx = 1;
    }
    else if (angle < 0xC000000)
    {
        cosSpeedIdx = 2; sinSpeedIdx = 3; quadrantIdx = 2;
    }
    else
    {
        cosSpeedIdx = 0; sinSpeedIdx = 3; quadrantIdx = 3;
    }

    s16 angleIdx = (s16)(angle >> 16);

    // X = sin(angle) * speed[sinSpeedIdx] + battleCenter.X
    s32 sinResult = MTH_Mul(getSin(angleIdx), pEngine->m45C_perQuadrantDragonSpeed[sinSpeedIdx]);
    (*pOut)[0] = fixedPoint(sinResult + (s32)pEngine->mC_battleCenter[0]);

    // Z = cos(angle) * speed[cosSpeedIdx] + battleCenter.Z
    s32 cosResult = MTH_Mul(getCos(angleIdx), pEngine->m45C_perQuadrantDragonSpeed[cosSpeedIdx]);
    (*pOut)[2] = fixedPoint(cosResult + (s32)pEngine->mC_battleCenter[2]);

    // Y = perQuadrantAltitude[quadrantIdx] * adjustedAngle + dragonAltitude + cameraMaxAltitude
    u32 adjustedAngle = angle;
    switch (quadrantIdx)
    {
    case 1: adjustedAngle = angle + 0xFC000000; break;
    case 2: adjustedAngle = angle + 0xF8000000; break;
    case 3: adjustedAngle = angle + 0xF4000000; break;
    default: break;
    }

    s32 yResult = MTH_Mul(pPerQuadrantAltitude[quadrantIdx], fixedPoint(adjustedAngle));
    (*pOut)[1] = fixedPoint(yResult + pEngine->m364_perQuadrantDragonAltitude[quadrantIdx]
        + pTargetSystem->m204_cameraMaxAltitude);
}

// BTL_A3::060a3120 - quadrant-based camera orbit wrapper
void berserkCameraOrbit(sVec3_FP* pOut, s32 rotAngle, s32* pPerQuadrantAltitude)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    s8 quadrant = pEngine->m22C_dragonCurrentQuadrant;
    s32 baseAngle;
    switch (quadrant)
    {
    case 0: baseAngle = 0; break;
    case 1: baseAngle = 0x4000000; break;
    case 2: baseAngle = 0x8000000; break;
    case 3: baseAngle = 0xC000000; break;
    default: baseAngle = rotAngle; break;
    }
    berserkCameraOrbitInner(pOut, baseAngle + rotAngle, pPerQuadrantAltitude);
}

// Helper: read camera data from overlay battle data table
// Pattern: overlayBattledata[subBattleId * 0x20 + 0x1C] gives base pointer,
// then index by (quadrantOrIndex * 0xC) + componentOffset within a subBattleId * 0x60 block
sSaturnPtr getOverlayCameraData(s_battleEngine* pEngine)
{
    s8 subBattleId = pEngine->m3B0_subBattleId;
    return readSaturnEA(pEngine->m3A8_overlayBattledata + subBattleId * 0x20 + 0x1C);
}

sVec3_FP readOverlayCameraOffset(s_battleEngine* pEngine, s8 quadrant)
{
    sSaturnPtr base = getOverlayCameraData(pEngine);
    if (base.m_offset == 0) return sVec3_FP();
    s8 subBattleId = pEngine->m3B0_subBattleId;
    s32 offset = subBattleId * 0x60 + quadrant * 0xC;
    return sVec3_FP(readSaturnS32(base + offset), readSaturnS32(base + offset + 4), readSaturnS32(base + offset + 8));
}

// Offset 0x30 in the sub-battle camera block (used for onslaught camera lerp target)
sVec3_FP readOverlayCameraOffset2(s_battleEngine* pEngine)
{
    sSaturnPtr base = getOverlayCameraData(pEngine);
    if (base.m_offset == 0) return sVec3_FP();
    s8 subBattleId = pEngine->m3B0_subBattleId;
    s32 offset = subBattleId * 0x60 + 0x30;
    return sVec3_FP(readSaturnS32(base + offset), readSaturnS32(base + offset + 4), readSaturnS32(base + offset + 8));
}

//=============================================================================
// Shared: hit flash fade task (BTL_A3::060a31a2 / 060a3200)
//=============================================================================

struct sBerserkFadeTask : public s_workAreaTemplate<sBerserkFadeTask>
{
    u16 m0_color1;
    u16 m2_color2;
    u16 m4_duration1;
    u16 m6_color3;
    u16 m8_color4;
    u16 mA_duration2;
    s8 mC_state;
    u8 mD_pad;
    s16 mE_clofsl;
    // size 0x10
};

// BTL_A3::060a3200
static void sBerserkFadeTask_Update(sBerserkFadeTask* pThis)
{
    if (pThis->mC_state == 0)
    {
        g_fadeControls.m_4D = 0;
        if ((s8)g_fadeControls.m_4C < 1)
        {
            vdp2Controls.m20_registers[0].m112_CLOFSL = pThis->mE_clofsl;
            vdp2Controls.m20_registers[1].m112_CLOFSL = vdp2Controls.m20_registers[0].m112_CLOFSL;
        }
        fadePalette(&g_fadeControls.m0_fade0, pThis->m0_color1, pThis->m2_color2, pThis->m4_duration1);
        g_fadeControls.m_4D = 5;
        pThis->mC_state++;
    }
    else if (pThis->mC_state == 1 && g_fadeControls.m0_fade0.m20_stopped != 0)
    {
        g_fadeControls.m_4D = 0;
        if ((s8)g_fadeControls.m_4C < 1)
        {
            vdp2Controls.m20_registers[0].m112_CLOFSL = pThis->mE_clofsl;
            vdp2Controls.m20_registers[1].m112_CLOFSL = vdp2Controls.m20_registers[0].m112_CLOFSL;
        }
        fadePalette(&g_fadeControls.m0_fade0, pThis->m6_color3, pThis->m8_color4, pThis->mA_duration2);
        g_fadeControls.m_4D = 5;
        pThis->getTask()->markFinished();
    }
}

// BTL_A3::060a31a2
void berserk_createHitFlashFade(p_workArea pParent, s16 clofsl, u16 color1, u16 color2, u16 duration1, u16 color3, u16 color4, u16 duration2)
{
    static const sBerserkFadeTask::TypedTaskDefinition definition = {
        nullptr,
        &sBerserkFadeTask_Update,
        nullptr,
        nullptr,
    };

    sBerserkFadeTask* pTask = createSiblingTask<sBerserkFadeTask>(pParent, &definition);
    if (pTask == nullptr) return;
    pTask->m0_color1 = color1;
    pTask->m2_color2 = color2;
    pTask->m4_duration1 = duration1;
    pTask->m6_color3 = color3;
    pTask->m8_color4 = color4;
    pTask->mA_duration2 = duration2;
    pTask->mE_clofsl = clofsl;
    pTask->mC_state = 0;
}

// Helper: sign-extend 28-bit angle to 32-bit
s32 signExtend28(s32 v)
{
    if ((v & 0x8000000) == 0)
        return v & 0xFFFFFFF;
    else
        return v | (s32)0xF0000000;
}

// Helper: extract integer byte from fixedPoint for RGB packing
u8 fpToColorByte(fixedPoint v)
{
    return (u8)(((u32)(s32)v >> 16) & 0xFF);
}

// 060073f8 - scale base damage by dragon SPR stat
// formula: baseDamage * (dragonSpr/200 * 0.4 + 0.8)
s16 computeSprScaledDamage(s16 baseDamage)
{
    fixedPoint sprRatio = FP_Div((s32)(s16)mainGameState.gameStats.mC2_dragonSpr, fixedPoint(200));
    fixedPoint multiplier = MTH_Mul(fixedPoint(0x6666), sprRatio); // 0.4 * ratio
    fixedPoint result = MTH_Mul(fixedPoint((s32)baseDamage << 16), multiplier + fixedPoint(0xCCCC)); // * (0.4*ratio + 0.8)
    return (s16)(((s32)result + 0x8000) >> 16);
}

// 06042e3c
static const s16 berserkHealAmountTable[3][2] = {
    { 0xAA, 0x190 },
    { 0xAB, 0x384 },
    { 0xAC, 0x4E20 },
};

// 06007432
s16 berserkLookupHealAmount(s16 berserkId)
{
    const s16* pEntry = berserkHealAmountTable[0];
    for (int i = 3; i != 0; i--)
    {
        if (berserkId == pEntry[0])
        {
            return computeSprScaledDamage(pEntry[1]);
        }
        pEntry += 2;
    }
    return 0;
}

// BTL_A3::0608d7f0 - compute berserk base damage scaled by SPR
s16 phantomSlasher_getBaseDamage(s16 baseDamage)
{
    return computeSprScaledDamage(baseDamage);
}

// BTL_A3::060a2e78
s32 battleTypeId_match(u16 battleId, u8 category)
{
    if (gBattleManager->m4_previousBattleOverlayId == (s16)category && (s32)(s16)gBattleManager->m8_previousSubBattleId == (u32)battleId)
    {
        return 1;
    }
    return 0;
}

// BTL_A3::060a2eb6 - get current battle type ID
// Table at 060b1884: 14 entries of {u8 typeId, pad, u16 battleId(BE), u8 category, pad}
static const u8 battleTypeTable[] = {
    0x00, 0x00, 0x00, 0x0A, 0x00, 0x00,
    0x01, 0x00, 0x00, 0x10, 0x01, 0x00,
    0x02, 0x00, 0x00, 0x11, 0x01, 0x00,
    0x03, 0x00, 0x00, 0x06, 0x02, 0x00,
    0x04, 0x00, 0x00, 0x16, 0x05, 0x00,
    0x05, 0x00, 0x00, 0x04, 0x08, 0x00,
    0x06, 0x00, 0x00, 0x05, 0x08, 0x00,
    0x07, 0x00, 0x00, 0x05, 0x09, 0x00,
    0x08, 0x00, 0x00, 0x0F, 0x0B, 0x00,
    0x09, 0x00, 0x00, 0x00, 0x0D, 0x00,
    0x0A, 0x00, 0x00, 0x01, 0x0D, 0x00,
    0x0B, 0x00, 0x00, 0x02, 0x0D, 0x00,
    0x0C, 0x00, 0x00, 0x03, 0x0D, 0x00,
    0x0D, 0x00, 0x00, 0x04, 0x0D, 0x00,
};

s8 getBattleTypeId()
{
    const u8* p = battleTypeTable;
    for (s32 i = 0; i < 14; i++)
    {
        u16 battleId = READ_BE_U16(p + 2);
        u8 category = p[4];
        if (battleTypeId_match(battleId, category) == 1)
        {
            return (s8)p[0];
        }
        p += 6;
    }
    return 0xE;
}

// BTL_A3::060a2efc - random spherical offset for bolt scatter
sVec3_FP randomSphericalOffset(s32 maxRadius)
{
    u32 rnd1 = randomNumber();
    s32 r = MTH_Mul(rnd1 >> 16, fixedPoint(maxRadius));
    u32 rnd2 = randomNumber();
    s32 angle1 = MTH_Mul(rnd2 >> 16, fixedPoint(0x10000000));
    s32 sinR = MTH_Mul(getSin(((u32)angle1 >> 16) & 0xFFF), r);

    u32 rnd3 = randomNumber();
    s32 r2 = MTH_Mul(rnd3 >> 16, fixedPoint(maxRadius));
    u32 rnd4 = randomNumber();
    s32 angle2 = MTH_Mul(rnd4 >> 16, fixedPoint(0x10000000));
    s32 cosR = MTH_Mul(getCos(((u32)angle2 >> 16) & 0xFFF), r2);

    u32 rnd5 = randomNumber();
    s32 angle3 = MTH_Mul(rnd5 >> 16, fixedPoint(0x10000000));
    s32 sinCos = MTH_Mul(getSin(((u32)angle3 >> 16) & 0xFFF), cosR);
    u32 rnd6 = randomNumber();
    s32 angle4 = MTH_Mul(rnd6 >> 16, fixedPoint(0x10000000));
    s32 cosCos = MTH_Mul(getCos(((u32)angle4 >> 16) & 0xFFF), cosR);

    return sVec3_FP(fixedPoint(cosCos), fixedPoint(sinR), fixedPoint(sinCos));
}

// BTL_A3::060a2efc - init per-quadrant camera altitude deltas
// Each entry = (altitude[nextQuadrant] - altitude[thisQuadrant]) / 0x4000000
void initPerQuadrantCameraAltitude(s32* pOut)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    for (u32 i = 0; i < 4; i++)
    {
        s32 current = pEngine->m364_perQuadrantDragonAltitude[i];
        s32 next = pEngine->m364_perQuadrantDragonAltitude[(i + 1) & 3];
        pOut[i] = FP_Div(next - current, fixedPoint(0x4000000));
    }
}

struct sOrbitalPoint
{
    sVec3_FP m0_acceleration;
    sVec3_FP mC_velocity;
    sVec3_FP m18_rotation;
    // size 0x24
};

struct sOrbitalParticle
{
    sVec3_FP m0_acceleration;
    sVec3_FP mC_velocity;
    sVec3_FP m18_position;
    sAnimatedQuad m24_quad;
    s32 m2C_yVelocity;
    s32 m30_orbitalIndex;
    u16 m34_startFrame;
    u16 m36_state;
    // size 0x38
};

struct sHealVisualEffectTask : public s_workAreaTemplate<sHealVisualEffectTask>
{
    sOrbitalParticle* mC_particles;
    sOrbitalPoint* m10_orbitalPoints;
    sSaturnPtr m14_effectData;
    sVec3_FP* m18_pPosition;
    s32 m1C_radius;
    s32 m20_numOrbitalPoints;
    s32 m24_numParticles;
    u16 m2C_frameCounter;
    s32 m30;
    s32 m34_finishAttack;
    // size 0x38
};

// BTL_A3::0608d5a0
static void impactParticle_init(sOrbitalParticle* pThis, s32 numOrbitalPoints)
{
    pThis->m0_acceleration = sVec3_FP(0, 0, 0);
    pThis->mC_velocity = sVec3_FP(0, 0, 0);
    pThis->m18_position = sVec3_FP(0, 0, 0);
    pThis->m30_orbitalIndex = MTH_Mul(randomNumber() >> 16, numOrbitalPoints - 1);
    pThis->m34_startFrame = (u16)MTH_Mul(randomNumber() >> 16, 0x32);
    pThis->m2C_yVelocity = -0x28 - MTH_Mul(randomNumber() >> 16, 0xA4);
    pThis->m36_state = 0;
}

// BTL_A3::0608d60c
static void impactParticle_update(sOrbitalParticle* pThis)
{
    if (pThis->m36_state == 1)
    {
        pThis->m0_acceleration.m0_X += MTH_Mul(-pThis->m18_position.m0_X, -0x28F);
        pThis->m0_acceleration.m4_Y += MTH_Mul(-pThis->m18_position.m4_Y, -0x28F);
        pThis->m0_acceleration.m8_Z += MTH_Mul(-pThis->m18_position.m8_Z, -0x28F);
        pThis->mC_velocity += pThis->m0_acceleration;
        sVec3_FP drag;
        drag.m0_X = MTH_Mul(pThis->mC_velocity.m0_X, 0xCCC);
        drag.m4_Y = MTH_Mul(pThis->mC_velocity.m4_Y, 0xCCC);
        drag.m8_Z = MTH_Mul(pThis->mC_velocity.m8_Z, 0xCCC);
        pThis->mC_velocity -= drag;
        pThis->m18_position += pThis->mC_velocity;
        pThis->m0_acceleration = sVec3_FP(0, 0, 0);
    }
    sGunShotTask_UpdateSub4(&pThis->m24_quad);
}

// BTL_A3::0608cd6c
static void sHealVisualEffectTask_Update(sHealVisualEffectTask* pThis)
{
    pThis->m2C_frameCounter++;
    if (pThis->m2C_frameCounter < 0x46)
    {
        s32 last = pThis->m20_numOrbitalPoints - 1;
        for (s32 i = 0; i < pThis->m20_numOrbitalPoints; i++)
        {
            sOrbitalPoint& point = pThis->m10_orbitalPoints[i];
            sOrbitalPoint& previous = (i == 0) ? pThis->m10_orbitalPoints[last] : pThis->m10_orbitalPoints[i - 1];
            sVec3_FP delta;
            delta.m0_X = MTH_Mul(signExtend28(previous.m18_rotation.m0_X - point.m18_rotation.m0_X), 0x28F);
            delta.m4_Y = MTH_Mul(signExtend28(previous.m18_rotation.m4_Y - point.m18_rotation.m4_Y), 0x28F);
            delta.m8_Z = MTH_Mul(signExtend28(previous.m18_rotation.m8_Z - point.m18_rotation.m8_Z), 0x28F);
            point.m0_acceleration += delta;

            sOrbitalPoint& next = (i == last) ? pThis->m10_orbitalPoints[0] : pThis->m10_orbitalPoints[i + 1];
            delta.m0_X = MTH_Mul(signExtend28(next.m18_rotation.m0_X - point.m18_rotation.m0_X), 0x28F);
            delta.m4_Y = MTH_Mul(signExtend28(next.m18_rotation.m4_Y - point.m18_rotation.m4_Y), 0x28F);
            delta.m8_Z = MTH_Mul(signExtend28(next.m18_rotation.m8_Z - point.m18_rotation.m8_Z), 0x28F);
            point.m0_acceleration += delta;

            if ((randomNumber() & 0x1F) == 0)
            {
                s32 radius1 = MTH_Mul(randomNumber() >> 16, 0x12345);
                s32 angle1 = MTH_Mul(randomNumber() >> 16, 0x10000000);
                s32 jitterY = MTH_Mul(getSin(((u32)angle1 >> 16) & 0xFFF), radius1);
                s32 radius2 = MTH_Mul(randomNumber() >> 16, 0x12345);
                s32 angle2 = MTH_Mul(randomNumber() >> 16, 0x10000000);
                s32 horizontal = MTH_Mul(getCos(((u32)angle2 >> 16) & 0xFFF), radius2);
                s32 angle3 = MTH_Mul(randomNumber() >> 16, 0x10000000);
                s32 jitterZ = MTH_Mul(getSin(((u32)angle3 >> 16) & 0xFFF), horizontal);
                s32 angle4 = MTH_Mul(randomNumber() >> 16, 0x10000000);
                s32 jitterX = MTH_Mul(getCos(((u32)angle4 >> 16) & 0xFFF), horizontal);
                point.m0_acceleration.m0_X += jitterX;
                point.m0_acceleration.m4_Y += jitterY;
                point.m0_acceleration.m8_Z += jitterZ;
            }

            point.mC_velocity += point.m0_acceleration;
            sVec3_FP drag;
            drag.m0_X = MTH_Mul(point.mC_velocity.m0_X, 0x3D7);
            drag.m4_Y = MTH_Mul(point.mC_velocity.m4_Y, 0x3D7);
            drag.m8_Z = MTH_Mul(point.mC_velocity.m8_Z, 0x3D7);
            point.mC_velocity -= drag;
            point.m18_rotation += point.mC_velocity;
            point.m18_rotation.m0_X = (s32)point.m18_rotation.m0_X & 0xFFFFFFF;
            point.m18_rotation.m4_Y = (s32)point.m18_rotation.m4_Y & 0xFFFFFFF;
            point.m18_rotation.m8_Z = (s32)point.m18_rotation.m8_Z & 0xFFFFFFF;
            point.m0_acceleration = sVec3_FP(0, 0, 0);
        }
    }

    if ((pThis->m34_finishAttack == 1) && (pThis->m2C_frameCounter == 0x3C))
    {
        urchinFormation_createFadeTask(pThis, 0xC210, 0xE739, 0x1E, 0xE739, 0xC210, 10);
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
    }

    for (s32 i = 0; i < pThis->m24_numParticles; i++)
    {
        sOrbitalParticle& particle = pThis->mC_particles[i];
        if (particle.m34_startFrame <= pThis->m2C_frameCounter)
        {
            if (pThis->m2C_frameCounter == 0x46)
            {
                particle.m36_state = 1;
            }
            impactParticle_update(&particle);
        }
    }
}

// BTL_A3::0608d4c8
static void sHealVisualEffectTask_Draw(sHealVisualEffectTask* pThis)
{
    s32 numExpired = 0;
    for (s32 i = 0; i < pThis->m24_numParticles; i++)
    {
        sOrbitalParticle& particle = pThis->mC_particles[i];
        if (particle.m34_startFrame <= pThis->m2C_frameCounter)
        {
            if ((u32)particle.m34_startFrame + 100 < (u32)pThis->m2C_frameCounter)
            {
                numExpired++;
                if (numExpired != pThis->m24_numParticles)
                {
                    continue;
                }
                pThis->getTask()->markFinished();
            }
            pushCurrentMatrix();
            translateCurrentMatrix(pThis->m18_pPosition);
            rotateCurrentMatrixYXZ(&pThis->m10_orbitalPoints[particle.m30_orbitalIndex].m18_rotation);
            drawProjectedParticle(&particle.m24_quad, &particle.m18_position);
            popMatrix();
        }
    }
}

// BTL_A3::0608ca18
p_workArea createHealVisualEffect(p_workArea pParent, sSaturnPtr effectData, sVec3_FP* pPosition, s32 radius, s32 numOrbitalPoints, s32 numParticles, s32 param7, s32 finishAttack)
{
    static const sHealVisualEffectTask::TypedTaskDefinition definition = {
        nullptr,
        &sHealVisualEffectTask_Update,
        &sHealVisualEffectTask_Draw,
        nullptr,
    };

    sHealVisualEffectTask* pNewTask = createSubTask<sHealVisualEffectTask>(pParent, &definition);
    pNewTask->mC_particles = (sOrbitalParticle*)allocateHeapForTask(pNewTask, numParticles * sizeof(sOrbitalParticle));
    pNewTask->m10_orbitalPoints = (sOrbitalPoint*)allocateHeapForTask(pNewTask, numOrbitalPoints * sizeof(sOrbitalPoint));
    pNewTask->m14_effectData = effectData;
    pNewTask->m18_pPosition = pPosition;
    pNewTask->m1C_radius = radius;
    pNewTask->m24_numParticles = numParticles;
    pNewTask->m20_numOrbitalPoints = numOrbitalPoints;
    pNewTask->m30 = param7;
    pNewTask->m34_finishAttack = finishAttack;
    pNewTask->m2C_frameCounter = 0;

    u16 vdp1Memory = dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation->m4_vdp1Memory;
    for (s32 j = 0; j < pNewTask->m24_numParticles; j++)
    {
        for (s32 i = 0; i < pNewTask->m20_numOrbitalPoints; i++)
        {
            sOrbitalPoint& point = pNewTask->m10_orbitalPoints[i];
            point.m0_acceleration = sVec3_FP(0, 0, 0);
            point.mC_velocity = sVec3_FP(0, 0, 0);
            point.m18_rotation = sVec3_FP(0, 0, 0);

            s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            point.mC_velocity.m4_Y = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), 0xAAAAAA);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            s32 horizontal = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), 0xAAAAAA);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            point.mC_velocity.m8_Z = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), horizontal);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            point.mC_velocity.m0_X = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), horizontal);

            s32 magnitude = MTH_Mul(randomNumber() >> 16, 0x4000000);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            point.m18_rotation.m4_Y = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), magnitude);
            magnitude = MTH_Mul(randomNumber() >> 16, 0x4000000);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            horizontal = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), magnitude);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            point.m18_rotation.m8_Z = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), horizontal);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            point.m18_rotation.m0_X = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), horizontal);
        }

        sOrbitalParticle& particle = pNewTask->mC_particles[j];
        impactParticle_init(&particle, pNewTask->m20_numOrbitalPoints);
        particleInitSub(&particle.m24_quad, vdp1Memory, &BTL_GenericData::m_0x60af4a0_animatedQuad);
        s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        particle.m18_position.m4_Y = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), pNewTask->m1C_radius);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 horizontal = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), pNewTask->m1C_radius);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        particle.m18_position.m8_Z = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), horizontal);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        particle.m18_position.m0_X = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), horizontal);
    }
    return pNewTask;
}

struct sParticleEmitterTask : public s_workAreaTemplate<sParticleEmitterTask>
{
    npcFileDeleter* m8_bundle;
    const std::vector<sVdp1Quad>* mC_quad;
    sVec3_FP m10_position;
    s32 m40_interval;
    s16 m46_counter;
    s16 m48_duration;
    s32 m58_radius;
    s32 m64_scale;
    // size 0x80
};

// BTL_A3::060716bc
static void sParticleEmitterTask_Update(sParticleEmitterTask* pThis)
{
    pThis->m46_counter++;
    if (pThis->m40_interval < pThis->m46_counter)
    {
        sVec3_FP rotation;
        rotation.m0_X = (s32)randomNumber();
        rotation.m4_Y = (s32)randomNumber();
        rotation.m8_Z = (s32)randomNumber();
        sVec3_FP offset(0, 0, pThis->m58_radius);
        sVec3_FP transformed;
        pushCurrentMatrix();
        translateCurrentMatrix(&pThis->m10_position);
        rotateCurrentMatrixYXZ(&rotation);
        transformAndAddVecByCurrentMatrix(&offset, &transformed);
        transformAndAddVec(transformed, offset, cameraProperties2.m28[0]);
        popMatrix();
        pThis->m46_counter = 0;
        createParticleEffect(pThis->m8_bundle, pThis->mC_quad, &offset, &gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta, nullptr, pThis->m64_scale, nullptr, 0);
    }
    s16 duration = pThis->m48_duration;
    pThis->m48_duration = duration - 1;
    if (duration < 0)
    {
        pThis->getTask()->markFinished();
    }
}

// BTL_A3::0607165c
p_workArea sGunShotTask_UpdateSub3(p_workArea pParent, npcFileDeleter* pBundle, const std::vector<sVdp1Quad>* pQuad, sVec3_FP* pPosition, s32 radius, s16 interval, s16 duration)
{
    sParticleEmitterTask* pNewTask = createSiblingTaskFromFunction<sParticleEmitterTask>(pParent, &sParticleEmitterTask_Update);
    if (pNewTask == nullptr)
    {
        return nullptr;
    }
    pNewTask->m8_bundle = pBundle;
    pNewTask->mC_quad = pQuad;
    pNewTask->m10_position = *pPosition;
    pNewTask->m58_radius = radius;
    pNewTask->m40_interval = interval;
    pNewTask->m46_counter = interval;
    pNewTask->m48_duration = duration;
    pNewTask->m64_scale = 0x10000;
    return pNewTask;
}

struct sSparkParticle
{
    sAnimatedQuad m0_quad;
    sVec3_FP m8_startPoint;
    sVec3_FP m14_endPoint;
    sVec3_FP m20_startTangent;
    sVec3_FP m2C_endTangent;
    s32 m38_t;
    s32 m3C_tStep;
    sVec3_FP m40_position;
    s16 m4C_phase;
    u16 m4E_delay;
    s32 m50_visible;
    s32 m54_rotationSpeed;
    s32 m58_rotation;
    // size 0x5C
};

struct sSparkParticlesTask : public s_workAreaTemplateWithCopy<sSparkParticlesTask>
{
    u16 m8_frame;
    std::array<sSparkParticle, 0x46> mC_particles;
    // size 0x1934
};

// BTL_A3::0609e570
static void hermiteInterpolate(sVec3_FP* p0, sVec3_FP* t0, sVec3_FP* p1, sVec3_FP* t1, sVec3_FP* pOut, fixedPoint t)
{
    fixedPoint t2 = MTH_Mul(t, t);
    fixedPoint t3 = MTH_Mul_5_6(t, t, t);
    for (int i = 0; i < 3; i++)
    {
        fixedPoint a = MTH_Mul((*t1)[i] + ((MTH_Mul(0x20000, (*p0)[i]) + (*t0)[i]) - MTH_Mul(0x20000, (*p1)[i])), t3);
        fixedPoint b = MTH_Mul((MTH_Mul(0x30000, (*p1)[i]) + (-MTH_Mul(0x20000, (*t0)[i]) - MTH_Mul(0x30000, (*p0)[i]))) - (*t1)[i], t2);
        fixedPoint c = MTH_Mul((*t0)[i], t);
        (*pOut)[i] = c + b + a + (*p0)[i];
    }
}

// BTL_A3::06096272
static void sparkParticle_init(sSparkParticle* pThis)
{
    pThis->m8_startPoint = randomSphericalOffset(0x6000);
    pThis->m8_startPoint.m8_Z -= 0x5000;
    pThis->m50_visible = 1;
    pThis->m38_t = 0;
    pThis->m3C_tStep = 0xA3D;
    pThis->m14_endPoint.m0_X = MTH_Mul(0x5999, pThis->m8_startPoint.m0_X);
    pThis->m14_endPoint.m4_Y = MTH_Mul(0x5999, pThis->m8_startPoint.m4_Y);
    pThis->m14_endPoint.m8_Z += MTH_Mul(randomNumber() >> 16, 0x16000) + 0x3000;
    pThis->m20_startTangent = sVec3_FP(0, 0, 0x1000);
    pThis->m2C_endTangent = sVec3_FP(0, 0, 0);
    pThis->m4C_phase = 0;
    pThis->m58_rotation = 0;
    pThis->m54_rotationSpeed = MTH_Mul(randomNumber() >> 16, 0xCCCCCC) - 0x666666;
}

// BTL_A3::060963a2
static void sparkParticle_update(sSparkParticle* pThis)
{
    if (pThis->m4C_phase == 0)
    {
        if (pThis->m38_t > 0xFFFF)
        {
            pThis->m8_startPoint = pThis->m14_endPoint;
            pThis->m20_startTangent = pThis->m2C_endTangent;
            pThis->m14_endPoint = sVec3_FP(0, 0, 0);
            pThis->m2C_endTangent = sVec3_FP(0, 0, -0x1000);
            pThis->m38_t = 0;
            pThis->m4C_phase = 1;
        }
    }
    else if ((pThis->m4C_phase == 1) && (pThis->m38_t > 0xFFFF))
    {
        pThis->m50_visible = 0;
    }
    s32 step = pThis->m3C_tStep;
    pThis->m3C_tStep = step + 0x266;
    pThis->m38_t += step + 0x266;
    pThis->m58_rotation += pThis->m54_rotationSpeed;
    sGunShotTask_UpdateSub4(&pThis->m0_quad);
    hermiteInterpolate(&pThis->m8_startPoint, &pThis->m20_startTangent, &pThis->m14_endPoint, &pThis->m2C_endTangent, &pThis->m40_position, pThis->m38_t);
}

// BTL_A3::06096486
static void sparkParticle_draw(sSparkParticle* pThis)
{
    if (pThis->m50_visible != 0)
    {
        s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
        sVec3_FP rotation;
        rotation.m0_X = pDragon->m14_rotation.m0_X;
        rotation.m4_Y = pDragon->m14_rotation.m4_Y + 0x8000000;
        rotation.m8_Z = pThis->m58_rotation;
        pushCurrentMatrix();
        translateCurrentMatrix(&pDragon->mFC_hotpoints[2]);
        rotateCurrentMatrixYXZ(&rotation);
        vdp1DrawQuadScaled(&pThis->m0_quad, &pThis->m40_position, 0xCCC);
        popMatrix();
    }
}

// BTL_A3::0609610e
static void sSparkParticlesTask_Update(sSparkParticlesTask* pThis)
{
    pThis->m8_frame++;
    for (int i = 0; i < 0x46; i++)
    {
        if (pThis->mC_particles[i].m4E_delay <= pThis->m8_frame)
        {
            sparkParticle_update(&pThis->mC_particles[i]);
        }
    }
    if (pThis->m8_frame > 0x1D)
    {
        pThis->getTask()->markFinished();
    }
}

// BTL_A3::06096234
static void sSparkParticlesTask_Draw(sSparkParticlesTask* pThis)
{
    for (int i = 0; i < 0x46; i++)
    {
        sparkParticle_draw(&pThis->mC_particles[i]);
    }
}

// BTL_A3::06096048
void createSparkParticlesEffect(s_battleEngine* pThis)
{
    static const sSparkParticlesTask::TypedTaskDefinition definition = {
        nullptr,
        &sSparkParticlesTask_Update,
        &sSparkParticlesTask_Draw,
        nullptr,
    };

    u16 vdp1Memory = dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation->m4_vdp1Memory;
    sSparkParticlesTask* pNewTask = createSubTaskWithCopy<sSparkParticlesTask>(pThis, &definition);
    if (pNewTask != nullptr)
    {
        for (int i = 0; i < 0x46; i++)
        {
            particleInitSub(&pNewTask->mC_particles[i].m0_quad, vdp1Memory, &BTL_GenericData::m_0x60ae588_animatedQuad);
            pNewTask->mC_particles[i].m4E_delay = MTH_Mul(randomNumber() >> 16, 0xF);
            sparkParticle_init(&pNewTask->mC_particles[i]);
        }
    }
}

//=============================================================================
// Shared VDP2 background + palette fade helpers
// Each berserk uses a specific palette color for its visual tint.
// These are separate functions in the Saturn binary - keep boundaries.
//=============================================================================

// BTL_A3::0607f720
static void plasmaVortex_initVisual()
{
    vdp2Controls.m4_pendingVdp2Regs->m20_BGON &= ~1;
    vdp2Controls.m_isDirty = 1;
    g_fadeControls.m_4D = 6;
    if ((s8)g_fadeControls.m_4C < 7)
    {
        vdp2Controls.m20_registers[1].m112_CLOFSL = 0x4A;
        vdp2Controls.m20_registers[0].m112_CLOFSL = 0x4A;
    }
    fadePalette(&g_fadeControls.m0_fade0, 0xC210, 0xA988, 10);
    g_fadeControls.m_4D = 5;
}

// BTL_A3::0607f76c
static void plasmaVortex_restoreVisual()
{
    vdp2Controls.m4_pendingVdp2Regs->m20_BGON |= 1;
    vdp2Controls.m_isDirty = 1;
    g_fadeControls.m_4D = 6;
    if ((s8)g_fadeControls.m_4C < 7)
    {
        vdp2Controls.m20_registers[1].m112_CLOFSL = 0x4A;
        vdp2Controls.m20_registers[0].m112_CLOFSL = 0x4A;
    }
    fadePalette(&g_fadeControls.m0_fade0, 0xA988, 0xC210, 10);
    g_fadeControls.m_4D = 5;
}

// BTL_A3::060955f0
static void plasmaSwarm_initVisual()
{
    vdp2Controls.m4_pendingVdp2Regs->m20_BGON &= ~1;
    vdp2Controls.m_isDirty = 1;
    g_fadeControls.m_4D = 6;
    if ((s8)g_fadeControls.m_4C < 7)
    {
        vdp2Controls.m20_registers[1].m112_CLOFSL = 0x4A;
        vdp2Controls.m20_registers[0].m112_CLOFSL = 0x4A;
    }
    fadePalette(&g_fadeControls.m0_fade0, 0xC210, 0xB187, 10);
    g_fadeControls.m_4D = 5;
}

// BTL_A3::06095660
static void plasmaSwarm_restoreVisual()
{
    vdp2Controls.m4_pendingVdp2Regs->m20_BGON |= 1;
    vdp2Controls.m_isDirty = 1;
    g_fadeControls.m_4D = 6;
    if ((s8)g_fadeControls.m_4C < 7)
    {
        vdp2Controls.m20_registers[1].m112_CLOFSL = 0x4A;
        vdp2Controls.m20_registers[0].m112_CLOFSL = 0x4A;
    }
    fadePalette(&g_fadeControls.m0_fade0, 0xB187, 0xC210, 10);
    g_fadeControls.m_4D = 5;
}

// BTL_A3::0608c964
static void energyPrism_initLightEffect()
{
    vdp2Controls.m4_pendingVdp2Regs->m20_BGON &= ~1;
    vdp2Controls.m_isDirty = 1;
    g_fadeControls.m_4D = 6;
    if ((s8)g_fadeControls.m_4C < 7)
    {
        vdp2Controls.m20_registers[1].m112_CLOFSL = 0x4A;
        vdp2Controls.m20_registers[0].m112_CLOFSL = 0x4A;
    }
    fadePalette(&g_fadeControls.m0_fade0, 0xC210, 0xA8E7, 10);
    g_fadeControls.m_4D = 5;
}

// BTL_A3::0608c9b0
static void energyPrism_restoreLighting()
{
    vdp2Controls.m4_pendingVdp2Regs->m20_BGON |= 1;
    vdp2Controls.m_isDirty = 1;
    g_fadeControls.m_4D = 6;
    if ((s8)g_fadeControls.m_4C < 7)
    {
        vdp2Controls.m20_registers[1].m112_CLOFSL = 0x4A;
        vdp2Controls.m20_registers[0].m112_CLOFSL = 0x4A;
    }
    fadePalette(&g_fadeControls.m0_fade0, 0xA8E7, 0xC210, 10);
    g_fadeControls.m_4D = 5;
}

// FIXME audit findings:

struct sPlasmaVortexTask : public s_workAreaTemplate<sPlasmaVortexTask>
{
    std::array<sVec3_FP, 16> m0_positions;
    std::array<s32, 16> mC0_angles;
    std::array<s32, 16> m100_spread;
    std::array<s32, 16> m140_radius;
    sVec3_FP m1BC_cameraPosition;
    s32 m1C8_targetIndex;
    sVec3_FP m1CC_sourcePosition;
    sVec3_FP m1D8_targetPosition;
    sVec3_FP* m1E4_pSourcePos;
    sVec3_FP* m1E8_pTargetPos;
    s32 m1EC_progress;
    s32 m1F0_yVelocity;
    s8 m1F4_state;
    u16 m1F6_hitCount;
    u16 m1F8_timer;
    u32 m1FC_flags;
    s32 m200_attackType;
    // size 0x204
};

struct sPlasmaVortexParticleTask : public s_workAreaTemplateWithCopy<sPlasmaVortexParticleTask>
{
    sHomingLaserTrailData m8_trail;
    sVec3_FP m24_center;
    s32 m30_radius;
    u8 m34_counter;
    s32 m38_angle;
    // size 0x3C
};

// BTL_A3::0607f0aa
static void plasmaVortex_drawSegment(s32 angle0, s32 angle1, s32 spread0, s32 spread1, sVec3_FP position0, sVec3_FP position1, s32 radius0, s32 radius1, s32 segmentType, sSaturnPtr color)
{
    Unimplemented();
}

// BTL_A3::0607ef8e
static void sPlasmaVortexTask_Draw(sPlasmaVortexTask* pThis)
{
    for (s32 i = 0; i < 15; i++)
    {
        s32 segmentType;
        if (i == 0)
        {
            segmentType = 0;
        }
        else if (i == 0xE)
        {
            segmentType = 2;
        }
        else
        {
            segmentType = 1;
        }
        plasmaVortex_drawSegment(pThis->mC0_angles[i], pThis->mC0_angles[i + 1], pThis->m100_spread[i], pThis->m100_spread[i + 1],
            pThis->m0_positions[i], pThis->m0_positions[i + 1], pThis->m140_radius[i], pThis->m140_radius[i + 1], segmentType,
            g_BTL_GenericData->getSaturnPtr(0x060acc20) + i * 8);
    }
    sVec3_FP viewPos;
    transformAndAddVecByCurrentMatrix(&pThis->m0_positions[0], &viewPos);
    setupPointLight(viewPos.m0_X, viewPos.m4_Y, viewPos.m8_Z, 0x19000);
}

// BTL_A3::0607f090
static void sPlasmaVortexTask_Delete(sPlasmaVortexTask* pThis)
{
    gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
}

// BTL_A3::0607f5e0
static void sPlasmaVortexParticleTask_Update(sPlasmaVortexParticleTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sVec3_FP position = pThis->m24_center;
    pThis->m24_center += pEngine->m1A0_battleAutoScrollDelta;
    switch (pEngine->m22C_dragonCurrentQuadrant)
    {
    case 0:
    case 2:
        position.m0_X += MTH_Mul(getCos((u32)pThis->m38_angle >> 16), pThis->m30_radius);
        position.m4_Y += MTH_Mul(getSin((u32)pThis->m38_angle >> 16), pThis->m30_radius);
        break;
    case 1:
    case 3:
        position.m8_Z += MTH_Mul(getCos((u32)pThis->m38_angle >> 16), pThis->m30_radius);
        position.m4_Y += MTH_Mul(getSin((u32)pThis->m38_angle >> 16), pThis->m30_radius);
        break;
    default:
        break;
    }
    sHomingLaserTask_shiftTrailSegments(&pThis->m8_trail, &position, &pEngine->m1A0_battleAutoScrollDelta);
    pThis->m38_angle += 0xE38E38;
    if (pThis->m34_counter++ > 0xF)
    {
        pThis->getTask()->markFinished();
    }
}

// BTL_A3::0607f714
static void sPlasmaVortexParticleTask_Draw(sPlasmaVortexParticleTask* pThis)
{
    sHomingLaserTask_DrawSub1(&pThis->m8_trail);
}

// BTL_A3::0607f458
static void plasmaVortex_spawnParticle(sPlasmaVortexTask* pThis, s32 radius, sVec3_FP center)
{
    static const sPlasmaVortexParticleTask::TypedTaskDefinition definition = {
        nullptr,
        &sPlasmaVortexParticleTask_Update,
        &sPlasmaVortexParticleTask_Draw,
        nullptr,
    };

    sPlasmaVortexParticleTask* pNewTask = createSubTask<sPlasmaVortexParticleTask>(pThis, &definition);
    if (pNewTask == nullptr)
    {
        return;
    }
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    pNewTask->m30_radius = radius;
    pNewTask->m38_angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    pNewTask->m34_counter = 0;
    pNewTask->m24_center = center;
    sVec3_FP position = pNewTask->m24_center;
    switch (pEngine->m22C_dragonCurrentQuadrant)
    {
    case 0:
    case 2:
        position.m0_X += MTH_Mul(getCos((u32)pNewTask->m38_angle >> 16), pNewTask->m30_radius);
        position.m4_Y += MTH_Mul(getSin((u32)pNewTask->m38_angle >> 16), pNewTask->m30_radius);
        break;
    case 1:
    case 3:
        position.m8_Z += MTH_Mul(getCos((u32)pNewTask->m38_angle >> 16), pNewTask->m30_radius);
        position.m4_Y += MTH_Mul(getSin((u32)pNewTask->m38_angle >> 16), pNewTask->m30_radius);
        break;
    default:
        break;
    }
    position -= pEngine->m1A0_battleAutoScrollDelta;
    pNewTask->m4_vd1Allocation = dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation;
    sHomingLaserTask_InitSub0(&pNewTask->m8_trail, pNewTask, &position, pNewTask->m4_vd1Allocation->m4_vdp1Memory, &BTL_GenericData::mVortexLaserData);
}

// BTL_A3::0607e5f4
static void sPlasmaVortexTask_Update(sPlasmaVortexTask* pThis)
{
    static const s16 damageTable[2] = { 0x3C, 0x2E }; // BTL_A3::060acc1c
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    s_battleGrid* pGrid = gBattleManager->m10_battleOverlay->m8_gridTask;

    pThis->m1CC_sourcePosition += pEngine->m1A0_battleAutoScrollDelta;
    if (pThis->m1FC_flags & 0x10)
    {
        pThis->m1D8_targetPosition = *pThis->m1E8_pTargetPos;
    }
    if (pThis->m1FC_flags & 0x20)
    {
        pThis->m1BC_cameraPosition += pEngine->m1A0_battleAutoScrollDelta;
        if (pThis->m1FC_flags & 8)
        {
            battleEngine_resetCameraInterpolation();
        }
    }

    switch (pThis->m1F4_state)
    {
    case 0:
        pThis->m0_positions[0] = pThis->m1CC_sourcePosition;
        if (fileInfoStruct.m2C_allocatedHead != nullptr)
        {
            goto trackTarget;
        }
        pEngine->m188_flags.m20000 = 1;
        syncM68KSoundCPU();
        {
            sVec3_FP lightColor;
            battleResultScreen_updateSub0(0x1F, 0x1F, 0x1F, &lightColor);
            battleGrid_setupLightInterpolation(10, pGrid->m1CC_lightColor, lightColor);
        }
        plasmaVortex_initVisual();
        pThis->m_DrawMethod = &sPlasmaVortexTask_Draw;
        pThis->m1F4_state++;
        pThis->m1F8_timer = 0;
        break;
    case 1:
        break;
    case 2:
        if (pThis->m1F8_timer++ > 0x2D)
        {
            pThis->getTask()->markFinished();
        }
        goto trackTarget;
    default:
        goto trackTarget;
    }

    for (s32 i = 15; i > 0; i--)
    {
        pThis->m0_positions[i] = pThis->m0_positions[i - 1];
        pThis->mC0_angles[i] = pThis->mC0_angles[i - 1];
        pThis->m100_spread[i] = pThis->m100_spread[i - 1];
        pThis->m140_radius[i] = pThis->m140_radius[i - 1];
    }
    pThis->mC0_angles[0] += 0xCCCCCC;
    pThis->m1EC_progress += 0xB85;
    pThis->m1CC_sourcePosition.m4_Y += pThis->m1F0_yVelocity;
    if (pThis->m100_spread[0] < 0x199999A)
    {
        pThis->m100_spread[0] += 0xB60B6;
    }
    else
    {
        pThis->m100_spread[0] = 0x1999999;
    }
    if (pThis->m140_radius[0] > 0x3FFF)
    {
        pThis->m140_radius[0] -= 0x3000;
    }
    {
        s32 x = MTH_Mul(pThis->m1D8_targetPosition.m0_X - pThis->m1CC_sourcePosition.m0_X, pThis->m1EC_progress);
        s32 y = MTH_Mul(pThis->m1D8_targetPosition.m4_Y - pThis->m1CC_sourcePosition.m4_Y, pThis->m1EC_progress);
        s32 z = MTH_Mul(pThis->m1D8_targetPosition.m8_Z - pThis->m1CC_sourcePosition.m8_Z, pThis->m1EC_progress);
        pThis->m0_positions[0].m0_X = pThis->m1CC_sourcePosition.m0_X + x;
        pThis->m0_positions[0].m4_Y = pThis->m1CC_sourcePosition.m4_Y + y;
        pThis->m0_positions[0].m8_Z = pThis->m1CC_sourcePosition.m8_Z + z;
    }
    if (pThis->m1F8_timer++ & 1)
    {
        plasmaVortex_spawnParticle(pThis, pThis->m140_radius[0] + 0x4000, pThis->m0_positions[0]);
    }

    if ((pThis->m1EC_progress < 0x10000) || (pThis->m1F6_hitCount > 0xE))
    {
        if (((pThis->m1FC_flags & 0x10) == 0) && (pThis->m1FC_flags & 8))
        {
            pThis->m1D8_targetPosition += pEngine->m1A0_battleAutoScrollDelta;
        }
    }
    else
    {
        pThis->m1F6_hitCount++;
        if ((pThis->m1FC_flags & 0x10) == 0)
        {
            pThis->m1FC_flags |= 8;
            pThis->m1D8_targetPosition += pEngine->m1A0_battleAutoScrollDelta;
            if (pThis->m200_attackType == 1)
            {
                if (pThis->m1F6_hitCount == 1)
                {
                    berserk_createHitFlashFade(pThis, 0x4A, 0xA988, 0xFBD4, 2, 0xFBD4, 0xA988, 0xF);
                }
                s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
                sVec3_FP direction = pDragon->m8_position - pEngine->mC_battleCenter;
                applyDamageToDragon(pDragon->m8C, damageTable[pThis->m200_attackType], pDragon->m8_position, 2, direction, 0x1000);
            }
            else
            {
                s_battleEnemy* pEnemy = pTargetSystem->m0_enemyTargetables[pThis->m1C8_targetIndex];
                if ((pEnemy->m4_targetable != nullptr) && ((pEnemy->m4_targetable->m50_flags & 0x140003) == 0) && (pEnemy->m0_isActive > 0))
                {
                    if (pThis->m1F6_hitCount == 1)
                    {
                        berserk_createHitFlashFade(pThis, 0x4A, 0xA988, 0xFBD4, 2, 0xFBD4, 0xA988, 0xF);
                    }
                    sBattleTargetable* pTargetable = pEnemy->m4_targetable;
                    sVec3_FP direction;
                    direction.m0_X = getBattleTargetablePosition(*pTargetable)->m0_X - pThis->m1E4_pSourcePos->m0_X;
                    direction.m4_Y = getBattleTargetablePosition(*pTargetable)->m4_Y - pThis->m1E4_pSourcePos->m4_Y;
                    direction.m8_Z = getBattleTargetablePosition(*pTargetable)->m8_Z - pThis->m1E4_pSourcePos->m8_Z;
                    s16 damage = phantomSlasher_getBaseDamage(damageTable[pThis->m200_attackType]);
                    damage = computeResistanceDamage(pTargetable, damage, 2);
                    applyDamageToEnnemy(pTargetable, damage, getBattleTargetablePosition(*pTargetable), 3, direction, 0x2000);
                }
            }
        }
    }

    if (pThis->m1EC_progress > 0x34000)
    {
        battleGrid_setupLightInterpolation(0x1E, pGrid->m1CC_lightColor, pGrid->m1D8_newLightColor);
        resetProjectVector();
        plasmaVortex_restoreVisual();
        pThis->m_DrawMethod = nullptr;
        if (pThis->m1FC_flags & 0x20)
        {
            pThis->m1FC_flags &= ~0x20;
            battleEngine_restoreCameraAfterEnemyAttack();
        }
        pThis->m1F4_state++;
        pThis->m1F8_timer = 0;
    }

trackTarget:
    if ((pThis->m1FC_flags & 0x10) == 0)
    {
        if (pThis->m200_attackType == 0)
        {
            if ((pThis->m1FC_flags & 8) == 0)
            {
                sBattleTargetable* pTargetable = pTargetSystem->m0_enemyTargetables[pThis->m1C8_targetIndex]->m4_targetable;
                pThis->m1D8_targetPosition.m0_X = getBattleTargetablePosition(*pTargetable)->m0_X;
                pThis->m1D8_targetPosition.m4_Y = getBattleTargetablePosition(*pTargetable)->m4_Y;
                pThis->m1D8_targetPosition.m8_Z = getBattleTargetablePosition(*pTargetable)->m8_Z;
                sVec3_FP viewPos;
                transformAndAddVecByCurrentMatrix(&pThis->m1D8_targetPosition, &viewPos);
                transformAndAddVec(viewPos, pThis->m1D8_targetPosition, cameraProperties2.m28[1]);
            }
        }
        else
        {
            pThis->m1D8_targetPosition = *pThis->m1E8_pTargetPos;
        }
    }
    for (s32 i = 1; i < 16; i++)
    {
        pThis->m0_positions[i] += pEngine->m1A0_battleAutoScrollDelta;
    }
}

// BTL_A3::0607df10
void berserk_createPlasmaVortex(p_workArea pParent, s32 attackType)
{
    static const sPlasmaVortexTask::TypedTaskDefinition definition = {
        nullptr,
        &sPlasmaVortexTask_Update,
        nullptr,
        &sPlasmaVortexTask_Delete,
    };

    sPlasmaVortexTask* pNewTask = createSubTask<sPlasmaVortexTask>(pParent, &definition);
    if (pNewTask == nullptr)
    {
        return;
    }

    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;

    pNewTask->m200_attackType = attackType;
    if (attackType == 0)
    {
        pNewTask->m1E4_pSourcePos = &pDragon->m8_position;
        pNewTask->m1E8_pTargetPos = &pEngine->mC_battleCenter;
    }
    else if (attackType == 1)
    {
        pNewTask->m1E4_pSourcePos = &pEngine->mC_battleCenter;
        pNewTask->m1E8_pTargetPos = &pDragon->m8_position;
    }
    pNewTask->m1EC_progress = 0;
    pNewTask->m1CC_sourcePosition = *pNewTask->m1E4_pSourcePos;
    pNewTask->m1CC_sourcePosition -= pEngine->m1A0_battleAutoScrollDelta;
    pNewTask->m1CC_sourcePosition.m4_Y += 0x1E000;

    sVec3_FP offset;
    offset.m0_X = 0;
    offset.m4_Y = 0;
    offset.m8_Z = 0;
    switch (pEngine->m22C_dragonCurrentQuadrant)
    {
    case 0: offset.m8_Z = 0x1E000; break;
    case 1: offset.m0_X = 0x1E000; break;
    case 2: offset.m8_Z = -0x1E000; break;
    case 3: offset.m0_X = -0x1E000; break;
    default: break;
    }
    if (pNewTask->m200_attackType == 1)
    {
        offset.m8_Z = -offset.m8_Z;
        offset.m0_X = -offset.m0_X;
    }
    pNewTask->m1CC_sourcePosition.m0_X += offset.m0_X;
    pNewTask->m1CC_sourcePosition.m8_Z += offset.m8_Z;
    pNewTask->m0_positions[0] = pNewTask->m1CC_sourcePosition;
    pNewTask->m1FC_flags = 0;

    if (pNewTask->m200_attackType == 1)
    {
        pNewTask->m1D8_targetPosition = *pNewTask->m1E4_pSourcePos;
    }
    else if (pTargetSystem->m20A_numSelectableEnemies == 0)
    {
        pNewTask->m1FC_flags |= 0x10;
    }
    else
    {
        pNewTask->m1C8_targetIndex = 0;
        while (true)
        {
            s_battleEnemy* pEnemy = pTargetSystem->m0_enemyTargetables[pNewTask->m1C8_targetIndex];
            if ((pEnemy->m4_targetable != nullptr) && ((pEnemy->m4_targetable->m50_flags & 0x140003) == 0) && (pEnemy->m0_isActive > 0))
            {
                pNewTask->m1D8_targetPosition.m0_X = getBattleTargetablePosition(*pEnemy->m4_targetable)->m0_X;
                pNewTask->m1D8_targetPosition.m4_Y = getBattleTargetablePosition(*pEnemy->m4_targetable)->m4_Y;
                pNewTask->m1D8_targetPosition.m8_Z = getBattleTargetablePosition(*pEnemy->m4_targetable)->m8_Z;
                break;
            }
            pNewTask->m1C8_targetIndex++;
            if (pNewTask->m1C8_targetIndex == pTargetSystem->m20A_numSelectableEnemies)
            {
                pNewTask->m1C8_targetIndex = 0;
                pNewTask->m1FC_flags |= 0x10;
                break;
            }
        }
    }

    if (pNewTask->m1D8_targetPosition.m4_Y < pNewTask->m1E4_pSourcePos->m4_Y)
    {
        sVec3_FP delta = pNewTask->m1D8_targetPosition - *pNewTask->m1E4_pSourcePos;
        sVec2_FP lookAt;
        computeLookAt(delta, lookAt);
        if ((s32)getCos((u32)(s32)lookAt[0] >> 16) < 0xCCCC)
        {
            pNewTask->m1F0_yVelocity = 0x800;
        }
    }
    else if ((pNewTask->m200_attackType == 1) || (getBattleTypeId() != 4))
    {
        pNewTask->m1F0_yVelocity = -0x2000;
    }
    else
    {
        pNewTask->m1F0_yVelocity = -0x333;
    }

    pNewTask->mC0_angles[0] = 0;
    pNewTask->m100_spread[0] = 0x16C16C;
    pNewTask->m140_radius[0] = 0x23000;
    pNewTask->m1F6_hitCount = 0;
    for (s32 i = 1; i < 16; i++)
    {
        pNewTask->m0_positions[i] = pNewTask->m1CC_sourcePosition;
        pNewTask->mC0_angles[i] = pNewTask->mC0_angles[0];
        pNewTask->m100_spread[i] = pNewTask->m100_spread[0];
        pNewTask->m140_radius[i] = pNewTask->m140_radius[0];
    }

    if (getOverlayCameraData(pEngine).m_offset == 0)
    {
        vdp2DebugPrintSetPosition(0xD, 0xC);
        vdp2PrintfSmallFont("no camera data");
        return;
    }

    sVec3_FP cameraOffset;
    cameraOffset.m0_X = readOverlayCameraOffset(pEngine, (s8)(s32)MTH_Mul(randomNumber() >> 16, 4)).m0_X;
    cameraOffset.m4_Y = readOverlayCameraOffset(pEngine, (s8)(s32)MTH_Mul(randomNumber() >> 16, 4)).m4_Y;
    cameraOffset.m8_Z = readOverlayCameraOffset(pEngine, (s8)(s32)MTH_Mul(randomNumber() >> 16, 4)).m8_Z;
    if ((s32)MTH_Mul(cameraOffset.m0_X, cameraOffset.m0_X) + (s32)MTH_Mul(cameraOffset.m4_Y, cameraOffset.m4_Y) + (s32)MTH_Mul(cameraOffset.m8_Z, cameraOffset.m8_Z) > 0)
    {
        pNewTask->m1BC_cameraPosition.m0_X = pNewTask->m1E8_pTargetPos->m0_X + cameraOffset.m0_X;
        pNewTask->m1BC_cameraPosition.m4_Y = pNewTask->m1E8_pTargetPos->m4_Y + cameraOffset.m4_Y;
        pNewTask->m1BC_cameraPosition.m8_Z = pNewTask->m1E8_pTargetPos->m8_Z + cameraOffset.m8_Z;
        pNewTask->m1FC_flags |= 0x20;
        battleEngine_enableAttackCamera();
        battleEngine_setCurrentCameraPositionPointer(&pNewTask->m1BC_cameraPosition);
        battleEngine_setDesiredCameraPositionPointer(&pNewTask->m0_positions[0]);
        battleEngine_resetCameraInterpolation();
    }
    else
    {
        vdp2DebugPrintSetPosition(0xD, 0xC);
        vdp2PrintfSmallFont("zero camera data");
    }
}

// BTL_A3::06094f68 - Plasma Swarm

struct sPlasmaSwarmTarget
{
    s16 m0_targetIndex;
    sVec3_FP m4_position;
    u8 m10_state;
    // size 0x14
};

struct sPlasmaSwarmEnemyHits
{
    u8 m0_hitCount;
    sVec3_FP m4_direction;
    // size 0x10
};

struct sPlasmaSwarmTask : public s_workAreaTemplate<sPlasmaSwarmTask>
{
    std::array<s32, 4> m0_perQuadrantAltitude;
    sVec3_FP m10_cameraPosition;
    std::array<sPlasmaSwarmTarget, 8> m1C_targets;
    sPlasmaSwarmEnemyHits* mBC_enemyHits;
    s32 mC0_hasCamera;
    s32 mC4_cameraOnTarget;
    s32 mC8_noTargets;
    s32 mCC_hasVisual;
    s16 mD0_timer;
    s16 mD2_frameCounter;
    s32 mD4_cameraAngle;
    s32 mD8_cameraAngleSpeed;
    sVec3_FP mDC_cameraRotation;
    u8 mE8_state;
    // size 0xEC
};

struct sPlasmaSwarmParticleTask : public s_workAreaTemplateWithCopy<sPlasmaSwarmParticleTask>
{
    sHomingLaserTrailData m8_trail;
    sVec3_FP m24_position;
    sVec3_FP m30_spiralCenter;
    s32 m3C_spinAngle;
    s32 m40_spinSpeed;
    sPlasmaSwarmTask* m44_parent;
    s32 m48_progress;
    s32 m4C_progressSpeed;
    s32 m50_launch;
    s32 m54_launchSpeed;
    s32 m58_progressAcceleration;
    s32 m5C_radius;
    u8 m60_index;
    s16 m64_delay;
    // size 0x68
};

// BTL_A3::06095950
static s32 plasmaSwarm_findLastValidTarget()
{
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    s32 i = pTargetSystem->m20A_numSelectableEnemies;
    do
    {
        i--;
        if (i < 0)
        {
            return -1;
        }
    } while ((pTargetSystem->m0_enemyTargetables[i]->m4_targetable == nullptr) ||
        ((pTargetSystem->m0_enemyTargetables[i]->m4_targetable->m50_flags & 0x140003) != 0) ||
        (pTargetSystem->m0_enemyTargetables[i]->m0_isActive < 1));
    return i;
}

// BTL_A3::060952b4
static void plasmaSwarm_initTargets(sPlasmaSwarmTask* pThis)
{
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    s32 lastValid = (s16)plasmaSwarm_findLastValidTarget();
    if (lastValid < 0)
    {
        pThis->mC8_noTargets = 1;
    }
    s32 index = lastValid + 1;
    for (s32 i = 0; i < 8; i++)
    {
        sPlasmaSwarmTarget& target = pThis->m1C_targets[i];
        target.m10_state = 0;
        if (pThis->mC8_noTargets == 0)
        {
            do
            {
                index--;
                if (index < 0)
                {
                    index = lastValid;
                }
            } while ((pTargetSystem->m0_enemyTargetables[index]->m4_targetable == nullptr) ||
                ((pTargetSystem->m0_enemyTargetables[index]->m4_targetable->m50_flags & 0x140003) != 0) ||
                (pTargetSystem->m0_enemyTargetables[index]->m0_isActive < 1));
            sBattleTargetable* pTargetable = pTargetSystem->m0_enemyTargetables[index]->m4_targetable;
            target.m4_position.m0_X = getBattleTargetablePosition(*pTargetable)->m0_X;
            target.m4_position.m4_Y = getBattleTargetablePosition(*pTargetable)->m4_Y;
            target.m4_position.m8_Z = getBattleTargetablePosition(*pTargetable)->m8_Z;
            target.m0_targetIndex = index;
        }
        else
        {
            target.m4_position = gBattleManager->m10_battleOverlay->m4_battleEngine->mC_battleCenter;
            target.m0_targetIndex = index;
        }
    }
}

// BTL_A3::06095548
static void plasmaSwarm_initCamera(sPlasmaSwarmTask* pThis)
{
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    pThis->mBC_enemyHits = (sPlasmaSwarmEnemyHits*)allocateHeapForTask(pThis, pTargetSystem->m20A_numSelectableEnemies * sizeof(sPlasmaSwarmEnemyHits));
    if (pThis->mBC_enemyHits == nullptr)
    {
        pThis->getTask()->markFinished();
        return;
    }
    for (s32 i = 0; i < pTargetSystem->m20A_numSelectableEnemies; i++)
    {
        pThis->mBC_enemyHits[i].m0_hitCount = 0;
        pThis->mBC_enemyHits[i].m4_direction.m8_Z = 0;
        pThis->mBC_enemyHits[i].m4_direction.m4_Y = 0;
        pThis->mBC_enemyHits[i].m4_direction.m0_X = 0;
    }
}

// BTL_A3::06095446
static void plasmaSwarm_initParticles(sPlasmaSwarmTask* pThis)
{
    if (getBattleTypeId() == 5)
    {
        if ((randomNumber() & 1) == 0)
        {
            pThis->mD4_cameraAngle = 0x7C71C71;
        }
        else
        {
            pThis->mD4_cameraAngle = 0x838E38E;
        }
        pThis->mD8_cameraAngleSpeed = 0;
    }
    else
    {
        pThis->mD4_cameraAngle = (s32)MTH_Mul(randomNumber() >> 16, 0x71C71C7) + 0x471C71C;
        if (pThis->mD4_cameraAngle < 0x8000000)
        {
            pThis->mD8_cameraAngleSpeed = 0xB60B6;
        }
        else
        {
            pThis->mD8_cameraAngleSpeed = -0xB60B6;
        }
    }
    initPerQuadrantCameraAltitude(pThis->m0_perQuadrantAltitude.data());
    berserkCameraOrbit(&pThis->m10_cameraPosition, pThis->mD4_cameraAngle, pThis->m0_perQuadrantAltitude.data());
    battleEngine_enableAttackCamera();
    battleEngine_setCurrentCameraPositionPointer(&pThis->m10_cameraPosition);
    battleEngine_setDesiredCameraPositionPointer(&gBattleManager->m10_battleOverlay->m18_dragon->mFC_hotpoints[2]);
    battleGrid_setCameraFov(0x38E38E3);
    battleEngine_resetCameraInterpolation();
    pThis->mC0_hasCamera = 1;
}

// BTL_A3::060955c4
static s32 plasmaSwarm_areAllParticlesDone(sPlasmaSwarmTask* pThis)
{
    for (s32 i = 0; i < 8; i++)
    {
        if (pThis->m1C_targets[i].m10_state != 3)
        {
            return 0;
        }
    }
    return 1;
}

// BTL_A3::060956aa
static void plasmaSwarm_updateTargets(sPlasmaSwarmTask* pThis)
{
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    for (s32 i = 0; i < 8; i++)
    {
        sPlasmaSwarmTarget& target = pThis->m1C_targets[i];
        s_battleEnemy* pEnemy = pTargetSystem->m0_enemyTargetables[target.m0_targetIndex];
        if ((pThis->mC8_noTargets == 0) && (pEnemy->m4_targetable != nullptr) && ((pEnemy->m4_targetable->m50_flags & 0x140003) == 0) && (pEnemy->m0_isActive > 0))
        {
            target.m4_position.m0_X = getBattleTargetablePosition(*pEnemy->m4_targetable)->m0_X;
            target.m4_position.m4_Y = getBattleTargetablePosition(*pEnemy->m4_targetable)->m4_Y;
            target.m4_position.m8_Z = getBattleTargetablePosition(*pEnemy->m4_targetable)->m8_Z;
        }
        else
        {
            target.m4_position += gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta;
        }
    }
}

// BTL_A3::06095872
static void plasmaSwarm_applyEnemyHits(sPlasmaSwarmEnemyHits* pHits, s16 enemyIndex)
{
    if (pHits->m0_hitCount != 0)
    {
        s_battleEnemy* pEnemy = gBattleManager->m10_battleOverlay->mC_targetSystem->m0_enemyTargetables[enemyIndex];
        if ((pEnemy->m4_targetable != nullptr) && ((pEnemy->m4_targetable->m50_flags & 0x140003) == 0) && (pEnemy->m0_isActive > 0))
        {
            s16 damage = phantomSlasher_getBaseDamage(pHits->m0_hitCount * 0x96);
            damage = computeResistanceDamage(pEnemy->m4_targetable, damage, 2);
            applyDamageToEnnemy(pEnemy->m4_targetable, damage, getBattleTargetablePosition(*pEnemy->m4_targetable), 3, pHits->m4_direction, 0x2000);
        }
    }
    pHits->m0_hitCount = 0;
}

// BTL_A3::06095d3c
static void plasmaSwarmParticle_updateSpiral(sPlasmaSwarmParticleTask* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    sPlasmaSwarmTask* pParent = pThis->m44_parent;
    s32 radius = pThis->m5C_radius;
    {
        s32 x = MTH_Mul(pParent->m10_cameraPosition.m0_X - pDragon->mFC_hotpoints[2].m0_X, pThis->m50_launch);
        s32 y = MTH_Mul(pParent->m10_cameraPosition.m4_Y - pDragon->mFC_hotpoints[2].m4_Y, pThis->m50_launch);
        s32 z = MTH_Mul(pParent->m10_cameraPosition.m8_Z - pDragon->mFC_hotpoints[2].m8_Z, pThis->m50_launch);
        pThis->m30_spiralCenter.m0_X = pDragon->mFC_hotpoints[2].m0_X + x;
        pThis->m30_spiralCenter.m4_Y = pDragon->mFC_hotpoints[2].m4_Y + y;
        pThis->m30_spiralCenter.m8_Z = pDragon->mFC_hotpoints[2].m8_Z + z;
    }
    sVec3_FP rotation(pParent->mDC_cameraRotation.m0_X, pParent->mDC_cameraRotation.m4_Y, (s32)pParent->mDC_cameraRotation.m8_Z + pThis->m3C_spinAngle);
    sVec3_FP spiralPosition;
    battleEngineSub1_UpdateSub2(&spiralPosition, pThis->m30_spiralCenter, sVec3_FP(0, radius, 0), rotation);
    pThis->m30_spiralCenter = spiralPosition;
    if (pThis->m64_delay-- < 0)
    {
        pThis->m64_delay = -1;
        if (pThis->m50_launch < 0x16666)
        {
            pThis->m3C_spinAngle += pThis->m40_spinSpeed;
            pThis->m4C_progressSpeed = 0;
            pThis->m5C_radius -= 0x1800;
            if (pThis->m5C_radius < 0x2000)
            {
                pThis->m5C_radius = 0x2000;
            }
        }
        else
        {
            pThis->m54_launchSpeed >>= 1;
            pThis->m4C_progressSpeed += pThis->m58_progressAcceleration;
            pThis->m5C_radius += 0x2800;
            if (pThis->m4C_progressSpeed > 0xCCC)
            {
                pThis->m4C_progressSpeed = 0xCCC;
            }
        }
        pThis->m50_launch += pThis->m54_launchSpeed;
    }
    else
    {
        pThis->m3C_spinAngle += pThis->m40_spinSpeed;
        pThis->m4C_progressSpeed = 0;
        if (pThis->m64_delay == 0)
        {
            playSystemSoundEffect(0x1B);
        }
    }
    sPlasmaSwarmTarget& target = pParent->m1C_targets[pThis->m60_index];
    {
        s32 x = MTH_Mul(target.m4_position.m0_X - pThis->m30_spiralCenter.m0_X, pThis->m48_progress);
        s32 y = MTH_Mul(target.m4_position.m4_Y - pThis->m30_spiralCenter.m4_Y, pThis->m48_progress);
        s32 z = MTH_Mul(target.m4_position.m8_Z - pThis->m30_spiralCenter.m8_Z, pThis->m48_progress);
        pThis->m24_position.m0_X = pThis->m30_spiralCenter.m0_X + x;
        pThis->m24_position.m4_Y = pThis->m30_spiralCenter.m4_Y + y;
        pThis->m24_position.m8_Z = pThis->m30_spiralCenter.m8_Z + z;
    }
}

// BTL_A3::06095acc
static void sPlasmaSwarmParticleTask_Update(sPlasmaSwarmParticleTask* pThis)
{
    plasmaSwarmParticle_updateSpiral(pThis);
    sPlasmaSwarmTask* pParent = pThis->m44_parent;
    sPlasmaSwarmTarget& target = pParent->m1C_targets[pThis->m60_index];
    if ((pThis->m48_progress > 0x1999) && (target.m10_state == 0))
    {
        target.m10_state = 1;
    }
    if ((pThis->m48_progress > 0x10000) && (target.m10_state == 1))
    {
        sGunShotTask_UpdateSub3(pThis, dramAllocatorEnd[0].mC_fileBundle, &BTL_GenericData::m_0x60ae7f0_animatedQuad, &pThis->m24_position, 0xF000, 2, 0x28);
        berserk_createHitFlashFade(pThis, 0x4A, 0xB187, 0xFFF0, 2, 0xFFF0, 0xB187, 0xF);
        s_battleEnemy* pEnemy = gBattleManager->m10_battleOverlay->mC_targetSystem->m0_enemyTargetables[target.m0_targetIndex];
        if ((pEnemy->m4_targetable != nullptr) && ((pEnemy->m4_targetable->m50_flags & 0x140003) == 0) && (pEnemy->m0_isActive > 0))
        {
            pThis->m8_trail.mC = 1;
        }
        target.m10_state = 2;
        pParent->mBC_enemyHits[target.m0_targetIndex].m0_hitCount++;
    }
    if ((pThis->m48_progress > 0x20000) && (target.m10_state == 2))
    {
        pThis->getTask()->markFinished();
    }
    pThis->m48_progress += pThis->m4C_progressSpeed;
    sHomingLaserTask_shiftTrailSegments(&pThis->m8_trail, &pThis->m24_position, &gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta);
}

// BTL_A3::06095d02
static void sPlasmaSwarmParticleTask_Draw(sPlasmaSwarmParticleTask* pThis)
{
    sHomingLaserTask_DrawSub1(&pThis->m8_trail);
}

// BTL_A3::06095d0e
static void sPlasmaSwarmParticleTask_Delete(sPlasmaSwarmParticleTask* pThis)
{
    pThis->m44_parent->m1C_targets[pThis->m60_index].m10_state = 3;
}

// BTL_A3::060959bc
static sPlasmaSwarmParticleTask* plasmaSwarm_createParticleSubTask(sPlasmaSwarmTask* pParent, u8 index)
{
    static const sPlasmaSwarmParticleTask::TypedTaskDefinition definition = {
        nullptr,
        &sPlasmaSwarmParticleTask_Update,
        &sPlasmaSwarmParticleTask_Draw,
        &sPlasmaSwarmParticleTask_Delete,
    };
    sPlasmaSwarmParticleTask* pNewTask = createSubTask<sPlasmaSwarmParticleTask>(pParent, &definition);
    if (pNewTask != nullptr)
    {
        pNewTask->m44_parent = pParent;
        pNewTask->m60_index = index;
        pNewTask->m3C_spinAngle = (u32)index << 25;
        pNewTask->m40_spinSpeed = (s32)MTH_Mul(randomNumber() >> 16, 0x4FA4FA) + 0x5B05B0;
        pNewTask->m48_progress = 0;
        pNewTask->m4C_progressSpeed = 0;
        pNewTask->m50_launch = 0;
        pNewTask->m54_launchSpeed = (s32)MTH_Mul(randomNumber() >> 16, 0x7AE) + 0xF5C;
        pNewTask->m58_progressAcceleration = (s32)MTH_Mul(randomNumber() >> 16, 0xC4) + 0x83;
        pNewTask->m5C_radius = 0x14000;
        pNewTask->m64_delay = (s16)((s32)MTH_Mul(randomNumber() >> 16, 0xF) + 5);
        plasmaSwarmParticle_updateSpiral(pNewTask);
        pNewTask->m4_vd1Allocation = dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation;
        sHomingLaserTask_InitSub0(&pNewTask->m8_trail, pNewTask, &pNewTask->m24_position, pNewTask->m4_vd1Allocation->m4_vdp1Memory, &BTL_GenericData::mSwarmLaserData);
    }
    return pNewTask;
}

// BTL_A3::0609524a
static void sPlasmaSwarmTask_Delete(sPlasmaSwarmTask* pThis)
{
    if (pThis->mC0_hasCamera != 0)
    {
        battleEngine_restoreCameraAfterEnemyAttack();
        battleGrid_setCameraFov(0x238E38E);
    }
    if (pThis->mCC_hasVisual != 0)
    {
        plasmaSwarm_restoreVisual();
    }
    gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
}

// BTL_A3::060950ac
static void sPlasmaSwarmTask_Update(sPlasmaSwarmTask* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    pThis->mD2_frameCounter++;
    pThis->mD4_cameraAngle += pThis->mD8_cameraAngleSpeed;
    if (((u32)pThis->mD4_cameraAngle & 0xFFFFFFF) < 0x1555555)
    {
        pThis->mD8_cameraAngleSpeed = 0xB60B6;
    }
    if (((u32)pThis->mD4_cameraAngle & 0xFFFFFFF) > 0xEAAAAAA)
    {
        pThis->mD8_cameraAngleSpeed = -0xB60B6;
    }
    berserkCameraOrbit(&pThis->m10_cameraPosition, pThis->mD4_cameraAngle, pThis->m0_perQuadrantAltitude.data());
    {
        sVec3_FP toDragon = pDragon->mFC_hotpoints[2] - pThis->m10_cameraPosition;
        sVec2_FP lookAt;
        computeLookAt(toDragon, lookAt);
        pThis->mDC_cameraRotation.m0_X = lookAt[0];
        pThis->mDC_cameraRotation.m4_Y = lookAt[1];
        pThis->mDC_cameraRotation.m8_Z = 0;
    }
    if ((pThis->mC4_cameraOnTarget == 0) && (pThis->m1C_targets[0].m10_state != 0))
    {
        pThis->mC4_cameraOnTarget = 1;
        battleEngine_setDesiredCameraPositionPointer(&pThis->m1C_targets[0].m4_position);
    }
    plasmaSwarm_updateTargets(pThis);
    for (s32 i = 0; i < gBattleManager->m10_battleOverlay->mC_targetSystem->m20A_numSelectableEnemies; i++)
    {
        plasmaSwarm_applyEnemyHits(&pThis->mBC_enemyHits[i], i);
    }
    if (pThis->mE8_state == 0)
    {
        if ((plasmaSwarm_areAllParticlesDone(pThis) != 0) || (pThis->mD2_frameCounter > 300))
        {
            pThis->mE8_state++;
            pThis->mD0_timer = 0x24;
        }
    }
    else if (pThis->mE8_state == 1)
    {
        if (pThis->mD0_timer-- < 0)
        {
            pThis->getTask()->markFinished();
        }
    }
}

// BTL_A3::06094f68
void berserk_createPlasmaSwarm(s_battleEngine* pThis)
{
    static const sPlasmaSwarmTask::TypedTaskDefinition definition = {
        nullptr,
        &sPlasmaSwarmTask_Update,
        nullptr,
        &sPlasmaSwarmTask_Delete,
    };

    sPlasmaSwarmTask* pNewTask = createSubTask<sPlasmaSwarmTask>(pThis, &definition);
    if ((pNewTask == nullptr) || (gBattleManager->m10_battleOverlay->mC_targetSystem->m20A_numSelectableEnemies == 0))
    {
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
        return;
    }
    pNewTask->mC0_hasCamera = 0;
    pNewTask->mC4_cameraOnTarget = 0;
    pNewTask->mC8_noTargets = 0;
    pNewTask->mCC_hasVisual = 0;
    plasmaSwarm_initTargets(pNewTask);
    plasmaSwarm_initCamera(pNewTask);
    plasmaSwarm_initParticles(pNewTask);
    plasmaSwarm_initVisual();
    pNewTask->mCC_hasVisual = 1;
    {
        sVec3_FP toDragon = gBattleManager->m10_battleOverlay->m18_dragon->mFC_hotpoints[2] - pNewTask->m10_cameraPosition;
        sVec2_FP lookAt;
        computeLookAt(toDragon, lookAt);
        pNewTask->mDC_cameraRotation.m0_X = lookAt[0];
        pNewTask->mDC_cameraRotation.m4_Y = lookAt[1];
        pNewTask->mDC_cameraRotation.m8_Z = 0;
    }
    pNewTask->mD2_frameCounter = 0;
    pNewTask->mE8_state = 0;
    for (s32 i = 0; i < 8; i++)
    {
        if (plasmaSwarm_createParticleSubTask(pNewTask, i) == nullptr)
        {
            pNewTask->getTask()->markFinished();
        }
    }
}

// BTL_A3::06083b08 - Hunting Scythe

struct sHuntingScytheTrail
{
    sVec3_FP m0_position;
    sVec3_FP mC_rotation;
    s32 m18_active;
    s_3dModel m1C_model;
    // size 0x6C
};

struct sHuntingScytheTask : public s_workAreaTemplateWithCopy<sHuntingScytheTask>
{
    s_3dModel m8_model;
    sVec3_FP m58_acceleration;
    sVec3_FP m64_velocity;
    sVec3_FP m70_position;
    sVec3_FP m7C_cameraAcceleration;
    sVec3_FP m88_cameraVelocity;
    sVec3_FP m94_cameraPosition;
    sVec3_FP mA0_rotationAcceleration;
    sVec3_FP mAC_rotationVelocity;
    sVec3_FP mB8_rotation;
    s32 mC4_yawAcceleration;
    s32 mC8_yawVelocity;
    s32 mCC_yaw;
    sVec3_FP mD0_targetPosition;
    std::array<sHuntingScytheTrail, 16> mDC_trails;
    s32 m79C_homingStrength;
    s32 m7A0_damping;
    u8 m7A4_state;
    u8 m7A5_subState;
    u16 m7A6_targetIndex;
    u16 m7A8_maxSteps;
    u16 m7AA_globalTimer;
    u16 m7AC_stepCount;
    u16 m7AE_animationTimer;
    s32 m7B0_finished;
    s32 m7B4_returnToCenter;
    s32 m7B8_hasCamera;
    s_fileBundle* m_fileBundle;
    // size 0x7BC
};

// BTL_A3::060a316e
static s32 isBattleFormation4579()
{
    s8 formation = gBattleManager->m10_battleOverlay->m4_battleEngine->m230;
    if ((formation != 4) && (formation != 5) && (formation != 7) && (formation != 9))
    {
        return 0;
    }
    return 1;
}

// BTL_A3::06083e4a
static void sHuntingScytheTask_Delete(sHuntingScytheTask* pThis)
{
    gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
    delete pThis->m_fileBundle;
}

// BTL_A3::06083c58
static void sHuntingScytheTask_Draw(sHuntingScytheTask* pThis)
{
    s_battleGrid* pGrid = gBattleManager->m10_battleOverlay->m8_gridTask;
    generateLightFalloffMap(0x101010, 0, 0);
    pushCurrentMatrix();
    translateCurrentMatrix(&pThis->m70_position);
    sVec3_FP rotation;
    rotation.m0_X = pThis->mB8_rotation.m0_X;
    rotation.m8_Z = pThis->mB8_rotation.m8_Z;
    rotation.m4_Y = pThis->mB8_rotation.m4_Y + gBattleManager->m10_battleOverlay->m18_dragon->m14_rotation.m4_Y + 0x8000000;
    rotateCurrentMatrixYXZ(&rotation);
    pThis->m8_model.m18_drawFunction(&pThis->m8_model);
    popMatrix();
    if (pThis->m7B8_hasCamera == 1)
    {
        for (s32 i = 0; i < 16; i++)
        {
            sHuntingScytheTrail& trail = pThis->mDC_trails[i];
            pushCurrentMatrix();
            translateCurrentMatrix(&trail.m0_position);
            rotation.m0_X = trail.mC_rotation.m0_X;
            rotation.m8_Z = trail.mC_rotation.m8_Z;
            rotation.m4_Y = trail.mC_rotation.m4_Y + gBattleManager->m10_battleOverlay->m18_dragon->m14_rotation.m4_Y + 0x8000000;
            rotateCurrentMatrixYXZ(&rotation);
            trail.m1C_model.m18_drawFunction(&trail.m1C_model);
            popMatrix();
        }
    }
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
}

// BTL_A3::06083e64
static void huntingScythe_updateWindUp(sHuntingScytheTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    if (pThis->m7A5_subState == 0)
    {
        pThis->m_fileBundle = new s_fileBundle(pEngine->mA9C_berzerkCustomModel);
        pThis->m_fileBundle->setPatchFilePointers(pEngine->mAA0_berzerkCustomTexture->m4_vdp1Memory);
        pThis->m0_fileBundle = pThis->m_fileBundle;
        s_fileBundle* pBundle = pThis->m0_fileBundle;
        if (!init3DModelRawData(pThis, &pThis->m8_model, 0, pBundle, 4, pBundle->getAnimation(0x1C),
            pBundle->getStaticPose(0x14, pBundle->getModelHierarchy(4)->countNumberOfBones()), nullptr, nullptr))
        {
            pThis->getTask()->markFinished();
        }
        for (s32 i = 0; i < 0x10; i++)
        {
            if (!init3DModelRawData(pThis, &pThis->mDC_trails[i].m1C_model, 0, pBundle, 8, pBundle->getAnimation(0x20),
                pBundle->getStaticPose(0x18, pBundle->getModelHierarchy(8)->countNumberOfBones()), pBundle->getRawFileAtOffset(0x24), nullptr))
            {
                pThis->getTask()->markFinished();
                return;
            }
            stepAnimation(&pThis->mDC_trails[i].m1C_model);
        }
        pThis->m58_acceleration.m8_Z = 0;
        pThis->m58_acceleration.m4_Y = 0;
        pThis->m58_acceleration.m0_X = 0;
        pThis->m64_velocity.m8_Z = 0;
        pThis->m64_velocity.m4_Y = 0;
        pThis->m64_velocity.m0_X = 0;
        pThis->m70_position = pDragon->mFC_hotpoints[2];
        pThis->mA0_rotationAcceleration.m8_Z = 0;
        pThis->mA0_rotationAcceleration.m4_Y = 0;
        pThis->mA0_rotationAcceleration.m0_X = 0;
        pThis->mAC_rotationVelocity.m8_Z = 0;
        pThis->mAC_rotationVelocity.m4_Y = 0;
        pThis->mAC_rotationVelocity.m0_X = 0;
        pThis->mB8_rotation.m8_Z = 0;
        pThis->mB8_rotation.m4_Y = 0;
        pThis->mB8_rotation.m0_X = 0;
        pThis->m_DrawMethod = &sHuntingScytheTask_Draw;
        pThis->m7A5_subState++;
    }
    else if (pThis->m7A5_subState != 1)
    {
        return;
    }

    pThis->m7AE_animationTimer++;
    pThis->m70_position += pEngine->m1A0_battleAutoScrollDelta;
    s32 numFrames = (pThis->m8_model.m30_pCurrentAnimation == nullptr) ? 0 : pThis->m8_model.m30_pCurrentAnimation->m4_numFrames;
    if ((s32)pThis->m7AE_animationTimer < numFrames)
    {
        stepAnimation(&pThis->m8_model);
        return;
    }
    initAnimation(&pThis->m8_model, pThis->m0_fileBundle->getAnimation(0x20));
    pThis->m7A4_state++;
    pThis->m7AC_stepCount = 0;
    pThis->m7A8_maxSteps = 0xF0;
    pThis->m7A5_subState = 0;
    sVec3_FP cameraPosition = pDragon->m8_position;
    switch (pEngine->m22C_dragonCurrentQuadrant)
    {
    case 0: cameraPosition.m8_Z += 0xA000; break;
    case 1: cameraPosition.m0_X += 0xA000; break;
    case 2: cameraPosition.m8_Z -= 0xA000; break;
    case 3: cameraPosition.m0_X -= 0xA000; break;
    default: break;
    }
    pThis->m7C_cameraAcceleration.m8_Z = 0;
    pThis->m7C_cameraAcceleration.m4_Y = 0;
    pThis->m7C_cameraAcceleration.m0_X = 0;
    pThis->m88_cameraVelocity.m8_Z = 0;
    pThis->m88_cameraVelocity.m4_Y = 0;
    pThis->m88_cameraVelocity.m0_X = 0;
    pThis->m94_cameraPosition = cameraPosition;
    pThis->mC4_yawAcceleration = 0;
    pThis->mC8_yawVelocity = 0;
    pThis->mCC_yaw = 0;
    for (s32 i = 0; i < 0x10; i++)
    {
        sHuntingScytheTrail& trail = pThis->mDC_trails[i];
        trail.m0_position = pThis->m70_position;
        trail.mC_rotation = pThis->mB8_rotation;
        trail.m0_position -= pEngine->m1A0_battleAutoScrollDelta;
        trail.m18_active = 0;
    }
}

// BTL_A3::06084242
static void huntingScythe_updateFlight(sHuntingScytheTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;

    if (pThis->m7A4_state != 0)
    {
        pThis->m70_position += pEngine->m1A0_battleAutoScrollDelta;
        pThis->m94_cameraPosition += pEngine->m1A0_battleAutoScrollDelta;
        if (getBattleTypeId() == 1)
        {
            s32 floor = pEngine->mC_battleCenter.m4_Y + readSaturnS32(getOverlayCameraData(pEngine) + pEngine->m3B0_subBattleId * 0x60 + 0x34) + 0x5000;
            if (pThis->m94_cameraPosition.m4_Y < floor)
            {
                pThis->m94_cameraPosition.m4_Y = floor;
            }
        }
        else if (pThis->m94_cameraPosition.m4_Y < pTargetSystem->m204_cameraMaxAltitude + 0x3000)
        {
            pThis->m94_cameraPosition.m4_Y = pTargetSystem->m204_cameraMaxAltitude + 0x3000;
        }
    }
    stepAnimation(&pThis->m8_model);
    for (s32 i = 0; i < 0x10; i++)
    {
        sHuntingScytheTrail& trail = pThis->mDC_trails[i];
        if ((pThis->m7AC_stepCount & 0xF) == i)
        {
            trail.m0_position = pThis->m70_position;
            trail.mC_rotation = pThis->mB8_rotation;
            setAnimationFrame(&trail.m1C_model, (s16)pThis->m8_model.m16_previousAnimationFrame);
        }
        else
        {
            trail.m0_position += pEngine->m1A0_battleAutoScrollDelta;
        }
        if (trail.m18_active != 0)
        {
            func3dModelSub0(&trail.m1C_model);
        }
    }

    if (pThis->m7B0_finished == 0)
    {
        do
        {
            s_battleEnemy* pEnemy = pTargetSystem->m0_enemyTargetables[pThis->m7A6_targetIndex];
            if ((pEnemy->m4_targetable != nullptr) && ((pEnemy->m4_targetable->m50_flags & 0x140003) == 0) && (pEnemy->m0_isActive > 0))
            {
                goto targetFound;
            }
            pThis->m7A6_targetIndex++;
        } while ((s32)pThis->m7A6_targetIndex < pTargetSystem->m20A_numSelectableEnemies);
        pThis->m7B0_finished = 1;
    }
targetFound:
    if (pThis->m7B0_finished == 0)
    {
        sBattleTargetable* pTargetable = pTargetSystem->m0_enemyTargetables[pThis->m7A6_targetIndex]->m4_targetable;
        pThis->mD0_targetPosition.m0_X = getBattleTargetablePosition(*pTargetable)->m0_X;
        pThis->mD0_targetPosition.m4_Y = getBattleTargetablePosition(*pTargetable)->m4_Y;
        pThis->mD0_targetPosition.m8_Z = getBattleTargetablePosition(*pTargetable)->m8_Z;
        pThis->m7B4_returnToCenter = 0;
    }
    else if (isBattleFormation4579() == 1)
    {
        if (pThis->m7B4_returnToCenter == 0)
        {
            pThis->mD0_targetPosition = pDragon->m8_position;
            pThis->mD0_targetPosition.m4_Y += 0x14000;
        }
        else
        {
            pThis->mD0_targetPosition = pEngine->mC_battleCenter;
        }
    }
    else
    {
        pThis->mD0_targetPosition.m0_X = pEngine->mC_battleCenter.m0_X;
        pThis->mD0_targetPosition.m4_Y = pEngine->mC_battleCenter.m4_Y + 0x19000;
        pThis->mD0_targetPosition.m8_Z = pEngine->mC_battleCenter.m8_Z + 0x96000;
    }

    if (pThis->m7A5_subState == 0)
    {
        battleEngine_enableAttackCamera();
        battleEngine_setCurrentCameraPositionPointer(&pThis->m94_cameraPosition);
        battleEngine_setDesiredCameraPositionPointer(&pThis->m70_position);
        battleEngine_resetCameraInterpolation();
        sEnemyAttackCamera_updateSub0(1);
        battleGrid_setCameraFov(0x4AAAAAA);
        pThis->m7B8_hasCamera = 1;
        pThis->m7A5_subState++;
    }
    else if (pThis->m7A5_subState != 1)
    {
        if (pThis->m7A5_subState != 2)
        {
            return;
        }
        goto finish;
    }

    if (pThis->m7AA_globalTimer > 0x14A)
    {
        pThis->m7A5_subState = 2;
    }
    if (pThis->m79C_homingStrength < 0x28F)
    {
        pThis->m79C_homingStrength += 0x14;
    }
    if (pThis->m7A0_damping < 0xCCC)
    {
        pThis->m7A0_damping += 0xCC;
    }

    {
        s32 x = MTH_Mul(pThis->mD0_targetPosition.m0_X - pThis->m70_position.m0_X, pThis->m79C_homingStrength);
        s32 y = MTH_Mul(pThis->mD0_targetPosition.m4_Y - pThis->m70_position.m4_Y, pThis->m79C_homingStrength);
        s32 z = MTH_Mul(pThis->mD0_targetPosition.m8_Z - pThis->m70_position.m8_Z, pThis->m79C_homingStrength);
        pThis->m58_acceleration.m0_X += x;
        pThis->m58_acceleration.m4_Y += y;
        pThis->m58_acceleration.m8_Z += z;
        pThis->m64_velocity += pThis->m58_acceleration;
        x = MTH_Mul(pThis->m64_velocity.m0_X, pThis->m7A0_damping);
        y = MTH_Mul(pThis->m64_velocity.m4_Y, pThis->m7A0_damping);
        z = MTH_Mul(pThis->m64_velocity.m8_Z, pThis->m7A0_damping);
        pThis->m64_velocity.m0_X -= x;
        pThis->m64_velocity.m4_Y -= y;
        pThis->m64_velocity.m8_Z -= z;
        pThis->m70_position += pThis->m64_velocity;
        pThis->m58_acceleration.m8_Z = 0;
        pThis->m58_acceleration.m4_Y = 0;
        pThis->m58_acceleration.m0_X = 0;
    }

    {
        sVec3_FP toCamera = pThis->m94_cameraPosition - pThis->m70_position;
        s32 side = (s32)MTH_Mul(toCamera.m8_Z, pThis->m64_velocity.m0_X) + (s32)MTH_Mul(-toCamera.m4_Y, pThis->m64_velocity.m8_Z);
        s32 cameraPush;
        if (side < 1)
        {
            pThis->mC4_yawAcceleration += MTH_Mul(signExtend28(0xE38E38 - pThis->mCC_yaw), 0x3333);
            cameraPush = -0x1000;
        }
        else
        {
            pThis->mC4_yawAcceleration += MTH_Mul(signExtend28((s32)(0xFF1C71C8u - (u32)pThis->mCC_yaw)), 0x3333);
            cameraPush = 0x1000;
        }
        s32 distanceSquared = (s32)MTH_Mul(toCamera.m0_X, toCamera.m0_X) + (s32)MTH_Mul(toCamera.m4_Y, toCamera.m4_Y) + (s32)MTH_Mul(toCamera.m8_Z, toCamera.m8_Z);
        if ((s32)MTH_Mul(0x6000, 0x6000) < distanceSquared)
        {
            sVec3_FP pull;
            pull.m0_X = MTH_Mul(pThis->m70_position.m0_X - pThis->m94_cameraPosition.m0_X, 0x1999);
            pull.m4_Y = MTH_Mul(pThis->m70_position.m4_Y - pThis->m94_cameraPosition.m4_Y, 0x1999);
            pull.m8_Z = MTH_Mul(pThis->m70_position.m8_Z - pThis->m94_cameraPosition.m8_Z, 0x1999);
            pThis->m7C_cameraAcceleration += pull;
        }
        else
        {
            distanceSquared = (s32)MTH_Mul(toCamera.m0_X, toCamera.m0_X) + (s32)MTH_Mul(toCamera.m4_Y, toCamera.m4_Y) + (s32)MTH_Mul(toCamera.m8_Z, toCamera.m8_Z);
            if (distanceSquared < (s32)MTH_Mul(0x1800, 0x1800))
            {
                pThis->m7C_cameraAcceleration.m0_X += cameraPush;
            }
        }
    }

    {
        pThis->m88_cameraVelocity += pThis->m7C_cameraAcceleration;
        s32 x = MTH_Mul(pThis->m88_cameraVelocity.m0_X, 0xB333);
        s32 y = MTH_Mul(pThis->m88_cameraVelocity.m4_Y, 0xB333);
        s32 z = MTH_Mul(pThis->m88_cameraVelocity.m8_Z, 0xB333);
        pThis->m88_cameraVelocity.m0_X -= x;
        pThis->m88_cameraVelocity.m4_Y -= y;
        pThis->m88_cameraVelocity.m8_Z -= z;
        pThis->m94_cameraPosition += pThis->m88_cameraVelocity;
        pThis->m7C_cameraAcceleration.m8_Z = 0;
        pThis->m7C_cameraAcceleration.m4_Y = 0;
        pThis->m7C_cameraAcceleration.m0_X = 0;
    }

    pThis->mC8_yawVelocity += pThis->mC4_yawAcceleration;
    pThis->mC8_yawVelocity -= MTH_Mul(pThis->mC8_yawVelocity, 0xB333);
    pThis->mCC_yaw += pThis->mC8_yawVelocity;
    pThis->mCC_yaw &= 0xFFFFFFF;
    pThis->mC4_yawAcceleration = 0;
    gBattleManager->m10_battleOverlay->m8_gridTask->m64_cameraRotationTarget.m8_Z = pThis->mCC_yaw;
    battleEngine_resetCameraInterpolation();

    {
        s32 heading = atan2_FP(pThis->m64_velocity.m4_Y, pThis->m64_velocity.m0_X);
        s32 x = MTH_Mul(signExtend28(-(s32)pThis->mB8_rotation.m0_X), 0x3333);
        s32 y = MTH_Mul(signExtend28(-(s32)pThis->mB8_rotation.m4_Y), 0x3333);
        s32 z = MTH_Mul(signExtend28(heading - (s32)pThis->mB8_rotation.m8_Z), 0x3333);
        pThis->mA0_rotationAcceleration.m0_X += x;
        pThis->mA0_rotationAcceleration.m4_Y += y;
        pThis->mA0_rotationAcceleration.m8_Z += z;
        pThis->mAC_rotationVelocity += pThis->mA0_rotationAcceleration;
        x = MTH_Mul(pThis->mAC_rotationVelocity.m0_X, 0xB333);
        y = MTH_Mul(pThis->mAC_rotationVelocity.m4_Y, 0xB333);
        z = MTH_Mul(pThis->mAC_rotationVelocity.m8_Z, 0xB333);
        pThis->mAC_rotationVelocity.m0_X -= x;
        pThis->mAC_rotationVelocity.m4_Y -= y;
        pThis->mAC_rotationVelocity.m8_Z -= z;
        pThis->mB8_rotation += pThis->mAC_rotationVelocity;
        pThis->mB8_rotation.m0_X = (s32)pThis->mB8_rotation.m0_X & 0xFFFFFFF;
        pThis->mB8_rotation.m4_Y = (s32)pThis->mB8_rotation.m4_Y & 0xFFFFFFF;
        pThis->mB8_rotation.m8_Z = (s32)pThis->mB8_rotation.m8_Z & 0xFFFFFFF;
        pThis->mA0_rotationAcceleration.m8_Z = 0;
        pThis->mA0_rotationAcceleration.m4_Y = 0;
        pThis->mA0_rotationAcceleration.m0_X = 0;
    }

    {
        sVec3_FP toTarget = pThis->m70_position - pThis->mD0_targetPosition;
        pThis->m7AC_stepCount++;
        if (pThis->m7AC_stepCount < 0x11)
        {
            pThis->mDC_trails[pThis->m7AC_stepCount - 1].m18_active = 1;
        }
        if (pThis->m7A8_maxSteps < pThis->m7AC_stepCount)
        {
            pThis->m7B0_finished = 1;
        }
        s32 distanceSquared = (s32)MTH_Mul(toTarget.m0_X, toTarget.m0_X) + (s32)MTH_Mul(toTarget.m4_Y, toTarget.m4_Y) + (s32)MTH_Mul(toTarget.m8_Z, toTarget.m8_Z);
        if ((s32)MTH_Mul(0x5000, 0x5000) <= distanceSquared)
        {
            return;
        }
    }

    pThis->m79C_homingStrength = 0x147;
    pThis->m7A0_damping = 0;
    if (pThis->m7B0_finished == 0)
    {
        sBattleTargetable* pTargetable = pTargetSystem->m0_enemyTargetables[pThis->m7A6_targetIndex]->m4_targetable;
        if ((pTargetable->m50_flags & 2) == 0)
        {
            s16 damage = phantomSlasher_getBaseDamage(0x132);
            damage = computeResistanceDamage(pTargetable, damage, 2);
            applyDamageToEnnemy(pTargetable, damage, getBattleTargetablePosition(*pTargetable), 3, pThis->m64_velocity, 0x2000);
            urchinFormation_createFadeTask(pThis, 0xC210, 0xFFFF, 5, 0xFFFF, 0xC210, 0x14);
        }
        pThis->m7A6_targetIndex++;
        if ((s32)pThis->m7A6_targetIndex == pTargetSystem->m20A_numSelectableEnemies)
        {
            pThis->m7B0_finished = 1;
        }
        return;
    }
    pThis->m7A5_subState = 2;

finish:
    battleGrid_setCameraFov(0x238E38E);
    battleEngine_restoreCameraAfterEnemyAttack();
    battleEngine_resetBattleCameraPreset();
    pThis->getTask()->markFinished();
}

// BTL_A3::06083bee
static void sHuntingScytheTask_Update(sHuntingScytheTask* pThis)
{
    pThis->m7AA_globalTimer++;
    switch (pThis->m7A4_state)
    {
    case 0:
        if (fileInfoStruct.m2C_allocatedHead != nullptr)
        {
            return;
        }
        pThis->m7A5_subState = 0;
        pThis->m7A4_state++;
        huntingScythe_updateWindUp(pThis);
        break;
    case 1:
        huntingScythe_updateWindUp(pThis);
        break;
    case 2:
        huntingScythe_updateFlight(pThis);
        break;
    default:
        break;
    }
}

// BTL_A3::06083b08
void berserk_createHuntingScythe(s_battleEngine* pThis)
{
    static const sHuntingScytheTask::TypedTaskDefinition definition = {
        nullptr,
        &sHuntingScytheTask_Update,
        nullptr,
        &sHuntingScytheTask_Delete,
    };

    sHuntingScytheTask* pNewTask = createSubTaskWithCopy<sHuntingScytheTask>(pThis, &definition);
    if (pNewTask == nullptr)
    {
        return;
    }

    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    pNewTask->m7B8_hasCamera = 0;
    pNewTask->m7A6_targetIndex = 0;
    pNewTask->m7B0_finished = 0;
    pNewTask->m7B4_returnToCenter = 1;
    pNewTask->m7AA_globalTimer = 0;
    pNewTask->m7AC_stepCount = 0;
    pNewTask->m7A4_state = 0;
    pNewTask->m79C_homingStrength = 0x147;
    pNewTask->m7A0_damping = 0;
    pNewTask->m7AE_animationTimer = 0;
    pNewTask->m_fileBundle = nullptr;
    if (pTargetSystem->m20A_numSelectableEnemies == 0)
    {
        pNewTask->m7B0_finished = 1;
    }
    else
    {
        s32 i = 0;
        while ((i < pTargetSystem->m20A_numSelectableEnemies) &&
            ((pTargetSystem->m0_enemyTargetables[i]->m4_targetable == nullptr) ||
            ((pTargetSystem->m0_enemyTargetables[i]->m4_targetable->m50_flags & 0x140003) != 0) ||
            (pTargetSystem->m0_enemyTargetables[i]->m0_isActive < 1)))
        {
            pNewTask->m7A6_targetIndex++;
            i++;
        }
        if ((s32)pNewTask->m7A6_targetIndex == pTargetSystem->m20A_numSelectableEnemies)
        {
            pNewTask->m7B0_finished = 1;
        }
    }
}

//=============================================================================
// Energy Prism
//=============================================================================

struct sEnergyPrismMotion
{
    sVec3_FP m0_position;
    s16 mC_damageBonus;
    fixedPoint m10_speed;
    u8 m14_state;
    u8 m15_type;
    s32 m18_forced;
    sVec3_FP m1C_rotation;
    struct sNoise
    {
        s16 m28_period;
        s16 m2A_countdown;
    };
    union
    {
        s32 m28;
        sNoise m28_noise;
    };
    union
    {
        s32 m2C;
        u8 m2C_petals;
    };
    s32 m30;
    s32 m34;
    s32 m38;
    s32 m3C;
    s32 m40;
    s32 m44;
    s32 m48;
    s32 m4C;
    s32 m50;
    // size 0x54
};

struct sEnergyPrismTask : public s_workAreaTemplateWithCopy<sEnergyPrismTask>
{
    std::array<s32, 4> m8_perQuadrantAltitude;
    void (*m18_motionFunc)(sEnergyPrismMotion*, sVec3_FP*);
    sEnergyPrismMotion m1C_motion;
    sBeamTrail m70_trail;
    sVec3_FP m88_beamSource;
    sVec3_FP m94_targetPosition;
    sVec3_FP mA0_beamEndpoint;
    sVec3_FP mAC_cameraPosition;
    fixedPoint mB8_trackProgress;
    fixedPoint mBC_trackSpeed;
    s32 mC0_rotationAngle;
    s32 mC4_rotationSpeed;
    s8 mC8_state;
    s16* mCC_targetList;
    s16 mD0_timer;
    u16 mD2_targetIndex;
    s32 mD4_hasHit;
    s32 mD8_isActive;
    s32 mDC_hasCamera;
    s32 mE0_hasLightEffect;
    // size 0xE4
};

// BTL_A3::0608bb78
static void energyPrism_motionNoise(sEnergyPrismMotion* pThis, sVec3_FP* pSource)
{
    if (pThis->m14_state == 0)
    {
        if (((randomNumber() & 7) == 0) || (pThis->m18_forced != 0))
        {
            pThis->m28_noise.m28_period = 5;
            pThis->m28_noise.m2A_countdown = 0;
            pThis->m10_speed = 0x51E;
            pThis->mC_damageBonus = 600;
        }
        else
        {
            pThis->m28_noise.m2A_countdown = 0;
            pThis->m28_noise.m28_period = 0;
            pThis->m10_speed = 0xCCC;
        }
        pThis->m14_state++;
    }
    else if (pThis->m14_state != 1)
    {
        return;
    }

    s16 countdown = pThis->m28_noise.m2A_countdown - 1;
    pThis->m28_noise.m2A_countdown = countdown;
    if (countdown < 0)
    {
        s32 radius = MTH_Mul(randomNumber() >> 16, 0x19000);
        s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 y = MTH_Mul(getSin((u32)angle >> 16), radius);
        radius = MTH_Mul(randomNumber() >> 16, 0x19000);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 horizontal = MTH_Mul(getCos((u32)angle >> 16), radius);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 z = MTH_Mul(getSin((u32)angle >> 16), horizontal);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 x = MTH_Mul(getCos((u32)angle >> 16), horizontal);
        pThis->m0_position.m0_X = x + pSource->m0_X;
        pThis->m0_position.m4_Y = y + pSource->m4_Y;
        pThis->m0_position.m8_Z = z + pSource->m8_Z;
        pThis->m28_noise.m2A_countdown = pThis->m28_noise.m28_period;
    }
}

// BTL_A3::0608bcfc
static void energyPrism_motionEllipse(sEnergyPrismMotion* pThis, sVec3_FP* pSource)
{
    if (pThis->m14_state == 0)
    {
        pThis->m28 = MTH_Mul(randomNumber() >> 16, 0x19000) + 0xA000;
        pThis->m2C = MTH_Mul(randomNumber() >> 16, 0x19000) + 0xA000;
        pThis->m30 = 0;
        pThis->m34 = MTH_Mul(randomNumber() >> 16, 0x11C71C7) + 0x38E38E;
        pThis->m14_state++;
    }
    if (pThis->m14_state == 1)
    {
        pThis->m38 = MTH_Mul(getCos((u32)pThis->m30 >> 16), pThis->m28) - pThis->m28;
        pThis->m3C = MTH_Mul(getSin((u32)pThis->m30 >> 16), pThis->m2C);
        pThis->m40 = 0;
        pThis->m30 += pThis->m34;
    }
    pThis->m10_speed = 0x51E;
    battleEngineSub1_UpdateSub2(&pThis->m0_position, *pSource, sVec3_FP(pThis->m38, pThis->m3C, pThis->m40), pThis->m1C_rotation);
}

// BTL_A3::0608be14
static void energyPrism_motionRose(sEnergyPrismMotion* pThis, sVec3_FP* pSource)
{
    if (pThis->m14_state == 0)
    {
        pThis->m28 = MTH_Mul(randomNumber() >> 16, 0x14000) + 0x1E000;
        pThis->m2C_petals = (u8)((s32)MTH_Mul(randomNumber() >> 16, 3) + 2);
        pThis->m30 = 0;
        s32 angleSpeed = MTH_Mul(randomNumber() >> 16, 0x38E38E) + 0x38E38E;
        pThis->m34 = (s32)intDivide(pThis->m2C_petals, angleSpeed);
        pThis->m44 = 0;
        pThis->m14_state++;
    }
    if (pThis->m14_state == 1)
    {
        s32 radius = MTH_Mul(getSin((u32)((u32)pThis->m30 * pThis->m2C_petals) >> 16), pThis->m28);
        pThis->m38 = MTH_Mul(getCos((u32)pThis->m30 >> 16), radius);
        pThis->m3C = MTH_Mul(getSin((u32)pThis->m30 >> 16), radius);
        pThis->m40 = 0;
        pThis->m30 += pThis->m34;
    }
    battleEngineSub1_UpdateSub2(&pThis->m0_position, *pSource, sVec3_FP(pThis->m38, pThis->m3C, pThis->m40), pThis->m1C_rotation);
    if (pThis->m44 == 0)
    {
        pThis->m10_speed = 0xA3D;
        if ((randomNumber() & 3) == 0)
        {
            pThis->m44 = 1;
            pThis->m30 &= 0xFFFFFFF;
        }
    }
    else if ((s32)((u32)pThis->m30 * pThis->m2C_petals) < 0x25C71C71)
    {
        pThis->m10_speed = 0;
    }
    else
    {
        pThis->m10_speed = 0x1999;
    }
}

// BTL_A3::0608bff0
static void energyPrism_motionEvolute(sEnergyPrismMotion* pThis, sVec3_FP* pSource)
{
    if (pThis->m14_state == 0)
    {
        pThis->m28 = MTH_Mul(randomNumber() >> 16, 0x1E000) + 0x14000;
        pThis->m2C = MTH_Mul(randomNumber() >> 16, 0x1E000) + 0x14000;
        pThis->m30 = 0;
        pThis->m34 = MTH_Mul(randomNumber() >> 16, 0x71C71C) + 0x38E38E;
        pThis->m1C_rotation.m4_Y = gBattleManager->m10_battleOverlay->m18_dragon->m14_rotation.m4_Y;
        pThis->m1C_rotation.m8_Z = 0;
        pThis->m1C_rotation.m0_X = 0;
        pThis->m14_state++;
    }
    if (pThis->m14_state == 1)
    {
        fixedPoint sinValue = getSin((u32)pThis->m30 >> 16);
        fixedPoint sinCube = MTH_Mul_5_6(sinValue, sinValue, sinValue);
        fixedPoint cosValue = getCos((u32)pThis->m30 >> 16);
        fixedPoint cosCube = MTH_Mul_5_6(cosValue, cosValue, cosValue);
        pThis->m38 = MTH_Mul(pThis->m28, cosCube) - pThis->m28;
        pThis->m3C = MTH_Mul(pThis->m28, sinCube);
        pThis->m40 = 0;
        pThis->m30 += pThis->m34;
    }
    if (pThis->m30 < 0x11C71C71)
    {
        pThis->m10_speed = 0;
    }
    else
    {
        pThis->m10_speed = 0xCCC;
    }
    battleEngineSub1_UpdateSub2(&pThis->m0_position, *pSource, sVec3_FP(pThis->m38, pThis->m3C, pThis->m40), pThis->m1C_rotation);
}

// BTL_A3::0608c174
static void energyPrism_motionSpring(sEnergyPrismMotion* pThis, sVec3_FP* pSource)
{
    if (pThis->m14_state == 0)
    {
        pThis->m30 = 0;
        pThis->m2C = 0;
        pThis->m28 = 0;
        pThis->m3C = 0;
        pThis->m38 = 0;
        pThis->m34 = 0;
        pThis->m48 = 0;
        pThis->m44 = 0;
        pThis->m40 = 0;
        s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 kickY = MTH_Mul(getSin((u32)angle >> 16), 0xF000);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 horizontal = MTH_Mul(getCos((u32)angle >> 16), 0xF000);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 kickZ = MTH_Mul(getSin((u32)angle >> 16), horizontal);
        angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
        s32 kickX = MTH_Mul(getCos((u32)angle >> 16), horizontal);
        pThis->m4C = MTH_Mul(randomNumber() >> 16, 0x6666);
        pThis->m28 += kickX;
        pThis->m2C += kickY;
        pThis->m30 += kickZ;
        if ((randomNumber() & 1) == 0)
        {
            pThis->m50 = MTH_Mul(randomNumber() >> 16, 0x147);
        }
        else
        {
            pThis->m50 = 0;
        }
        pThis->m10_speed = 0x7AE;
        pThis->m14_state++;
    }
    else if (pThis->m14_state != 1)
    {
        goto updateSpeed;
    }

    {
        s32 forceX = MTH_Mul(-pThis->m40, pThis->m4C);
        s32 forceY = MTH_Mul(-pThis->m44, pThis->m4C);
        s32 forceZ = MTH_Mul(-pThis->m48, pThis->m4C);
        pThis->m28 += forceX;
        pThis->m2C += forceY;
        pThis->m30 += forceZ;
        pThis->m34 += pThis->m28;
        pThis->m38 += pThis->m2C;
        pThis->m3C += pThis->m30;
        s32 dampX = MTH_Mul(pThis->m34, 0);
        s32 dampY = MTH_Mul(pThis->m38, 0);
        s32 dampZ = MTH_Mul(pThis->m3C, 0);
        pThis->m34 -= dampX;
        pThis->m38 -= dampY;
        pThis->m3C -= dampZ;
        pThis->m40 += pThis->m34;
        pThis->m44 += pThis->m38;
        pThis->m48 += pThis->m3C;
        pThis->m30 = 0;
        pThis->m2C = 0;
        pThis->m28 = 0;
    }

updateSpeed:
    pThis->m10_speed = (s32)pThis->m10_speed + pThis->m50;
    if ((s32)pThis->m10_speed > 0xCCC)
    {
        pThis->m10_speed = 0xCCC;
    }
    battleEngineSub1_UpdateSub2(&pThis->m0_position, *pSource, sVec3_FP(pThis->m40, pThis->m44, pThis->m48), pThis->m1C_rotation);
}

// BTL_A3::0608c4b2
static void energyPrism_motionLimacon(sEnergyPrismMotion* pThis, sVec3_FP* pSource)
{
    if (pThis->m14_state == 0)
    {
        pThis->m2C = MTH_Mul(randomNumber() >> 16, 0xF000) + 0xA000;
        pThis->m28 = MTH_Mul(randomNumber() >> 16, 0xF000) + 0xA000 + pThis->m2C;
        pThis->m30 = 0;
        pThis->m34 = 0x71C71C;
        pThis->m1C_rotation.m4_Y = gBattleManager->m10_battleOverlay->m18_dragon->m14_rotation.m4_Y;
        pThis->m1C_rotation.m8_Z = 0;
        pThis->m1C_rotation.m0_X = 0;
        pThis->m14_state++;
    }
    else if (pThis->m14_state != 1)
    {
        goto updateSpeed;
    }

    {
        s32 radius = pThis->m2C - MTH_Mul(getCos((u32)pThis->m30 >> 16), pThis->m28);
        pThis->m38 = MTH_Mul(getCos((u32)pThis->m30 >> 16), radius) - pThis->m2C;
        pThis->m3C = MTH_Mul(getSin((u32)pThis->m30 >> 16), radius);
        pThis->m40 = 0;
        pThis->m30 += pThis->m34;
    }

updateSpeed:
    if (pThis->m30 < 0x11C71C71)
    {
        pThis->m10_speed = 0;
    }
    else
    {
        pThis->m10_speed = 0xCCC;
    }
    battleEngineSub1_UpdateSub2(&pThis->m0_position, *pSource, sVec3_FP(pThis->m38, pThis->m3C, pThis->m40), pThis->m1C_rotation);
}

// BTL_A3::0608c628
static void energyPrism_motionSpiral(sEnergyPrismMotion* pThis, sVec3_FP* pSource)
{
    if (pThis->m14_state == 0)
    {
        pThis->m2C = 0;
        pThis->m28 = MTH_Mul(randomNumber() >> 16, 0x1800) + 0x800;
        pThis->m30 = 0;
        pThis->m34 = 0x71C71C;
        pThis->m14_state++;
    }
    else if (pThis->m14_state != 1)
    {
        goto updateSpeed;
    }

    pThis->m2C += pThis->m28;
    pThis->m38 = MTH_Mul(getCos((u32)pThis->m30 >> 16), pThis->m2C);
    pThis->m3C = MTH_Mul(getSin((u32)pThis->m30 >> 16), pThis->m2C);
    pThis->m40 = 0;
    pThis->m30 += pThis->m34;

updateSpeed:
    if (pThis->m30 < 0x11C71C71)
    {
        pThis->m10_speed = 0;
    }
    else
    {
        pThis->m10_speed = 0xCCC;
    }
    battleEngineSub1_UpdateSub2(&pThis->m0_position, *pSource, sVec3_FP(pThis->m38, pThis->m3C, pThis->m40), pThis->m1C_rotation);
}

// BTL_A3::0608c732
static void energyPrism_motionTorus(sEnergyPrismMotion* pThis, sVec3_FP* pSource)
{
    if (pThis->m14_state == 0)
    {
        pThis->m28 = 0;
        pThis->m2C = 0x1555555;
        pThis->m30 = 0;
        pThis->m34 = 0x2D82D8;
        if (((randomNumber() & 7) == 0) || (pThis->m18_forced != 0))
        {
            pThis->m44 = 0;
            pThis->m48 = 0x14000;
            pThis->mC_damageBonus = 1000;
        }
        else
        {
            pThis->m44 = 0x14000;
            pThis->m48 = MTH_Mul(randomNumber() >> 16, 0xA000) + 0x5000;
            pThis->m1C_rotation.m4_Y = gBattleManager->m10_battleOverlay->m18_dragon->m14_rotation.m4_Y;
        }
        pThis->m14_state++;
    }
    else if (pThis->m14_state != 1)
    {
        goto updateSpeed;
    }

    pThis->m38 = MTH_Mul(getCos((u32)pThis->m30 >> 16), pThis->m44 + MTH_Mul(getCos((u32)pThis->m28 >> 16), pThis->m48));
    pThis->m3C = MTH_Mul(getSin((u32)pThis->m30 >> 16), pThis->m44 + MTH_Mul(getCos((u32)pThis->m28 >> 16), pThis->m48));
    pThis->m40 = MTH_Mul(getSin((u32)pThis->m28 >> 16), pThis->m48);
    pThis->m28 += pThis->m2C;
    pThis->m30 += pThis->m34;

updateSpeed:
    if (pThis->m30 < 0x10000000)
    {
        pThis->m10_speed = 0;
    }
    else
    {
        pThis->m10_speed = 0xCCC;
    }
    battleEngineSub1_UpdateSub2(&pThis->m0_position, *pSource, sVec3_FP(pThis->m38, pThis->m3C, pThis->m40), pThis->m1C_rotation);
}

// BTL_A3::0608b5ac
static void energyPrism_initMotion(sEnergyPrismTask* pThis)
{
    s32 tier;
    pThis->m1C_motion.m18_forced = 0;
    if ((s16)mainGameState.gameStats.m10_currentHP < ((s16)mainGameState.gameStats.mB8_maxHP >> 4))
    {
        tier = 2;
    }
    else if ((s16)mainGameState.gameStats.m10_currentHP < ((s16)mainGameState.gameStats.mB8_maxHP >> 2))
    {
        tier = 1;
        if ((randomNumber() & 1) == 0)
        {
            pThis->m1C_motion.m18_forced = 1;
        }
    }
    else
    {
        tier = 0;
    }

    if (tier == 2)
    {
        if (((s32)MTH_Mul(randomNumber() >> 16, 3) & 0xFF) == 0)
        {
            pThis->m1C_motion.m15_type = 7;
            pThis->m1C_motion.m18_forced = 1;
        }
        else
        {
            pThis->m1C_motion.m15_type = 4;
        }
    }
    else
    {
        pThis->m1C_motion.m15_type = (u8)(s32)MTH_Mul(randomNumber() >> 16, 8);
    }

    switch (pThis->m1C_motion.m15_type)
    {
    case 1: pThis->m18_motionFunc = &energyPrism_motionEllipse; break;
    case 2: pThis->m18_motionFunc = &energyPrism_motionRose; break;
    case 3: pThis->m18_motionFunc = &energyPrism_motionEvolute; break;
    case 4: pThis->m18_motionFunc = &energyPrism_motionSpring; break;
    case 5: pThis->m18_motionFunc = &energyPrism_motionLimacon; break;
    case 6: pThis->m18_motionFunc = &energyPrism_motionSpiral; break;
    case 7: pThis->m18_motionFunc = &energyPrism_motionTorus; break;
    default: pThis->m18_motionFunc = &energyPrism_motionNoise; break;
    }

    pThis->m1C_motion.m14_state = 0;
    pThis->m1C_motion.mC_damageBonus = 0;
    s32 radius = MTH_Mul(randomNumber() >> 16, 0x10000000);
    s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    pThis->m1C_motion.m1C_rotation.m4_Y = MTH_Mul(getSin((u32)angle >> 16), radius);
    radius = MTH_Mul(randomNumber() >> 16, 0x10000000);
    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    s32 horizontal = MTH_Mul(getCos((u32)angle >> 16), radius);
    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    pThis->m1C_motion.m1C_rotation.m8_Z = MTH_Mul(getSin((u32)angle >> 16), horizontal);
    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    pThis->m1C_motion.m1C_rotation.m0_X = MTH_Mul(getCos((u32)angle >> 16), horizontal);
}

// BTL_A3::0608b7c0
static void energyPrism_pickTarget(sEnergyPrismTask* pThis)
{
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;
    pThis->mCC_targetList = (s16*)allocateHeapForTask(pThis, pTargetSystem->m20A_numSelectableEnemies * sizeof(s16));
    for (s32 i = 0; i < pTargetSystem->m20A_numSelectableEnemies; i++)
    {
        pThis->mCC_targetList[i] = i;
    }
    for (s32 i = 0; i < pTargetSystem->m20A_numSelectableEnemies; i++)
    {
        s32 j = MTH_Mul(randomNumber() >> 16, pTargetSystem->m20A_numSelectableEnemies - i) + i;
        s16 temp = pThis->mCC_targetList[i];
        pThis->mCC_targetList[i] = pThis->mCC_targetList[j];
        pThis->mCC_targetList[j] = temp;
    }
    for (s32 i = 0; i < pTargetSystem->m20A_numSelectableEnemies; i++)
    {
        if (((pTargetSystem->m0_enemyTargetables[pThis->mCC_targetList[i]]->m4_targetable != nullptr) && ((pTargetSystem->m0_enemyTargetables[pThis->mCC_targetList[i]]->m4_targetable->m50_flags & 0x140003) == 0) && (pTargetSystem->m0_enemyTargetables[pThis->mCC_targetList[i]]->m0_isActive > 0)))
        {
            pThis->mD2_targetIndex = pThis->mCC_targetList[i];
            pThis->m94_targetPosition = *getBattleTargetablePosition(*pTargetSystem->m0_enemyTargetables[pThis->mD2_targetIndex]->m4_targetable);
            return;
        }
        if (i == pTargetSystem->m20A_numSelectableEnemies - 1)
        {
            pThis->mD4_hasHit = 1;
            pThis->m94_targetPosition = gBattleManager->m10_battleOverlay->m4_battleEngine->mC_battleCenter;
            return;
        }
    }
}

// BTL_A3::0608b56a
static void sEnergyPrismTask_Delete(sEnergyPrismTask* pThis)
{
    if (pThis->mDC_hasCamera != 0)
    {
        battleEngine_restoreCameraAfterEnemyAttack();
    }
    if (pThis->mE0_hasLightEffect != 0)
    {
        energyPrism_restoreLighting();
    }
    gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
}

// BTL_A3::0608b9d0
static void energyPrism_applyDamage(sEnergyPrismTask* pThis)
{
    static const s16 baseDamageTable[8] = { 0x172, 0x17C, 0x320, 0x1A4, 0xA, 0x19A, 0x186, 0x190 }; // BTL_A3::060ad414
    sBattleTargetable* pTargetable = gBattleManager->m10_battleOverlay->mC_targetSystem->m0_enemyTargetables[pThis->mD2_targetIndex]->m4_targetable;
    fixedPoint progress = pThis->mB8_trackProgress - pThis->mBC_trackSpeed;
    s32 x = MTH_Mul(pThis->m94_targetPosition.m0_X - pThis->m1C_motion.m0_position.m0_X, progress);
    s32 y = MTH_Mul(pThis->m94_targetPosition.m4_Y - pThis->m1C_motion.m0_position.m4_Y, progress);
    s32 z = MTH_Mul(pThis->m94_targetPosition.m8_Z - pThis->m1C_motion.m0_position.m8_Z, progress);
    sVec3_FP direction;
    direction.m0_X = pThis->mA0_beamEndpoint.m0_X - (pThis->m1C_motion.m0_position.m0_X + x);
    direction.m4_Y = pThis->mA0_beamEndpoint.m4_Y - (pThis->m1C_motion.m0_position.m4_Y + y);
    direction.m8_Z = pThis->mA0_beamEndpoint.m8_Z - (pThis->m1C_motion.m0_position.m8_Z + z);
    s16 damage = phantomSlasher_getBaseDamage(baseDamageTable[pThis->m1C_motion.m15_type] + pThis->m1C_motion.mC_damageBonus);
    damage = computeResistanceDamage(pTargetable, damage, 2);
    applyDamageToEnnemy(pTargetable, damage, &pThis->mA0_beamEndpoint, 3, direction, 0x2000);
}

// BTL_A3::0608b080
static void sEnergyPrismTask_Update(sEnergyPrismTask* pThis)
{
    static const quadColor sparkColors = { 0xFFF0, 0xFFF0, 0xFFF0, 0xFFF0 }; // BTL_A3::060ad424
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;

    pThis->m88_beamSource += pEngine->m1A0_battleAutoScrollDelta;
    if ((pThis->mD4_hasHit == 0) && ((pTargetSystem->m0_enemyTargetables[pThis->mD2_targetIndex]->m4_targetable != nullptr) && ((pTargetSystem->m0_enemyTargetables[pThis->mD2_targetIndex]->m4_targetable->m50_flags & 0x140003) == 0) && (pTargetSystem->m0_enemyTargetables[pThis->mD2_targetIndex]->m0_isActive > 0)))
    {
        pThis->m94_targetPosition = *getBattleTargetablePosition(*pTargetSystem->m0_enemyTargetables[pThis->mD2_targetIndex]->m4_targetable);
    }
    else
    {
        pThis->m94_targetPosition += pEngine->m1A0_battleAutoScrollDelta;
    }

    pThis->mC0_rotationAngle += pThis->mC4_rotationSpeed;
    if (pThis->mC0_rotationAngle < 0xEAAAAAB)
    {
        if (pThis->mC0_rotationAngle < 0x1555555)
        {
            pThis->mC4_rotationSpeed = 0x111111;
        }
    }
    else
    {
        pThis->mC4_rotationSpeed = -0x111111;
    }
    berserkCameraOrbit(&pThis->mAC_cameraPosition, pThis->mC0_rotationAngle, pThis->m8_perQuadrantAltitude.data());

    if (pThis->mC8_state == 0)
    {
        pThis->mD8_isActive = 1;
        if (((s32)pThis->mB8_trackProgress > 0xFFFF) || (pThis->mD0_timer-- < 0))
        {
            if (((pTargetSystem->m0_enemyTargetables[pThis->mD2_targetIndex]->m4_targetable != nullptr) && ((pTargetSystem->m0_enemyTargetables[pThis->mD2_targetIndex]->m4_targetable->m50_flags & 0x140003) == 0) && (pTargetSystem->m0_enemyTargetables[pThis->mD2_targetIndex]->m0_isActive > 0)))
            {
                energyPrism_applyDamage(pThis);
                pThis->mD4_hasHit = 1;
            }
            pThis->mC8_state++;
            pThis->mD0_timer = 0x29;
            battleEngine_setDesiredCameraPositionPointer(&pThis->m94_targetPosition);
            createHitSparkTask(pThis, dramAllocatorEnd[0].mC_fileBundle, &BTL_GenericData::m_0x60ae454_animatedQuad, &pThis->m94_targetPosition, 0xA000, 1, 0x28, &sparkColors);
            berserk_createHitFlashFade(pThis, 0x4A, 0xA8E7, 0xFE94, 2, 0xFE94, 0xA8E7, 0xF);
        }
    }
    else if (pThis->mC8_state == 1)
    {
        if ((s32)pThis->mB8_trackProgress > 0x20000)
        {
            pThis->mD8_isActive = 0;
            if (pThis->mDC_hasCamera != 0)
            {
                battleEngine_restoreCameraAfterEnemyAttack();
                pThis->m70_trail.mC_growthStep = 1;
                pThis->mDC_hasCamera = 0;
            }
        }
        if (pThis->mD0_timer-- < 0)
        {
            pThis->getTask()->markFinished();
            return;
        }
    }

    if (pThis->mD8_isActive != 0)
    {
        pThis->m18_motionFunc(&pThis->m1C_motion, &pThis->m88_beamSource);
        sVec3_FP& origin = pThis->m1C_motion.m0_position;
        s32 x = MTH_Mul(pThis->m94_targetPosition.m0_X - origin.m0_X, pThis->mB8_trackProgress);
        s32 y = MTH_Mul(pThis->m94_targetPosition.m4_Y - origin.m4_Y, pThis->mB8_trackProgress);
        s32 z = MTH_Mul(pThis->m94_targetPosition.m8_Z - origin.m8_Z, pThis->mB8_trackProgress);
        pThis->mA0_beamEndpoint.m0_X = origin.m0_X + x;
        pThis->mA0_beamEndpoint.m4_Y = origin.m4_Y + y;
        pThis->mA0_beamEndpoint.m8_Z = origin.m8_Z + z;
        laserBerserk_shiftTrailSegments(&pThis->m70_trail, &pThis->mA0_beamEndpoint, &pEngine->m1A0_battleAutoScrollDelta);
        pThis->mBC_trackSpeed = pThis->m1C_motion.m10_speed;
        pThis->mB8_trackProgress += pThis->mBC_trackSpeed;
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1E])
    {
        static const char* motionNames[8] = { "NOISE          ", "ELLIPS         ", "X-LEAVED ROSE  ", "EVOLUTE ELLIPSE", "S.H.MOTION     ", "LIMACON        ", "SPIRAL         ", "TORUS          " };
        vdp2DebugPrintSetPosition(0xD, 5);
        vdp2PrintfSmallFont(motionNames[(pThis->m1C_motion.m15_type < 8) ? pThis->m1C_motion.m15_type : 0]);
    }
}

// BTL_A3::0608b52a
static void sEnergyPrismTask_Draw(sEnergyPrismTask* pThis)
{
    if (pThis->mD8_isActive != 0)
    {
        laserBerserk_drawTrail(&pThis->m70_trail);
    }
    if (pThis->mE0_hasLightEffect != 0)
    {
        sVec3_FP viewPos;
        transformAndAddVecByCurrentMatrix(&pThis->mA0_beamEndpoint, &viewPos);
        setupPointLight(viewPos.m0_X, viewPos.m4_Y, viewPos.m8_Z, 0x1E000);
    }
}

// BTL_A3::0608add8
void berserk_createEnergyPrism(s_battleEngine* pThis)
{
    static const sEnergyPrismTask::TypedTaskDefinition definition = {
        nullptr,
        &sEnergyPrismTask_Update,
        &sEnergyPrismTask_Draw,
        &sEnergyPrismTask_Delete,
    };

    sEnergyPrismTask* pNewTask = createSubTaskWithCopy<sEnergyPrismTask>(pThis, &definition);
    if ((pNewTask == nullptr) || (gBattleManager->m10_battleOverlay->mC_targetSystem->m20A_numSelectableEnemies == 0))
    {
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
        return;
    }

    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    s_battleGrid* pGrid = gBattleManager->m10_battleOverlay->m8_gridTask;

    pNewTask->mD4_hasHit = 0;
    pNewTask->mD8_isActive = 0;
    pNewTask->mDC_hasCamera = 0;
    pNewTask->mE0_hasLightEffect = 0;
    energyPrism_initMotion(pNewTask);
    pNewTask->m88_beamSource = pDragon->mFC_hotpoints[2];
    pNewTask->m88_beamSource -= gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta;
    energyPrism_pickTarget(pNewTask);
    pNewTask->mA0_beamEndpoint = pDragon->mFC_hotpoints[2];
    pNewTask->m4_vd1Allocation = dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation;
    laserBerserk_initTrailBuffer(&pNewTask->m70_trail, pNewTask, &pNewTask->mA0_beamEndpoint, pNewTask->m4_vd1Allocation->m4_vdp1Memory, g_BTL_GenericData->getSaturnPtr(0x060acbe0));
    pNewTask->mC0_rotationAngle = 0x1555555;
    pNewTask->mC4_rotationSpeed = 0x111111;
    initPerQuadrantCameraAltitude(pNewTask->m8_perQuadrantAltitude.data());
    berserkCameraOrbit(&pNewTask->mAC_cameraPosition, pNewTask->mC0_rotationAngle, pNewTask->m8_perQuadrantAltitude.data());
    battleEngine_enableAttackCamera();
    battleEngine_setCurrentCameraPositionPointer(&pNewTask->mAC_cameraPosition);
    battleEngine_setDesiredCameraPositionPointer(&pNewTask->mA0_beamEndpoint);
    battleEngine_resetCameraInterpolation();
    pNewTask->mDC_hasCamera = 1;
    gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m20000 = 1;
    syncM68KSoundCPU();

    sVec3_FP lightColor;
    battleResultScreen_updateSub0(0x1F, 0x1F, 0x1F, &lightColor);
    battleGrid_setupLightInterpolation(0, pGrid->m1CC_lightColor, lightColor);
    sVec3_FP lightFalloff;
    battleResultScreen_updateSub0(0x02, 0x08, 0x08, &lightFalloff);
    battleGrid_setupLightInterpolation2(0, pGrid->m1E4_lightFalloff0, lightFalloff);
    energyPrism_initLightEffect();

    pNewTask->mE0_hasLightEffect = 1;
    pNewTask->mB8_trackProgress = 0;
    pNewTask->mBC_trackSpeed = 0x28F;
    pNewTask->mD0_timer = 300;
    pNewTask->mC8_state = 0;
    playSystemSoundEffect(8);
}

//=============================================================================
// Vengeance Orbs shield visual
//=============================================================================

struct sVengeanceOrb
{
    sAnimatedQuad m0_quad;
    const quadColor* m8_gouraudColors;
    sVec3_FP mC_startPosition;
    sVec3_FP m18_targetPosition;
    sVec3_FP m24_position;
    sVec3_FP m30_acceleration;
    sVec3_FP m3C_velocity;
    sVec3_FP m48_basePosition;
    sVec3_FP m54_rotationAcceleration;
    sVec3_FP m60_rotationVelocity;
    sVec3_FP m6C_rotation;
    s32 m78_radiusAcceleration;
    s32 m7C_radiusVelocity;
    s32 m80_radius;
    s32 m84_brightness;
    s32 m88_interpolation;
    sHomingLaserTrailData m8C_trail;
    const sLaserData* mA8_laserData;
    s_vdp1AllocationNode* mAC_vdp1Allocation;
    u16 mB0_targetIndex;
    u16 mB2_launchTime;
    u16 mB4_counter;
    u8 mB9_state;
    u8 mBA_action;
    sVec3_FP mBC_targetRotation;
    // size 0xC8
};

struct sVengeanceOrbsTask : public s_workAreaTemplateWithCopy<sVengeanceOrbsTask>
{
    s8 mC_state;
    u8 mD_cameraState;
    u8 mE_cameraTimer;
    u16 m12_timer;
    s16 m14_damage;
    sVec3_FP m18_cameraTarget;
    sVec3_FP m24_cameraTargetStep;
    sVec3_FP m30_cameraAcceleration;
    sVec3_FP m3C_cameraVelocity;
    sVec3_FP m48_cameraPosition;
    sVec3_FP m54_cameraGoal;
    s32 m30_orbitAngle;
    s32 m34_orbitSpeed;
    sVec3_FP m38_orbitPosition;
    std::array<s32, 4> m44_quadrantAltitudes;
    std::array<sVengeanceOrb, 7> m60_orbs;
    s32 m5D8_hasCamera;
    s32 m5DC_orbitCamera;
    s32 m5E0_shouldSetM100;
    // size 0x5E4
};

// BTL_A3::06090358
static void vengeanceOrb_init(sVengeanceOrb* pThis)
{
    s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    pThis->mBC_targetRotation.m4_Y = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), 0x10000000);
    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    s32 horizontal = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), 0x10000000);
    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    pThis->mBC_targetRotation.m8_Z = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), horizontal);
    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    pThis->mBC_targetRotation.m0_X = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), horizontal);

    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    s32 rotationY = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), 0x10000000);
    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    horizontal = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), 0x10000000);
    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    s32 rotationZ = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), horizontal);
    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
    s32 rotationX = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), horizontal);

    pThis->m54_rotationAcceleration = sVec3_FP(0, 0, 0);
    pThis->m60_rotationVelocity = sVec3_FP(0, 0, 0);
    pThis->m6C_rotation = sVec3_FP(rotationX, rotationY, rotationZ);
    pThis->m24_position = sVec3_FP(0, 0, 0);
    pThis->m78_radiusAcceleration = 0;
    pThis->m7C_radiusVelocity = 0;
    pThis->m80_radius = 0x3000;
    pThis->mB9_state = 0;
    pThis->m84_brightness = 0;
    pThis->m88_interpolation = 0;
    pThis->mB4_counter = (u16)MTH_Mul(randomNumber() >> 16, 0x14);
    pThis->mBA_action = 0;
}

// BTL_A3::06091270
static void vengeanceOrb_updatePosition(sVengeanceOrb* pThis)
{
    sVec3_FP offset(0, 0, pThis->m80_radius);
    sVec3_FP transformed;
    pushCurrentMatrix();
    translateCurrentMatrix(&gBattleManager->m10_battleOverlay->m18_dragon->m8_position);
    rotateCurrentMatrixYXZ(&pThis->m6C_rotation);
    transformAndAddVecByCurrentMatrix(&offset, &transformed);
    transformAndAddVec(transformed, pThis->m24_position, cameraProperties2.m28[0]);
    popMatrix();
}

// BTL_A3::060912fc
static void vengeanceOrb_updateAction(sVengeanceOrb* pThis)
{
    switch (pThis->mBA_action)
    {
    case 0:
        pThis->m84_brightness += 0x666;
        if (pThis->m84_brightness > 0x3FFF)
        {
            pThis->m84_brightness = 0x4000;
        }
        break;
    case 1:
        pThis->mB2_launchTime += pThis->mB4_counter;
        pThis->mBA_action = 2;
        [[fallthrough]];
    case 2:
        if (pThis->mB2_launchTime < pThis->mB4_counter)
        {
            pThis->m84_brightness -= 0x3D7;
            if (pThis->m84_brightness < 0x51E)
            {
                pThis->m84_brightness = 0;
                for (int i = 5; i != 0; i--)
                {
                    sVec3_FP velocity;
                    s32 radius = MTH_Mul(randomNumber() >> 16, 0x1400);
                    s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
                    velocity.m4_Y = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), radius);
                    radius = MTH_Mul(randomNumber() >> 16, 0x1400);
                    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
                    s32 horizontal = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), radius);
                    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
                    velocity.m8_Z = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), horizontal);
                    angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
                    velocity.m0_X = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), horizontal);
                    velocity += gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta;
                    createParticleEffect(dramAllocatorEnd[0].mC_fileBundle, &BTL_GenericData::m_0x60afc80_animatedQuad, &pThis->m24_position, &velocity, nullptr, 0xCCC, pThis->m8_gouraudColors, 0x28);
                }
                pThis->mBA_action = 3;
            }
        }
        break;
    default:
        break;
    }
}

// BTL_A3::06091544
static void vengeanceOrb_damageTarget(sVengeanceOrb* pThis, s16 damage)
{
    sBattleTargetable* pTargetable = gBattleManager->m10_battleOverlay->mC_targetSystem->m0_enemyTargetables[pThis->mB0_targetIndex]->m4_targetable;
    sVec3_FP direction = pThis->m24_position - gBattleManager->m10_battleOverlay->m18_dragon->m8_position;
    s16 finalDamage = phantomSlasher_getBaseDamage(damage);
    finalDamage = computeResistanceDamage(pTargetable, finalDamage, 2);
    applyDamageToEnnemy(pTargetable, finalDamage, &pThis->m24_position, 3, direction, fixedPoint(0x2000));
}

// BTL_A3::06090546
static s32 vengeanceOrb_update(sVengeanceOrb* pThis, sVengeanceOrbsTask* pTask, s16 damage)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sBattleOverlayTask_C* pTargetSystem = gBattleManager->m10_battleOverlay->mC_targetSystem;

    switch (pThis->mB9_state)
    {
    case 0:
        particleInitSub(&pThis->m0_quad, dramAllocatorEnd[0].mC_fileBundle->m4_vd1Allocation->m4_vdp1Memory, &BTL_GenericData::m_0x60afc80_animatedQuad);
        pThis->mB9_state = 1;
        [[fallthrough]];
    case 1:
    {
        pThis->mB4_counter++;
        vengeanceOrb_updateAction(pThis);
        if ((pThis->mB4_counter & 0xF) == 0)
        {
            s32 angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            pThis->mBC_targetRotation.m4_Y = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), 0x10000000);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            s32 horizontal = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), 0x10000000);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            pThis->mBC_targetRotation.m8_Z = MTH_Mul(getSin(((u32)angle >> 16) & 0xFFF), horizontal);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            pThis->mBC_targetRotation.m0_X = MTH_Mul(getCos(((u32)angle >> 16) & 0xFFF), horizontal);
        }
        sVec3_FP delta;
        delta.m0_X = MTH_Mul(signExtend28(pThis->mBC_targetRotation.m0_X - pThis->m6C_rotation.m0_X), 0x147);
        delta.m4_Y = MTH_Mul(signExtend28(pThis->mBC_targetRotation.m4_Y - pThis->m6C_rotation.m4_Y), 0x147);
        delta.m8_Z = MTH_Mul(signExtend28(pThis->mBC_targetRotation.m8_Z - pThis->m6C_rotation.m8_Z), 0x147);
        pThis->m54_rotationAcceleration += delta;
        pThis->m60_rotationVelocity += pThis->m54_rotationAcceleration;
        sVec3_FP drag;
        drag.m0_X = MTH_Mul(pThis->m60_rotationVelocity.m0_X, 0x1999);
        drag.m4_Y = MTH_Mul(pThis->m60_rotationVelocity.m4_Y, 0x1999);
        drag.m8_Z = MTH_Mul(pThis->m60_rotationVelocity.m8_Z, 0x1999);
        pThis->m60_rotationVelocity -= drag;
        pThis->m6C_rotation += pThis->m60_rotationVelocity;
        pThis->m6C_rotation.m0_X = (s32)pThis->m6C_rotation.m0_X & 0xFFFFFFF;
        pThis->m6C_rotation.m4_Y = (s32)pThis->m6C_rotation.m4_Y & 0xFFFFFFF;
        pThis->m6C_rotation.m8_Z = (s32)pThis->m6C_rotation.m8_Z & 0xFFFFFFF;
        pThis->m54_rotationAcceleration = sVec3_FP(0, 0, 0);
        vengeanceOrb_updatePosition(pThis);
        sGunShotTask_UpdateSub4(&pThis->m0_quad);
        return 0;
    }
    case 2:
        pThis->mB4_counter = 0;
        pThis->m78_radiusAcceleration += 0x800;
        pThis->mB9_state = 3;
        [[fallthrough]];
    case 3:
    {
        pThis->m24_position += pEngine->m1A0_battleAutoScrollDelta;
        pThis->m7C_radiusVelocity += pThis->m78_radiusAcceleration;
        pThis->m7C_radiusVelocity -= MTH_Mul(pThis->m7C_radiusVelocity, 0x4CCC);
        pThis->m80_radius += pThis->m7C_radiusVelocity;
        pThis->m78_radiusAcceleration = 0;
        vengeanceOrb_updatePosition(pThis);
        sGunShotTask_UpdateSub4(&pThis->m0_quad);
        u16 counter = pThis->mB4_counter;
        pThis->mB4_counter = counter + 1;
        if (counter <= pThis->mB2_launchTime)
        {
            return 0;
        }
        pThis->mAC_vdp1Allocation = dramAllocatorEnd[pThis->mA8_laserData->m0_dramIndex].mC_fileBundle->m4_vd1Allocation;
        sHomingLaserTask_InitSub0(&pThis->m8C_trail, pTask, &pThis->m24_position, pThis->mAC_vdp1Allocation->m4_vdp1Memory, pThis->mA8_laserData);
        playSystemSoundEffect(9);
        pThis->mC_startPosition = pThis->m24_position;
        pThis->mB4_counter = 0;
        pThis->mB9_state = 4;
        pThis->m30_acceleration = sVec3_FP(0, 0, 0);
        pThis->m3C_velocity = sVec3_FP(0, 0, 0);
        pThis->m48_basePosition = pThis->m24_position;
        pThis->m30_acceleration += randomSphericalOffset(0x4000);
        if (pTargetSystem->m20A_numSelectableEnemies == 0)
        {
            pThis->m18_targetPosition = pEngine->mC_battleCenter;
            pThis->mB9_state = 5;
            return 0;
        }
        pThis->mB0_targetIndex = (u16)MTH_Mul(randomNumber() >> 16, pTargetSystem->m20A_numSelectableEnemies);
        if ((pTargetSystem->m0_enemyTargetables[pThis->mB0_targetIndex]->m4_targetable != nullptr) && ((pTargetSystem->m0_enemyTargetables[pThis->mB0_targetIndex]->m4_targetable->m50_flags & 0x140003) == 0) && (pTargetSystem->m0_enemyTargetables[pThis->mB0_targetIndex]->m0_isActive > 0))
        {
            return 0;
        }
        pThis->m18_targetPosition = pEngine->mC_battleCenter;
        pThis->mB9_state = 5;
        return 0;
    }
    case 4:
    {
        bool done = false;
        pThis->mC_startPosition += pEngine->m1A0_battleAutoScrollDelta;
        pThis->m24_position += pEngine->m1A0_battleAutoScrollDelta;
        sVec3_FP spring;
        spring.m0_X = MTH_Mul(pThis->mC_startPosition.m0_X - pThis->m48_basePosition.m0_X, 0xCCC);
        spring.m4_Y = MTH_Mul(pThis->mC_startPosition.m4_Y - pThis->m48_basePosition.m4_Y, 0xCCC);
        spring.m8_Z = MTH_Mul(pThis->mC_startPosition.m8_Z - pThis->m48_basePosition.m8_Z, 0xCCC);
        pThis->m30_acceleration += spring;
        pThis->m3C_velocity += pThis->m30_acceleration;
        sVec3_FP drag;
        drag.m0_X = MTH_Mul(pThis->m3C_velocity.m0_X, 0);
        drag.m4_Y = MTH_Mul(pThis->m3C_velocity.m4_Y, 0);
        drag.m8_Z = MTH_Mul(pThis->m3C_velocity.m8_Z, 0);
        pThis->m3C_velocity -= drag;
        pThis->m48_basePosition += pThis->m3C_velocity;
        pThis->m30_acceleration = sVec3_FP(0, 0, 0);
        if (!((pTargetSystem->m0_enemyTargetables[pThis->mB0_targetIndex]->m4_targetable != nullptr) && ((pTargetSystem->m0_enemyTargetables[pThis->mB0_targetIndex]->m4_targetable->m50_flags & 0x140003) == 0) && (pTargetSystem->m0_enemyTargetables[pThis->mB0_targetIndex]->m0_isActive > 0)))
        {
            done = true;
        }
        else
        {
            pThis->m18_targetPosition = *getBattleTargetablePosition(*pTargetSystem->m0_enemyTargetables[pThis->mB0_targetIndex]->m4_targetable);
            sVec3_FP transformed;
            transformAndAddVecByCurrentMatrix(&pThis->m18_targetPosition, &transformed);
            transformAndAddVec(transformed, pThis->m18_targetPosition, cameraProperties2.m28[1]);
        }
        pThis->m88_interpolation += 0x2666;
        sVec3_FP delta;
        delta.m0_X = MTH_Mul(pThis->m18_targetPosition.m0_X - pThis->m48_basePosition.m0_X, pThis->m88_interpolation);
        delta.m4_Y = MTH_Mul(pThis->m18_targetPosition.m4_Y - pThis->m48_basePosition.m4_Y, pThis->m88_interpolation);
        delta.m8_Z = MTH_Mul(pThis->m18_targetPosition.m8_Z - pThis->m48_basePosition.m8_Z, pThis->m88_interpolation);
        pThis->m24_position = pThis->m48_basePosition + delta;
        sHomingLaserTask_shiftTrailSegments(&pThis->m8C_trail, &pThis->m24_position, &pEngine->m1A0_battleAutoScrollDelta);
        u16 counter = pThis->mB4_counter;
        pThis->mB4_counter = counter + 1;
        if (counter > 0x5A)
        {
            done = true;
        }
        if ((pThis->m88_interpolation > 0xFFFF) && !done)
        {
            vengeanceOrb_damageTarget(pThis, intDivide(7, damage).asS32());
            done = true;
        }
        if (!done)
        {
            return 0;
        }
        pThis->mB9_state = 5;
        [[fallthrough]];
    }
    case 5:
    {
        pThis->mC_startPosition += pEngine->m1A0_battleAutoScrollDelta;
        pThis->m24_position += pEngine->m1A0_battleAutoScrollDelta;
        pThis->m18_targetPosition += pEngine->m1A0_battleAutoScrollDelta;
        sVec3_FP spring;
        spring.m0_X = MTH_Mul(pThis->mC_startPosition.m0_X - pThis->m48_basePosition.m0_X, 0xCCC);
        spring.m4_Y = MTH_Mul(pThis->mC_startPosition.m4_Y - pThis->m48_basePosition.m4_Y, 0xCCC);
        spring.m8_Z = MTH_Mul(pThis->mC_startPosition.m8_Z - pThis->m48_basePosition.m8_Z, 0xCCC);
        pThis->m30_acceleration += spring;
        pThis->m3C_velocity += pThis->m30_acceleration;
        sVec3_FP drag;
        drag.m0_X = MTH_Mul(pThis->m3C_velocity.m0_X, 0);
        drag.m4_Y = MTH_Mul(pThis->m3C_velocity.m4_Y, 0);
        drag.m8_Z = MTH_Mul(pThis->m3C_velocity.m8_Z, 0);
        pThis->m3C_velocity -= drag;
        pThis->m48_basePosition += pThis->m3C_velocity;
        pThis->m30_acceleration = sVec3_FP(0, 0, 0);
        pThis->m88_interpolation += 0x2666;
        sVec3_FP delta;
        delta.m0_X = MTH_Mul(pThis->m18_targetPosition.m0_X - pThis->m48_basePosition.m0_X, pThis->m88_interpolation);
        delta.m4_Y = MTH_Mul(pThis->m18_targetPosition.m4_Y - pThis->m48_basePosition.m4_Y, pThis->m88_interpolation);
        delta.m8_Z = MTH_Mul(pThis->m18_targetPosition.m8_Z - pThis->m48_basePosition.m8_Z, pThis->m88_interpolation);
        pThis->m24_position = pThis->m48_basePosition + delta;
        sHomingLaserTask_shiftTrailSegments(&pThis->m8C_trail, &pThis->m24_position, &pEngine->m1A0_battleAutoScrollDelta);
        u16 counter = pThis->mB4_counter;
        pThis->mB4_counter = counter + 1;
        if (counter > 0x28)
        {
            pThis->mB9_state = 6;
            pThis->mB4_counter = 0;
        }
        if (pTargetSystem->m204_cameraMaxAltitude <= (s32)pThis->m24_position.m4_Y)
        {
            return 0;
        }
        pThis->mB9_state = 6;
        pThis->mB4_counter = 0;
        return 0;
    }
    case 6:
    {
        u16 counter = pThis->mB4_counter;
        pThis->mB4_counter = counter + 1;
        if (counter < 0x1F)
        {
            return 0;
        }
        return 1;
    }
    default:
        return 0;
    }
}

// BTL_A3::060911f4
static void vengeanceOrb_draw(sVengeanceOrb* pThis)
{
    switch (pThis->mB9_state)
    {
    case 1:
    case 2:
    case 3:
        if (pThis->m84_brightness > 0x51D)
        {
            drawProjectedParticle(&pThis->m0_quad, &pThis->m24_position);
        }
        break;
    case 4:
    case 5:
        sHomingLaserTask_DrawSub1(&pThis->m8C_trail);
        pThis->m84_brightness -= 0x51E;
        if (pThis->m84_brightness > 0x51D)
        {
            drawProjectedParticle(&pThis->m0_quad, &pThis->mC_startPosition);
        }
        break;
    default:
        break;
    }
}

// BTL_A3::060915f0
static void vengeanceOrbs_drawLightning(sVengeanceOrbsTask* pThis)
{
    s32 middle = MTH_Mul(randomNumber() >> 16, 5) + 1;
    s32 first = MTH_Mul(randomNumber() >> 16, middle);
    s32 last = (s16)MTH_Mul(randomNumber() >> 16, 7 - middle) + (s16)middle;
    drawLightningArc(&pThis->m60_orbs[(s16)first].m24_position, &pThis->m60_orbs[(s16)middle].m24_position, 3, 0x400, 0xD3E0);
    drawLightningArc(&pThis->m60_orbs[(s16)first].m24_position, &pThis->m60_orbs[(s16)last].m24_position, 3, 0x400, 0xD3E0);
    drawLightningArc(&pThis->m60_orbs[(s16)middle].m24_position, &pThis->m60_orbs[(s16)last].m24_position, 3, 0x400, 0xD3E0);
}

// BTL_A3::0608fb0a
static void sVengeanceOrbsTask_Draw(sVengeanceOrbsTask* pThis)
{
    for (int i = 0; i < 7; i++)
    {
        vengeanceOrb_draw(&pThis->m60_orbs[i]);
    }
    if (pThis->m60_orbs[0].mB9_state < 4)
    {
        if (pThis->mC_state == 4)
        {
            vengeanceOrbs_drawLightning(pThis);
            return;
        }
        if ((randomNumber() & 3) == 0)
        {
            vengeanceOrbs_drawLightning(pThis);
        }
    }
}

// BTL_A3::0608fbf6
static s32 vengeanceOrbs_allOrbsDone(sVengeanceOrbsTask* pThis)
{
    for (int i = 0; i < 7; i++)
    {
        if (pThis->m60_orbs[i].mBA_action != 3)
        {
            return 0;
        }
    }
    return 1;
}

// BTL_A3::0608fc54
static void vengeanceOrbs_setupCounterCamera(sVengeanceOrbsTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;

    battleEngine_enableAttackCamera();
    pThis->m18_cameraTarget = pDragon->m8_position;
    sVec3_FP lookAt = pEngine->mC_battleCenter;
    if (getOverlayCameraData(pEngine).m_offset != 0)
    {
        lookAt += readOverlayCameraOffset2(pEngine);
    }
    pThis->m24_cameraTargetStep.m0_X = (s32)(lookAt.m0_X - pDragon->m8_position.m0_X) >> 5;
    pThis->m24_cameraTargetStep.m4_Y = (s32)(lookAt.m4_Y - pDragon->m8_position.m4_Y) >> 5;
    pThis->m24_cameraTargetStep.m8_Z = (s32)(lookAt.m8_Z - pDragon->m8_position.m8_Z) >> 5;
    battleEngine_setDesiredCameraPositionPointer(&pThis->m18_cameraTarget);

    s8 battleType = getBattleTypeId();
    if ((battleType == 0) || (battleType == 5) || ((randomNumber() & 1) == 0))
    {
        pThis->m5DC_orbitCamera = 0;
    }
    else
    {
        pThis->m5DC_orbitCamera = 1;
    }

    sVec3_FP* pCameraPosition;
    if (pThis->m5DC_orbitCamera == 0)
    {
        s32 rotationY = 0;
        switch (pEngine->m22C_dragonCurrentQuadrant)
        {
        case 0: rotationY = 0x4000000; break;
        case 1: rotationY = 0x8000000; break;
        case 2: rotationY = 0xC000000; break;
        case 3: rotationY = 0; break;
        default: break;
        }
        sVec3_FP start;
        battleEngineSub1_UpdateSub2(&start, pDragon->m8_position, sVec3_FP(0, 0, 0xA000), sVec3_FP(0, rotationY, 0));
        sVec3_FP middle;
        middle.m0_X = (s32)(pDragon->m8_position.m0_X + pEngine->mC_battleCenter.m0_X) >> 1;
        middle.m4_Y = (s32)(pDragon->m8_position.m4_Y + pEngine->mC_battleCenter.m4_Y) >> 1;
        middle.m8_Z = (s32)(pDragon->m8_position.m8_Z + pEngine->mC_battleCenter.m8_Z) >> 1;
        sVec3_FP goal;
        battleEngineSub1_UpdateSub2(&goal, middle, sVec3_FP(0, 0, 0x1E000), sVec3_FP(0, rotationY, 0));
        pThis->m30_cameraAcceleration = sVec3_FP(0, 0, 0);
        pThis->m3C_cameraVelocity = sVec3_FP(0, 0, 0);
        pThis->m48_cameraPosition = start;
        pThis->m54_cameraGoal = goal;
        pThis->m5D8_hasCamera = 1;
        pCameraPosition = &pThis->m48_cameraPosition;
    }
    else
    {
        pThis->m30_orbitAngle = ((randomNumber() & 1) == 0) ? 0x1555555 : 0xEAAAAAA;
        pThis->m34_orbitSpeed = (pThis->m30_orbitAngle < 0x8000000) ? 0x88888 : (s32)0xFFF77778;
        initPerQuadrantCameraAltitude(pThis->m44_quadrantAltitudes.data());
        berserkCameraOrbit(&pThis->m38_orbitPosition, pThis->m30_orbitAngle, pThis->m44_quadrantAltitudes.data());
        pCameraPosition = &pThis->m38_orbitPosition;
    }
    battleEngine_setCurrentCameraPositionPointer(pCameraPosition);
    pThis->mD_cameraState = 1;
    pThis->mE_cameraTimer = 0;
}

// BTL_A3::0609008e
static void vengeanceOrbs_updateCounterCamera(sVengeanceOrbsTask* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    pThis->m18_cameraTarget += pEngine->m1A0_battleAutoScrollDelta;
    if (pThis->m5DC_orbitCamera == 0)
    {
        pThis->m48_cameraPosition += pEngine->m1A0_battleAutoScrollDelta;
        pThis->m54_cameraGoal += pEngine->m1A0_battleAutoScrollDelta;
    }
    else
    {
        if (((u32)pThis->m30_orbitAngle & 0xFFFFFFF) < 0x1555555)
        {
            pThis->m34_orbitSpeed = 0xB60B6;
        }
        if (0xEAAAAAA < ((u32)pThis->m30_orbitAngle & 0xFFFFFFF))
        {
            pThis->m34_orbitSpeed = (s32)0xFFF49F4A;
        }
        pThis->m30_orbitAngle += pThis->m34_orbitSpeed;
        berserkCameraOrbit(&pThis->m38_orbitPosition, pThis->m30_orbitAngle, pThis->m44_quadrantAltitudes.data());
        battleEngine_resetCameraInterpolation();
    }

    if (pThis->mD_cameraState == 1)
    {
        u8 orbState = pThis->m60_orbs[2].mB9_state;
        if ((orbState != 4) && (orbState != 5))
        {
            return;
        }
        pThis->mD_cameraState = 2;
    }
    else if (pThis->mD_cameraState != 2)
    {
        return;
    }

    if (pThis->m5DC_orbitCamera == 0)
    {
        sVec3_FP spring;
        spring.m0_X = MTH_Mul(pThis->m54_cameraGoal.m0_X - pThis->m48_cameraPosition.m0_X, 0x28F);
        spring.m4_Y = MTH_Mul(pThis->m54_cameraGoal.m4_Y - pThis->m48_cameraPosition.m4_Y, 0x28F);
        spring.m8_Z = MTH_Mul(pThis->m54_cameraGoal.m8_Z - pThis->m48_cameraPosition.m8_Z, 0x28F);
        pThis->m30_cameraAcceleration += spring;
        pThis->m3C_cameraVelocity += pThis->m30_cameraAcceleration;
        sVec3_FP drag;
        drag.m0_X = MTH_Mul(pThis->m3C_cameraVelocity.m0_X, 0x3333);
        drag.m4_Y = MTH_Mul(pThis->m3C_cameraVelocity.m4_Y, 0x3333);
        drag.m8_Z = MTH_Mul(pThis->m3C_cameraVelocity.m8_Z, 0x3333);
        pThis->m3C_cameraVelocity -= drag;
        pThis->m48_cameraPosition += pThis->m3C_cameraVelocity;
        pThis->m30_cameraAcceleration = sVec3_FP(0, 0, 0);
    }

    u8 timer = pThis->mE_cameraTimer;
    pThis->mE_cameraTimer = timer + 1;
    if (timer < 0x20)
    {
        pThis->m18_cameraTarget += pThis->m24_cameraTargetStep;
    }
}

// BTL_A3::0608f738
static void sVengeanceOrbsTask_Update(sVengeanceOrbsTask* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    sBattleTargetable* pDragonTargetable = &pDragon->m8C;
    pThis->m14_damage += pDragon->m1D6;

    bool runState2 = false;
    switch (pThis->mC_state)
    {
    case 0:
    {
        s32 numUninitialized = 0;
        for (int i = 0; i < 7; i++)
        {
            if (pThis->m60_orbs[i].mB9_state == 0)
            {
                numUninitialized++;
            }
        }
        if (numUninitialized != 0)
        {
            break;
        }
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
        pThis->m5E0_shouldSetM100 = 0;
        pThis->mC_state = 1;
        pThis->m_DrawMethod = &sVengeanceOrbsTask_Draw;
        [[fallthrough]];
    }
    case 1:
    {
        if (battleEngine_isPlayerTurnActive() == 0)
        {
            u16 timer = pThis->m12_timer;
            pThis->m12_timer = timer + 1;
            if (timer > 500)
            {
                pThis->mC_state = 5;
                for (int i = 0; i < 7; i++)
                {
                    pThis->m60_orbs[i].mBA_action = 1;
                }
                break;
            }
        }
        if ((pDragon->m1C0_statusModifiers & 0x400) == 0)
        {
            pThis->mC_state = 5;
            for (int i = 0; i < 7; i++)
            {
                pThis->m60_orbs[i].mBA_action = 1;
            }
            break;
        }
        if ((pDragonTargetable->m50_flags & 0x80000) == 0)
        {
            break;
        }
        pThis->mC_state = 2;
        runState2 = true;
        break;
    }
    case 2:
        runState2 = true;
        break;
    case 3:
        if ((pThis->m5D8_hasCamera == 1) && (pThis->m60_orbs[0].mB9_state == 3) && (pThis->m60_orbs[0].mB4_counter > 10))
        {
            vengeanceOrbs_setupCounterCamera(pThis);
            pThis->mC_state = 4;
        }
        break;
    case 4:
        vengeanceOrbs_updateCounterCamera(pThis);
        break;
    case 5:
        pThis->m5D8_hasCamera = 0;
        if (vengeanceOrbs_allOrbsDone(pThis))
        {
            pThis->getTask()->markFinished();
        }
        break;
    default:
        break;
    }

    if (runState2)
    {
        if ((pDragon->m1C0_statusModifiers & 0x400) == 0)
        {
            pThis->mC_state = 5;
            for (int i = 0; i < 7; i++)
            {
                pThis->m60_orbs[i].mBA_action = 1;
            }
        }
        else
        {
            if (pDragonTargetable->m50_flags & 0x80000)
            {
                vengeanceOrbs_drawLightning(pThis);
            }
            if (battleEngine_isBattleIntroFinished())
            {
                battleEngine_SetBattleMode((eBattleModes)5);
                pThis->m5E0_shouldSetM100 = 1;
                for (int i = 0; i < 7; i++)
                {
                    pThis->m60_orbs[i].mB9_state = 2;
                }
                pThis->mC_state = 3;
            }
        }
    }

    s32 numFinished = 0;
    for (int i = 0; i < 7; i++)
    {
        if (vengeanceOrb_update(&pThis->m60_orbs[i], pThis, pThis->m14_damage))
        {
            numFinished++;
        }
    }
    if (numFinished == 7)
    {
        pThis->getTask()->markFinished();
    }
}

// BTL_A3::0608fb86
static void sVengeanceOrbsTask_Delete(sVengeanceOrbsTask* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    if (pThis->m5D8_hasCamera == 1)
    {
        battleEngine_restoreCameraAfterEnemyAttack();
    }
    if ((pDragon->m1C0_statusModifiers & 0x400) != 0)
    {
        pDragon->m1C0_statusModifiers &= ~0x400;
    }
    pDragon->m1EC_shieldDuration = 0;
    if (pThis->m5E0_shouldSetM100 != 0)
    {
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m100_attackAnimationFinished = 1;
    }
}

// BTL_A3::0608f3a0
void berserk_createVengeanceOrbsShield(s_battleEngine* pThis)
{
    static const sVengeanceOrbsTask::TypedTaskDefinition definition = {
        nullptr,
        &sVengeanceOrbsTask_Update,
        nullptr,
        &sVengeanceOrbsTask_Delete,
    };

    sVengeanceOrbsTask* pNewTask = createSubTaskWithCopy<sVengeanceOrbsTask>(pThis, &definition);
    if (pNewTask == nullptr)
    {
        pThis->m188_flags.m100_attackAnimationFinished = 1;
        return;
    }

    for (int i = 0; i < 7; i++)
    {
        sVengeanceOrb& orb = pNewTask->m60_orbs[i];
        orb.m8_gouraudColors = &BTL_GenericData::m_0x60ad590_orbColors[i];
        orb.mA8_laserData = &BTL_GenericData::mOrbLaserData;
        if (i == 0)
        {
            orb.mB2_launchTime = (u16)(MTH_Mul(randomNumber() >> 16, 10) + 0x19);
        }
        else
        {
            orb.mB2_launchTime = (u16)(pNewTask->m60_orbs[i - 1].mB2_launchTime + MTH_Mul(randomNumber() >> 16, 7) + 3);
        }
        vengeanceOrb_init(&orb);
    }

    playSystemSoundEffect(0x11);
    pNewTask->m12_timer = 0;
    pNewTask->mC_state = 0;
    pNewTask->m14_damage = 0;
    pNewTask->m5E0_shouldSetM100 = 1;
    pNewTask->m5D8_hasCamera = 1;
}

struct sParticleCloudTask : public s_workAreaTemplateWithCopy<sParticleCloudTask>
{
    npcFileDeleter* m8_fileBundle;
    const std::vector<sVdp1Quad>* mC_vdp1Quad;
    s32 m40_spawnInterval;
    s16 m46_timer;
    s16 m48_countdown;
    sVec3_FP* m54_pPosition;
    s32 m58_size;
    s32 m64_scale;
    const quadColor* m80_pGouraudColors;
    // size 0x84
};

// BTL_A3::060a34b0
static void particleCloudTask_update(sParticleCloudTask* pThis)
{
    s16 timer = pThis->m46_timer++;
    if (pThis->m40_spawnInterval < timer)
    {
        sVec3_FP position;
        position[0] = performModulo2(pThis->m58_size, randomNumber()) - (pThis->m58_size >> 1);
        position[1] = performModulo2(pThis->m58_size, randomNumber()) - (pThis->m58_size >> 1);
        s32 z = performModulo2(pThis->m58_size, randomNumber());
        position[0] = (*pThis->m54_pPosition)[0] + position[0];
        position[1] = (*pThis->m54_pPosition)[1] + position[1];
        position[2] = (*pThis->m54_pPosition)[2] + (z - (pThis->m58_size >> 1));
        pThis->m46_timer = 0;
        createParticleEffect(pThis->m8_fileBundle, pThis->mC_vdp1Quad, &position,
            &gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta, nullptr,
            pThis->m64_scale, pThis->m80_pGouraudColors, 0);
    }
    if (battleEngine_isPlayerTurnActive() != 1 && pThis->m48_countdown-- < 0)
    {
        pThis->getTask()->markFinished();
    }
}

// BTL_A3::060a3416
p_workArea createParticleCloudTask(s_workAreaCopy* pParent, npcFileDeleter* pFileBundle, const std::vector<sVdp1Quad>* pVdp1Quad, sVec3_FP* pPosition, s32 size, s16 spawnInterval, u16 countdown, const quadColor* pGouraudColors)
{
    static const sParticleCloudTask::TypedTaskDefinition definition = {
        nullptr,
        particleCloudTask_update,
        nullptr,
        nullptr,
    };

    sParticleCloudTask* pNewTask = createSubTaskWithCopy<sParticleCloudTask>(pParent, &definition);
    if (pNewTask == nullptr)
        return nullptr;

    pNewTask->m8_fileBundle = pFileBundle;
    pNewTask->mC_vdp1Quad = pVdp1Quad;
    pNewTask->m54_pPosition = pPosition;
    pNewTask->m58_size = size;
    pNewTask->m40_spawnInterval = (s32)spawnInterval;
    pNewTask->m46_timer = spawnInterval;
    pNewTask->m48_countdown = (s16)countdown;
    pNewTask->m64_scale = 0x10000;
    pNewTask->m80_pGouraudColors = pGouraudColors;
    return pNewTask;
}
