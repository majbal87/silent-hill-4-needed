/* A long double to its digits. The number is multiplied by a power of ten until it lies between 0.1 and 1, in 12 bytes, which hold 16 bits more than
   a long double, and then one digit after the other is taken out in front by multiplying by ten. Written from the program's instructions. */
#include "fltintrn.h"
#include <string.h>

#define SO_FFORMAT 1            /* ndigits counts from the point, not from the first digit */
#define MAX_MAN_DIGITS 21
#define QUIET_BIT 0x40000000    /* in the upper half: a NaN that raises no exception */
#define IND_HIGH 0xc0000000     /* the upper half of what the x87 gives for 0/0 and the like */

/* Puts the digits of ld into fos: at most ndigits, rounded, zeros at the end left out; exp is the place of the point (0.digits times 10 to the power
   exp). output_flags: SO_FFORMAT. Returns 1, or 0 for infinite and for what is no number; then the digits are a text such as 1#INF. */
int __cdecl $I10_OUTPUT(_LDOUBLE ld, int ndigits, unsigned int output_flags, FOS *fos)
{
    unsigned short expn;
    unsigned long manhi, manlo;
    unsigned short sign;
    _LDBL12 ld12_one_tenth = { { 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xfb, 0x3f } };
    _LDBL12 ld12;
    _LDBL12 tmp12;
    int retval = 1;

    expn = *(unsigned short *)(ld.ld + 8);
    manhi = *(unsigned long *)(ld.ld + 4);
    manlo = *(unsigned long *)(ld.ld);
    sign = expn & 0x8000;
    expn &= 0x7fff;
    if (sign)
        fos->sign = '-';
    else
        fos->sign = ' ';

    if (expn == 0 && manhi == 0 && manlo == 0) {
        fos->exp = 0;
        fos->sign = ' ';
        fos->ManLen = 1;
        fos->man[0] = '0';
        fos->man[1] = '\0';
        return 1;
    }
    if (expn == EXP_MAX) {
        fos->exp = 1;
        if ((manhi != MSB_LONG || manlo != 0) && (manhi & QUIET_BIT) == 0) {
            strcpy(fos->man, "1#SNAN");
            fos->ManLen = 6;
            retval = 0;
        } else if (sign && manhi == IND_HIGH && manlo == 0) {
            strcpy(fos->man, "1#IND");
            fos->ManLen = 5;
            retval = 0;
        } else if (manhi == MSB_LONG && manlo == 0) {
            strcpy(fos->man, "1#INF");
            fos->ManLen = 5;
            retval = 0;
        } else {
            strcpy(fos->man, "1#QNAN");
            fos->ManLen = 6;
            retval = 0;
        }
    } else {
        short decexp;                           /* about the power of ten, from the power of two */
        long tmp;
        char *p;
        char round;
        int digcount;
        int e;
        int i;

        tmp = 0x4d10 * (unsigned long)expn + 0x4d * ((expn >> 8) + (manhi >> 24) * 2) - 0x134312f4;     /* 0x4d10 / 65536 is the logarithm of 2 to the base ten */
        decexp = (short)(tmp >> 16);
        USHORT_12(&ld12, 0) = 0;
        ULONG_12(&ld12, 2) = manlo;
        EXP_12(&ld12) = expn;
        ULONG_12(&ld12, 6) = manhi;
        __multtenpow12(&ld12, -decexp, 1);
        if (EXP_12(&ld12) >= 0x3fff) {          /* 1 or more: one power too little */
            decexp++;
            __ld12mul(&ld12, &ld12_one_tenth);
        }
        fos->exp = decexp;
        if (output_flags & SO_FFORMAT) {
            ndigits += (int)decexp;
            if (ndigits <= 0) {
                fos->exp = 0;
                fos->sign = ' ';
                fos->ManLen = 1;
                fos->man[0] = '0';
                fos->man[1] = '\0';
                return 1;
            }
        }
        if (ndigits > MAX_MAN_DIGITS)
            ndigits = MAX_MAN_DIGITS;

        /* now a whole number with the point in front of the highest byte */
        e = EXP_12(&ld12) - EXP_HALF;
        EXP_12(&ld12) = 0;
        for (i = 0; i < 8; i++)
            __shl_12(&ld12);
        if (e < 0) {
            int shift_count = (-e) & 0xff;

            for (; shift_count > 0; shift_count--)
                __shr_12(&ld12);
        }
        p = fos->man;
        for (digcount = ndigits + 1; digcount > 0; digcount--) {
            tmp12 = ld12;                       /* times 10; the digit comes out at the top */
            __shl_12(&ld12);
            __shl_12(&ld12);
            __add_12(&ld12, &tmp12);
            __shl_12(&ld12);
            *p++ = (char)(ld12.ld12[11] + '0');
            ld12.ld12[11] = 0;
        }
        /* one digit more than wanted was made: round by it, or take zeros at the end away */
        round = *(--p);
        p--;
        if (round >= '5') {
            while (p >= fos->man && *p == '9')
                *p-- = '0';
            if (p < fos->man) {
                p++;
                fos->exp++;
            }
            (*p)++;
        } else {
            while (p >= fos->man && *p == '0')
                p--;
            if (p < fos->man) {
                fos->exp = 0;
                fos->sign = ' ';
                fos->ManLen = 1;
                fos->man[0] = '0';
                fos->man[1] = '\0';
                return 1;
            }
        }
        fos->ManLen = (char)(p - fos->man + 1);
        fos->man[fos->ManLen] = '\0';
    }
    return retval;
}
