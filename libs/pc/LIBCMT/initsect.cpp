// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* Files compiled with /RTC (checks while the program runs) put functions into the lists .rtc$I.. and .rtc$T..; these two call them at the start and at the end. In this program the lists are empty.
   The source does not ship with the compiler; written from the library's code. The names are Microsoft's, from the library and its records for the debugger. */
#include <windows.h>
#include <internal.h>
#include <rtcapi.h>

/* the linker sorts the parts of a section by what stands behind the $, so these are the ends of the two lists */
#pragma const_seg(".rtc$IAA")
extern "C" const _PVFV __rtc_iaa[] = { 0 };
#pragma const_seg(".rtc$IZZ")
extern "C" const _PVFV __rtc_izz[] = { 0 };
#pragma const_seg(".rtc$TAA")
extern "C" const _PVFV __rtc_taa[] = { 0 };
#pragma const_seg(".rtc$TZZ")
extern "C" const _PVFV __rtc_tzz[] = { 0 };
#pragma const_seg()
#pragma comment(linker, "/MERGE:.rtc=.rdata")

/* Both call every function between the two ends. One that fails does not keep the others from running */
void __cdecl _RTC_Initialize(void)
{
    const _PVFV *f;

    for (f = __rtc_iaa + 1; f < __rtc_izz; f++) {
        __try {
            if (*f)
                (**f)();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
}

void __cdecl _RTC_Terminate(void)
{
    const _PVFV *f;

    for (f = __rtc_taa + 1; f < __rtc_tzz; f++) {
        __try {
            if (*f)
                (**f)();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
}
