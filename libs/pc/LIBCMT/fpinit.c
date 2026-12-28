/* Switches the number routines on. The start of the runtime calls _fpmath over the pointer _FPinit, if the program uses floats at all. Written from the library's instructions. */
#include "fltintrn.h"                           /* the kit's: _cfltcvt_tab, the table over which printf and scanf reach these routines, so that a program without floats comes without them */

/* here the routines themselves, not the calls over the table */
#undef _cfltcvt
#undef _cropzeros
#undef _fassign
#undef _forcdecpt
#undef _positive
void __cdecl _cfltcvt(void);
void __cdecl _cropzeros(void);
void __cdecl _fassign(void);
void __cdecl _forcdecpt(void);
void __cdecl _positive(void);
void __cdecl _setdefaultprecision(void);
int __cdecl _ms_p5_mp_test_fdiv(void);         /* -> 1 if this is a Pentium that divides wrongly (testfdiv.c) */
void __cdecl _fpmath(void);
void __cdecl _fpclear(void);
void __cdecl _cfltcvt_init(void);

/* The compiler asks for the first name in every file that uses floats: so this file comes into the program. */
int _fltused = 0x9875;
int _ldused = 0x9873;
int __fastflag = 0;             /* not 0: the mathematical functions do not look for errors */
int _adjust_fdiv = 0;           /* 1: a Pentium that divides wrongly, so divisions take a detour (adj_fdiv) */
void(__cdecl *_FPinit)(void) = _fpmath;
void(__cdecl *_FPmtinit)(void) = _fpclear;
void(__cdecl *_FPmtterm)(void) = _fpclear;

/* for each thread, at its start and end: nothing to do on this processor */
void __cdecl _fpclear(void)
{
}

/* Fills the table over which printf and scanf turn numbers into text and back */
void __cdecl _cfltcvt_init(void)
{
    _cfltcvt_tab[0] = _cfltcvt;
    _cfltcvt_tab[1] = _cropzeros;
    _cfltcvt_tab[2] = _fassign;
    _cfltcvt_tab[3] = _forcdecpt;
    _cfltcvt_tab[4] = _positive;
    _cfltcvt_tab[5] = _cfltcvt;                 /* a long double is a double */
}

/* Sets __fastflag and returns its old value */
int __cdecl __setfflag(int new)
{
    int old = __fastflag;

    __fastflag = new;
    return old;
}

/* All that has to be done before the program may count with floats; also tests for the Pentium that divides wrongly */
void __cdecl _fpmath(void)
{
    _cfltcvt_init();
    _adjust_fdiv = _ms_p5_mp_test_fdiv();
    _setdefaultprecision();
    __asm fnclex
}
