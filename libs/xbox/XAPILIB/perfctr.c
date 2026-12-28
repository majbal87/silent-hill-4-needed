/* The processor's own clock: 733,333,333 ticks a second. The first function was most likely written in assembly in the original as well: the processor has an instruction for it, and there is no frame
   and no copy of the argument. (The reference: Xapi/perfctr.c.) */
#include "xapip.h"

__declspec(naked) BOOL WINAPI QueryPerformanceCounter(LARGE_INTEGER *lpPerformanceCount)
{
    __asm {
        mov     ecx, DWORD PTR [esp+4]  // ecx = lpPerformanceCount
        rdtsc
        mov     DWORD PTR [ecx], eax
        mov     DWORD PTR [ecx+4], edx
        xor     eax, eax
        inc     eax                     // return TRUE;
        ret     4
    }
}

BOOL WINAPI QueryPerformanceFrequency(LARGE_INTEGER *lpFrequency)
{
    lpFrequency->QuadPart = 733333333i64;

    return TRUE;
}
