// Partial: declarations are added as decompiled units need them.
#pragma once

#include <rwcore.h>
#include <rpworld.h>
#include "MBR/CustomBuildingDNPipeline.h"

class CCustomBuildingRenderer
{
public:
    CCustomBuildingRenderer();
    ~CCustomBuildingRenderer();
    static RwBool IsCBPCPipelineAttached(RpAtomic *pAtomic);
    static RpAtomic *AtomicSetup(RpAtomic *pAtomic);
    static RwBool Initialise();
    static RwBool PluginAttach();
    static void Shutdown();
    static void Update();
    static void SetDayNightBalanceParam(float b) { CCustomBuildingDNPipeline::SetDNBalanceParam(b); }
    static float GetDayNightBalanceParam() { return CCustomBuildingDNPipeline::GetDNBalanceParam(); }
private:
    static void UpdateDayNightBalanceParam();
};

inline float cbrGetDayNightBalanceParam()
{
    return CCustomBuildingRenderer::GetDayNightBalanceParam();
}

inline void cbrSetDayNightBalanceParam(float b)
{
    CCustomBuildingRenderer::SetDayNightBalanceParam(b);
}
