#include "PDS.h"
#include "BTL_A5_single.h"
#include "BTL_A5_data.h"
#include "BTL_A5_enemy.h"
#include "BTL_A5_formation.h"
#include "battle/battleManager.h"
#include "battle/battleOverlay.h"
#include "battle/battleEngine.h"
#include "battle/battleEngineSub0.h"
#include "battle/battleDragon.h"
#include "battle/battleEnemyLifeMeter.h"
#include "battle/battleEnemyModels.h"
#include "battle/battleDebris.h"
#include "battle/battleDebug.h"
#include "battle/battleTextDisplay.h"
#include "kernel/graphicalObject.h"
#include "kernel/animation.h"
#include "kernel/fileBundle.h"
#include "kernel/vdp1AnimatedQuad.h"
#include "kernel/vdp1Allocator.h"
#include "battle/gunShotRootTask.h"
#include "battle/battleTargetable.h"
#include "audio/systemSounds.h"
#include "town/town.h"
#include "commonOverlay.h"

void battleEngine_UpdateSub1Sub0(s32 param_1);
void battleEngine_displayAttackName(int param1, int param2, int param3);
void battleEngine_PlayAttackCamera(int param1);

// The enemy's motion and interp rate are updated as an sFormationPositionBlock
static_assert(sizeof(sBattleGenericEnemyMotion) == 0x78);
static_assert(sizeof(sFormationPositionBlock) == 0x7C);

struct sBTL_A5_SingleEnemy : public s_workAreaTemplateWithArgAndBase<sBTL_A5_SingleEnemy, sBattleGenericEnemy>
{
    p_workArea m8_parent;
    s16 m20_counter;
    s16 m24_counter;
    sBTL_A5_SingleGroup* m158_group;
    s_3dModel m15C_shadowModel;
    sVec3_FP m1AC_shadowPosition;
    s32 m1B8_isLead;
    s16 m1BC;
    // size 0x1C0
};

struct sBTL_A5_SingleFormation : public s_workAreaTemplateWithCopy<sBTL_A5_SingleFormation>
{
    s16 m24_counter1;
    s16 m26_counter2;
    u8 m28_state;
    sFormationPositionBlock m2C_posBlock;
    sBTL_A5_SingleGroup mE0_group;
    s8 m10C_moveCounter;
    s8 m10D_leadsAttack;
    // size 0x110
};

// 0605c51c
static void BTL_A5_enemySingle_createChargeEffect(p_workArea pParent, sVec3_FP* pPosition, sSaturnPtr spriteData)
{
    Unimplemented();
}

// Energy ball thrown at the dragon
struct sBTL_A5_SunaProjectile : public s_workAreaTemplateWithCopy<sBTL_A5_SunaProjectile>
{
    sAnimatedQuad m8_quad;
    sVec3_FP m14_position;
    sVec3_FP m20_velocity;
    s16 m2C_delay;
    s16 m2E_lifetime;
    s32 m34_type;
    s32 m48_hasHit;
    s16 m4C_damage;
    u8 m4E_statusHits;
    sVec3_FP m50_acceleration;
    // size 0x5C
};

// 060542b4
static void BTL_A5_sunaProjectile_checkHit(sBTL_A5_SunaProjectile* pThis)
{
    if (pThis->m48_hasHit == 0)
    {
        s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
        sVec3_FP projectileView;
        transformAndAddVecByCurrentMatrix(&pThis->m14_position, &projectileView);
        sVec3_FP dragonView;
        transformAndAddVecByCurrentMatrix(&pDragon->m8_position, &dragonView);
        sVec3_FP hitPosition;
        if (sGunShotTask_UpdateSub0(&projectileView, fixedPoint(0x2000), &dragonView, fixedPoint(0x1000), &hitPosition) > 0)
        {
            applyDamageToDragon(pDragon->m8C, pThis->m4C_damage, hitPosition, 2, sVec3_FP(0, 0, 0), pThis->m4E_statusHits);
            pThis->m48_hasHit = 1;
            pThis->m_DrawMethod = nullptr;
            pThis->getTask()->markFinished();
        }
    }
}

// 06054160
static void BTL_A5_sunaProjectile_Update(sBTL_A5_SunaProjectile* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    pThis->m14_position.m0_X += pEngine->m1A0_battleAutoScrollDelta.m0_X;
    pThis->m14_position.m4_Y += pEngine->m1A0_battleAutoScrollDelta.m4_Y;
    pThis->m14_position.m8_Z += pEngine->m1A0_battleAutoScrollDelta.m8_Z;
    sGunShotTask_UpdateSub4(&pThis->m8_quad);
    if (pThis->m2C_delay-- < 1)
    {
        s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
        pThis->m50_acceleration.m0_X = (((s32)pDragon->m8_position.m0_X - (s32)pThis->m14_position.m0_X) >> 7) - ((s32)pThis->m20_velocity.m0_X >> 3);
        pThis->m50_acceleration.m4_Y = (((s32)pDragon->m8_position.m4_Y - (s32)pThis->m14_position.m4_Y) >> 7) - ((s32)pThis->m20_velocity.m4_Y >> 3);
        pThis->m50_acceleration.m8_Z = (((s32)pDragon->m8_position.m8_Z - (s32)pThis->m14_position.m8_Z) >> 7) - ((s32)pThis->m20_velocity.m8_Z >> 3);
        pThis->m20_velocity.m0_X += pThis->m50_acceleration.m0_X;
        pThis->m20_velocity.m4_Y += pThis->m50_acceleration.m4_Y;
        pThis->m20_velocity.m8_Z += pThis->m50_acceleration.m8_Z;
        pThis->m14_position.m0_X += pThis->m20_velocity.m0_X;
        pThis->m14_position.m4_Y += pThis->m20_velocity.m4_Y;
        pThis->m14_position.m8_Z += pThis->m20_velocity.m8_Z;
        BTL_A5_sunaProjectile_checkHit(pThis);
        if (pThis->m2E_lifetime-- < 0)
        {
            pThis->m_DrawMethod = nullptr;
            pThis->getTask()->markFinished();
        }
    }
}

// 06054290
static void BTL_A5_sunaProjectile_Draw(sBTL_A5_SunaProjectile* pThis)
{
    drawProjectedParticle(&pThis->m8_quad, &pThis->m14_position);
}

// 06054080
static void BTL_A5_enemySingle_createAttackEffect(p_workArea pParent, sVec3_FP* pPosition, sVec3_FP* pVelocity, s32 type)
{
    static const sBTL_A5_SunaProjectile::TypedTaskDefinition def = {
        nullptr,
        &BTL_A5_sunaProjectile_Update,
        &BTL_A5_sunaProjectile_Draw,
        nullptr,
    };
    static const std::vector<sVdp1Quad> smallSprite = initVdp1Quad(g_BTL_A5->getSaturnPtr(0x060afafc));
    static const std::vector<sVdp1Quad> largeSprite = initVdp1Quad(g_BTL_A5->getSaturnPtr(0x060afe44));

    sBTL_A5_SunaProjectile* pThis = createSiblingTaskWithCopy<sBTL_A5_SunaProjectile>((s_workAreaCopy*)pParent, &def);
    if (pThis == nullptr)
        return;

    pThis->m4_vd1Allocation = dramAllocatorEnd[0xC].mC_fileBundle->m4_vd1Allocation;
    u16 vdp1Memory = pThis->m4_vd1Allocation->m4_vdp1Memory;
    pThis->m34_type = type;
    pThis->m48_hasHit = 0;
    pThis->m2E_lifetime = 0x4B;
    pThis->m2C_delay = randomNumber() & 9;
    pThis->m4E_statusHits = 0;
    pThis->m20_velocity = *pVelocity;
    pThis->m14_position = *pPosition;
    if ((pThis->m34_type == 1) || (pThis->m34_type == 2) || (pThis->m34_type != 3))
    {
        particleInitSub(&pThis->m8_quad, vdp1Memory, &smallSprite);
        pThis->m4E_statusHits = 0;
        pThis->m4C_damage = 0x18;
    }
    else
    {
        particleInitSub(&pThis->m8_quad, vdp1Memory, &largeSprite);
        pThis->m4C_damage = 0x21;
        pThis->m4E_statusHits = 8;
    }
}

// 0605c688
static void BTL_A5_enemySingle_createSandEffect(p_workArea pParent, sVec3_FP* pPosition, sVec3_FP* pVelocity, s32 type)
{
    Unimplemented();
}

// 0605c7a8
static void BTL_A5_enemySingle_createGroundEffect(npcFileDeleter* pParent, sVec3_FP* pPosition, sVec3_FP* pVelocity, s32 type)
{
    Unimplemented();
}

// 0605bdfa
static void BTL_A5_enemySingle_onHit(sBattleGenericEnemy* pThis)
{
    pThis->m30_motion.m18_velocity.m4_Y = 0x1000;
    pThis->m30_motion.m3C_rotationVelocity.m0_X = 0xaaaaaa;
    pThis->m28_state = 3;
}

// 0605c456
static void BTL_A5_enemySingle_spawnFootstep(sBTL_A5_SingleEnemy* pThis, s32 offsetX)
{
    sVec3_FP position = pThis->m30_motion.m0_position;
    position.m0_X += offsetX;
    position.m4_Y -= 0x1800;
    position.m8_Z += 0x600;
    sVec3_FP velocity;
    velocity.m0_X = 0;
    velocity.m4_Y = 0;
    velocity.m8_Z = 0;
    BTL_A5_enemySingle_createSandEffect(pThis, &position, &velocity, 4);
}

// 0605c42a
static void BTL_A5_enemySingle_updateFootsteps(sBTL_A5_SingleEnemy* pThis)
{
    s32 step = intDivide(3, (s16)pThis->m2C_models[0].m16_previousAnimationFrame).asS32();
    if (step == 5)
    {
        BTL_A5_enemySingle_spawnFootstep(pThis, 0x1800);
    }
    else if (step == 1)
    {
        BTL_A5_enemySingle_spawnFootstep(pThis, -0x2800);
    }
}

// 0605c2bc
static void BTL_A5_enemySingle_followFormation(sBTL_A5_SingleEnemy* pThis)
{
    pThis->m30_motion.m30_targetPosition = readSaturnVec3(pThis->m158_group->m8_dataTable + pThis->m1C_entityIndex * 0xC);
    formationUpdatePosition(reinterpret_cast<sFormationPositionBlock*>(&pThis->m30_motion), &pThis->m158_group->m4_positionBlock->m0_position);
    BTL_A5_enemySingle_updateFootsteps(pThis);
}

// 0605c34c
static bool BTL_A5_enemySingle_returnToFormation(sBTL_A5_SingleEnemy* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    pThis->m30_motion.m18_velocity.m0_X = MTH_Mul(0x20000, pEngine->m1A0_battleAutoScrollDelta.m0_X);
    pThis->m30_motion.m18_velocity.m4_Y = MTH_Mul(0x20000, pEngine->m1A0_battleAutoScrollDelta.m4_Y);
    pThis->m30_motion.m18_velocity.m8_Z = MTH_Mul(0x20000, pEngine->m1A0_battleAutoScrollDelta.m8_Z);
    pThis->m30_motion.m0_position.m0_X += pThis->m30_motion.m18_velocity.m0_X;
    pThis->m30_motion.m0_position.m4_Y += pThis->m30_motion.m18_velocity.m4_Y;
    pThis->m30_motion.m0_position.m8_Z += pThis->m30_motion.m18_velocity.m8_Z;
    sVec3_FP* pFormationPosition = &pThis->m158_group->m4_positionBlock->m0_position;
    pThis->m30_motion.m30_targetPosition.m0_X = pThis->m30_motion.m60_positionOffset.m0_X + pFormationPosition->m0_X;
    pThis->m30_motion.m30_targetPosition.m4_Y = pThis->m30_motion.m60_positionOffset.m4_Y + pFormationPosition->m4_Y;
    pThis->m30_motion.m30_targetPosition.m8_Z = pThis->m30_motion.m60_positionOffset.m8_Z + pFormationPosition->m8_Z;
    pThis->m30_motion.m30_targetPosition.m0_X -= pThis->m30_motion.m0_position.m0_X;
    pThis->m30_motion.m30_targetPosition.m4_Y -= pThis->m30_motion.m0_position.m4_Y;
    pThis->m30_motion.m30_targetPosition.m8_Z -= pThis->m30_motion.m0_position.m8_Z;
    BTL_A5_enemySingle_updateFootsteps(pThis);
    return (s32)pThis->m30_motion.m30_targetPosition.m8_Z >= 0;
}

// 0605be3c
static void BTL_A5_enemySingle_Update(sBTL_A5_SingleEnemy* pThis)
{
    if (battleGenericEnemy_updateDamage(pThis) == 1)
    {
        pThis->m158_group->m13_attackingMask |= (u8)shiftLeft32(1, pThis->m1C_entityIndex);
        pThis->m14_flags &= 0xf9ffffff;
        if (pThis->mB2_health < 1)
        {
            battleGenericEnemy_cleanup(pThis, nullptr);
            playSystemSoundEffect(0x66);
            BTL_A5_countEnemyKilled();
            pThis->mAC_lifeMeter->m31 |= 1;
            pThis->mAC_lifeMeter->m31 |= 8;
            pThis->m28_state = 7;
        }
        else
        {
            playSystemSoundEffect(0x65);
            battleGenericEnemy_startHitReaction(pThis, &BTL_A5_enemySingle_onHit);
        }
    }

    switch (pThis->m28_state)
    {
    case 0:
        stepAnimation(&pThis->m2C_models[0]);
        BTL_A5_enemySingle_followFormation(pThis);
        if (pThis->m14_flags & 0x4000000)
        {
            pThis->m28_state = 1;
            if (pThis->m1B8_isLead == 1)
            {
                BTL_A5_enemySingle_createChargeEffect(pThis, pThis->m2C_models[0].m54_targetables[2].m8, g_BTL_A5->getSaturnPtr(0x060afe44));
            }
            else
            {
                BTL_A5_enemySingle_createChargeEffect(pThis, pThis->m2C_models[0].m54_targetables[0].m8, g_BTL_A5->getSaturnPtr(0x060afafc));
            }
            pThis->m158_group->m12_reformCounter += (u8)performModulo2(3, randomNumber());
        }
        break;
    case 1:
        stepAnimation(&pThis->m2C_models[0]);
        BTL_A5_enemySingle_followFormation(pThis);
        if (pThis->m14_flags & 0x2000000)
        {
            pThis->m28_state = 2;
            s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
            sVec3_FP velocity;
            velocity.m0_X = pEngine->m1A0_battleAutoScrollDelta.m0_X;
            velocity.m4_Y = pEngine->m1A0_battleAutoScrollDelta.m4_Y;
            velocity.m8_Z = pEngine->m1A0_battleAutoScrollDelta.m8_Z - pEngine->m1A0_battleAutoScrollDelta.m8_Z;
            if (pThis->m1B8_isLead == 1)
            {
                BTL_A5_enemySingle_createAttackEffect(pThis, pThis->m2C_models[0].m54_targetables[2].m8, &velocity, 3);
            }
            else
            {
                BTL_A5_enemySingle_createAttackEffect(pThis, pThis->m2C_models[0].m54_targetables[0].m8, &velocity, 0);
            }
            playSystemSoundEffect(0x69);
        }
        break;
    case 2:
        stepAnimation(&pThis->m2C_models[0]);
        BTL_A5_enemySingle_followFormation(pThis);
        if (pThis->m24_counter++ > 0x4B)
        {
            pThis->m24_counter = 0;
            pThis->m14_flags &= ~0x2000000;
            pThis->m28_state = 0;
        }
        break;
    case 3:
        pThis->m30_motion.mC_rotation.m0_X -= pThis->m30_motion.m3C_rotationVelocity.m0_X;
        if ((s32)pThis->m30_motion.mC_rotation.m0_X < -0x3ffffff)
        {
            pThis->m30_motion.mC_rotation.m0_X = -0x4000000;
        }
        pThis->m30_motion.m0_position.m4_Y -= pThis->m30_motion.m18_velocity.m4_Y;
        if ((s32)pThis->m30_motion.m0_position.m4_Y < 1)
        {
            pThis->m30_motion.m0_position.m4_Y = 0;
            pThis->m30_motion.mC_rotation.m0_X = 0;
            initAnimation(&pThis->m2C_models[0], pThis->m0_fileBundle->getAnimation(0x74));
            stepAnimation(&pThis->m2C_models[0]);
            pThis->m28_state = 4;
        }
        break;
    case 4:
        if (pThis->m20_counter++ > 0x3C)
        {
            pThis->m20_counter = 0;
            pThis->m28_state = 5;
            pThis->m14_flags &= ~0x40000000;
            initAnimation(&pThis->m2C_models[0], pThis->m0_fileBundle->getAnimation(0x70));
        }
        BTL_A5_enemySingle_createGroundEffect(dramAllocatorEnd[6].mC_fileBundle, &pThis->m30_motion.m0_position, &pThis->m30_motion.m18_velocity, 0);
        stepAnimation(&pThis->m2C_models[0]);
        break;
    case 5:
        stepAnimation(&pThis->m2C_models[0]);
        stepAnimation(&pThis->m2C_models[0]);
        stepAnimation(&pThis->m2C_models[0]);
        if (BTL_A5_enemySingle_returnToFormation(pThis))
        {
            pThis->m28_state = 6;
            pThis->m158_group->m12_reformCounter += (u8)(randomNumber() & 1);
        }
        break;
    case 6:
        stepAnimation(&pThis->m2C_models[0]);
        stepAnimation(&pThis->m2C_models[0]);
        BTL_A5_enemySingle_followFormation(pThis);
        if (pThis->m20_counter++ > 0xF)
        {
            pThis->m20_counter = 0;
            pThis->m28_state = 0;
            pThis->m158_group->m13_attackingMask &= ~(u8)shiftLeft32(1, pThis->m1C_entityIndex);
            pThis->m14_flags &= 0xf9ffffff;
        }
        break;
    case 7:
        pThis->m28_state = 8;
        break;
    case 8:
        pThis->m158_group->m13_attackingMask &= ~(u8)shiftLeft32(1, pThis->m1C_entityIndex);
        pThis->m14_flags &= 0xf9ffffff;
        createBoneDebrisExplosion((s_workAreaCopy*)dramAllocatorEnd[0xC].mC_fileBundle, &pThis->m2C_models[0],
            &pThis->m30_motion.m0_position, &pThis->m30_motion.mC_rotation, nullptr, nullptr,
            -0x2C, dramAllocatorEnd[6].mC_fileBundle, 0x060b056c, 0x1fffff, 0, 0x10000, 0);
        pThis->m_DrawMethod = nullptr;
        pThis->getTask()->markFinished();
        pThis->m158_group->mF_deadCount++;
        pThis->m158_group->m14_isDead[pThis->m1C_entityIndex] = 1;
        break;
    default:
        break;
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A] || gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1C])
    {
        battleGenericEnemy_drawDebug(pThis, g_BTL_A5->getSaturnPtr(0x060b0004), pThis->m1C_entityIndex + 0x11);
    }
}

// 0605c4cc
static void BTL_A5_enemySingle_Draw(sBTL_A5_SingleEnemy* pThis)
{
    battleGenericEnemy_draw(pThis);
    pThis->m1AC_shadowPosition.m0_X = pThis->m30_motion.m0_position.m0_X;
    pThis->m1AC_shadowPosition.m4_Y = 0;
    pThis->m1AC_shadowPosition.m8_Z = pThis->m30_motion.m0_position.m8_Z + 0x1000;
    pushCurrentMatrix();
    translateCurrentMatrix(&pThis->m1AC_shadowPosition);
    pThis->m15C_shadowModel.m18_drawFunction(&pThis->m15C_shadowModel);
    popMatrix();
}

// 060a3c88
static void BTL_A5_enemySingle_Delete(sBTL_A5_SingleEnemy* pThis)
{
    battleGenericEnemy_delete(pThis);
}

// 0605bbd0
p_workArea BTL_A5_createEnemySingle(p_workArea pParent, sBTL_A5_SingleGroup* pGroup, s32 entityIndex, s32 isLead)
{
    static const sBTL_A5_SingleEnemy::TypedTaskDefinition def = {
        nullptr,
        &BTL_A5_enemySingle_Update,
        &BTL_A5_enemySingle_Draw,
        &BTL_A5_enemySingle_Delete,
    };

    sBTL_A5_SingleEnemy* pThis = createSubTaskWithCopy<sBTL_A5_SingleEnemy>((s_workAreaCopy*)pParent, &def);
    if (pThis == nullptr)
        return nullptr;

    pThis->m8_parent = pParent;
    pThis->m0_fileBundle = dramAllocatorEnd[0xC].mC_fileBundle->m0_fileBundle;
    pThis->m1C_entityIndex = entityIndex;
    pThis->m158_group = pGroup;
    pThis->m1B8_isLead = isLead;
    if (isLead != 1)
    {
        pThis->m1BC = 0x18;
    }
    else
    {
        pThis->m1BC = 0x21;
    }

    s32 modelVariant = (isLead == 1) ? 1 : 0;
    pThis->mAC_lifeMeter = createEnemyLifeMeterTask(&pThis->m30_motion.m0_position, 0, &pThis->mB2_health, pThis->m158_group->mC_formationNameIndex + modelVariant);

    if (createBattleEnemyModels(pThis, pThis->m0_fileBundle, pThis->m29_modelCount, pThis->m2C_models, g_BTL_A5->getSaturnPtr(0x060b0028 + modelVariant * 8), 1) == 0)
        return nullptr;

    initAnimation(&pThis->m2C_models[0], pThis->m0_fileBundle->getAnimation(0x70));
    u32 frameRandom = randomNumber();
    s32 numFrames = 0;
    if (pThis->m2C_models[0].m30_pCurrentAnimation != nullptr)
    {
        numFrames = (s32)pThis->m2C_models[0].m30_pCurrentAnimation->m4_numFrames;
    }
    setAnimationFrame(&pThis->m2C_models[0], performModulo2(numFrames - 1, frameRandom));
    stepAnimation(&pThis->m2C_models[0]);

    initBattleEnemyTargetables(pThis);
    pThis->m144_quadrantLightColors[0] = 0x14;
    pThis->m144_quadrantLightColors[1] = 10;
    pThis->m144_quadrantLightColors[2] = 1;
    pThis->m144_quadrantLightColors[3] = 10;

    if (init3DModelRawData(pThis, &pThis->m15C_shadowModel, 0, pThis->m0_fileBundle, 0xC, nullptr,
        pThis->m0_fileBundle->getStaticPose(0x6C, pThis->m0_fileBundle->getModelHierarchy(0xC)->countNumberOfBones()), nullptr, nullptr) == 0)
    {
        pThis->getTask()->markFinished();
    }
    stepAnimation(&pThis->m15C_shadowModel);

    pThis->m30_motion.mC_rotation.m0_X = 0;
    pThis->m30_motion.mC_rotation.m4_Y = 0x8000000;
    pThis->m30_motion.mC_rotation.m8_Z = 0;
    pThis->m30_motion.m6C_rotationOffset = pThis->m30_motion.mC_rotation;
    pThis->m30_motion.m54_targetRotation = pThis->m30_motion.mC_rotation;
    pThis->m30_motion.m60_positionOffset = readSaturnVec3(pThis->m158_group->m8_dataTable + pThis->m1C_entityIndex * 0xC);
    pThis->m30_motion.m30_targetPosition = pThis->m30_motion.m60_positionOffset;
    pThis->mA8_interpRate = 0x51E;
    pThis->m1AC_shadowPosition = pThis->m30_motion.m0_position;
    return pThis;
}

// 0605af6c
static void BTL_A5_formationSingle_setupData(sBTL_A5_SingleFormation* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    s8 formationIndex = pThis->mE0_group.m11_formationIndex++;
    if (formationIndex == 0)
    {
        pThis->mE0_group.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060af954);
        pEngine->m45C_perQuadrantDragonSpeed[2] = 0x2a000;
        pEngine->m45C_perQuadrantDragonSpeed[0] = 0x31000;
        pEngine->m45C_perQuadrantDragonSpeed[3] = 0x2e000;
        pEngine->m45C_perQuadrantDragonSpeed[1] = 0x2e000;
        pEngine->m364_perQuadrantDragonAltitude[0] = 0x2c000;
        pEngine->m364_perQuadrantDragonAltitude[1] = 0x2d000;
        pEngine->m364_perQuadrantDragonAltitude[2] = 0x3f000;
        pEngine->m364_perQuadrantDragonAltitude[3] = 0x26000;
    }
    else if (formationIndex == 1)
    {
        pThis->mE0_group.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060af99c);
        pEngine->m45C_perQuadrantDragonSpeed[2] = 0x20000;
        pEngine->m45C_perQuadrantDragonSpeed[0] = 0x31000;
        pEngine->m45C_perQuadrantDragonSpeed[3] = 0x2e000;
        pEngine->m45C_perQuadrantDragonSpeed[1] = 0x2e000;
        pEngine->m364_perQuadrantDragonAltitude[0] = 0x2c000;
        pEngine->m364_perQuadrantDragonAltitude[1] = 0x2d000;
        pEngine->m364_perQuadrantDragonAltitude[2] = 0x3f000;
        pEngine->m364_perQuadrantDragonAltitude[3] = 0x2d000;
    }
    else
    {
        pThis->mE0_group.m8_dataTable = g_BTL_A5->getSaturnPtr(0x060af90c);
        pEngine->m45C_perQuadrantDragonSpeed[2] = 0x2a000;
        pEngine->m45C_perQuadrantDragonSpeed[0] = 0x31000;
        pEngine->m45C_perQuadrantDragonSpeed[3] = 0x30000;
        pEngine->m45C_perQuadrantDragonSpeed[1] = 0x30000;
        pEngine->m364_perQuadrantDragonAltitude[0] = 0x2c000;
        pEngine->m364_perQuadrantDragonAltitude[1] = 0x27000;
        pEngine->m364_perQuadrantDragonAltitude[2] = 0x3f000;
        pEngine->m364_perQuadrantDragonAltitude[3] = 0x27000;
        pThis->mE0_group.m11_formationIndex = 0;
    }
}

// 0605ae48
static void BTL_A5_formationSingle_Init(sBTL_A5_SingleFormation* pThis)
{
    allocateNPC(pThis, 0xC);
    pThis->mE0_group.mC_formationNameIndex = 0x11;
    gBattleManager->m10_battleOverlay->m4_battleEngine->m3CC->m2 = 0x78;
    battleEngine_UpdateSub1Sub0(0);
    sSaturnPtr nameTableEntry = gCommonFile->getSaturnPtr(0x0020179c) + pThis->mE0_group.mC_formationNameIndex * 8;
    displayFormationName(6, readSaturnS8(nameTableEntry + 3), readSaturnS8(nameTableEntry + 2));
    pThis->mE0_group.m12_reformCounter = 0;
    pThis->mE0_group.m11_formationIndex = randomNumber() & 3;
    BTL_A5_formationSingle_setupData(pThis);
    pThis->mE0_group.m13_attackingMask = 0;
    pThis->mE0_group.m4_positionBlock = &pThis->m2C_posBlock;
    pThis->mE0_group.mE_numEntities = 6;
    pThis->mE0_group.mF_deadCount = 0;
    pThis->mE0_group.m0_entityArray = (p_workArea*)allocateHeapForTask(pThis, pThis->mE0_group.mE_numEntities * sizeof(p_workArea));
    for (int i = 0; i < pThis->mE0_group.mE_numEntities; i++)
    {
        s32 isLead = 0;
        if ((i == 0) || (i == 1))
        {
            isLead = 1;
        }
        pThis->mE0_group.m0_entityArray[i] = BTL_A5_createEnemySingle(pThis, &pThis->mE0_group, i, isLead);
        if (pThis->mE0_group.m0_entityArray[i] == nullptr)
        {
            pThis->mE0_group.mF_deadCount++;
        }
        pThis->mE0_group.m14_isDead[i] = 0;
    }
}

// 0605b558
static void BTL_A5_formationSingle_spreadEnemies(sBTL_A5_SingleFormation* pThis)
{
    sBTL_A5_SingleGroup& group = pThis->mE0_group;
    if (group.m12_reformCounter > 0x3F)
    {
        group.m12_reformCounter &= 0x3F;
        BTL_A5_formationSingle_setupData(pThis);
    }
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

// 0605b83c
static void BTL_A5_formationSingle_chooseAttack(sBTL_A5_SingleFormation* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sBTL_A5_SingleGroup& group = pThis->mE0_group;
    bool anyReady = false;
    bool leadsAttack = false;
    s8 moveDirection = 2;

    u8 quadrant = pEngine->m22C_dragonCurrentQuadrant;
    if (quadrant != 0)
    {
        if (quadrant == 1)
        {
            moveDirection = 1;
        }
        else if (quadrant == 2)
        {
            if (group.m13_attackingMask != 0)
                return;
            if (pThis->m10C_moveCounter++ != 0)
            {
                battleEngine_initiateEnemyMoveDragon(3, 0x3c);
                pThis->m10C_moveCounter = 0;
            }
            pThis->m28_state = 4;
            return;
        }
        else if (quadrant != 3)
        {
            return;
        }
        if (group.m13_attackingMask != 0)
            return;
        battleEngine_initiateEnemyMoveDragon(moveDirection, 0x3c);
        pThis->m28_state = 4;
        return;
    }

    if ((gBattleManager->m10_battleOverlay->m18_dragon->m1C0_statusModifiers & (1 << eDragonStatus_stop)) == 0)
    {
        if ((group.m14_isDead[0] == 0) || (group.m14_isDead[1] == 0))
        {
            for (int i = 0; i < 2; i++)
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
                    leadsAttack = true;
                }
            }
        }
        else
        {
            for (int i = 2; i < group.mE_numEntities; i++)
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
        }
    }
    else if ((group.m14_isDead[2] == 0) || (group.m14_isDead[3] == 0) || (group.m14_isDead[4] == 0) || (group.m14_isDead[5] == 0))
    {
        for (int i = 2; i < group.mE_numEntities; i++)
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
    }
    else
    {
        s8 moveCounter = pThis->m10C_moveCounter++;
        if (moveCounter == 0)
        {
            moveDirection = 1;
        }
        if ((moveCounter == 0) || (moveCounter == 1))
        {
            battleEngine_initiateEnemyMoveDragon(moveDirection, 0x3c);
            pThis->m28_state = 4;
        }
        else if (moveCounter == 2)
        {
            pThis->m28_state = 4;
        }
        else
        {
            for (int i = 0; i < 2; i++)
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
                    leadsAttack = true;
                }
            }
            pThis->m10C_moveCounter = 0;
        }
    }

    // The original also lands here after setting state 4 above, so state 4 is overwritten when nobody attacks
    if (!anyReady)
    {
        pThis->m28_state = 3;
        pEngine->m3CC->m8 = 0;
        pEngine->m3CC->m0 = 0;
        return;
    }

    if (leadsAttack)
    {
        pThis->m10D_leadsAttack = 1;
        for (int i = 0; i < 2; i++)
        {
            if (group.m14_isDead[i] == 0)
            {
                battleGenericEnemyGroup_startEntityAttack2(&group, i);
            }
        }
    }
    else
    {
        pThis->m10D_leadsAttack = 0;
        for (int i = 2; i < group.mE_numEntities; i++)
        {
            if (group.m14_isDead[i] == 0)
            {
                battleGenericEnemyGroup_startEntityAttack2(&group, i);
            }
        }
    }
    battleEngine_PlayAttackCamera(1);
    battleEngine_FlagQuadrantBitForAttack(1);
    pThis->m28_state = 5;
}

// 0605b1a8
static void BTL_A5_formationSingle_Update(sBTL_A5_SingleFormation* pThis)
{
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    pEngine->m3B2_numBattleFormationRunning++;
    formationCleanupEntityArray(&pThis->mE0_group);
    if (formationAreAllEntitiesDead(&pThis->mE0_group) == 1)
    {
        pThis->m28_state = 9;
        pEngine->m3CC->m8 = 0;
        pEngine->m3CC->m0 = 0;
        pEngine->m3CC->m2 = 0;
        pEngine->m3CC->m4 = 0;
    }
    BTL_A5_formationSingle_spreadEnemies(pThis);
    formationUpdatePosition(&pThis->m2C_posBlock, &pEngine->mC_battleCenter);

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
            BTL_A5_createVoiceText(pThis, 9, 0xF, "B_A5_03.PCM");
            battleEngine_restoreCameraDefault();
            pThis->m28_state = 2;
        }
        break;
    case 2:
        if (pThis->m24_counter1++ > 0x4B)
        {
            pThis->m24_counter1 = 0;
            pEngine->m188_flags.m100_attackAnimationFinished = 1;
            pThis->m28_state = 4;
        }
        break;
    case 3:
        if (battleEngine_isPlayerTurnActive() == 1)
            return;
        if ((pEngine->m3CC->m8 == 1) && (pThis->mE0_group.m13_attackingMask == 0))
        {
            BTL_A5_formationSingle_chooseAttack(pThis);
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
            battleEngine_displayAttackName((pThis->m10D_leadsAttack == 0) ? 7 : 8, 0x23, 0);
            pThis->m28_state = 6;
        }
        break;
    case 6:
        if (pThis->m24_counter1++ > 0x2D)
        {
            pThis->m24_counter1 = 0;
            battleGenericEnemyGroup_launchAttack(&pThis->mE0_group);
            pThis->m28_state = 7;
        }
        break;
    case 7:
        if (pThis->m24_counter1++ > 0x3C)
        {
            pThis->m24_counter1 = 0;
            pEngine->m188_flags.m100_attackAnimationFinished = 1;
            pThis->m28_state = 8;
        }
        break;
    case 8:
        if (battleEngine_isPlayerTurnActive() == 0)
        {
            pThis->m28_state = 3;
            pEngine->m3CC->m8 = 0;
            pEngine->m3CC->m0 = 0;
            battleEngine_restoreCameraDefault();
        }
        break;
    case 9:
        if (pThis->m26_counter2++ > 0x5A)
        {
            pThis->m26_counter2 = 0;
            decreaseNPCRefCount(0xC);
            pThis->getTask()->markFinished();
        }
        break;
    default:
        pThis->m28_state = 9;
        break;
    }

    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A] || gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1C])
    {
        formationDrawDebug(pThis, g_BTL_A5->getSaturnPtr(0x060af8e4));
        vdp2DebugPrintSetPosition(10, 5);
        vdp2PrintfSmallFont("%2d", pThis->mE0_group.m13_attackingMask);
        vdp2DebugPrintSetPosition(0xC, 5);
        vdp2PrintfSmallFont("%1d", (gBattleManager->m10_battleOverlay->m18_dragon->m1C0_statusModifiers & 1) != 0);
        if (readKeyboardTable1(0x95))
        {
            BTL_A5_formationSingle_setupData(pThis);
        }
        vdp2DebugPrintSetPosition(0, 0xF);
        vdp2PrintfSmallFont("refo: %3d", pThis->mE0_group.m12_reformCounter);
        vdp2DebugPrintSetPosition(0, 0x10);
        vdp2PrintfSmallFont("form: %3d", pThis->mE0_group.m11_formationIndex);
    }
}

// 0605b112
void BTL_A5_createFormation_single(s_workAreaCopy* pParent, u32 arg0)
{
    static const sBTL_A5_SingleFormation::TypedTaskDefinition def = {
        nullptr,
        &BTL_A5_formationSingle_Update,
        nullptr,
        nullptr,
    };

    sBTL_A5_SingleFormation* pTask = createSubTaskWithCopy<sBTL_A5_SingleFormation>(pParent, &def);
    if (pTask == nullptr)
        return;

    BTL_A5_formationSingle_Init(pTask);
    battleEngine_FlagQuadrantBitForSafety(1);
    battleEngine_FlagQuadrantBitForDanger(0xE);
    pTask->m2C_posBlock.m78_interpRate = 0xA3D;
    pTask->m2C_posBlock.m0_position.m4_Y = 0;
    pTask->m2C_posBlock.m60_currentInterp.m4_Y = 0;
    pTask->m2C_posBlock.m30_target.m4_Y = 0;
    if (gBattleManager->m6_subBattleId == 4)
    {
        pTask->m28_state = 0;
    }
    else
    {
        pTask->m28_state = 3;
    }
}
