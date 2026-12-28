/* Reads and sets the control word and the status word of the x87. In assembly because C has no words for these registers. Written from the library's instructions. */
#include "fpmath.h"

/* two long doubles, written by their bits (the compiler has no type for them) */
static unsigned short over[6] = { 0, 0, 0, 0x8000, 0x4410, 0 };     /* 2 to the power 1041: too large for a double */
static unsigned short under[6] = { 1, 0, 0, 0x8000, 0x3000, 0 };    /* 2 to the power -4095: too small */

/* The status word as the x87 has it (CW_ of fpmath.h). In float.h's numbers it is _statusfp, ieee87.c */
int __cdecl _statfp(void)
{
    short status;

    __asm fstsw status
    return status;
}

/* The same, and clears it */
int __cdecl _clrfp(void)
{
    short status;

    __asm {
        fnstsw  status
        fnclex
    }
    return status;
}

/* Changes those bits of the control word that are set in _mask to what newctrl has there. Returns the control word as it was before: RESTORE_CW brings it back with that */
int __cdecl _ctrlfp(unsigned int newctrl, unsigned int _mask)
{
    short oldCw;
    short newCw;

    __asm fstcw oldCw
    newCw = (short)((newctrl & _mask) | (oldCw & ~_mask));
    __asm fldcw newCw
    return oldCw;
}

/* Makes the x87 itself set these bits of its status word, by counting something that ends so. */
void __cdecl _set_statfp(unsigned int sw)
{
    double tmp;
    int itmp;

    if (sw & CW_INVALID) {
        __asm {
            fld     tbyte ptr [over]
            fistp   itmp
            fwait
        }
    }
    if (sw & CW_OVERFLOW) {
        __asm {
            fstsw   ax
            fld     tbyte ptr [over]
            fstp    tmp
            fwait
            fstsw   ax
        }
    }
    if (sw & CW_UNDERFLOW) {
        __asm {
            fld     tbyte ptr [under]
            fstp    tmp
            fwait
        }
    }
    if (sw & CW_ZERODIVIDE) {
        __asm {
            fldz
            fld1
            fdivrp  st(1), st
            fstp    st
            fwait
        }
    }
    if (sw & CW_INEXACT) {
        __asm {
            fldpi
            fstp    tmp
            fwait
        }
    }
}
