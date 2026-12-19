#include "PDS.h"
#include "BTL_A7_2_enemy.h"
#include "BTL_A7_2_formation.h"
#include "BTL_A7_2_data.h"
#include "battle/battleManager.h"
#include "battle/battleOverlay.h"
#include "battle/battleEngine.h"
#include "battle/battleDragon.h"
#include "battle/battleDebug.h"
#include "battle/battleDebris.h"
#include "battle/battleTargetable.h"
#include "battle/battleEnemyModels.h"
#include "battle/battleEnemyLifeMeter.h"
#include "battle/battleEnemyProjectile.h"
#include "battle/particleEffect.h"
#include "battle/gunShotRootTask.h"
#include "kernel/graphicalObject.h"
#include "kernel/animation.h"
#include "kernel/fileBundle.h"
#include "kernel/vdp1AnimatedQuad.h"
#include "audio/soundDriver.h"
#include "audio/systemSounds.h"
#include "mainMenuDebugTasks.h"

void createExplosionAtPosition(sVec3_FP* param_1, sVec3_FP* param_2, int param_3, u8 param_4);
void setupConditionalLightColor(int param_1);
void clearLightColor();
void increaseStatsCount(int statIndex);

// Craymen's flagship (AWEN) and its Elite Guard: two Punishers (KARAA72), each carrying six homing mines

static_assert(sizeof(sBattleGenericEnemyMotion) == 0x78);

// 0605a7cc
static void BTL_A7_2_countEnemyKilled()
{
    increaseStatsCount(8);
}

struct sBTL_A7_2_Smoke : public s_workAreaTemplateWithArgAndBase<sBTL_A7_2_Smoke, sBattleGenericEnemy>
{
    p_workArea m8_parent;
    sVec3_FP* m158_pSource;
    // size 0x15C
};

struct sBTL_A7_2_Dust : public s_workAreaTemplateWithArgAndBase<sBTL_A7_2_Dust, sBattleGenericEnemy>
{
    p_workArea m8_parent;
    // size 0x158
};

// 0605429c
static void BTL_A7_2_effect_draw(sBattleGenericEnemy* pThis)
{
    for (int i = 0; i < (s8)pThis->m29_modelCount; i++)
    {
        pushCurrentMatrix();
        translateCurrentMatrix(&pThis->m30_motion.m0_position);
        rotateCurrentMatrixYXZ(&pThis->m30_motion.mC_rotation);
        s_3dModel* pModel = &pThis->m2C_models[i];
        pModel->m18_drawFunction(pModel);
        popMatrix();
    }
}

// 0605414c
static void BTL_A7_2_smoke_update(sBTL_A7_2_Smoke* pThis)
{
    pThis->m30_motion.m0_position = *pThis->m158_pSource;
    s16 frame = (s16)stepAnimation(&pThis->m2C_models[0]);
    if (frame == ((&pThis->m2C_models[0])->m30_pCurrentAnimation ? (s16)(&pThis->m2C_models[0])->m30_pCurrentAnimation->m4_numFrames : 0) - 1)
    {
        pThis->getTask()->markFinished();
    }
}

// 06054078
static p_workArea BTL_A7_2_createSmoke(s_workAreaCopy* pParent, sVec3_FP* pSource, s32 rotationY)
{
    static const sBTL_A7_2_Smoke::TypedTaskDefinition definition = { nullptr, &BTL_A7_2_smoke_update, (void(*)(sBTL_A7_2_Smoke*))&BTL_A7_2_effect_draw, nullptr }; // 060a45f8
    sBTL_A7_2_Smoke* pThis = createSubTaskWithCopy<sBTL_A7_2_Smoke>(pParent, &definition);
    if (pThis == nullptr)
        return nullptr;

    pThis->m8_parent = pParent;
    pThis->m0_fileBundle = dramAllocatorEnd[6].mC_fileBundle->m0_fileBundle;
    if (createBattleEnemyModels(pThis, pThis->m0_fileBundle, pThis->m29_modelCount, pThis->m2C_models, g_BTL_A7_2->getSaturnPtr(0x060a4608), 1) == 0)
        return nullptr;

    initAnimation(&pThis->m2C_models[0], pThis->m0_fileBundle->getAnimation(0x194));
    stepAnimation(&pThis->m2C_models[0]);
    pThis->m158_pSource = pSource;
    pThis->m30_motion.m60_positionOffset = *pThis->m158_pSource;
    pThis->m30_motion.m30_targetPosition = pThis->m30_motion.m60_positionOffset;
    pThis->mA8_interpRate = 0xA3D;
    pThis->m30_motion.mC_rotation.m0_X = 0;
    pThis->m30_motion.mC_rotation.m4_Y = rotationY;
    pThis->m30_motion.mC_rotation.m8_Z = 0;
    pThis->m30_motion.m6C_rotationOffset = pThis->m30_motion.mC_rotation;
    pThis->m30_motion.m54_targetRotation = pThis->m30_motion.mC_rotation;
    return pThis;
}

// 06054262
static void BTL_A7_2_dust_update(sBTL_A7_2_Dust* pThis)
{
    s16 frame = (s16)stepAnimation(&pThis->m2C_models[0]);
    if (frame == ((&pThis->m2C_models[0])->m30_pCurrentAnimation ? (s16)(&pThis->m2C_models[0])->m30_pCurrentAnimation->m4_numFrames : 0) - 1)
    {
        pThis->getTask()->markFinished();
    }
}

// 060541c4
static p_workArea BTL_A7_2_createDust(s_workAreaCopy* pParent, sVec3_FP* pPosition)
{
    static const sBTL_A7_2_Dust::TypedTaskDefinition definition = { nullptr, &BTL_A7_2_dust_update, (void(*)(sBTL_A7_2_Dust*))&BTL_A7_2_effect_draw, nullptr }; // 060a4610
    sBTL_A7_2_Dust* pThis = createSubTaskWithCopy<sBTL_A7_2_Dust>(pParent, &definition);
    if (pThis == nullptr)
        return nullptr;

    pThis->m8_parent = pParent;
    pThis->m0_fileBundle = dramAllocatorEnd[6].mC_fileBundle->m0_fileBundle;
    if (createBattleEnemyModels(pThis, pThis->m0_fileBundle, pThis->m29_modelCount, pThis->m2C_models, g_BTL_A7_2->getSaturnPtr(0x060a4620), 1) == 0)
        return nullptr;

    initAnimation(&pThis->m2C_models[0], pThis->m0_fileBundle->getAnimation(0x198));
    stepAnimation(&pThis->m2C_models[0]);
    pThis->m30_motion.m0_position.m0_X = pPosition->m0_X;
    pThis->m30_motion.m0_position.m4_Y = 0;
    pThis->m30_motion.m0_position.m8_Z = pPosition->m8_Z;
    pThis->m30_motion.mC_rotation.m0_X = 0;
    pThis->m30_motion.mC_rotation.m4_Y = 0;
    pThis->m30_motion.mC_rotation.m8_Z = 0;
    pThis->m30_motion.m6C_rotationOffset = pThis->m30_motion.mC_rotation;
    pThis->m30_motion.m54_targetRotation = pThis->m30_motion.mC_rotation;
    return pThis;
}

// 0605432c
static void BTL_A7_2_createSparks(sVec3_FP* pPosition)
{
    static const std::vector<sVdp1Quad> sparkSprite = initVdp1Quad(g_BTL_A7_2->getSaturnPtr(0x060ab054));
    s_battleEngine* pEngine = gBattleManager->m10_battleOverlay->m4_battleEngine;
    sVec3_FP acceleration;
    acceleration.m0_X = 0;
    acceleration.m4_Y = 0x160;
    acceleration.m8_Z = 0;
    sVec3_FP velocity = pEngine->m1A0_battleAutoScrollDelta;
    switch (pEngine->m22C_dragonCurrentQuadrant)
    {
    case 0:
        velocity.m0_X = (s32)(randomNumber() & 0x7FF) - 0x400;
        velocity.m8_Z = (s32)(randomNumber() & 0x7FF) + 0x1C00;
        break;
    case 1:
        velocity.m0_X = (s32)(randomNumber() & 0x7FF) + 0x1C00;
        velocity.m8_Z = (s32)(randomNumber() & 0x7FF) - 0x400;
        break;
    case 2:
        velocity.m0_X = (s32)(randomNumber() & 0x7FF) - 0x400;
        velocity.m8_Z = (s32)(randomNumber() & 0x7FF) - 0x2400;
        break;
    case 3:
        velocity.m0_X = (s32)(randomNumber() & 0x7FF) - 0x2400;
        velocity.m8_Z = (s32)(randomNumber() & 0x7FF) - 0x400;
        break;
    default:
        break;
    }
    velocity.m4_Y = (s32)(randomNumber() & 0x7FF) - 0x400;
    createParticleEffect(dramAllocatorEnd[0].mC_fileBundle, &sparkSprite, pPosition, &velocity, &acceleration, 0x40000, nullptr, 0);
}

//
// Flagship
//

struct sBTL_A7_2_Flagship : public s_workAreaTemplateWithArgAndBase<sBTL_A7_2_Flagship, sBattleGenericEnemy>
{
    p_workArea m8_formation;
    s16 m20_counter;
    sEntityGroup* m158_group;
    sSaturnPtr m15C_positionData;
    s32 m160_bobAngle;
    sVec3_FP m164_projectileTarget;
    s32 m170;
    sBattleProjectileParams m174_hatchProjectile;
    sBattleProjectileParams m1A4_centerProjectile;
    s8 m1D4_hatch0State;
    s8 m1D5_hatch0ShotCount;
    s16 m1D6_hatch0Timer;
    s_3dModel* m1D8_hatch0Model;
    s16 m1DC_hatch0OpenAnimation;
    s16 m1DE_hatch0CloseAnimation;
    s8 m1E0_hatch1State;
    s8 m1E1_hatch1ShotCount;
    s16 m1E2_hatch1Timer;
    s_3dModel* m1E4_hatch1Model;
    s16 m1E8_hatch1OpenAnimation;
    s16 m1EA_hatch1CloseAnimation;
    s8 m1EC_centerState;
    s16 m1EE_centerTimer;
    s_3dModel* m1F0_centerModel;
    s16 m1F4_centerOpenAnimation;
    s16 m1F6_centerCloseAnimation;
    s_3dModel m204_shadowModel;
    sVec3_FP m254_shadowPosition;
    // size 0x260
};

static const s16 BTL_A7_2_hatchShotDelays[2] = { 3, 15 }; // 060a4e08

static const s32 BTL_A7_2_flagshipHullTargetables[8] = { 5, 4, 3, 2, 1, 0, 6, 7 };
static const s32 BTL_A7_2_flagshipDeckTargetables[8] = { 13, 12, 10, 9, 11, 16, 15, 14 };

// 060562a0
static void BTL_A7_2_flagship_onDeath(sBattleGenericEnemy* pThis)
{
    playSystemSoundEffect(0x68);
    BTL_A7_2_countEnemyKilled();
    pThis->mAC_lifeMeter->m31 |= 1;
    pThis->mAC_lifeMeter->m31 |= 8;
}

// 060562d2
static void BTL_A7_2_flagship_onHit(sBattleGenericEnemy* pThis)
{
    pThis->mC8_hitMotion.m48_rotationAcceleration.m0_X += (s32)performModulo2(0x60000, randomNumber()) - 0x30000;
    pThis->mC8_hitMotion.m48_rotationAcceleration.m4_Y += (s32)performModulo2(0x60000, randomNumber()) - 0x30000;
    pThis->mC8_hitMotion.m48_rotationAcceleration.m8_Z += (s32)performModulo2(0x60000, randomNumber()) - 0x30000;
    pThis->m140_hitReactionState = 1;
}

// 0605613c
static void BTL_A7_2_flagship_updateDamageAndPosition(sBTL_A7_2_Flagship* pThis)
{
    if (battleGenericEnemy_updateDamage(pThis) == 1)
    {
        if (pThis->mB2_health < 1)
        {
            battleGenericEnemy_cleanup(pThis, &BTL_A7_2_flagship_onDeath);
            pThis->m158_group->mF_deadCount++;
            pThis->m28_state = 2;
        }
        else
        {
            battleGenericEnemy_startHitReaction(pThis, &BTL_A7_2_flagship_onHit);
        }
    }
    battleGenericEnemy_endHitReaction(pThis);
    pThis->m30_motion.m30_targetPosition = readSaturnVec3(pThis->m158_group->m8_dataTable + pThis->m1C_entityIndex * 0xC);
    if (pThis->m14_flags & 0x1000)
    {
        pThis->m30_motion.m30_targetPosition.m0_X += (s32)(randomNumber() & 0x7FFF) - 0x4000;
    }
    formationUpdatePosition(reinterpret_cast<sFormationPositionBlock*>(&pThis->m30_motion), &pThis->m158_group->m4_positionBlock->m0_position);
    battleGenericEnemy_springRotation(&pThis->mC8_hitMotion, &pThis->m158_group->m4_positionBlock->mC_rotation, 0xFF, 0xFFF);
    battleGenericEnemy_followRotation(&pThis->m30_motion, &pThis->mC8_hitMotion.mC_rotation);
    if ((pThis->m14_flags & 0x1000) == 0)
    {
        pThis->m160_bobAngle += 0xDA740;
        pThis->m30_motion.m0_position.m4_Y += MTH_Mul(0x2800, getSin((u32)pThis->m160_bobAngle >> 16));
    }
    stepAnimation(&pThis->m2C_models[0]);
    stepAnimation(&pThis->m2C_models[1]);
}

// 0605633c
static void BTL_A7_2_flagship_updateHatch0(sBTL_A7_2_Flagship* pThis)
{
    switch (pThis->m1D4_hatch0State)
    {
    case 0:
        if (pThis->m14_flags & 0x20)
        {
            playSystemSoundEffect(0x6B);
            pThis->m1D4_hatch0State++;
        }
        break;
    case 1:
    {
        s16 frame = (s16)stepAnimation(pThis->m1D8_hatch0Model);
        if ((pThis->m1D8_hatch0Model->m30_pCurrentAnimation ? (s16)pThis->m1D8_hatch0Model->m30_pCurrentAnimation->m4_numFrames : 0) - 1 <= frame)
        {
            initAnimation(pThis->m1D8_hatch0Model, pThis->m0_fileBundle->getAnimation(pThis->m1DE_hatch0CloseAnimation));
            stepAnimation(pThis->m1D8_hatch0Model);
            pThis->m14_flags |= 0x200;
            pThis->m1D4_hatch0State++;
        }
        break;
    }
    case 2:
        if ((pThis->m14_flags & 8) == 0)
        {
            if (pThis->m14_flags & 0x40)
            {
                playSystemSoundEffect(0x6B);
                pThis->m1D4_hatch0State = 4;
            }
        }
        else
        {
            pThis->m14_flags &= ~8;
            pThis->m1D4_hatch0State = 3;
        }
        break;
    case 3:
        if (pThis->m1D6_hatch0Timer-- < 0)
        {
            pThis->m1D6_hatch0Timer = BTL_A7_2_hatchShotDelays[pThis->m1D5_hatch0ShotCount & 1];
            if (pThis->m1D5_hatch0ShotCount++ < 6)
            {
                sVec3_FP* pSource = &pThis->m2C_models[3].m54_targetables[pThis->m1D5_hatch0ShotCount & 1].m10_position;
                BTL_A7_2_createSmoke(pThis, pSource, 0x4000000);
                pThis->m174_hatchProjectile.m18_damage = (s16)performModulo2(5, randomNumber()) + 0x1E;
                battleProjectile_create(pSource, &gBattleManager->m10_battleOverlay->m18_dragon->mFC_hotpoints[0], &pThis->m174_hatchProjectile);
                playSystemSoundEffect(0x69);
            }
            else
            {
                pThis->m1D6_hatch0Timer = 0;
                pThis->m1D5_hatch0ShotCount = 0;
                pThis->m1D4_hatch0State = 2;
            }
        }
        break;
    case 4:
    {
        s16 frame = (s16)stepAnimation(pThis->m1D8_hatch0Model);
        if ((pThis->m1D8_hatch0Model->m30_pCurrentAnimation ? (s16)pThis->m1D8_hatch0Model->m30_pCurrentAnimation->m4_numFrames : 0) - 1 <= frame)
        {
            initAnimation(pThis->m1D8_hatch0Model, pThis->m0_fileBundle->getAnimation(pThis->m1DC_hatch0OpenAnimation));
            stepAnimation(pThis->m1D8_hatch0Model);
            pThis->m14_flags &= ~0x200;
            pThis->m1D4_hatch0State = 0;
        }
        break;
    }
    default:
        break;
    }
}

// 06056520
static void BTL_A7_2_flagship_updateHatch1(sBTL_A7_2_Flagship* pThis)
{
    switch (pThis->m1E0_hatch1State)
    {
    case 0:
        if (pThis->m14_flags & 0x20)
        {
            pThis->m14_flags &= ~0x20;
            playSystemSoundEffect(0x6B);
            pThis->m1E0_hatch1State++;
        }
        break;
    case 1:
    {
        s16 frame = (s16)stepAnimation(pThis->m1E4_hatch1Model);
        if ((pThis->m1E4_hatch1Model->m30_pCurrentAnimation ? (s16)pThis->m1E4_hatch1Model->m30_pCurrentAnimation->m4_numFrames : 0) - 1 <= frame)
        {
            initAnimation(pThis->m1E4_hatch1Model, pThis->m0_fileBundle->getAnimation(pThis->m1EA_hatch1CloseAnimation));
            stepAnimation(pThis->m1E4_hatch1Model);
            pThis->m14_flags |= 0x400;
            pThis->m1E0_hatch1State++;
        }
        break;
    }
    case 2:
        if ((pThis->m14_flags & 0x10) == 0)
        {
            if (pThis->m14_flags & 0x40)
            {
                pThis->m14_flags &= ~0x40;
                playSystemSoundEffect(0x6B);
                pThis->m1E0_hatch1State = 4;
            }
        }
        else
        {
            pThis->m14_flags &= ~0x10;
            pThis->m1E0_hatch1State = 3;
        }
        break;
    case 3:
        if (pThis->m1E2_hatch1Timer-- < 0)
        {
            pThis->m1E2_hatch1Timer = BTL_A7_2_hatchShotDelays[pThis->m1E1_hatch1ShotCount & 1];
            if (pThis->m1E1_hatch1ShotCount++ < 6)
            {
                sVec3_FP* pSource = &pThis->m2C_models[2].m54_targetables[pThis->m1E1_hatch1ShotCount & 1].m10_position;
                BTL_A7_2_createSmoke(pThis, pSource, -0x4000000);
                pThis->m174_hatchProjectile.m18_damage = (s16)performModulo2(5, randomNumber()) + 0x1E;
                battleProjectile_create(pSource, &gBattleManager->m10_battleOverlay->m18_dragon->mFC_hotpoints[0], &pThis->m174_hatchProjectile);
                playSystemSoundEffect(0x69);
            }
            else
            {
                pThis->m1E2_hatch1Timer = 0;
                pThis->m1E1_hatch1ShotCount = 0;
                pThis->m1E0_hatch1State = 2;
            }
        }
        break;
    case 4:
    {
        s16 frame = (s16)stepAnimation(pThis->m1E4_hatch1Model);
        if ((pThis->m1E4_hatch1Model->m30_pCurrentAnimation ? (s16)pThis->m1E4_hatch1Model->m30_pCurrentAnimation->m4_numFrames : 0) - 1 <= frame)
        {
            initAnimation(pThis->m1E4_hatch1Model, pThis->m0_fileBundle->getAnimation(pThis->m1E8_hatch1OpenAnimation));
            stepAnimation(pThis->m1E4_hatch1Model);
            pThis->m14_flags &= ~0x400;
            pThis->m1E0_hatch1State = 0;
        }
        break;
    }
    default:
        break;
    }
}

// 060566ce
static void BTL_A7_2_flagship_updateCenter(sBTL_A7_2_Flagship* pThis)
{
    switch (pThis->m1EC_centerState)
    {
    case 0:
        if (pThis->m14_flags & 0x100)
        {
            pThis->m14_flags &= ~0x100;
            playSystemSoundEffect(0x6B);
            pThis->m1EC_centerState++;
        }
        break;
    case 1:
    {
        s16 frame = (s16)stepAnimation(pThis->m1F0_centerModel);
        if ((pThis->m1F0_centerModel->m30_pCurrentAnimation ? (s16)pThis->m1F0_centerModel->m30_pCurrentAnimation->m4_numFrames : 0) - 1 <= frame)
        {
            initAnimation(pThis->m1F0_centerModel, pThis->m0_fileBundle->getAnimation(pThis->m1F6_centerCloseAnimation));
            stepAnimation(pThis->m1F0_centerModel);
            pThis->m14_flags |= 0x800;
            pThis->m1EC_centerState++;
        }
        break;
    }
    case 2:
        if (pThis->m14_flags & 0x80)
        {
            pThis->m14_flags &= ~0x80;
            pThis->m1EC_centerState++;
        }
        break;
    case 3:
        if (pThis->m1EE_centerTimer++ > 0x1E)
        {
            pThis->m1EE_centerTimer = 0;
            pThis->m2C_models[5].m8 &= ~1;
            sVec3_FP source;
            battleGenericEnemy_getHotpoint(&pThis->m2C_models[1], 1, 0, &source);
            pThis->m1A4_centerProjectile.m18_damage = (s16)performModulo2(0x1E, randomNumber()) + 0x109;
            playSystemSoundEffect(0x69);
            if (gBattleManager->m10_battleOverlay->m4_battleEngine->m22C_dragonCurrentQuadrant == 0)
            {
                battleProjectile_create(&source, &gBattleManager->m10_battleOverlay->m18_dragon->mFC_hotpoints[0], &pThis->m1A4_centerProjectile);
            }
            else
            {
                pThis->m164_projectileTarget = pThis->m30_motion.m0_position;
                pThis->m164_projectileTarget.m4_Y -= 0x2D000;
                pThis->m164_projectileTarget.m8_Z += 0x50000;
                battleProjectile_create(&source, &pThis->m164_projectileTarget, &pThis->m1A4_centerProjectile);
            }
            pThis->m1EC_centerState++;
        }
        break;
    case 4:
        if (pThis->m1EE_centerTimer++ > 0xF)
        {
            pThis->m1EE_centerTimer = 0;
            playSystemSoundEffect(0x6B);
            pThis->m1EC_centerState++;
        }
        break;
    case 5:
    {
        s16 frame = (s16)stepAnimation(pThis->m1F0_centerModel);
        if ((pThis->m1F0_centerModel->m30_pCurrentAnimation ? (s16)pThis->m1F0_centerModel->m30_pCurrentAnimation->m4_numFrames : 0) - 1 <= frame)
        {
            initAnimation(pThis->m1F0_centerModel, pThis->m0_fileBundle->getAnimation(pThis->m1F4_centerOpenAnimation));
            stepAnimation(pThis->m1F0_centerModel);
            pThis->m2C_models[5].m8 |= 1;
            pThis->m14_flags &= ~0x800;
            pThis->m1EC_centerState = 0;
        }
        break;
    }
    default:
        break;
    }
}

// 06056928
static void BTL_A7_2_flagship_checkBeamAttack(sBTL_A7_2_Flagship* pThis)
{
    if (pThis->m14_flags & 4)
    {
        pThis->m14_flags &= ~4;
        pThis->m28_state = 1;
    }
}

// 06056940
static void BTL_A7_2_flagship_fireBeams(sBTL_A7_2_Flagship* pThis)
{
    static const s32 sources[4][3] = { { 6, 28, 29 }, { 8, 17, 20 }, { 5, 26, 27 }, { 7, 18, 19 } };
    if (pThis->m20_counter++ > 0x18)
    {
        pThis->m20_counter = 0;
        s8 quadrant = gBattleManager->m10_battleOverlay->m4_battleEngine->m22C_dragonCurrentQuadrant;
        if ((quadrant >= 0) && (quadrant <= 3))
        {
            for (int i = 0; i < 3; i++)
            {
                createEnemyBeamVolley(pThis, pThis->m2C_models[1].m54_targetables[sources[quadrant][i]].m8, (s16)((randomNumber() & 1) + 4), 6, 0x69);
            }
        }
        pThis->m28_state = 0;
    }
}

// 06056b60
static void BTL_A7_2_flagship_enableTargetables(sBTL_A7_2_Flagship* pThis)
{
    if (pThis->m14_flags & 0x8000)
    {
        pThis->m14_flags &= ~0x8000;
        for (int i = 0; i < 8; i++)
        {
            pThis->m2C_models[0].m54_targetables[BTL_A7_2_flagshipHullTargetables[i]].m50_flags &= ~1;
        }
        for (int i = 0; i < 8; i++)
        {
            pThis->m2C_models[1].m54_targetables[BTL_A7_2_flagshipDeckTargetables[i]].m50_flags &= ~1;
        }
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m2_needToSortEnemiesByDistanceFromDragon = 1;
        pThis->mB4_minHealth = 0;
    }
}

// 06056d0c
static void BTL_A7_2_flagship_updateDust(sBTL_A7_2_Flagship* pThis)
{
    if (pThis->m14_flags & 0x1000)
    {
        sVec3_FP position0;
        battleGenericEnemy_getHotpoint(&pThis->m2C_models[1], 0, 0x17, &position0);
        if (position0.m4_Y < 1)
        {
            position0.m4_Y = 0;
            position0.m0_X += (s32)(randomNumber() & 0x1FFF) + 0x3000;
            position0.m8_Z += (s32)(randomNumber() & 0x1FFF) - 0x1000;
            BTL_A7_2_createDust(pThis, &position0);
            sVec3_FP position1;
            battleGenericEnemy_getHotpoint(&pThis->m2C_models[1], 0, 0x18, &position1);
            position1.m4_Y = 0;
            position1.m0_X -= (s32)(randomNumber() & 0x1FFF) - 0x5000;
            position1.m8_Z += (s32)(randomNumber() & 0x1FFF) - 0x1000;
            BTL_A7_2_createDust(pThis, &position1);
        }
    }
}

// 06056dc8
static void BTL_A7_2_flagship_updateDeckTargetables(sBTL_A7_2_Flagship* pThis)
{
    if (pThis->m14_flags & 0x2000)
    {
        pThis->m14_flags &= ~0x2000;
        pThis->m144_quadrantLightColors[0] = 7;
        pThis->m144_quadrantLightColors[1] = 10;
        pThis->m144_quadrantLightColors[2] = 7;
        pThis->m144_quadrantLightColors[3] = 10;
        for (int i = 0; i < 5; i++)
        {
            pThis->m2C_models[1].m54_targetables[BTL_A7_2_flagshipDeckTargetables[i]].m50_flags &= ~1;
        }
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m2_needToSortEnemiesByDistanceFromDragon = 1;
    }
    if (pThis->m14_flags & 0x4000)
    {
        pThis->m14_flags &= ~0x4000;
        pThis->m144_quadrantLightColors[0] = 7;
        pThis->m144_quadrantLightColors[1] = 10;
        pThis->m144_quadrantLightColors[2] = 7;
        pThis->m144_quadrantLightColors[3] = 10;
        for (int i = 0; i < 5; i++)
        {
            pThis->m2C_models[1].m54_targetables[BTL_A7_2_flagshipDeckTargetables[i]].m50_flags |= 1;
        }
        gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m2_needToSortEnemiesByDistanceFromDragon = 1;
    }
}

// 06055e38
static void BTL_A7_2_flagship_update(sBTL_A7_2_Flagship* pThis)
{
    BTL_A7_2_flagship_updateDamageAndPosition(pThis);
    BTL_A7_2_flagship_checkBeamAttack(pThis);
    BTL_A7_2_flagship_updateHatch0(pThis);
    BTL_A7_2_flagship_updateHatch1(pThis);
    BTL_A7_2_flagship_updateCenter(pThis);
    BTL_A7_2_flagship_enableTargetables(pThis);
    BTL_A7_2_flagship_updateDust(pThis);
    BTL_A7_2_flagship_updateDeckTargetables(pThis);
    switch (pThis->m28_state)
    {
    case 0:
        break;
    case 1:
        BTL_A7_2_flagship_fireBeams(pThis);
        break;
    case 2:
    {
        sVec3_FP position;
        battleGenericEnemy_getHotpoint(&pThis->m2C_models[1], 0, performModulo2(0x1E, randomNumber()), &position);
        BTL_A7_2_createSparks(&position);
        pThis->m30_motion.m0_position.m4_Y -= 0x5000;
        if (pThis->m14_flags & 2)
        {
            pThis->getTask()->markFinished();
        }
        break;
    }
    default:
        break;
    }
    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A])
    {
        battleGenericEnemy_drawDebug(pThis, g_BTL_A7_2->getSaturnPtr(0x060a4dcc), pThis->m1C_entityIndex + 7);
    }
}

// 06055f00
static void BTL_A7_2_flagship_draw(sBTL_A7_2_Flagship* pThis)
{
    if (pThis->m14_flags & 0x800000)
    {
        setupConditionalLightColor(pThis->m144_quadrantLightColors[gBattleManager->m10_battleOverlay->m4_battleEngine->m22C_dragonCurrentQuadrant]);
    }
    for (int i = 0; i < 6; i++)
    {
        sVec3_FP hotpoint;
        pushCurrentMatrix();
        switch (i)
        {
        case 0:
            translateCurrentMatrix(&pThis->m30_motion.m0_position);
            break;
        case 1:
            translateCurrentMatrix(battleGenericEnemy_getHotpoint(&pThis->m2C_models[0], 7, 0, &hotpoint));
            break;
        case 2:
            translateCurrentMatrix(battleGenericEnemy_getHotpoint(&pThis->m2C_models[1], 0, 1, &hotpoint));
            break;
        case 3:
            translateCurrentMatrix(battleGenericEnemy_getHotpoint(&pThis->m2C_models[1], 0, 0x19, &hotpoint));
            break;
        case 4:
            translateCurrentMatrix(battleGenericEnemy_getHotpoint(&pThis->m2C_models[1], 0, 0, &hotpoint));
            break;
        case 5:
            translateCurrentMatrix(battleGenericEnemy_getHotpoint(&pThis->m2C_models[1], 1, 0, &hotpoint));
            rotateCurrentMatrixShiftedY(0x8000000);
            break;
        }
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
    pThis->m254_shadowPosition.m0_X = pThis->m30_motion.m0_position.m0_X;
    pThis->m254_shadowPosition.m4_Y = 0;
    pThis->m254_shadowPosition.m8_Z = pThis->m30_motion.m0_position.m8_Z;
    pushCurrentMatrix();
    translateCurrentMatrix(&pThis->m254_shadowPosition);
    rotateCurrentMatrixShiftedY(0x8000000);
    pThis->m204_shadowModel.m18_drawFunction(&pThis->m204_shadowModel);
    popMatrix();
}

// 0605608a
static void BTL_A7_2_flagship_delete(sBTL_A7_2_Flagship* pThis)
{
    battleGenericEnemy_cleanup(pThis, nullptr);
    playBattleSoundEffect(0x65);
}

// 0605609a
static void BTL_A7_2_flagship_onImpact1(sBattleGenericEnemy* pThis, sBattleTargetable* pTargetable)
{
    playSystemSoundEffect(0x66);
    for (int i = 1; i != 0; i--)
    {
        BTL_A7_2_createSparks(pTargetable->mC);
    }
}

// 060560c2
static void BTL_A7_2_flagship_onImpact2(sBattleGenericEnemy* pThis, sBattleTargetable* pTargetable)
{
    playSystemSoundEffect(0x67);
    for (int i = 2; i != 0; i--)
    {
        BTL_A7_2_createSparks(pTargetable->mC);
    }
}

// 060560ea
static void BTL_A7_2_flagship_onImpact3(sBattleGenericEnemy* pThis, sBattleTargetable* pTargetable)
{
    playSystemSoundEffect(0x67);
    for (int i = 2; i != 0; i--)
    {
        BTL_A7_2_createSparks(pTargetable->mC);
    }
}

// 060558f0
p_workArea BTL_A7_2_createFlagship(sBTL_A7_2_FormationTask* pFormation, sEntityGroup* pGroup, s32 entityIndex)
{
    static const sBTL_A7_2_Flagship::TypedTaskDefinition definition = { nullptr, &BTL_A7_2_flagship_update, &BTL_A7_2_flagship_draw, &BTL_A7_2_flagship_delete }; // 060a4e0c
    static const std::vector<sVdp1Quad> hatchSprite = initVdp1Quad(g_BTL_A7_2->getSaturnPtr(0x060a4cec));
    static const std::vector<sVdp1Quad> trailEffect = initVdp1Quad(g_BTL_A7_2->getSaturnPtr(0x060aba64));
    static const std::vector<sVdp1Quad> hitEffect = initVdp1Quad(g_BTL_A7_2->getSaturnPtr(0x060aaecc));

    sBTL_A7_2_Flagship* pThis = createSubTaskWithCopy<sBTL_A7_2_Flagship>(pFormation, &definition);
    if (pThis == nullptr)
        return nullptr;

    pThis->m8_formation = pFormation;
    pThis->m0_fileBundle = dramAllocatorEnd[6].mC_fileBundle->m0_fileBundle;
    pThis->m1C_entityIndex = entityIndex;
    pThis->m158_group = pGroup;
    if (createBattleEnemyModels(pThis, pThis->m0_fileBundle, pThis->m29_modelCount, pThis->m2C_models, g_BTL_A7_2->getSaturnPtr(0x060a4dd8), 6) == 0)
        return nullptr;

    s_fileBundle* pBundle = pThis->m0_fileBundle;
    initAnimation(&pThis->m2C_models[0], pBundle->getAnimation(0x19C));
    stepAnimation(&pThis->m2C_models[0]);
    initAnimation(&pThis->m2C_models[1], pBundle->getAnimation(0x1A0));
    stepAnimation(&pThis->m2C_models[1]);
    initAnimation(&pThis->m2C_models[5], pBundle->getAnimation(0x190));
    stepAnimation(&pThis->m2C_models[5]);
    pThis->m1D8_hatch0Model = &pThis->m2C_models[3];
    pThis->m1DC_hatch0OpenAnimation = 0x180;
    pThis->m1DE_hatch0CloseAnimation = 0x184;
    pThis->m1E4_hatch1Model = &pThis->m2C_models[2];
    pThis->m1E8_hatch1OpenAnimation = 0x178;
    pThis->m1EA_hatch1CloseAnimation = 0x17C;
    pThis->m1F0_centerModel = &pThis->m2C_models[4];
    pThis->m1F4_centerOpenAnimation = 0x188;
    pThis->m1F6_centerCloseAnimation = 0x18C;
    initAnimation(pThis->m1D8_hatch0Model, pBundle->getAnimation(pThis->m1DC_hatch0OpenAnimation));
    stepAnimation(pThis->m1D8_hatch0Model);
    initAnimation(pThis->m1E4_hatch1Model, pBundle->getAnimation(pThis->m1E8_hatch1OpenAnimation));
    stepAnimation(pThis->m1E4_hatch1Model);
    initAnimation(pThis->m1F0_centerModel, pBundle->getAnimation(pThis->m1F4_centerOpenAnimation));
    stepAnimation(pThis->m1F0_centerModel);

    initBattleEnemyTargetables(pThis);
    pThis->m144_quadrantLightColors[0] = 7;
    pThis->m144_quadrantLightColors[1] = 10;
    pThis->m144_quadrantLightColors[2] = 7;
    pThis->m144_quadrantLightColors[3] = 10;
    for (int i = 0; i < 8; i++)
    {
        pThis->m2C_models[0].m54_targetables[BTL_A7_2_flagshipHullTargetables[i]].m50_flags |= 1;
    }
    for (int i = 0; i < 8; i++)
    {
        pThis->m2C_models[1].m54_targetables[BTL_A7_2_flagshipDeckTargetables[i]].m50_flags |= 1;
    }
    gBattleManager->m10_battleOverlay->m4_battleEngine->m188_flags.m2_needToSortEnemiesByDistanceFromDragon = 1;

    pThis->mAC_lifeMeter = createEnemyLifeMeterTask(&pThis->m30_motion.m0_position, 0, &pThis->mB2_health, pThis->m158_group->mC_formationNameIndex);
    pThis->mB4_minHealth = pThis->mAC_lifeMeter->m28;
    pThis->m15C_positionData = pThis->m158_group->m8_dataTable + pThis->m1C_entityIndex * 0xC;
    pThis->m30_motion.m60_positionOffset = readSaturnVec3(pThis->m15C_positionData);
    pThis->m30_motion.m30_targetPosition = pThis->m30_motion.m60_positionOffset;
    pThis->mA8_interpRate = 0xA3D;
    pThis->m30_motion.mC_rotation.m0_X = 0;
    pThis->m30_motion.mC_rotation.m4_Y = 0x8000000;
    pThis->m30_motion.mC_rotation.m8_Z = 0;
    pThis->m30_motion.m6C_rotationOffset = pThis->m30_motion.mC_rotation;
    pThis->m30_motion.m54_targetRotation = pThis->m30_motion.mC_rotation;
    if ((randomNumber() & 0x8000000) == 0)
    {
        pThis->m160_bobAngle = randomNumber() & 0xFFFFFFF;
    }
    else
    {
        pThis->m160_bobAngle = randomNumber() | 0xF0000000;
    }
    pThis->m170 = 0;
    pThis->m140_hitReactionState = 0;

    sBattleProjectileParams& hatch = pThis->m174_hatchProjectile;
    hatch.m0_fileBundleIndex = 6;
    hatch.m2_modelOffset = 0;
    hatch.m4_poseOffset = 0;
    hatch.m6_animationOffset = 0;
    hatch.m8_sprite = &hatchSprite;
    hatch.mC_travelTime = 0x17;
    hatch.mE_lifetime = 0x1E;
    hatch.m10_speed = 0;
    hatch.m14_accelerationY = -0x2C0;
    hatch.m18_damage = 0;
    hatch.m1A_damageType = 0;
    hatch.m2B_trailEffectBundleIndex = 0;
    hatch.m20_trailEffect = &trailEffect;
    hatch.m2C_hitEffectBundleIndex = 0;
    hatch.m24_hitEffect = &hitEffect;
    hatch.m28_trailFrequencyMask = 2;
    hatch.m2D_hitSound = 0x66;

    sBattleProjectileParams& center = pThis->m1A4_centerProjectile;
    center.m0_fileBundleIndex = 6;
    center.m2_modelOffset = 0x18;
    center.m4_poseOffset = 0x164;
    center.m6_animationOffset = 400;
    center.mC_travelTime = 0x3C;
    center.mE_lifetime = 0x4E;
    center.m10_speed = 0;
    center.m14_accelerationY = -0x2C;
    center.m18_damage = 0x118;
    center.m1A_damageType = 0;
    center.m2B_trailEffectBundleIndex = 0;
    center.m20_trailEffect = &trailEffect;
    center.m2C_hitEffectBundleIndex = 0;
    center.m24_hitEffect = &hitEffect;
    center.m28_trailFrequencyMask = 2;
    center.m2D_hitSound = 0x67;

    playPCM(pThis, 0x65);
    pThis->mB8_hitCallbacks[1] = &BTL_A7_2_flagship_onImpact1;
    pThis->mB8_hitCallbacks[2] = &BTL_A7_2_flagship_onImpact2;
    pThis->mB8_hitCallbacks[3] = &BTL_A7_2_flagship_onImpact3;
    sStaticPoseData* pShadowPose = pBundle->getStaticPose(0x174, pBundle->getModelHierarchy(0x28)->countNumberOfBones());
    if (init3DModelRawData(pThis, &pThis->m204_shadowModel, 0, pBundle, 0x28, nullptr, pShadowPose, nullptr, nullptr) == 0)
    {
        pThis->getTask()->markFinished();
    }
    stepAnimation(&pThis->m204_shadowModel);
    return pThis;
}

//
// Punisher homing mines
//

struct sBTL_A7_2_HomingMine : public s_workAreaTemplateWithArgAndBase<sBTL_A7_2_HomingMine, sBattleGenericEnemy>
{
    p_workArea m8_punisher;
    s16 m24_flightTimer;
    sEntityGroup* m158_group;
    s16 m15C_damage;
    sVec3_FP m160_anchor;
    s16 m16C_launchTimer;
    s16 m16E_launchStep;
    s32 m170;
    fixedPoint m174;
    sBattleTargetable* m178_target;
    sVec2_FP m17C_aimAngles;
    npcFileDeleter* m184_bundle;
    // size 0x188
};

// 06058670
static void BTL_A7_2_homingMine_onHit(sBattleGenericEnemy* pThis)
{
    playSystemSoundEffect(0x66);
    pThis->mC8_hitMotion.m48_rotationAcceleration.m0_X += (s32)(randomNumber() & 0x1FFFFF) - 0x100000;
    pThis->mC8_hitMotion.m48_rotationAcceleration.m4_Y += (s32)(randomNumber() & 0x1FFFFF) - 0x100000;
    pThis->mC8_hitMotion.m48_rotationAcceleration.m8_Z += (s32)(randomNumber() & 0x1FFFFF) - 0x100000;
    pThis->m140_hitReactionState = 1;
}

// 060586ce
static void BTL_A7_2_homingMine_updateAttached(sBTL_A7_2_HomingMine* pThis)
{
    p_workArea pPunisher = pThis->m8_punisher;
    if (pThis->m14_flags & 8)
    {
        pThis->m14_flags &= ~8;
        pThis->m14_flags &= ~0x400;
        battleGenericEnemy_cleanup(pThis, nullptr);
        pThis->m28_state = 4;
        return;
    }
    if (battleGenericEnemy_updateDamage(pThis) == 1)
    {
        if (pThis->mB2_health < 1)
        {
            battleGenericEnemy_cleanup(pThis, nullptr);
            pThis->m14_flags &= ~0x400;
            pThis->m28_state = 4;
        }
        else
        {
            battleGenericEnemy_startHitReaction(pThis, &BTL_A7_2_homingMine_onHit);
        }
    }
    if ((pPunisher != nullptr) && !pPunisher->getTask()->isFinished() && (pThis->m14_flags & 0x400))
    {
        battleGenericEnemy_getHotpoint(&static_cast<sBattleGenericEnemy*>(pThis->m8_punisher)->m2C_models[0], pThis->m1C_entityIndex + 4, 0, &pThis->m160_anchor);
    }
    battleGenericEnemy_endHitReaction(pThis);
}

// 060587a8
static void BTL_A7_2_homingMine_followAnchor(sBTL_A7_2_HomingMine* pThis)
{
    formationUpdatePosition(reinterpret_cast<sFormationPositionBlock*>(&pThis->m30_motion), &pThis->m160_anchor);
    battleGenericEnemy_followRotation(&pThis->m30_motion, &pThis->mC8_hitMotion.mC_rotation);
    battleGenericEnemy_springRotation(&pThis->mC8_hitMotion, &pThis->m158_group->m4_positionBlock->mC_rotation, 0xFF, 0xFFF);
}

// 060587de
static void BTL_A7_2_homingMine_aimAtDragon(sBTL_A7_2_HomingMine* pThis)
{
    s_battleDragon* pDragon = gBattleManager->m10_battleOverlay->m18_dragon;
    sVec3_FP delta = pDragon->mFC_hotpoints[0] - pThis->m30_motion.m0_position;
    computeLookAt(delta, pThis->m17C_aimAngles);
    pThis->m30_motion.m18_velocity.m0_X = MTH_Mul(-0x4A12, getSin((u32)pThis->m17C_aimAngles[1].m_value >> 16));
    pThis->m30_motion.m18_velocity.m8_Z = MTH_Mul(-0x4A12, getCos((u32)pThis->m17C_aimAngles[1].m_value >> 16));
    pThis->m30_motion.m18_velocity.m4_Y = MTH_Mul(0x4A12, getSin((u32)pThis->m17C_aimAngles[0].m_value >> 16));
    pThis->m24_flightTimer = 0;
}

// 060588d8
static void BTL_A7_2_homingMine_fly(sBTL_A7_2_HomingMine* pThis)
{
    sVec3_FP& velocity = pThis->m30_motion.m18_velocity;
    velocity.m0_X = MTH_Mul(-0x4A12, getSin((u32)pThis->m17C_aimAngles[1].m_value >> 16));
    velocity.m8_Z = MTH_Mul(-0x4A12, getCos((u32)pThis->m17C_aimAngles[1].m_value >> 16));
    velocity.m4_Y = MTH_Mul(0x4A12, getSin((u32)pThis->m17C_aimAngles[0].m_value >> 16));
    velocity.m0_X += (s32)(randomNumber() & 0xFF) - 0x80;
    velocity.m8_Z += (s32)(randomNumber() & 0xFF) - 0x80;
    velocity.m4_Y += (s32)(randomNumber() & 0xFF) - 0x80;
    pThis->m30_motion.m60_positionOffset += velocity;
    pThis->m30_motion.m0_position = pThis->m160_anchor + pThis->m30_motion.m60_positionOffset;

    sVec3_FP mineView;
    transformAndAddVecByCurrentMatrix(&pThis->m30_motion.m0_position, &mineView);
    sVec3_FP targetView;
    transformAndAddVecByCurrentMatrix(pThis->m178_target->m8, &targetView);
    sVec3_FP hitPosition;
    if (sGunShotTask_UpdateSub0(&mineView, 0x4000, &targetView, 0x4000, &hitPosition) < 1)
    {
        if (pThis->m24_flightTimer++ > 0x96)
        {
            pThis->m14_flags &= ~0x400;
            battleGenericEnemy_cleanup(pThis, nullptr);
            pThis->m28_state = 4;
        }
    }
    else
    {
        s32 damage = computeResistanceDamage(pThis->m178_target, pThis->m15C_damage, 0);
        applyDamageToDragon(*pThis->m178_target, damage, hitPosition, 1, velocity, 0x800);
        pThis->m14_flags &= ~0x400;
        battleGenericEnemy_cleanup(pThis, nullptr);
        pThis->m28_state = 4;
    }
}

// 060584b6
static void BTL_A7_2_homingMine_update(sBTL_A7_2_HomingMine* pThis)
{
    if (pThis->m14_flags & 0x400)
    {
        BTL_A7_2_homingMine_updateAttached(pThis);
    }
    switch (pThis->m28_state)
    {
    case 0:
        BTL_A7_2_homingMine_followAnchor(pThis);
        if (pThis->m14_flags & 0x10)
        {
            pThis->m28_state = 1;
        }
        break;
    case 1:
        BTL_A7_2_homingMine_followAnchor(pThis);
        pThis->m16C_launchTimer -= pThis->m16E_launchStep;
        if (pThis->m16C_launchTimer < 0)
        {
            pThis->m16C_launchTimer = 0xE;
            pThis->m16E_launchStep++;
            if (pThis->m16E_launchStep > 0xD)
            {
                pThis->m28_state = 2;
            }
            stepAnimation(&pThis->m2C_models[0]);
        }
        break;
    case 2:
        BTL_A7_2_homingMine_followAnchor(pThis);
        stepAnimation(&pThis->m2C_models[0]);
        if (pThis->m14_flags & 0x20)
        {
            BTL_A7_2_homingMine_aimAtDragon(pThis);
            pThis->m28_state = 3;
        }
        break;
    case 3:
        battleGenericEnemy_faceFromDragon(&pThis->m30_motion.m0_position, &pThis->m30_motion.m54_targetRotation);
        BTL_A7_2_homingMine_fly(pThis);
        createExplosionAtPosition(&pThis->m30_motion.m0_position, &gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta, 0x10000, 2);
        stepAnimation(&pThis->m2C_models[0]);
        break;
    case 4:
        createBoneDebris(pThis, pThis->m184_bundle, &pThis->m2C_models[0], &pThis->m30_motion.m0_position, &pThis->m30_motion.mC_rotation,
            nullptr, nullptr, -0x2C, 0x1FFFFF, 0, 0, 0, 0x10000, 0);
        pThis->mAC_lifeMeter->m31 |= 1;
        pThis->mAC_lifeMeter->m31 |= 8;
        playSystemSoundEffect(0x66);
        pThis->getTask()->markFinished();
        break;
    default:
        break;
    }
    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A])
    {
        battleGenericEnemy_drawDebug(pThis, g_BTL_A7_2->getSaturnPtr(0x060a5900), pThis->m1C_entityIndex + 0xB);
    }
}

// 06058338
static p_workArea BTL_A7_2_createHomingMine(s_workAreaCopy* pPunisher, s32 index, npcFileDeleter* pBundle, sEntityGroup* pGroup, sBattleEnemyModelEntry modelEntry, s16 animationOffset, s16 health, s16 damage, s32 rotationY)
{
    static const sBTL_A7_2_HomingMine::TypedTaskDefinition definition = { nullptr, &BTL_A7_2_homingMine_update, (void(*)(sBTL_A7_2_HomingMine*))&battleGenericEnemy_draw, (void(*)(sBTL_A7_2_HomingMine*))&battleGenericEnemy_delete }; // 060a5914
    sBTL_A7_2_HomingMine* pThis = createSiblingTaskWithCopy<sBTL_A7_2_HomingMine>(pPunisher, &definition);
    if (pThis == nullptr)
        return nullptr;

    pThis->m184_bundle = pBundle;
    pThis->m0_fileBundle = pThis->m184_bundle->m0_fileBundle;
    pThis->m8_punisher = pPunisher;
    pThis->m1C_entityIndex = index;
    pThis->m158_group = pGroup;
    pThis->m15C_damage = damage;
    pThis->mB2_health = health;
    pThis->mAC_lifeMeter = createEnemyLifeMeterTask(&pThis->m30_motion.m0_position, 0, &pThis->mB2_health, 0x22);
    if (createBattleEnemyModels(pThis, pThis->m0_fileBundle, pThis->m29_modelCount, pThis->m2C_models, &modelEntry, 1) == 0)
        return nullptr;

    if (animationOffset >= 0)
    {
        initAnimation(&pThis->m2C_models[0], pThis->m0_fileBundle->getAnimation(animationOffset));
    }
    u32 frameRandom = randomNumber();
    setAnimationFrame(&pThis->m2C_models[0], performModulo2(((&pThis->m2C_models[0])->m30_pCurrentAnimation ? (s16)(&pThis->m2C_models[0])->m30_pCurrentAnimation->m4_numFrames : 0) - 1, frameRandom));
    stepAnimation(&pThis->m2C_models[0]);
    initBattleEnemyTargetables(pThis);
    pThis->mA8_interpRate = 0xCCC;
    pThis->m140_hitReactionState = 0;
    pThis->m16C_launchTimer = 0xE;
    pThis->m16E_launchStep = 1;
    pThis->m30_motion.mC_rotation.m0_X = 0;
    pThis->m30_motion.mC_rotation.m4_Y = rotationY;
    pThis->m30_motion.mC_rotation.m8_Z = 0;
    pThis->m30_motion.m6C_rotationOffset = pThis->m30_motion.mC_rotation;
    pThis->m30_motion.m54_targetRotation = pThis->m30_motion.mC_rotation;
    pThis->m170 = 0;
    pThis->m174 = FP_Div(0x10000, fixedPoint(0x1E0000));
    pThis->m178_target = &gBattleManager->m10_battleOverlay->m18_dragon->m8C;
    pThis->m14_flags |= 0x400;
    return pThis;
}

//
// Punishers (Craymen's Elite Guard)
//

struct sBTL_A7_2_Punisher : public s_workAreaTemplateWithArgAndBase<sBTL_A7_2_Punisher, sBattleGenericEnemy>
{
    p_workArea m8_formation;
    s16 m26_deathTimer;
    sEntityGroup* m158_group;
    sSaturnPtr m15C_positionData;
    s32 m160_bobAngle;
    sEntityGroup m164_homingMineGroup;
    // size 0x178
};

static const s32 BTL_A7_2_homingMineRotations[6] = { -0x4000000, -0x4000000, 0, 0, 0x4000000, 0x4000000 }; // 060a537c

// The byte after the formation's Punisher group (group + 0x11) is the formation's launching mask
static s8& BTL_A7_2_punisher_launchMask(sBTL_A7_2_Punisher* pThis)
{
    return static_cast<sBTL_A7_2_FormationTask*>(pThis->m8_formation)->m105_secondaryFlag;
}

// 0605791c
static s32 BTL_A7_2_punisher_testMineFlag(sBTL_A7_2_Punisher* pThis, u8 bit, s8 mineIndex)
{
    p_workArea pMine = pThis->m164_homingMineGroup.m0_entityArray[mineIndex];
    if ((pMine == nullptr) || pMine->getTask()->isFinished())
    {
        pThis->m164_homingMineGroup.m0_entityArray[mineIndex] = nullptr;
    }
    else if (static_cast<sBattleGenericEnemy*>(pMine)->m14_flags & (1 << bit))
    {
        return 1;
    }
    return 0;
}

// 0605786e
static void BTL_A7_2_punisher_setMineFlag(sBTL_A7_2_Punisher* pThis, u8 bit, s8 mineIndex)
{
    p_workArea pMine = pThis->m164_homingMineGroup.m0_entityArray[mineIndex];
    if ((pMine == nullptr) || pMine->getTask()->isFinished())
    {
        pThis->m164_homingMineGroup.m0_entityArray[mineIndex] = nullptr;
    }
    else
    {
        static_cast<sBattleGenericEnemy*>(pMine)->m14_flags |= (1 << bit);
    }
}

// 060578d0
static void BTL_A7_2_punisher_clearMineFlag(sBTL_A7_2_Punisher* pThis, u8 bit, s8 mineIndex)
{
    p_workArea pMine = pThis->m164_homingMineGroup.m0_entityArray[mineIndex];
    if ((pMine == nullptr) || pMine->getTask()->isFinished())
    {
        pThis->m164_homingMineGroup.m0_entityArray[mineIndex] = nullptr;
    }
    else
    {
        static_cast<sBattleGenericEnemy*>(pMine)->m14_flags &= ~(1 << bit);
    }
}

// 060575a6
static void BTL_A7_2_punisher_onDeath(sBattleGenericEnemy* pThis)
{
    playSystemSoundEffect(0x67);
    BTL_A7_2_countEnemyKilled();
    pThis->mAC_lifeMeter->m31 |= 1;
    pThis->mAC_lifeMeter->m31 |= 8;
    pThis->m_DrawMethod = nullptr;
    createBoneDebris(pThis, dramAllocatorEnd[8].mC_fileBundle, &pThis->m2C_models[0], &pThis->m30_motion.m0_position, &pThis->m30_motion.mC_rotation,
        nullptr, nullptr, -0x2C, 0x1FFFFF, 0, 0, 0, 0x10000, 0);
}

// 06057668
static void BTL_A7_2_punisher_onHit(sBattleGenericEnemy* pThis)
{
    playSystemSoundEffect(0x66);
    pThis->mC8_hitMotion.m48_rotationAcceleration.m0_X += (s32)(randomNumber() & 0x1FFFFF) - 0x100000;
    pThis->mC8_hitMotion.m48_rotationAcceleration.m4_Y += (s32)(randomNumber() & 0x1FFFFF) - 0x100000;
    pThis->mC8_hitMotion.m48_rotationAcceleration.m8_Z += (s32)(randomNumber() & 0x1FFFFF) - 0x100000;
    pThis->m140_hitReactionState = 1;
}

// 0605748e
static void BTL_A7_2_punisher_updateDamageAndPosition(sBTL_A7_2_Punisher* pThis)
{
    if (battleGenericEnemy_updateDamage(pThis) == 1)
    {
        if (pThis->mB2_health < 1)
        {
            battleGenericEnemy_cleanup(pThis, &BTL_A7_2_punisher_onDeath);
            pThis->m28_state = 1;
            for (int i = 0; i < pThis->m164_homingMineGroup.mE_numEntities; i++)
            {
                BTL_A7_2_punisher_setMineFlag(pThis, 3, i);
            }
        }
        else
        {
            battleGenericEnemy_startHitReaction(pThis, &BTL_A7_2_punisher_onHit);
        }
    }
    pThis->m30_motion.m30_targetPosition = readSaturnVec3(pThis->m158_group->m8_dataTable + pThis->m1C_entityIndex * 0xC);
    formationUpdatePosition(reinterpret_cast<sFormationPositionBlock*>(&pThis->m30_motion), &pThis->m158_group->m4_positionBlock->m0_position);
    battleGenericEnemy_springRotation(&pThis->mC8_hitMotion, &pThis->m158_group->m4_positionBlock->mC_rotation, 0xFF, 0xFFF);
    battleGenericEnemy_followRotation(&pThis->m30_motion, &pThis->mC8_hitMotion.mC_rotation);
    battleGenericEnemy_endHitReaction(pThis);
    pThis->m160_bobAngle += 0x16C16C;
    pThis->m30_motion.m0_position.m4_Y += MTH_Mul(0x4000, getSin((u32)pThis->m160_bobAngle >> 16));
    stepAnimation(&pThis->m2C_models[0]);
}

// 060576c6
static void BTL_A7_2_punisher_checkLeftMines(sBTL_A7_2_Punisher* pThis)
{
    if ((BTL_A7_2_punisher_testMineFlag(pThis, 10, 0) == 0) && (BTL_A7_2_punisher_testMineFlag(pThis, 10, 1) == 0))
    {
        pThis->m14_flags &= ~0x100;
        pThis->m14_flags &= ~0x80;
        if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A])
        {
            vdp2DebugPrintSetPosition(1, pThis->m1C_entityIndex + 0x11);
            vdp2PrintfSmallFont("L_EMPTY");
        }
    }
}

// 0605771e
static void BTL_A7_2_punisher_checkFrontMines(sBTL_A7_2_Punisher* pThis)
{
    if ((BTL_A7_2_punisher_testMineFlag(pThis, 10, 2) == 0) && (BTL_A7_2_punisher_testMineFlag(pThis, 10, 3) == 0))
    {
        pThis->m14_flags &= ~0x1000;
        pThis->m14_flags &= ~0x800;
        if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A])
        {
            vdp2DebugPrintSetPosition(9, pThis->m1C_entityIndex + 0x12);
            vdp2PrintfSmallFont("F_EMPTY");
        }
    }
}

// 060577ac
static void BTL_A7_2_punisher_checkRightMines(sBTL_A7_2_Punisher* pThis)
{
    if ((BTL_A7_2_punisher_testMineFlag(pThis, 10, 4) == 0) && (BTL_A7_2_punisher_testMineFlag(pThis, 10, 5) == 0))
    {
        pThis->m14_flags &= ~0x10;
        pThis->m14_flags &= ~0x8;
        if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A])
        {
            vdp2DebugPrintSetPosition(0x11, pThis->m1C_entityIndex + 0x13);
            vdp2PrintfSmallFont("R_EMPTY");
        }
    }
}

// 06057804
static void BTL_A7_2_punisher_checkLaunching(sBTL_A7_2_Punisher* pThis)
{
    if ((BTL_A7_2_punisher_testMineFlag(pThis, 4, 0) == 0) && (BTL_A7_2_punisher_testMineFlag(pThis, 4, 1) == 0) &&
        (BTL_A7_2_punisher_testMineFlag(pThis, 4, 2) == 0) && (BTL_A7_2_punisher_testMineFlag(pThis, 4, 3) == 0) &&
        (BTL_A7_2_punisher_testMineFlag(pThis, 4, 4) == 0) && (BTL_A7_2_punisher_testMineFlag(pThis, 4, 5) == 0))
    {
        BTL_A7_2_punisher_launchMask(pThis) &= ~(1 << pThis->m1C_entityIndex);
    }
}

// 06057204
static void BTL_A7_2_punisher_update(sBTL_A7_2_Punisher* pThis)
{
    BTL_A7_2_punisher_updateDamageAndPosition(pThis);
    BTL_A7_2_punisher_checkLeftMines(pThis);
    BTL_A7_2_punisher_checkFrontMines(pThis);
    BTL_A7_2_punisher_checkRightMines(pThis);
    BTL_A7_2_punisher_checkLaunching(pThis);
    if (pThis->m28_state == 0)
    {
        if (pThis->m14_flags & 4)
        {
            createEnemyBeamVolley(pThis, pThis->m2C_models[0].m54_targetables[0].m8, 7, 7, 0x69);
        }
        else if (pThis->m14_flags & 0x200)
        {
            pThis->m14_flags |= 0x80;
            BTL_A7_2_punisher_setMineFlag(pThis, 4, 0);
            BTL_A7_2_punisher_setMineFlag(pThis, 4, 1);
            playPCM(pThis, 0x6C);
            BTL_A7_2_punisher_launchMask(pThis) |= (1 << pThis->m1C_entityIndex);
        }
        else if (pThis->m14_flags & 0x2000)
        {
            pThis->m14_flags |= 0x800;
            BTL_A7_2_punisher_setMineFlag(pThis, 4, 2);
            BTL_A7_2_punisher_setMineFlag(pThis, 4, 3);
            playPCM(pThis, 0x6C);
            BTL_A7_2_punisher_launchMask(pThis) |= (1 << pThis->m1C_entityIndex);
        }
        else if (pThis->m14_flags & 0x20)
        {
            pThis->m14_flags |= 8;
            BTL_A7_2_punisher_setMineFlag(pThis, 4, 4);
            BTL_A7_2_punisher_setMineFlag(pThis, 4, 5);
            playPCM(pThis, 0x6C);
            BTL_A7_2_punisher_launchMask(pThis) |= (1 << pThis->m1C_entityIndex);
        }
        else if (pThis->m14_flags & 0x400)
        {
            if (BTL_A7_2_punisher_testMineFlag(pThis, 4, 0))
            {
                BTL_A7_2_punisher_setMineFlag(pThis, 5, 0);
                BTL_A7_2_punisher_clearMineFlag(pThis, 4, 0);
            }
            if (BTL_A7_2_punisher_testMineFlag(pThis, 4, 1))
            {
                BTL_A7_2_punisher_setMineFlag(pThis, 5, 1);
                BTL_A7_2_punisher_clearMineFlag(pThis, 4, 1);
            }
            playSystemSoundEffect(0x6D);
        }
        else if (pThis->m14_flags & 0x4000)
        {
            if (BTL_A7_2_punisher_testMineFlag(pThis, 4, 2))
            {
                BTL_A7_2_punisher_setMineFlag(pThis, 5, 2);
                BTL_A7_2_punisher_clearMineFlag(pThis, 4, 2);
            }
            if (BTL_A7_2_punisher_testMineFlag(pThis, 4, 3))
            {
                BTL_A7_2_punisher_setMineFlag(pThis, 5, 3);
                BTL_A7_2_punisher_clearMineFlag(pThis, 4, 3);
            }
            playSystemSoundEffect(0x6D);
        }
        else if (pThis->m14_flags & 0x40)
        {
            if (BTL_A7_2_punisher_testMineFlag(pThis, 4, 4))
            {
                BTL_A7_2_punisher_setMineFlag(pThis, 5, 4);
            }
            if (BTL_A7_2_punisher_testMineFlag(pThis, 4, 5))
            {
                BTL_A7_2_punisher_setMineFlag(pThis, 5, 5);
            }
            playSystemSoundEffect(0x6D);
        }
    }
    else if (pThis->m28_state == 1)
    {
        if (pThis->m26_deathTimer++ > 0x1E)
        {
            pThis->m26_deathTimer = 0;
            pThis->m158_group->mF_deadCount++;
            pThis->getTask()->markFinished();
        }
    }
    if (gBattleManager->m10_battleOverlay->m10_inBattleDebug->mFlags[0x1A])
    {
        battleGenericEnemy_drawDebug(pThis, g_BTL_A7_2->getSaturnPtr(0x060a5374), pThis->m1C_entityIndex + 8);
    }
}

// 06057488
static void BTL_A7_2_punisher_delete(sBTL_A7_2_Punisher* pThis)
{
    battleGenericEnemy_delete(pThis);
}

// 06056f44
static void BTL_A7_2_punisher_createHomingMines(sBTL_A7_2_Punisher* pThis)
{
    npcFileDeleter* pBundle = dramAllocatorEnd[8].mC_fileBundle;
    sBattleEnemyModelEntry modelEntry;
    modelEntry.m0_modelOffset = 8;
    modelEntry.m2_poseOffset = 0x9C;
    modelEntry.m4_hotpoints = g_BTL_A7_2->getSaturnPtr(0x060a5344);
    pThis->m164_homingMineGroup.m4_positionBlock = reinterpret_cast<sFormationPositionBlock*>(&pThis->m30_motion);
    pThis->m164_homingMineGroup.mE_numEntities = 6;
    pThis->m164_homingMineGroup.mF_deadCount = 0;
    pThis->m164_homingMineGroup.m0_entityArray = (p_workArea*)allocateHeapForTask(pThis, pThis->m164_homingMineGroup.mE_numEntities * sizeof(p_workArea));
    for (int i = 0; i < pThis->m164_homingMineGroup.mE_numEntities; i++)
    {
        p_workArea pMine = BTL_A7_2_createHomingMine(pThis, i, pBundle, &pThis->m164_homingMineGroup, modelEntry, 0xA8, 10, 0x18, BTL_A7_2_homingMineRotations[i]);
        pThis->m164_homingMineGroup.m0_entityArray[i] = pMine;
        if (pMine == nullptr)
        {
            pThis->m164_homingMineGroup.mF_deadCount++;
        }
    }
    pThis->m14_flags |= 0x110;
    pThis->m14_flags |= 0x1000;
}

// 0605704c
p_workArea BTL_A7_2_createPunisher(sBTL_A7_2_FormationTask* pFormation, sEntityGroup* pGroup, s32 entityIndex, s32 param4)
{
    static const sBTL_A7_2_Punisher::TypedTaskDefinition definition = { nullptr, &BTL_A7_2_punisher_update, (void(*)(sBTL_A7_2_Punisher*))&battleGenericEnemy_draw, &BTL_A7_2_punisher_delete }; // 060a5394
    sBTL_A7_2_Punisher* pThis = createSubTaskWithCopy<sBTL_A7_2_Punisher>(pFormation, &definition);
    if (pThis == nullptr)
        return nullptr;

    pThis->m8_formation = pFormation;
    pThis->m0_fileBundle = dramAllocatorEnd[8].mC_fileBundle->m0_fileBundle;
    pThis->m1C_entityIndex = entityIndex;
    pThis->m158_group = pGroup;
    if (createBattleEnemyModels(pThis, pThis->m0_fileBundle, pThis->m29_modelCount, pThis->m2C_models, g_BTL_A7_2->getSaturnPtr(0x060a53a4), 1) == 0)
        return nullptr;

    initAnimation(&pThis->m2C_models[0], pThis->m0_fileBundle->getAnimation(0xA4));
    u32 frameRandom = randomNumber();
    setAnimationFrame(&pThis->m2C_models[0], performModulo2(((&pThis->m2C_models[0])->m30_pCurrentAnimation ? (s16)(&pThis->m2C_models[0])->m30_pCurrentAnimation->m4_numFrames : 0) - 1, frameRandom));
    stepAnimation(&pThis->m2C_models[0]);
    initBattleEnemyTargetables(pThis);
    pThis->m144_quadrantLightColors[0] = 1;
    pThis->m144_quadrantLightColors[1] = 10;
    pThis->m144_quadrantLightColors[2] = 0xB;
    pThis->m144_quadrantLightColors[3] = 10;
    pThis->mAC_lifeMeter = createEnemyLifeMeterTask(&pThis->m30_motion.m0_position, 0, &pThis->mB2_health, pThis->m158_group->mC_formationNameIndex);
    pThis->m15C_positionData = pThis->m158_group->m8_dataTable + pThis->m1C_entityIndex * 0xC;
    pThis->m30_motion.m60_positionOffset = readSaturnVec3(pThis->m15C_positionData);
    pThis->m30_motion.m30_targetPosition = pThis->m30_motion.m60_positionOffset;
    pThis->mA8_interpRate = 0xF5C;
    pThis->m30_motion.mC_rotation.m0_X = 0;
    pThis->m30_motion.mC_rotation.m4_Y = 0x8000000;
    pThis->m30_motion.mC_rotation.m8_Z = 0;
    pThis->m30_motion.m6C_rotationOffset = pThis->m30_motion.mC_rotation;
    pThis->m30_motion.m54_targetRotation = pThis->m30_motion.mC_rotation;
    if ((randomNumber() & 0x8000000) == 0)
    {
        pThis->m160_bobAngle = randomNumber() & 0xFFFFFFF;
    }
    else
    {
        pThis->m160_bobAngle = randomNumber() | 0xF0000000;
    }
    pThis->m140_hitReactionState = 0;
    BTL_A7_2_punisher_createHomingMines(pThis);
    return pThis;
}
