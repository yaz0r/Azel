#pragma once

struct sBattleTargetable;
struct sEnemyLifeMeterTask;
struct sEntityGroup;
struct sBattleGenericEnemy;

typedef void (*battleGenericEnemyHitCallback)(sBattleGenericEnemy*, sBattleTargetable*);

struct sBattleGenericEnemyMotion
{
    sVec3_FP m0_position;
    sVec3_FP mC_rotation;
    sVec3_FP m18_velocity;
    sVec3_FP m24_acceleration;
    sVec3_FP m30_targetPosition;
    sVec3_FP m3C_rotationVelocity;
    sVec3_FP m48_rotationAcceleration;
    sVec3_FP m54_targetRotation;
    sVec3_FP m60_positionOffset;
    sVec3_FP m6C_rotationOffset;
    // size 0x78
};

struct sBattleGenericEnemy : public s_workAreaTemplateWithCopy<sBattleGenericEnemy>
{
    u32 m14_flags;
    s32 m1C_entityIndex;
    u8 m28_state;
    u8 m29_modelCount;
    std::vector<s_3dModel> m2C_models;
    sBattleGenericEnemyMotion m30_motion;
    fixedPoint mA8_interpRate; // with m30_motion, laid out as an sFormationPositionBlock
    sEnemyLifeMeterTask* mAC_lifeMeter;
    s16 mB2_health;
    s16 mB4_minHealth;
    s16 mB6_pendingDamage;
    std::array<battleGenericEnemyHitCallback, 4> mB8_hitCallbacks;
    sBattleGenericEnemyMotion mC8_hitMotion;
    s32 m140_hitReactionState;
    std::array<s16, 4> m144_quadrantLightColors;
    s16 m14C_lightColor;
    u8 m150_numLightOverrides;
    sSaturnPtr m154_lightOverrides;
    // size 0x158
};

struct sBattleEnemyModelEntry
{
    u16 m0_modelOffset;
    u16 m2_poseOffset;
    sSaturnPtr m4_hotpoints;
    // size 0x8
};

s32 createBattleEnemyModels(s_workArea* pOwner, s_fileBundle* pBundle, u8& modelCount, std::vector<s_3dModel>& models, sSaturnPtr dataTable, u8 count);
s32 createBattleEnemyModels(s_workArea* pOwner, s_fileBundle* pBundle, u8& modelCount, std::vector<s_3dModel>& models, const sBattleEnemyModelEntry* pEntries, u8 count);
void initBattleEnemyTargetables(sBattleGenericEnemy* pThis);

void battleGenericEnemy_springPosition(sBattleGenericEnemyMotion* pMotion, sVec3_FP* pAnchor, s32 stiffness, s32 damping);
void battleGenericEnemy_springRotation(sBattleGenericEnemyMotion* pMotion, sVec3_FP* pAnchor, s32 stiffness, s32 damping);
s32 battleGenericEnemyGroup_isAnyAttacking(sEntityGroup* pGroup);
s32 battleGenericEnemyGroup_startAttack(sEntityGroup* pGroup, s8 count);
s32 battleGenericEnemyGroup_startAttack2(sEntityGroup* pGroup, s8 count);
s32 battleGenericEnemyGroup_launchAttack(sEntityGroup* pGroup);
s32 battleGenericEnemyGroup_startEntityAttack2(sEntityGroup* pGroup, s8 entityIndex);
s32 battleGenericEnemy_updateDamage(sBattleGenericEnemy* pThis);
void battleGenericEnemy_cleanup(sBattleGenericEnemy* pThis, void (*callback)(sBattleGenericEnemy*));
void battleGenericEnemy_startHitReaction(sBattleGenericEnemy* pThis, void (*callback)(sBattleGenericEnemy*));
void battleGenericEnemy_draw(sBattleGenericEnemy* pThis);
void battleGenericEnemy_delete(sBattleGenericEnemy* pThis);
void battleGenericEnemy_followRotation(sBattleGenericEnemyMotion* pMotion, sVec3_FP* pAnchor);
void battleGenericEnemy_endHitReaction(sBattleGenericEnemy* pThis);
void battleGenericEnemy_faceFromDragon(sVec3_FP* pPosition, sVec3_FP* pRotation);
sVec3_FP* battleGenericEnemy_getHotpoint(s_3dModel* pModel, s32 boneIndex, s32 hotpointIndex, sVec3_FP* pOut);
void battleGenericEnemy_drawDebug(sBattleGenericEnemy* pThis, sSaturnPtr stateNames, s32 row);
