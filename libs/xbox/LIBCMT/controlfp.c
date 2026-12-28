/* The settings of the x87 unit, in the numbers of float.h (_EM_, _RC_, _PC_), which are the same on every machine; CW_ (fpmath.h) are the bits of the
   x87 itself. Written from the program's instructions. */
#include <float.h>
#include "fpmath.h"
typedef unsigned short NPXCW;           /* the control word itself */

/* the control word of the x87 in the numbers of float.h */
static unsigned int __cdecl _abstract_cw(NPXCW cw)
{
    unsigned int abstr = 0;

    if (cw & CW_INVALID)
        abstr |= _EM_INVALID;
    if (cw & CW_ZERODIVIDE)
        abstr |= _EM_ZERODIVIDE;
    if (cw & CW_OVERFLOW)
        abstr |= _EM_OVERFLOW;
    if (cw & CW_UNDERFLOW)
        abstr |= _EM_UNDERFLOW;
    if (cw & CW_INEXACT)
        abstr |= _EM_INEXACT;
    if (cw & CW_DENORMAL)
        abstr |= _EM_DENORMAL;
    switch (cw & CW_ROUND) {
    case CW_ROUND_CHOP:
        abstr |= _RC_CHOP;
        break;
    case CW_ROUND_UP:
        abstr |= _RC_UP;
        break;
    case CW_ROUND_DOWN:
        abstr |= _RC_DOWN;
        break;
    case CW_ROUND_NEAR:
        abstr |= _RC_NEAR;
        break;
    }
    switch (cw & CW_PRECISION) {
    case CW_PRECISION_24:
        abstr |= _PC_24;
        break;
    case CW_PRECISION_53:
        abstr |= _PC_53;
        break;
    case CW_PRECISION_64:
        abstr |= _PC_64;
        break;
    }
    if (cw & CW_AFFINE)
        abstr |= _IC_AFFINE;
    return abstr;
}

/* and back */
static NPXCW __cdecl _hw_cw(unsigned int abstr)
{
    NPXCW cw = 0;

    if (abstr & _EM_INVALID)
        cw |= CW_INVALID;
    if (abstr & _EM_ZERODIVIDE)
        cw |= CW_ZERODIVIDE;
    if (abstr & _EM_OVERFLOW)
        cw |= CW_OVERFLOW;
    if (abstr & _EM_UNDERFLOW)
        cw |= CW_UNDERFLOW;
    if (abstr & _EM_INEXACT)
        cw |= CW_INEXACT;
    if (abstr & _EM_DENORMAL)
        cw |= CW_DENORMAL;
    switch (abstr & _MCW_RC) {
    case _RC_CHOP:
        cw |= CW_ROUND_CHOP;
        break;
    case _RC_UP:
        cw |= CW_ROUND_UP;
        break;
    case _RC_DOWN:
        cw |= CW_ROUND_DOWN;
        break;
    case _RC_NEAR:
        cw |= CW_ROUND_NEAR;
        break;
    }
    switch (abstr & _MCW_PC) {
    case _PC_64:
        cw |= CW_PRECISION_64;
        break;
    case _PC_53:
        cw |= CW_PRECISION_53;
        break;
    case _PC_24:
        break;
    }
    if (abstr & _IC_AFFINE)
        cw |= CW_AFFINE;
    return cw;
}

/* Sets those settings that mask names to newctrl; mask 0 changes nothing. Returns all settings as they are now. */
unsigned int __cdecl _control87(unsigned int newctrl, unsigned int mask)
{
    NPXCW oldCw;
    NPXCW newCw;
    unsigned int abstr;

    __asm fstcw oldCw                           /* C has no words for the control word */
    abstr = (_abstract_cw(oldCw) & ~mask) | (newctrl & mask);
    newCw = _hw_cw(abstr);
    __asm fldcw newCw
    return abstr;
}

/* The same, but the mask for very small numbers (denormal) stays as it is. */
unsigned int __cdecl _controlfp(unsigned int newctrl, unsigned int mask)
{
    return _control87(newctrl, mask & ~_EM_DENORMAL);
}
