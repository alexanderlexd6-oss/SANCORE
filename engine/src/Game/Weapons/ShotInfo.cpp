#include "ShotInfo.h"
#include "Weapon.h"
#include "../Audio/AudioEngine.h"
#include "../Audio/PC/GameAudioEvents.h"
#include "../Core/Fire.h"
#include "../Core/General.h"
#include "../Core/Timer.h"
#include "../Core/World.h"
#include "../Core/player.h"
#include "../Maths/Maths.h"
#include "../Maths/Vector2D.h"
#include "../Peds/Ped.h"
#include "../Peds/PedIntelligence.h"
#include "../Peds/PlayerPed.h"

static CShotInfo gaShotInfo[MAX_SHOTS];
float CShotInfo::ms_afRandTable[NUM_SHOT_RAND_VALUES];

void CShotInfo::Initialise()
{
    int32 i;

    for (i = 0; i < MAX_SHOTS; i++)
    {
        gaShotInfo[i].m_bShotActive = false;
        gaShotInfo[i].m_bSprayPaintDone = false;
        gaShotInfo[i].m_eShotType = WEAPONTYPE_PISTOL;
        gaShotInfo[i].m_vecShotPosition = CVector(0.0f, 0.0f, 0.0f);
        gaShotInfo[i].m_vecShotVelocity = CVector(0.0f, 0.0f, 0.0f);
        gaShotInfo[i].m_fShotRadius = 1.0f;
        gaShotInfo[i].m_pEntShotOwner = NULL;
        gaShotInfo[i].m_fTimeExpires = 0.0f;
    }

    float fRandValue = -0.05f;
    for (i = 0; i < NUM_SHOT_RAND_VALUES; i++)
    {
        ms_afRandTable[i] = fRandValue;
        fRandValue += 0.005f;
    }
}

void CShotInfo::Shutdown()
{
}

bool CShotInfo::AddShot(CEntity *pEntShotOwner, eWeaponType eShotType, CVector vecInitialPosition,
                        CVector vecTargetPosition)
{
    int32 i = 0;
    int32 nRandTableIndex;
    CWeaponInfo *pWeaponInfo = CWeaponInfo::GetWeaponInfo(eShotType, WEAPONSKILL_STD);

    while (gaShotInfo[i].m_bShotActive && i < MAX_SHOTS)
    {
        i++;
    }

    if (i == MAX_SHOTS)
        return false;

    gaShotInfo[i].m_bShotActive = true;
    gaShotInfo[i].m_bSprayPaintDone = false;
    gaShotInfo[i].m_eShotType = eShotType;
    gaShotInfo[i].m_vecShotPosition = vecInitialPosition;

    gaShotInfo[i].m_vecShotVelocity = vecTargetPosition - vecInitialPosition;

    gaShotInfo[i].m_fShotRadius = pWeaponInfo->GetWeaponRadius();

    if (pWeaponInfo->GetWeaponSpread() != 0.0f)
    {
        nRandTableIndex = CGeneral::GetRandomNumber() % NUM_SHOT_RAND_VALUES;
        gaShotInfo[i].m_vecShotVelocity.x += ms_afRandTable[nRandTableIndex] * pWeaponInfo->GetWeaponSpread();
        nRandTableIndex = CGeneral::GetRandomNumber() % NUM_SHOT_RAND_VALUES;
        gaShotInfo[i].m_vecShotVelocity.y += ms_afRandTable[nRandTableIndex] * pWeaponInfo->GetWeaponSpread();
        nRandTableIndex = CGeneral::GetRandomNumber() % NUM_SHOT_RAND_VALUES;
        gaShotInfo[i].m_vecShotVelocity.z += ms_afRandTable[nRandTableIndex];
    }

    gaShotInfo[i].m_vecShotVelocity.Normalise();

    if (pWeaponInfo->GetWeaponFlags() & WEAPONINFO_RANDSPEED)
    {
        nRandTableIndex = CGeneral::GetRandomNumber() % NUM_SHOT_RAND_VALUES;
        gaShotInfo[i].m_vecShotVelocity *= pWeaponInfo->GetWeaponSpeed() + ms_afRandTable[nRandTableIndex];
    }
    else
        gaShotInfo[i].m_vecShotVelocity *= pWeaponInfo->GetWeaponSpeed();

    gaShotInfo[i].m_pEntShotOwner = pEntShotOwner;
    gaShotInfo[i].m_fTimeExpires = (int32)(pWeaponInfo->GetWeaponLifeSpan() + CTimer::GetTimeInMilliseconds());

    return true;
}

void CShotInfo::Update()
{
    CWeaponInfo *pWeaponInfo;
    CShotInfo *pShotInfo;
    int32 i, nNumNearbyPeds;

    for (i = 0; i < MAX_SHOTS; i++)
    {
        pShotInfo = &gaShotInfo[i];

        if (pShotInfo->m_pEntShotOwner && pShotInfo->m_pEntShotOwner->GetType() == ENTITY_TYPE_PED &&
            !((CPed *)pShotInfo->m_pEntShotOwner)->IsPointerValid())
            pShotInfo->m_pEntShotOwner = NULL;

        if (!pShotInfo->m_bShotActive)
            continue;

        pWeaponInfo = CWeaponInfo::GetWeaponInfo(pShotInfo->m_eShotType, WEAPONSKILL_STD);
        int32 nFlags = pWeaponInfo->GetWeaponFlags();

        if (pShotInfo->m_fTimeExpires < CTimer::GetTimeInMilliseconds())
            pShotInfo->m_bShotActive = false;

        if (nFlags & WEAPONINFO_SLOWSDOWN)
            pShotInfo->m_vecShotVelocity *= CMaths::Pow(SHOT_SLOW_DOWN_RATE, CTimer::ms_fTimeStep);

        if (nFlags & WEAPONINFO_EXPANDS)
            pShotInfo->m_fShotRadius += CTimer::ms_fTimeStep * SHOT_EXPAND_RATE;

        pShotInfo->m_vecShotPosition += pShotInfo->m_vecShotVelocity * CTimer::ms_fTimeStep;

        if (pShotInfo->m_pEntShotOwner)
        {
            float fRadSqr;
            CPed *pThisPed;
            CVector vecPedPos;

            fRadSqr = pShotInfo->m_fShotRadius;
            if (fRadSqr < 1.0f)
                fRadSqr = 1.0f;

            nNumNearbyPeds = CEntityScanner::MAX_NUM_ENTITIES;
            CEntity **ppNearbyPeds = ((CPed *)pShotInfo->m_pEntShotOwner)->GetPedIntelligence()->GetNearbyPeds();

            while (nNumNearbyPeds > 0)
            {
                pThisPed = (CPed *)ppNearbyPeds[nNumNearbyPeds];
                nNumNearbyPeds--;

                if (!pThisPed || !pThisPed->IsPointerValid() || pThisPed->m_nPedFlags.bInVehicle)
                    continue;

                vecPedPos = pThisPed->GetPosition() - pShotInfo->m_vecShotPosition;

                if (!pThisPed->m_nPhysicalFlags.bNotDamagedByFlames && pThisPed->IsPedInControl() &&
                    vecPedPos.MagnitudeSqr() < fRadSqr)
                {
                    if (pShotInfo->m_eShotType == WEAPONTYPE_SPRAYCAN ||
                        pShotInfo->m_eShotType == WEAPONTYPE_EXTINGUISHER)
                    {
                        if (!pShotInfo->m_bSprayPaintDone)
                        {
                            CVector2D vec2dPedDist =
                                pShotInfo->m_pEntShotOwner->GetPosition() - pThisPed->GetPosition();
                            int32 dir = pThisPed->GetLocalDirection(vec2dPedDist);
                            CWeapon::GenerateDamageEvent(pThisPed, pShotInfo->m_pEntShotOwner, pShotInfo->m_eShotType,
                                                         pWeaponInfo->m_nDamage, PED_SPHERE_CHEST, dir);
                            pShotInfo->m_bSprayPaintDone = true;
                        }
                    }
                    else
                        gFireManager.StartFire(pThisPed, pShotInfo->m_pEntShotOwner, FIRE_DEFAULT_SIZE, 1,
                                               FIRE_ENTITY_BURN_TIME, FIRE_DEFAULT_GENERATIONS);
                }
            }
        }

        if (pShotInfo->m_eShotType == WEAPONTYPE_SPRAYCAN)
        {
            if (!pShotInfo->m_bSprayPaintDone)
            {
                CVector vecHitNormal;
                int SprayResult =
                    CWorld::SprayPaintWorld(pShotInfo->m_vecShotPosition, vecHitNormal, pShotInfo->m_fShotRadius, true);
                if (SprayResult)
                {
                    pShotInfo->m_bSprayPaintDone = true;
                    float fVelTowardTag = DotProduct(pShotInfo->m_vecShotVelocity, vecHitNormal);
                    pShotInfo->m_vecShotVelocity -= fVelTowardTag * vecHitNormal;
                    pShotInfo->m_vecShotVelocity *= 2.0f;
                    if (SprayResult == 2 && (CPlayerPed *)pShotInfo->m_pEntShotOwner == FindPlayerPed())
                        AudioEngine.ReportFrontendAudioEvent(AUDIO_EVENT_FRONTEND_PART_MISSION_COMPLETE, 0.0f, 1.0f);
                }
            }
        }
        else if (pShotInfo->m_eShotType == WEAPONTYPE_EXTINGUISHER)
        {
            if (!pShotInfo->m_bSprayPaintDone &&
                gFireManager.ExtinguishPointWithWater(pShotInfo->m_vecShotPosition, pShotInfo->m_fShotRadius, 2.0f))
                pShotInfo->m_bSprayPaintDone = true;
        }
        else
        {
            if (((CTimer::m_FrameCounter + i) & 3) == 0)
                CWorld::SetCarsOnFire(pShotInfo->m_vecShotPosition.x, pShotInfo->m_vecShotPosition.y,
                                      pShotInfo->m_vecShotPosition.z, 4.0f, pShotInfo->m_pEntShotOwner);
            CWorld::SetWorldOnFire(pShotInfo->m_vecShotPosition.x, pShotInfo->m_vecShotPosition.y,
                                   pShotInfo->m_vecShotPosition.z, 0.1f, pShotInfo->m_pEntShotOwner);
        }
    }
}

Bool8 CShotInfo::GetPositionOfPossibleFlame(UInt8 ShotIndex, CVector &vecFlamePosition)
{
    vecFlamePosition = CVector(0.0f, 0.0f, 0.0f);

    if (gaShotInfo[ShotIndex].m_bShotActive)
    {
        if (gaShotInfo[ShotIndex].m_eShotType == WEAPONTYPE_FLAMETHROWER)
        {
            vecFlamePosition = gaShotInfo[ShotIndex].m_vecShotPosition;
            return true;
        }
    }

    return false;
}
