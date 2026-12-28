/* Sums and shifts of the 12-byte numbers (fltintrn.h), and digits to such a number. __add_12, __shl_12 and __shr_12 take all 12 bytes as one whole
   number, so the caller puts the exponent away first. Written from the program's instructions; the names of the small ones come from patterns in
   Ghidra. */
#include "fltintrn.h"

/* *sum = x + y. Returns 1 if it ran over. */
int __cdecl __addl(unsigned long x, unsigned long y, unsigned long *sum)
{
    unsigned long r;
    int carry = 0;

    r = x + y;
    if (r < x || r < y)
        carry = 1;
    *sum = r;
    return carry;
}

/* x = x + y */
void __cdecl __add_12(_LDBL12 *x, _LDBL12 *y)
{
    int c0, c1, c2;

    c0 = __addl(LO_12(x), LO_12(y), &LO_12(x));
    if (c0) {
        c1 = __addl(MID_12(x), (unsigned long)1, &MID_12(x));
        if (c1)
            HI_12(x)++;
    }
    c2 = __addl(MID_12(x), MID_12(y), &MID_12(x));
    if (c2)
        HI_12(x)++;
    __addl(HI_12(x), HI_12(y), &HI_12(x));
}

/* one bit to the left */
void __cdecl __shl_12(_LDBL12 *p)
{
    unsigned long c0, c1;

    c0 = LO_12(p) & MSB_LONG ? 1 : 0;
    c1 = MID_12(p) & MSB_LONG ? 1 : 0;
    LO_12(p) <<= 1;
    MID_12(p) = MID_12(p) << 1 | c0;
    HI_12(p) = HI_12(p) << 1 | c1;
}

/* one bit to the right */
void __cdecl __shr_12(_LDBL12 *p)
{
    unsigned long c2, c1;

    c2 = HI_12(p) & 0x1 ? MSB_LONG : 0;
    c1 = MID_12(p) & 0x1 ? MSB_LONG : 0;
    HI_12(p) >>= 1;
    MID_12(p) = MID_12(p) >> 1 | c2;
    LO_12(p) = LO_12(p) >> 1 | c1;
}

/* Digits to a number. manptr: manlen digits as numbers 0 to 9, no point; they must not all be 0. */
void __cdecl __mtold12(char *manptr, unsigned int manlen, _LDBL12 *ld12)
{
    _LDBL12 tmp;
    unsigned short expn = EXP_HALF + 80;        /* that of a whole number of 80 bits */

    LO_12(ld12) = 0;
    MID_12(ld12) = 0;
    HI_12(ld12) = 0;
    for (; manlen > 0; manlen--, manptr++) {
        tmp = *ld12;                            /* times 10: times 4, plus itself, times 2 */
        __shl_12(ld12);
        __shl_12(ld12);
        __add_12(ld12, &tmp);
        __shl_12(ld12);
        LO_12(&tmp) = (unsigned long)*manptr;
        MID_12(&tmp) = 0;
        HI_12(&tmp) = 0;
        __add_12(ld12, &tmp);
    }
    /* the first bit to its place, 16 at a time, then one by one */
    while (HI_12(ld12) == 0) {
        HI_12(ld12) = MID_12(ld12) >> 16;
        MID_12(ld12) = LO_12(ld12) >> 16 | MID_12(ld12) << 16;
        LO_12(ld12) <<= 16;
        expn -= 16;
    }
    while ((HI_12(ld12) & 0x8000) == 0) {
        __shl_12(ld12);
        expn--;
    }
    EXP_12(ld12) = expn;
}
