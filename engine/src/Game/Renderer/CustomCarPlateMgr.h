#pragma once

#include <rwcore.h>
#include <rpworld.h>

#include "../Core/dma.h"

// The plate designs (plateback1-3), by the region whose plates they are, from Android's DWARF: an anonymous enum in the
// original's CustomCarPlateMgr.h
enum
{
    CARPLATE_DESIGN_DEFAULT = 255, // the current map region's (GetMapRegionPlateDesign)
    CARPLATE_DESIGN_SF = 0,
    CARPLATE_DESIGN_VEGAS,
    CARPLATE_DESIGN_LA,
    CARPLATEMGR_PLATEDESIGN_NUM,
};

// A plate's text (CreatePlateTexture's raster is one row of them) and platecharset's characters: 8 x 16 pixels of 32
// bits, 32 bytes a row. Real names unknown: Android has the literals
#define CARPLATE_NUM_CHARS 8  // real name unknown
#define CARPLATE_CHAR_WIDTH 8  // real name unknown
#define CARPLATE_CHAR_HEIGHT 16  // real name unknown
#define CARPLATE_CHAR_BYTES 32  // real name unknown

class CCustomCarPlateMgr
{
public:
    // libGTASA's DWARF declares this (CustomCarPlateMgr.h:55); no libGTASA unit defines it
    CCustomCarPlateMgr();
private:
    static RwTexture *pCharsetTex;
    static RwTexture *pPlatebackTexTab[CARPLATEMGR_PLATEDESIGN_NUM];
    static uint16 *pPalette1555Tab[CARPLATEMGR_PLATEDESIGN_NUM];

public:
    static bool8 Initialise();
    static void Shutdown();

private:
    static bool8 LoadPlatecharsetDat(const char *pFilename, uint8 *pDstPal, int32 maxNumPalettes, int32 maxNumPalColors);
    static uint8 GetMapRegionPlateDesign();

public:
    static RpMaterial *SetupClump(RpClump *pClump, char *pText, uint8 plateDesign);
    static bool8 SetupClumpAfterVehicleUpgrade(RpClump *pClump, RpMaterial *pCarPlateMaterial, uint8 plateDesign);
    static RpMaterial *SetupMaterialPlateTexture(RpMaterial *pMaterial, char *PlateText, uint8 plateDesign);
    static RwTexture *CreatePlateTexture(char *PlateText, uint8 plateDesign);
    static RpMaterial *SetupMaterialPlatebackTexture(RpMaterial *pMaterial, uint8 plateDesign);
    static bool8 GeneratePlateText(char *pDestBuf, int32 maxNumChars);
    // libGTASA's DWARF declares these two (CustomCarPlateMgr.h:80, public, and :84, private); no libGTASA unit defines
    // them
    static void DebugDrawInternalCamTexture();

private:
    static bool8 DrawPlate(char *);
};
