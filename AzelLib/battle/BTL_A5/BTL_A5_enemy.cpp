#include "PDS.h"
#include "BTL_A5_enemy.h"
#include "BTL_A5_data.h"
#include "BTL_A5_formation.h"
#include "battle/battleManager.h"
#include "battle/battleOverlay.h"
#include "battle/battleEngine.h"
#include "battle/battleDragon.h"
#include "battle/battleEnemyLifeMeter.h"
#include "battle/battleTargetable.h"
#include "battle/battleEnemyModels.h"
#include "battle/battleDebug.h"
#include "battle/gunShotRootTask.h"
#include "kernel/graphicalObject.h"
#include "kernel/animation.h"
#include "kernel/fileBundle.h"
#include "audio/systemSounds.h"
#include "mainMenuDebugTasks.h"
#include "menu_dragonMorph.h"

void createExplosionAtPosition(sVec3_FP* param_1, sVec3_FP* param_2, int param_3, u8 param_4);
void increaseStatsCount(int statIndex);

struct sBTL_A5_Enemy : public s_workAreaTemplateWithArgAndBase<sBTL_A5_Enemy, sBattleGenericEnemy>
{
    sBTL_A5_FormationTask* m8_formation;
    s16 m24_counter;
    s32 mA8_soundEffectId;
    sEntityGroup* m158_entityGroup;
    sVec2_FP m15C_attackAngle;
    sBattleTargetable* m164_attackTarget;
    u8 m168_hasHitDragon;
    s32 m16C_isLead;
    sVec3_FP m170_escapeOffset;
    s16 m17C_diveDamage;
    s16 m17E_chargeDamage;
    s32 m180_movementAngleX;
    s32 m184_movementX;
    s32 m188_movementAccelX;
    s32 m18C_movementAngleZ;
    s32 m190_movementZ;
    s32 m194_movementAccelZ;
    sVec3_FP m198_orbitOffset;
    s16 m1A4_timer;
    s16 m1A6_timerMax;
    // size 0x1A8
};

// 060a3bc0
static void BTL_A5_enemy_Draw(sBTL_A5_Enemy* pThis)
{
    battleGenericEnemy_draw(pThis);
}

// 060a3c88
static void BTL_A5_enemy_Delete(sBTL_A5_Enemy* pThis)
{
    battleGenericEnemy_delete(pThis);
}

// 0605f09e
static void BTL_A5_enemy_updateMovement(sBTL_A5_Enemy* pThis)
{
    pThis->m184_movementX += pThis->m188_movementAccelX;
    pThis->m190_movementZ += pThis->m194_movementAccelZ;
    pThis->m180_movementAngleX += pThis->m184_movementX;
    pThis->m18C_movementAngleZ += pThis->m190_movementZ;
}

// 06061cf0
static void BTL_A5_countEnemyKilled()
{
    increaseStatsCount(8);
}

// 06061cf6
static void BTL_A5_countEnemyEscaped()
{
    increaseStatsCount(6);
}

// 0605eaa4
static void BTL_A5_enemy_updatePosition(sBTL_A5_Enemy* pThis)
{
    sVec3_FP formationPosition = readSaturnVec3(pThis->m158_entityGroup->m8_dataTable + pThis->m1C_entityIndex * 0xC);
    pThis->m30_motion.m30_targetPosition.m0_X = formationPosition.m0_X + pThis->m170_escapeOffset.m0_X;
    pThis->m30_motion.m30_targetPosition.m4_Y = formationPosition.m4_Y + pThis->m170_escapeOffset.m4_Y;
    pThis->m30_motion.m30_targetPosition.m8_Z = formationPosition.m8_Z + pThis->m170_escapeOffset.m8_Z;
    pThis->m30_motion.m30_targetPosition.m0_X += pThis->m198_orbitOffset.m0_X;
    pThis->m30_motion.m30_targetPosition.m4_Y += pThis->m198_orbitOffset.m4_Y;
    pThis->m30_motion.m30_targetPosition.m8_Z += pThis->m198_orbitOffset.m8_Z;
    s32 slotOffset = (readSaturnS8(pThis->m8_formation->m1CC_dataTable2 + pThis->m1C_entityIndex) * 0xC) & 0xFF;
    battleGenericEnemy_springPosition(&pThis->m30_motion, &pThis->m8_formation->mF4_trailPositions[slotOffset / 0xC], 0xff, 0xfff);
    battleGenericEnemy_springRotation(&pThis->m30_motion, &pThis->m158_entityGroup->m4_positionBlock->mC_rotation, 0xff, 0xfff);
}

// 0605eb90
static void BTL_A5_enemy_faceDragon(sBTL_A5_Enemy* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    sVec3_FP delta;
    delta.m0_X = pThis->m30_motion.m0_position.m0_X - pDragon->mF0.m0_X;
    delta.m4_Y = pThis->m30_motion.m0_position.m4_Y - pDragon->mF0.m4_Y;
    delta.m8_Z = pThis->m30_motion.m0_position.m8_Z - pDragon->mF0.m8_Z;
    sVec2_FP angles;
    computeLookAt(delta, angles);
    pThis->m30_motion.m54_targetRotation.m0_X = angles[0];
    pThis->m30_motion.m54_targetRotation.m4_Y = angles[1];
    pThis->m30_motion.m54_targetRotation.m8_Z = 0;
}

// 0605ec0c
static void BTL_A5_enemy_startDive(sBTL_A5_Enemy* pThis, sVec3_FP* pPosition, sBattleTargetable* pTarget)
{
    pThis->m164_attackTarget = pTarget;
    sVec3_FP* pTargetPosition = pTarget->m8;
    sVec3_FP delta;
    delta.m0_X = pTargetPosition->m0_X - pPosition->m0_X;
    delta.m4_Y = pTargetPosition->m4_Y - pPosition->m4_Y;
    delta.m8_Z = pTargetPosition->m8_Z - pPosition->m8_Z;
    computeLookAt(delta, pThis->m15C_attackAngle);
    pThis->m30_motion.m18_velocity.m0_X = MTH_Mul(-0x4a12, getSin((s32)pThis->m15C_attackAngle[1] >> 16));
    pThis->m30_motion.m18_velocity.m8_Z = MTH_Mul(-0x4a12, getCos((s32)pThis->m15C_attackAngle[1] >> 16));
    pThis->m30_motion.m18_velocity.m4_Y = MTH_Mul(0x4a12, getSin((s32)pThis->m15C_attackAngle[0] >> 16));
    pThis->m24_counter = 0;
}

// 0605ecf0
static s32 BTL_A5_enemy_updateDive(sBTL_A5_Enemy* pThis)
{
    s32 slotOffset = (readSaturnS8(pThis->m8_formation->m1CC_dataTable2 + pThis->m1C_entityIndex) * 0xC) & 0xFF;
    sVec3_FP* pTrailPosition = &pThis->m8_formation->mF4_trailPositions[slotOffset / 0xC];
    pThis->m30_motion.m18_velocity.m0_X = MTH_Mul(-0x4a12, getSin((s32)pThis->m15C_attackAngle[1] >> 16));
    pThis->m30_motion.m18_velocity.m8_Z = MTH_Mul(-0x4a12, getCos((s32)pThis->m15C_attackAngle[1] >> 16));
    pThis->m30_motion.m18_velocity.m4_Y = MTH_Mul(0x4a12, getSin((s32)pThis->m15C_attackAngle[0] >> 16));
    pThis->m30_motion.m18_velocity.m0_X += (s32)(randomNumber() & 0xff) - 0x80;
    pThis->m30_motion.m18_velocity.m8_Z += (s32)(randomNumber() & 0xff) - 0x80;
    pThis->m30_motion.m18_velocity.m4_Y += (s32)(randomNumber() & 0xff) - 0x80;
    pThis->m30_motion.m60_positionOffset.m0_X += pThis->m30_motion.m18_velocity.m0_X;
    pThis->m30_motion.m60_positionOffset.m4_Y += pThis->m30_motion.m18_velocity.m4_Y;
    pThis->m30_motion.m60_positionOffset.m8_Z += pThis->m30_motion.m18_velocity.m8_Z;
    pThis->m30_motion.m0_position.m0_X = pTrailPosition->m0_X + pThis->m30_motion.m60_positionOffset.m0_X;
    pThis->m30_motion.m0_position.m4_Y = pTrailPosition->m4_Y + pThis->m30_motion.m60_positionOffset.m4_Y;
    pThis->m30_motion.m0_position.m8_Z = pTrailPosition->m8_Z + pThis->m30_motion.m60_positionOffset.m8_Z;

    sVec3_FP enemyView;
    transformAndAddVecByCurrentMatrix(&pThis->m30_motion.m0_position, &enemyView);
    sVec3_FP targetView;
    transformAndAddVecByCurrentMatrix(pThis->m164_attackTarget->m8, &targetView);
    sVec3_FP hitPosition;
    if (sGunShotTask_UpdateSub0(&enemyView, fixedPoint(0x2000), &targetView, fixedPoint(0x3000), &hitPosition) < 1)
    {
        if (pThis->m24_counter++ > 0x45)
        {
            pThis->m24_counter = 0;
            if (pThis->m8_formation->mF0_flag == 0)
            {
                return 1;
            }
            pThis->m158_entityGroup->mF_deadCount++;
            pThis->getTask()->markFinished();
        }
        return 0;
    }

    playSystemSoundEffect(0x67);
    applyDamageToDragon(*pThis->m164_attackTarget, pThis->m17C_diveDamage, gBattleManager->m10_battleOverlay->m18_dragon->m8_position, 1, sVec3_FP(0, 0, 0), 0x800);
    return 1;
}

// 0605eef0
static void BTL_A5_enemy_startCharge(sBTL_A5_Enemy* pThis, sVec3_FP* pPosition, sBattleTargetable* pTarget)
{
    pThis->m164_attackTarget = pTarget;
    pThis->m24_counter = 0;
}

// 0605ef10
static bool BTL_A5_enemy_updateCharge(sBTL_A5_Enemy* pThis)
{
    BTL_A5_enemy_updatePosition(pThis);
    if (pThis->m168_hasHitDragon == 0)
    {
        sVec3_FP enemyView;
        transformAndAddVecByCurrentMatrix(&pThis->m30_motion.m0_position, &enemyView);
        sVec3_FP targetView;
        transformAndAddVecByCurrentMatrix(pThis->m164_attackTarget->m8, &targetView);
        sVec3_FP hitPosition;
        if (0 < sGunShotTask_UpdateSub0(&enemyView, fixedPoint(0x14000), &targetView, fixedPoint(0x3000), &hitPosition))
        {
            playSystemSoundEffect(0x67);
            applyDamageToDragon(*pThis->m164_attackTarget, pThis->m17E_chargeDamage, gBattleManager->m10_battleOverlay->m18_dragon->m8_position, 2, sVec3_FP(0, 0, 0), 0x800);
            pThis->m168_hasHitDragon = 1;
        }
    }
    s16 counter = pThis->m24_counter++;
    if (counter > 0x5a)
    {
        pThis->m24_counter = 0;
    }
    return counter > 0x5a;
}

// 0605efec
static void BTL_A5_enemy_startEscape(sBTL_A5_Enemy* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    pThis->m170_escapeOffset.m0_X = pThis->m30_motion.m0_position.m0_X - pDragon->mF0.m0_X;
    pThis->m170_escapeOffset.m4_Y = pThis->m30_motion.m0_position.m4_Y - pDragon->mF0.m4_Y;
    pThis->m170_escapeOffset.m8_Z = pThis->m30_motion.m0_position.m8_Z - pDragon->mF0.m8_Z;
    s32 randomOffset = performModulo2(0x28000, randomNumber());
    pThis->m170_escapeOffset.m4_Y = -0x14000 + (s32)pThis->m170_escapeOffset.m4_Y + randomOffset;
    if ((s32)pThis->m170_escapeOffset.m4_Y < 0)
    {
        pThis->m170_escapeOffset.m4_Y = -pThis->m170_escapeOffset.m4_Y;
    }
    pThis->m170_escapeOffset.m0_X = MTH_Mul(0x60000, pThis->m170_escapeOffset.m0_X);
    pThis->m170_escapeOffset.m4_Y = MTH_Mul(0x60000, pThis->m170_escapeOffset.m4_Y);
    pThis->m170_escapeOffset.m8_Z = MTH_Mul(0x60000, pThis->m170_escapeOffset.m8_Z);
    battleGenericEnemy_cleanup(pThis, nullptr);
}

// 060a411c
static void BTL_A5_enemy_drawDebug(sBTL_A5_Enemy* pThis, sSaturnPtr stateNames, s8 line)
{
    Unimplemented();
}

// 0605e54a
static void BTL_A5_enemy_Update(sBTL_A5_Enemy* pThis)
{
    pThis->m1A4_timer++;
    s32 absMovementX = pThis->m184_movementX;
    if (absMovementX < 0)
    {
        absMovementX = -absMovementX;
    }
    if (0xaaaaaa < absMovementX)
    {
        pThis->m1A6_timerMax = 0xF;
        if (pThis->m184_movementX < 1)
        {
            pThis->m188_movementAccelX = 0x91a2;
        }
        else
        {
            pThis->m188_movementAccelX = (s32)0xffff6e5e;
        }
    }
    s32 absMovementZ = pThis->m190_movementZ;
    if (absMovementZ < 0)
    {
        absMovementZ = -absMovementZ;
    }
    if (0xaaaaaa < absMovementZ)
    {
        pThis->m1A6_timerMax = 0xF;
        if (pThis->m190_movementZ < 1)
        {
            pThis->m194_movementAccelZ = 0x91a2;
        }
        else
        {
            pThis->m194_movementAccelZ = (s32)0xffff6e5e;
        }
    }
    if ((u16)pThis->m1A6_timerMax < (u16)pThis->m1A4_timer)
    {
        u32 timerRandom = randomNumber();
        u32 r;
        if ((randomNumber() & 0x8000000) == 0)
        {
            r = randomNumber() & 0xfffffff;
        }
        else
        {
            r = randomNumber() | 0xf0000000;
        }
        pThis->m188_movementAccelX = MTH_Mul((s32)r, 0x20);
        if ((randomNumber() & 0x8000000) == 0)
        {
            r = randomNumber() & 0xfffffff;
        }
        else
        {
            r = randomNumber() | 0xf0000000;
        }
        pThis->m194_movementAccelZ = MTH_Mul((s32)r, 0x20);
        pThis->m1A6_timerMax = (u16)(timerRandom >> 0x1b);
        pThis->m1A4_timer = 0;
    }
    BTL_A5_enemy_updateMovement(pThis);
    if (0 < pThis->mB2_health)
    {
        fixedPoint cosX = MTH_Mul(0xc000, getCos(pThis->m180_movementAngleX >> 16));
        pThis->m198_orbitOffset.m0_X = MTH_Mul(cosX, getCos(pThis->m18C_movementAngleZ >> 16));
        pThis->m198_orbitOffset.m4_Y = MTH_Mul(0xc000, getSin(pThis->m180_movementAngleX >> 16));
        pThis->m198_orbitOffset.m8_Z = MTH_Mul(cosX, getSin(pThis->m18C_movementAngleZ >> 16));
    }

    if (battleGenericEnemy_updateDamage(pThis) == 1)
    {
        playSystemSoundEffect(0x65);
        if (pThis->mB2_health < 1)
        {
            battleGenericEnemy_cleanup(pThis, nullptr);
            pThis->m28_state = 7;
            if (pThis->m16C_isLead == 1)
            {
                pThis->m8_formation->mF0_flag++;
            }
            pThis->m158_entityGroup->mF_deadCount++;
            BTL_A5_countEnemyKilled();
            pThis->mAC_lifeMeter->m31 |= 1;
            pThis->mAC_lifeMeter->m31 |= 8;
            pThis->m30_motion.m24_acceleration.m4_Y = (s32)0xfffffea0;
            pThis->m30_motion.m3C_rotationVelocity.m0_X = (s32)(((randomNumber() & 3) + 1) * 0x2d82d8);
            pThis->m30_motion.m3C_rotationVelocity.m4_Y = (s32)(((randomNumber() & 3) + 1) * 0x5b05b0);
        }
        else
        {
            battleGenericEnemy_startHitReaction(pThis, nullptr);
        }
    }

    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    switch (pThis->m28_state)
    {
    case 0:
        stepAnimation(&pThis->m2C_models[0]);
        pThis->m30_motion.m54_targetRotation.m0_X = 0;
        pThis->m30_motion.m54_targetRotation.m4_Y = 0x8000000;
        pThis->m30_motion.m54_targetRotation.m8_Z = 0;
        BTL_A5_enemy_updatePosition(pThis);
        if ((pThis->m14_flags & 0x4000000) == 0)
        {
            if (pThis->m14_flags & 8)
            {
                BTL_A5_enemy_startEscape(pThis);
                BTL_A5_countEnemyEscaped();
                pThis->m28_state = 6;
            }
        }
        else if ((pThis->m14_flags & 0x8000000) == 0)
        {
            pThis->m28_state = 1;
        }
        else
        {
            pThis->m28_state = 2;
        }
        break;
    case 1:
        stepAnimation(&pThis->m2C_models[0]);
        stepAnimation(&pThis->m2C_models[0]);
        BTL_A5_enemy_faceDragon(pThis);
        BTL_A5_enemy_updatePosition(pThis);
        if (pThis->m14_flags & 0x2000000)
        {
            pThis->m28_state = 3;
            BTL_A5_enemy_startDive(pThis, &pThis->m30_motion.m0_position, &pDragon->m8C);
        }
        break;
    case 2:
        stepAnimation(&pThis->m2C_models[0]);
        stepAnimation(&pThis->m2C_models[0]);
        BTL_A5_enemy_updatePosition(pThis);
        if (pThis->m14_flags & 0x2000000)
        {
            BTL_A5_enemy_startCharge(pThis, &pThis->m30_motion.m0_position, &pDragon->m8C);
            pThis->m28_state = 4;
        }
        break;
    case 3:
        stepAnimation(&pThis->m2C_models[0]);
        stepAnimation(&pThis->m2C_models[0]);
        if (BTL_A5_enemy_updateDive(pThis) == 1)
        {
            pThis->m28_state = 0;
        }
        break;
    case 4:
        stepAnimation(&pThis->m2C_models[0]);
        stepAnimation(&pThis->m2C_models[0]);
        if (BTL_A5_enemy_updateCharge(pThis))
        {
            pThis->m28_state = 0;
            pThis->m168_hasHitDragon = 0;
            pThis->m14_flags &= ~0x8000000;
        }
        break;
    case 5:
        pThis->m14_flags &= ~0x40000000;
        pThis->m28_state = 0;
        break;
    case 6:
    {
        stepAnimation(&pThis->m2C_models[0]);
        stepAnimation(&pThis->m2C_models[0]);
        BTL_A5_enemy_updatePosition(pThis);
        sVec3_FP delta;
        delta.m0_X = pDragon->mF0.m0_X - pThis->m30_motion.m0_position.m0_X;
        delta.m4_Y = pDragon->mF0.m4_Y - pThis->m30_motion.m0_position.m4_Y;
        delta.m8_Z = pDragon->mF0.m8_Z - pThis->m30_motion.m0_position.m8_Z;
        sVec2_FP angles;
        computeLookAt(delta, angles);
        pThis->m30_motion.m54_targetRotation.m0_X = angles[0];
        pThis->m30_motion.m54_targetRotation.m4_Y = angles[1];
        pThis->m30_motion.m54_targetRotation.m8_Z = 0;
        if (pThis->m24_counter++ > 0x5a)
        {
            pThis->m24_counter = 0;
            pThis->m158_entityGroup->mF_deadCount++;
            pThis->getTask()->markFinished();
        }
        break;
    }
    case 7:
        pThis->m30_motion.mC_rotation.m0_X -= pThis->m30_motion.m3C_rotationVelocity.m0_X;
        pThis->m30_motion.mC_rotation.m4_Y += pThis->m30_motion.m3C_rotationVelocity.m4_Y;
        pThis->m30_motion.m18_velocity.m4_Y += pThis->m30_motion.m24_acceleration.m4_Y;
        pThis->m30_motion.m0_position.m4_Y += pThis->m30_motion.m18_velocity.m4_Y;
        if ((s32)pThis->m30_motion.mC_rotation.m0_X < -0x7ffffff)
        {
            pThis->m30_motion.mC_rotation.m0_X = (s32)0xf8000000;
        }
        if ((s32)pThis->m30_motion.m0_position.m4_Y < 0)
        {
            pThis->m30_motion.m0_position.m4_Y = 0;
            pThis->m28_state = 8;
            playSystemSoundEffect(0x66);
        }
        break;
    case 8:
        createExplosionAtPosition(&pThis->m30_motion.m0_position, &gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta, 0x10000, 1);
        pThis->getTask()->markFinished();
        break;
    default:
        break;
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1a])
    {
        BTL_A5_enemy_drawDebug(pThis, g_BTL_A5->getSaturnPtr(0x060b110c), pThis->m1C_entityIndex + 6);
    }
}

// 0605e220
p_workArea BTL_A5_createEnemy(sBTL_A5_FormationTask* pParent, sEntityGroup* pGroup, s32 entityIndex, s32 isLead)
{
    static const sBTL_A5_Enemy::TypedTaskDefinition def = {
        nullptr,
        &BTL_A5_enemy_Update,
        &BTL_A5_enemy_Draw,
        &BTL_A5_enemy_Delete,
    };

    s32 modelVariant = 0;
    sBTL_A5_Enemy* pEntity = createSubTaskWithCopy<sBTL_A5_Enemy>((s_workAreaCopy*)pParent, &def);
    if (!pEntity)
        return nullptr;

    pEntity->m8_formation = pParent;
    pEntity->m0_fileBundle = dramAllocatorEnd[2].mC_fileBundle->m0_fileBundle;
    pEntity->m1C_entityIndex = entityIndex;
    pEntity->m158_entityGroup = pGroup;
    pEntity->m16C_isLead = isLead;

    if (isLead == 1)
    {
        modelVariant = 1;
        pEntity->m17C_diveDamage = 0x17;
        pEntity->m17E_chargeDamage = 0xE;
    }
    else
    {
        pEntity->m17C_diveDamage = 7;
        if (gBattleManager->m6_subBattleId == 7 || gBattleManager->m6_subBattleId == 8)
            pEntity->m17E_chargeDamage = 4;
        else
            pEntity->m17E_chargeDamage = 2;
    }

    pEntity->mAC_lifeMeter = createEnemyLifeMeterTask(&pEntity->m30_motion.m0_position, 0, &pEntity->mB2_health, pEntity->m158_entityGroup->mC_formationNameIndex + modelVariant);

    if (createBattleEnemyModels(pEntity, pEntity->m0_fileBundle, pEntity->m29_modelCount, pEntity->m2C_models, g_BTL_A5->getSaturnPtr(0x060b1130 + modelVariant * 8), 1) == 0)
        return nullptr;

    initAnimation(&pEntity->m2C_models[0], pEntity->m0_fileBundle->getAnimation(0x34));
    u32 frameRandom = randomNumber();
    s32 numFrames = 0;
    if (pEntity->m2C_models[0].m30_pCurrentAnimation != nullptr)
    {
        numFrames = (s32)pEntity->m2C_models[0].m30_pCurrentAnimation->m4_numFrames;
    }
    setAnimationFrame(&pEntity->m2C_models[0], performModulo2(numFrames - 1, frameRandom));
    stepAnimation(&pEntity->m2C_models[0]);

    initBattleEnemyTargetables(pEntity);

    pEntity->m1A6_timerMax = (u16)(randomNumber() >> 0x1b) + 0x19;
    pEntity->m1A4_timer = 0;
    pEntity->m194_movementAccelZ = 0;
    pEntity->m188_movementAccelX = 0;

    u32 r;
    if ((randomNumber() & 0x8000000) == 0)
    {
        r = randomNumber() & 0xfffffff;
    }
    else
    {
        r = randomNumber() | 0xf0000000;
    }
    pEntity->m184_movementX = MTH_Mul((s32)r, 0x28f);
    if ((randomNumber() & 0x8000000) == 0)
    {
        r = randomNumber() & 0xfffffff;
    }
    else
    {
        r = randomNumber() | 0xf0000000;
    }
    pEntity->m190_movementZ = MTH_Mul((s32)r, 0x28f);

    BTL_A5_enemy_updateMovement(pEntity);

    pEntity->m30_motion.m60_positionOffset = readSaturnVec3(pEntity->m158_entityGroup->m8_dataTable + pEntity->m1C_entityIndex * 0xC);
    pEntity->m30_motion.m30_targetPosition = pEntity->m30_motion.m60_positionOffset;

    pEntity->mA8_soundEffectId = 0xA3D;
    pEntity->m30_motion.mC_rotation.m0_X = 0;
    pEntity->m30_motion.mC_rotation.m4_Y = 0x8000000;
    pEntity->m30_motion.mC_rotation.m8_Z = 0;
    pEntity->m30_motion.m6C_rotationOffset = pEntity->m30_motion.mC_rotation;
    pEntity->m30_motion.m54_targetRotation = pEntity->m30_motion.mC_rotation;

    return pEntity;
}
