// Partial: declarations are added as decompiled units need them.
#pragma once

#include "AEAudioEntity.h"
#include "AEBasicDefinitions.h"
#include "../Core/dma.h"

class CAESound;
class CVector;

class CAEExplosionAudioEntity : public CAEAudioEntity
{
    Int8 m_nLastExplosionFrequencyIndex;
public:
    CAEExplosionAudioEntity() { m_nLastExplosionFrequencyIndex = 0; }
    ~CAEExplosionAudioEntity() {}
    static void StaticInitialise();
    void AddAudioEvent(tAudioEvent AudioEvent, CVector &vPosition, float fVolumeOffsetdB);
    virtual void UpdateParameters(CAESound *pSound, Int16 PlayTime);
};
