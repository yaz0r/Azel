#include "PDS.h"
#include "battleDragonStatus.h"
#include "battleDragon.h"
#include "battleManager.h"
#include "battleOverlay.h"
#include "battleEngine.h"
#include "battleDebug.h"
#include "battleDamageDisplay.h"
#include "battleGenericData.h"
#include "particleEffect.h"
#include "audio/systemSounds.h"
#include "menu_dragonMorph.h"
#include "mainMenuDebugTasks.h"

s32 createBattleCommandMenuSub2(s32 param1);

struct sStatusParticleEmitter : public s_workAreaTemplate<sStatusParticleEmitter>
{
    sVec3_FP* m0_position;
    fixedPoint m4_speed;
    fixedPoint m8_acceleration;
    fixedPoint mC_speedY;
    fixedPoint m10_accelerationY;
    fixedPoint m14_radius;
    fixedPoint m18_scale;
    s32 m1C_count;
    const std::vector<sVdp1Quad>* m20_quad;
    u16 m24_interval;
    u16 m26_counter;
    // size 0x28
};

// BTL_A3::060a3b54
static void statusParticleEmitter_update(sStatusParticleEmitter* pThis)
{
    pThis->m26_counter++;
    if (pThis->m24_interval < pThis->m26_counter)
    {
        pThis->m26_counter = 0;
        for (s32 i = 0; i < pThis->m1C_count; i++)
        {
            sVec3_FP acceleration(0, 0, 0);
            sVec3_FP velocity(0, 0, 0);
            sVec3_FP position(0, 0, 0);

            fixedPoint radius = MTH_Mul(randomNumber() >> 16, pThis->m14_radius);
            fixedPoint angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            position.m4_Y = MTH_Mul(getSin(((u32)angle.asS32() >> 16) & 0xFFF), radius);
            radius = MTH_Mul(randomNumber() >> 16, pThis->m14_radius);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            fixedPoint horizontal = MTH_Mul(getCos(((u32)angle.asS32() >> 16) & 0xFFF), radius);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            position.m8_Z = MTH_Mul(getSin(((u32)angle.asS32() >> 16) & 0xFFF), horizontal);
            angle = MTH_Mul(randomNumber() >> 16, 0x10000000);
            position.m0_X = MTH_Mul(getCos(((u32)angle.asS32() >> 16) & 0xFFF), horizontal);

            const sVec3_FP& autoScroll = gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta;
            position.m0_X = (position.m0_X + pThis->m0_position->m0_X) - autoScroll.m0_X;
            position.m4_Y = (position.m4_Y + pThis->m0_position->m4_Y) - autoScroll.m4_Y;
            position.m8_Z = (position.m8_Z + pThis->m0_position->m8_Z) - autoScroll.m8_Z;

            sVec3_FP direction = position - *pThis->m0_position;
            sVec2_FP lookAt;
            computeLookAt(direction, lookAt);
            fixedPoint cosX = getCos(((u32)lookAt[0].asS32() >> 16) & 0xFFF);
            velocity.m0_X = MTH_Mul_5_6(cosX, getSin(((u32)lookAt[1].asS32() >> 16) & 0xFFF), pThis->m4_speed);
            velocity.m4_Y = MTH_Mul(-getSin(((u32)lookAt[0].asS32() >> 16) & 0xFFF), pThis->m4_speed);
            velocity.m8_Z = MTH_Mul_5_6(cosX, getCos(((u32)lookAt[1].asS32() >> 16) & 0xFFF), pThis->m4_speed);
            velocity.m0_X += autoScroll.m0_X;
            velocity.m4_Y += pThis->mC_speedY + autoScroll.m4_Y;
            velocity.m8_Z += autoScroll.m8_Z;

            direction = position - *pThis->m0_position;
            computeLookAt(direction, lookAt);
            cosX = getCos(((u32)lookAt[0].asS32() >> 16) & 0xFFF);
            acceleration.m0_X = MTH_Mul_5_6(cosX, getSin(((u32)lookAt[1].asS32() >> 16) & 0xFFF), pThis->m8_acceleration);
            acceleration.m4_Y = MTH_Mul(-getSin(((u32)lookAt[0].asS32() >> 16) & 0xFFF), pThis->m8_acceleration);
            acceleration.m8_Z = MTH_Mul_5_6(cosX, getCos(((u32)lookAt[1].asS32() >> 16) & 0xFFF), pThis->m8_acceleration);
            acceleration.m4_Y += pThis->m10_accelerationY;

            createParticleEffect(dramAllocatorEnd[0].mC_fileBundle, pThis->m20_quad, &position, &velocity, &acceleration, pThis->m18_scale, nullptr, 0);
        }
    }
}

// BTL_A3::060a3b00
static sStatusParticleEmitter* createStatusParticleEmitter(p_workArea pParent, sVec3_FP* pPosition, fixedPoint speed, fixedPoint acceleration,
    fixedPoint speedY, fixedPoint accelerationY, fixedPoint radius, fixedPoint scale, s32 count, u16 interval, const std::vector<sVdp1Quad>* pQuad)
{
    sStatusParticleEmitter* pThis = createSubTaskFromFunction<sStatusParticleEmitter>(pParent, &statusParticleEmitter_update);
    if (pThis)
    {
        pThis->m0_position = pPosition;
        pThis->m4_speed = speed;
        pThis->m8_acceleration = acceleration;
        pThis->mC_speedY = speedY;
        pThis->m10_accelerationY = accelerationY;
        pThis->m14_radius = radius;
        pThis->m18_scale = scale;
        pThis->m1C_count = count;
        pThis->m20_quad = pQuad;
        pThis->m24_interval = interval;
        pThis->m26_counter = interval;
    }
    return pThis;
}

struct sDragonStatusTask : public s_workAreaTemplate<sDragonStatusTask>
{
    u8 m0_renewCount;
    u8 m1_statusIndex;
    u16 m4_statusMask;
    s32 m8_lastPoisonTick;
    sStatusParticleEmitter* mC_emitter;
    // size 0x10
};

// BTL_A3::0609e8ac
static void dragonStatusTask_poisonTick(sDragonStatusTask* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    if ((gBattleManager->m10_battleOverlay->m18_dragon->m1C0_statusModifiers & 2) &&
        ((u32)(pThis->m8_lastPoisonTick + 0x1E) <= (u32)gBattleManager->m10_battleOverlay->m4_battleEngine->m190[0]))
    {
        pThis->m8_lastPoisonTick = gBattleManager->m10_battleOverlay->m4_battleEngine->m190[0];
        pDragon->m88 |= 8;
        playSystemSoundEffect(0xD);
        s16 damage = intDivide(0x3C, mainGameState.gameStats.mB8_maxHP);
        sVec3_FP offset(0, 0, 0x1000);
        createDamageDisplayNumber(pDragon, damage, &offset, 1);
        if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x17] == 0)
        {
            mainGameState.gameStats.m10_currentHP -= damage;
            if (mainGameState.gameStats.m10_currentHP < 1)
            {
                pDragon->m1C4 &= ~0x10;
                pDragon->m1C4 |= 8;
                playSystemSoundEffect(0xF);
            }
        }
        gBattleManager->m10_battleOverlay->m4_battleEngine->m190[1] += damage;
    }
}

// BTL_A3::0609e9bc
static void dragonStatusTask_endOrRenew(sDragonStatusTask* pThis, s32 renew)
{
    if (renew == 0)
    {
        gBattleManager->m10_battleOverlay->m18_dragon->m1C0_statusModifiers &= ~(u32)pThis->m4_statusMask;
        gBattleManager->m10_battleOverlay->m18_dragon->m1D8_statusTimers[pThis->m1_statusIndex] = 0;
        pThis->getTask()->markFinished();
        if (pThis->m1_statusIndex == eDragonStatus_slow)
        {
            s16 val = createBattleCommandMenuSub2(0x3C);
            gBattleManager->m10_battleOverlay->m4_battleEngine->m3B4.m0_max = fixedPoint::fromInteger(val);
        }
    }
    else
    {
        gBattleManager->m10_battleOverlay->m18_dragon->m1D8_statusTimers[pThis->m1_statusIndex] = readSaturnS16(g_BTL_GenericData->getSaturnPtr(0x60ae380) + pThis->m1_statusIndex * 2);
        pThis->m0_renewCount++;
    }
}

// BTL_A3::0609ea68
static void dragonStatusTask_update(sDragonStatusTask* pThis)
{
    if ((gBattleManager->m10_battleOverlay->m18_dragon->m1C0_statusModifiers & pThis->m4_statusMask) == 0)
    {
        if (pThis->m1_statusIndex == eDragonStatus_slow)
        {
            s16 val = createBattleCommandMenuSub2(0x3C);
            gBattleManager->m10_battleOverlay->m4_battleEngine->m3B4.m0_max = fixedPoint::fromInteger(val);
        }
        if (pThis->mC_emitter)
        {
            pThis->mC_emitter->getTask()->markFinished();
        }
        pThis->getTask()->markFinished();
    }
    else
    {
        if (battleEngine_isPlayerTurnActive() && !gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m400000)
        {
            return;
        }
        if (pThis->m1_statusIndex == eDragonStatus_poison)
        {
            dragonStatusTask_poisonTick(pThis);
        }
        s16& timer = gBattleManager->m10_battleOverlay->m18_dragon->m1D8_statusTimers[pThis->m1_statusIndex];
        timer--;
        if (timer < 1)
        {
            u32 renew;
            switch (pThis->m0_renewCount)
            {
            case 0:
                renew = performModulo2(5, randomNumber());
                break;
            case 1:
                renew = randomNumber() & 3;
                break;
            case 2:
                renew = performModulo2(3, randomNumber());
                break;
            case 3:
                renew = randomNumber() & 1;
                break;
            default:
                renew = 0;
                break;
            }
            dragonStatusTask_endOrRenew(pThis, renew);
        }
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x17])
    {
        vdp2PrintStatus.m14_oldPalette = vdp2PrintStatus.m10_palette;
        vdp2PrintStatus.m10_palette = 0xB000;
        vdp2DebugPrintSetPosition(0x19, 0x1A);
        u32 renewCount = pThis->m0_renewCount;
        s16 val = createBattleCommandMenuSub2(0x3C);
        vdp2PrintfSmallFont("%3d,%1d,%3d", val, renewCount);
        vdp2PrintStatus.m10_palette = vdp2PrintStatus.m14_oldPalette;
    }
}

// BTL_A3::0609ec10
void s_battleDragon_createStatusEffect(s_battleDragon* pThis, s16 statusIndex)
{
    sDragonStatusTask* pTask = createSubTaskFromFunction<sDragonStatusTask>(pThis, &dragonStatusTask_update);
    pTask->m1_statusIndex = (u8)statusIndex;
    pTask->m4_statusMask = (u16)shiftLeft32(1, (u16)statusIndex);
    gBattleManager->m10_battleOverlay->m18_dragon->m1C0_statusModifiers |= pTask->m4_statusMask;
    gBattleManager->m10_battleOverlay->m18_dragon->m1D8_statusTimers[pTask->m1_statusIndex] = readSaturnS16(g_BTL_GenericData->getSaturnPtr(0x60ae380) + pTask->m1_statusIndex * 2);

    sVec3_FP* pPosition = &gBattleManager->m10_battleOverlay->m18_dragon->m8_position;
    const auto& quads = BTL_GenericData::m_statusEffectQuads;
    switch (pTask->m1_statusIndex)
    {
    case eDragonStatus_stun:
        pTask->mC_emitter = createStatusParticleEmitter(pTask, pPosition, 0, 0, -0x400, 0x66, 0x3000, 0x10000, 1, 2, &quads[eDragonStatus_stun]);
        break;
    case eDragonStatus_poison:
        pTask->mC_emitter = createStatusParticleEmitter(pTask, pPosition, -0x7A, 0, -0xCC, 0x28, 0x2800, 0x10000, 1, 1, &quads[eDragonStatus_poison]);
        pTask->m8_lastPoisonTick = gBattleManager->m10_battleOverlay->m4_battleEngine->m190[0];
        break;
    case eDragonStatus_slow:
        pTask->mC_emitter = createStatusParticleEmitter(pTask, pPosition, 0x266, 0, -0x333, 0xCC, 0x3000, 0x10000, 1, 1, &quads[eDragonStatus_slow]);
        break;
    case eDragonStatus_stop:
        pTask->mC_emitter = createStatusParticleEmitter(pTask, pPosition, -0x599, 0xCC, 0, 0, 0x2000, 0x10000, 2, 1, &quads[eDragonStatus_stop]);
        break;
    case eDragonStatus_pain:
        pTask->mC_emitter = createStatusParticleEmitter(pTask, pPosition, 0, -0x28, 0, -0x28, 0x1800, 0x10000, 1, 1, &quads[eDragonStatus_pain]);
        break;
    case eDragonStatus_bind:
        pTask->mC_emitter = createStatusParticleEmitter(pTask, pPosition, 0, 0, 0x400, -0x66, 0x2800, 0xCCCC, 1, 1, &quads[eDragonStatus_bind]);
        break;
    default:
        break;
    }
}
