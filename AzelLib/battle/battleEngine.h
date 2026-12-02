#pragma once

struct s_battleEnemy
{
    s8 m0_isActive;
    struct sBattleTargetable* m4_targetable;
    s32 m8_distanceToDragonSquare;
    // size C
};

struct s_battleEngine_3B4
{
    fixedPoint m0_max;
    s32 m4;
    s32 m8;
    s32 mC;
    fixedPoint m10_value;
    s16 m14;
    s8 m16_combo;
};

enum eBattleModes
{
    m0_shootEnemyWithGun = 0,
    m1_useItem = 1,
    m2 = 2,
    m3_shootEnemeyWithHomingLaser = 3, //target enemy?
    m4_useBerserk,
    m5 = 5,
    m6_dragonMoving = 6,
    m7 = 7,
    m8_playAttackCamera = 8,
    m9 = 9,
    mA = 0xA,
    mB_enemyMovingDragon = 0xB,
    mC_commandMenuOpen = 0xC,
    mE_battleIntro = 0xE,
    mF_tutorialTextInput = 0xF,
    m10_position = 0x10,
};

struct s_battleEngine : public s_workAreaTemplateWithArgWithCopy<s_battleEngine, sSaturnPtr>
{
    sVec3_FP mC_battleCenter;
    sVec3_FP m18;
    sVec3_FP m60;
    sVec3_FP m6C_dragonIntegrateStep;
    sVec3_FP m104_dragonPosition;
    struct {
        u32 m1 : 1;
        u32 m2_needToSortEnemiesByDistanceFromDragon : 1;
        u32 m4 : 1;
        u32 m8_showingBattleResultScreen : 1;
        u32 m10 : 1;
        u32 m20_battleIntroRunning : 1;
        u32 m40 : 1;
        u32 m80 : 1;
        u32 m100_attackAnimationFinished : 1;
        u32 m200_suppressBattleInputs : 1;
        u32 m400 : 1;
        u32 m800 : 1;
        u32 m1000 : 1;
        u32 m2000 : 1;
        u32 m4000 : 1;
        u32 m8000 : 1;
        u32 m10000 : 1;
        u32 m20000 : 1;
        u32 m40000 : 1;
        u32 m80000_hideBattleHUD : 1;
        u32 m100000 : 1;
        u32 m200000 : 1;
        u32 m400000 : 1;
        u32 m800000 : 1;
        u32 m1000000_dragonMoving : 1;
        u32 m2000000 : 1;
        u32 m4000000 : 1;
    } m188_flags;
    //u32 m188_flags; // 8: setup lights color for dragon
    s8 m18C_status;
    std::array<s32, 2> m190;
    sVec3_FP m164;
    s16 m184;
    sVec3_FP m1A0_battleAutoScrollDelta; // Z SPD * 0x1a5e0 -> km/h
    sVec3_FP m1AC_battleAutoScrollDeltaBackup;
    s32 m1B8_dragonPitch;
    s32 m1BC_dragonYaw;
    s32 m1C8;
    s32 m1CC;
    fixedPoint m1D0;
    fixedPoint m1D4;
    u16 m1E0_quadrantBitStatus; // 3 groups of 4 bits
    int m1E8[2];
    sMatrix4x3 m1F0;
    sVec3_FP m220_battleVector;
    s8 m22C_dragonCurrentQuadrant; // 1: right, 3: left, (0: bottom, 3: top)? POS_F
    s8 m22D_dragonPreviousQuadrant;
    s8 m22E_dragonMoveDirection; // TURN_F
    u8 m22F_battleRadarLockIcon; // LIMIT
    s8 m230;
    sVec3_FP m234;
    sVec3_FP m240;
    sVec3_FP m24C;
    sVec3_FP m258;
    sVec3_FP m264;
    sVec3_FP m270_enemyAltitude;

    struct s_27C
    {
        sVec3_FP m0_computedValue;
        sVec3_FP mC_initialValue;
        sVec3_FP m18_middle;
        sVec3_FP m24_targetValue;
        sVec3_FP m30;
        sVec3_FP m3C;
        sVec3_FP m48;
        s8 m50;
        sVec3_FP m54;
        fixedPoint m60_currentStep;
        fixedPoint m64_stepSize;
        s16 m68_rate;
        //size: 0x68
    };

    s_27C m27C_dragonMovementInterpolator1;
    s_27C m2E8_dragonMovementInterpolator2;
    sVec2_FP m354_dragonAltitudeMinMax;
    sVec2_FP m35C_cameraAltitudeMinMax;
    std::array<s32, 4> m364_perQuadrantDragonAltitude;
    std::array<s32, 4> m374_perQuadrantEnemyAltitude;
    s16 m384_battleModeDelay;
    s16 m386;
    u16 m388;
    eBattleModes m38C_battleMode;
    s8 m38D_battleSubMode;
    s8 m38E;
    s16 m390;
    s16 m392;
    s16 m394;
    s16 m396;
    s16 m398_currentSelectedEnemy;
    s16 m39C_maxSelectableEnemies;
    eItems m39E_selectedItem;
    u8 m3A0_LaserType; // 0: single, else multi
    eItems m3A2_selectedBerserk;
    std::array<s8, 2> m3A4_prelockMode;
    s8 m3A6_numGunShots;
    s8 m3A7;
    sSaturnPtr m3A8_overlayBattledata;
    sSaturnPtr m3AC;
    s8 m3B0_subBattleId;
    s8 m3B1;
    s8 m3B2_numBattleFormationRunning;
    s_battleEngine_3B4 m3B4;
    struct s_battleEngineSub0* m3CC;
    p_workArea m3D0;
    sVec3_FP* m3D4_pCurrentCameraPosition;
    sVec3_FP* m3D8_pDesiredCameraPosition;
    sVec3_FP m3DC;
    sVec3_FP m3E8;
    sVec3_FP m3F4_cameraPositionWhileShooting;
    sVec3_FP m400;
    sVec3_FP m40C_gunTarget;
    sVec3_FP m418;
    sVec3_FP m424;
    s16 m430;
    u8 m432;
    u8 m433_attackCameraIndex;
    s32 m434;
    s32 m43C;
    fixedPoint m440_battleDirectionAngle;
    fixedPoint m444;
    fixedPoint m448;
    std::array<fixedPoint, 4> m45C_perQuadrantDragonSpeed;
    sVec2_FP m46C_dragon2dSpeed;
    s32 m474_XPReceivedFromBattle;
    s32 m478_dyneReceivedFromBattle;
    s32 m47C_exp;
    std::array<s16, 2> m480;
    std::array<s16, 10> m484;
    s16 m498_numEnemies;
    std::array<s_battleEnemy, 0x80> m49C_enemies;
    u8* mA9C_berzerkCustomModel;
    struct s_vdp1AllocationNode* mAA0_berzerkCustomTexture;
    p_workArea mAA4;
    // size: 0xaa8
};

s32 battleEngine_isPlayerTurnActive();
s32 isBattleAutoScroll();

void battleEngine_setCurrentCameraPositionPointer(sVec3_FP* pData);
void battleEngine_setDesiredCameraPositionPointer(sVec3_FP* pData);
void battleEngine_resetCameraInterpolation();
void battleEngine_restoreCameraDefault();

void battleEngine_SetBattleMode(eBattleModes param);
s32 battleEngine_SetBattleMode16();

void battleEngine_FlagQuadrantForSafety(u8 quadrant);
void battleEngine_FlagQuadrantForDanger(u8 quadrant);
void battleEngine_FlagQuadrantForAttack(u8 quadrant);

void resetNBG1Map(); // TODO: clean
void battleEngine_restoreCameraAfterEnemyAttack();

void battleEngineSub1_UpdateSub2(sVec3_FP* pVec, const sVec3_FP& param2, const sVec3_FP& param3, const sVec3_FP& param4);

bool battleEngine_isBattleIntroFinished();
bool battleEngine_isInputAllowed();
s32 battleEngine_getNumActiveEnemies();

void battleEngine_FlagQuadrantBitForSafety(u16 uParm1);
void battleEngine_FlagQuadrantBitForDanger(u16 uParm1);
void battleEngine_FlagQuadrantBitForAttack(u16 uParm1);

void battleEngine_UpdateSub7Sub1Sub0(fixedPoint* param_1, sVec3_FP& out);
void battleEngine_InitSub2(s_battleEngine* pThis);
void battleEngine_resetBattleCameraPreset();
void battleEngine_restoreCameraDefaultSub0();
void battleGrid_setCameraFov(int fov);
void sEnemyAttackCamera_updateSub0(int param_1);
void syncM68KSoundCPU();

void battleEngine_setupAttackCamera(sVec3_FP* pPos, s32 distance, u8 mode, s16 duration = 0);
void battleEngine_initiateEnemyMoveDragon(s8 direction, s16 agility);
void battleEngine_initiateRetreatMove(s16 agility);

p_workArea createBattleEngineTask(p_workArea, sSaturnPtr battleData);

