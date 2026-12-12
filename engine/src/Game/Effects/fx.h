// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include "fxList.h"
#include "../Core/dma.h"
#include "../Maths/Vector.h"

class CEntity;
class CVehicle;
class FxSystem_c;

enum FxQuality_e
{
    FX_QUALITY_LOW,
    FX_QUALITY_MEDIUM,
    FX_QUALITY_HIGH,
    FX_QUALITY_VERY_HIGH,
};

// Fx_c's distances from the camera: no effect is made beyond FX_CULL_DIST, or beyond FX_FAR_CULL_DIST for sparks and
// bullet impacts (sparks at half the rate beyond FX_SPARKS_HALF_RATE_DIST). A wheel's effects are made every fourth
// frame beyond FX_WHEEL_FAR_DIST and every other one beyond FX_WHEEL_NEAR_DIST (or for another vehicle than the
// player's). Real names unknown: Android has the literals
#define FX_CULL_DIST 25.0f  // real name unknown
#define FX_FAR_CULL_DIST 150.0f  // real name unknown
#define FX_SPARKS_HALF_RATE_DIST 15.0f  // real name unknown
#define FX_WHEEL_FAR_DIST 20.0f  // real name unknown
#define FX_WHEEL_NEAR_DIST 8.0f  // real name unknown
// AddBlood's pools of blood: how long (in ms, plus up to 4095) a small and a big one stay. Real names unknown
#define FX_BLOOD_POOL_SMALL_TIME 2000  // real name unknown
#define FX_BLOOD_POOL_BIG_TIME 8000  // real name unknown

class FxEntitySystem_c : public ListItem_c
{
public:
    FxSystem_c *pFxSys;
    CEntity *pEntity;
};

class Fx_c
{
public:
    FxSystem_c *m_fxSysBlood;
    FxSystem_c *m_fxSysBoatSplash;
    FxSystem_c *m_fxSysBubble;
    FxSystem_c *m_fxSysDebris;
    FxSystem_c *m_fxSysSmoke;
    FxSystem_c *m_fxSysGunshell;
    FxSystem_c *m_fxSysSand;
    FxSystem_c *m_fxSysSand2;
    FxSystem_c *m_fxSysSmokeHuge;
    FxSystem_c *m_fxSysSmoke2;  // 0x24
    FxSystem_c *m_fxSysSpark;
    FxSystem_c *m_fxSysSpark2;
    FxSystem_c *m_fxSysSplash;
    FxSystem_c *m_fxSysWake;
    FxSystem_c *m_fxSysWaterSplash;
    FxSystem_c *m_fxSysWheelDirt;
    FxSystem_c *m_fxSysGlass;
    List_c m_entityFxList;
private:
    int32 m_randomizer;
    FxQuality_e m_fxQuality;
public:
    Fx_c();
    ~Fx_c();
    bool8 Init();
    void Exit();
    void Update(RwCamera *camPtr, float deltaTime);
    void Render(RwCamera *camPtr, bool8 doHeatHaze);
    void Reset();
    void AddBlood(CVector &pos, CVector &dir, int32 num, float lightMult);
    void AddWood(CVector &pos, CVector &dir, int32 num, float lightMult);
    void AddSparks(CVector &pos, CVector &dir, float speed, int32 num, CVector vecMoveSpeed, bool8 useGravity,
                   float sparkSpread, float lifeMult);
    void AddTyreBurst(CVector &pos, CVector &dir);
    void AddBulletImpact(CVector &pos, CVector &dir, int32 surfaceId, int32 num, float lightMult);
    void AddPunchImpact(CVector &pos, CVector &dir, int32 num);
    void AddDebris(CVector &pos, RwRGBA &col, float sizeScale, int32 num);
    void AddGlass(CVector &pos, RwRGBA &col, float sizeScale, int32 num);
    void AddWheelSpray(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, bool8 bInWater, float lightMult);
    void AddWheelGrass(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult);
    void AddWheelGravel(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult);
    void AddWheelMud(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult);
    void AddWheelSand(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult);
    void AddWheelDust(CVehicle *pVeh, CVector pos, bool8 bWheelsSpinning, float lightMult);
    void TriggerWaterHydrant(CVector &pos);
    void TriggerGunshot(CEntity *pEntity, CVector &pos, CVector &dir, bool bDoFlash);
    void TriggerTankFire(CVector &pos, CVector &dir);
    void TriggerWaterSplash(CVector &pos);
    void TriggerBulletSplash(CVector &pos);
    void TriggerFootSplash(CVector &pos);
    void CreateEntityFx(CEntity *pEntity, char *bpName, RwV3d *offsetPos, RwMatrix *parentMat);
    void DestroyEntityFx(CEntity *pEntity);
    void CreateMatFromVec(RwMatrix *resMat, CVector *pos, CVector *dir);
    void SetFxQuality(FxQuality_e fxQuality);
    FxQuality_e GetFxQuality();
private:
    void InitStaticSystems();
    void ExitStaticSystems();
    void InitEntitySystems();
    void ExitEntitySystems();
};

// defined in fx.cpp
extern Fx_c g_fx;
