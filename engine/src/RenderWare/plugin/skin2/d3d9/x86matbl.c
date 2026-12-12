#include <rwcore.h>
#include <rpworld.h>
#include <rpskin.h>
#include <rphanim.h>

#include "../skin.h"

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@@@(#)$Id: //RenderWare/RW36Active/rwsdk/plugin/skin2/win/x86matbl.c#1 $";

/* The skin plugin's x86 matrix preparation and blending (the SDK's plugin/skin2/win/x86matbl.obj in rpskin.lib, stamped
   48 build 9044, which has the game's bytes). The two _rpSkinPrepareAtomicMatrix functions are Android's
   (mbr/x86matbl.cpp); _rpSkinIntelx86MatrixBlend is x86 assembly, which Android doesn't have, so it's the asm, as inline
   assembly */

RwMatrix *
_rpSkinPrepareAtomicMatrix(RpAtomic *atomic, RpSkin *skin, RpHAnimHierarchy *hierarchy)
{
    RwMatrix *matrixArray = NULL;

    if (hierarchy)
    {
        RwInt32 i;
        const RwMatrix *skinToBone;

        matrixArray = _rpSkinGlobals.matrixCache.aligned;
        skinToBone = RpSkinGetSkinToBoneMatrices(skin);

        if (hierarchy->flags & rpHANIMHIERARCHYNOMATRICES)
        {
            RwFrame *frame;
            RwMatrix *ltm;
            RwMatrix inverseAtomicLTM;
            RwMatrix temmatrix;
            RwInt32 i;

            frame = RpAtomicGetFrame(atomic);
            ltm = RwFrameGetLTM(frame);
            RwMatrixInvert(&inverseAtomicLTM, ltm);

            for (i = 0; i < hierarchy->numNodes; i++)
            {
                RwFrame *node = hierarchy->pNodeInfo[i].pFrame;
                RwMatrix *ltm = RwFrameGetLTM(node);

                RwMatrixMultiply(&temmatrix, &skinToBone[i], ltm);
                RwMatrixMultiply(&matrixArray[i], &temmatrix, &inverseAtomicLTM);
            }
        }
        else if (hierarchy->flags & rpHANIMHIERARCHYLOCALSPACEMATRICES)
        {
            for (i = 0; i < hierarchy->numNodes; i++)
                RwMatrixMultiply(&matrixArray[i], &skinToBone[i], &hierarchy->pMatrixArray[i]);
        }
        else
        {
            RwMatrix inverseAtomicLTM;
            RwMatrix temmatrix;

            RwMatrixInvert(&inverseAtomicLTM, RwFrameGetLTM(RpAtomicGetFrame(atomic)));

            for (i = 0; i < hierarchy->numNodes; i++)
            {
                RwMatrixMultiply(&temmatrix, &skinToBone[i], &hierarchy->pMatrixArray[i]);
                RwMatrixMultiply(&matrixArray[i], &temmatrix, &inverseAtomicLTM);
            }
        }
    }

    return matrixArray;
}

RwMatrix *
_rpSkinPrepareAtomicMatrixWorldSpace(RpAtomic *atomic, RpSkin *skin, RpHAnimHierarchy *hierarchy)
{
    RwMatrix *matrixArray = NULL;

    if (hierarchy)
    {
        RwInt32 i;
        const RwMatrix *skinToBone;

        matrixArray = _rpSkinGlobals.matrixCache.aligned;
        skinToBone = RpSkinGetSkinToBoneMatrices(skin);

        if (hierarchy->flags & rpHANIMHIERARCHYNOMATRICES)
        {
            for (i = 0; i < hierarchy->numNodes; i++)
            {
                const RwMatrix *ltm = RwFrameGetLTM(hierarchy->pNodeInfo[i].pFrame);

                RwMatrixMultiply(&matrixArray[i], &skinToBone[i], ltm);
            }
        }
        else if (hierarchy->flags & rpHANIMHIERARCHYLOCALSPACEMATRICES)
        {
            const RwMatrix *localToWorld;
            RwMatrix temmatrix;

            localToWorld = RwFrameGetLTM(RpAtomicGetFrame(atomic));

            for (i = 0; i < hierarchy->numNodes; i++)
            {
                RwMatrixMultiply(&temmatrix, &skinToBone[i], &hierarchy->pMatrixArray[i]);
                RwMatrixMultiply(&matrixArray[i], &temmatrix, localToWorld);
            }
        }
        else
        {
            for (i = 0; i < hierarchy->numNodes; i++)
                RwMatrixMultiply(&matrixArray[i], &skinToBone[i], &hierarchy->pMatrixArray[i]);
        }
    }

    return matrixArray;
}

#if !defined(GTA_PORT)
/* Not in the ports (#4472): inline asm, and nothing calls it (the D3D9 node blends with skind3d9generic.c's C or
   ssematbl.c's SSE) */
/* With _rpSkinGenericMatrixBlend's arguments. It calls two routines of its own, a point's blend and a normal's, which
   end in the block's own rets */
void
_rpSkinIntelx86MatrixBlend(RwInt32 numVertices, const RwMatrixWeights *matrixWeightsMap, const RwUInt32 *matrixIndexMap,
                           const RwMatrix *matrixArray, RwUInt8 *vertices, const RwV3d *originalVertices,
                           RwUInt8 *normals, const RwV3d *originalNormals, RwUInt32 stride)
{
    RwInt32 vertexOffset;

    __asm
    {
        push ecx
        mov ecx, numVertices
        push edi
        mov edi, 0x10
        imul edi, ecx
        sub edi, 0x10
        add edi, matrixWeightsMap
        push esi
        mov esi, 0x4
        imul esi, ecx
        sub esi, 0x4
        add esi, matrixIndexMap
        push eax
        push ebx
        push edx
        mov eax, stride
        imul eax, ecx
        sub eax, stride
        mov vertexOffset, eax
        mov edx, 0xc
        imul edx, ecx
        sub edx, 0xc
        add edx, originalVertices
    L46:
        push edi
        cmp dword ptr [edi], 0x0
        jle L169
        mov ebx, dword ptr [esi]
        and ebx, 0xff
        shl ebx, 0x6
        add ebx, matrixArray
        mov eax, vertexOffset
        add eax, vertices
        push esi
        mov esi, 0xffffffff
        call L188
        mov eax, normals
        cmp eax, 0x0
        je L8b
        add eax, vertexOffset
        sub edx, originalVertices
        add edx, originalNormals
        call L210
        sub edx, originalNormals
        add edx, originalVertices
    L8b:
        pop esi
        add edi, 0x4
        cmp dword ptr [edi], 0x0
        jle L169
        mov ebx, dword ptr [esi]
        shr ebx, 0x8
        and ebx, 0xff
        shl ebx, 0x6
        add ebx, matrixArray
        mov eax, vertexOffset
        add eax, vertices
        push esi
        mov esi, 0x0
        call L188
        mov eax, normals
        cmp eax, 0x0
        je Ld6
        add eax, vertexOffset
        sub edx, originalVertices
        add edx, originalNormals
        call L210
        sub edx, originalNormals
        add edx, originalVertices
    Ld6:
        pop esi
        add edi, 0x4
        cmp dword ptr [edi], 0x0
        jle L169
        mov ebx, dword ptr [esi]
        shr ebx, 0x10
        and ebx, 0xff
        shl ebx, 0x6
        add ebx, matrixArray
        mov eax, vertexOffset
        add eax, vertices
        push esi
        mov esi, 0x0
        call L188
        mov eax, normals
        cmp eax, 0x0
        je L121
        add eax, vertexOffset
        sub edx, originalVertices
        add edx, originalNormals
        call L210
        sub edx, originalNormals
        add edx, originalVertices
    L121:
        pop esi
        add edi, 0x4
        cmp dword ptr [edi], 0x0
        jle L169
        mov ebx, dword ptr [esi]
        shr ebx, 0x18
        and ebx, 0xff
        shl ebx, 0x6
        add ebx, matrixArray
        mov eax, vertexOffset
        add eax, vertices
        push esi
        mov esi, 0x0
        call L188
        mov eax, normals
        cmp eax, 0x0
        je L168
        add eax, vertexOffset
        sub edx, originalVertices
        add edx, originalNormals
        call L210
        sub edx, originalNormals
        add edx, originalVertices
    L168:
        pop esi
    L169:
        pop edi
        mov eax, vertexOffset
        sub edx, 0xc
        sub eax, stride
        mov vertexOffset, eax
        sub edi, 0x10
        sub esi, 0x4
        dec ecx
        jne L46
        jmp L289
    L188:
        fld dword ptr [edx]
        fld dword ptr [ebx]
        fmul st, st(1)
        fld dword ptr [ebx + 0x4]
        fmul st, st(2)
        fld dword ptr [ebx + 0x8]
        fmulp st(3), st
        fld dword ptr [edx + 0x4]
        fld dword ptr [ebx + 0x10]
        fmul st, st(1)
        faddp st(3), st
        fld dword ptr [ebx + 0x14]
        fmul st, st(1)
        faddp st(2), st
        fld dword ptr [ebx + 0x18]
        fmulp st(1), st
        faddp st(3), st
        fld dword ptr [edx + 0x8]
        fld dword ptr [ebx + 0x20]
        fmul st, st(1)
        faddp st(3), st
        fld dword ptr [ebx + 0x30]
        faddp st(3), st
        fld dword ptr [ebx + 0x24]
        fmul st, st(1)
        fld dword ptr [edi]
        fmulp st(4), st
        faddp st(2), st
        fld dword ptr [ebx + 0x34]
        faddp st(2), st
        fld dword ptr [ebx + 0x28]
        fmulp st(1), st
        fld dword ptr [edi]
        fmulp st(2), st
        faddp st(3), st
        fld dword ptr [ebx + 0x38]
        faddp st(3), st
        cmp esi, 0x0
        jne L201
        fld dword ptr [eax]
        faddp st(2), st
        fld dword ptr [edi]
        fmulp st(3), st
        fld dword ptr [eax + 0x4]
        faddp st(1), st
        fxch st(1)
        fstp dword ptr [eax]
        fld dword ptr [eax + 0x8]
        faddp st(2), st
        fstp dword ptr [eax + 0x4]
        fstp dword ptr [eax + 0x8]
        ret
    L201:
        fxch st(1)
        fstp dword ptr [eax]
        fld dword ptr [edi]
        fmulp st(2), st
        fstp dword ptr [eax + 0x4]
        fstp dword ptr [eax + 0x8]
        ret
    L210:
        fld dword ptr [edx]
        fld dword ptr [ebx]
        fmul st, st(1)
        fld dword ptr [ebx + 0x4]
        fmul st, st(2)
        fld dword ptr [ebx + 0x8]
        fmulp st(3), st
        fld dword ptr [edx + 0x4]
        fld dword ptr [ebx + 0x10]
        fmul st, st(1)
        faddp st(3), st
        fld dword ptr [ebx + 0x14]
        fmul st, st(1)
        faddp st(2), st
        fld dword ptr [ebx + 0x18]
        fmulp st(1), st
        faddp st(3), st
        fld dword ptr [edx + 0x8]
        fld dword ptr [ebx + 0x20]
        fmul st, st(1)
        faddp st(3), st
        fld dword ptr [ebx + 0x24]
        fmul st, st(1)
        fld dword ptr [edi]
        fmulp st(4), st
        faddp st(2), st
        fld dword ptr [ebx + 0x28]
        fmulp st(1), st
        fld dword ptr [edi]
        fmulp st(2), st
        faddp st(3), st
        cmp esi, 0x0
        jne L27a
        fld dword ptr [eax]
        faddp st(2), st
        fld dword ptr [edi]
        fmulp st(3), st
        fld dword ptr [eax + 0x4]
        faddp st(1), st
        fxch st(1)
        fstp dword ptr [eax]
        fld dword ptr [eax + 0x8]
        faddp st(2), st
        fstp dword ptr [eax + 0x4]
        fstp dword ptr [eax + 0x8]
        ret
    L27a:
        fxch st(1)
        fstp dword ptr [eax]
        fld dword ptr [edi]
        fmulp st(2), st
        fstp dword ptr [eax + 0x4]
        fstp dword ptr [eax + 0x8]
        ret
    L289:
        pop edx
        pop ebx
        pop eax
        pop esi
        pop edi
        pop ecx
    }
}
#endif
