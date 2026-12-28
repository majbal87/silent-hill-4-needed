/* Counting with numbers of 12 bytes: 16 bits behind the end, the 64 bits of a long double, then sign and exponent. The number routines work with them, so that a long double comes out right to the last bit.
   Three parts of 32 bits hold such a number as one whole number. __ld12mul, __multtenpow12 (tenpow.c) and the tables (constpow.c) have their names from the library file, the macros from us.
   The other routines for these numbers come from ../../xbox/LIBCMT (mantold.c, intrncvt.c, strgtold.c), whose header fltintrn.h says the same. */
#ifndef LD12_H
#define LD12_H
typedef struct { unsigned char ld12[12]; } _LDBL12;

#define LO_12(x) (*(unsigned long *)(x)->ld12)
#define MID_12(x) (*(unsigned long *)((x)->ld12 + 4))
#define HI_12(x) (*(unsigned long *)((x)->ld12 + 8))
#define EXP_12(x) (*(unsigned short *)((x)->ld12 + 10))
#define USHORT_12(x, at) (*(unsigned short *)((x)->ld12 + (at)))
#define ULONG_12(x, at) (*(unsigned long *)((x)->ld12 + (at)))
#define MSB_LONG 0x80000000
#define EXP_MAX 0x7fff                          /* infinite */
#define EXP_HALF 0x3ffe                         /* the exponent of a number from 0.5 to 1 */

extern _LDBL12 _pow10pos[], _pow10neg[];
int __cdecl __addl(unsigned long x, unsigned long y, unsigned long *sum);       /* mantold.c; -> 1 if it ran over */
void __cdecl __shl_12(_LDBL12 *p);
void __cdecl __shr_12(_LDBL12 *p);
void __cdecl __ld12mul(_LDBL12 *px, _LDBL12 *py);
void __cdecl __multtenpow12(_LDBL12 *pld12, int pow, unsigned int mult12);
#endif
