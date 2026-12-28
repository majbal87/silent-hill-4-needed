/* 12-byte numbers times each other and times powers of ten. Written from the library's instructions; the same as the Xbox part's, but the tables are in a file of their own (constpow.c). */
#include "ld12.h"

/* px = px * py */
void __cdecl __ld12mul(_LDBL12 *px, _LDBL12 *py)
{
    unsigned short sign;
    int sticky = 0;                 /* bits fell off at the end */
    _LDBL12 tempman;
    unsigned short expx, expy, expsum;
    int i, j;
    int poffs, qoffs, roffs;       /* places in px, py and tempman, in bytes */

    LO_12(&tempman) = 0;
    MID_12(&tempman) = 0;
    HI_12(&tempman) = 0;
    expx = EXP_12(px);
    expy = EXP_12(py);
    sign = (expx ^ expy) & 0x8000;
    expx &= 0x7fff;
    expy &= 0x7fff;
    expsum = expx + expy;
    if (expx >= EXP_MAX || expy >= EXP_MAX || expsum > EXP_MAX + EXP_HALF) {
        HI_12(px) = sign ? 0xffff8000 : 0x7fff8000;     /* infinite */
        MID_12(px) = 0;
        LO_12(px) = 0;
        return;
    }
    if (expsum <= EXP_HALF - 63) {
        HI_12(px) = 0;                          /* too small */
        MID_12(px) = 0;
        LO_12(px) = 0;
        return;
    }
    if (expx == 0) {
        expsum++;
        if ((HI_12(px) & 0x7fffffff) == 0 && MID_12(px) == 0 && LO_12(px) == 0) {
            EXP_12(px) = 0;
            return;
        }
    }
    if (expy == 0) {
        expsum++;
        if ((HI_12(py) & 0x7fffffff) == 0 && MID_12(py) == 0 && LO_12(py) == 0) {
            HI_12(px) = 0;
            MID_12(px) = 0;
            LO_12(px) = 0;
            return;
        }
    }

    /* As by hand, with digits of 16 bits: five in each number, the lowest first. Row i adds the products of the digits whose places together make 4 + i. The products of the lower ones are left out: too
       small to count. Each product goes into 32 bits of tempman; what runs over there goes into the 16 bits above. (That the 16 bits have no pointer of their own is needed for the bytes.) */
    roffs = 0;
    for (i = 0; i < 5; i++) {
        poffs = i << 1;
        qoffs = 8;
        for (j = 5 - i; j > 0; j--) {
            unsigned short *p = &USHORT_12(px, poffs);
            unsigned short *q = &USHORT_12(py, qoffs);
            unsigned long *r = &ULONG_12(&tempman, roffs);
            unsigned long prod = (unsigned long)*p * (unsigned long)*q;

            if (__addl(*r, prod, r))
                USHORT_12(&tempman, roffs + 4)++;
            poffs += 2;
            qoffs -= 2;
        }
        roffs += 2;
    }
    expsum -= EXP_HALF;

    /* the first bit to its place */
    while ((short)expsum > 0 && (HI_12(&tempman) & MSB_LONG) == 0) {
        __shl_12(&tempman);
        expsum--;
    }
    if ((short)expsum <= 0) {                   /* a very small one: fewer bits */
        expsum--;
        while ((short)expsum < 0) {
            if (USHORT_12(&tempman, 0) & 0x1)
                sticky++;
            __shr_12(&tempman);
            expsum++;
        }
        if (sticky)
            USHORT_12(&tempman, 0) |= 0x1;
    }
    /* round to 80 bits, a half to the even side */
    if (USHORT_12(&tempman, 0) > 0x8000 || (ULONG_12(&tempman, 0) & 0x1ffff) == 0x18000) {
        if (ULONG_12(&tempman, 2) == 0xffffffff) {
            ULONG_12(&tempman, 2) = 0;
            if (ULONG_12(&tempman, 6) == 0xffffffff) {
                ULONG_12(&tempman, 6) = 0;
                if (USHORT_12(&tempman, 10) == 0xffff) {
                    USHORT_12(&tempman, 10) = 0x8000;
                    expsum++;
                } else {
                    USHORT_12(&tempman, 10)++;
                }
            } else {
                ULONG_12(&tempman, 6)++;
            }
        } else {
            ULONG_12(&tempman, 2)++;
        }
    }
    if (expsum >= EXP_MAX) {
        HI_12(px) = sign ? 0xffff8000 : 0x7fff8000;
        MID_12(px) = 0;
        LO_12(px) = 0;
        return;
    }
    USHORT_12(px, 0) = USHORT_12(&tempman, 2);
    ULONG_12(px, 2) = ULONG_12(&tempman, 4);
    ULONG_12(px, 6) = ULONG_12(&tempman, 8);
    EXP_12(px) = expsum | sign;
}

/* pld12 = pld12 times 10 to the power pow. mult12: 0 if the 16 bits behind the end do not count */
void __cdecl __multtenpow12(_LDBL12 *pld12, int pow, unsigned int mult12)
{
    _LDBL12 *pow10p = _pow10pos - 8;

    if (pow == 0)
        return;
    if (pow < 0) {
        pow = -pow;
        pow10p = _pow10neg - 8;
    }
    if (!mult12)
        USHORT_12(pld12, 0) = 0;
    while (pow) {
        int last3;                              /* three bits of the power at a time */
        _LDBL12 *py;
        _LDBL12 unround;

        last3 = pow & 0x7;
        pow >>= 3;
        pow10p += 7;
        if (last3 == 0)
            continue;
        py = pow10p + last3;
        if (USHORT_12(py, 0) >= 0x8000) {
            unround = *py;
            ULONG_12(&unround, 2)--;
            py = &unround;
        }
        __ld12mul(pld12, py);
    }
}
