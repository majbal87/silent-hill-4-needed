; __allshl: a 64-bit number shifted to the left. In: edx:eax the number, cl how far. Out: edx:eax. Hand-written in the original too:
; the runtime's source has it as assembly (crt/src/intel/llshl.asm), and no compiler passes arguments this way.
; After the published source of the runtime (Visual C++ 7.0, crt/src/intel/llshl.asm), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved.
        .686
        .model  flat, c

        .code
_allshl proc    near
        cmp     cl, 64                  ; 64 or more: nothing is left
        jae     short retzero
        cmp     cl, 32
        jae     short more32
        shld    edx, eax, cl
        shl     eax, cl
        ret
more32: mov     edx, eax                ; 32 to 63: the lower half becomes the upper one
        xor     eax, eax
        and     cl, 31
        shl     edx, cl
        ret
retzero:
        xor     eax, eax
        xor     edx, edx
        ret
_allshl endp
        end
