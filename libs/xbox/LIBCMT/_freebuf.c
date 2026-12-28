/* Takes a stream's buffer away.
   After the published source of the runtime (Visual C++ 7.0, crt/src/_freebuf.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

void __cdecl _freebuf(FILE *stream)
{
    if (inuse(stream) && mbuf(stream)) {
        free(stream->_base);
        stream->_flag &= ~(_IOMYBUF | _IOSETVBUF);
        stream->_base = stream->_ptr = NULL;
        stream->_cnt = 0;
    }
}
