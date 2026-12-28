/* From the runtime's long numbers (_LDBL12, 12 bytes; fltintrn.h) to double and float. _atodbl and _atoflt are the entrances, called for scanf
   (cvt.c): a text becomes a long number (strgtold.c), and _ld12cvt rounds that to the bits of the wanted kind. Here such a number stands as three
   32-bit parts, the highest first; bit 0 is the highest bit of the first part. Written from the program's instructions; the names come from patterns
   in Ghidra, which knows these functions. */
#include "fltintrn.h"

typedef enum { INTRNCVT_OK, INTRNCVT_OVERFLOW, INTRNCVT_UNDERFLOW } INTRNCVT_STATUS;

/* A kind of number: how many bits each part of it has. */
typedef struct {
    int max_exp;                /* from this exponent on it is infinite */
    int min_exp;                /* up to this one it is a very small one, without hidden bit */
    int precision;              /* bits of the number itself, the hidden one too */
    int exp_width;              /* bits of the exponent */
    int format_width;           /* all bits */
    int bias;                   /* this much is added to the exponent */
} FpFormatDescriptor;

/* in the order of the fields above */
static FpFormatDescriptor DoubleFormat = { 1024, -1023, 53, 11, 64, 1023 };
static FpFormatDescriptor FloatFormat = { 128, -127, 24, 8, 32, 127 };

#define MAX_MAN 3               /* three 32-bit parts, the highest first */
#define MAX_ULONG ((unsigned long)0xffffffff)
#define MSB_ULONG ((unsigned long)0x80000000)
#define BITS 32

/* Returns 1 if all bits behind number nbit are zero. */
int __cdecl _ZeroTail(unsigned long *man, int nbit)
{
    int nl = nbit / BITS;
    int nb = BITS - 1 - nbit % BITS;
    unsigned long bitmask = ~(MAX_ULONG << nb);

    if (man[nl] & bitmask)
        return 0;
    nl++;
    for (; nl < MAX_MAN; nl++)
        if (man[nl])
            return 0;
    return 1;
}

/* Adds one at bit nbit. Returns 1 if it ran over at the top. */
int __cdecl _IncMan(unsigned long *man, int nbit)
{
    int nl = nbit / BITS;
    int nb = BITS - 1 - nbit % BITS;
    unsigned long one = (unsigned long)1 << nb;
    int carry;

    carry = __addl(man[nl], one, &man[nl]);
    nl--;
    for (; nl >= 0 && carry; nl--)
        carry = __addl(man[nl], (unsigned long)1, &man[nl]);
    return carry;
}

/* Rounds to so many bits: adds one to the last of them if more than a half stands behind it. An exact half adds nothing, whether that last bit is odd
   or even. The bit of the half stays as it is, all behind it become zero. Returns 1 if it ran over at the top. */
int __cdecl _RoundMan(unsigned long *man, int precision)
{
    int retval = 0;
    int i;
    int rndbit = precision - 1;
    int nbit = rndbit + 1;
    int nl = nbit / BITS;
    int nb = BITS - 1 - nbit % BITS;
    unsigned long rndmask = (unsigned long)1 << nb;

    if ((man[nl] & rndmask) && !_ZeroTail(man, rndbit + 1))
        retval = _IncMan(man, rndbit);
    man[nl] &= MAX_ULONG << nb;
    for (i = nl + 1; i < MAX_MAN; i++)
        man[i] = (unsigned long)0;
    return retval;
}

void __cdecl _CopyMan(unsigned long *dest, unsigned long *src)
{
    unsigned long *p, *q;
    int i;

    p = src;
    q = dest;
    for (i = 0; i < MAX_MAN; i++)
        *q++ = *p++;
}

#ifndef LIBCMT_PC               /* every call has it written out. The PC's library also has the function itself, the Xbox program has not: this keeps
                                   the compiler from making one */
static __inline
#endif
void __cdecl _FillZeroMan(unsigned long *man)
{
    int i;

    for (i = 0; i < MAX_MAN; i++)
        man[i] = 0;
}

int __cdecl _IsZeroMan(unsigned long *man)
{
    int i;

    for (i = 0; i < MAX_MAN; i++)
        if (man[i])
            return 0;
    return 1;
}

/* Shifts n bits to the right. */
void __cdecl _ShrMan(unsigned long *man, int n)
{
    int i, n1, n2;
    unsigned long mask;
    unsigned long carry_from_left;
    volatile unsigned long carry_to_right;      /* the program stores it and reads it back at once, though a register is free */

    n1 = n / BITS;
    n2 = n % BITS;
    mask = ~(MAX_ULONG << n2);
    carry_from_left = 0;
    for (i = 0; i < MAX_MAN; i++) {
        carry_to_right = man[i] & mask;
        man[i] >>= n2;
        man[i] |= carry_from_left;
        carry_from_left = carry_to_right << (BITS - n2);
    }
    for (i = MAX_MAN - 1; i >= 0; i--) {
        if (i >= n1)
            man[i] = man[i - n1];
        else
            man[i] = 0;
    }
}

/* Rounds *pld12 to the kind that format describes and writes it to d. Says whether it was too large (it became infinite) or too small (it became
   0, or a very small one without hidden bit). */
INTRNCVT_STATUS __cdecl _ld12cvt(_LDBL12 *pld12, void *d, FpFormatDescriptor *format)
{
    unsigned long man[MAX_MAN];
    unsigned long saved_man[MAX_MAN];
    unsigned int msw;
    unsigned int bexp;
    int exponent, sign;
    INTRNCVT_STATUS retval;

    exponent = (*(unsigned short *)(pld12->ld12 + 10) & 0x7fff) - 0x3fff;
    sign = *(unsigned short *)(pld12->ld12 + 10) & 0x8000;
    man[0] = *(unsigned long *)(pld12->ld12 + 6);
    man[1] = *(unsigned long *)(pld12->ld12 + 2);
    man[2] = *(unsigned short *)pld12->ld12 << 16;

    if (exponent == 0 - 0x3fff) {
        bexp = 0;
        if (_IsZeroMan(man)) {
            retval = INTRNCVT_OK;
        } else {
            _FillZeroMan(man);
            retval = INTRNCVT_UNDERFLOW;
        }
    } else {
        _CopyMan(saved_man, man);
        if (_RoundMan(man, format->precision))
            exponent++;
        if (exponent < format->min_exp - format->precision) {   /* too small even with fewer bits */
            _FillZeroMan(man);
            bexp = 0;
            retval = INTRNCVT_UNDERFLOW;
        } else if (exponent <= format->min_exp) {               /* fewer bits */
            exponent = format->min_exp - exponent;
            _CopyMan(man, saved_man);
            _ShrMan(man, exponent);
            _RoundMan(man, format->precision);
            _ShrMan(man, format->exp_width + 1);
            bexp = 0;
            retval = INTRNCVT_UNDERFLOW;
        } else if (exponent >= format->max_exp) {               /* infinite */
            _FillZeroMan(man);
            man[0] |= MSB_ULONG;
            _ShrMan(man, format->exp_width);
            bexp = format->max_exp + format->bias;
            retval = INTRNCVT_OVERFLOW;
        } else {
            bexp = exponent + format->bias;
            man[0] &= (~MSB_ULONG);                             /* the first bit is not written */
            _ShrMan(man, format->exp_width);
            retval = INTRNCVT_OK;
        }
    }
    /* put sign, exponent and number together */
    msw = (bexp << (BITS - 1 - format->exp_width)) | (sign ? MSB_ULONG : 0) | man[0];
    if (format->format_width == 64) {
        ((unsigned long *)d)[1] = msw;
        ((unsigned long *)d)[0] = man[1];
    } else if (format->format_width == 32) {
        *(unsigned long *)d = msw;
    }
    return retval;
}

int __cdecl _ld12tod(_LDBL12 *pld12, DOUBLE *d)
{
    return _ld12cvt(pld12, d, &DoubleFormat);
}

int __cdecl _ld12tof(_LDBL12 *pld12, FLOAT *f)
{
    return _ld12cvt(pld12, f, &FloatFormat);
}

#ifdef LIBCMT_PC                /* the PC's library has these for long doubles too (libs/pc/LIBCMT/from-xbox.tsv sets the name); neither program does */
int __cdecl _ld12told(_LDBL12 *pld12, _LDOUBLE *ld)
{
    unsigned short exponent, sign;
    unsigned long man[MAX_MAN];
    INTRNCVT_STATUS retval = INTRNCVT_OK;

    exponent = EXP_12(pld12) & 0x7fff;
    sign = EXP_12(pld12) & 0x8000;
    man[0] = ULONG_12(pld12, 6);
    man[1] = ULONG_12(pld12, 2);
    man[2] = USHORT_12(pld12, 0) << 16;

    if (_RoundMan(man, 64)) {
        man[0] = MSB_ULONG;                     /* it ran over: the number itself is 1 again */
        exponent++;
    }
    if (exponent == EXP_MAX)
        retval = INTRNCVT_OVERFLOW;
    *(unsigned long *)(ld->ld + 4) = man[0];
    *(unsigned long *)ld->ld = man[1];
    *(unsigned short *)(ld->ld + 8) = sign | exponent;
    return retval;
}
#endif

/* The text str as a double (_atoflt: as a float). Returns an INTRNCVT_ number; whether str is a number at all nobody hears. */
int __cdecl _atodbl(DOUBLE *d, char *str)
{
    char *EndPtr;
    _LDBL12 ld12;

    __strgtold12(&ld12, &EndPtr, str, 0, 0, 0, 0);
    return _ld12tod(&ld12, d);
}

#ifdef LIBCMT_PC
int __cdecl _atoldbl(_LDOUBLE *ld, char *str)
{
    char *EndPtr;
    _LDBL12 ld12;

    __strgtold12(&ld12, &EndPtr, str, 1, 0, 0, 0);
    return _ld12told(&ld12, ld);
}
#endif

int __cdecl _atoflt(FLOAT *f, char *str)
{
    char *EndPtr;
    _LDBL12 ld12;

    __strgtold12(&ld12, &EndPtr, str, 0, 0, 0, 0);
    return _ld12tof(&ld12, f);
}
