/* The table of the open streams, and their locks.
   After the published source of the runtime (Visual C++ 7.0, crt/src/_file.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

FILE _iob[_IOB_ENTRIES] = {
    { NULL, 0, NULL, _IOREAD, 0, 0, 0 },        /* stdin */
    { NULL, 0, NULL, _IOWRT, 1, 0, 0 },         /* stdout */
    { NULL, 0, NULL, _IOWRT, 2, 0, 0 },         /* stderr */
};

void **__piob;                  /* one address for each stream; from number 20 on they are made when needed */
int _nstream;
int _cflush = 0;                /* not 0: at the end the streams must be written out */

int __cdecl __initstdio(void);
void __cdecl __endstdio(void);

#pragma data_seg(".CRT$XIC")    /* the one runs before main, the other at the end; crt0init.c says how */
static _PIFV pinit = __initstdio;
#pragma data_seg(".CRT$XPX")
static _PVFV pterm = __endstdio;
#pragma data_seg()

/* Runs before main. */
int __cdecl __initstdio(void)
{
    int i;

    if (_nstream == 0)
        _nstream = _NSTREAM_;
    else if (_nstream < _IOB_ENTRIES)
        _nstream = _IOB_ENTRIES;
    if ((__piob = (void **)calloc(_nstream, sizeof(void *))) == NULL) {
        _nstream = _IOB_ENTRIES;
        if ((__piob = (void **)calloc(_nstream, sizeof(void *))) == NULL)
            return _RT_STDIOINIT;
    }
    for (i = 0; i < _IOB_ENTRIES; i++)
        __piob[i] = (void *)&_iob[i];
    for (i = 0; i < 3; i++) {
        if (_osfhnd(i) == (int)INVALID_HANDLE_VALUE || _osfhnd(i) == 0)
            _iob[i]._file = -1;
    }
    return 0;
}

/* Runs at the end. */
void __cdecl __endstdio(void)
{
    _flushall();
    if (_exitflag)
        _fcloseall();
}

/* The first 20 streams have their locks in the common table, the others carry one. */
void __cdecl _lock_file(void *pf)
{
    if (pf >= (void *)_iob && pf <= (void *)(&_iob[_IOB_ENTRIES - 1]))
        _lock(_STREAM_LOCKS + (int)((FILE *)pf - _iob));
    else
        RtlEnterCriticalSection(&(((_FILEX *)pf)->lock));
}

void __cdecl _lock_file2(int i, void *s)
{
    if (i < _IOB_ENTRIES)
        _lock(_STREAM_LOCKS + i);
    else
        RtlEnterCriticalSection(&(((_FILEX *)s)->lock));
}

void __cdecl _unlock_file(void *pf)
{
    if (pf >= (void *)_iob && pf <= (void *)(&_iob[_IOB_ENTRIES - 1]))
        _unlock(_STREAM_LOCKS + (int)((FILE *)pf - _iob));
    else
        RtlLeaveCriticalSection(&(((_FILEX *)pf)->lock));
}

void __cdecl _unlock_file2(int i, void *s)
{
    if (i < _IOB_ENTRIES)
        _unlock(_STREAM_LOCKS + i);
    else
        RtlLeaveCriticalSection(&(((_FILEX *)s)->lock));
}
