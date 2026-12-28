/* _fpclass: what kind of number a double is, as one of the _FPCLASS_ numbers of float.h: infinite, no number (NaN), zero, very small (denormal) or
   ordinary, each with its sign. Written from the program's instructions. */
#include "fpmath.h"
#include <float.h>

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
    sign = EXP_PART(x) & SIGN_BIT;
    if (IS_DENORMAL(x))
        return sign ? _FPCLASS_ND : _FPCLASS_PD;
    if (x == 0.0)
        return sign ? _FPCLASS_NZ : _FPCLASS_PZ;
    return sign ? _FPCLASS_NN : _FPCLASS_PN;
}
