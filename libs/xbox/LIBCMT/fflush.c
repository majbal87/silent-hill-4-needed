/* Writes out what stands in the buffers of the streams.
   After the published source of the runtime (Visual C++ 7.0, crt/src/fflush.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#define FLUSHALL 1
#define FFLUSHNULL 0

static int __cdecl flsall(int flushflag);

int __cdecl _fflush_lk(FILE *str)
{
    if (_flush(str) != 0)
        return EOF;
    if (str->_flag & _IOCOMMIT)
        return (_commit(_fileno(str)) ? EOF : 0);
    return 0;
}

int __cdecl _flush(FILE *str)
{
    FILE *stream;
    int rc = 0;
    int nchar;

    stream = str;
    if ((stream->_flag & (_IOREAD | _IOWRT)) == _IOWRT && bigbuf(stream) && (nchar = (int)(stream->_ptr - stream->_base)) > 0) {
        if (_write(_fileno(stream), stream->_base, nchar) == nchar) {
            if (_IORW & stream->_flag)
                stream->_flag &= ~_IOWRT;
        } else {
            stream->_flag |= _IOERR;
            rc = EOF;
        }
    }
    stream->_ptr = stream->_base;
    stream->_cnt = 0;
    return rc;
}

int __cdecl _flushall(void)
{
    return flsall(FLUSHALL);
}

/* All streams. FLUSHALL: -> how many. FFLUSHNULL: only those that are written, -> EOF if one failed */
static int __cdecl flsall(int flushflag)
{
    int i;
    int count = 0;
    int errcode = 0;

    _lock(_IOB_SCAN_LOCK);
    __try {
        for (i = 0; i < _nstream; i++) {
            if (__piob[i] != NULL && inuse((FILE *)__piob[i])) {
                _lock_file2(i, __piob[i]);
                __try {
                    if (inuse((FILE *)__piob[i])) {     /* still open, now that the lock is ours? */
                        if (flushflag == FLUSHALL) {
                            if (_fflush_lk(__piob[i]) != EOF)
                                count++;
                        } else if (flushflag == FFLUSHNULL && (((FILE *)__piob[i])->_flag & _IOWRT)) {
                            if (_fflush_lk(__piob[i]) == EOF)
                                errcode = EOF;
                        }
                    }
                } __finally {
                    _unlock_file2(i, __piob[i]);
                }
            }
        }
    } __finally {
        _unlock(_IOB_SCAN_LOCK);
    }
    if (flushflag == FLUSHALL)
        return count;
    else
        return errcode;
}
