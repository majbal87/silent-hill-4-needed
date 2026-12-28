; What the assembly files of the runtime share (the published source has cruntime.inc and mm.inc for it, with much that is for other processors).
; Most files begin on a line of 16 bytes. Those on a line of 4 say so: they write  LINE4 equ 1  in front of this include. (The assembler takes the line from the processor that .model sees.)
; After the published source of the runtime (Visual C++ 7.0, crt/src/cruntime.inc), adapted. Copyright (c) 1988-2001, Microsoft Corporation. All rights reserved.
ifdef LINE4
        .386
else
        .686
endif
        .model  flat, c
        .686
CODESEG macro
        .code
        assume  fs:nothing
        endm
; the two halves of a 64-bit number in memory
LOWORD  equ     [0]
HIWORD  equ     [4]
ISIZE   equ     4
IWORD   equ     <dword>
