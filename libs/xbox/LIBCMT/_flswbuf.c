/* _flswbuf: see _flsbuf.inl */
#include "runtime.h"
#include <wchar.h>
#define TCHAR wchar_t
#define _TEOF WEOF
#define MASK 0xffff
#define PUT(to, ch) (*(wchar_t *)(to) = (wchar_t)((ch) & 0xffff))
#define WRITE_ONE(fh, ch) \
    { \
        char mbc[4]; \
        *(wchar_t *)mbc = (wchar_t)((ch) & 0xffff); \
        written = _write(fh, mbc, charcount); \
    }

int __cdecl _flswbuf(int ch, FILE *str)
#include "_flsbuf.inl"
