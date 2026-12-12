#include "PDS.h"
#include "BTL_A3_waterfall.h"
#include "BTL_A3_map6.h"
#include "BTL_A3_data.h"
#include "battle/battleOverlay.h"
#include "kernel/fileBundle.h"
#include "kernel/graphicalObject.h"
#include "mainMenuDebugTasks.h"

struct sBTL_A3_waterfall : public s_workAreaTemplateWithArgWithCopy<sBTL_A3_waterfall, sBattleGridObjectArg*>
{
    sVec3_FP m0_position;
    sVec3_FP mC_rotation;
    s16 m18_frame;
    // size 0x1C
};

// 06054bd6
static void BTL_A3_waterfall_Init(sBTL_A3_waterfall* pThis, sBattleGridObjectArg* pArg)
{
    battleGridObject_initPosition(pArg, &pThis->m0_position);
    pThis->mC_rotation.m0_X = readSaturnS32(pArg->m0_objectData + 0x14);
    pThis->mC_rotation.m4_Y = readSaturnS32(pArg->m0_objectData + 0x18);
    pThis->mC_rotation.m8_Z = readSaturnS32(pArg->m0_objectData + 0x1C);
    pThis->m18_frame = randomNumber();
}

// 06054c08
static void BTL_A3_waterfall_Draw0(sBTL_A3_waterfall* pThis)
{
    pushCurrentMatrix();
    translateCurrentMatrix(&pThis->m0_position);
    rotateCurrentMatrixYXZ(&pThis->mC_rotation);
    s_fileBundle* pBundle = dramAllocatorEnd[0x14].mC_fileBundle->m0_fileBundle;
    pThis->m18_frame++;
    u32 index = performModulo(10, (u16)pThis->m18_frame >> 2);
    addObjectToDrawList(pBundle->get3DModel(readSaturnU16(g_BTL_A3->getSaturnPtr(0x060a6eb0) + index * 2)));
    popMatrix();
}

// 06054c5c
static void BTL_A3_waterfall_Draw1(sBTL_A3_waterfall* pThis)
{
    pushCurrentMatrix();
    translateCurrentMatrix(&pThis->m0_position);
    rotateCurrentMatrixYXZ(&pThis->mC_rotation);
    s_fileBundle* pBundle = dramAllocatorEnd[0x14].mC_fileBundle->m0_fileBundle;
    pThis->m18_frame++;
    u32 index = performModulo(10, (u16)pThis->m18_frame >> 2);
    addObjectToDrawList(pBundle->get3DModel(readSaturnU16(g_BTL_A3->getSaturnPtr(0x060a6ec4) + index * 2)));
    popMatrix();
}

// 06054cb0
static void BTL_A3_waterfall_Draw2(sBTL_A3_waterfall* pThis)
{
    pushCurrentMatrix();
    translateCurrentMatrix(&pThis->m0_position);
    rotateCurrentMatrixYXZ(&pThis->mC_rotation);
    s_fileBundle* pBundle = dramAllocatorEnd[0x14].mC_fileBundle->m0_fileBundle;
    pThis->m18_frame++;
    u32 index = performModulo(10, (u16)pThis->m18_frame >> 2);
    addObjectToDrawList(pBundle->get3DModel(readSaturnU16(g_BTL_A3->getSaturnPtr(0x060a6ed8) + index * 2)));
    popMatrix();
}

p_workArea createBTL_A3_waterfall(s_workAreaCopy* pParent, sBattleGridObjectArg* pArg, s32 variant)
{
    static const sBTL_A3_waterfall::TypedTaskDefinition definitions[3] = {
        { &BTL_A3_waterfall_Init, nullptr, &BTL_A3_waterfall_Draw0, nullptr }, // 060a6eec
        { &BTL_A3_waterfall_Init, nullptr, &BTL_A3_waterfall_Draw1, nullptr }, // 060a6f00
        { &BTL_A3_waterfall_Init, nullptr, &BTL_A3_waterfall_Draw2, nullptr }, // 060a6f14
    };
    return createSubTaskWithArgWithCopy<sBTL_A3_waterfall, sBattleGridObjectArg*>(pParent, pArg, &definitions[variant]);
}
