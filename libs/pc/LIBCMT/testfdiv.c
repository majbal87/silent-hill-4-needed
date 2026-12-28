/* testfdiv.c: does this processor divide wrongly? The first Pentiums had five empty entries in the table that their division works with, and gave a few quotients that are wrong from the fifth digit on.
   The start of the runtime asks here once (_adjust_fdiv), and only what the setting /QIfdiv makes looks at the answer: the routines of adj_fdiv.asm then go round the fault.
   The source does not ship with the compiler; written anew from the library's code. The names of the variables are Microsoft's: the member's records for the debugger have them. */
#include <windows.h>

/* The two numbers by which the fault became known: 4195835 / 3145727 comes out as 1.33373... on a faulty processor, where 1.33382... is right, so that 256 are left over and not 0.
   In assembly, so that the processor and not the compiler does the division. That the original has it so is read off the code: of the ways to write it in C that were tried none gives these bytes. */
int _ms_p5_test_fdiv(void)
{
    double dTestDivisor = 3145727.0;
    double dTestDividend = 4195835.0;
    double dRslt;

    __asm {                                 /* dRslt = dTestDividend - (dTestDividend / dTestDivisor) * dTestDivisor */
        fld     dTestDividend
        fdiv    dTestDivisor
        fmul    dTestDivisor
        fsubr   dTestDividend
        fstp    dRslt
    }
    return dRslt > 1.0;
}

typedef BOOL (WINAPI *ASK_PROCESSOR)(DWORD feature);        /* our name */

/* With more than one processor the one that runs this may be a good one and the next one not. Windows NT 4 and later has looked at all of them, so it is asked first; an older Windows lacks the function. */
int _ms_p5_mp_test_fdiv(void)
{
    HMODULE kernel = GetModuleHandle("KERNEL32");

    if (kernel) {
        ASK_PROCESSOR ask = (ASK_PROCESSOR)GetProcAddress(kernel, "IsProcessorFeaturePresent");
        if (ask) return ask(PF_FLOATING_POINT_PRECISION_ERRATA);
    }
    return _ms_p5_test_fdiv();
}
