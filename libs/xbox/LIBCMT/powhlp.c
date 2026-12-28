/* x to the power y when one of them is infinite. pow (pow.asm) and the table's pow (87tran.asm) ask here. Written from the program's instructions. */
#include "fpmath.h"
#include <math.h>
#include <float.h>

extern double _d_ind, _d_mzero;

#define NOT_WHOLE 0
#define ODD 1
#define EVEN 2

/* Is y a whole number, and is it odd or even? */
static int __cdecl _inttype(double y)           /* the name is ours */
{
    double t;

    if (_fpclass(y) & (_FPCLASS_PD | _FPCLASS_ND))
        return NOT_WHOLE;
    t = _frnd(y);
    if (t == y) {
        t = y / 2;
        if (_frnd(t) == t)
            return EVEN;
        else
            return ODD;
    }
    return NOT_WHOLE;
}

/* Puts x to the power y into *result. Returns 0, or _DOMAIN for 1 or -1 to an infinite power, which has no value (*result is then no number). Neither
   may be a NaN. */
int __cdecl _powhlp(double x, double y, double *result)
{
    double absx;
    int err = 0;

    absx = x < 0.0 ? -x : x;
    /* y infinite, y minus infinite, x infinite, x minus infinite */
    if (HI_PART(y) == 0x7ff00000 && LO_PART(y) == 0) {
        if (absx > 1.0) {
            *result = _d_inf;
        } else if (absx < 1.0) {
            *result = 0.0;
        } else {
            *result = _d_ind;
            err = _DOMAIN;
        }
    } else if (HI_PART(y) == 0xfff00000 && LO_PART(y) == 0) {
        if (absx > 1.0) {
            *result = 0.0;
        } else if (absx < 1.0) {
            *result = _d_inf;
        } else {
            *result = _d_ind;
            err = _DOMAIN;
        }
    } else if (HI_PART(x) == 0x7ff00000 && LO_PART(x) == 0) {
        if (y > 0.0)
            *result = _d_inf;
        else if (y < 0.0)
            *result = 0.0;
        else
            *result = 1.0;
    } else if (HI_PART(x) == 0xfff00000 && LO_PART(x) == 0) {
        int type = _inttype(y);

        if (y > 0.0)
            *result = type == ODD ? -_d_inf : _d_inf;
        else if (y < 0.0)
            *result = type == ODD ? _d_mzero : 0.0;
        else
            *result = 1.0;
    }
    return err;
}
