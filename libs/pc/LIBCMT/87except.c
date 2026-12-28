/* What the assembly routines for pow, acos and the like do when something went wrong: the same as _except1 for C. Written from the library's instructions. */
#include "fpmath.h"
#include <math.h>
#include <fpieee.h>

void __cdecl _raise_exc(_FPIEEE_RECORD *prec, unsigned int *pcw, int flags, int opcode, double *parg1, double *presult);

/* two more kinds beside those of math.h; the names are ours */
#define _DOMAIN_QNAN 7          /* the number was none already */
#define _INEXACT 8

int _matherr_flag;                      /* 0 when the program has a _matherr of its own (matherr.c) */

/* opcode: the function's number in fpieee.h. *exc: what went wrong, the arguments and the result, which may be changed here. *pcw16: the caller's control word, which is set again before _matherr is asked. The
   assembly calls it from genexcep.asm */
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
