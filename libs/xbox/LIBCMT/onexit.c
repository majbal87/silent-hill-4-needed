/* The list of functions that run at the end of the program. From the published source, which gives these bytes as it is; the comments are mine.
   The published source is crt/src/onexit.c of Visual C++ 7.0: Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl __onexitinit(void);

#pragma data_seg(".CRT$XIC")    /* runs before main; crt0init.c says how */
static _PIFV pinit = __onexitinit;
#pragma data_seg()

#define MININCR 4               /* by how many entries the list grows, at least and at most */
#define MAXINCR 512

static _onexit_t __cdecl _onexit_lk(_onexit_t func);

_onexit_t __cdecl _onexit(_onexit_t func)
{
    _onexit_t retval;

    _lockexit();
    __try {
        retval = _onexit_lk(func);
    } __finally {
        _unlockexit();
    }
    return retval;
}

/* Puts a function at the end of the list. If the list is full it is made twice as long, or if there is no memory for that, four entries longer. */
static _onexit_t __cdecl _onexit_lk(_onexit_t func)
{
    _PVFV *p;
    size_t oldsize;

    if ((oldsize = _msize(__onexitbegin)) < ((size_t)((char *)__onexitend - (char *)__onexitbegin) + sizeof(_PVFV))) {
        if ((p = (_PVFV *)realloc(__onexitbegin, oldsize + __min(oldsize, (MAXINCR * sizeof(_PVFV))))) == NULL) {
            if ((p = (_PVFV *)realloc(__onexitbegin, oldsize + MININCR * sizeof(_PVFV))) == NULL)
                return NULL;
        }
        __onexitend = p + (__onexitend - __onexitbegin);
        __onexitbegin = p;
    }
    *(__onexitend++) = (_PVFV)func;
    return func;
}

int __cdecl atexit(_PVFV func)
{
    return (_onexit((_onexit_t)func) == NULL) ? -1 : 0;
}

/* Makes the list, with room for 32 functions. */
int __cdecl __onexitinit(void)
{
    if ((__onexitbegin = (_PVFV *)malloc(32 * sizeof(_PVFV))) == NULL)
        return _RT_ONEXIT;
    *(__onexitbegin) = (_PVFV)NULL;
    __onexitend = __onexitbegin;
    return 0;
}
