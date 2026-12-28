/* What putc does when the buffer of a stream is full or there is none yet. Once for bytes (_flsbuf.c), once for 16-bit letters (_flswbuf.c): TCHAR and _TEOF say which.
   After the published source of the runtime (Visual C++ 7.0, crt/src/_flsbuf.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
{
    FILE *stream;
    int charcount;
    int written;
    int fh;

    stream = str;
    fh = _fileno(stream);
    if (!(stream->_flag & (_IOWRT | _IORW)) || (stream->_flag & _IOSTRG)) {
        stream->_flag |= _IOERR;
        return _TEOF;
    }
    if (stream->_flag & _IOREAD) {      /* open for both, and it was read last */
        stream->_cnt = 0;
        if (stream->_flag & _IOEOF) {
            stream->_ptr = stream->_base;
            stream->_flag &= ~_IOREAD;
        } else {
            stream->_flag |= _IOERR;
            return _TEOF;
        }
    }
    stream->_flag |= _IOWRT;
    stream->_flag &= ~_IOEOF;
    written = charcount = stream->_cnt = 0;
    if (!anybuf(stream)) {              /* stdout and stderr get none when they go to a device */
        if (!((stream == stdout || stream == stderr) && _isatty(fh)))
            _getbuf(stream);
    }
    if (bigbuf(stream)) {
        charcount = (int)(stream->_ptr - stream->_base);
        stream->_ptr = stream->_base + sizeof(TCHAR);
        stream->_cnt = stream->_bufsiz - (int)sizeof(TCHAR);
        if (charcount > 0)
            written = _write(fh, stream->_base, charcount);
        else if (_osfile_safe(fh) & FAPPEND)
            _lseek(fh, 0L, SEEK_END);
        PUT(stream->_base, ch);
    } else {
        charcount = sizeof(TCHAR);
        WRITE_ONE(fh, ch);
    }
    if (written != charcount) {
        stream->_flag |= _IOERR;
        return _TEOF;
    }
    return ch & MASK;
}
