/* Runs the lists of functions that the linker puts together (libs/xbox/LIBCMT/crt0init.c says how), before main. Written from the program's instructions. The name of the file and _initterm's -1 are not known from elsewhere. */
typedef void(__cdecl *_PVFV)(void);
#define NULL 0
#define NOTHING ((_PVFV)-1)     /* an entry that is jumped over like 0. The runtime's own lists have none */

extern _PVFV _FPinit;           /* switches the number routines on, if they are in the program */
extern _PVFV __xri_a[], __xri_z[];
extern _PVFV __xi_a[], __xi_z[];
extern _PVFV __xc_a[], __xc_z[];

static __forceinline void _initterm(_PVFV *pfbegin, _PVFV *pfend)
{
    while (pfbegin < pfend) {
        if (*pfbegin != NULL && *pfbegin != NOTHING)
            (**pfbegin)();
        ++pfbegin;
    }
}

/* the runtime's own beginnings, then the global objects of C++ */
void _cinit(void)
{
    if (_FPinit != NULL)
        (*_FPinit)();
    _initterm(__xi_a, __xi_z);
    _initterm(__xc_a, __xc_z);
}

/* first of all: the locks, the data of the threads, the table of the file numbers */
void _rtinit(void)
{
    _initterm(__xri_a, __xri_z);
}
