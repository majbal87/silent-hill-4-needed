/* Can these four bytes be read? longjmp asks that about a buffer that may be an old, shorter one. Written from the program's instructions. */
#include <excpt.h>
#define STATUS_ACCESS_VIOLATION 0xC0000005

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
