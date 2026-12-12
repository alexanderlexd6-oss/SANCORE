#include <rwcore.h>

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/common/ssematml.c#1 $";

#if !defined(GTA_PORT)
/* Not in the ports (#4472): they're inline asm, and the ports' d3d9device.c gives RenderWare bamatrix.c's and
   bavector.c's own C multiplies in their place */
/* Intel SSE matrix and vector multiplies (the SDK's driver/common/ssematml.obj in rwcore.lib, stamped 48 build 9044, which
   has the same bytes as the game). Android has no x86 code, so these are the asm, as inline assembly; the names are the
   SDK object's symbols and the signatures the SDK's rwMatrixMultFn, rwVectorMultFn and rwVectorsMultFn. A matrix that
   isn't 16-byte aligned is read with movups, one that is with movaps */

void _rwIntelSSEMatrixMultiply(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
{
    __asm
    {
        mov ecx, matB
        mov ebx, matA
        mov eax, dstMat
        prefetchnta byte ptr [ecx + 0x20]
        test ecx, 0xf
        je L2a
        movups xmm3, xmmword ptr [ecx]
        movups xmm4, xmmword ptr [ecx + 0x10]
        movups xmm5, xmmword ptr [ecx + 0x20]
        movups xmm6, xmmword ptr [ecx + 0x30]
        jmp L39
    L2a:
        movaps xmm3, xmmword ptr [ecx]
        movaps xmm4, xmmword ptr [ecx + 0x10]
        movaps xmm5, xmmword ptr [ecx + 0x20]
        movaps xmm6, xmmword ptr [ecx + 0x30]
    L39:
        test ebx, 0xf
        je L46
        movups xmm1, xmmword ptr [ebx]
        jmp L49
    L46:
        movaps xmm1, xmmword ptr [ebx]
    L49:
        shufps xmm3, xmm3, 0xa4
        shufps xmm4, xmm4, 0xa4
        shufps xmm5, xmm5, 0xa4
        shufps xmm6, xmm6, 0xa4
        movaps xmm0, xmm1
        movaps xmm2, xmm1
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x55
        shufps xmm2, xmm2, 0xaa
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm1
        prefetchnta byte ptr [ebx + 0x20]
        test ebx, 0xf
        je L89
        movups xmm1, xmmword ptr [ebx + 0x10]
        jmp L8d
    L89:
        movaps xmm1, xmmword ptr [ebx + 0x10]
    L8d:
        addps xmm0, xmm2
        test eax, 0xf
        je L9c
        movups xmmword ptr [eax], xmm0
        jmp L9f
    L9c:
        movaps xmmword ptr [eax], xmm0
    L9f:
        movaps xmm0, xmm1
        movaps xmm2, xmm1
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x55
        shufps xmm2, xmm2, 0xaa
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm1
        test ebx, 0xf
        je Lcb
        movups xmm1, xmmword ptr [ebx + 0x20]
        jmp Lcf
    Lcb:
        movaps xmm1, xmmword ptr [ebx + 0x20]
    Lcf:
        addps xmm0, xmm2
        test eax, 0xf
        je Ldf
        movups xmmword ptr [eax + 0x10], xmm0
        jmp Le3
    Ldf:
        movaps xmmword ptr [eax + 0x10], xmm0
    Le3:
        movaps xmm0, xmm1
        movaps xmm2, xmm1
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x55
        shufps xmm2, xmm2, 0xaa
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm1
        test ebx, 0xf
        je L10f
        movups xmm1, xmmword ptr [ebx + 0x30]
        jmp L113
    L10f:
        movaps xmm1, xmmword ptr [ebx + 0x30]
    L113:
        addps xmm0, xmm2
        test eax, 0xf
        je L123
        movups xmmword ptr [eax + 0x20], xmm0
        jmp L127
    L123:
        movaps xmmword ptr [eax + 0x20], xmm0
    L127:
        movaps xmm0, xmm1
        movaps xmm2, xmm1
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x55
        shufps xmm2, xmm2, 0xaa
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm1
        mov edx, dword ptr [ebx + 0xc]
        addps xmm2, xmm6
        and edx, dword ptr [ecx + 0xc]
        addps xmm0, xmm2
        mov dword ptr [eax + 0xc], edx
        test eax, 0xf
        je L161
        movups xmmword ptr [eax + 0x30], xmm0
        jmp L165
    L161:
        movaps xmmword ptr [eax + 0x30], xmm0
    L165:
    }
}

void _rwIntelSSEAlignedMatrixMultiply(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
{
    __asm
    {
        mov ecx, matB
        mov ebx, matA
        mov eax, dstMat
        prefetchnta byte ptr [ecx + 0x20]
        movaps xmm3, xmmword ptr [ecx]
        movaps xmm4, xmmword ptr [ecx + 0x10]
        movaps xmm5, xmmword ptr [ecx + 0x20]
        movaps xmm6, xmmword ptr [ecx + 0x30]
        movaps xmm1, xmmword ptr [ebx]
        shufps xmm3, xmm3, 0xa4
        shufps xmm4, xmm4, 0xa4
        shufps xmm5, xmm5, 0xa4
        shufps xmm6, xmm6, 0xa4
        movaps xmm0, xmm1
        movaps xmm2, xmm1
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x55
        shufps xmm2, xmm2, 0xaa
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm1
        prefetchnta byte ptr [ebx + 0x20]
        movaps xmm1, xmmword ptr [ebx + 0x10]
        addps xmm0, xmm2
        movaps xmmword ptr [eax], xmm0
        movaps xmm0, xmm1
        movaps xmm2, xmm1
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x55
        shufps xmm2, xmm2, 0xaa
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm1
        movaps xmm1, xmmword ptr [ebx + 0x20]
        addps xmm0, xmm2
        movaps xmmword ptr [eax + 0x10], xmm0
        movaps xmm0, xmm1
        movaps xmm2, xmm1
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x55
        shufps xmm2, xmm2, 0xaa
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm1
        movaps xmm1, xmmword ptr [ebx + 0x30]
        addps xmm0, xmm2
        movaps xmmword ptr [eax + 0x20], xmm0
        movaps xmm0, xmm1
        movaps xmm2, xmm1
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x55
        shufps xmm2, xmm2, 0xaa
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm1
        mov edx, dword ptr [ebx + 0xc]
        addps xmm2, xmm6
        and edx, dword ptr [ecx + 0xc]
        addps xmm0, xmm2
        mov dword ptr [eax + 0xc], edx
        movaps xmmword ptr [eax + 0x30], xmm0
    }
}

RwV3d *_rwIntelSSEV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        mov ecx, numPoints
        test eax, 0xf
        je L23
        movups xmm3, xmmword ptr [eax]
        movups xmm4, xmmword ptr [eax + 0x10]
        movups xmm5, xmmword ptr [eax + 0x20]
        movups xmm6, xmmword ptr [eax + 0x30]
        jmp L32
    L23:
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
        movaps xmm6, xmmword ptr [eax + 0x30]
    L32:
        shufps xmm3, xmm3, 0xa4
        mov esi, pointsIn
        shufps xmm4, xmm4, 0xa4
        mov edi, pointsOut
        shufps xmm5, xmm5, 0xa4
        shufps xmm6, xmm6, 0xa4
    L48:
        movss xmm0, dword ptr [esi]
        movss xmm1, dword ptr [esi + 0x4]
        movss xmm2, dword ptr [esi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        add esi, 0xc
        addps xmm0, xmm6
        addps xmm2, xmm1
        add edi, 0xc
        addps xmm2, xmm0
        dec ecx
        movhlps xmm0, xmm2
        movlps qword ptr [edi - 0xc], xmm2
        movss dword ptr [edi - 0x4], xmm0
        jne L48
    }

    return pointsOut;
}

RwV3d *_rwIntelSSEV3dTransformPointsAlignedMatrix(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        mov ecx, numPoints
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
        movaps xmm6, xmmword ptr [eax + 0x30]
        shufps xmm3, xmm3, 0xa4
        mov esi, pointsIn
        shufps xmm4, xmm4, 0xa4
        mov edi, pointsOut
        shufps xmm5, xmm5, 0xa4
        shufps xmm6, xmm6, 0xa4
    L30:
        movss xmm0, dword ptr [esi]
        movss xmm1, dword ptr [esi + 0x4]
        movss xmm2, dword ptr [esi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        add esi, 0xc
        addps xmm0, xmm6
        addps xmm2, xmm1
        add edi, 0xc
        addps xmm2, xmm0
        dec ecx
        movhlps xmm0, xmm2
        movlps qword ptr [edi - 0xc], xmm2
        movss dword ptr [edi - 0x4], xmm0
        jne L30
    }

    return pointsOut;
}

RwV3d *_rwIntelSSEV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        mov ecx, numPoints
        test eax, 0xf
        je L1f
        movups xmm3, xmmword ptr [eax]
        movups xmm4, xmmword ptr [eax + 0x10]
        movups xmm5, xmmword ptr [eax + 0x20]
        jmp L2a
    L1f:
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
    L2a:
        shufps xmm3, xmm3, 0xa4
        mov esi, vectorsIn
        shufps xmm4, xmm4, 0xa4
        mov edi, vectorsOut
        shufps xmm5, xmm5, 0xa4
    L3c:
        movss xmm0, dword ptr [esi]
        movss xmm1, dword ptr [esi + 0x4]
        movss xmm2, dword ptr [esi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        add esi, 0xc
        addps xmm1, xmm0
        add edi, 0xc
        addps xmm2, xmm1
        dec ecx
        movhlps xmm0, xmm2
        movlps qword ptr [edi - 0xc], xmm2
        movss dword ptr [edi - 0x4], xmm0
        jne L3c
    }

    return vectorsOut;
}

RwV3d *_rwIntelSSEV3dTransformVectorsAlignedMatrix(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        mov ecx, numPoints
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
        shufps xmm3, xmm3, 0xa4
        mov esi, vectorsIn
        shufps xmm4, xmm4, 0xa4
        mov edi, vectorsOut
        shufps xmm5, xmm5, 0xa4
    L28:
        movss xmm0, dword ptr [esi]
        movss xmm1, dword ptr [esi + 0x4]
        movss xmm2, dword ptr [esi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        add esi, 0xc
        addps xmm1, xmm0
        add edi, 0xc
        addps xmm2, xmm1
        dec ecx
        movhlps xmm0, xmm2
        movlps qword ptr [edi - 0xc], xmm2
        movss dword ptr [edi - 0x4], xmm0
        jne L28
    }

    return vectorsOut;
}

RwV3d *_rwIntelSSEV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        test eax, 0xf
        je L1e
        movups xmm3, xmmword ptr [eax]
        movups xmm4, xmmword ptr [eax + 0x10]
        movups xmm5, xmmword ptr [eax + 0x20]
        movups xmm6, xmmword ptr [eax + 0x30]
        jmp L2d
    L1e:
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
        movaps xmm6, xmmword ptr [eax + 0x30]
    L2d:
        shufps xmm3, xmm3, 0xa4
        mov eax, pointIn
        shufps xmm4, xmm4, 0xa4
        shufps xmm5, xmm5, 0xa4
        shufps xmm6, xmm6, 0xa4
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm6
        addps xmm2, xmm1
        mov eax, pointOut
        addps xmm2, xmm0
        movhlps xmm0, xmm2
        movlps qword ptr [eax], xmm2
        movss dword ptr [eax + 0x8], xmm0
    }

    return pointOut;
}

RwV3d *_rwIntelSSEV3dTransformPointAlignedMatrix(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
        movaps xmm6, xmmword ptr [eax + 0x30]
        shufps xmm3, xmm3, 0xa4
        mov eax, pointIn
        shufps xmm4, xmm4, 0xa4
        shufps xmm5, xmm5, 0xa4
        shufps xmm6, xmm6, 0xa4
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm6
        addps xmm2, xmm1
        mov eax, pointOut
        addps xmm2, xmm0
        movhlps xmm0, xmm2
        movlps qword ptr [eax], xmm2
        movss dword ptr [eax + 0x8], xmm0
    }

    return pointOut;
}

RwV3d *_rwIntelSSEV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        test eax, 0xf
        je L1a
        movups xmm3, xmmword ptr [eax]
        movups xmm4, xmmword ptr [eax + 0x10]
        movups xmm5, xmmword ptr [eax + 0x20]
        jmp L25
    L1a:
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
    L25:
        shufps xmm3, xmm3, 0xa4
        mov eax, vectorIn
        shufps xmm4, xmm4, 0xa4
        shufps xmm5, xmm5, 0xa4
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
        mov eax, vectorOut
        addps xmm2, xmm1
        movhlps xmm0, xmm2
        movlps qword ptr [eax], xmm2
        movss dword ptr [eax + 0x8], xmm0
    }

    return vectorOut;
}

RwV3d *_rwIntelSSEV3dTransformVectorAlignedMatrix(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
        shufps xmm3, xmm3, 0xa4
        mov eax, vectorIn
        shufps xmm4, xmm4, 0xa4
        shufps xmm5, xmm5, 0xa4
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
        addps xmm2, xmm1
        mov eax, vectorOut
        movhlps xmm0, xmm2
        movlps qword ptr [eax], xmm2
        movss dword ptr [eax + 0x8], xmm0
    }

    return vectorOut;
}

RwV3d *_rwIntelSSEP4V3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        mov ecx, numPoints
        test eax, 0xf
        je L23
        movups xmm3, xmmword ptr [eax]
        movups xmm4, xmmword ptr [eax + 0x10]
        movups xmm5, xmmword ptr [eax + 0x20]
        movups xmm6, xmmword ptr [eax + 0x30]
        jmp L32
    L23:
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
        movaps xmm6, xmmword ptr [eax + 0x30]
    L32:
        shufps xmm3, xmm3, 0xa4
        mov esi, pointsIn
        shufps xmm4, xmm4, 0xa4
        mov edi, pointsOut
        shufps xmm5, xmm5, 0xa4
        shufps xmm6, xmm6, 0xa4
    L48:
        movss xmm0, dword ptr [esi]
        movss xmm1, dword ptr [esi + 0x4]
        movss xmm2, dword ptr [esi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        add esi, 0xc
        addps xmm0, xmm6
        addps xmm2, xmm1
        add edi, 0xc
        addps xmm2, xmm0
        dec ecx
        movss dword ptr [edi - 0xc], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [edi - 0x8], xmm2
        movss dword ptr [edi - 0x4], xmm0
        jne L48
    }

    return pointsOut;
}

RwV3d *_rwIntelSSEP4V3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        mov ecx, numPoints
        test eax, 0xf
        je L1f
        movups xmm3, xmmword ptr [eax]
        movups xmm4, xmmword ptr [eax + 0x10]
        movups xmm5, xmmword ptr [eax + 0x20]
        jmp L2a
    L1f:
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
    L2a:
        shufps xmm3, xmm3, 0xa4
        mov esi, vectorsIn
        shufps xmm4, xmm4, 0xa4
        mov edi, vectorsOut
        shufps xmm5, xmm5, 0xa4
    L3c:
        movss xmm0, dword ptr [esi]
        movss xmm1, dword ptr [esi + 0x4]
        movss xmm2, dword ptr [esi + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        add esi, 0xc
        addps xmm1, xmm0
        add edi, 0xc
        addps xmm2, xmm1
        dec ecx
        movss dword ptr [edi - 0xc], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [edi - 0x8], xmm2
        movss dword ptr [edi - 0x4], xmm0
        jne L3c
    }

    return vectorsOut;
}

RwV3d *_rwIntelSSEP4V3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        test eax, 0xf
        je L1e
        movups xmm3, xmmword ptr [eax]
        movups xmm4, xmmword ptr [eax + 0x10]
        movups xmm5, xmmword ptr [eax + 0x20]
        movups xmm6, xmmword ptr [eax + 0x30]
        jmp L2d
    L1e:
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
        movaps xmm6, xmmword ptr [eax + 0x30]
    L2d:
        shufps xmm3, xmm3, 0xa4
        mov eax, pointIn
        shufps xmm4, xmm4, 0xa4
        shufps xmm5, xmm5, 0xa4
        shufps xmm6, xmm6, 0xa4
        movss xmm0, dword ptr [eax]
        movss xmm1, dword ptr [eax + 0x4]
        movss xmm2, dword ptr [eax + 0x8]
        shufps xmm0, xmm0, 0x0
        shufps xmm1, xmm1, 0x0
        shufps xmm2, xmm2, 0x0
        mulps xmm0, xmm3
        mulps xmm1, xmm4
        mulps xmm2, xmm5
        addps xmm0, xmm6
        addps xmm2, xmm1
        mov eax, pointOut
        addps xmm2, xmm0
        movss dword ptr [eax], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
    }

    return pointOut;
}

RwV3d *_rwIntelSSEP4V3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
{
    __asm
    {
        mov eax, matrix
        test eax, 0xf
        je L1a
        movups xmm3, xmmword ptr [eax]
        movups xmm4, xmmword ptr [eax + 0x10]
        movups xmm5, xmmword ptr [eax + 0x20]
        jmp L25
    L1a:
        movaps xmm3, xmmword ptr [eax]
        movaps xmm4, xmmword ptr [eax + 0x10]
        movaps xmm5, xmmword ptr [eax + 0x20]
    L25:
        shufps xmm3, xmm3, 0xa4
        mov eax, vectorIn
        shufps xmm4, xmm4, 0xa4
        shufps xmm5, xmm5, 0xa4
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
        mov eax, vectorOut
        addps xmm2, xmm1
        movss dword ptr [eax], xmm2
        movhlps xmm0, xmm2
        shufps xmm2, xmm2, 0xe5
        movss dword ptr [eax + 0x4], xmm2
        movss dword ptr [eax + 0x8], xmm0
    }

    return vectorOut;
}
#endif
