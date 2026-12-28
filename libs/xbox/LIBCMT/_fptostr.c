/* Digits of a number to a text, rounded to so many digits.
   After the published source of the runtime (Visual C++ 7.0, crt/src/_fptostr.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include <string.h>

#include "fltintrn.h"

void __cdecl _fptostr(char *buf, int digits, STRFLT pflt)
{
    char *pbuf = buf;
    char *mantissa = pflt->mantissa;

    *pbuf++ = '0';              /* room for a digit in front, if rounding makes one */
    while (digits > 0) {
        *pbuf++ = (*mantissa) ? *mantissa++ : (char)'0';
        digits--;
    }
    *pbuf = '\0';
    if (digits >= 0 && *mantissa >= '5') {
        pbuf--;
        while (*pbuf == '9')
            *pbuf-- = '0';
        *pbuf += 1;
    }
    if (*buf == '1')
        pflt->decpt++;          /* the digit in front is there */
    else
        memmove(buf, buf + 1, strlen(buf + 1) + 1);
}
