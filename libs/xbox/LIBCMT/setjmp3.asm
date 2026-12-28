; _setjmp3(buffer, count, ...): remembers where we are, for longjmp. The compiler adds count and what follows: a routine for the __finally parts, the
; number of the __try, and up to six more. Most likely hand-written in the original as well: it stores the registers of its caller. The PC's
; libcmt.lib has a member of this name, and its record says that the assembler made it. Written from the program's instructions; the published source
; does not have it. The buffer: see longjmp.asm
LINE4   equ     1
        include runtime.inc

        CODESEG
; Returns 0; when longjmp comes back here, eax has its value
_setjmp3 proc
        mov     edx, [esp + 4]
        mov     [edx], ebp
        mov     [edx + 4], ebx
        mov     [edx + 8], edi
        mov     [edx + 12], esi
        mov     [edx + 16], esp
        mov     eax, [esp]
        mov     [edx + 20], eax
        mov     dword ptr [edx + 32], 56433230h ; 'VC20'
        mov     dword ptr [edx + 36], 0
        mov     eax, fs:[0]
        mov     [edx + 24], eax
        cmp     eax, -1                 ; no block at all
        jne     short haveblock
        mov     dword ptr [edx + 28], -1
        jmp     short done
haveblock:
        mov     ecx, [esp + 8]
        or      ecx, ecx
        jz      short nothingmore
        mov     eax, [esp + 12]
        mov     [edx + 36], eax
        dec     ecx
        jnz     short havelevel
nothingmore:
        mov     eax, [eax + 12]
        mov     [edx + 28], eax
        jmp     short done
havelevel:
        mov     eax, [esp + 16]
        mov     [edx + 28], eax
        dec     ecx
        jz      short done
        push    esi
        push    edi
        lea     esi, [esp + 28]
        lea     edi, [edx + 40]
        cmp     ecx, 6
        jbe     short copy
        mov     ecx, 6
copy:
        rep     movsd
        pop     edi
        pop     esi
done:
        sub     eax, eax
        ret
_setjmp3 endp
        end
