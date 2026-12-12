; RenderWare's x87 matrix multiplies: _rwIntelx86AsmMatrixMultiply is the rwMatrixMultFn (RWASMCALL, rwplcore.h)
; that d3d9device.c hands _rwMatrixSetMultFn when the CPU has no SSE. They were assembly in the original: the SDK's
; rwcore.lib has them as x86matml.obj, assembled by ML 6.15 (@comp.id 2a2263h) from driver/common/x86matml.asm into
; one _rwcseg segment, with the bytes this file gives. Names are the SDK's (rwplcore.h's typedef, the library's
; symbols, d3d9device.c's declaration); nothing in the game calls _rwX86AsmMatMul.
;
; Both work out dstMat = matA * matB, row by row: each row of dstMat is that row of matA, as a vector, times matB's
; 3x3, with matB's pos added to the last. Both keep the registers they use.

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

; one row of a matrix, as the loop below steps through them
ROW     equ 16

_rwcseg SEGMENT DWORD PUBLIC USE32 'CODE'

; void _rwX86AsmMatMul(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
; with no frame: right, up and at in a loop, and pos after it with matB's pos added
_rwX86AsmMatMul PROC C
        push    eax
        push    edx
        push    ebx
        mov     eax, [esp + 4 + 3 * 4]          ; dstMat
        mov     edx, [esp + 8 + 3 * 4]          ; matA
        mov     ebx, [esp + 12 + 3 * 4]         ; matB
        push    ecx
        mov     ecx, 3
nextRow:
        ; dstMat->row.x = row.x * matB->right.x + row.y * matB->up.x + row.z * matB->at.x, and .y and .z the same
        fld     [edx].RwV3d.x
        fmul    [ebx].RwMatrix.right.x
        fld     [edx].RwV3d.y
        fmul    [ebx].RwMatrix.up.x
        fld     [edx].RwV3d.z
        fmul    [ebx].RwMatrix.at.x
        fld     [edx].RwV3d.x
        fxch    st(1)
        faddp   st(2), st(0)
        fmul    [ebx].RwMatrix.right.y
        fxch    st(1)
        faddp   st(2), st(0)
        fld     [edx].RwV3d.y
        fmul    [ebx].RwMatrix.up.y
        fld     [edx].RwV3d.z
        fmul    [ebx].RwMatrix.at.y
        fld     [edx].RwV3d.x
        fxch    st(1)
        faddp   st(2), st(0)
        fmul    [ebx].RwMatrix.right.z
        fxch    st(1)
        faddp   st(2), st(0)
        fld     [edx].RwV3d.y
        fmul    [ebx].RwMatrix.up.z
        fld     [edx].RwV3d.z
        fmul    [ebx].RwMatrix.at.z
        fxch    st(4)
        fstp    [eax].RwV3d.x
        faddp   st(3), st(0)
        fxch    st(1)
        fstp    [eax].RwV3d.y
        faddp   st(1), st(0)
        lea     edx, [edx + ROW]
        dec     ecx
        fstp    [eax].RwV3d.z
        lea     eax, [eax + ROW]
        jnz     nextRow
        ; pos: the same, plus matB->pos
        fld     [edx].RwV3d.x
        fmul    [ebx].RwMatrix.right.x
        fld     [edx].RwV3d.y
        fxch    st(1)
        fadd    [ebx].RwMatrix.pos.x
        fxch    st(1)
        fmul    [ebx].RwMatrix.up.x
        fld     [edx].RwV3d.z
        fmul    [ebx].RwMatrix.at.x
        fld     [edx].RwV3d.x
        fxch    st(1)
        faddp   st(2), st(0)
        fmul    [ebx].RwMatrix.right.y
        fxch    st(1)
        faddp   st(2), st(0)
        fld     [edx].RwV3d.y
        fxch    st(1)
        fadd    [ebx].RwMatrix.pos.y
        fxch    st(1)
        fmul    [ebx].RwMatrix.up.y
        fld     [edx].RwV3d.z
        fmul    [ebx].RwMatrix.at.y
        fld     [edx].RwV3d.x
        fxch    st(1)
        faddp   st(2), st(0)
        fmul    [ebx].RwMatrix.right.z
        fxch    st(1)
        faddp   st(2), st(0)
        fld     [edx].RwV3d.y
        fxch    st(1)
        fadd    [ebx].RwMatrix.pos.z
        fxch    st(1)
        fmul    [ebx].RwMatrix.up.z
        fld     [edx].RwV3d.z
        fmul    [ebx].RwMatrix.at.z
        fxch    st(4)
        fstp    [eax].RwV3d.x
        faddp   st(3), st(0)
        fxch    st(1)
        fstp    [eax].RwV3d.y
        faddp   st(1), st(0)
        fstp    [eax].RwV3d.z
        pop     ecx
        pop     ebx
        pop     edx
        pop     eax
        ret
_rwX86AsmMatMul ENDP

; void _rwIntelx86AsmMatrixMultiply(RwMatrix *dstMat, const RwMatrix *matA, const RwMatrix *matB)
; with a frame, and unrolled: each of matA's rows is loaded while the one before is stored
_rwIntelx86AsmMatrixMultiply PROC C dstMat:PTR RwMatrix, matA:PTR RwMatrix, matB:PTR RwMatrix
        push    ebp
        mov     ebp, esp
        push    eax
        push    ebx
        push    ecx
        mov     ebx, matB
        mov     eax, matA
        mov     ecx, dstMat
        ; right
        fld     [eax].RwMatrix.right.z
        fld     [eax].RwMatrix.right.y
        fld     [eax].RwMatrix.right.x
        fld     [ebx].RwMatrix.right.x
        fmul    st(0), st(1)
        fld     [ebx].RwMatrix.up.x
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.x
        fmul    st(0), st(4)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.right.y
        fmul    st(0), st(2)
        fxch    st(1)
        fstp    [ecx].RwMatrix.right.x
        fld     [ebx].RwMatrix.up.y
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.y
        fmul    st(0), st(4)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.right.z
        fmulp   st(2), st(0)
        fstp    [ecx].RwMatrix.right.y
        fld     [ebx].RwMatrix.up.z
        fmulp   st(2), st(0)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.z
        fmulp   st(2), st(0)
        faddp   st(1), st(0)
        ; up
        fld     [eax].RwMatrix.up.z
        fxch    st(1)
        fld     [eax].RwMatrix.up.y
        fxch    st(1)
        fld     [eax].RwMatrix.up.x
        fxch    st(1)
        fstp    [ecx].RwMatrix.right.z
        fld     [ebx].RwMatrix.right.x
        fmul    st(0), st(1)
        fld     [ebx].RwMatrix.up.x
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.x
        fmul    st(0), st(4)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.right.y
        fmul    st(0), st(2)
        fxch    st(1)
        fstp    [ecx].RwMatrix.up.x
        fld     [ebx].RwMatrix.up.y
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.y
        fmul    st(0), st(4)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.right.z
        fmulp   st(2), st(0)
        fstp    [ecx].RwMatrix.up.y
        fld     [ebx].RwMatrix.up.z
        fmulp   st(2), st(0)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.z
        fmulp   st(2), st(0)
        faddp   st(1), st(0)
        ; at
        fld     [eax].RwMatrix.at.z
        fxch    st(1)
        fld     [eax].RwMatrix.at.y
        fxch    st(1)
        fld     [eax].RwMatrix.at.x
        fxch    st(1)
        fstp    [ecx].RwMatrix.up.z
        fld     [ebx].RwMatrix.right.x
        fmul    st(0), st(1)
        fld     [ebx].RwMatrix.up.x
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.x
        fmul    st(0), st(4)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.right.y
        fmul    st(0), st(2)
        fxch    st(1)
        fstp    [ecx].RwMatrix.at.x
        fld     [ebx].RwMatrix.up.y
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.y
        fmul    st(0), st(4)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.right.z
        fmulp   st(2), st(0)
        fstp    [ecx].RwMatrix.at.y
        fld     [ebx].RwMatrix.up.z
        fmulp   st(2), st(0)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.z
        fmulp   st(2), st(0)
        faddp   st(1), st(0)
        ; pos, with matB's pos added
        fld     [eax].RwMatrix.pos.z
        fxch    st(1)
        fld     [eax].RwMatrix.pos.y
        fxch    st(1)
        fld     [eax].RwMatrix.pos.x
        fxch    st(1)
        fstp    [ecx].RwMatrix.at.z
        fld     [ebx].RwMatrix.right.x
        fmul    st(0), st(1)
        fld     [ebx].RwMatrix.up.x
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.x
        fmul    st(0), st(4)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.pos.x
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.right.y
        fmul    st(0), st(2)
        fxch    st(1)
        fstp    [ecx].RwMatrix.pos.x
        fld     [ebx].RwMatrix.up.y
        fmul    st(0), st(3)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.y
        fmul    st(0), st(4)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.pos.y
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.right.z
        fmulp   st(2), st(0)
        fstp    [ecx].RwMatrix.pos.y
        fld     [ebx].RwMatrix.up.z
        fmulp   st(2), st(0)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.at.z
        fmulp   st(2), st(0)
        faddp   st(1), st(0)
        fld     [ebx].RwMatrix.pos.z
        faddp   st(1), st(0)
        fstp    [ecx].RwMatrix.pos.z
        pop     ecx
        pop     ebx
        pop     eax
        pop     ebp
        ret
_rwIntelx86AsmMatrixMultiply ENDP

_rwcseg ENDS
        END
