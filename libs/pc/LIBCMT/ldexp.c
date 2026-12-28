// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /Op
/* x times 2 to the power exp. Written from the library's instructions; the game does not have it, but a part of the runtime that the linker removed asks for it (_scalb, ieeemisc.c). The names of the
   variables are those in the debugger's records of the library's object, but for newexp, which is ours. */
#include "fpmath.h"
#include <float.h>
#include <limits.h>
#include <math.h>
#include <fpieee.h>

#define ABS(n) ((n) < 0 ? -(n) : (n))

/* A result that does not fit into a double goes to _except2 with an exponent that is EXP_ADJUST lower or higher, so that a handler of the program can still work with it */
double __cdecl ldexp(double x, int exp)
{
    unsigned int savedcw;
    int oldexp;
    long newexp;
    double result, mant;

    savedcw = _ctrlfp(CW_WORK, CW_ALL);
    if (IS_SPECIAL(x)) {
        switch (_sptype(x)) {
        case T_PINF:
        case T_NINF:
            return RESTORE_CW(savedcw), x;
        case T_QNAN:
            return _handle_qnan2(_FpCodeLdexp, x, (double)exp, savedcw);
        default:
            return _except2(FP_INVALID, _FpCodeLdexp, x, (double)exp, x + 1.0, savedcw);
        }
    }
    if (x == 0.0)
        return RESTORE_CW(savedcw), x;

    mant = _decomp(x, &oldexp);
    if (ABS(exp) > INT_MAX)                     /* never so; meant is a sum that is too large for an int */
        newexp = exp;
    else
        newexp = exp + oldexp;

    if (newexp > DBL_MAX_EXP + EXP_ADJUST)      /* too large, and by so much that the exponent cannot tell it either */
        return _except2(FP_OVERFLOW | FP_INEXACT, _FpCodeLdexp, x, (double)exp, _copysign(D_INF, mant), savedcw);
    if (newexp > DBL_MAX_EXP) {
        result = _set_exp(mant, newexp - EXP_ADJUST);
        return _except2(FP_OVERFLOW | FP_INEXACT, _FpCodeLdexp, x, (double)exp, result, savedcw);
    }
    if (newexp < DBL_MIN_EXP - EXP_ADJUST)
        return _except2(FP_UNDERFLOW | FP_INEXACT, _FpCodeLdexp, x, (double)exp, mant * 0.0, savedcw);
    if (newexp < DBL_MIN_EXP) {
        result = _set_exp(mant, newexp + EXP_ADJUST);
        return _except2(FP_UNDERFLOW | FP_INEXACT, _FpCodeLdexp, x, (double)exp, result, savedcw);
    }
    result = _set_exp(mant, newexp);
    return RESTORE_CW(savedcw), result;
}
