; _setjmp3(buffer, count, ...): remembers where we are, for longjmp. The compiler adds count and what follows: a routine for the __finally parts, the number of the __try, and up to six more.
; Hand-written in the original too: it stores the registers of its caller. The project's text for the Xbox (libs/xbox/LIBCMT/setjmp3.asm); different here: the list of blocks for exceptions is
; asked for by its name _except_list, and the buffer's fields come from the kit's exsup.inc.
        .386
        .model  flat, c
include exsup.inc
extern  _except_list:dword              ; a number, 0: where in fs the first block stands

        .code
        assume  fs:nothing
_setjmp3 proc
        mov     edx, [esp + 4]
        mov     _JMP_BUF.saved_ebp[edx], ebp
        mov     _JMP_BUF.saved_ebx[edx], ebx
        mov     _JMP_BUF.saved_edi[edx], edi
        mov     _JMP_BUF.saved_esi[edx], esi
        mov     _JMP_BUF.saved_esp[edx], esp
        mov     eax, [esp]
        mov     _JMP_BUF.saved_return[edx], eax
        mov     _JMP_BUF.version_cookie[edx], JMPBUF_COOKIE
        mov     _JMP_BUF.unwind_func[edx], 0
        mov     eax, fs:_except_list
        mov     _JMP_BUF.saved_xregistration[edx], eax
        cmp     eax, -1                 ; no block at all
        jne     short haveblock
        mov     _JMP_BUF.saved_trylevel[edx], TRYLEVEL_NONE
        jmp     short done
haveblock:
        mov     ecx, [esp + 8]
        or      ecx, ecx
        jz      short nothingmore
        mov     eax, [esp + 12]
        mov     _JMP_BUF.unwind_func[edx], eax
        dec     ecx
        jnz     short havelevel
nothingmore:
        mov     eax, [eax + C8_TRYLEVEL]
        mov     _JMP_BUF.saved_trylevel[edx], eax
        jmp     short done
havelevel:
        mov     eax, [esp + 16]
        mov     _JMP_BUF.saved_trylevel[edx], eax
        dec     ecx
        jz      short done
        push    esi
        push    edi
        lea     esi, [esp + 28]
        lea     edi, _JMP_BUF.unwind_data[edx]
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
