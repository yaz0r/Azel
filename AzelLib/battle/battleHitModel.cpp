#include "PDS.h"
#include "battleHitModel.h"
#include "battleManager.h"
#include "battleOverlay.h"
#include "battleEngine.h"
#include "battleDebris.h"
#include "kernel/fileBundle.h"
#include "kernel/graphicalObject.h"
#include "kernel/animation.h"
#include "mainMenuDebugTasks.h"

// Addresses are the BTL_X0 copies; every battle overlay carries one
struct sBattleHitModel : public s_workAreaTemplateWithCopy<sBattleHitModel>
{
    s_fileBundle* m0_bundle;
    sVec3_FP m8_position;
    sVec3_FP m14_rotation;
    sVec3_FP m20_velocity;
    s_3dModel m84_model;
    s_workAreaCopy* mD4_parent;
    sVec3_FP mD8_spawnPosition;
    sVec3_FP mE4_direction;
    fixedPoint mF0_maxScale;
    fixedPoint mF4_scaleStep;
    s16 mF8_bundleIndex;
    s16 mFA_modelOffset;
    s16 mFC_animationOffset;
    s16 mFE_poseOffset;
    s16 m100_debrisLifetime;
    fixedPoint m104_scale;
    s8 m108_frozen;
    // size 0x118
};

// 06068aca
static void battleHitModel_update(sBattleHitModel* pThis)
{
    const sVec3_FP& scroll = gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta;
    if (pThis->m108_frozen == 0)
    {
        stepAnimation(&pThis->m84_model);
        pThis->m104_scale += pThis->mF4_scaleStep;
        if (pThis->mF0_maxScale < pThis->m104_scale)
        {
            sVec3_FP velocity;
            velocity.m0_X = scroll.m0_X + MTH_Mul(-0x800, pThis->mE4_direction.m0_X);
            velocity.m4_Y = scroll.m4_Y + MTH_Mul(-0x800, pThis->mE4_direction.m4_Y);
            velocity.m8_Z = scroll.m8_Z + MTH_Mul(-0x800, pThis->mE4_direction.m8_Z);
            createBoneDebris(pThis, dramAllocatorEnd[pThis->mF8_bundleIndex].mC_fileBundle, &pThis->m84_model, &pThis->m8_position, &pThis->m14_rotation,
                &velocity, nullptr, -0x2C, 0x1FFFFF, 0, 0, 0, pThis->m104_scale, pThis->m100_debrisLifetime);
            pThis->getTask()->markFinished();
        }
    }
    pThis->m8_position += scroll;
}

// 06068c80
static void battleHitModel_draw(sBattleHitModel* pThis)
{
    pushCurrentMatrix();
    translateCurrentMatrix(pThis->m8_position);
    scaleCurrentMatrixRow0(pThis->m104_scale);
    scaleCurrentMatrixRow1(pThis->m104_scale);
    scaleCurrentMatrixRow2(pThis->m104_scale);
    rotateCurrentMatrixYXZ(pThis->m14_rotation);
    pThis->m84_model.m18_drawFunction(&pThis->m84_model);
    popMatrix();
}

// 06068cca
p_workArea createBattleHitModel(sBattleHitModelArgs* pArgs)
{
    static const sBattleHitModel::TypedTaskDefinition definition = { nullptr, &battleHitModel_update, &battleHitModel_draw, nullptr }; // 060b8258
    sBattleHitModel* pThis = createSiblingTaskWithCopy<sBattleHitModel>(pArgs->m0_parent, &definition);
    if (pThis == nullptr)
    {
        return nullptr;
    }
    pThis->m0_bundle = dramAllocatorEnd[pArgs->m24_bundleIndex].mC_fileBundle->m0_fileBundle;
    pThis->mD4_parent = pArgs->m0_parent;
    pThis->mF8_bundleIndex = pArgs->m24_bundleIndex;
    pThis->mFA_modelOffset = pArgs->m26_modelOffset;
    pThis->mFC_animationOffset = pArgs->m28_animationOffset;
    pThis->mFE_poseOffset = pArgs->m2A_poseOffset;
    pThis->m100_debrisLifetime = pArgs->m2C_debrisLifetime;
    pThis->mF0_maxScale = pArgs->m1C_maxScale;
    pThis->mF4_scaleStep = pArgs->m20_scaleStep;
    pThis->mD8_spawnPosition = pArgs->m4_position;
    pThis->mE4_direction = pArgs->m10_direction;

    sAnimationData* pAnimation = nullptr;
    if (pThis->mFC_animationOffset != 0)
    {
        pAnimation = pThis->m0_bundle->getAnimation(pThis->mFC_animationOffset);
    }
    u32 numBones = pThis->m0_bundle->getModelHierarchy(pThis->mFA_modelOffset)->countNumberOfBones();
    sStaticPoseData* pPose = pThis->m0_bundle->getStaticPose(pThis->mFE_poseOffset, numBones);
    if (init3DModelRawData(pThis, &pThis->m84_model, 0, pThis->m0_bundle, pThis->mFA_modelOffset, pAnimation, pPose, nullptr, nullptr) == 0)
    {
        pThis->getTask()->markFinished();
        return pThis;
    }
    stepAnimation(&pThis->m84_model);
    pThis->m8_position = pThis->mD8_spawnPosition;
    pThis->m20_velocity = gBattleManager->m10_battleOverlay->m4_battleEngine->m1A0_battleAutoScrollDelta;
    pThis->m104_scale = 0x10000;
    return pThis;
}
