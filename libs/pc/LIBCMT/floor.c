// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /Op
/* The next whole number below, counted on the x87. floor itself is in floor_pentium4.asm and comes here on a processor without SSE2. Written from the library's instructions. */
#include "fpmath.h"
#include <fpieee.h>

static unsigned int newcw = 0x173f;     /* the control word with which the x87 rounds down */

/* Tells the program if the result was not exact, but only if it has that exception switched on */
double __cdecl _floor_default(double x)
{
    unsigned int savedcw;
    double result;

    savedcw = _ctrlfp(newcw, CW_ALL);
    if (IS_SPECIAL(x)) {
        switch (_sptype(x)) {
        case T_PINF:
        case T_NINF:
            return RESTORE_CW(savedcw), x;
        case T_QNAN:
            return _handle_qnan1(_FpCodeFloor, x, savedcw);
        default:
            return _except1(FP_INVALID, _FpCodeFloor, x, x + 1.0, savedcw);
        }
    }
    result = _frnd(x);
    if (result == x)
        return RESTORE_CW(savedcw), result;
    else if (savedcw & CW_INEXACT)              /* the program does not want to hear of it */
        return RESTORE_CW(savedcw), result;
    else
        return _except1(FP_INEXACT, _FpCodeFloor, x, result, savedcw);
}
