#include <string.h>

#include <windows.h>

#include <rwcore.h>

#if defined(GTA_PORT)
#include "portcpu.h"
#endif

/* The file's RCS id, which the exe holds with these bytes */
static const char rcsid[] = "@@(#)$Id: //RenderWare/RW36Active/rwsdk/driver/common/cpuext.c#1 $";

/* CPU feature queries (the SDK's driver/common/cpuext.obj in rwcore.lib, stamped 48 build 9044, which has the same bytes
   as the game). Android's cpuext.cpp has the names and signatures, with no x86 to ask; the bodies are inline cpuid from
   the asm */

/* cpuid's own numbers: leaf 0 gives the vendor (12 characters in ebx, edx, ecx), leaf 1 the family and model (eax's
   bits 8-11 and 4-7) and the feature bits in edx, the extended leaves 0x80000002-4 the 48-character brand string and
   0x80000001 AMD's extended features (bit 31 3DNow!). The family and model cases are Intel's and AMD's numbers for the
   processors their strings name, and the Windows versions (5.2, 5.1, 5.0, 4.x; 4.0, 4.10, 4.90) are those of the
   names printed beside them. 0x00200000 is EFLAGS' ID bit, which can be toggled where cpuid exists */
#define CPUIDFEATUREMMX 0x00800000 /* real name unknown: cpuid 1's edx bit 23 */
#define CPUIDFEATURESSEORSSE2 0x06000000 /* real name unknown: cpuid 1's edx bits 25 (SSE) and 26 (SSE2) */
#define CPUIDFEATURESSE2 0x04000000 /* real name unknown: cpuid 1's edx bit 26 */

/* The processor's name, as text: the brand string where cpuid has one, or else a name from the vendor, family and
   model. Android's cpuext.cpp has the signature, with no x86 to ask; the body is from the asm. AMD's family 6 model 4
   has a case of its own with the same strcpy as the default (the SDK object's labels share one block for them, but the
   jump table keeps an entry for 4): with `case 4: default:` on one body VC6 makes a compare chain of cases 1 to 3 */
void _rwCPUGetCPUName(RwChar *cpuName)
{
    RwInt32 result;

    cpuName[0] = '\0';
    result = 0;

#if !defined(GTA_PORT)
    __asm
    {
        push ebx
        pushf
        pop eax
        mov ebx, eax
        xor eax, 0x00200000
        push eax
        popf
        pushf
        pop eax
        xor eax, ebx
        je noCPUID
        mov result, 1
    noCPUID:
        push ebx
        popf
        pop ebx
    }
#else
    /* the ports' (#4472): cpuid as an intrinsic (every x86-64 processor has it) */
    {
        unsigned int regs[4];

        result = _rwPortCPUID(0, regs);
    }
#endif

    if (result)
    {

        result = 0;

        /* the brand string, with its leading spaces taken off, or else the vendor's name, which only that sets result for */
#if !defined(GTA_PORT)
        __asm
        {
            mov eax, 0x80000000
            xor ebx, ebx
            xor ecx, ecx
            xor edx, edx
            cpuid
            cmp eax, 0x80000004
            jb noBrand
            mov edi, cpuName
            mov eax, 0x80000002
            cpuid
            mov [edi], eax
            mov [edi + 4], ebx
            mov [edi + 8], ecx
            mov [edi + 12], edx
            mov eax, 0x80000003
            cpuid
            mov [edi + 16], eax
            mov [edi + 20], ebx
            mov [edi + 24], ecx
            mov [edi + 28], edx
            mov eax, 0x80000004
            cpuid
            mov [edi + 32], eax
            mov [edi + 36], ebx
            mov [edi + 40], ecx
            mov [edi + 44], edx
            mov byte ptr [edi + 48], 0
            xor edx, edx
        skipSpaces:
            mov al, [edi + edx]
            cmp al, ' '
            jne spacesSkipped
            inc edx
            jmp skipSpaces
        spacesSkipped:
            test edx, edx
            je done
            lea esi, [edi + edx]
            mov ecx, 49
            sub ecx, edx
            rep movsb
            jmp done
        noBrand:
            mov eax, 0
            xor ebx, ebx
            xor ecx, ecx
            xor edx, edx
            cpuid
            mov eax, cpuName
            mov [eax], ebx
            mov [eax + 4], edx
            mov [eax + 8], ecx
            mov byte ptr [eax + 12], 0
            mov result, 1
        done:
        }
#else
        {
            unsigned int regs[4];
            RwInt32 spaces;

            if (_rwPortCPUID(0x80000004, regs))
            {
                _rwPortCPUID(0x80000002, regs);
                memcpy(cpuName, regs, 16);
                _rwPortCPUID(0x80000003, regs);
                memcpy(cpuName + 16, regs, 16);
                _rwPortCPUID(0x80000004, regs);
                memcpy(cpuName + 32, regs, 16);
                cpuName[48] = '\0';

                for (spaces = 0; cpuName[spaces] == ' '; spaces++)
                    ;

                if (spaces)
                {
                    memmove(cpuName, cpuName + spaces, 49 - spaces);
                }
            }
            else
            {
                _rwPortCPUID(0, regs);
                memcpy(cpuName, &regs[1], 4);
                memcpy(cpuName + 4, &regs[3], 4);
                memcpy(cpuName + 8, &regs[2], 4);
                cpuName[12] = '\0';
                result = 1;
            }
        }
#endif


        if (result)
        {
            RwInt32 family;
            RwInt32 model;
            RwInt32 haveCPUID;
            RwInt32 *pFamily;
            RwInt32 *pModel;

            pModel = &model;
            pFamily = &family;
            family = 0;
            model = 0;
            haveCPUID = 0;

#if !defined(GTA_PORT)
            __asm
            {
                push ebx
                pushf
                pop eax
                mov ebx, eax
                xor eax, 0x00200000
                push eax
                popf
                pushf
                pop eax
                xor eax, ebx
                je noCPUID2
                mov haveCPUID, 1
            noCPUID2:
                push ebx
                popf
                pop ebx
            }
#else
            {
                unsigned int regs[4];

                haveCPUID = _rwPortCPUID(0, regs);
            }
#endif

            if (haveCPUID)
            {
                /* the extended signature if there is one, or else the standard one */
#if !defined(GTA_PORT)
                __asm
                {
                    mov eax, 0x80000000
                    xor ebx, ebx
                    xor ecx, ecx
                    xor edx, edx
                    cpuid
                    cmp eax, 0x80000001
                    jb standard
                    mov eax, 0x80000001
                    xor ebx, ebx
                    xor ecx, ecx
                    xor edx, edx
                    cpuid
                    test eax, eax
                    jne haveSignature
                standard:
                    mov eax, 1
                    xor ebx, ebx
                    xor ecx, ecx
                    xor edx, edx
                    cpuid
                haveSignature:
                    mov ebx, eax
                    mov esi, pFamily
                    mov edi, pModel
                    shr eax, 8
                    shr ebx, 4
                    and eax, 0x0f
                    and ebx, 0x0f
                    mov [esi], eax
                    mov [edi], ebx
                }
#else
                {
                    unsigned int regs[4];

                    if (!_rwPortCPUID(0x80000001, regs) || !regs[0])
                    {
                        _rwPortCPUID(1, regs);
                    }

                    *pFamily = (RwInt32)((regs[0] >> 8) & 0x0f);
                    *pModel = (RwInt32)((regs[0] >> 4) & 0x0f);
                }
#endif
            }

            if (!memcmp(cpuName, "GenuineIntel", 12))
            {
                switch (family)
                {
                    case 4:
                        strcpy(cpuName, "Intel 486");
                        break;
                    case 5:
                        if (model == 4 || model == 8)
                        {
                            strcpy(cpuName, "Intel Pentium MMX");
                        }
                        else
                        {
                            strcpy(cpuName, "Intel Pentium");
                        }
                        break;
                    case 6:
                        switch (model)
                        {
                            case 0:
                            case 1:
                                strcpy(cpuName, "Intel Pentium Pro");
                                break;
                            case 3:
                            case 5:
                                strcpy(cpuName, "Intel Pentium II");
                                break;
                            case 6:
                                strcpy(cpuName, "Intel Celeron");
                                break;
                            case 7:
                            case 8:
                                strcpy(cpuName, "Intel Pentium III");
                                break;
                            case 10:
                                strcpy(cpuName, "Intel Pentium III Xeon");
                                break;
                        }
                        break;
                    case 15:
                        strcpy(cpuName, "Intel Pentium 4");
                        break;
                }
            }
            else if (!memcmp(cpuName, "AuthenticAMD", 12) || !memcmp(cpuName, "AMD ISBETTER", 12))
            {
                switch (family)
                {
                    case 4:
                        strcpy(cpuName, "AMD 486");
                        break;
                    case 5:
                        switch (model)
                        {
                            case 0:
                            case 1:
                            case 2:
                            case 3:
                                strcpy(cpuName, "AMD K5");
                                break;
                            case 4:
                            case 5:
                            case 6:
                            case 7:
                                strcpy(cpuName, "AMD K6");
                                break;
                            case 8:
                                strcpy(cpuName, "AMD K6 2");
                                break;
                            case 9:
                            case 13:
                                strcpy(cpuName, "AMD K6 III");
                                break;
                        }
                        break;
                    case 6:
                        switch (model)
                        {
                            case 1:
                            case 2:
                                strcpy(cpuName, "AMD Athlon");
                                break;
                            case 3:
                                strcpy(cpuName, "AMD Duron");
                                break;
                            case 4:
                                strcpy(cpuName, "AMD Athlon");
                                break;
                            default:
                                strcpy(cpuName, "AMD Athlon");
                                break;
                        }
                        break;
                }
            }
        }
    }
}

RwBool _rwCPUHaveMMX(void)
{
    RwUInt32 features = 0;
    RwBool result = FALSE;

    /* whether EFLAGS' ID bit can be toggled, which is whether there's cpuid. pushf and popf are the 16-bit forms, as in
       the original, so this only ever sees the low word of EFLAGS */
#if !defined(GTA_PORT)
    __asm
    {
        push ebx
        pushf
        pop eax
        mov ebx, eax
        xor eax, 0x00200000
        push eax
        popf
        pushf
        pop eax
        xor eax, ebx
        je noCPUID
        mov features, 1
    noCPUID:
        push ebx
        popf
        pop ebx
    }
#else
    {
        unsigned int regs[4];

        features = _rwPortCPUID(0, regs);
    }
#endif

    if (features)
    {
        features = 0;

#if !defined(GTA_PORT)
        __asm
        {
            mov eax, 1
            xor ebx, ebx
            xor ecx, ecx
            xor edx, edx
            cpuid
            mov features, edx
        }
#else
        {
            unsigned int regs[4];

            _rwPortCPUID(1, regs);
            features = regs[3];
        }
#endif

        result = (features & CPUIDFEATUREMMX) != 0;
    }

    return result;
}

RwBool _rwCPUHaveSSE(void)
{
    RwUInt32 features = 0;
    RwBool result = FALSE;

#if !defined(GTA_PORT)
    __asm
    {
        push ebx
        pushf
        pop eax
        mov ebx, eax
        xor eax, 0x00200000
        push eax
        popf
        pushf
        pop eax
        xor eax, ebx
        je noCPUID
        mov features, 1
    noCPUID:
        push ebx
        popf
        pop ebx
    }
#else
    {
        unsigned int regs[4];

        features = _rwPortCPUID(0, regs);
    }
#endif

    if (features)
    {
        features = 0;

#if !defined(GTA_PORT)
        __asm
        {
            mov eax, 1
            xor ebx, ebx
            xor ecx, ecx
            xor edx, edx
            cpuid
            mov features, edx
        }
#else
        {
            unsigned int regs[4];

            _rwPortCPUID(1, regs);
            features = regs[3];
        }
#endif

        result = (features & CPUIDFEATURESSEORSSE2) != 0;
    }

    return result;
}

RwBool _rwCPUHaveSSE2(void)
{
    RwUInt32 features = 0;
    RwBool result = FALSE;

#if !defined(GTA_PORT)
    __asm
    {
        push ebx
        pushf
        pop eax
        mov ebx, eax
        xor eax, 0x00200000
        push eax
        popf
        pushf
        pop eax
        xor eax, ebx
        je noCPUID
        mov features, 1
    noCPUID:
        push ebx
        popf
        pop ebx
    }
#else
    {
        unsigned int regs[4];

        features = _rwPortCPUID(0, regs);
    }
#endif

    if (features)
    {
        features = 0;

#if !defined(GTA_PORT)
        __asm
        {
            mov eax, 1
            xor ebx, ebx
            xor ecx, ecx
            xor edx, edx
            cpuid
            mov features, edx
        }
#else
        {
            unsigned int regs[4];

            _rwPortCPUID(1, regs);
            features = regs[3];
        }
#endif

        result = (features & CPUIDFEATURESSE2) != 0;
    }

    return result;
}

/* features signed and bit 31 as (1 << 31), where the other three tests have an RwUInt32 and a hex mask. The SDK's
   cpuext.obj tests bit 31 with and/neg/sbb/neg, and under VC6 9044, that object's compiler, every unsigned form (!= 0,
   ?:, an if, 1UL << 31, 0x80000000L) gives a shr by 31, 0x7a bytes against 0x90; only a signed variable with a signed
   mask keeps the and. The siblings test lower bits, where signedness changes no code */
RwBool _rwCPUHave3DNow(void)
{
    RwInt32 features = 0;
    RwBool result = FALSE;

#if !defined(GTA_PORT)
    __asm
    {
        push ebx
        pushf
        pop eax
        mov ebx, eax
        xor eax, 0x00200000
        push eax
        popf
        pushf
        pop eax
        xor eax, ebx
        je noCPUID
        mov features, 1
    noCPUID:
        push ebx
        popf
        pop ebx
    }
#else
    {
        unsigned int regs[4];

        features = _rwPortCPUID(0, regs);
    }
#endif

    if (features)
    {
        features = 0;

        /* whether there are extended functions */
#if !defined(GTA_PORT)
        __asm
        {
            mov eax, 0x80000000
            xor ebx, ebx
            xor ecx, ecx
            xor edx, edx
            cpuid
            cmp eax, 0x80000000
            jbe noExtended
            mov features, 1
        noExtended:
        }
#else
        {
            unsigned int regs[4];

            features = _rwPortCPUID(0x80000001, regs);
        }
#endif

        if (features)
        {
            features = 0;

#if !defined(GTA_PORT)
            __asm
            {
                mov eax, 0x80000001
                xor ebx, ebx
                xor ecx, ecx
                xor edx, edx
                cpuid
                mov features, edx
            }
#else
            {
                unsigned int regs[4];

                _rwPortCPUID(0x80000001, regs);
                features = (RwInt32)regs[3];
            }
#endif

            result = (features & (1 << 31)) != 0;
        }
    }

    return result;
}

/* The operating system's name and version, as text: in the SDK's object, not in Android's */
RwBool _rwCPUGetOSName(RwChar *osName)
{
    OSVERSIONINFOEX osvi;
    BOOL bOsVersionInfoEx;

    osName[0] = '\0';

    memset(&osvi, 0, sizeof(OSVERSIONINFOEX));
    osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFOEX);

    if (!(bOsVersionInfoEx = GetVersionEx((OSVERSIONINFO *)&osvi)))
    {
        osvi.dwOSVersionInfoSize = sizeof(OSVERSIONINFO);
        if (!GetVersionEx((OSVERSIONINFO *)&osvi))
        {
            return FALSE;
        }
    }

    switch (osvi.dwPlatformId)
    {
        case VER_PLATFORM_WIN32_NT:
        {
            if (osvi.dwMajorVersion == 5 && osvi.dwMinorVersion == 2)
            {
                osName += rwsprintf(osName, "Microsoft Windows .NET Server 2003 family, ");
            }
            else if (osvi.dwMajorVersion == 5 && osvi.dwMinorVersion == 1)
            {
                osName += rwsprintf(osName, "Microsoft Windows XP ");
            }
            else if (osvi.dwMajorVersion == 5 && osvi.dwMinorVersion == 0)
            {
                osName += rwsprintf(osName, "Microsoft Windows 2000 ");
            }
            else if (osvi.dwMajorVersion <= 4)
            {
                osName += rwsprintf(osName, "Microsoft Windows NT ");
            }

            if (osvi.dwMajorVersion <= 4)
            {
                osName += rwsprintf(osName, "%d.%d ", osvi.dwMajorVersion, osvi.dwMinorVersion);
            }

            if (bOsVersionInfoEx && osvi.wServicePackMajor)
            {
                if (osvi.wServicePackMinor)
                {
                    rwsprintf(osName, "Service Pack %d.%d", osvi.wServicePackMajor, osvi.wServicePackMinor);
                }
                else
                {
                    rwsprintf(osName, "Service Pack %d", osvi.wServicePackMajor);
                }
            }
            break;
        }

        case VER_PLATFORM_WIN32_WINDOWS:
        {
            if (osvi.dwMajorVersion == 4 && osvi.dwMinorVersion == 0)
            {
                osName += rwsprintf(osName, "Microsoft Windows 95 ");
                if (osvi.szCSDVersion[1] == 'C' || osvi.szCSDVersion[1] == 'B')
                {
                    rwsprintf(osName, "OSR2 ");
                }
            }
            else if (osvi.dwMajorVersion == 4 && osvi.dwMinorVersion == 10)
            {
                osName += rwsprintf(osName, "Microsoft Windows 98 ");
                if (osvi.szCSDVersion[1] == 'A')
                {
                    rwsprintf(osName, "SE ");
                }
            }
            else if (osvi.dwMajorVersion == 4 && osvi.dwMinorVersion == 90)
            {
                rwsprintf(osName, "Microsoft Windows Millennium Edition");
            }
            break;
        }
    }

    return TRUE;
}
