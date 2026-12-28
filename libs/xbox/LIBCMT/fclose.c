/* Closes a stream.
   After the published source of the runtime (Visual C++ 7.0, crt/src/fclose.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl fclose(FILE *stream)
{
    int result = EOF;

    if (stream->_flag & _IOSTRG) {
        stream->_flag = 0;      /* only a piece of memory, no file */
    } else {
        _lock_file(stream);
        __try {
            result = _fclose_lk(stream);
        } __finally {
            _unlock_file(stream);
        }
    }
    return result;
}

int __cdecl _fclose_lk(FILE *str)
{
    FILE *stream;
    int result = EOF;

    stream = str;
    if (inuse(stream)) {
        result = _flush(stream);
        _freebuf(stream);
        if (_close(_fileno(stream)) < 0) {
            result = EOF;
        } else if (stream->_tmpfname != NULL) {
            free(stream->_tmpfname);
            stream->_tmpfname = NULL;
        }
    }
    stream->_flag = 0;
    return result;
}
