/* Which exception becomes which signal. (The filter _XcptFilter of the same file is not in the program.)
   After the published source of the runtime (Visual C++ 7.0, crt/src/winxfltr.c), adapted. Copyright (c) 1990-2001, Microsoft Corporation. All rights reserved. */
#include <signal.h>

struct _XCPT_ACTION {
    unsigned long XcptNum;
    int SigNum;
    void(__cdecl *XcptAction)(int);
};

struct _XCPT_ACTION _XcptActTab[] = {
    { 0xC0000005, SIGSEGV, SIG_DFL },           /* memory that is not there */
    { 0xC000001D, SIGILL, SIG_DFL },            /* no such instruction */
    { 0xC0000096, SIGILL, SIG_DFL },            /* one that is not allowed */
    { 0xC000008D, SIGFPE, SIG_DFL },            /* floats: a very small operand */
    { 0xC000008E, SIGFPE, SIG_DFL },            /* division by zero */
    { 0xC000008F, SIGFPE, SIG_DFL },            /* not exact */
    { 0xC0000090, SIGFPE, SIG_DFL },            /* no such operation */
    { 0xC0000091, SIGFPE, SIG_DFL },            /* too large */
    { 0xC0000092, SIGFPE, SIG_DFL },            /* too many numbers on the x87 */
    { 0xC0000093, SIGFPE, SIG_DFL },            /* too small */
};
int _First_FPE_Indx = 3;                        /* the first of the floats, and how many */
int _Num_FPE = 7;
int _XcptActTabSize = sizeof _XcptActTab;
int _XcptActTabCount = (sizeof _XcptActTab) / sizeof(_XcptActTab[0]);
