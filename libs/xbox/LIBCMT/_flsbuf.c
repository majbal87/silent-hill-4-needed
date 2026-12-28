/* _flsbuf: see _flsbuf.inl */
#include "runtime.h"
#define TCHAR char
#define _TEOF EOF
#define MASK 0xff
#define PUT(to, ch) (*(to) = (char)(ch))
#define WRITE_ONE(fh, ch) (written = _write(fh, &ch, charcount))

int __cdecl _flsbuf(int ch, FILE *str)
#include "_flsbuf.inl"
