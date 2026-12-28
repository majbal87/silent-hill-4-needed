// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /Op
/* What the mathematical functions do when something went wrong. They end in _except1 or _except2 (one or two arguments), or in _handle_qnan1 or 2 if an argument was no number already (then only 3 and 4). The order:
     1. _handle_exc: is the exception masked in the caller's control word? That is the normal case; then it only notes the error in the x87's status word and, where the rules want it, changes the result
     2. if not, _raise_exc: a system exception, which a handler of the program may answer with another result
     3. _matherr, if the program has one of its own (_umatherr); else errno (_set_errno)
     4. the caller's control word comes back (_umatherr does that before it asks _matherr).
   Written from the library's instructions. */
#include "fpmath.h"
#include "fltintrn.h"                           /* the kit's: DOUBLE, a double that is copied by its bits */
#include <math.h>
#include <fpieee.h>
#include <errno.h>
#include <windows.h>

void __cdecl _raise_exc(_FPIEEE_RECORD *prec, unsigned int *pcw, int flags, int opcode, double *parg1, double *presult);
double __cdecl _umatherr(int type, unsigned int opcode, double arg1, double arg2, double retval, unsigned int cw);
int __cdecl _errcode(unsigned int flags);

int _matherr_flag;                      /* 0 when the program has a _matherr of its own: matherr.c, which has ours, gives it another value */

/* Raises a system exception for the program, with all it may want to know in *prec (fpieee.h). If a handler lets the program go on, its result is taken, and the exceptions that it has switched
   on; one that it has switched off stays on. Rounding and precision come out wrong (at the end) */
void __cdecl _raise_exc(_FPIEEE_RECORD *prec, unsigned int *pcw, int flags, int opcode, double *parg1, double *presult)
{
    DWORD exc_code;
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
    RaiseException(exc_code, 0, 1, (ULONG_PTR *)&prec);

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
        *pcw = *pcw & ~CW_ROUND | CW_PRECISION_64;      /* BUG (original): all three cases clear the rounding and not the precision. So afterwards it is always to the nearest, and the precision never becomes lower */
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

/* When the program wants no exceptions: gives the value that the rules name instead: for a result that is too large the greatest number or infinite, by the direction of rounding; for one that is too small the number
   with fewer bits, or 0. Returns 1 if nothing is left to do, 0 if one of the errors is not masked */
int __cdecl _handle_exc(unsigned int flags, double *presult, unsigned int cw)
{
    int flags_p = flags & FP_IEEE;              /* what is still to be told */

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
            *presult = *presult > 0.0 ? D_INF : -D_INF;
            break;
        case CW_ROUND_DOWN:
            *presult = *presult > 0.0 ? D_MAX : -D_INF;
            break;
        case CW_ROUND_UP:
            *presult = *presult > 0.0 ? D_INF : -D_MAX;
            break;
        case CW_ROUND_CHOP:
            *presult = *presult > 0.0 ? D_MAX : -D_MAX;
            break;
        }
        flags_p &= ~FP_OVERFLOW;
    } else if ((flags & FP_UNDERFLOW) && (cw & CW_UNDERFLOW)) {
        int lost = 0;                           /* bits fell off */

        if (flags & FP_INEXACT)
            lost = 1;
        if (*presult != 0.0) {
            double result;
            int expn, newexp;

            result = _decomp(*presult, &expn);
            newexp = expn - EXP_ADJUST;                 /* the function had made the result larger by that much */
            if (newexp < -1074) {               /* below the smallest double there is */
                result *= 0.0;                   /* zero, with the sign */
                lost = 1;
            } else {
                int neg = result < 0;

                /* put the leading 1 where it can be seen, and move everything to the right until the exponent is the smallest that a double has (-1021) */
                EXP_PART(result) = (unsigned short)((EXP_PART(result) & 0x000f) | 0x0010);
                for (; newexp < -1021; newexp++) {
                    if ((LO_PART(result) & 0x1) && !lost)
                        lost = 1;
                    LO_PART(result) >>= 1;
                    if (HI_PART(result) & 0x1)
                        LO_PART(result) |= 0x80000000;
                    HI_PART(result) >>= 1;
                }
                if (neg)
                    result = -result;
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

/* matherrtype: a kind of math.h (_DOMAIN ...). A result that is too small (_UNDERFLOW) is no error for errno, nor is _TLOSS */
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

/* The name of a function, for _matherr; opcode: its number in fpieee.h. NULL if it is not in the list */
static char *_get_fname(unsigned int opcode)
{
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
    int i;

    for (i = 0; i < (int)(sizeof(_names) / sizeof(_names[0])); i++) {
        if (_names[i].opcode == (int)opcode)
            return _names[i].name;
    }
    return NULL;
}

/* Which kind of math.h the error is, for _matherr; 0 if none. If there are several, the first in this order */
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

/* Asks the program's own _matherr, which may give another result; if it returns 0 it has not dealt with the error, and errno is set */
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

/* An argument was no number already, the quiet kind: that is the result too, and a domain error */
double __cdecl _handle_qnan1(unsigned int opcode, double x, unsigned int savedcw)
{
    if (!_matherr_flag)
        return _umatherr(_DOMAIN, opcode, x, 0.0, x, savedcw);
    errno = EDOM;
    RESTORE_CW(savedcw);
    return x;
}

double __cdecl _handle_qnan2(unsigned int opcode, double x, double y, unsigned int savedcw)
{
    double result = x + y;

    if (!_matherr_flag)
        return _umatherr(_DOMAIN, opcode, x, y, result, savedcw);
    errno = EDOM;
    RESTORE_CW(savedcw);
    return result;
}

/* functions with one argument */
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

/* functions with two */
double __cdecl _except2(int flags, int opcode, double arg1, double arg2, double result, unsigned int cw)
{
    int errtype;

    if (!_handle_exc(flags, &result, cw)) {
        _FPIEEE_RECORD rec;

        rec.Operand2.Value.Fp64Value = arg2;
        rec.Operand2.Format = _FpFormatFp64;
        rec.Operand2.OperandValid = 1;
        _raise_exc(&rec, &cw, flags, opcode, &arg1, &result);
    }
    errtype = _errcode(flags);
    if (!_matherr_flag && errtype)
        return _umatherr(errtype, opcode, arg1, arg2, result, cw);
    _set_errno(errtype);
    RESTORE_CW(cw);
    return result;
}
