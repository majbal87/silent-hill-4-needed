; What the assembly files of the runtime's mathematics share. Their source does not ship with the compiler; the names of the routines, of their labels and of the data are those of the library file
; (libcmt.lib keeps even the private ones), the names of the offsets below are ours.
; .686 before .model: so the code and the data begin on a line of 16 bytes.
        .686p
        .xmm
        .model  flat, c

; what math.h calls _DOMAIN and so on, and two more of the runtime's own (87except.c)
ERR_DOMAIN      equ     1               ; no result is right
ERR_SING        equ     2               ; infinite, as 1 / 0
ERR_OVERFLOW    equ     3               ; too large for a double
ERR_UNDERFLOW   equ     4               ; too small
ERR_QNAN        equ     7               ; the argument was no number already, the quiet kind
ERR_INEXACT     equ     8               ; the result had to be rounded

; the numbers of the functions in fpieee.h
OP_ACOS         equ     13
OP_ASIN         equ     14
OP_POW          equ     29

CW_DEFAULT      equ     27fh            ; the control word that a program normally has: 53 bits, to the nearest, no exceptions

; struct _exception of math.h
MATHEXC struct
kind            dd      ?               ; ERR_...
func            dd      ?               ; the name of the function
arg1            dq      ?
arg2            dq      ?
result          dq      ?
MATHEXC ends

; Goes to other if the processor has no SSE2, or if the program wants to hear of exceptions, be it from the SSE unit or from the x87: the SSE2 routines are made for all of them switched off. Uses eax
NEEDS_SSE2 macro other
        cmp     __use_sse2_mathfcns, 0          ; cpu_disp.c
        je      other
        sub     esp, 8
        stmxcsr dword ptr [esp + 4]
        mov     eax, dword ptr [esp + 4]
        and     eax, 1f80h                      ; are its six exceptions switched off?
        cmp     eax, 1f80h
        jne     jnedef
        fnstcw  word ptr [esp]
        mov     ax, word ptr [esp]
        and     ax, 7fh                         ; the same for the x87
        cmp     ax, 7fh
jnedef:
        lea     esp, [esp + 8]                  ; leaves the flags alone
        jne     other
        endm
