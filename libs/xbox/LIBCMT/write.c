/* Writes to a file. In a text file each line end becomes CR LF.
   After the published source of the runtime (Visual C++ 7.0, crt/src/write.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#include "winfile.inl"
#include "winerror.inl"
#define BUF_SIZE 1025
#define LF '\n'
#define CR '\r'
#define CTRLZ 26

int __cdecl _write(int fh, const void *buf, unsigned cnt)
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
            r = _write_lk(fh, buf, cnt);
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

int __cdecl _write_lk(int fh, const void *buf, unsigned cnt)
{
    int lfcount;                /* how many CR were put in */
    int charcount;              /* how much was written */
    int written;
    unsigned long dosretval;
    char ch;
    char *p, *q;
    char lfbuf[BUF_SIZE];

    lfcount = charcount = 0;
    if (cnt == 0)
        return 0;
    if (_osfile(fh) & FAPPEND)
        (void)_lseeki64_lk(fh, 0, FILE_END);
    if (_osfile(fh) & FTEXT) {
        p = (char *)buf;
        dosretval = 0;
        while ((unsigned)(p - (char *)buf) < cnt) {
            q = lfbuf;
            while (q - lfbuf < BUF_SIZE - 1 && (unsigned)(p - (char *)buf) < cnt) {
                ch = *p++;
                if (ch == LF) {
                    ++lfcount;
                    *q++ = CR;
                }
                *q++ = ch;
            }
            if (WriteFile((HANDLE)_osfhnd(fh), lfbuf, (int)(q - lfbuf), (DWORD *)&written, NULL)) {
                charcount += written;
                if (written < q - lfbuf)
                    break;
            } else {
                dosretval = GetLastError();
                break;
            }
        }
    } else {
        if (WriteFile((HANDLE)_osfhnd(fh), buf, cnt, (DWORD *)&written, NULL)) {
            dosretval = 0;
            charcount = written;
        } else {
            dosretval = GetLastError();
        }
    }
    if (charcount == 0) {
        if (dosretval != 0) {
            if (dosretval == ERROR_ACCESS_DENIED) {
                errno = EBADF;
                _doserrno = dosretval;
            } else {
                _dosmaperr(dosretval);
            }
            return -1;
        } else if ((_osfile(fh) & FDEV) && *(char *)buf == CTRLZ) {
            return 0;
        } else {
            errno = ENOSPC;
            _doserrno = 0;
            return -1;
        }
    } else {
        return charcount - lfcount;
    }
}
