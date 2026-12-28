// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /Op
/* The functions that the rules for float numbers (IEEE 754, its appendix) recommend beside the ones of C. Written from the library's instructions. */
#include "fpmath.h"
#include <float.h>
#include <math.h>
#include <fpieee.h>

/* the size of x with the sign of y */
double __cdecl _copysign(double x, double y)
{
    double retval;

    LO_PART(retval) = LO_PART(x);
    HI_PART(retval) = (HI_PART(x) & ~HI_SIGN) | (HI_PART(y) & HI_SIGN);
    return retval;
}

/* x with the other sign; of zero and of no number too */
double __cdecl _chgsign(double x)
{
    double retval;

    LO_PART(retval) = LO_PART(x);
    HI_PART(retval) = (HI_PART(x) & ~HI_SIGN) | (~HI_PART(x) & HI_SIGN);
    return retval;
}

/* x times 2 to the power n */
double __cdecl _scalb(double x, long n)
{
    return ldexp(x, (int)n);
}

/* The exponent of x when the number itself is 1 to 2. For 0 it is minus infinity, with the error "division by zero" */
double __cdecl _logb(double x)
{
    unsigned int savedcw;
    int exp;
    double retval;

    savedcw = _ctrlfp(CW_WORK, CW_ALL);
    if (IS_SPECIAL(x)) {
        switch (_sptype(x)) {
        case T_PINF:
        case T_NINF:
            return RESTORE_CW(savedcw), x;
        case T_QNAN:
            return _handle_qnan1(_FpCodeLogb, x, savedcw);
        default:
            return _except1(FP_INVALID, _FpCodeLogb, x, x + 1.0, savedcw);
        }
    }
    if (x == 0)
        return _except1(FP_ZERODIVIDE, _FpCodeLogb, x, -D_INF, savedcw);
    _decomp(x, &exp);
    retval = (double)(exp - 1);                 /* _decomp counts with 0.5 to 1 */
    return RESTORE_CW(savedcw), retval;
}

/* The next double after x on the way to y; x itself if the two are equal. A result without all its bits, or an infinite one, is told as underflow or overflow */
double __cdecl _nextafter(double x, double y)
{
    unsigned int savedcw;
    double result;

    savedcw = _ctrlfp(CW_WORK, CW_ALL);
    if (IS_SPECIAL(x) || IS_SPECIAL(y)) {
        if (IS_SNAN(x) || IS_SNAN(y))
            return _except2(FP_INVALID, _FpCodeNextafter, x, y, x + y, savedcw);
        if (IS_QNAN(x) || IS_QNAN(y))
            return _handle_qnan2(_FpCodeNextafter, x, y, savedcw);
    }
    if (y == x)
        return RESTORE_CW(savedcw), x;
    if (x == 0) {
        LO_PART(result) = 1;                    /* the smallest there is */
        HI_PART(result) = y > x ? 0 : HI_SIGN;
    }
    /* the doubles of one sign follow each other like whole numbers of 64 bits */
    if ((x > 0 && y < x) || (x < 0 && y > x)) {
        LO_PART(result) = LO_PART(x) - 1;
        HI_PART(result) = HI_PART(x);
        if (LO_PART(x) == 0)
            HI_PART(result)--;
    } else if ((x > 0 && y > x) || (x < 0 && y < x)) {
        LO_PART(result) = LO_PART(x) + 1;
        HI_PART(result) = HI_PART(x);
        if (LO_PART(result) == 0)
            HI_PART(result)++;
    }
    if (IS_DENORMAL(result)) {
        double mant;
        int exp;

        mant = _decomp(result, &exp);
        result = _set_exp(mant, exp + EXP_ADJUST);
        return _except2(FP_UNDERFLOW | FP_INEXACT, _FpCodeNextafter, x, y, result, savedcw);
    }
    if (IS_PINF(result) || IS_NINF(result)) {
        double mant;
        int exp;

        mant = _decomp(result, &exp);
        result = _set_exp(mant, exp - EXP_ADJUST);
        return _except2(FP_OVERFLOW | FP_INEXACT, _FpCodeNextafter, x, y, result, savedcw);
    }
    return RESTORE_CW(savedcw), result;
}

/* 1 if x is a number and not infinite */
int __cdecl _finite(double x)
{
    if (IS_SPECIAL(x))
        return 0;
    return 1;
}

/* 1 if x is no number, of either kind */
int __cdecl _isnan(double x)
{
    if (IS_SNAN(x) || IS_QNAN(x))
        return 1;
    return 0;
}

/* what kind of number it is, in the names of float.h */
int __cdecl _fpclass(double x)
{
    unsigned int sign;

    if (IS_SPECIAL(x)) {
        switch (_sptype(x)) {
        case T_PINF:
            return _FPCLASS_PINF;
        case T_NINF:
            return _FPCLASS_NINF;
        case T_QNAN:
            return _FPCLASS_QNAN;
        default:
            return _FPCLASS_SNAN;
        }
    }
    sign = EXP_PART(x) & EXP_SIGN;
    if (IS_DENORMAL(x))
        return sign ? _FPCLASS_ND : _FPCLASS_PD;
    if (x == 0.0)
        return sign ? _FPCLASS_NZ : _FPCLASS_PZ;
    return sign ? _FPCLASS_NN : _FPCLASS_PN;
}
