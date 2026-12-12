// Partial: declarations are added as decompiled units need them.
#pragma once

#include "../Core/dma.h"
#include "../Collision/ColData.h"
#include <rwcore.h>

class CVector;
class CVector2D;
class CObject;
struct CWaterQuad;
struct CWaterTriangle;
struct CWaterVertex;

enum eBeachToy
{
    BEACHTOY_BEACHBALL = 1,
    BEACHTOY_LOUNGE_WOOD_UP,
    BEACHTOY_LOUNGE_TOWEL_UP,
    BEACHTOY_LOUNGE_WOOD_DN,
    BEACHTOY_LOUNGE_ANY,
    BEACHTOY_LOTION,
    BEACHTOY_BEACHTOWEL01,
    BEACHTOY_BEACHTOWEL02,
    BEACHTOY_BEACHTOWEL03,
    BEACHTOY_BEACHTOWEL04,
    BEACHTOY_BEACHTOWEL_ANY,
};

// The water's texture layers (the _OneLayer renderers' WaterLayer)
enum
{
    WATERLAYER_MAIN,
    WATERLAYER_SECOND,
    WATERLAYER_HIGHLIGHT,
};

struct CWaterTriangle
{
    Int16 Index1;
    Int16 Index2;
    Int16 Index3;
    Int16 bToBeRendered : 1;
    Int16 bInvisible : 1;
    Int16 bLimitedDepth : 1;
};

struct CWaterQuad
{
    Int16 Index1;
    Int16 Index2;
    Int16 Index3;
    Int16 Index4;
    Int16 bToBeRendered : 1;
    Int16 bInvisible : 1;
    Int16 bLimitedDepth : 1;
};

class CRenPar
{
public:
    CRenPar() {}
    CRenPar(float Z, float Big, float Small, float FlowX, float FlowY)
    {
        m_Z = Z;
        m_BigWaves = Big;
        m_SmallWaves = Small;
        // no casts: libGTASA's WaterLevel.h:112/113 (:20/:22/:28) are this text's columns exactly
        m_FlowX = FlowX * 64.0f;
        m_FlowY = FlowY * 64.0f;
    }
    CRenPar(float Z, float Big, float Small, Int8 FlowX, Int8 FlowY)
    {
        m_Z = Z;
        m_BigWaves = Big;
        m_SmallWaves = Small;
        m_FlowX = FlowX;
        m_FlowY = FlowY;
    }

    static CRenPar Interpolate(CRenPar Par1, CRenPar Par2, float I)
    {
        return CRenPar(Par1.m_Z * (1.0f - I) + Par2.m_Z * I, Par1.m_BigWaves * (1.0f - I) + Par2.m_BigWaves * I,
                       Par1.m_SmallWaves * (1.0f - I) + Par2.m_SmallWaves * I, (Int8)0, (Int8)0);
    }

    static CRenPar InterpolateAll(CRenPar Par1, CRenPar Par2, float I)
    {
        // libGTASA's columns (WaterLevel.h 138-142, inlined in FixVertexOnToLine) give each argument in brackets on a
        // line of its own, and each product as Par.m * factor
        return CRenPar((Par1.m_Z * (1.0f - I) + Par2.m_Z * I),
                       (Par1.m_BigWaves * (1.0f - I) + Par2.m_BigWaves * I),
                       (Par1.m_SmallWaves * (1.0f - I) + Par2.m_SmallWaves * I),
                       (Int8)(Par1.m_FlowX * (1.0f - I) + Par2.m_FlowX * I),
                       (Int8)(Par1.m_FlowY * (1.0f - I) + Par2.m_FlowY * I));
    }

    void SetOutSideWorldValues()
    {
        m_Z = 0.0f;
        m_BigWaves = 1.0f;
        m_SmallWaves = 0.0f;
        m_FlowX = m_FlowY = 0;
    }

    float GetBigWaves() { return m_BigWaves; }
    float GetSmallWaves() { return m_SmallWaves; }
    float GetFlowX() { return m_FlowX * (1.0f / 64.0f); }
    float GetFlowY() { return m_FlowY * (1.0f / 64.0f); }

    float m_Z;
    float m_BigWaves, m_SmallWaves;
    Int8 m_FlowX, m_FlowY;
};

struct CWaterVertex
{
    Int16 m_X;
    Int16 m_Y;
    CRenPar m_P;
};

// What an entry of m_QuadsAndTrianglesInEachBlock or m_QuadsAndTrianglesList holds (its top two bits; the other 14
// are the index): nothing, a quad, a triangle, or (only in m_QuadsAndTrianglesInEachBlock) the index of the block's
// zero-terminated run in m_QuadsAndTrianglesList
enum
{
    QUADSTRIS_EMPTY,
    QUADSTRIS_QUAD,
    QUADSTRIS_TRI,
    QUADSTRIS_INDEX,
};
// an entry's type above this bit, and its index below it. Real names unknown: Android has the literals
#define QUADSTRIS_TYPE_SHIFT 14  // real name unknown
#define QUADSTRIS_INDEX_MASK 0x3fff  // real name unknown

// the water's grid: NUM_WATER_BLOCKS_X x NUM_WATER_BLOCKS_Y blocks of WATER_BLOCK_SIZE units each way, from
// -WATER_WORLD_EDGE to WATER_WORLD_EDGE (the vertices are clamped to it; the float form the code writes is World.h's
// WORLD_HALF_SIZE). Real names unknown: Android has the literals
#define NUM_WATER_BLOCKS_X 12  // real name unknown
#define NUM_WATER_BLOCKS_Y 12  // real name unknown
#define WATER_BLOCK_SIZE 500  // real name unknown
#define WATER_BLOCK_SIZE_F 500.0f  // real name unknown
#define WATER_WORLD_EDGE 3000  // real name unknown: WORLD_HALF_SIZE (World.h) as an integer
// CWaterLevel's arrays: the water.dat triangles, quads and their vertices, the blocks' shared list of quads and
// triangles, the blocks outside the world drawn this frame, and the water fog's patches. Real names unknown: Android has
// the literals
#define NUM_WATER_TRIANGLES 6  // real name unknown
#define NUM_WATER_QUADS 301  // real name unknown
#define NUM_WATER_VERTICES 1021  // real name unknown
#define WATER_QUADSTRIS_LIST_SIZE 700  // real name unknown
#define MAX_WATER_BLOCKS_OUTSIDE_WORLD 70  // real name unknown
#define MAX_WATER_FOG 70  // real name unknown
// the sea bed is drawn this far below 0 (water above World.h's WORLD_INTERIOR_MIN_Z is an interior's). Real name
// unknown: Android has the literal
#define WATER_SEABED_DEPTH 70.0f  // real name unknown
// with bSplitBigPolys, a flat water polygon wider or longer than this is drawn as two halves. Real name unknown:
// Android has the literal
#define WATER_MAX_POLY_SIZE 168  // real name unknown
// CreateBeachToy's toys are temporary objects that last this long (in milliseconds, 12 hours). Real name unknown:
// Android has the literal
#define BEACH_TOY_LIFETIME 43200000  // real name unknown

class CWaterLevel
{
public:
    static Int32 m_nNumOfWaterTriangles;
    static Int32 m_nNumOfWaterQuads;
    static Int32 m_nNumOfWaterVertices;
    static CWaterTriangle m_aTriangles[NUM_WATER_TRIANGLES];
    static CWaterQuad m_aQuads[NUM_WATER_QUADS];
    static CWaterVertex m_aVertices[NUM_WATER_VERTICES];
    static UInt16 m_QuadsAndTrianglesInEachBlock[NUM_WATER_BLOCKS_X][NUM_WATER_BLOCKS_Y];
    static UInt16 m_QuadsAndTrianglesList[WATER_QUADSTRIS_LIST_SIZE];
    static Int32 m_ElementsOnQuadsAndTrianglesList;
    static Int32 m_NumBlocksOutsideWorldToBeRendered;
    static Int16 m_BlocksToBeRenderedOutsideWorldX[MAX_WATER_BLOCKS_OUTSIDE_WORLD];
    static Int16 m_BlocksToBeRenderedOutsideWorldY[MAX_WATER_BLOCKS_OUTSIDE_WORLD];
    static float m_CurrentFlowX;
    static float m_CurrentFlowY;
    static float m_CurrentDesiredFlowX;
    static float m_CurrentDesiredFlowY;
    static Int32 m_nWaterConfiguration;
    static UInt32 m_nWaterTimeOffset;
    static bool m_bWaterFog;
    static bool m_bWaterFogScript;
    static Int32 m_WaterFogHourOfDayStart;
    static Int32 m_WaterFogHourOfDayEnd;
    static Int32 m_WaterFogDensity;
    static float m_fWaterFogHeight;
    // Android's are CRGBAs, but PC's hold their colours as static data, which CRGBA's out-of-line constructor can't give
    static RwRGBA m_WaterFogCol;
    static RwRGBA m_WaterFogInsideCol;
    static float m_fWaterFogInsideFadeSpeed;
    struct waterFog
    {
        Int16 minX[MAX_WATER_FOG];
        Int16 minY[MAX_WATER_FOG];
        Int16 maxX[MAX_WATER_FOG];
        Int16 maxY[MAX_WATER_FOG];
        float z[MAX_WATER_FOG];
    };
    static CWaterLevel::waterFog ms_WaterFog;
    static void WaterLevelInitialise();
    // libGTASA's DWARF declares this (WaterLevel.h:285); no libGTASA unit defines it: a payment (#3499)
    static void FixBadVertexSeams();
    static void FixVertexOnToLine(CWaterVertex *pVertex, CWaterVertex *pLineVertex1, CWaterVertex *pLineVertex2,
                                  float *pTotalChange);
    static void FillQuadsAndTrianglesList();
    static void AddToQuadsAndTrianglesList(Int32 BlockX, Int32 BlockY, Int32 Element, UInt32 Type);
    static void MarkQuadsAndPolysToBeRendered(Int32 BlockX, Int32 BlockY, bool bInInterior);
    static void Shutdown();
    static void AddWaterLevelTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3,
                                      Int32 Y3, CRenPar P3, UInt32 Flags);
    static void AddWaterLevelQuad(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3, Int32 Y3,
                                  CRenPar P3, Int32 X4, Int32 Y4, CRenPar P4, UInt32 Flags);
    static Int32 AddWaterLevelVertex(Int32 X, Int32 Y, CRenPar P);
    static void AddWaveToResult(float x, float y, float *pWaterZ, float BigWavesAmpl, float SmallWavesAmpl,
                                CVector *pNormal);
    static void AddWaveToResult(Int32 x, Int32 y, float *pWaterZ, float BigWavesAmpl, float SmallWavesAmpl);
    static bool GetWaterLevel(float x, float y, float z, float *pWaterZ, bool bForceResult, CVector *pNormal);
    static bool GetWaterLevelNoWaves(float x, float y, float z, float *pWaterZ, float *pBigWaves, float *pSmallWaves);
    static bool TestQuadToGetWaterLevel(CWaterQuad *pQuad, float x, float y, float z, float *pWaterZ, float *pBigWaves,
                                        float *pSmallWaves);
    static bool TestTriangleToGetWaterLevel(CWaterTriangle *pTriangle, float x, float y, float z, float *pWaterZ,
                                            float *pBigWaves, float *pSmallWaves);
    static bool TestLineAgainstWater(CVector StartCoors, CVector EndCoors, CVector *pPenetrationPoint);
    static void PreRenderWater();
    static void RenderSeaBedSegment(Int32 BlockX, Int32 BlockY, float MinX, float MaxX, float MinY, float MaxY);
    static void RenderDetailedSeaBedSegment(Int32 BlockX, Int32 BlockY, float MinX, float MaxX, float MinY, float MaxY);
    static void RenderWater();
    static void BlockHit(Int32 BlockX, Int32 BlockY);
    static void ScanThroughBlocks();
    static void CalculateWavesForCoordinate(Int32 X, Int32 Y, float BigWavesAmpl, float SmallWavesAmpl,
                                            float *pResultHeight, float *pResultShading, float *pResultHighLight,
                                            CVector *pNormal);
    static void CalculateWavesOnlyForCoordinate(Int32 X, Int32 Y, float BigWavesAmpl, float SmallWavesAmpl,
                                                float *pResultHeight);
    static void RenderHighDetailWaterTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3,
                                              Int32 Y3, CRenPar P3);
    static void RenderHighDetailWaterTriangle_OneLayer(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2,
                                                       Int32 X3, Int32 Y3, CRenPar P3, Int32 WaterLayer,
                                                       Int32 PolysNeeded, Int32 VerticesNeeded, Int32 SizeInPolys);
    static void RenderFlatWaterTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3,
                                        Int32 Y3, CRenPar P3);
    static void RenderFlatWaterTriangle_OneLayer(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2,
                                                 Int32 X3, Int32 Y3, CRenPar P3, Int32 WaterLayer);
    static void RenderHighDetailWaterRectangle(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2,
                                               CRenPar P3, CRenPar P4);
    static void RenderHighDetailWaterRectangle_OneLayer(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1,
                                                        CRenPar P2, CRenPar P3, CRenPar P4, Int32 WaterLayer,
                                                        Int32 PolysNeeded, Int32 VerticesNeeded, Int32 XSizeInPolys,
                                                        Int32 YSizeInPolys);
    static void RenderFlatWaterRectangle(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3,
                                         CRenPar P4);
    static void RenderFlatWaterRectangle_OneLayer(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2,
                                                  CRenPar P3, CRenPar P4, Int32 WaterLayer);
    static void SetCameraRange();
    static void RenderWaterTriangle(Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2, CRenPar P2, Int32 X3, Int32 Y3,
                                    CRenPar P3);
    static void RenderWaterRectangle(Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1, CRenPar P2, CRenPar P3,
                                     CRenPar P4);
    static void SplitWaterTriangleAlongXLine(Int32 SplitX, Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2,
                                             CRenPar P2, Int32 X3, Int32 Y3, CRenPar P3);
    static void SplitWaterTriangleAlongYLine(Int32 SplitY, Int32 X1, Int32 Y1, CRenPar P1, Int32 X2, Int32 Y2,
                                             CRenPar P2, Int32 X3, Int32 Y3, CRenPar P3);
    static void SplitWaterRectangleAlongXLine(Int32 SplitX, Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1,
                                              CRenPar P2, CRenPar P3, CRenPar P4);
    static void SplitWaterRectangleAlongYLine(Int32 SplitY, Int32 MinX, Int32 MaxX, Int32 Y1, Int32 Y2, CRenPar P1,
                                              CRenPar P2, CRenPar P3, CRenPar P4);
    static void FindNearestWaterAndItsFlow();
    static void RenderTransparentWater();
    static void RenderBoatWakes();
    static void RenderWakeSegment(CVector2D &vecA, CVector2D &vecB, CVector2D &vecC, CVector2D &vecD, float &fWidthA,
                                  float &fWidthB, float &fAlphaA, float &fAlphaB, float &fWakeZ);
    static void RenderAndEmptyRenderBuffer();
    static void ChangeWaterConfiguration(Int32 NewWaterConfig);
    static void SyncWater();
    static void RenderShipsOnHorizon();
    static void HandleBeachToysStuff();
    static CObject *CreateBeachToy(const CVector &pos, eBeachToy beachToy);
    // libGTASA's DWARF declares this (WaterLevel.h:358, Android's text); no libGTASA unit defines it: Camera.cpp's
    // payment under the precompiled header (carai)
    static CObject *CreateSeaLifeForms(const CVector &, UInt16, int32);
    static bool GetGroundLevel(const CVector &pos, float *groundZ, ColData *pColData, float H);
    static bool GetGroundLevel_WS(const CVector &pos, float *groundZ, ColData *pColData, float H);
    static bool IsLocationOutOfWorldBounds_WS(const CVector &pos, int32 nBorderValue);
    static bool GetWaterDepth(const CVector &pos, float *pWaterDepth, float *pWaterZ, float *pGroundZ);
    static void SetUpWaterFog(Int32 minX, Int32 minY, Int32 maxX, Int32 maxY);
    static void RenderWaterFog();
    static void ScriptWaterFogToggle(bool n) { m_bWaterFogScript = n; }
};

// WaterLevel.cpp's (C linkage, as WaterLevel.cpp defines it): gpWaterTex's raster, which the boats draw with
extern "C" RwRaster *gpWaterRaster;
