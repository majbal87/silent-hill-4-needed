/* What the mathematical functions do when something went wrong. floor (floor.c) calls _except1 with what happened (FP_...), its argument and the
   result; the assembly routines come through _87except (87except.c). In this order: if the exception is masked in the control word cw, _handle_exc
   sets the mark in the x87 and gives the value that the rules for floats name; if not, _raise_exc raises it for the program, which can put in another
   result. Then _matherr is asked, if the program has one of its own (_matherr_flag is 0), and errno is set.
   Written from the program's instructions. */
#include "fpmath.h"
#include "fltintrn.h"
#include <math.h>
#include <fpieee.h>
#include <errno.h>
#include <stddef.h>

#define STATUS_FLOAT_DIVIDE_BY_ZERO 0xC000008E
#define STATUS_FLOAT_INEXACT_RESULT 0xC000008F
#define STATUS_FLOAT_INVALID_OPERATION 0xC0000090
#define STATUS_FLOAT_OVERFLOW 0xC0000091
#define STATUS_FLOAT_UNDERFLOW 0xC0000093

#define UNDERFLOW_SCALE 1536            /* a result that is too small comes in times 2 to this power (scale_up in 87cfast.asm) */
#define DOUBLE_MIN_EXP (-1021)          /* the smallest exponent of an ordinary double, as _decomp counts it */
#define DENORMAL_MIN_EXP (-1074)        /* below that not one bit is left */

int *__cdecl _errno(void);
#undef errno
#define errno (*_errno())
void __stdcall RaiseException(unsigned long code, unsigned long flags, unsigned long count, const unsigned long *arguments);
int __cdecl _handle_exc(unsigned int flags, double *presult, unsigned int cw);
void __cdecl _raise_exc(_FPIEEE_RECORD *prec, unsigned int *pcw, int flags, int opcode, double *parg1, double *presult);
double __cdecl _umatherr(int type, unsigned int opcode, double arg1, double arg2, double retval, unsigned int cw);
void __cdecl _set_errno(int matherrtype);
int __cdecl _errcode(unsigned int flags);

/* Raises an exception of the system, with all that a handler may want to know in prec: what happened, the settings, the argument and the result. The
   handler can change the settings (*pcw) and the result (*presult) there. flags: FP_...; of several the last one asked below names the exception. */
void __cdecl _raise_exc(_FPIEEE_RECORD *prec, unsigned int *pcw, int flags, int opcode, double *parg1, double *presult)
{
    unsigned long exc_code;
    int sw;

    *(int *)&prec->Cause = 0;
    *(int *)&prec->Enable = 0;
    *(int *)&prec->Status = 0;
    if (flags & FP_INEXACT) {
        prec->Cause.Inexact = 1;
        exc_code = STATUS_FLOAT_INEXACT_RESULT;
    }
    if (flags & FP_UNDERFLOW) {
        prec->Cause.Underflow = 1;
        exc_code = STATUS_FLOAT_UNDERFLOW;
    }
    if (flags & FP_OVERFLOW) {
        prec->Cause.Overflow = 1;
        exc_code = STATUS_FLOAT_OVERFLOW;
    }
    if (flags & FP_ZERODIVIDE) {
        prec->Cause.ZeroDivide = 1;
        exc_code = STATUS_FLOAT_DIVIDE_BY_ZERO;
    }
    if (flags & FP_INVALID) {
        prec->Cause.InvalidOperation = 1;
        exc_code = STATUS_FLOAT_INVALID_OPERATION;
    }
    prec->Enable.InvalidOperation = (*pcw & CW_INVALID) ? 0 : 1;
    prec->Enable.ZeroDivide = (*pcw & CW_ZERODIVIDE) ? 0 : 1;
    prec->Enable.Overflow = (*pcw & CW_OVERFLOW) ? 0 : 1;
    prec->Enable.Underflow = (*pcw & CW_UNDERFLOW) ? 0 : 1;
    prec->Enable.Inexact = (*pcw & CW_INEXACT) ? 0 : 1;
    sw = _statfp();
    if (sw & CW_INVALID)
        prec->Status.InvalidOperation = 1;
    if (sw & CW_ZERODIVIDE)
        prec->Status.ZeroDivide = 1;
    if (sw & CW_OVERFLOW)
        prec->Status.Overflow = 1;
    if (sw & CW_UNDERFLOW)
        prec->Status.Underflow = 1;
    if (sw & CW_INEXACT)
        prec->Status.Inexact = 1;
    switch (*pcw & CW_ROUND) {
    case CW_ROUND_NEAR:
        prec->RoundingMode = _FpRoundNearest;
        break;
    case CW_ROUND_UP:
        prec->RoundingMode = _FpRoundPlusInfinity;
        break;
    case CW_ROUND_DOWN:
        prec->RoundingMode = _FpRoundMinusInfinity;
        break;
    case CW_ROUND_CHOP:
        prec->RoundingMode = _FpRoundChopped;
        break;
    }
    switch (*pcw & CW_PRECISION) {
    case CW_PRECISION_64:
        prec->Precision = _FpPrecisionFull;
        break;
    case CW_PRECISION_53:
        prec->Precision = _FpPrecision53;
        break;
    case CW_PRECISION_24:
        prec->Precision = _FpPrecision24;
        break;
    }
    prec->Operation = opcode;
    prec->Operand1.OperandValid = 1;
    prec->Operand1.Format = _FpFormatFp64;
    prec->Operand1.Value.Fp64Value = *parg1;
    prec->Result.OperandValid = 1;
    prec->Result.Format = _FpFormatFp64;
    prec->Result.Value.Fp64Value = *presult;
    _clrfp();
    RaiseException(exc_code, 0, 1, (unsigned long *)&prec);

    /* the program may have changed the settings and the result */
    if (prec->Enable.InvalidOperation)
        (*pcw) &= ~CW_INVALID;
    if (prec->Enable.ZeroDivide)
        (*pcw) &= ~CW_ZERODIVIDE;
    if (prec->Enable.Overflow)
        (*pcw) &= ~CW_OVERFLOW;
    if (prec->Enable.Underflow)
        (*pcw) &= ~CW_UNDERFLOW;
    if (prec->Enable.Inexact)
        (*pcw) &= ~CW_INEXACT;
    switch (prec->RoundingMode) {
    case _FpRoundNearest:
        *pcw = *pcw & ~CW_ROUND | CW_ROUND_NEAR;
        break;
    case _FpRoundPlusInfinity:
        *pcw = *pcw & ~CW_ROUND | CW_ROUND_UP;
        break;
    case _FpRoundMinusInfinity:
        *pcw = *pcw & ~CW_ROUND | CW_ROUND_DOWN;
        break;
    case _FpRoundChopped:
        *pcw = *pcw & ~CW_ROUND | CW_ROUND_CHOP;
        break;
    }
    switch (prec->Precision) {
    case _FpPrecisionFull:
        *pcw = *pcw & ~CW_ROUND | CW_PRECISION_64;      /* BUG (original): here and in the next two cases CW_PRECISION must be meant. The rounding is
                                                           cleared, and the old precision stays where the new one has fewer bits */
        break;
    case _FpPrecision53:
        *pcw = *pcw & ~CW_ROUND | CW_PRECISION_53;
        break;
    case _FpPrecision24:
        *pcw = *pcw & ~CW_ROUND | CW_PRECISION_24;
        break;
    }
    *presult = prec->Result.Value.Fp64Value;
}

/* For those of flags that are masked in cw: sets the mark in the x87 and puts the value that the rules name into *presult. Returns 1 if nothing is
   left to do, 0 if an exception must be raised. */
int __cdecl _handle_exc(unsigned int flags, double *presult, unsigned int cw)
{
    int flags_p = flags & 0x1f;

    if ((flags & FP_INVALID) && (cw & CW_INVALID)) {
        _set_statfp(CW_INVALID);
        flags_p &= ~FP_INVALID;
    } else if ((flags & FP_ZERODIVIDE) && (cw & CW_ZERODIVIDE)) {
        _set_statfp(CW_ZERODIVIDE);
        flags_p &= ~FP_ZERODIVIDE;
    } else if ((flags & FP_OVERFLOW) && (cw & CW_OVERFLOW)) {
        _set_statfp(CW_OVERFLOW);
        switch (cw & CW_ROUND) {
        case CW_ROUND_NEAR:
            *presult = *presult > 0.0 ? _d_inf : -_d_inf;
            break;
        case CW_ROUND_DOWN:
            *presult = *presult > 0.0 ? _d_max : -_d_inf;
            break;
        case CW_ROUND_UP:
            *presult = *presult > 0.0 ? _d_inf : -_d_max;
            break;
        case CW_ROUND_CHOP:
            *presult = *presult > 0.0 ? _d_max : -_d_max;
            break;
        }
        flags_p &= ~FP_OVERFLOW;
    } else if ((flags & FP_UNDERFLOW) && (cw & CW_UNDERFLOW)) {
        int lost = 0;                           /* bits fell off */

        if (flags & FP_INEXACT)
            lost = 1;
        if (*presult != 0.0) {
            double man, result;
            int expn, newexp;

            man = _decomp(*presult, &expn);
            newexp = expn - UNDERFLOW_SCALE;            /* the function had made the result larger by that much */
            if (newexp < DENORMAL_MIN_EXP) {
                result = man * 0.0;
                lost = 1;
            } else {
                int neg = man < 0;

                EXP_PART(man) = (unsigned short)((EXP_PART(man) & 0x000f) | 0x0010);
                for (; newexp < DOUBLE_MIN_EXP; newexp++) {
                    if ((LO_PART(man) & 0x1) && !lost)
                        lost = 1;
                    LO_PART(man) >>= 1;
                    if (HI_PART(man) & 0x1)
                        LO_PART(man) |= 0x80000000;
                    HI_PART(man) >>= 1;
                }
                if (neg)
                    man = -man;
                result = man;
            }
            *presult = result;
        } else {
            lost = 1;
        }
        if (lost)
            _set_statfp(CW_UNDERFLOW);
        flags_p &= ~FP_UNDERFLOW;
    }
    if ((flags & FP_INEXACT) && (cw & CW_INEXACT)) {
        _set_statfp(CW_INEXACT);
        flags_p &= ~FP_INEXACT;
    }
    return flags_p ? 0 : 1;
}

/* The end of a function with one argument in which something went wrong: `return _except1(...)`. cw: the caller's control word, which is set again.
   Returns the value that the function is to return. */
double __cdecl _except1(int flags, int opcode, double arg, double result, unsigned int cw)
{
    int errtype;

    if (!_handle_exc(flags, &result, cw)) {
        _FPIEEE_RECORD rec;

        rec.Operand2.OperandValid = 0;
        _raise_exc(&rec, &cw, flags, opcode, &arg, &result);
    }
    errtype = _errcode(flags);
    if (!_matherr_flag && errtype)
        return _umatherr(errtype, opcode, arg, 0.0, result, cw);
    _set_errno(errtype);
    RESTORE_CW(cw);
    return result;
}

/* The same for an argument that was no number (a quiet NaN) already: it is the result too, and no exception is raised. */
double __cdecl _handle_qnan1(unsigned int opcode, double x, unsigned int savedcw)
{
    if (!_matherr_flag)
        return _umatherr(_DOMAIN, opcode, x, 0.0, x, savedcw);
    errno = EDOM;
    RESTORE_CW(savedcw);
    return x;
}

/* the names of the functions, for _matherr */
static struct {
    int opcode;
    char *name;
} _names[] = {
    { _FpCodeExp, "exp" }, { _FpCodePow, "pow" }, { _FpCodeLog, "log" }, { _FpCodeLog10, "log10" }, { _FpCodeSinh, "sinh" }, { _FpCodeCosh, "cosh" }, { _FpCodeTanh, "tanh" },
    { _FpCodeAsin, "asin" }, { _FpCodeAcos, "acos" }, { _FpCodeAtan, "atan" }, { _FpCodeAtan2, "atan2" }, { _FpCodeSquareRoot, "sqrt" }, { _FpCodeSin, "sin" }, { _FpCodeCos, "cos" },
    { _FpCodeTan, "tan" }, { _FpCodeCeil, "ceil" }, { _FpCodeFloor, "floor" }, { _FpCodeFabs, "fabs" }, { _FpCodeModf, "modf" }, { _FpCodeLdexp, "ldexp" }, { _FpCodeCabs, "_cabs" },
    { _FpCodeHypot, "_hypot" }, { _FpCodeFmod, "fmod" }, { _FpCodeFrexp, "frexp" }, { _FpCodeY0, "_y0" }, { _FpCodeY1, "_y1" }, { _FpCodeYn, "_yn" }, { _FpCodeLogb, "_logb" },
    { _FpCodeNextafter, "_nextafter" },
};
#define OP_NUM (sizeof(_names) / sizeof(_names[0]))

static __inline char *_get_fname(unsigned int opcode)
{
    int i;

    for (i = 0; i < (int)OP_NUM; i++) {
        if (_names[i].opcode == (int)opcode)
            return _names[i].name;
    }
    return NULL;
}

/* Asks the program's own _matherr. If that returns 0, errno is set. Returns the result, which _matherr may have changed. */
double __cdecl _umatherr(int type, unsigned int opcode, double arg1, double arg2, double retval, unsigned int cw)
{
    struct _exception exc;

    if (exc.name = _get_fname(opcode)) {
        exc.type = type;
        *(DOUBLE *)&exc.arg1 = *(DOUBLE *)&arg1;        /* copied by their bits, not over the x87 */
        *(DOUBLE *)&exc.arg2 = *(DOUBLE *)&arg2;
        *(DOUBLE *)&exc.retval = *(DOUBLE *)&retval;
        RESTORE_CW(cw);
        if (!_matherr(&exc))
            _set_errno(type);
        return exc.retval;
    } else {
        RESTORE_CW(cw);
        _set_errno(type);
        return retval;
    }
}

/* errno for a kind of error of math.h; a result that is too small and lost digits set none */
void __cdecl _set_errno(int matherrtype)
{
    switch (matherrtype) {
    case _DOMAIN:
        errno = EDOM;
        break;
    case _SING:
    case _OVERFLOW:
        errno = ERANGE;
        break;
    }
}

/* Returns the kind of error of math.h (_DOMAIN ...) for FP_... flags, 0 if there is none for them, as with a result that is only not exact. */
int __cdecl _errcode(unsigned int flags)
{
    int errtype;

    if (flags & FP_LOSS)
        errtype = _TLOSS;
    else if (flags & FP_INVALID)
        errtype = _DOMAIN;
    else if (flags & FP_ZERODIVIDE)
        errtype = _SING;
    else if (flags & FP_OVERFLOW)
        errtype = _OVERFLOW;
    else if (flags & FP_UNDERFLOW)
        errtype = _UNDERFLOW;
    else
        errtype = 0;
    return errtype;
}
