/* The end of the program: runs what atexit was given and the tables of the linker, then stops the machine.
   After the published source of the runtime (Visual C++ 7.0, crt/src/crt0dat.c), adapted. Copyright (c) 1986-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

/* The two in front and _C_Exit_Done are read by nothing. The program has room for them there (8 bytes and 4); the names are those that stand at these places in the published source, for the first two a guess. */
char *_pgmptr = NULL;
wchar_t *_wpgmptr = NULL;
char _exitflag = 0;             /* 1: the program goes on after _cexit */
int _C_Termination_Done = FALSE;
int _C_Exit_Done = FALSE;
int __mbctype_initialized;      /* 1: __initmbctable (mbctype.c) has run */
_PVFV *__onexitbegin;
_PVFV *__onexitend;

/* The linker puts the tables together out of the files' parts .CRT$XP... and .CRT$XT..., in the order of their names (crt0init.c). */
extern _PVFV __xp_a[], __xp_z[];
extern _PVFV __xt_a[], __xt_z[];

static __forceinline void _initterm(_PVFV *pfbegin, _PVFV *pfend)
{
    while (pfbegin < pfend) {
        if (*pfbegin != NULL)
            (**pfbegin)();
        ++pfbegin;
    }
}

void __cdecl _lockexit(void)
{
    _lock(_EXIT_LOCK1);
}

void __cdecl _unlockexit(void)
{
    _unlock(_EXIT_LOCK1);
}

static void __cdecl doexit(int quick, int retcaller)
{
    _lockexit();
    __try {
        _C_Termination_Done = TRUE;
        _exitflag = (char)retcaller;
        if (!quick) {
            if (__onexitbegin) {
                while (--__onexitend >= __onexitbegin)
                    if (*__onexitend != NULL)
                        (**__onexitend)();
            }
            _initterm(__xp_a, __xp_z);
        }
        _initterm(__xt_a, __xt_z);
    } __finally {
        if (retcaller)
            _unlockexit();
    }
    if (!retcaller)
        KeBugCheck(0);          /* there is nothing to go back to */
}

void __cdecl exit(int code)
{
    doexit(0, 0);
}

void __cdecl _exit(int code)
{
    doexit(1, 0);
}
