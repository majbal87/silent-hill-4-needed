/* Reads and sets the control word and the status word of the x87. In assembly because C has no words for these registers. Written from the program's
   instructions. What each function does stands at its declaration in fpmath.h. The bits are the CW_ numbers there: the control word has a mask for
   each exception, the status word a mark in the same place. */
#include "fpmath.h"

/* two long doubles, written by their bits (cl 7.1 has no type for them) */
static unsigned short _toolarge[6] = { 0, 0, 0, 0x8000, 0x4410, 0 };    /* 2 to the power 1041: too large for a double */
static unsigned short _toosmall[6] = { 1, 0, 0, 0x8000, 0x3000, 0 };    /* 2 to the power -4095: too small */

int __cdecl _statfp(void)
{
    short status;

    __asm fstsw status
    return status;
}

int __cdecl _clrfp(void)
{
    short status;

    __asm {
        fnstsw  status
        fnclex
    }
    return status;
}

int __cdecl _ctrlfp(unsigned int newctrl, unsigned int mask)
{
    short oldCw;
    short newCw;

    __asm fstcw oldCw
    newCw = (short)((newctrl & mask) | (oldCw & ~mask));
    __asm fldcw newCw
    return oldCw;
}

/* Makes the x87 itself set these bits of its status word, by calculating something that ends so. If the exception is not masked, the program gets it. */
void __cdecl _set_statfp(unsigned int flags)
{
    double tmp;
    int itmp;

    if (flags & CW_INVALID) {
        __asm {
            fld     tbyte ptr [_toolarge]
            fistp   itmp
            fwait
        }
    }
    if (flags & CW_OVERFLOW) {
        __asm {
            fstsw   ax
            fld     tbyte ptr [_toolarge]
            fstp    tmp
            fwait
            fstsw   ax
        }
    }
    if (flags & CW_UNDERFLOW) {
        __asm {
            fld     tbyte ptr [_toosmall]
            fstp    tmp
            fwait
        }
    }
    if (flags & CW_ZERODIVIDE) {
        __asm {
            fldz
            fld1
            fdivrp  st(1), st
            fstp    st
            fwait
        }
    }
    if (flags & CW_INEXACT) {
        __asm {
            fldpi
            fstp    tmp
            fwait
        }
    }
}
