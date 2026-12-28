/* What the C files of the runtime's mathematics share. Their source does not ship with the compiler. The names of functions, variables and arguments are those of the library file (libcmt.lib,
   whose members still have their records for the debugger); the names of the macros and of the numbers are ours.
   floor.c, fpexcept.c, ieeemisc.c, powhlp.c and util.c are compiled with /Op (their first line): what C stores into a double then really goes through memory and is rounded there. For the others it makes no
   difference. */
#ifndef FPMATH_H
#define FPMATH_H

/* What a function like _logb does, in short: it sets the control word CW_WORK and keeps the caller's; looks at special numbers; counts; and goes back over RESTORE_CW if all is well, else over _except1 or
   _except2 (one or two arguments), which tell the program about it and give the caller's control word back. */

/* the parts of a double: 16-bit part 3 has the sign, the exponent and 4 bits of the number */
#define EXP_PART(x) (((unsigned short *)&(x))[3])
#define HI_PART(x) (((unsigned long *)&(x))[1])
#define LO_PART(x) (((unsigned long *)&(x))[0])
#define EXP_SIGN 0x8000                         /* the sign, in EXP_PART */
#define HI_SIGN 0x80000000                      /* the same, in HI_PART */
#define EXP_BIAS 0x3fe                          /* so that the number itself is 0.5 to 1 */
#define EXPONENT(x) ((int)((EXP_PART(x) & 0x7ff0) >> 4) - EXP_BIAS)
#define IS_SPECIAL(x) ((EXP_PART(x) & 0x7ff0) == 0x7ff0)        /* infinite, or no number */
#define IS_DENORMAL(x) ((EXP_PART(x) & 0x7ff0) == 0 && ((HI_PART(x) & 0xfffff) || LO_PART(x)))
#define IS_QNAN(x) ((EXP_PART(x) & 0x7ff8) == 0x7ff8)           /* no number, the quiet kind */
#define IS_SNAN(x) ((EXP_PART(x) & 0x7ff8) == 0x7ff0 && ((HI_PART(x) & 0x7ffff) || LO_PART(x)))         /* the kind that signals */
#define IS_PINF(x) (HI_PART(x) == 0x7ff00000 && LO_PART(x) == 0)
#define IS_NINF(x) (HI_PART(x) == 0xfff00000 && LO_PART(x) == 0)
#define EXP_ADJUST 1536                         /* a result too large or too small for a double is told with an exponent that many lower or higher */

/* what _sptype says of a special number; 0 for an ordinary one */
#define T_PINF 1
#define T_NINF 2
#define T_QNAN 3
#define T_SNAN 4

/* what went wrong */
#define FP_OVERFLOW 0x01
#define FP_UNDERFLOW 0x02
#define FP_ZERODIVIDE 0x04
#define FP_INVALID 0x08
#define FP_INEXACT 0x10
#define FP_LOSS 0x20                            /* all digits of the result are lost (_TLOSS of math.h). No source here reports it */
#define FP_IEEE 0x1f                            /* those that the x87 knows: all but FP_LOSS */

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
#define CW_AFFINE 0x1000                        /* two infinities, plus and minus; only the 80287 looks at it */
#define CW_ALL 0xffff
#define CW_WORK 0x133f                          /* what the functions count with: no exceptions, 64 bits, to the nearest */

/* special numbers, which util.c gives by their bits */
typedef union { long lng[2]; double dbl; } _dbl;
extern _dbl _d_inf, _d_ind, _d_max, _d_min, _d_mzero;
#define D_INF (_d_inf.dbl)                    /* infinite */
#define D_IND (_d_ind.dbl)                    /* no number: what the x87 itself gives for 0 / 0 */
#define D_MAX (_d_max.dbl)                    /* the largest */
#define D_MZERO (_d_mzero.dbl)                /* minus zero */

/* fpctrl.c */
int __cdecl _statfp(void);
int __cdecl _clrfp(void);
int __cdecl _ctrlfp(unsigned int newctrl, unsigned int _mask);
void __cdecl _set_statfp(unsigned int sw);
#define RESTORE_CW(cw) _ctrlfp((cw), CW_ALL)

/* util.c, frnd.c */
double __cdecl _set_exp(double x, int exp);
int __cdecl _get_exp(double x);
double __cdecl _add_exp(double x, int exp);
double __cdecl _set_bexp(double x, int bexp);
int __cdecl _sptype(double x);
double __cdecl _decomp(double x, int *pexp);
double __cdecl _frnd(double x);

/* fpexcept.c, 87except.c, matherr.c */
double __cdecl _handle_qnan1(unsigned int opcode, double x, unsigned int savedcw);
double __cdecl _handle_qnan2(unsigned int opcode, double x, double y, unsigned int savedcw);
double __cdecl _except1(int flags, int opcode, double arg, double result, unsigned int cw);
double __cdecl _except2(int flags, int opcode, double arg1, double arg2, double result, unsigned int cw);
int __cdecl _handle_exc(unsigned int flags, double *presult, unsigned int cw);
void __cdecl _set_errno(int matherrtype);
extern int _matherr_flag;                       /* 0 when the program has a _matherr of its own */
#endif
