/* A buffer for stdout or stderr while one printf runs, when the stream goes to a device and has none.
   After the published source of the runtime (Visual C++ 7.0, crt/src/_sftbuf.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

void *_stdbuf[2] = { NULL, NULL };

/* -> 1 if the stream got the buffer */
int __cdecl _stbuf(FILE *str)
{
    FILE *stream = str;
    int index;

    if (!_isatty(_fileno(stream)))
        return 0;
    if (stream == stdout)
        index = 0;
    else if (stream == stderr)
        index = 1;
    else
        return 0;
    _cflush++;
    if (anybuf(stream))
        return 0;
    if (_stdbuf[index] == NULL && (_stdbuf[index] = malloc(_INTERNAL_BUFSIZ)) == NULL) {
        stream->_ptr = stream->_base = (void *)&(stream->_charbuf);     /* no memory: the two bytes in the stream itself */
        stream->_cnt = stream->_bufsiz = 2;
    } else {
        stream->_ptr = stream->_base = _stdbuf[index];
        stream->_cnt = stream->_bufsiz = _INTERNAL_BUFSIZ;
    }
    stream->_flag |= (_IOWRT | _IOYOURBUF | _IOFLRTN);
    return 1;
}

/* flag: what _stbuf gave */
void __cdecl _ftbuf(int flag, FILE *str)
{
    FILE *stream = str;

    if (flag) {
        if (stream->_flag & _IOFLRTN) {
            _flush(stream);
            stream->_flag &= ~(_IOYOURBUF | _IOFLRTN);
            stream->_bufsiz = 0;
            stream->_base = stream->_ptr = NULL;
        }
    }
}
