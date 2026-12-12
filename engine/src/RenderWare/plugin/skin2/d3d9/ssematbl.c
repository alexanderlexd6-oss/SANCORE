#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>

#include "../skin.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/skin2/win/ssematbl.c#1 $";

#if !defined(GTA_PORT)
/* Not in the ports (#4472): they're inline asm, and the ports' skind3d9.c blends with skind3d9generic.c's C in their
   place */
/* The skin plugin's Intel SSE vertex blending (the SDK's plugin/skin2/win/ssematbl.obj in rpskin.lib, stamped 48 build
   9044, which has the game's bytes). Android has no x86 code, so these are the asm, as inline assembly, as in
   driver/common/ssematml.c; the names are the SDK object's symbols, and the signatures follow Android's
   _rpSkinGenericMatrixBlend, as the D3D9 node (skind3d9.c) calls them with the same arguments as the generic ones.
   cl gives a function whose block has labels an ebp frame, and pushes the registers the block uses */

/* The constants the blends compare weights with, in the object's .rdata */
static const RwReal One = 1.0f;
static const RwReal Zero = 0.0f;

void
_rpSkinIntelSSEMatrixBlend1Matrix(RwInt32 numVertices, const RwMatrix *matrix, RwUInt8 *vertices,
                                  const RwV3d *originalVertices, RwUInt8 *normals, const RwV3d *originalNormals,
                                  RwUInt32 stride)
{
    __asm
    {
        mov ecx, numVertices
        mov ebx, matrix
        mov edx, stride
        mov esi, originalVertices
        mov edi, originalNormals
        movaps xmm3, xmmword ptr [ebx]
        movaps xmm4, xmmword ptr [ebx + 0x10]
        movaps xmm5, xmmword ptr [ebx + 0x20]
        movaps xmm6, xmmword ptr [ebx + 0x30]
        mov eax, vertices
        mov ebx, normals
    L2a:
        movss xmm0, dword ptr [esi]
        movss xmm1, dword ptr [esi + 0x4]
        movss xmm2, dword ptr [esi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm1, xmm0
        addps xmm2, xmm6
        add esi, 0xc
        addps xmm2, xmm1
        movhlps xmm0, xmm2
        movlps qword ptr [eax], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, edx
        test edi, edi
        je La3
        movss xmm0, dword ptr [edi]
        movss xmm1, dword ptr [edi + 0x4]
        movss xmm2, dword ptr [edi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm1, xmm0
        add edi, 0xc
        addps xmm2, xmm1
        movhlps xmm0, xmm2
        movlps qword ptr [ebx], xmm2
        movss dword ptr [ebx + 0x8], xmm0
        add ebx, edx
    La3:
        dec ecx
        jne L2a
    }
}

void
_rpSkinIntelSSEMatrixBlend1Weight(RwInt32 numVertices, const RwUInt32 *matrixIndexMap, const RwMatrix *matrixArray,
                                  RwUInt8 *vertices, const RwV3d *originalVertices, RwUInt8 *normals,
                                  const RwV3d *originalNormals, RwUInt32 stride)
{
    __asm
    {
        mov ecx, numVertices
        mov edx, stride
        mov esi, originalVertices
        mov edi, originalNormals
    L12:
        movss xmm0, dword ptr [esi]
        movss xmm1, dword ptr [esi + 0x4]
        movss xmm2, dword ptr [esi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mov ebx, matrixIndexMap
        xor eax, eax
        mov al, byte ptr [ebx]
        add ebx, 0x4
        mov matrixIndexMap, ebx
        shl eax, 0x6
        mov ebx, matrixArray
        lea ebx, [ebx + eax]
        movaps xmm3, xmmword ptr [ebx]
        movaps xmm4, xmmword ptr [ebx + 0x10]
        movaps xmm5, xmmword ptr [ebx + 0x20]
        movaps xmm6, xmmword ptr [ebx + 0x30]
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm1, xmm0
        addps xmm2, xmm6
        mov eax, vertices
        addps xmm2, xmm1
        add esi, 0xc
        movss dword ptr [eax], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, edx
        mov vertices, eax
        test edi, edi
        je Ld0
        movss xmm0, dword ptr [edi]
        movss xmm1, dword ptr [edi + 0x4]
        movss xmm2, dword ptr [edi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm1, xmm0
        mov eax, normals
        addps xmm2, xmm1
        add edi, 0xc
        movss dword ptr [eax], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, edx
        mov normals, eax
    Ld0:
        dec ecx
        jne L12
    }
}

void
_rpSkinIntelSSEMatrixBlend(RwInt32 numVertices, const RwMatrixWeights *matrixWeightsMap, const RwUInt32 *matrixIndexMap,
                           const RwMatrix *matrixArray, RwUInt8 *vertices, const RwV3d *originalVertices,
                           RwUInt8 *normals, const RwV3d *originalNormals, RwUInt32 stride)
{
    __declspec(align(16)) RwReal weights[4];

    __asm
    {
        mov ecx, numVertices
        mov edi, matrixWeightsMap
        mov esi, matrixIndexMap
    L1b:
        mov eax, dword ptr [edi]
        cmp eax, dword ptr [One]
        jb L100
        mov eax, dword ptr [esi]
        mov edx, matrixArray
        and eax, 0xff
        shl eax, 0x6
        add edx, eax
        mov eax, originalVertices
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        movaps xmm3, xmmword ptr [edx]
        movaps xmm4, xmmword ptr [edx + 0x10]
        movaps xmm5, xmmword ptr [edx + 0x20]
        movaps xmm6, xmmword ptr [edx + 0x30]
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm1, xmm0
        addps xmm2, xmm6
        add eax, 0xc
        mov originalVertices, eax
        addps xmm2, xmm1
        mov eax, vertices
        movhlps xmm0, xmm2
        movss dword ptr [eax], xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, stride
        mov vertices, eax
        mov eax, originalNormals
        test eax, eax
        je Lee
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        add eax, 0xc
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm1, xmm0
        mov originalNormals, eax
        addps xmm2, xmm1
        mov eax, normals
        movhlps xmm0, xmm2
        movss dword ptr [eax], xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, stride
        mov normals, eax
    Lee:
        add edi, 0x10
        add esi, 0x4
        dec ecx
        jne L1b
        jmp L2d9
    L100:
        movss xmm0, dword ptr [edi]
        mov eax, dword ptr [esi]
        shufps xmm0, xmm0, 0x0
        mov edx, matrixArray
        and eax, 0xff
        movaps xmmword ptr weights, xmm0
        shl eax, 0x6
        add edx, eax
        movaps xmm0, xmmword ptr [edx]
        movaps xmm1, xmmword ptr [edx + 0x10]
        movaps xmm2, xmmword ptr [edx + 0x20]
        movaps xmm3, xmmword ptr [edx + 0x30]
        mulps xmm0, xmmword ptr weights
        mulps xmm1, xmmword ptr weights
        mulps xmm2, xmmword ptr weights
        mulps xmm3, xmmword ptr weights
        movss xmm4, dword ptr [edi + 0x4]
        mov eax, dword ptr [esi]
        shufps xmm4, xmm4, 0x0
        and eax, 0xff00
        movaps xmmword ptr weights, xmm4
        mov edx, matrixArray
        shr eax, 0x2
        add edx, eax
        movaps xmm4, xmmword ptr [edx]
        movaps xmm5, xmmword ptr [edx + 0x10]
        movaps xmm6, xmmword ptr [edx + 0x20]
        movaps xmm7, xmmword ptr [edx + 0x30]
        mulps xmm4, xmmword ptr weights
        mulps xmm5, xmmword ptr weights
        mulps xmm6, xmmword ptr weights
        mulps xmm7, xmmword ptr weights
        addps xmm4, xmm0
        addps xmm5, xmm1
        addps xmm6, xmm2
        addps xmm7, xmm3
        movss xmm0, dword ptr [edi + 0x8]
        ucomiss xmm0, dword ptr [Zero]
        jbe L225
        shufps xmm0, xmm0, 0x0
        mov eax, dword ptr [esi]
        movaps xmmword ptr weights, xmm0
        and eax, 0xff0000
        mov edx, matrixArray
        shr eax, 0xa
        add edx, eax
        movaps xmm0, xmmword ptr [edx]
        movaps xmm1, xmmword ptr [edx + 0x10]
        movaps xmm2, xmmword ptr [edx + 0x20]
        movaps xmm3, xmmword ptr [edx + 0x30]
        mulps xmm0, xmmword ptr weights
        mulps xmm1, xmmword ptr weights
        mulps xmm2, xmmword ptr weights
        mulps xmm3, xmmword ptr weights
        addps xmm4, xmm0
        addps xmm5, xmm1
        addps xmm6, xmm2
        addps xmm7, xmm3
        movss xmm0, dword ptr [edi + 0xc]
        ucomiss xmm0, dword ptr [Zero]
        jbe L225
        shufps xmm0, xmm0, 0x0
        mov eax, dword ptr [esi]
        movaps xmmword ptr weights, xmm0
        and eax, 0xff000000
        mov edx, matrixArray
        shr eax, 0x12
        add edx, eax
        movaps xmm0, xmmword ptr [edx]
        movaps xmm1, xmmword ptr [edx + 0x10]
        movaps xmm2, xmmword ptr [edx + 0x20]
        movaps xmm3, xmmword ptr [edx + 0x30]
        mulps xmm0, xmmword ptr weights
        mulps xmm1, xmmword ptr weights
        mulps xmm2, xmmword ptr weights
        mulps xmm3, xmmword ptr weights
        addps xmm4, xmm0
        addps xmm5, xmm1
        addps xmm6, xmm2
        addps xmm7, xmm3
    L225:
        mov eax, originalVertices
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm4
        mulps xmm1, xmm5
        mulps xmm2, xmm6
        addps xmm1, xmm0
        addps xmm2, xmm7
        add eax, 0xc
        mov originalVertices, eax
        addps xmm2, xmm1
        mov eax, vertices
        movss dword ptr [eax], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, stride
        mov vertices, eax
        mov eax, originalNormals
        test eax, eax
        je L2cc
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm4
        mulps xmm1, xmm5
        mulps xmm2, xmm6
        addps xmm1, xmm0
        add eax, 0xc
        mov originalNormals, eax
        addps xmm2, xmm1
        mov eax, normals
        movss dword ptr [eax], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, stride
        mov normals, eax
    L2cc:
        add edi, 0x10
        add esi, 0x4
        dec ecx
        jne L1b
    L2d9:
    }
}

void
_rpSkinIntelSSEMatrixBlend2Weights(RwInt32 numVertices, const RwMatrixWeights *matrixWeightsMap,
                                   const RwUInt32 *matrixIndexMap, const RwMatrix *matrixArray, RwUInt8 *vertices,
                                   const RwV3d *originalVertices, RwUInt8 *normals, const RwV3d *originalNormals,
                                   RwUInt32 stride)
{
    __declspec(align(16)) RwReal weights[4];

    __asm
    {
        mov ecx, numVertices
        mov edi, matrixWeightsMap
        mov esi, matrixIndexMap
    L1b:
        mov eax, dword ptr [edi]
        cmp eax, dword ptr [One]
        jb L100
        mov eax, dword ptr [esi]
        mov edx, matrixArray
        and eax, 0xff
        shl eax, 0x6
        add edx, eax
        mov eax, originalVertices
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        movaps xmm3, xmmword ptr [edx]
        movaps xmm4, xmmword ptr [edx + 0x10]
        movaps xmm5, xmmword ptr [edx + 0x20]
        movaps xmm6, xmmword ptr [edx + 0x30]
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm1, xmm0
        addps xmm2, xmm6
        add eax, 0xc
        mov originalVertices, eax
        addps xmm2, xmm1
        mov eax, vertices
        movhlps xmm0, xmm2
        movss dword ptr [eax], xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, stride
        mov vertices, eax
        mov eax, originalNormals
        test eax, eax
        je Lee
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm1, xmm0
        add eax, 0xc
        mov originalNormals, eax
        addps xmm2, xmm1
        mov eax, normals
        movhlps xmm0, xmm2
        movss dword ptr [eax], xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, stride
        mov normals, eax
    Lee:
        add edi, 0x10
        add esi, 0x4
        dec ecx
        jne L1b
        jmp L232
    L100:
        movss xmm0, dword ptr [edi]
        mov eax, dword ptr [esi]
        shufps xmm0, xmm0, 0x0
        and eax, 0xff
        movaps xmmword ptr weights, xmm0
        mov edx, matrixArray
        shl eax, 0x6
        add eax, edx
        movaps xmm0, xmmword ptr [eax]
        movaps xmm1, xmmword ptr [eax + 0x10]
        movaps xmm2, xmmword ptr [eax + 0x20]
        movaps xmm3, xmmword ptr [eax + 0x30]
        mulps xmm0, xmmword ptr weights
        mulps xmm1, xmmword ptr weights
        mulps xmm2, xmmword ptr weights
        mulps xmm3, xmmword ptr weights
        movss xmm4, dword ptr [edi + 0x4]
        mov eax, dword ptr [esi]
        shufps xmm4, xmm4, 0x0
        and eax, 0xff00
        movaps xmmword ptr weights, xmm4
        shr eax, 0x2
        add eax, edx
        movaps xmm4, xmmword ptr [eax]
        movaps xmm5, xmmword ptr [eax + 0x10]
        movaps xmm6, xmmword ptr [eax + 0x20]
        movaps xmm7, xmmword ptr [eax + 0x30]
        mulps xmm4, xmmword ptr weights
        mulps xmm5, xmmword ptr weights
        mulps xmm6, xmmword ptr weights
        mulps xmm7, xmmword ptr weights
        addps xmm4, xmm0
        addps xmm5, xmm1
        addps xmm6, xmm2
        addps xmm7, xmm3
        mov eax, originalVertices
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm4
        mulps xmm1, xmm5
        mulps xmm2, xmm6
        addps xmm1, xmm0
        addps xmm2, xmm7
        add eax, 0xc
        mov originalVertices, eax
        addps xmm2, xmm1
        mov eax, vertices
        movss dword ptr [eax], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, stride
        mov vertices, eax
        mov eax, originalNormals
        test eax, eax
        je L225
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm4
        mulps xmm1, xmm5
        mulps xmm2, xmm6
        addps xmm1, xmm0
        add eax, 0xc
        mov originalNormals, eax
        addps xmm2, xmm1
        mov eax, normals
        movss dword ptr [eax], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
        add eax, stride
        mov normals, eax
    L225:
        add edi, 0x10
        add esi, 0x4
        dec ecx
        jne L1b
    L232:
    }
}
#endif
