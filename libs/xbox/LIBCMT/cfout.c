/* From a double to its digits, for printf (cvt.c): _fltout2 makes a long double of it, and $I10_OUTPUT (x10fout.c) the digits. Written from the
   program's instructions. */
#include "fltintrn.h"
#include <string.h>

#define DOUBLE_EXP_MAX 0x7ff                    /* the exponent of infinity and of what is no number */
#define DOUBLE_BIAS 0x3ff                       /* what is added to the exponent */
#define LDOUBLE_EXP_MAX 0x7fff
#define LDOUBLE_BIAS 0x3fff
#define DIGITS 17                               /* enough to tell every double from every other */

/* A double as a long double, which has 64 bits for the number itself and writes the first of them too. */
void __cdecl __dtold(_LDOUBLE *pld, double *px)
{
    unsigned short exp;
    unsigned int sign;
    unsigned long manthi, mantlo;
    unsigned long msb = 0x80000000;             /* the first bit, which a double does not write */
    unsigned short ldexp;

    exp = (((unsigned short *)px)[3] & 0x7ff0) >> 4;
    sign = ((unsigned short *)px)[3] & 0x8000;
    manthi = ((unsigned long *)px)[1] & 0xfffff;
    mantlo = ((unsigned long *)px)[0];
    switch (exp) {
    case DOUBLE_EXP_MAX:
        ldexp = LDOUBLE_EXP_MAX;
        break;
    case 0:
        if (manthi == 0 && mantlo == 0) {
            *(unsigned long *)(pld->ld + 4) = 0;
            *(unsigned long *)(pld->ld) = 0;
            *(unsigned short *)(pld->ld + 8) = 0;
            return;
        }
        ldexp = exp - DOUBLE_BIAS + LDOUBLE_BIAS + 1;       /* a very small one: it has no hidden bit */
        msb = 0;
        break;
    default:
        ldexp = exp - DOUBLE_BIAS + LDOUBLE_BIAS;
        break;
    }
    *(unsigned long *)(pld->ld + 4) = msb | manthi << 11 | mantlo >> 21;
    *(unsigned long *)(pld->ld) = mantlo << 11;
    /* only for a very small one: move the first bit to its place */
    while ((*(unsigned long *)(pld->ld + 4) & 0x80000000) == 0) {
        *(unsigned long *)(pld->ld + 4) = *(unsigned long *)(pld->ld + 4) << 1 | *(unsigned long *)(pld->ld) >> 31;
        *(unsigned long *)(pld->ld) <<= 1;
        ldexp--;
    }
    *(unsigned short *)(pld->ld + 8) = ldexp | sign;
}

/* Puts the digits of x into resultstr, as text without a point, and the sign and the place of the point into flt (decpt: how many digits stand in
   front of it). Returns flt. */
STRFLT __cdecl _fltout2(DOUBLE x, STRFLT flt, char *resultstr)
{
    _LDOUBLE ld;
    FOS autofos;

    __dtold(&ld, &x.x);
    flt->flag = $I10_OUTPUT(ld, DIGITS, 0, &autofos);
    flt->sign = autofos.sign;
    flt->decpt = autofos.exp;
    strcpy(resultstr, autofos.man);
    flt->mantissa = resultstr;
    return flt;
}
