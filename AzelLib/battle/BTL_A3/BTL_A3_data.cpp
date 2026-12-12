#include "PDS.h"
#include "BTL_A3_data.h"
#include "BTL_A3_waterfall.h"
p_workArea createPattergoHealerParticleEffect(s_workAreaCopy* pParent);
p_workArea createPattergoMultiParticleEffect(s_workAreaCopy* pParent);
p_workArea urchinAttack_spawnProjectile(s_workAreaCopy* pParent);
#include "BTL_A3_map3.h"
#include "BTL_A3_map4.h"
#include "BTL_A3_map6.h"
#include "BTL_A3_gnd.h"
#include "BTL_A3_wtr.h"
#include "BTL_A3_BaldorFormation.h"
#include "BTL_A3_UrchinFormation.h"
#include "BTL_A3_BaldorQueenFormation.h"
#include "kernel/grid.h"

struct BTL_A3_data* g_BTL_A3 = nullptr;

sSaturnPtr BTL_A3_data::getEncounterDataTable()
{
    return getSaturnPtr(0x60AAFA0);
}

sSaturnPtr BTL_A3_data::getBerserkScrollConfigTable()
{
    return getSaturnPtr(0x060b15d0);
}

void BTL_A3_data::invoke(sSaturnPtr Func, s_workAreaCopy* pParent, u32 arg0, u32 arg1)
{
    switch (Func.m_offset)
    {
    case 0x060565da:
        Create_BTL_A3_BaldorFormation(pParent, arg0);
        break;
    case 0x6054DF4:
        Create_BTL_A3_UrchinFormationConfig(pParent, arg0);
        break;
    case 0x06058da4:
        Create_BTL_A3_BaldorQueenFormation(pParent, arg0);
        break;
    default:
        assert(0);
        break;
    }
}

void BTL_A3_data::invoke(sSaturnPtr Func, s_workAreaCopy* pParent)
{
    switch (Func.m_offset)
    {
    case 0x06054b58: // map6
        Create_BTL_A3_map6(pParent);
        break;
    case 0x06054b44: // map3
        Create_BTL_A3_map3(pParent);
        break;
    case 0x06054b4e: // map4
        Create_BTL_A3_map4(pParent);
        break;
    case 0x06054b62: // gnd
        Create_BTL_A3_gnd(pParent);
        break;
    case 0x06054bcc: // wtr
        Create_BTL_A3_wtr(pParent);
        break;
    default:
        assert(0);
        break;
    }
}

sGenericFormationData* readUrchinFormation(sSaturnPtr ptrEA)
{
    sGenericFormationData* pNewData = new sGenericFormationData;

    pNewData->m0_formationSize = readSaturnS8(ptrEA + 0);
    for (int i = 0; i < 3; i++)
    {
        pNewData->m1_perTypeCount[i] = readSaturnS8(ptrEA + 1 + i);
    }

    for (int i = 0; i < 3; i++)
    {
        sSaturnPtr subEntry = readSaturnEA(ptrEA + 4 + i * 4);
        if(subEntry.m_offset)
        {
            sGenericFormationPerTypeData* pSubEntry = new sGenericFormationPerTypeData;
            pSubEntry->m0_enemyTypeId = readSaturnS8(subEntry + 0);
            pSubEntry->m1_fileBundleIndex = readSaturnS8(subEntry + 1);
            pSubEntry->m2 = readSaturnS8(subEntry + 2);
            pSubEntry->m4 = readSaturnS16(subEntry + 4);
            pSubEntry->m8_modelOffset = readSaturnU16(subEntry + 8);
            pSubEntry->mA_poseOffset = readSaturnU16(subEntry + 0xA);
            pSubEntry->mC_hotspotDefinitions = readRiderDefinitionSub(readSaturnEA(subEntry + 0xC));
            for (int k = 0; k < 4; k++)
            {
                pSubEntry->m10_laserHitQuadrantFlags[k] = readSaturnS8(subEntry + 0x10 + k);
                pSubEntry->m14_gunHitQuadrantFlags[k] = readSaturnS8(subEntry + 0x14 + k);
            }
            pSubEntry->m18_knockbackStrength = readSaturnS8(subEntry + 0x18);

            auto readAnimEntry = [](sSaturnPtr entryEA) {
                sGenericFormationPerTypeDataSub1C entry;
                entry.m0 = readSaturnEA(entryEA + 0);
                for (int k = 0; k < 4; k++)
                {
                    sSaturnPtr attackData = readSaturnEA(entryEA + 0x4 + k * 4);
                    if (attackData.isNull())
                    {
                        entry.m4[k] = nullptr;
                    }
                    else
                    {
                        entry.m4[k] = new sAttackCommand;
                        entry.m4[k]->m0_attackParams = readSaturnEA(attackData + 0);
                        entry.m4[k]->m4_cameraList = readSaturnEA(attackData + 4);
                        entry.m4[k]->m8_type = readSaturnS8(attackData + 8);
                        entry.m4[k]->m9_flags = readSaturnU8(attackData + 9);
                        entry.m4[k]->mA_attackDisplayName = readSaturnS8(attackData + 0xA);
                    }
                }
                for (int k = 0; k < 4; k++)
                {
                    entry.m14_quadrantFlags[k] = readSaturnS8(entryEA + 0x14 + k);
                    entry.m18_nextAnimIndex[k] = readSaturnS8(entryEA + 0x18 + k);
                }
                entry.m1C_animationOffset = readSaturnU16(entryEA + 0x1C);
                entry.m1E_quadrantAttackDirections = readSaturnS8(entryEA + 0x1E);
                entry.m20_timerValue = readSaturnU16(entryEA + 0x20);
                return entry;
            };

            sSaturnPtr ptrTo20 = readSaturnEA(subEntry + 0x20);
            pSubEntry->m20_beamHitCounterData = ptrTo20.isNull() ? nullptr : new sGenericFormationPerTypeDataSub1C(readAnimEntry(ptrTo20));

            sSaturnPtr ptrTo24 = readSaturnEA(subEntry + 0x24);
            pSubEntry->m24_beamHitAttackData = ptrTo24.isNull() ? nullptr : new sGenericFormationPerTypeDataSub1C(readAnimEntry(ptrTo24));

            s32 numAnimEntries = 1;
            auto needAnimEntries = [&numAnimEntries](const sGenericFormationPerTypeDataSub1C* pEntry) {
                for (int k = 0; pEntry && k < 4; k++)
                {
                    if (pEntry->m18_nextAnimIndex[k] >= numAnimEntries)
                        numAnimEntries = pEntry->m18_nextAnimIndex[k] + 1;
                }
            };
            needAnimEntries(pSubEntry->m20_beamHitCounterData);
            needAnimEntries(pSubEntry->m24_beamHitAttackData);

            sSaturnPtr ptrTo1C = readSaturnEA(subEntry + 0x1C);
            for (int j = 0; j < numAnimEntries; j++)
            {
                pSubEntry->m1C.push_back(readAnimEntry(ptrTo1C + j * 0x24));
                needAnimEntries(&pSubEntry->m1C.back());
            }
            pSubEntry->m28[0] = readSaturnS8(subEntry + 0x28 + 0);
            pSubEntry->m28[1] = readSaturnS8(subEntry + 0x28 + 1);
            pSubEntry->m28[2] = readSaturnS8(subEntry + 0x28 + 2);
            pSubEntry->m28[3] = readSaturnS8(subEntry + 0x28 + 3);
            for (int k = 0; k < 4; k++)
            {
                pSubEntry->m2C[k] = readSaturnS8(subEntry + 0x2C + k);
            }
            pSubEntry->m30_knockbackStrength = readSaturnS32(subEntry + 0x30);
            pSubEntry->m34_knockbackJitter = readSaturnS32(subEntry + 0x34);
            pSubEntry->m38 = readSaturnS8(subEntry + 0x38);
            pNewData->m4_perTypeParams[i] = pSubEntry;
        }
        else
        {
            pNewData->m4_perTypeParams[i] = nullptr;
        }
    }

    sSaturnPtr positionTableTable = readSaturnEA(ptrEA + 0x10);
    do 
    {
        sSaturnPtr positionTable = readSaturnEA(positionTableTable);
        if (!positionTable.isNull())
        {
            sGenericFormationSubData* pNewFormation = new sGenericFormationSubData;
            for (int i = 0; i < pNewData->m0_formationSize; i++)
            {
                pNewFormation->m0_perEnemyPosition.push_back(readSaturnVec3(positionTable + i * 0xC));
            }
            pNewData->m10_formationSubData.push_back(pNewFormation);
        }
        else
        {
            pNewData->m10_formationSubData.push_back(nullptr);
            break;
        }
        positionTableTable += 4;
    } while (1);

    pNewData->m14 = readSaturnS8(ptrEA + 0x14);
    pNewData->m15_formationNameIndex = readSaturnS8(ptrEA + 0x15);
    pNewData->m16 = readSaturnS8(ptrEA + 0x16);
    pNewData->m17 = readSaturnS8(ptrEA + 0x17);

    for (int i = 0; i < 3; i++)
    {
        pNewData->m18_initialDirections[i] = readSaturnS8(ptrEA + 0x18 + i);
    }

    pNewData->m1C = readSaturnS32(ptrEA + 0x1C);

    for (int i = 0; i < 3; i++)
    {
        pNewData->m20_deathSoundEffect[i] = readSaturnS8(ptrEA + 0x20 + i);
    }

    return pNewData;
}

p_workArea BTL_A3_data::createGridObject(s_workAreaCopy* pParent, sSaturnPtr definitionEA, s32 size, sBattleGridObjectArg* pArg)
{
    switch (definitionEA.m_offset)
    {
    case 0x060a6eec:
        assert(size == 0x1C);
        return createBTL_A3_waterfall(pParent, pArg, 0);
    case 0x060a6f00:
        assert(size == 0x1C);
        return createBTL_A3_waterfall(pParent, pArg, 1);
    case 0x060a6f14:
        assert(size == 0x1C);
        return createBTL_A3_waterfall(pParent, pArg, 2);
    default:
        assert(0);
        return nullptr;
    }
}

p_workArea BTL_A3_data::invokeCreateEffect(sSaturnPtr Func, s_workAreaCopy* pParent)
{
    switch (Func.m_offset)
    {
    case 0x06054db0:
        return createPattergoHealerParticleEffect(pParent);
    case 0x0605699c:
        return createPattergoMultiParticleEffect(pParent);
    case 0x06054dce:
        return urchinAttack_spawnProjectile(pParent);
    default:
        assert(0);
        return nullptr;
    }
}

BTL_A3_data::BTL_A3_data() : battleOverlay("BTL_A3.PRG")
{
    m_map3 = readGrid(getSaturnPtr(0x60a5c78), 2, 2);
    m_map4 = readGrid(getSaturnPtr(0x60a605c), 2, 2);
    m_map6 = readGrid(getSaturnPtr(0x60a6698), 2, 2);

    m_60A8AE8_urchinFormation = readUrchinFormation(getSaturnPtr(0x60A8AE8));
    m_60a8ac4_urchinFormation = readUrchinFormation(getSaturnPtr(0x60a8ac4));
    m_60a7d34_urchinFormation = readUrchinFormation(getSaturnPtr(0x60a7d34));
    m_60a7d58_urchinFormation = readUrchinFormation(getSaturnPtr(0x60a7d58));
}

