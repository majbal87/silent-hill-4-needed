/* Moves to a place in a file, for files over 2 GB. (_lseeki64 of the same file is not in the program.)
   After the published source of the runtime (Visual C++ 7.0, crt/src/lseeki64.c), adapted. Copyright (c) 1994-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#include "winfile.inl"

typedef union doubleint {
    __int64 bigint;
    struct {
        unsigned long lowerhalf;
        long upperhalf;
    } twoints;
} DINT;

__int64 __cdecl _lseeki64_lk(int fh, __int64 pos, int mthd)
{
    DINT newpos;
    unsigned long errcode;
    HANDLE osHandle;

    newpos.bigint = pos;
    if ((osHandle = (HANDLE)_get_osfhandle(fh)) == (HANDLE)-1) {
        errno = EBADF;
        return -1i64;
    }
    if ((newpos.twoints.lowerhalf = SetFilePointer(osHandle, newpos.twoints.lowerhalf, &(newpos.twoints.upperhalf), mthd)) == -1L
        && (errcode = GetLastError()) != NO_ERROR) {
        _dosmaperr(errcode);
        return -1i64;
    }
    _osfile(fh) &= ~FEOFLAG;
    return newpos.bigint;
}
