/* floor: the next whole number below. Written from the program's instructions. */
#include "fpmath.h"

unsigned int _roundfloor = 0x173f;      /* the control word in which the x87 rounds down (CW_ROUND_DOWN), counts with 64 bits and raises no
                                           exceptions. The name is ours */

double __cdecl floor(double x)
{
    unsigned int savedcw;
    double result;

    savedcw = _ctrlfp(_roundfloor, 0xffff);
    if (IS_SPECIAL(x)) {
        switch (_sptype(x)) {
        case T_PINF:
        case T_NINF:
            return RESTORE_CW(savedcw), x;
        case T_QNAN:
            return _handle_qnan1(OP_FLOOR, x, savedcw);
        default:
            return _except1(FP_INVALID, OP_FLOOR, x, x + 1.0, savedcw);
        }
    }
    result = _frnd(x);
    if (result == x)
        return RESTORE_CW(savedcw), result;
    else if (savedcw & CW_INEXACT)              /* the program does not want to hear that the result is not exact */
        return RESTORE_CW(savedcw), result;
    else
        return _except1(FP_INEXACT, OP_FLOOR, x, result, savedcw);
}
