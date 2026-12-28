/* What the assembly routines for pow, acos and the like do when something went wrong: the same as _except1 (fpexcept.c) does for the functions in C.
   Called by 87cerr.asm and 87cintr.asm. Written from the program's instructions. */
#include "fpmath.h"
#include <math.h>
#include <fpieee.h>

int __cdecl _handle_exc(unsigned int flags, double *presult, unsigned int cw);
void __cdecl _raise_exc(_FPIEEE_RECORD *prec, unsigned int *pcw, int flags, int opcode, double *parg1, double *presult);
void __cdecl _set_errno(int matherrtype);

/* two more kinds beside those of math.h; the names are ours */
#define _DOMAIN_QNAN 7          /* the argument was no number (a NaN) already */
#define _INEXACT 8

/* opcode: which function (_FpCode... of fpieee.h). exc: what went wrong, the arguments and the result, which is changed here. pcw16: the caller's
   control word of the x87, which is set again. In this order: the exception of the processor if the program wants it, else the value that the rules
   name; then _matherr, if the program has one; then errno. */
void __cdecl _87except(int opcode, struct _exception *exc, unsigned short *pcw16)
{
    int fpflags;
    _FPIEEE_RECORD rec;
    unsigned int cw = *pcw16;

    switch (exc->type) {
    case _DOMAIN:
    case _TLOSS:
        fpflags = FP_INVALID;
        break;
    case _OVERFLOW:
        fpflags = FP_OVERFLOW | FP_INEXACT;
        break;
    case _UNDERFLOW:
        fpflags = FP_UNDERFLOW | FP_INEXACT;
        break;
    case _SING:
        fpflags = FP_ZERODIVIDE;
        break;
    case _INEXACT:
        fpflags = FP_INEXACT;
        break;
    case _DOMAIN_QNAN:
        exc->type = _DOMAIN;
        /* fall through */
    default:
        fpflags = 0;
    }
    if (fpflags && !_handle_exc(fpflags, &exc->retval, cw)) {
        switch (opcode) {       /* those with two arguments */
        case _FpCodePow:
        case _FpCodeFmod:
        case _FpCodeAtan2:
            rec.Operand2.Value.Fp64Value = exc->arg2;
            rec.Operand2.Format = _FpFormatFp64;
            rec.Operand2.OperandValid = 1;
            break;
        default:
            rec.Operand2.OperandValid = 0;
        }
        _raise_exc(&rec, &cw, fpflags, opcode, &exc->arg1, &exc->retval);
    }
    RESTORE_CW(cw);
    if (exc->type != _INEXACT && !_matherr_flag && _matherr(exc))
        return;                 /* the program took care of it */
    _set_errno(exc->type);
}
