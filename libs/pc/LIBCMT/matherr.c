/* The _matherr that a program gets when it has none of its own: it does nothing, and the runtime then sets errno. Written from the library's instructions. */
#include <math.h>

int _matherr_flag = 9876;               /* any number but 0: then the runtime knows that _matherr is this one and does not ask it */

/* 0 means: not dealt with */
int __cdecl _matherr(struct _exception *pexcept)
{
    return 0;
}
