; The x87 control word as RenderWare wants it: single precision with every exception masked, set when the engine
; starts and put back when it stops. This was assembly in the original: the SDK's rwcore.lib has it as baprocfp.obj,
; assembled by ML 6.15 (@comp.id 2a2263h) from driver/common/baprocfp.asm into one _rwcseg segment and 8 bytes of
; _rwdseg, with the bytes this file gives. Names are the SDK's (the library's symbols, d3d9device.c's declarations).

        .686p
        ; FLAT without .model: ML 7 gives .model flat an empty .text and .data, 16-aligned, which the SDK's object
        ; (ML 6.15) hasn't, and LINK aligns the next object's .data to them
        assume cs:FLAT, ds:FLAT, es:FLAT, ss:FLAT, fs:nothing, gs:nothing
        option casemap:none

; of the control word: the precision control field, and the six exception masks
PRECISION_CONTROL equ 0300h
EXCEPTION_MASKS   equ 003Fh

_rwdseg SEGMENT DWORD PUBLIC USE32 'DATA'
_rwFPUCtrl      dd 0                    ; the control word as RenderWare sets it
_rwFPUSaveState dd 0                    ; the one it found, which _rwProcessorRelease puts back
_rwdseg ENDS

_rwcseg SEGMENT DWORD PUBLIC USE32 'CODE'

; void _rwProcessorInitialize(void)
; keeps the control word in _rwFPUSaveState, and sets single precision with all exceptions masked
_rwProcessorInitialize PROC C
        push    eax
        fstcw   word ptr _rwFPUCtrl
        mov     eax, _rwFPUCtrl
        mov     _rwFPUSaveState, eax
        and     eax, NOT PRECISION_CONTROL      ; 00: single precision
        or      eax, EXCEPTION_MASKS
        mov     _rwFPUCtrl, eax
        fldcw   word ptr _rwFPUCtrl
        pop     eax
        ret
_rwProcessorInitialize ENDP

; void _rwProcessorRelease(void)
; puts back the control word _rwProcessorInitialize found
_rwProcessorRelease PROC C
        fldcw   word ptr _rwFPUSaveState
        ret
_rwProcessorRelease ENDP

; void _rwProcessorForceSinglePrecision(void)
; sets single precision with all exceptions masked again, keeping nothing: _rwD3D9CameraBeginUpdate's first call
_rwProcessorForceSinglePrecision PROC C
        fstcw   word ptr _rwFPUCtrl
        and     _rwFPUCtrl, NOT PRECISION_CONTROL
        or      _rwFPUCtrl, EXCEPTION_MASKS
        fldcw   word ptr _rwFPUCtrl
        ret
_rwProcessorForceSinglePrecision ENDP

_rwcseg ENDS
        END
