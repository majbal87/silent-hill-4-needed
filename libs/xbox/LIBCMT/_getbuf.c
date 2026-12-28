/* Gives a stream its buffer.
   After the published source of the runtime (Visual C++ 7.0, crt/src/_getbuf.c), adapted. Copyright (c) 1987-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

void __cdecl _getbuf(FILE *str)
{
    FILE *stream;

    _cflush++;
    stream = str;
    if (stream->_base = malloc(_INTERNAL_BUFSIZ)) {
        stream->_flag |= _IOMYBUF;
        stream->_bufsiz = _INTERNAL_BUFSIZ;
    } else {
        stream->_flag |= _IONBF;        /* no memory: the two bytes in the stream itself */
        stream->_base = (char *)&(stream->_charbuf);
        stream->_bufsiz = 2;
    }
    stream->_ptr = stream->_base;
    stream->_cnt = 0;
}
