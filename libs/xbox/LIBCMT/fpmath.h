/* What the files of the mathematical functions share. They are not in the published source; the names of the functions come from patterns in Ghidra
   and from the reference's list of functions (libs/README.md), and the PC's runtime library (libcmt.lib of Visual C++ 7.0) has them too; the names of
   the macros are ours. */
#ifndef FPMATH_H
#define FPMATH_H

/* the parts of a double: 16-bit part 3 has the sign, the exponent and 4 bits of the number */
#define EXP_PART(x) (((unsigned short *)&(x))[3])
#define HI_PART(x) (((unsigned long *)&(x))[1])
#define LO_PART(x) (((unsigned long *)&(x))[0])
#define SIGN_BIT 0x8000                         /* in EXP_PART */
#define EXP_BIAS 0x3fe                          /* so that the number itself is 0.5 to 1 */
#define EXPONENT(x) ((int)((EXP_PART(x) & 0x7ff0) >> 4) - EXP_BIAS)
#define IS_SPECIAL(x) ((EXP_PART(x) & 0x7ff0) == 0x7ff0)        /* infinite, or no number (NaN) */
#define IS_DENORMAL(x) ((EXP_PART(x) & 0x7ff0) == 0 && ((HI_PART(x) & 0xfffff) || LO_PART(x)))

/* what _sptype says of a special number: infinite, minus infinite, and the two kinds of NaN: a quiet one, and one that raises an exception when it is
   used */
#define T_PINF 1
#define T_NINF 2
#define T_QNAN 3
#define T_SNAN 4

/* what went wrong; FP_LOSS: so many digits were lost that the result means nothing */
#define FP_OVERFLOW 0x01
#define FP_UNDERFLOW 0x02
#define FP_ZERODIVIDE 0x04
#define FP_INVALID 0x08
#define FP_INEXACT 0x10
#define FP_LOSS 0x20

/* the control word and the status word of the x87 */
#define CW_INVALID 0x01
#define CW_DENORMAL 0x02
#define CW_ZERODIVIDE 0x04
#define CW_OVERFLOW 0x08
#define CW_UNDERFLOW 0x10
#define CW_INEXACT 0x20
#define CW_PRECISION 0x300
#define CW_PRECISION_24 0x000
#define CW_PRECISION_53 0x200
#define CW_PRECISION_64 0x300
#define CW_ROUND 0xc00
#define CW_ROUND_NEAR 0x000
#define CW_ROUND_DOWN 0x400
#define CW_ROUND_UP 0x800
#define CW_ROUND_CHOP 0xc00
#define CW_AFFINE 0x1000                        /* two infinities, plus and minus; only the 8087 and the 80287 look at it */

#define OP_FLOOR 11                             /* the same numbers as _FP_OPERATION_CODE in fpieee.h */

extern double _d_inf, _d_max;
extern int _matherr_flag;                       /* 0 when the program has a _matherr of its own */

int __cdecl _statfp(void);                      /* the status word */
int __cdecl _clrfp(void);                       /* the same, and clears the marks of the exceptions */
int __cdecl _ctrlfp(unsigned int newctrl, unsigned int mask);       /* sets the bits of mask in the control word; returns the old one */
void __cdecl _set_statfp(unsigned int flags);
#define RESTORE_CW(cw) _ctrlfp((cw), 0xffff)
double __cdecl _set_exp(double x, int exp);
int __cdecl _sptype(double x);
double __cdecl _decomp(double x, int *pexp);
double __cdecl _frnd(double x);
double __cdecl _handle_qnan1(unsigned int opcode, double x, unsigned int savedcw);
double __cdecl _except1(int flags, int opcode, double arg, double result, unsigned int cw);
#endif
