/* Compares at most count letters of two texts, A to Z like a to z.
   After the published source of the runtime (Visual C++ 7.0, crt/src/strnicmp.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include <string.h>
#include <locale.h>
#include <ctype.h>

extern unsigned long __lc_handle[LC_MAX - LC_MIN + 1];  /* the language of each kind of question; 0: the plain C one */
int __cdecl __ascii_strnicmp(const char *, const char *, size_t);

int __cdecl _strnicmp(const char *first, const char *last, size_t count)
{
    int f, l;

    if (count) {
        if (__lc_handle[LC_CTYPE] == 0)
            return __ascii_strnicmp(first, last, count);
        do {
            f = tolower((unsigned char)(*(first++)));
            l = tolower((unsigned char)(*(last++)));
        } while (--count && f && (f == l));
        return f - l;
    }
    return 0;
}
