// Partial: declarations are added as decompiled units need them.
#pragma once

// RenderWare's skeleton declares its platform layer (defined in Game/win/osw.cpp) in a platform.h, as Android's does;
// that this game has one by that name is unconfirmed
#include <rwcore.h>

RwUInt32 psTimer();
RwImage *psGrabScreen(RwCamera *camera);
void psMouseSetVisibility(RwBool visible);
RwBool psSelectDevice();
RwBool psInstallFileSystem();
RwBool psNativeTextureSupport();
RwMemoryFunctions *psGetMemoryFunctions();
RwBool psInitialize();
void psTerminate();
void psErrorMessage(const RwChar *message);
void psWarningMessage(const RwChar *message);
RwChar psPathGetSeparator();
void psCameraShowRaster(RwCamera *camera);
RwBool psCameraBeginUpdate(RwCamera *pCamera);
RwBool psAlwaysOnTop(RwBool alwaysOnTop);
void psPathnameDestroy(RwChar *buffer);
RwChar *psPathnameCreate(const RwChar *srcBuffer);
// PC only: the names are the asm's labels
void psWindowSetText(const RwChar *text);
void psMouseSetPos(RwV2d *pos);
