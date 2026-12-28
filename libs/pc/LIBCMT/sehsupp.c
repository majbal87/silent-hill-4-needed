/* sehsupp.c: a helper of longjmp (longjmp.asm). Its source does not ship with the compiler; written from the library's code. */
#include <windows.h>

/* Can these four bytes be read? Returns 1 or 0. longjmp asks that about a buffer that may be an old, shorter one. It simply tries: the read is there for its own sake */
int __stdcall _rt_probe_read4(unsigned long *ptr)
{
    int readable;

    __try {
        *(volatile unsigned long *)ptr;
        readable = 1;
    } __except (GetExceptionCode() == STATUS_ACCESS_VIOLATION) {
        readable = 0;
    }
    return readable;
}
