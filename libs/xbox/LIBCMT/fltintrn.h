/* What the number routines and their users share. The published source has it in fltintrn.h and cvt.h.
   After the published source of the runtime (Visual C++ 7.0, crt/src/fltintrn.h), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#ifndef FLTINTRN_H
#define FLTINTRN_H
typedef struct { double x; } DOUBLE;            /* so that no x87 instruction touches the number on its way */
#define CVTBUFSIZE (309 + 40)                   /* the largest double has 309 digits */

/* printf calls the routines over a table: a program without floats is linked without them. */
typedef void(__cdecl *PFV)(void);
typedef void(__cdecl *PF0)(DOUBLE *, char *, int, int, int);
typedef void(__cdecl *PF1)(char *);
extern PFV _cfltcvt_tab[6];
#define _cfltcvt(a, b, c, d, e) (*((PF0)_cfltcvt_tab[0]))(a, b, c, d, e)
#define _cropzeros(a) (*((PF1)_cfltcvt_tab[1]))(a)
#define _forcdecpt(a) (*((PF1)_cfltcvt_tab[3]))(a)

typedef struct { float x; } FLOAT;
typedef struct _strflt {                        /* a number as digits */
    int sign;                                   /* '-' or ' ' */
    int decpt;                                  /* where the point stands */
    int flag;
    char *mantissa;                             /* the digits */
} *STRFLT;
#define MAXDIGITS 24                            /* room for the digits; the size is read off the program's stack */

extern char __decimal_point[];
typedef struct {                                /* what $I10_OUTPUT makes of a number */
    short exp;                                  /* where the point stands */
    char sign;                                  /* '-' or ' ' */
    char ManLen;                                /* how many digits */
    char man[MAXDIGITS];
} FOS;

typedef struct { unsigned char ld12[12]; } _LDBL12;    /* a long double with 16 bits more behind the end */
typedef struct { unsigned char ld[10]; } _LDOUBLE;     /* the 80 bits of the x87 */

void __cdecl _fptostr(char *buf, int digits, STRFLT pflt);
STRFLT __cdecl _fltout2(DOUBLE x, STRFLT flt, char *resultstr);
int __cdecl _atodbl(DOUBLE *d, char *str);
int __cdecl _atoflt(FLOAT *f, char *str);
int __cdecl __addl(unsigned long x, unsigned long y, unsigned long *sum);

/* Counting with the 12-byte numbers: 16 bits behind the end, 64 bits, then sign and exponent. Three parts of 32 bits hold them as one whole number. */
#define LO_12(x) (*(unsigned long *)(x)->ld12)
#define MID_12(x) (*(unsigned long *)((x)->ld12 + 4))
#define HI_12(x) (*(unsigned long *)((x)->ld12 + 8))
#define EXP_12(x) (*(unsigned short *)((x)->ld12 + 10))
#define USHORT_12(x, at) (*(unsigned short *)((x)->ld12 + (at)))
#define ULONG_12(x, at) (*(unsigned long *)((x)->ld12 + (at)))
#define MSB_LONG 0x80000000
#define EXP_MAX 0x7fff                          /* infinite */
#define EXP_HALF 0x3ffe                         /* the exponent of a number from 0.5 to 1 */
void __cdecl __add_12(_LDBL12 *x, _LDBL12 *y);
void __cdecl __shl_12(_LDBL12 *p);
void __cdecl __shr_12(_LDBL12 *p);
void __cdecl __mtold12(char *manptr, unsigned int manlen, _LDBL12 *ld12);
void __cdecl __ld12mul(_LDBL12 *px, _LDBL12 *py);
void __cdecl __multtenpow12(_LDBL12 *pld12, int pow, unsigned int mult12);
unsigned int __cdecl __strgtold12(_LDBL12 *pld12, char **p_end_ptr, char *str, int mult12, int scale, int decpt, int implicit_E);
int __cdecl $I10_OUTPUT(_LDOUBLE ld, int ndigits, unsigned int output_flags, FOS *fos);
#endif
