; __chkstk, also called __alloca_probe: makes room on the stack, eax bytes, and touches each page of it on the way.
; Hand-written in the original too. The runtime's published source (Visual C++ 7.0, crt/src/intel/chkstk.asm), but for the first two instructions, which stand only in the program.
; Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved.
        include runtime.inc

_PAGESIZE_      equ     1000h

        CODESEG
        public  _alloca_probe

_chkstk proc
_alloca_probe    =  _chkstk
        test    eax, eax                ; nothing wanted
        je      short nothing
        cmp     eax, _PAGESIZE_         ; more than one page?
        jae     short probesetup
        neg     eax                     ; no: the new end of the stack in eax
        add     eax, esp
        add     eax, 4
        test    dword ptr [eax], eax    ; touch it
        xchg    eax, esp
        mov     eax, dword ptr [eax]    ; where to go back to
        push    eax
nothing:
        ret

probesetup:
        push    ecx
        lea     ecx, [esp] + 8          ; the end of the stack as it was before the call
probepages:
        sub     ecx, _PAGESIZE_         ; one page down
        sub     eax, _PAGESIZE_
        test    dword ptr [ecx], eax    ; touch it
        cmp     eax, _PAGESIZE_
        jae     short probepages
        sub     ecx, eax                ; the rest
        mov     eax, esp
        test    dword ptr [ecx], eax
        mov     esp, ecx
        mov     ecx, dword ptr [eax]    ; ecx as it was
        mov     eax, dword ptr [eax + 4] ; where to go back to
        push    eax
        ret
_chkstk endp
        end