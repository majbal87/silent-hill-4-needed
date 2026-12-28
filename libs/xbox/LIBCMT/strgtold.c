/* A text to a 12-byte number, letter by letter with a machine of states, for _atodbl and _atoflt (intrncvt.c). It gathers the digits without their
   point and the exponent; at the end __mtold12 makes a whole number of the digits and __multtenpow12 multiplies it by the power of ten. Written from
   the program's instructions; the names of the states are ours. */
#include "fltintrn.h"
#include <ctype.h>

#define MAX_DIGITS 24           /* more digits are left out, but for one that is to say how to round */
#define MAX_POWER 5200          /* no long double is that large */

/* what __strgtold12 returns */
#define SLD_UNDERFLOW 1
#define SLD_OVERFLOW 2
#define SLD_NODIGITS 4

typedef enum {
    S_START,                    /* 0: nothing yet */
    S_ZEROS,                    /* 1: zeros in front */
    S_SIGN,                     /* 2: behind the sign */
    S_DIGITS,                   /* 3: digits in front of the point */
    S_FRACTION,                 /* 4: behind the point */
    S_POINT,                    /* 5: behind a point that had no digits in front */
    S_E,                        /* 6: behind the e */
    S_EXPSIGN,                  /* 7: behind the sign of the exponent */
    S_EXPZEROS,                 /* 8: zeros in front of the exponent */
    S_EXPDIGITS,                /* 9: the exponent */
    S_END,                      /* 10 */
    S_IMPLICIT                  /* 11: a sign where an e could stand */
} state_t;

#define DECIMAL_POINT (*__decimal_point)
#define IS_1TO9(c) ((c) >= '1' && (c) <= '9')
#define IS_WHITE(c) ((c) == ' ' || (c) == '\t' || (c) == '\n' || (c) == '\r')

/* Reads a number from str into *pld12. Returns SLD_... flags, 0 if all is well.
   p_end_ptr: gets the place where the number ends or the reading stopped. scale: this power of ten is added if the text has no exponent. decpt: so
   many digits stand behind the point if it is not written. implicit_E: 1.5+3 is 1.5e+3. mult12: as in __multtenpow12. */
unsigned int __cdecl __strgtold12(_LDBL12 *pld12, char **p_end_ptr, char *str, int mult12, int scale, int decpt, int implicit_E)
{
    char buf[MAX_DIGITS + 1];
    char *manp = buf;
    state_t state = S_START;
    unsigned short man_sign = 0;
    int exp_sign = 1;
    unsigned int manlen = 0;
    int found_digit = 0;
    int found_point = 0;
    int found_exponent = 0;
    int pow = 0;
    int exp_adj = 0;            /* what the exponent must change by because of digits behind the point, and of digits that were left out */
    int overflow = 0, underflow = 0;
    unsigned int result_flags = 0;
    unsigned short u_ld, u_exp;
    unsigned long ul_man1, ul_man2;
    char *savedp;
    char *p;
    char c;
    _LDBL12 ld12;

    for (savedp = p = str; IS_WHITE(*p); p++)
        ;
    while (state != S_END) {
        c = *p++;
        switch (state) {
        case S_START:
            if (IS_1TO9(c)) {
                state = S_DIGITS;
                p--;
            } else if (c == DECIMAL_POINT) {
                state = S_POINT;
            } else {
                switch (c) {
                case '+':
                    state = S_SIGN;
                    man_sign = 0x0000;
                    break;
                case '-':
                    state = S_SIGN;
                    man_sign = 0x8000;
                    break;
                case '0':
                    state = S_ZEROS;
                    break;
                default:
                    state = S_END;
                    p--;
                    break;
                }
            }
            break;
        case S_ZEROS:
            found_digit = 1;
            if (IS_1TO9(c)) {
                state = S_DIGITS;
                p--;
            } else if (c == DECIMAL_POINT) {
                state = S_FRACTION;
            } else {
                switch (c) {
                case '+':
                case '-':
                    p--;
                    state = S_IMPLICIT;
                    break;
                case '0':
                    state = S_ZEROS;
                    break;
                case 'E':
                case 'e':
                case 'D':
                case 'd':
                    state = S_E;
                    break;
                default:
                    state = S_END;
                    p--;
                    break;
                }
            }
            break;
        case S_SIGN:
            if (IS_1TO9(c)) {
                state = S_DIGITS;
                p--;
            } else if (c == DECIMAL_POINT) {
                state = S_POINT;
            } else {
                switch (c) {
                case '0':
                    state = S_ZEROS;
                    break;
                default:
                    state = S_END;
                    p = savedp;
                    break;
                }
            }
            break;
        case S_DIGITS:
            found_digit = 1;
            for (; isdigit((unsigned char)c); c = *p++) {
                if (manlen < MAX_DIGITS + 1) {
                    manlen++;
                    *manp++ = c - (char)'0';
                } else {
                    exp_adj++;
                }
            }
            if (c == DECIMAL_POINT) {
                state = S_FRACTION;
            } else {
                switch (c) {
                case '+':
                case '-':
                    p--;
                    state = S_IMPLICIT;
                    break;
                case 'E':
                case 'e':
                case 'D':
                case 'd':
                    state = S_E;
                    break;
                default:
                    state = S_END;
                    p--;
                    break;
                }
            }
            break;
        case S_FRACTION:
            found_digit = 1;
            found_point = 1;
            if (manlen == 0)
                for (; c == '0'; c = *p++)
                    exp_adj--;
            for (; isdigit((unsigned char)c); c = *p++) {
                if (manlen < MAX_DIGITS + 1) {
                    manlen++;
                    *manp++ = c - (char)'0';
                    exp_adj--;
                }
            }
            switch (c) {
            case '+':
            case '-':
                p--;
                state = S_IMPLICIT;
                break;
            case 'E':
            case 'e':
            case 'D':
            case 'd':
                state = S_E;
                break;
            default:
                state = S_END;
                p--;
                break;
            }
            break;
        case S_POINT:
            found_point = 1;
            if (isdigit((unsigned char)c)) {
                state = S_FRACTION;
                p--;
            } else {
                state = S_END;
                p = savedp;
            }
            break;
        case S_E:
            savedp = p - 2;                     /* if nothing good follows, the number ends in front of the e */
            if (IS_1TO9(c)) {
                state = S_EXPDIGITS;
                p--;
            } else {
                switch (c) {
                case '0':
                    state = S_EXPZEROS;
                    break;
                case '-':
                    state = S_EXPSIGN;
                    exp_sign = -1;
                    break;
                case '+':
                    state = S_EXPSIGN;
                    break;
                default:
                    state = S_END;
                    p = savedp;
                    break;
                }
            }
            break;
        case S_EXPZEROS:
            found_exponent = 1;
            for (; c == '0'; c = *p++)
                ;
            if (IS_1TO9(c)) {
                state = S_EXPDIGITS;
                p--;
            } else {
                state = S_END;
                p--;
            }
            break;
        case S_EXPSIGN:
            if (IS_1TO9(c)) {
                state = S_EXPDIGITS;
                p--;
            } else {
                switch (c) {
                case '0':
                    state = S_EXPZEROS;
                    break;
                default:
                    state = S_END;
                    p = savedp;
                    break;
                }
            }
            break;
        case S_EXPDIGITS:
            found_exponent = 1;
            {
                long longpow = 0;

                for (; isdigit((unsigned char)c); c = *p++) {
                    longpow = longpow * 10 + (c - '0');
                    if (longpow > MAX_POWER) {
                        longpow = MAX_POWER + 1;
                        break;
                    }
                }
                pow = (int)longpow;
            }
            for (; isdigit((unsigned char)c); c = *p++)
                ;
            state = S_END;
            p--;
            break;
        case S_IMPLICIT:
            if (implicit_E) {
                savedp = p - 1;
                switch (c) {
                case '-':
                    state = S_EXPSIGN;
                    exp_sign = -1;
                    break;
                case '+':
                    state = S_EXPSIGN;
                    break;
                default:
                    state = S_END;
                    p = savedp;
                    break;
                }
            } else {
                state = S_END;
                p--;
            }
            break;
        }
    }
    *p_end_ptr = p;

    if (found_digit) {
        if (manlen > MAX_DIGITS) {      /* one digit more was kept, to round. BUG (original): it looks at the last digit that stays, not at the one
                                           behind it; and a 9 becomes 10, which stands for a carry. It is the 24th digit; a double has 17 */
            if (buf[MAX_DIGITS - 1] >= 5)
                buf[MAX_DIGITS - 1]++;
            manlen = MAX_DIGITS;
            manp--;
            exp_adj++;
        }
        if (manlen > 0) {
            for (manp--; *manp == 0; manp--) {  /* zeros at the end */
                manlen--;
                exp_adj++;
            }
            __mtold12(buf, manlen, &ld12);
            if (exp_sign < 0)
                pow = -pow;
            pow += exp_adj;
            if (!found_exponent)
                pow += scale;
            if (!found_point)
                pow -= decpt;
            if (pow > MAX_POWER) {
                overflow = 1;
            } else if (pow < -MAX_POWER) {
                underflow = 1;
            } else {
                __multtenpow12(&ld12, pow, mult12);
                u_ld = USHORT_12(&ld12, 0);
                ul_man1 = ULONG_12(&ld12, 2);
                ul_man2 = ULONG_12(&ld12, 6);
                u_exp = EXP_12(&ld12);
            }
        } else {
            u_ld = 0;
            u_exp = 0;
            ul_man2 = 0;
            ul_man1 = 0;
        }
    } else {
        u_ld = 0;
        u_exp = 0;
        ul_man2 = 0;
        ul_man1 = 0;
        result_flags |= SLD_NODIGITS;
    }
    if (overflow) {
        u_exp = 0x7fff;
        ul_man2 = 0x80000000;
        ul_man1 = 0;
        u_ld = 0;
        result_flags |= SLD_OVERFLOW;
    } else if (underflow) {
        u_ld = 0;
        u_exp = 0;
        ul_man2 = 0;
        ul_man1 = 0;
        result_flags |= SLD_UNDERFLOW;
    }
    USHORT_12(pld12, 0) = u_ld;
    ULONG_12(pld12, 2) = ul_man1;
    ULONG_12(pld12, 6) = ul_man2;
    EXP_12(pld12) = u_exp | man_sign;
    return result_flags;
}

#ifdef LIBCMT_PC                /* the PC's library has it, neither program does (intrncvt.c says more) */
int __cdecl _ld12told(_LDBL12 *pld12, _LDOUBLE *ld);

/* A text to a long double */
unsigned int __cdecl __STRINGTOLD(_LDOUBLE *pld, char **p_end_ptr, char *str, int mult12)
{
    unsigned int retflags;
    _LDBL12 ld12;

    retflags = __strgtold12(&ld12, p_end_ptr, str, mult12, 0, 0, 0);
    if (_ld12told(&ld12, pld) == 1)             /* it became too large only when it was rounded */
        retflags |= SLD_OVERFLOW;
    return retflags;
}
#endif
