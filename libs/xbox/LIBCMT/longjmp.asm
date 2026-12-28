; longjmp(buffer, value): back to where setjmp was called, as if that call gave the value. Most likely hand-written in the original as well: it
; changes the stack. The PC's libcmt.lib has a member of this name, and its record says that the assembler made it. Written from the program's
; instructions; the published source does not have it.
; The buffer: +0 ebp, +4 ebx, +8 edi, +0ch esi, +10h esp, +14h where to, +18h the block of exceptions, +1ch in which __try, +20h a mark, +24h a
; routine that runs the __finally parts
        include runtime.inc
extern  _global_unwind2:proc
extern  _local_unwind2:proc
extern  _NLG_Notify:proc
extern  _rt_probe_read4@4:near

        CODESEG
longjmp proc
        mov     ebx, [esp + 4]
        mov     ebp, [ebx]
        mov     esi, [ebx + 24]
        cmp     esi, fs:[0]
        je      short sameblock
        push    esi
        call    _global_unwind2
        add     esp, 4
sameblock:
        cmp     esi, 0
        je      short jump
        lea     eax, [ebx + 32]         ; an old buffer ends in front of the mark
        push    eax
        call    _rt_probe_read4@4
        or      eax, eax
        jz      short oldbuffer
        mov     eax, [ebx + 32]
        cmp     eax, 56433230h          ; 'VC20'
        jne     short oldbuffer
        mov     eax, [ebx + 36]
        or      eax, eax
        jz      short jump
        push    ebx
        call    eax
        jmp     short jump
oldbuffer:
        mov     eax, [ebx + 28]
        push    eax
        push    esi
        call    _local_unwind2
        add     esp, 8
jump:
        push    0
        mov     eax, [ebx + 20]
        call    _NLG_Notify
        mov     edx, ebx
        mov     ebx, [edx + 4]
        mov     edi, [edx + 8]
        mov     esi, [edx + 12]
        mov     eax, [esp + 8]
        cmp     eax, 1                  ; setjmp never gives 0 the second time
        adc     eax, 0
        mov     esp, [edx + 16]
        add     esp, 4
        jmp     dword ptr [edx + 20]
        ret
longjmp endp
        end
