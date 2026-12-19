#pragma once

struct s_battleEngine;

// BTL_A3::06080b5c - Phantom Slashers / Wraith Slashers / Onslaught
void berserk_createPhantomSlashers(s_battleEngine* pThis, u8 level);

// BTL_A3::06096530 - Chain Laser / Prism Laser
s32 berserk_createLaser(s_battleEngine* pThis, u8 type);

// BTL_A3::06099f40 - Cleansing Wave
void berserk_createCleansingWave(s_battleEngine* pThis);

// BTL_A3::06085c3c - Dragon Phoenix
void berserk_createDragonPhoenix(s_battleEngine* pThis);

// BTL_A3::0607df10 - Plasma Vortex
void berserk_createPlasmaVortex(p_workArea pParent, s32 attackType);

// BTL_A3::06091998 - Lightning Storm
void berserk_createLightningStorm(s_battleEngine* pThis);

// BTL_A3::06094f68 - Plasma Swarm
void berserk_createPlasmaSwarm(s_battleEngine* pThis);

// BTL_A3::060928c4 - Berserker Rage
void berserk_createBerserkerRage(s_battleEngine* pThis, s32 attackType, sVec3_FP* pHotpoint);
void berserkerRage_createBolt(p_workArea pThis, sVec3_FP* pSource, sVec3_FP* pTarget, s16 damage, s16 targetIndex, s32 continueFlag, s32 laserDataType, s32 missFlag, s32 attackType);

// BTL_A3::060a3416
struct sHitSparkTask;
sHitSparkTask* createHitSparkTask(s_workAreaCopy* pParent, npcFileDeleter* pFileBundle, const std::vector<sVdp1Quad>* pVdp1Quad, sVec3_FP* pPos, s32 radius, s16 spawnInterval, u16 countdown, const quadColor* pGouraudColors);
p_workArea createParticleCloudTask(s_workAreaCopy* pParent, npcFileDeleter* pFileBundle, const std::vector<sVdp1Quad>* pVdp1Quad, sVec3_FP* pPosition, s32 size, s16 spawnInterval, u16 countdown, const quadColor* pGouraudColors);

// BTL_A3::0608f100 - Laser Storm
void berserk_createLaserStorm(s_battleEngine* pThis);

// BTL_A3::06083b08 - Hunting Scythe
void berserk_createHuntingScythe(s_battleEngine* pThis);

// BTL_A3::0608add8 - Energy Prism
void berserk_createEnergyPrism(s_battleEngine* pThis);

// BTL_A3::0608f3a0 - Vengeance Orbs shield visual
void berserk_createVengeanceOrbsShield(s_battleEngine* pThis);

// BTL_A3::06096f8c - Astral Phantoms shield visual
void berserk_createAstralPhantomsShield(s_battleEngine* pThis);
p_workArea useItem_applyHealing(s_battleEngine* pThis, u8 kind);
p_workArea sGunShotTask_UpdateSub3(p_workArea pParent, struct npcFileDeleter* pBundle, const std::vector<struct sVdp1Quad>* pQuad, sVec3_FP* pPosition, s32 radius, s16 interval, s16 duration);
p_workArea createHealVisualEffect(p_workArea pParent, sSaturnPtr effectData, sVec3_FP* pPosition, s32 radius, s32 numOrbitalPoints, s32 numParticles, s32 param7, s32 finishAttack);
void drawLightningArc(sVec3_FP* pStart, sVec3_FP* pEnd, u32 numSubdivisionsLog2, s32 jitter, u16 color);
