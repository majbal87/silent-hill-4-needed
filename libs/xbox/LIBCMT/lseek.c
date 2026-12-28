/* Moves to a place in a file.
   After the published source of the runtime (Visual C++ 7.0, crt/src/lseek.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#include "winfile.inl"

long __cdecl _lseek(int fh, long pos, int mthd)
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
            r = _lseek_lk(fh, pos, mthd);
        else {
            errno = EBADF;
            _doserrno = 0;
            r = -1;
        }
    } __finally {
        _unlock_fhandle(fh);
    }
    return r;
}

long __cdecl _lseek_lk(int fh, long pos, int mthd)
{
    unsigned long newpos;
    unsigned long dosretval;
    HANDLE osHandle;

    if ((osHandle = (HANDLE)_get_osfhandle(fh)) == (HANDLE)-1) {
        errno = EBADF;
        return -1;
    }
    if ((newpos = SetFilePointer(osHandle, pos, NULL, mthd)) == -1)
        dosretval = GetLastError();
    else
        dosretval = 0;
    if (dosretval) {
        _dosmaperr(dosretval);
        return -1;
    }
    _osfile(fh) &= ~FEOFLAG;
    return newpos;
}
