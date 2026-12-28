; longjmp(buffer, value): back to where setjmp was called, as if that call gave the value. Hand-written in the original too: it changes the stack.
; The project's text for the Xbox (libs/xbox/LIBCMT/longjmp.asm); different here: the list of blocks for exceptions is asked for by its name _except_list, and the buffer's fields come from the
; kit's exsup.inc.
        .386
        .model  flat, c
include exsup.inc
extern  _NLG_Destination:_NLG_INFO      ; not used here; Microsoft's file asks the linker for it too
extern  _except_list:dword              ; a number, 0: where in fs the first block stands
extern  _global_unwind2:proc
extern  _local_unwind2:proc
extern  _rt_probe_read4@4:near
extern  _NLG_Notify:proc
comm    _setjmpexused:dword             ; another kind of setjmp marks here that it was used. Nothing in this program does, so the linker leaves it out

        .code
        assume  fs:nothing
longjmp proc
        mov     ebx, [esp + 4]
        mov     ebp, _JMP_BUF.saved_ebp[ebx]
        mov     esi, _JMP_BUF.saved_xregistration[ebx]
        cmp     esi, fs:_except_list
        je      short sameblock
        push    esi                     ; first the __finally parts of all functions in between
        call    _global_unwind2
        add     esp, 4
sameblock:
        cmp     esi, 0
        je      short jump
        lea     eax, _JMP_BUF.version_cookie[ebx]       ; an old buffer ends in front of the mark
        push    eax
        call    _rt_probe_read4@4
        or      eax, eax
        jz      short oldbuffer
        mov     eax, _JMP_BUF.version_cookie[ebx]
        cmp     eax, JMPBUF_COOKIE
        jne     short oldbuffer
        mov     eax, _JMP_BUF.unwind_func[ebx]
        or      eax, eax
        jz      short jump
        push    ebx                     ; the function's own way to do it: _seh_longjmp_unwind or, in C++, __CxxLongjmpUnwind
        call    eax
        jmp     short jump
oldbuffer:
        mov     eax, _JMP_BUF.saved_trylevel[ebx]
        push    eax
        push    esi
        call    _local_unwind2
        add     esp, 8
jump:
        push    0
        mov     eax, _JMP_BUF.saved_return[ebx]
        call    _NLG_Notify
        mov     edx, ebx
        mov     ebx, _JMP_BUF.saved_ebx[edx]
        mov     edi, _JMP_BUF.saved_edi[edx]
        mov     esi, _JMP_BUF.saved_esi[edx]
        mov     eax, [esp + 8]
        cmp     eax, 1                  ; setjmp never gives 0 the second time
        adc     eax, 0
        mov     esp, _JMP_BUF.saved_esp[edx]
        add     esp, 4
        jmp     _JMP_BUF.saved_return[edx]
        ret
longjmp endp
        end
