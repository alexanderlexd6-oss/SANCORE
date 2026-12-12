#pragma once

#include <rwcore.h>

#include "color.h"
#include "../Core/dma.h"
#include "../Maths/Rect.h"
#include "../Maths/Vector2D.h"

// DrawBarChart's legend (the value in %): its scale per pixel of the bar's height, and where it goes. It's drawn right
// of the bar's end, this many pixels on, when the end is within BAR_LEGEND_MIN_WIDTH of the bar's start. Real names
// unknown: Android has the literals
#define BAR_LEGEND_SCALE_X 0.03f  // real name unknown
#define BAR_LEGEND_SCALE_Y 0.04f  // real name unknown
#define BAR_LEGEND_MIN_WIDTH 50.0f  // real name unknown
#define BAR_LEGEND_OFFSET_X 5  // real name unknown
#define BAR_LEGEND_OFFSET_Y 2.0f  // real name unknown
// SetVerticesForSniper: the sniper scope's quads go this much behind the near screen z. Real name unknown
#define SNIPER_SCREEN_Z_BIAS 1e-6f  // real name unknown

class CSprite2d
{
public:
    RwTexture *mpTexture;
    static RwIm2DVertex maVertices[8];
    static float RecipNearClip;
    static float NearScreenZ;
    static int32 nextBufferVertex;
    static int32 nextBufferIndex;
    CSprite2d();
    ~CSprite2d();
    static void SetRecipNearClip();
    static void InitPerFrame();
    static void AddTrilistIndices(RwImVertexIndex *pIndices, RwImVertexIndex baseIndex)
    {
        pIndices[0] = baseIndex;
        pIndices[1] = baseIndex + 1;
        pIndices[2] = baseIndex + 2;
        pIndices[3] = baseIndex + 3;
        pIndices[4] = baseIndex;
        pIndices[5] = baseIndex + 2;
    }
    static void AddToBuffer(const CRect &Rectangle, const CRGBA &rgba, float tu1, float tv1, float tu2, float tv2,
                            float tu3, float tv3, float tu4, float tv4);
    static bool IsVertexBufferEmpty();
    static bool IsVertexBufferFull();
    static void RenderVertexBuffer();
    void Delete();
    void SetTexture(char *pFilename);
    void SetTexture(char *pFilename, char *pMaskFilename);
    RwTexture *SetAddressingUV(RwTextureAddressMode addressU, RwTextureAddressMode addressV);
    RwTexture *SetAddressing(RwTextureAddressMode address);
    void Draw(float x, float y, float Width, float Height, const CRGBA &rgba);
    void Draw(const CRect &Rectangle, const CRGBA &rgba);
    void Draw(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba,
              const CRGBA &BottomRightrgba);
    void Draw(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4, const CRGBA &rgba);
    void Draw(const CRect &Rectangle, const CRGBA &rgba, float tu1, float tv1, float tu2, float tv2, float tu3,
              float tv3, float tu4, float tv4);
    void DrawWithBilinearOffset(const CRect &Rectangle, const CRGBA &rgba);
    static void SetVertices(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                            const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba);
    static void SetVertices(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                            const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba,
                            const CRGBA &BottomRightrgba);
    static void SetVertices(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                            const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba, float tu1, float tv1, float tu2,
                            float tv2, float tu3, float tv3, float tu4, float tv4);
    static void SetVertices(int32 number, float *pVert, float *pTc, const CRGBA &rgba);
    static void SetVertices(int32 number, float *pVert, CRGBA *pRGBA);
    static void SetMaskVertices(int32 number, float *pVert, float z);
    static void SetVertices(RwIm2DVertex *pVerts, const CRect &Rectangle, const CRGBA &TopLeftrgba,
                            const CRGBA &TopRightrgba, const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba,
                            float tu1, float tv1, float tu2, float tv2, float tu3, float tv3, float tu4, float tv4);
    void SetRenderState();
    static void DrawRect(const CRect &Rectangle, const CRGBA &rgba);
    static void DrawTxRect(const CRect &Rectangle, const CRGBA &rgba);
    static void Draw2DPolygon(float x1, float y1, float x2, float y2, float x3, float y3, float x4, float y4,
                              const CRGBA &rgba);
    static void DrawBarChart(float x, float y, uint16 w, uint8 h, float value, int8 increase, bool legend,
                             bool border, CRGBA c, CRGBA c2);
    static void DrawRect(const CRect &Rectangle, const CRGBA &topleftrgba, const CRGBA &toprightrgba,
                         const CRGBA &bottomleftrgba, const CRGBA &bottomrightrgba);
    static void DrawRectXLU(const CRect &Rectangle, const CRGBA &topleftrgba, const CRGBA &toprightrgba,
                            const CRGBA &bottomleftrgba, const CRGBA &bottomrightrgba);
    static void DrawAnyRect(float X1, float Y1, float X2, float Y2, float X3, float Y3, float X4, float Y4,
                            const CRGBA &RGBA1, const CRGBA &RGBA2, const CRGBA &RGBA3, const CRGBA &RGBA4);
    static void DrawCircleAtNearClip(const CVector2D &CenterOfCircle, float Radius, const CRGBA &rgba,
                                     int NumOfSectionsToCircle);
    static void SetVerticesForSniper(const CRect &Rectangle, const CRGBA &TopLeftrgba, const CRGBA &TopRightrgba,
                                     const CRGBA &BottomLeftrgba, const CRGBA &BottomRightrgba);
    static void OffsetTexCoordForBilinearFiltering(float xsize, float ysize);
};
