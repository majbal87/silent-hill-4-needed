/* Finds out at the start of the program whether the processor and the system have SSE2. pow and floor ask __use_sse2_mathfcns. Written from the library's instructions. */
#include <windows.h>
#include <sect_attribs.h>

int __sse2_available;                   /* the machine has it */
int __use_sse2_mathfcns;                /* and the program wants it */

int __cdecl __sse2_available_init(void);

/* the start of the program calls every function in the list .CRT$XI? (cinitexe.c) */
#pragma data_seg(".CRT$XIC")
_CRTALLOC(".CRT$XIC") static int(__cdecl *pinit)(void) = __sse2_available_init;
#pragma data_seg()

#define CPUID_SSE2 0x04000000           /* bit 26 of edx after cpuid 1 */

/* A system that does not know SSE does not switch it on (bit OSFXSR of the register CR4), and then every such instruction is an error. A program cannot read CR4, so it tries one. */
static int has_osfxsr_set(void)
{
    int ret = 0;

    __try {
        __asm movapd xmm0, xmm1
        ret = 1;
    }
    __except (EXCEPTION_EXECUTE_HANDLER) {
    }
    return ret;
}

/* "naked": the entry and the exit are written by hand, as the instructions show it (no compiler saves the registers in this order). */
__declspec(naked) int __cdecl __sse2_available_init(void)
{
    int cpu_feature;

    __asm {
        push    ebp
        mov     ebp, esp
        sub     esp, __LOCAL_SIZE
        push    ebx
        push    edi
        push    esi

        pushfd                          ; a processor that lets bit 21 of the flags change has cpuid
        pop     eax
        mov     ecx, eax
        xor     eax, 200000h
        push    eax
        popfd
        pushfd
        pop     edx
        sub     edx, ecx
        jz      DONE                    ; edx is 0 then
        push    ecx
        popfd
        mov     eax, 1
        cpuid
    DONE:
        mov     cpu_feature, edx
    }
    __sse2_available = 0;
    __use_sse2_mathfcns = 0;
    if ((cpu_feature & CPUID_SSE2) && has_osfxsr_set()) {
        __sse2_available = 1;
        __use_sse2_mathfcns = 1;
    }
    __asm {
        xor     eax, eax                ; return 0: go on with the list
        pop     esi
        pop     edi
        pop     ebx
        leave
        ret
    }
}

/* for a program that wants to choose itself; -> whether SSE2 is used now */
int __cdecl _set_SSE2_enable(int flag)
{
    __use_sse2_mathfcns = flag ? __sse2_available : 0;
    return __use_sse2_mathfcns;
}
