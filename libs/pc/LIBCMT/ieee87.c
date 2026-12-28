/* The settings and the state of the x87 unit, in the numbers of float.h, which are the same on every machine. Written from the library's instructions. */
#include <float.h>
#include <signal.h>
#include <windows.h>
#include "fpmath.h"
typedef unsigned short NPXCW;           /* the control word itself */
typedef unsigned short NPXSW;           /* the status word */

void __cdecl _setdefaultprecision(void);        /* intel/fp8.c of the kit: 53 bits */

/* The x87 as at the start of the program. Called from a handler for float exceptions, it also cleans the state that the thread gets back when the handler returns. */
void __cdecl _fpreset(void)
{
    PEXCEPTION_POINTERS excptrs = (PEXCEPTION_POINTERS)_pxcptinfoptrs;

    __asm fninit
    _setdefaultprecision();
    if (excptrs) {
        PCONTEXT context = excptrs->ContextRecord;

        if (context->ContextFlags & CONTEXT_FLOATING_POINT) {
            context->FloatSave.StatusWord = 0;
            context->FloatSave.TagWord = 0xffff;                /* all eight registers empty */
        }
    }
}

/* The three translators: the control word of the x87 into the numbers of float.h, the way back, and the status word */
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

static unsigned int __cdecl _abstract_sw(NPXSW sw)
{
    unsigned int abstr = 0;

    if (sw & CW_INVALID)
        abstr |= _SW_INVALID;
    if (sw & CW_ZERODIVIDE)
        abstr |= _SW_ZERODIVIDE;
    if (sw & CW_OVERFLOW)
        abstr |= _SW_OVERFLOW;
    if (sw & CW_UNDERFLOW)
        abstr |= _SW_UNDERFLOW;
    if (sw & CW_INEXACT)
        abstr |= _SW_INEXACT;
    if (sw & CW_DENORMAL)
        abstr |= _SW_DENORMAL;
    return abstr;
}

/* Which exceptions there were since the status word was last cleared */
unsigned int __cdecl _statusfp(void)
{
    short status;

    __asm fstsw status
    return _abstract_sw(status);
}

/* Clears the status word and returns what stood there before */
unsigned int __cdecl _clearfp(void)
{
    short status;

    __asm {
        fnstsw  status
        fnclex
    }
    return _abstract_sw(status);
}

/* Changes those settings whose bits are set in mask to what newctrl has there. Returns all settings as they are now; with mask 0 it only tells them */
unsigned int __cdecl _control87(unsigned int newctrl, unsigned int mask)
{
    short oldCw;
    short newCw;
    unsigned int abstr;

    __asm fstcw oldCw
    abstr = (_abstract_cw(oldCw) & ~mask) | (newctrl & mask);
    newCw = _hw_cw(abstr);
    __asm fldcw newCw
    return abstr;
}

/* The same, but whether very small numbers (denormal) raise an exception stays as it is: so a program can be written alike for processors that do not have this exception */
unsigned int __cdecl _controlfp(unsigned int newctrl, unsigned int mask)
{
    return _control87(newctrl, mask & ~_EM_DENORMAL);
}
