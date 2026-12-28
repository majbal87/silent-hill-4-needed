// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /Op
/* Takes doubles apart and puts them together. Written from the library's instructions. */
#include "fpmath.h"

_dbl _d_inf = { 0x00000000, 0x7ff00000 };       /* infinite */
_dbl _d_ind = { 0x00000000, 0xfff80000 };       /* no number: what the x87 itself gives for 0 / 0 */
_dbl _d_max = { 0xffffffff, 0x7fefffff };       /* the largest */
_dbl _d_min = { 0x00000000, 0x00100000 };       /* the smallest with all its bits */
_dbl _d_mzero = { 0x00000000, 0x80000000 };     /* minus zero */

/* x with another exponent: 0.5 to 1 times 2 to the power exp */
double __cdecl _set_exp(double x, int exp)
{
    double retval = x;

    EXP_PART(retval) = (unsigned short)((EXP_PART(x) & 0x800f) | ((exp + EXP_BIAS) << 4));
    return retval;
}

/* the exponent of x, for a number from 0.5 to 1 */
int __cdecl _get_exp(double x)
{
    return (short)((EXP_PART(x) >> 4 & 0x07ff) - EXP_BIAS);
}

/* x times 2 to the power exp. Nobody looks whether the result still fits */
double __cdecl _add_exp(double x, int exp)
{
    return _set_exp(x, EXPONENT(x) + exp);
}

/* the same as _set_exp, with the exponent as a double has it in its bits */
double __cdecl _set_bexp(double x, int bexp)
{
    double retval = x;

    EXP_PART(retval) = (unsigned short)((EXP_PART(x) & 0x800f) | (bexp << 4));
    return retval;
}

/* -> T_..., or 0 for an ordinary number */
int __cdecl _sptype(double x)
{
    if (IS_PINF(x))
        return T_PINF;
    if (IS_NINF(x))
        return T_NINF;
    if (IS_QNAN(x))
        return T_QNAN;
    if (IS_SNAN(x))
        return T_SNAN;
    return 0;
}

/* Takes x apart: x = the result (0.5 to 1, with the sign of x) times 2 to the power *pexp. For 0 both are 0. An infinite x counts as 0.5 times 2 to the power 1025 (_nextafter
   uses that); if x is no number the answer means nothing */
double __cdecl _decomp(double x, int *pexp)
{
    int exp;
    double man;

    if (x == 0) {
        man = 0.0;
        exp = 0;
    } else if (IS_DENORMAL(x)) {
        int neg;

        /* a number without all its bits: move them up until the first stands in its place */
        exp = 1 - EXP_BIAS;
        neg = x < 0.0;
        while ((EXP_PART(x) & 0x0010) == 0) {
            HI_PART(x) <<= 1;
            if (LO_PART(x) & 0x80000000)
                HI_PART(x) |= 0x1;
            LO_PART(x) <<= 1;
            exp--;
        }
        EXP_PART(x) &= 0xffef;
        if (neg)
            EXP_PART(x) |= EXP_SIGN;
        man = _set_exp(x, 0);
    } else {
        man = _set_exp(x, 0);
        exp = EXPONENT(x);
    }
    *pexp = exp;
    return man;
}
