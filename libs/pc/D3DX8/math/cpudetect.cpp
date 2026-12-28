/* cpudetect.cpp: which extra instructions the processor has, and with that, which functions D3DX's mathematics uses. Microsoft's own part of D3DX; written anew from the library's code. The names of the functions and of the
 * two variables are the library's, those of the parameters and local variables are ours. */
#include "d3dxmath.h"

/* What the processor answers to cpuid with 1 in eax: bits of edx. (The names are ours) */
#define CPUID_MMX       0x00800000
#define CPUID_SSE       0x02000000
#define CPUID_SSE2      0x04000000
/* and with CPUID_EXTENDED + 1, a question that AMD added */
#define CPUID_EXTENDED  0x80000000      /* gives the number of the last question of this kind that the processor knows */
#define CPUID_3DNOW     0x80000000

static int isMMX = -1;                                                              /* -1: not asked yet */
D3DX_CPU_OPTIMIZATION g_CpuOptimization = (D3DX_CPU_OPTIMIZATION)0xffff;            /* 0xffff: not asked yet */

/* A value of Direct3D's own key in the registry. FALSE if it is not there or of another type */
static BOOL GetD3DRegValue(DWORD dwWantedType, char *pszName, void *pData, DWORD cbData)
{
    HKEY hKey = NULL;
    DWORD dwType;
    LONG lResult;

    if (RegOpenKeyA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Direct3D", &hKey) == ERROR_SUCCESS) {
        lResult = RegQueryValueExA(hKey, pszName, NULL, &dwType, (BYTE *)pData, &cbData);
        RegCloseKey(hKey);
        if (lResult == ERROR_SUCCESS && dwType == dwWantedType)
            return TRUE;
    }
    return FALSE;
}

/* Does the processor have MMX? Asks it directly, so there must be a cpuid instruction. By hand here and below, as in the library: this compiler never writes cpuid by itself */
BOOL _asm_isMMX()
{
    BOOL bResult;

    __asm {
        xor     eax, eax
        pushad
        mov     eax, 1
        cpuid
        test    edx, CPUID_MMX
        popad
        setnz   al
        mov     bResult, eax
    }
    return bResult;
}

/* The same, but a value in the registry can switch it off, and the processor is asked only once */
BOOL isMMXprocessor()
{
    HKEY hKey;

    if (RegOpenKeyA(HKEY_LOCAL_MACHINE, "Software\\Microsoft\\Direct3D", &hKey) == ERROR_SUCCESS) {
        DWORD dwType;
        DWORD dwDisable;
        DWORD cbData = sizeof(dwDisable);

        if (RegQueryValueExA(hKey, "DisableMMX", NULL, &dwType, (BYTE *)&dwDisable, &cbData) == ERROR_SUCCESS && dwType == REG_DWORD && dwDisable != 0) {
            RegCloseKey(hKey);
            isMMX = FALSE;
            return FALSE;
        }
        RegCloseKey(hKey);
    }

    if (isMMX < 0) {
        isMMX = FALSE;
        if (_asm_isMMX()) {
            __asm emms
            isMMX = TRUE;
        }
    }
    return isMMX;
}

/* Does it have AMD's 3DNow! ? (The pragma is there only for the compiler: the library has this as a function of its own, though it is called once; ours would put it into its caller. Our guess) */
#pragma auto_inline(off)
static BOOL isX3Dprocessor()
{
    BOOL bResult = FALSE;

    __asm {
        pushad
        mov     eax, CPUID_EXTENDED     ; how many of AMD's questions does it know?
        cpuid
        cmp     eax, CPUID_EXTENDED + 1
        jb      done
        mov     eax, CPUID_EXTENDED + 1
        cpuid
        xor     eax, eax
        test    edx, CPUID_3DNOW
        setnz   al
        mov     bResult, eax
done:
        popad
    }
    return bResult;
}
#pragma auto_inline(on)

#define HAS_SSE     4                   /* the names are ours */
#define HAS_SSE2    8

/* Does it have Intel's SSE and SSE2? A processor too old for cpuid raises an exception, and then the answer is no. The name of the maker is fetched, and the name it could be compared with lies ready, but nothing
 * compares them. In the library this function is not optimised, and it must not be here either: every variable has its place on the stack. Without optimisation the compiler lays them out by a key made from their names, so
 * of several names that we tried these stay: with others the places differ */
#pragma optimize("", off)
static DWORD IsIntelSSEProcessor()
{
    DWORD dwFound = 0;
    DWORD dwMaxQuestion;
    DWORD dwFeatureBits;
    char szVendor[12];
    char szWanted[] = "GenuineIntel";

    try {
        __asm {
            xor     eax, eax
            cpuid
            mov     dwMaxQuestion, eax
            mov     dword ptr szVendor, ebx
            mov     dword ptr szVendor[4], edx
            mov     dword ptr szVendor[8], ecx
        }
    } catch (...) {
        return dwFound;
    }

    if (dwMaxQuestion == 0)
        return dwFound;

    __asm {
        mov     eax, 1
        cpuid
        mov     dwMaxQuestion, eax      ; which processor it is; nobody reads it
        mov     dwFeatureBits, edx
    }
    if (dwFeatureBits & CPUID_SSE)
        dwFound |= HAS_SSE;
    if (dwFeatureBits & CPUID_SSE2)
        dwFound |= HAS_SSE2;
    return dwFound;
}
#pragma optimize("", on)

/* The questions of the Windows function of the same name, but answered on Windows 98 too, which does not have that function: there the processor itself is asked. SSE only from the build 4.10.1373 on, our guess: an older
 * Windows does not save the new registers when it changes from one program to another */
static BOOL D3DXIsProcessorFeaturePresent(UINT uFeature)
{
    OSVERSIONINFOA Version;
    BYTE bAskProcessor = FALSE;
    BYTE bNoSSE = FALSE;

    ZeroMemory(&Version, sizeof(Version));
    Version.dwOSVersionInfoSize = sizeof(Version);
    if (!GetVersionExA(&Version)) {
        bAskProcessor = TRUE;
        bNoSSE = TRUE;
    }

    if (Version.dwPlatformId == VER_PLATFORM_WIN32_WINDOWS) {
        bAskProcessor = TRUE;
        if (!(Version.dwMajorVersion > 4 || (Version.dwMajorVersion == 4 && Version.dwMinorVersion >= 10 && LOWORD(Version.dwBuildNumber) >= 1373)))
            bNoSSE = TRUE;
    } else if (Version.dwPlatformId != VER_PLATFORM_WIN32_NT) {
        return FALSE;
    }

    if (bAskProcessor) {
        switch (uFeature) {
        case PF_XMMI_INSTRUCTIONS_AVAILABLE:
            return bNoSSE ? FALSE : IsIntelSSEProcessor() & HAS_SSE;
        case PF_3DNOW_INSTRUCTIONS_AVAILABLE:
            return isX3Dprocessor();
        case PF_XMMI64_INSTRUCTIONS_AVAILABLE:
            return bNoSSE ? FALSE : IsIntelSSEProcessor() & HAS_SSE2;
        }
    } else {
        if (uFeature != PF_XMMI64_INSTRUCTIONS_AVAILABLE)
            return IsProcessorFeaturePresent(uFeature);
        else
            return IsIntelSSEProcessor() & HAS_SSE2;        /* never asked of Windows; our guess: not every NT knows this question */
    }
    return FALSE;
}

/* Fills the table through which all functions of the mathematics go with the best ones for this processor, once. With FALSE the table goes back to the functions in C, and the next call with TRUE asks again.
 * A value in the registry can switch off what AMD and Intel wrote ("PSGP": processor specific graphics pipeline) */
extern "C" D3DX_CPU_OPTIMIZATION WINAPI D3DXCpuOptimizations(BOOL Enable)
{
    if (!Enable) {
        g_CpuOptimization = (D3DX_CPU_OPTIMIZATION)0xffff;
        g_D3DXFastTable = g_D3DXFastTableC;
    } else if (g_CpuOptimization == (D3DX_CPU_OPTIMIZATION)0xffff) {
        DWORD dwDisable;

        g_CpuOptimization = D3DX_NOT_OPTIMIZED;
        g_D3DXFastTable = g_D3DXFastTableC;
        x86_D3DXInitFastTable(&g_D3DXFastTable);

        if (!GetD3DRegValue(REG_DWORD, "DisableD3DXPSGP", &dwDisable, sizeof(dwDisable)))
            dwDisable = 0;
        if (dwDisable != 1) {
            if (D3DXIsProcessorFeaturePresent(PF_3DNOW_INSTRUCTIONS_AVAILABLE)) {
                x3d_D3DXInitFastTable(&g_D3DXFastTable);
                g_CpuOptimization = D3DX_3DNOW_OPTIMIZED;
            } else if (D3DXIsProcessorFeaturePresent(PF_XMMI64_INSTRUCTIONS_AVAILABLE)) {
                sse2_D3DXInitFastTable(&g_D3DXFastTable);
                g_CpuOptimization = D3DX_SSE2_OPTIMIZED;
            } else if (D3DXIsProcessorFeaturePresent(PF_XMMI_INSTRUCTIONS_AVAILABLE)) {
                sse_D3DXInitFastTable(&g_D3DXFastTable);
                g_CpuOptimization = D3DX_SSE_OPTIMIZED;
            }
        }
    }
    return g_CpuOptimization;
}
