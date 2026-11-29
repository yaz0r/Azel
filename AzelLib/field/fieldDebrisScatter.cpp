#include "PDS.h"
#include "fieldDebrisScatter.h"
#include "kernel/animation.h"
#include "kernel/fileBundle.h"
#include "audio/systemSounds.h"

// Per-bone debris data (0x38 bytes each on Saturn)
struct sDebrisBoneData
{
    sProcessed3dModel* m0_model;
    sVec3_FP m4_position;
    sVec3_FP m10_velocity;
    sVec3_FP m1C_rotation;
    sVec3_FP m28_rotVelocity;
    s32 m34_state; // -1 = inactive, 0 = flying, 1 = landed
    // size 0x38
};

struct sDebrisScatterTask : public s_workAreaTemplate<sDebrisScatterTask>
{
    // 0607dc00
    static void Update(sDebrisScatterTask* pThis)
    {
        sDebrisBoneData* pBone = pThis->m10_bones.data();
        for (s32 i = pThis->m2A_numBones; i > 0; i--, pBone++)
        {
            if (pBone->m0_model == nullptr || pBone->m34_state < 0)
                continue;

            pBone->m10_velocity.m4_Y -= pThis->m0_gravity;
            pBone->m4_position += pBone->m10_velocity;
            pBone->m1C_rotation += pBone->m28_rotVelocity;

            if (pBone->m4_position.m4_Y < pThis->m20_groundY)
            {
                if (pBone->m34_state == 0)
                {
                    playSystemSoundEffect(pThis->m28_soundEffect);
                    if (pThis->m14_groundHitCallback)
                    {
                        pThis->m14_groundHitCallback(pThis, &pBone->m4_position);
                    }
                    pBone->m34_state++;
                }
                pBone->m4_position.m4_Y = pThis->m20_groundY;
                if (MTH_Mul(pBone->m10_velocity.m4_Y, pThis->m4_bounce) >= 0)
                {
                    pBone->m10_velocity.m4_Y = MTH_Mul(pBone->m10_velocity.m4_Y, pThis->m4_bounce);
                }
                else
                {
                    pBone->m10_velocity.m4_Y = -MTH_Mul(pBone->m10_velocity.m4_Y, pThis->m4_bounce);
                }
                pBone->m28_rotVelocity.m0_X = MTH_Mul(pThis->m4_bounce, pBone->m28_rotVelocity.m0_X);
                pBone->m28_rotVelocity.m4_Y = MTH_Mul(pThis->m4_bounce, pBone->m28_rotVelocity.m4_Y);
                pBone->m28_rotVelocity.m8_Z = MTH_Mul(pThis->m4_bounce, pBone->m28_rotVelocity.m8_Z);
                if (pThis->m4_bounce < 0)
                {
                    pBone->m0_model = nullptr;
                }
                else if (pBone->m10_velocity.m4_Y <= pThis->m0_gravity)
                {
                    pBone->m34_state = -1;
                }
            }
            else
            {
                pBone->m28_rotVelocity.m0_X = MTH_Mul(0xFD70, pBone->m28_rotVelocity.m0_X);
                pBone->m28_rotVelocity.m4_Y = MTH_Mul(0xFD70, pBone->m28_rotVelocity.m4_Y);
                pBone->m28_rotVelocity.m8_Z = MTH_Mul(0xFD70, pBone->m28_rotVelocity.m8_Z);
            }
        }
    }

    // 0607dd16
    static void Draw(sDebrisScatterTask* pThis)
    {
        bool allEmpty = true;
        sDebrisBoneData* pBone = pThis->m10_bones.data();
        for (s32 i = pThis->m2A_numBones; i > 0; i--, pBone++)
        {
            if (pBone->m0_model != nullptr)
            {
                pushCurrentMatrix();
                translateCurrentMatrix(pBone->m4_position);
                rotateCurrentMatrixYXZ(pBone->m1C_rotation);
                addObjectToDrawList(pBone->m0_model);
                popMatrix();
                allEmpty = false;
            }
        }
        if (allEmpty)
        {
            pThis->getTask()->markFinished();
        }
    }

    // 0607dd8c
    static void DrawScaled(sDebrisScatterTask* pThis)
    {
        bool allEmpty = true;
        sDebrisBoneData* pBone = pThis->m10_bones.data();
        for (s32 i = pThis->m2A_numBones; i > 0; i--, pBone++)
        {
            if (pBone->m0_model != nullptr)
            {
                pushCurrentMatrix();
                translateCurrentMatrix(pBone->m4_position);
                rotateCurrentMatrixYXZ(pBone->m1C_rotation);
                scaleCurrentMatrixRow0(pThis->m24_scale);
                scaleCurrentMatrixRow1(pThis->m24_scale);
                scaleCurrentMatrixRow2(pThis->m24_scale);
                addObjectToDrawList(pBone->m0_model);
                popMatrix();
                allEmpty = false;
            }
        }
        if (allEmpty)
        {
            pThis->getTask()->markFinished();
        }
    }

    fixedPoint m0_gravity;
    fixedPoint m4_bounce;
    fixedPoint m8_spread;
    fixedPoint mC_randomMask;
    std::vector<sDebrisBoneData> m10_bones;
    tDebrisGroundHitCallback m14_groundHitCallback;
    sModelHierarchy* m18_pHierarchy;
    sStaticPoseData* m1C_pPose;
    fixedPoint m20_groundY;
    s32 m24_scale;
    s16 m28_soundEffect;
    s16 m2A_numBones;
    // size 0x2C
};

// 0607e136 - extract Euler rotation from matrix
static void extractRotationFromMatrix(sVec3_FP& outRotation, const sMatrix4x3& mat)
{
    outRotation.m0_X = atan_FP(MTH_Mul(mat.m[1][2], -0x10000));
    outRotation.m4_Y = atan2_FP(mat.m[0][2], mat.m[2][2]);
    outRotation.m8_Z = atan2_FP(mat.m[1][0], mat.m[1][1]);
}

// 0607e190 - recursively initialize bones from model hierarchy
static void initBonesFromHierarchy(sDebrisScatterTask* pTask, sModelHierarchy* pNode, u16& boneIndex, const sMatrix4x3& parentMatrix)
{
    sMatrix4x3 localMatrix;
    copyMatrix(const_cast<sMatrix4x3*>(&parentMatrix), &localMatrix);
    translateMatrix(pTask->m1C_pPose->m0_bones[boneIndex].m0_translation, &localMatrix);
    rotateMatrixZYX(&pTask->m1C_pPose->m0_bones[boneIndex].mC_rotation, &localMatrix);

    sDebrisBoneData& bone = pTask->m10_bones[boneIndex];
    bone.m0_model = pNode->m0_3dModel;
    if (bone.m0_model)
    {
        bone.m4_position.m0_X = localMatrix.m[0][3];
        bone.m4_position.m4_Y = localMatrix.m[1][3];
        bone.m4_position.m8_Z = localMatrix.m[2][3];
        extractRotationFromMatrix(bone.m1C_rotation, localMatrix);
    }

    boneIndex++;

    if (pNode->m4_subNode)
    {
        initBonesFromHierarchy(pTask, pNode->m4_subNode, boneIndex, localMatrix);
    }
    if (pNode->m8_nextNode)
    {
        initBonesFromHierarchy(pTask, pNode->m8_nextNode, boneIndex, parentMatrix);
    }
}

// 0607de14
static void initDebrisExplosionVelocities(sDebrisScatterTask* pTask, sDebrisScatterParams* params, sVec3_FP* pOrigin)
{
    static const s32 speedVariation[4] = { 0x1B333, 0x1E666, 0x20000, 0x23333 }; // 06095a04

    for (s32 i = 0; i < pTask->m2A_numBones; i++)
    {
        sDebrisBoneData& bone = pTask->m10_bones[i];
        bone.m34_state = -1;
        if (bone.m0_model == nullptr)
            continue;

        s32 mask = pTask->mC_randomMask.asS32();
        bone.m28_rotVelocity.m0_X = (s32)(randomNumber() & mask) - (mask >> 1);
        bone.m28_rotVelocity.m4_Y = (s32)(randomNumber() & mask) - (mask >> 1);
        bone.m28_rotVelocity.m8_Z = (s32)(randomNumber() & mask) - (mask >> 1);
        bone.m28_rotVelocity.m0_X += params->m24_rotVelX;
        bone.m28_rotVelocity.m4_Y += params->m28_rotVelY;
        bone.m28_rotVelocity.m8_Z += params->m2C_rotVelZ;

        sVec2_FP delta;
        delta[0] = bone.m4_position.m0_X - pOrigin->m0_X;
        delta[1] = bone.m4_position.m8_Z - pOrigin->m8_Z;
        fixedPoint distance = sqrt_F(MulVec2(delta, delta));
        if (distance == 0)
        {
            distance = 0x10;
        }

        fixedPoint speed = sqrt_F(setDividend(pTask->m8_spread.asS32(), pTask->m0_gravity.asS32(), 0x40000));
        FP_Div(speed.asS32(), distance); // the original discards this result
        bone.m10_velocity.m4_Y = MTH_Mul(speed, speedVariation[randomNumber() & 3]);

        fixedPoint slice = FP_Div(0x10000000, fixedPoint((s32)pTask->m2A_numBones << 16));
        u32 angle = ((atan2_FP(delta[1].asS32(), delta[0].asS32()) & 0xFFFFFFF) - params->m30_angleOffset.asS32()) & 0xFFFFFFF;
        s32 wrapped = 0;
        s32 j;
        do
        {
            bone.m34_state = intDivide(slice, (s32)angle).asS32();
            for (j = 0; j < i; j++)
            {
                if (bone.m34_state == pTask->m10_bones[j].m34_state)
                {
                    angle += slice.asS32();
                    if ((s32)angle >= 0x10000000 && wrapped == 0)
                    {
                        angle = 0;
                        wrapped = 1;
                    }
                    break;
                }
            }
        } while (j < i);

        s32 angleIndex = (s16)(angle >> 16) & 0xFFF;
        bone.m10_velocity.m0_X = MTH_Mul(speed, getCos(angleIndex));
        bone.m10_velocity.m8_Z = MTH_Mul(speed, getSin(angleIndex));
        bone.m10_velocity.m0_X += params->m18_velX;
        bone.m10_velocity.m4_Y += params->m1C_velY;
        bone.m10_velocity.m8_Z += params->m20_velZ;
    }
}

// 0607e00c - spread the pieces around the origin, lying on the ground
static void initDebrisReversePlacement(sDebrisScatterTask* pTask, sDebrisScatterParams* params, sVec3_FP* pOrigin)
{
    for (s32 i = 0; i < pTask->m2A_numBones; i++)
    {
        sDebrisBoneData& bone = pTask->m10_bones[i];
        bone.m34_state = -1;
        if (bone.m0_model == nullptr)
            continue;

        fixedPoint slice = FP_Div(0x10000000, fixedPoint((s32)pTask->m2A_numBones << 16));
        u32 angle = ((atan2_FP(bone.m4_position.m8_Z.asS32() - pOrigin->m8_Z.asS32(), bone.m4_position.m0_X.asS32() - pOrigin->m0_X.asS32()) & 0xFFFFFFF) - params->m30_angleOffset.asS32()) & 0xFFFFFFF;
        s32 wrapped = 0;
        s32 j;
        do
        {
            bone.m34_state = intDivide(slice, (s32)angle).asS32();
            for (j = 0; j < i; j++)
            {
                if (bone.m34_state == pTask->m10_bones[j].m34_state)
                {
                    angle += slice.asS32();
                    if ((s32)angle >= 0x10000000 && wrapped == 0)
                    {
                        angle = 0;
                        wrapped = 1;
                    }
                    break;
                }
            }
        } while (j < i);

        s32 angleIndex = (s16)(angle >> 16) & 0xFFF;
        bone.m4_position.m0_X += MTH_Mul_5_6(params->m8_spread, getCos(angleIndex), 0x1CCCC);
        bone.m4_position.m8_Z += MTH_Mul_5_6(params->m8_spread, getSin(angleIndex), 0x1CCCC);
        bone.m1C_rotation.m0_X = bone.m4_position.m0_X.asS32() & 0xFFFFFFF;
        bone.m1C_rotation.m4_Y = bone.m4_position.m4_Y.asS32() & 0xFFFFFFF;
        bone.m1C_rotation.m8_Z = (bone.m4_position.m8_Z.asS32() << 4) & 0xFFFFFFF;
        bone.m4_position.m4_Y = pTask->m20_groundY;
    }
}

// 0607e252
p_workArea createDebrisScatterTask(p_workArea parent, sDebrisScatterParams* params, bool reverseMode)
{
    static const sDebrisScatterTask::TypedTaskDefinition definition = {
        nullptr, &sDebrisScatterTask::Update, &sDebrisScatterTask::Draw, nullptr
    };
    static const sDebrisScatterTask::TypedTaskDefinition definitionScaled = {
        nullptr, &sDebrisScatterTask::Update, &sDebrisScatterTask::DrawScaled, nullptr
    };

    bool scaled = (params->m3C_scale != 0) && (params->m3C_scale != 0x10000);
    sDebrisScatterTask* pTask = createSubTask<sDebrisScatterTask>(parent, scaled ? &definitionScaled : &definition);
    if (pTask == nullptr)
        return nullptr;

    s_fileBundle* pBundle = params->m_pBundle;
    pTask->m18_pHierarchy = pBundle->getModelHierarchy(params->m34_modelOffset);
    pTask->m2A_numBones = (s16)pTask->m18_pHierarchy->countNumberOfBones();
    pTask->m10_bones.resize(pTask->m2A_numBones);
    pTask->m1C_pPose = pBundle->getStaticPose(params->m36_poseOffset, pTask->m2A_numBones);

    pTask->m0_gravity = params->m0_gravity;
    pTask->m4_bounce = params->m4_bounce;
    pTask->m8_spread = params->m8_spread;
    pTask->mC_randomMask = params->mC_randomMask;
    pTask->m20_groundY = params->m38;
    if (scaled)
    {
        pTask->m24_scale = params->m3C_scale.asS32();
    }

    sMatrix4x3 rootMatrix;
    sVec3_FP origin;
    if (params->m14_pRotation == nullptr)
    {
        copyMatrix(params->m10_pMatrix, &rootMatrix);
        origin.m0_X = rootMatrix.m[0][3];
        origin.m4_Y = rootMatrix.m[1][3];
        origin.m8_Z = rootMatrix.m[2][3];
    }
    else
    {
        initMatrixToIdentity(&rootMatrix);
        translateMatrix(*params->m10_pPosition, &rootMatrix);
        rotateMatrixYXZ(params->m14_pRotation, &rootMatrix);
        origin = *params->m10_pPosition;
    }

    u16 boneIndex = 0;
    initBonesFromHierarchy(pTask, pTask->m18_pHierarchy, boneIndex, rootMatrix);

    if (!reverseMode)
    {
        initDebrisExplosionVelocities(pTask, params, &origin);
        pTask->m14_groundHitCallback = params->m40_groundHitCallback;
        pTask->m28_soundEffect = params->m44_soundEffect;
    }
    else
    {
        initDebrisReversePlacement(pTask, params, &origin);
    }

    for (s32 i = 0; i < pTask->m2A_numBones; i++)
    {
        pTask->m10_bones[i].m34_state = reverseMode ? -1 : 0;
    }

    return pTask;
}

// 0607c18e (A7) / 0607dbc2 (A3) - initialize debris scatter config with defaults
void initDebrisScatterConfig(sDebrisScatterParams* pConfig, u16 modelOffset, u16 poseOffset)
{
    memset(pConfig, 0, sizeof(*pConfig));
    pConfig->m0_gravity = fixedPoint(0x6e);
    pConfig->m4_bounce = fixedPoint(0x4ccc);
    pConfig->mC_randomMask = fixedPoint(0x1fffff);
    pConfig->m34_modelOffset = modelOffset;
    pConfig->m36_poseOffset = poseOffset;
    pConfig->m44_soundEffect = 0xffff;
}

// 0607c120 (A7) / 0607db54 (A3) - recursively find max scalar in bundle tree
s32 readMaxScalarFromBundleTree(u8* pRawBundle, u32 nodeOffset)
{
    s32 result;
    u32 valueOffset = READ_BE_U32(pRawBundle + nodeOffset);
    if (valueOffset == 0)
        result = 0;
    else
        result = READ_BE_S32(pRawBundle + valueOffset);

    u32 leftOffset = READ_BE_U32(pRawBundle + nodeOffset + 4);
    if (leftOffset != 0)
    {
        s32 leftVal = readMaxScalarFromBundleTree(pRawBundle, leftOffset);
        if (result < leftVal)
            result = leftVal;
    }

    u32 rightOffset = READ_BE_U32(pRawBundle + nodeOffset + 8);
    if (rightOffset != 0)
    {
        s32 rightVal = readMaxScalarFromBundleTree(pRawBundle, rightOffset);
        if (result < rightVal)
            result = rightVal;
    }

    return result;
}

// 0607c104 (A7) / 0607db38 (A3) - centered random: (random() & mask) - mask/2
s32 centeredRandom(u32 mask)
{
    return (s32)(randomNumber() & mask) - (s32)(mask >> 1);
}
