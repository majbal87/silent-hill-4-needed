/* Takes doubles apart and puts them together, for the mathematical functions and their errors (fpexcept.c, powhlp.c). Written from the program's
   instructions. */
#include "fpmath.h"

/* x with another exponent: x's bits and sign, brought to 0.5 to 1, times 2 to the power exp. x must be an ordinary number, not 0. */
double __cdecl _set_exp(double x, int exp)
{
    double retval = x;

    EXP_PART(retval) = (unsigned short)((EXP_PART(x) & 0x800f) | ((exp + EXP_BIAS) << 4));
    return retval;
}

/* Returns what kind of special number x is (T_...), or 0 for an ordinary number. */
int __cdecl _sptype(double x)
{
    if (HI_PART(x) == 0x7ff00000 && LO_PART(x) == 0)
        return T_PINF;
    if (HI_PART(x) == 0xfff00000 && LO_PART(x) == 0)
        return T_NINF;
    if ((EXP_PART(x) & 0x7ff8) == 0x7ff8)
        return T_QNAN;
    if ((EXP_PART(x) & 0x7ff8) == 0x7ff0 && ((HI_PART(x) & 0x7ffff) || LO_PART(x)))
        return T_SNAN;
    return 0;
}

/* Takes x apart: returns a number of 0.5 to 1 with the sign of x, and x is that times 2 to the power *pexp. For 0 both are 0. */
double __cdecl _decomp(double x, int *pexp)
{
    int exp;
    double man;

    if (x == 0) {
        man = 0.0;
        exp = 0;
    } else if (IS_DENORMAL(x)) {
        int neg;

        exp = 1 - EXP_BIAS;
        neg = x < 0.0;
        /* move the first bit up to the place of the hidden bit, then take it away */
        while ((EXP_PART(x) & 0x0010) == 0) {
            HI_PART(x) <<= 1;
            if (LO_PART(x) & 0x80000000)
                HI_PART(x) |= 0x1;
            LO_PART(x) <<= 1;
            exp--;
        }
        EXP_PART(x) &= 0xffef;
        if (neg)
            EXP_PART(x) |= 0x8000;
        man = _set_exp(x, 0);
    } else {
        man = _set_exp(x, 0);
        exp = EXPONENT(x);
    }
    *pexp = exp;
    return man;
}
