/* From a file number to the system's handle, and the lock that each file number has.
   After the published source of the runtime (Visual C++ 7.0, crt/src/osfinfo.c), adapted. Copyright (c) 1990-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl _free_osfhnd(int fh)
{
    if ((unsigned)fh < (unsigned)_nhandle && (_osfile(fh) & FOPEN) && _osfhnd(fh) != (int)INVALID_HANDLE_VALUE) {
        _osfhnd(fh) = (int)INVALID_HANDLE_VALUE;
        return 0;
    } else {
        errno = EBADF;
        _doserrno = 0L;
        return -1;
    }
}

int __cdecl _get_osfhandle(int fh)
{
    if ((unsigned)fh < (unsigned)_nhandle && (_osfile(fh) & FOPEN))
        return _osfhnd(fh);
    else {
        errno = EBADF;
        _doserrno = 0L;
        return -1;
    }
}

int __cdecl _lock_fhandle(int fh)
{
    ioinfo *pio = _pioinfo(fh);

    if (pio->lockinitflag == 0) {
        _lock(_LOCKTAB_LOCK);
        __try {
            if (pio->lockinitflag == 0) {
                if (!__crtInitCritSecAndSpinCount(&(pio->lock), _CRT_SPINCOUNT))
                    return FALSE;
                pio->lockinitflag++;
            }
        } __finally {
            _unlock(_LOCKTAB_LOCK);
        }
    }
    RtlEnterCriticalSection(&(_pioinfo(fh)->lock));
    return TRUE;
}

void __cdecl _unlock_fhandle(int fh)
{
    RtlLeaveCriticalSection(&(_pioinfo(fh)->lock));
}
