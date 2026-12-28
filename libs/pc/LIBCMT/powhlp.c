// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /Op
/* x to the power y when one of them is infinite. pow (pow.asm) asks here. Written from the library's instructions. */
#include "fpmath.h"
#include <math.h>
#include <float.h>

#define NOT_WHOLE 0
#define ODD 1
#define EVEN 2

/* Is y a whole number, and an odd or an even one? */
int __cdecl _d_inttype(double y)
{
    double rounded;

    if (_fpclass(y) & (_FPCLASS_PD | _FPCLASS_ND))
        return NOT_WHOLE;
    rounded = _frnd(y);
    if (rounded == y) {
        rounded = y / 2;
        if (_frnd(rounded) == rounded)
            return EVEN;
        else
            return ODD;
    }
    return NOT_WHOLE;
}

/* Writes the result to *result. Returns 0, or _DOMAIN for 1 or -1 to the power infinite, which has no result. Neither x nor y may be "no number": pow has sorted that out before */
int __cdecl _powhlp(double x, double y, double *result)
{
    double absx;
    int err = 0;

    absx = x < 0.0 ? -x : x;
    if (IS_PINF(y)) {
        if (absx > 1.0) {
            *result = D_INF;
        } else if (absx < 1.0) {
            *result = 0.0;
        } else {
            *result = D_IND;
            err = _DOMAIN;
        }
    } else if (IS_NINF(y)) {
        if (absx > 1.0) {
            *result = 0.0;
        } else if (absx < 1.0) {
            *result = D_INF;
        } else {
            *result = D_IND;
            err = _DOMAIN;
        }
    } else if (IS_PINF(x)) {
        if (y > 0.0)
            *result = D_INF;
        else if (y < 0.0)
            *result = 0.0;
        else
            *result = 1.0;
    } else if (IS_NINF(x)) {
        int type = _d_inttype(y);

        if (y > 0.0)
            *result = type == ODD ? -D_INF : D_INF;
        else if (y < 0.0)
            *result = type == ODD ? D_MZERO : 0.0;
        else
            *result = 1.0;
    }
    return err;
}
