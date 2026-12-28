; __aullshr: a 64-bit number without a sign, shifted to the right. In: edx:eax the number, cl how far. Out: edx:eax.
; Hand-written in the original too. This is the runtime's published source (Visual C++ 7.0, crt/src/intel/ullshr.asm); the program has the same bytes.
; Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved.
        include runtime.inc

        CODESEG

_aullshr        PROC NEAR

; Handle shifts of 64 bits or more (if shifting 64 bits or more, the result
; depends only on the high order bit of edx).
        cmp     cl,64
        jae     short RETZERO

; Handle shifts of between 0 and 31 bits
        cmp     cl, 32
        jae     short MORE32
        shrd    eax,edx,cl
        shr     edx,cl
        ret

; Handle shifts of between 32 and 63 bits
MORE32:
        mov     eax,edx
        xor     edx,edx
        and     cl,31
        shr     eax,cl
        ret

; return 0 in edx:eax
RETZERO:
        xor     eax,eax
        xor     edx,edx
        ret

_aullshr        ENDP
        end