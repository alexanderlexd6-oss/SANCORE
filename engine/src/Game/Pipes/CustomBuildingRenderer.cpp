#include "CustomBuildingRenderer.h"
#include "MBR/CustomBuildingPipeline.h"
#include "../Core/Clock.h"
#include "../RwStuff/PipelinePlugin.h"
#if defined(GTA_FIXES)
#include <rpskin.h>
#endif

CCustomBuildingRenderer::CCustomBuildingRenderer()
{
}

CCustomBuildingRenderer::~CCustomBuildingRenderer()
{
}

RwBool CCustomBuildingRenderer::Initialise()
{
    if (!CCustomBuildingPipeline::CreatePipe())
        return FALSE;

    if (!CCustomBuildingDNPipeline::CreatePipe())
        return FALSE;

    return TRUE;
}

void CCustomBuildingRenderer::Shutdown()
{
    CCustomBuildingPipeline::DestroyPipe();
    CCustomBuildingDNPipeline::DestroyPipe();
}

RwBool CCustomBuildingRenderer::PluginAttach()
{
    if (!CCustomBuildingDNPipeline::ExtraVertColourPluginAttach())
        return FALSE;

    return TRUE;
}

RpAtomic *CCustomBuildingRenderer::AtomicSetup(RpAtomic *pAtomic)
{
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

#if defined(GTA_FIXES)
    // Fix from SilentPatch (MIT, by Silent): a skinned atomic keeps its skin pipeline. A clump model whose geometry has
    // night vertex colours, as the parachute's has, was given the day-night building pipeline below in place of the
    // skin one, which draws the mesh unskinned, so the parachute never showed its animations
    RxPipeline *pPipeline;
    RpAtomicGetPipeline(pAtomic, &pPipeline);
    if (pPipeline && pPipeline->pluginId == rwID_SKINPLUGIN && CCustomBuildingDNPipeline::GetExtraVertColourPtr(pGeom) &&
        pGeom->preLitLum)
        return pAtomic;
#endif

    // PC has no test of the geometry's prelit flags here, only the extra vertex colours
    if (CCustomBuildingDNPipeline::GetExtraVertColourPtr(pGeom) && pGeom->preLitLum)
        return CCustomBuildingDNPipeline::CustomPipeAtomicSetup(pAtomic);

    return CCustomBuildingPipeline::CustomPipeAtomicSetup(pAtomic);
}

RwBool CCustomBuildingRenderer::IsCBPCPipelineAttached(RpAtomic *pAtomic)
{
    const uint32 pipelineID = GetPipelineID(pAtomic);
    RpGeometry *pGeom = RpAtomicGetGeometry(pAtomic);

    if (pipelineID == CUSTOM_BUILDING_PIPE_ID || pipelineID == CUSTOM_BUILDING_DN_PIPE_ID)
        return TRUE;

    if (CCustomBuildingDNPipeline::GetExtraVertColourPtr(pGeom) && pGeom->preLitLum)
        return TRUE;

    return FALSE;
}

void CCustomBuildingRenderer::UpdateDayNightBalanceParam()
{
    float fBDN = 0.0f;
    const float minutes = CClock::GetMinutesSinceMidnight();

    // 1 is night and 0 day: night until 6:00, fading to day by 7:00, day until 20:00, fading to night by 21:00
    if (minutes < 360.0f)
        fBDN = 1.0f;
    else if (minutes < 420.0f)
        fBDN = (420.0f - minutes) / 60.0f;
    else if (minutes < 1200.0f)
        fBDN = 0.0f;
    else if (minutes < 1260.0f)
        fBDN = 1.0f - (1260.0f - minutes) / 60.0f;
    else
        fBDN = 1.0f;

    SetDayNightBalanceParam(fBDN);
}

void CCustomBuildingRenderer::Update()
{
    UpdateDayNightBalanceParam();
    UpdateDNWorkingIndex(0);
}
