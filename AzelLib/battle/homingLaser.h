#pragma once

struct sLaserData;

struct sHomingLaserTrailData
{
    std::vector<sVec3_FP> m0_laserNodePosition;
    s32 m4_numLaserNodes;
    s32 m8;
    s32 mC;
    const sLaserData* m10_laserData;
    u16 m14;
    std::vector<quadColor> m18_color;
};

struct sHomingLaserRootTask : public s_workAreaTemplateWithCopy<sHomingLaserRootTask>
{
    struct sHomingLaserRootTask_sub
    {
        sBattleTargetable* m0_targetable;
        sVec3_FP* m4_pLaserSource;
        s8 m8_pLaserId;
    };
    std::vector<sHomingLaserRootTask_sub> m8_individualLaser;
    s16 m64;
    s16 m6C_status;
    s16 m6E_numMaxEnemies;
    // size 0x70
};

struct sHomingLaserTask : public s_workAreaTemplateWithArgWithCopy<sHomingLaserTask, sHomingLaserRootTask::sHomingLaserRootTask_sub*>
{
    sVec3_FP m10_laserPosition;
    sVec3_FP m1C_rotation; // only Z (spin) is ever written
    fixedPoint m30;
    sVec3_FP m34_laserDelta;
    sVec3_FP m40;
    sVec3_FP m4C;
    std::vector<s32> m58;
    std::vector<s32> m5C_laserArc;
    std::vector<sVec3_FP> m60;
    std::vector<sVec3_FP> m64_laserTrajectory;
    s32 m68;
    s32 m6C_numFramesToDestination;
    s32 m70_totalLaserNumFrames;
    s16 m74;
    s8 m7E_status;
    sBattleTargetable* m84_targetable;
    s8 m80_laserIndexInGroup;
    sVec3_FP* m88_targetablePosition;
    sVec3_FP* m8C_laserSource;
    sVec3_FP* m90_dragonPosition;
    sVec2_FP m94;
    sHomingLaserTrailData mF0;
    // size 0x10C
};

void sHomingLaserTask_InitSub0(sHomingLaserTrailData* pThis, p_workArea param_2, sVec3_FP* param_3, u16 param_4, const sLaserData* pLaserData);
void sHomingLaserTask_DrawSub1(sHomingLaserTrailData* pThis);
void sHomingLaserTask_Draw(sHomingLaserTask* pThis);

// BTL_A3::0609dc3a - shift trail segments backward, insert new head position
void sHomingLaserTask_shiftTrailSegments(sHomingLaserTrailData* pTrail, sVec3_FP* pNewPos, sVec3_FP* pAutoScroll);
void sHomingLaserTask_shiftTrailSegmentsNoScroll(sHomingLaserTrailData* pTrail, sVec3_FP* pNewPos);

void battleEngine_createHomingLaserRootTask(s_workAreaCopy* pThis, s32 param_2);
