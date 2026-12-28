// flags: /O2 /Gz /arch:SSE
// Direct3D: three small functions about numbers: a float to a whole number, e to the power of x and the logarithm. Names ours. Exp and Log are assembly in the
// original too, our inference: this compiler does not order the x87's instructions so (Log as log(x) differs).
// /arch:SSE is for FloatToLong: only with it does the compiler have cvttss2si. That the original had this setting for the file is our guess; it may as well
// have been assembly, the bytes are the same.
#include "device.h"
#include "d3dmath.h"

namespace D3D {

// Cuts off the fraction, towards 0. Round (device.h) adds 0.5 first.
LONG WINAPI FloatToLong(float x)
{
    return (LONG)x;
}

// e to the power of x, that is 2 to the power of y = x * log2(e). f2xm1 computes 2^r - 1, but only for r from -1 to 1. So y is divided into its nearest whole
// number n and the rest r, and fscale multiplies with 2^n.
// For r < 0 the instruction gets -r, and 1 / result is taken. For n = 0 fscale is left out. ch is always 0 here, so the sign at the end is never changed.
float WINAPI Exp(float x)
{
    WORD WholeSign, RestSign;

    __asm {
        fld x
        xor ch, ch
        fldl2e
        fmulp st(1), st
        fld st(0)
        frndint
        ftst
        fstsw WholeSign
        fwait
        fxch
        fsub st, st(1)
        ftst
        fstsw RestSign
        fabs
        f2xm1
        fld1
        faddp st(1), st
        test word ptr RestSign + 1, 1
        je RestDone
        fld1
        fdivrp st(1), st
    RestDone:
        test word ptr WholeSign + 1, 40h
        jne WholeDone
        fscale
    WholeDone:
        or ch, ch
        je Done
        fchs
    Done:
        fxch
        fstp st(0)
    }
}

// The natural logarithm.
__declspec(naked) float WINAPI Log(float x)
{
    __asm {
        fldln2
        fld dword ptr [esp + 4]
        fyl2x
        ret 4
    }
}
}
