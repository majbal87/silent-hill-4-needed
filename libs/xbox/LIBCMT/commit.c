/* Makes the system write a file to the disk.
   After the published source of the runtime (Visual C++ 7.0, crt/src/commit.c), adapted. Copyright (c) 1990-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#include "winfile.inl"

int __cdecl _commit(int filedes)
{
    int retval;

    if ((unsigned)filedes >= (unsigned)_nhandle || !(_osfile(filedes) & FOPEN)) {
        errno = EBADF;
        return -1;
    }
    _lock_fhandle(filedes);
    __try {
        if (_osfile(filedes) & FOPEN) {
            if (!FlushFileBuffers((HANDLE)_get_osfhandle(filedes)))
                retval = GetLastError();
            else
                retval = 0;
            if (retval == 0)
                goto good;
            _doserrno = retval;
        }
        errno = EBADF;
        retval = -1;
    good:;
    } __finally {
        _unlock_fhandle(filedes);
    }
    return retval;
}
