#include "pedplacement.h"
#include "Ped.h"
#include "../Collision/ColPoint.h"
#include "../Collision/Collision.h"
#include "../Core/World.h"
#include "../Maths/Maths.h"
#include "../ModelInfo/ModelInfo.h"
#include "../Vehicles/Vehicle.h"
#include "../ModelInfo/VehicleModelInfo.h"

static CColPoint aTempPedColPts[MAX_COLLISION_POINTS];

bool CPedPlacement::IsPositionClearForPed(const CVector &vPos, float fRange, int MaxNum,
                                          CEntity **pKindaCollidingObjects, bool8 considerVehicles, bool8 considerPeds,
                                          bool8 considerObjects)
{
    Int16 NumObjectsInRange;

    // -1 picks the default
    if (-1.0f == fRange)
        fRange = 0.75f;
    if (MaxNum == -1)
        MaxNum = 2;

    CWorld::FindObjectsKindaColliding(vPos, fRange, true, &NumObjectsInRange, MaxNum, pKindaCollidingObjects, false,
                                      considerVehicles, considerPeds, considerObjects, false);
    if (NumObjectsInRange == 0)
        return true;

    return false;
}

CEntity *CPedPlacement::IsPositionClearOfCars(const CVector *pCoors)
{
    return CWorld::TestSphereAgainstWorld(*pCoors, 0.25f, NULL, false, true, false, false, false, false);
}

bool CPedPlacement::FindZCoorForPed(CVector *pCoors)
{
    CColPoint TestColPoint;
    CEntity *TestEntity;
    CVector vecLineStart, vecLineEnd;
    // both start at -100 here: PC sets them before the first probe. vecLineEnd is unused: libGTASA's DWARF declares
    // it, with no location
    float Z1 = -100.0f, Z2 = -100.0f, MaxZ;

    vecLineStart = *pCoors + CVector(0.0f, 0.0f, 0.5f);

    if (CWorld::ProcessVerticalLine(vecLineStart, pCoors->z - 100.0f, TestColPoint, TestEntity, true, true, false,
                                    false, true, false, NULL))
        Z1 = TestColPoint.GetPosition().z;

    // a second probe just beside the first; the ped stands on the higher hit
    vecLineStart.x += 0.1f;
    vecLineStart.y += 0.1f;

    if (CWorld::ProcessVerticalLine(vecLineStart, pCoors->z - 100.0f, TestColPoint, TestEntity, true, true, false,
                                    false, true, false, NULL))
        Z2 = TestColPoint.GetPosition().z;

    // MAX, not CMaths::Max: libGTASA's DWARF has no inlined call here, and row 143 has the vmax at one column (9)
    MaxZ = MAX(Z1, Z2);

    if (MaxZ > -99.0f)
    {
        pCoors->z = MaxZ + 1.0f;
        return true;
    }

    return false;
}

CEntity *CPedPlacement::IsPositionClearOfCars(const CPed *pPed)
{
    CEntity *p =
        CWorld::TestSphereAgainstWorld(pPed->GetPosition(), 0.25f, NULL, false, true, false, false, false, false);
    if (p)
    {
        CVehicle *pVehicle = (CVehicle *)p;

        // the sphere test is enough for an ordinary car; anything else, or a big car, must also really collide with
        // the ped's col model
        if (pVehicle->GetVehicleType() != VEHICLE_TYPE_CAR)
        {
            if (CCollision::ProcessColModels(pPed->GetMatrix(), CModelInfo::GetColModel(pPed->GetModelIndex()),
                                             pVehicle->GetMatrix(), CModelInfo::GetColModel(pVehicle->GetModelIndex()),
                                             aTempPedColPts, NULL, NULL, false) == 0)
                return NULL;
            else
                return p;
        }
        else if (pVehicle->m_nVehicleFlags.bIsBig)
        {
            if (CCollision::ProcessColModels(pPed->GetMatrix(), CModelInfo::GetColModel(pPed->GetModelIndex()),
                                             pVehicle->GetMatrix(), CModelInfo::GetColModel(pVehicle->GetModelIndex()),
                                             aTempPedColPts, NULL, NULL, false) == 0)
                return NULL;
            else
                return p;
        }
        return p;
    }

    return NULL;
}
