#pragma once

#include "kernel/vdp1AnimatedQuad.h"

struct sLaserData
{
    s32 m0_dramIndex;
    s16 m4;
    s16 m6;
    s16 m8;
    s16 mA;
    s16 mC;
    s16 mE;
    s16 m10;
    s16 m12;
    s16 m14;
    std::vector<fixedPoint> m18_vertices;
    std::vector<quadColor> m1C_colors;
    s32 m20_numLaserNodes;
    // size?
};

struct BTL_GenericData : public sSaturnMemoryFile
{
    static void staticInit();

    // Colors used for gun shots
    static const std::vector<quadColor> m60AE424;
    static const std::vector<quadColor> m60AE42C;
    static const std::vector<quadColor> m60AE434;
    static const std::vector<quadColor> m60AE43C;

    // laser data
    static sLaserData mLaserData;
    static sLaserData mBoltLaserData0; // 060acb74 - berserker rage bolt type 0
    static sLaserData mBoltLaserData1; // 060acb98 - berserker rage bolt type 1
    static sLaserData mBoltLaserData2; // 060acbbc
    static sLaserData mOrbLaserData; // 060acb2c
    static sLaserData mVortexLaserData; // 060acb50
    static sLaserData mSwarmLaserData; // 060acbf8
    static std::vector<sVdp1Quad> m_0x60ae7f0_animatedQuad;

    static void parseLaserData(sLaserData& out, sSaturnPtr ea);

    static std::vector<sVdp1Quad> m_0x60a7848_animatedQuad;
    static std::vector<sVdp1Quad> m_0x60ae588_animatedQuad;
    static std::vector<sVdp1Quad> m_0x60ad120_animatedQuad;
    static std::vector<sVdp1Quad> m_0x60af4a0_animatedQuad;
    static std::vector<sVdp1Quad> m_0x60afc80_animatedQuad;
    static std::array<quadColor, 7> m_0x60ad590_orbColors;
    static std::vector<sVdp1Quad> m_0x60a8b0c_animatedQuad;
    static std::vector<sVdp1Quad> m_0x60a8c24_animatedQuad;
    static std::vector<sVdp1Quad> m_0x60a8fb4_animatedQuad;
    static std::vector<sVdp1Quad> m_0x60b0658_animatedQuad;
    static std::vector<sVdp1Quad> m_0x60a9120_animatedQuad;
    static std::vector<sVdp1Quad> m_0x60ae454_animatedQuad;
    static quadColor m_0x60ad80a_gouraudColors;
    static quadColor m_0x60ad4f6_gouraudColors;
    static quadColor m_0x60ad792_gouraudColors;
    static std::vector<std::vector<sVdp1Quad>> m_0x60abef4_animatedQuads;
    static std::array<std::vector<sVdp1Quad>, 6> m_statusEffectQuads; // indexed by eDragonStatus

private:
    BTL_GenericData();
};

extern struct BTL_GenericData* g_BTL_GenericData;

