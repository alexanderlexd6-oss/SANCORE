; RenderWare's x87 transforms of points and vectors by a matrix, the rwVectorMultFn and rwVectorsMultFn that
; d3d9device.c hands _rwVectorSetMultFn when the CPU has no SSE. They were assembly in the original: the SDK's
; rwcore.lib has them as x86matvc.obj, assembled by ML 6.15 (@comp.id 2a2263h) from driver/common/x86matvc.asm into
; one _rwcseg segment, with the bytes this file gives. Names are the SDK's (rwplcore.h's typedefs, the library's
; symbols, d3d9device.c's declarations).
;
; Each keeps the registers it uses, eax included, and returns its second argument (pointIn or pointsIn), as the
; original does.

        .686p
        ; FLAT without .model: ML 7 gives .model flat an empty .text and .data, 16-aligned, which the SDK's object
        ; (ML 6.15) hasn't, and LINK aligns the next object's .data to them
        assume cs:FLAT, ds:FLAT, es:FLAT, ss:FLAT, fs:nothing, gs:nothing
        option casemap:none
        option prologue:none
        option epilogue:none

RwV3d STRUCT
x       REAL4 ?
y       REAL4 ?
z       REAL4 ?
RwV3d ENDS

; rwplcore.h's RwMatrixTag: four rows of 16 bytes
RwMatrix STRUCT
right   RwV3d <>
flags   DWORD ?
up      RwV3d <>
pad1    DWORD ?
at      RwV3d <>
pad2    DWORD ?
pos     RwV3d <>
pad3    DWORD ?
RwMatrix ENDS

_rwcseg SEGMENT DWORD PUBLIC USE32 'CODE'

; RwV3d *_rwIntelx86AsmV3dTransformPoints(RwV3d *pointsOut, const RwV3d *pointsIn, RwInt32 numPoints,
;                                         const RwMatrix *matrix)
; pointsOut[i] = pointsIn[i].x * right + pointsIn[i].y * up + pointsIn[i].z * at + pos, for each of numPoints
_rwIntelx86AsmV3dTransformPoints PROC C pointsOut:PTR RwV3d, pointsIn:PTR RwV3d, numPoints:SDWORD, matrix:PTR RwMatrix
        push    ebp
        mov     ebp, esp
        push    eax
        push    ebx
        push    ecx
        push    edx
        mov     ebx, matrix
        mov     ecx, numPoints
        mov     eax, pointsIn
        mov     edx, pointsOut
nextPoint:
        ; x * right, kept as the three sums' first terms
        fld     [eax].RwV3d.x
        fld     [ebx].RwMatrix.right.x
        fmul    st(0), st(1)
        fld     [ebx].RwMatrix.right.y
        fmul    st(0), st(2)
        fld     [ebx].RwMatrix.right.z
        fmulp   st(3), st(0)
        ; + y * up
        fld     [eax].RwV3d.y
        fld     [ebx].RwMatrix.up.x
        fmul    st(0), st(1)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.up.y
        fmul    st(0), st(1)
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.up.z
        fmulp   st(1), st(0)
        faddp   st(3), st(0)
        ; + z * at + pos
        fld     [eax].RwV3d.z
        fld     [ebx].RwMatrix.at.x
        fmul    st(0), st(1)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.pos.x
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.at.y
        fmul    st(0), st(1)
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.pos.y
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.at.z
        fmulp   st(1), st(0)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.pos.z
        faddp   st(3), st(0)
        fxch    st(1)
        fstp    [edx].RwV3d.x
        fstp    [edx].RwV3d.y
        fstp    [edx].RwV3d.z
        add     eax, SIZEOF RwV3d
        add     edx, SIZEOF RwV3d
        dec     ecx
        jnz     nextPoint
        pop     edx
        pop     ecx
        pop     ebx
        pop     eax
        pop     ebp
        mov     eax, [esp + 8]          ; pointsIn
        ret
_rwIntelx86AsmV3dTransformPoints ENDP

; RwV3d *_rwIntelx86AsmV3dTransformVectors(RwV3d *vectorsOut, const RwV3d *vectorsIn, RwInt32 numPoints,
;                                          const RwMatrix *matrix)
; the same without pos: vectorsOut[i] = vectorsIn[i].x * right + vectorsIn[i].y * up + vectorsIn[i].z * at
_rwIntelx86AsmV3dTransformVectors PROC C vectorsOut:PTR RwV3d, vectorsIn:PTR RwV3d, numPoints:SDWORD, matrix:PTR RwMatrix
        push    ebp
        mov     ebp, esp
        push    eax
        push    ebx
        push    ecx
        push    edx
        mov     ebx, matrix
        mov     ecx, numPoints
        mov     eax, vectorsIn
        mov     edx, vectorsOut
nextVector:
        fld     [eax].RwV3d.x
        fld     [ebx].RwMatrix.right.x
        fmul    st(0), st(1)
        fld     [ebx].RwMatrix.right.y
        fmul    st(0), st(2)
        fld     [ebx].RwMatrix.right.z
        fmulp   st(3), st(0)
        fld     [eax].RwV3d.y
        fld     [ebx].RwMatrix.up.x
        fmul    st(0), st(1)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.up.y
        fmul    st(0), st(1)
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.up.z
        fmulp   st(1), st(0)
        faddp   st(3), st(0)
        fld     [eax].RwV3d.z
        fld     [ebx].RwMatrix.at.x
        fmul    st(0), st(1)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.at.y
        fmul    st(0), st(1)
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.at.z
        fmulp   st(1), st(0)
        faddp   st(3), st(0)
        fxch    st(1)
        fstp    [edx].RwV3d.x
        fstp    [edx].RwV3d.y
        fstp    [edx].RwV3d.z
        add     eax, SIZEOF RwV3d
        add     edx, SIZEOF RwV3d
        dec     ecx
        jnz     nextVector
        pop     edx
        pop     ecx
        pop     ebx
        pop     eax
        pop     ebp
        mov     eax, [esp + 8]          ; vectorsIn
        ret
_rwIntelx86AsmV3dTransformVectors ENDP

; RwV3d *_rwIntelx86AsmV3dTransformPoint(RwV3d *pointOut, const RwV3d *pointIn, const RwMatrix *matrix)
; one point: *pointOut = pointIn->x * right + pointIn->y * up + pointIn->z * at + pos
_rwIntelx86AsmV3dTransformPoint PROC C pointOut:PTR RwV3d, pointIn:PTR RwV3d, matrix:PTR RwMatrix
        push    ebp
        mov     ebp, esp
        push    edx
        push    ebx
        push    eax
        mov     ebx, matrix
        mov     eax, pointIn
        mov     edx, pointOut
        fld     [eax].RwV3d.x
        fld     [ebx].RwMatrix.right.x
        fmul    st(0), st(1)
        fld     [ebx].RwMatrix.right.y
        fmul    st(0), st(2)
        fld     [ebx].RwMatrix.right.z
        fmulp   st(3), st(0)
        fld     [eax].RwV3d.y
        fld     [ebx].RwMatrix.up.x
        fmul    st(0), st(1)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.up.y
        fmul    st(0), st(1)
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.up.z
        fmulp   st(1), st(0)
        faddp   st(3), st(0)
        fld     [eax].RwV3d.z
        fld     [ebx].RwMatrix.at.x
        fmul    st(0), st(1)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.pos.x
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.at.y
        fmul    st(0), st(1)
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.pos.y
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.at.z
        fmulp   st(1), st(0)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.pos.z
        faddp   st(3), st(0)
        fxch    st(1)
        fstp    [edx].RwV3d.x
        fstp    [edx].RwV3d.y
        fstp    [edx].RwV3d.z
        pop     eax
        pop     ebx
        pop     edx
        pop     ebp
        mov     eax, [esp + 8]          ; pointIn
        ret
_rwIntelx86AsmV3dTransformPoint ENDP

; RwV3d *_rwIntelx86AsmV3dTransformVector(RwV3d *vectorOut, const RwV3d *vectorIn, const RwMatrix *matrix)
; one vector: *vectorOut = vectorIn->x * right + vectorIn->y * up + vectorIn->z * at
_rwIntelx86AsmV3dTransformVector PROC C vectorOut:PTR RwV3d, vectorIn:PTR RwV3d, matrix:PTR RwMatrix
        push    ebp
        mov     ebp, esp
        push    edx
        push    ebx
        push    eax
        mov     ebx, matrix
        mov     eax, vectorIn
        mov     edx, vectorOut
        fld     [eax].RwV3d.x
        fld     [ebx].RwMatrix.right.x
        fmul    st(0), st(1)
        fld     [ebx].RwMatrix.right.y
        fmul    st(0), st(2)
        fld     [ebx].RwMatrix.right.z
        fmulp   st(3), st(0)
        fld     [eax].RwV3d.y
        fld     [ebx].RwMatrix.up.x
        fmul    st(0), st(1)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.up.y
        fmul    st(0), st(1)
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.up.z
        fmulp   st(1), st(0)
        faddp   st(3), st(0)
        fld     [eax].RwV3d.z
        fld     [ebx].RwMatrix.at.x
        fmul    st(0), st(1)
        faddp   st(3), st(0)
        fld     [ebx].RwMatrix.at.y
        fmul    st(0), st(1)
        faddp   st(2), st(0)
        fld     [ebx].RwMatrix.at.z
        fmulp   st(1), st(0)
        faddp   st(3), st(0)
        fxch    st(1)
        fstp    [edx].RwV3d.x
        fstp    [edx].RwV3d.y
        fstp    [edx].RwV3d.z
        pop     eax
        pop     ebx
        pop     edx
        pop     ebp
        mov     eax, [esp + 8]          ; vectorIn
        ret
_rwIntelx86AsmV3dTransformVector ENDP

_rwcseg ENDS
        END
