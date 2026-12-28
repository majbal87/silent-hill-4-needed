/* A double as text, the ways %e, %f and %g want it, and a text as float or double for scanf. printf comes in at _cfltcvt, through a table (fpinit.c).
   All three go the same way: _fltout2 (cfout.c) gives the digits, _fptostr rounds them to as many as are wanted and writes them, and _cftoe2 or
   _cftof2 puts the sign, the point, the zeros and the exponent between them. Written from the program's instructions; the published source has only
   the names. */
#include "fltintrn.h"
#include <string.h>
#include <ctype.h>
#undef _cfltcvt
#undef _cropzeros
#undef _forcdecpt

int __cdecl tolower(int);

/* Puts a point behind the digits, in the text itself: 123e5 becomes 123.e5. For the # of printf. */
void __cdecl _forcdecpt(char *buffer)
{
    char holdchar;
    char nextchar;

    if (tolower(*buffer) != 'e') {
        do {
            buffer++;
        } while (isdigit(*buffer));
    }
    holdchar = *buffer;
    *buffer++ = *__decimal_point;
    do {
        nextchar = *buffer;
        *buffer = holdchar;
        holdchar = nextchar;
    } while (*buffer++);
}

/* Takes the zeros behind the point away, and the point if nothing is left there. */
void __cdecl _cropzeros(char *buf)
{
    char *stop;

    while (*buf && *buf != *__decimal_point)
        buf++;
    if (*buf++) {
        while (*buf && *buf != 'e' && *buf != 'E')
            buf++;
        stop = buf--;
        while (*buf == '0')
            buf--;
        if (*buf == *__decimal_point)
            buf--;
        while (*++buf = *stop++)
            ;
    }
}

/* Returns 1 for 0 and above. */
int __cdecl _positive(double *arg)
{
    return (*arg >= 0.0) ? 1 : 0;
}

/* Writes the number in the text `number` to argument. flag: 0 as a float, else as a double. */
void __cdecl _fassign(int flag, char *argument, char *number)
{
    FLOAT floattemp;
    DOUBLE doubletemp;

    if (flag) {
        _atodbl(&doubletemp, number);
        *(DOUBLE *)argument = doubletemp;
    } else {
        _atoflt(&floattemp, number);
        *(FLOAT *)argument = floattemp;
    }
}

/* Moves a text to the right by dist letters. */
static void __cdecl _shift(char *s, int dist)
{
    if (dist)
        memmove(s + dist, s, strlen(s) + 1);
}

/* Makes 1.234e+005 out of digits that already stand in buf. ndec: how many behind the point; caps: write E. g_fmt: ndec counts the digits in all,
   and they stand at the beginning of buf, without room for the point; otherwise the room was left free. The exponent always has three digits. */
static char *__cdecl _cftoe2(char *buf, int ndec, int caps, STRFLT pflt, char g_fmt)
{
    char *p;
    int exp;

    if (g_fmt) {
        p = buf + (pflt->sign == '-');
        _shift(p, (ndec > 0));
    }
    p = buf;
    if (pflt->sign == '-')
        *p++ = '-';
    if (ndec > 0) {
        *p = *(p + 1);
        *(++p) = *__decimal_point;
    }
    p = strcpy(p + ndec + (!g_fmt), "e+000");
    if (caps)
        *p = 'E';
    p++;                                        /* now at the sign */
    if (*pflt->mantissa != '0') {
        if ((exp = pflt->decpt - 1) < 0) {
            exp = -exp;
            *p = '-';
        }
        p++;
        if (exp >= 100) {
            *p += (char)(exp / 100);
            exp %= 100;
        }
        p++;
        if (exp >= 10) {
            *p += (char)(exp / 10);
            exp %= 10;
        }
        *++p += (char)exp;
    }
    return buf;
}

/* %e */
char *__cdecl _cftoe(DOUBLE *pvalue, char *buf, int ndec, int caps)
{
    char digits[MAXDIGITS];
    struct _strflt autofos;

    _fltout2(*pvalue, &autofos, digits);
    _fptostr(buf + (autofos.sign == '-') + (ndec > 0), ndec + 1, &autofos);
    _cftoe2(buf, ndec, caps, &autofos, 0);
    return buf;
}

/* Makes 123.4 out of digits that already stand in buf. g_fmt: ndec counts the digits in all, not those behind the point. */
static char *__cdecl _cftof2(char *buf, int ndec, STRFLT pflt, char g_fmt)
{
    char *p;
    int g = pflt->decpt - 1;

    if (g_fmt && g == ndec) {                   /* one digit is missing */
        p = buf + g + (pflt->sign == '-');
        *p++ = '0';
        *p = '\0';
    }
    p = buf;
    if (pflt->sign == '-')
        *p++ = '-';
    if (pflt->decpt <= 0) {
        _shift(p, 1);
        *p++ = '0';
    } else {
        p += pflt->decpt;
    }
    if (ndec > 0) {
        _shift(p, 1);
        *p++ = *__decimal_point;
        if (pflt->decpt < 0) {                  /* zeros between the point and the first digit */
            if (g_fmt)
                ndec = -pflt->decpt;
            else
                ndec = ndec < -pflt->decpt ? ndec : -pflt->decpt;
            _shift(p, ndec);
            memset(p, '0', ndec);
        }
    }
    return buf;
}

/* %f */
char *__cdecl _cftof(DOUBLE *pvalue, char *buf, int ndec)
{
    char digits[MAXDIGITS];
    struct _strflt autofos;

    _fltout2(*pvalue, &autofos, digits);
    _fptostr(buf + (autofos.sign == '-'), ndec + autofos.decpt, &autofos);
    _cftof2(buf, ndec, &autofos, 0);
    return buf;
}

/* %g: the way of %e if the exponent is below -4 or not below ndec, else the way of %f. ndec: how many digits in all */
char *__cdecl _cftog(DOUBLE *pvalue, char *buf, int ndec, int caps)
{
    char digits[MAXDIGITS];
    struct _strflt autofos;
    int magnitude;
    char g_round_expansion;
    char *p;

    _fltout2(*pvalue, &autofos, digits);
    magnitude = autofos.decpt - 1;
    p = buf + (autofos.sign == '-');
    _fptostr(p, ndec, &autofos);
    g_round_expansion = (char)(magnitude < (autofos.decpt - 1));        /* 9.99 became 10.0 */
    magnitude = autofos.decpt - 1;
    if (magnitude < -4 || magnitude >= ndec)
        return _cftoe2(buf, ndec, caps, &autofos, 1);
    if (g_round_expansion) {
        while (*p++)
            ;
        *(p - 2) = '\0';                        /* then the last digit is too much */
    }
    return _cftof2(buf, ndec, &autofos, 1);
}

/* The entrance for printf: *arg as text into buffer. format: e, E, f, or anything else for g. */
void __cdecl _cfltcvt(DOUBLE *arg, char *buffer, int format, int precision, int caps)
{
    if (format == 'e' || format == 'E')
        _cftoe(arg, buffer, precision, caps);
    else if (format == 'f')
        _cftof(arg, buffer, precision);
    else
        _cftog(arg, buffer, precision, caps);
}
