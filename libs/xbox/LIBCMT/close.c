/* Closes a file number.
   After the published source of the runtime (Visual C++ 7.0, crt/src/close.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#include "winfile.inl"

int __cdecl _close(int fh)
{
    int r;

    if ((unsigned)fh >= (unsigned)_nhandle || !(_osfile(fh) & FOPEN)) {
        errno = EBADF;
        _doserrno = 0;
        return -1;
    }
    _lock_fhandle(fh);
    __try {
        if (_osfile(fh) & FOPEN)        /* still open, now that the lock is ours? */
            r = _close_lk(fh);
        else {
            errno = EBADF;
            r = -1;
        }
    } __finally {
        _unlock_fhandle(fh);
    }
    return r;
}

int __cdecl _close_lk(int fh)
{
    DWORD dosretval;

    /* 1 and 2 may share one handle: then it stays open until the second one is closed */
    if (_get_osfhandle(fh) == (int)INVALID_HANDLE_VALUE
        || ((fh == 1 || fh == 2) && _get_osfhandle(1) == _get_osfhandle(2))
        || CloseHandle((HANDLE)_get_osfhandle(fh)))
        dosretval = 0L;
    else
        dosretval = GetLastError();
    _free_osfhnd(fh);
    _osfile(fh) = 0;
    if (dosretval) {
        _dosmaperr(dosretval);
        return -1;
    }
    return 0;
}
