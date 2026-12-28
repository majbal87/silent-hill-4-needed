/* Switches the number routines on. Written from the program's instructions; the published source does not have this file. printf (output.inl) reaches
   the text of floats only through the table _cfltcvt_tab, so that a program without floats does not carry these functions. */
#include "fltintrn.h"

#undef _cfltcvt
#undef _cropzeros
#undef _forcdecpt
void __cdecl _cfltcvt(void);
void __cdecl _cropzeros(void);
void __cdecl _fassign(void);
void __cdecl _forcdecpt(void);
void __cdecl _positive(void);
void __cdecl _setdefaultprecision(void);
void __cdecl _fpmath(int initPrecision);
void __cdecl _fpclear(void);
void __cdecl _cfltcvt_init(void);

/* The compiler asks for the first name in every file that uses floats: so this file comes into the program. */
int _fltused = 0x9875;
int _ldused = 0x9873;           /* the numbers mean nothing; only the names count */
int __fastflag = 0;             /* not 0: the mathematical functions do not look for errors */
/* called at the start of the program (the first, from XAPILIB/xapicrt.c) and at the beginning and end of each thread (thread.c) */
void(__cdecl *_FPinit)(int) = _fpmath;
void(__cdecl *_FPmtinit)(void) = _fpclear;
void(__cdecl *_FPmtterm)(void) = _fpclear;

void __cdecl _fpclear(void)
{
}

void __cdecl _cfltcvt_init(void)
{
    _cfltcvt_tab[0] = _cfltcvt;
    _cfltcvt_tab[1] = _cropzeros;
    _cfltcvt_tab[2] = _fassign;
    _cfltcvt_tab[3] = _forcdecpt;
    _cfltcvt_tab[4] = _positive;
    _cfltcvt_tab[5] = _cfltcvt;                 /* a long double is a double */
}

/* At the start of the program. initPrecision: set the x87 to 53 bits too. */
void __cdecl _fpmath(int initPrecision)
{
    _cfltcvt_init();
    if (initPrecision)
        _setdefaultprecision();
    __asm fnclex                                /* takes the marks of old errors away. C has no word for it */
}
