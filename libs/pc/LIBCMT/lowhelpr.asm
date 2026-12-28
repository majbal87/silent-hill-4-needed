; _CallSettingFrame: calls a piece of a C++ function (a catch block, or the destructors of one state) that has no frame of its own but works in the frame of its function.
; Hand-written in the original too (the record in the object says ML): it lends its ebp away. Its source does not ship with the compiler; written from the library's code. The names of the
; arguments are Microsoft's, from the debugger's records in the library.
        .586
        .model  flat, c
extern  _NLG_Notify:proc                ; this one and _NLG_Destination are not used here; Microsoft's file asks the linker for them too
extern  _NLG_Notify1:proc
extern  _NLG_Destination:dword

REGISTRATION_SIZE       equ     12              ; the block for exceptions of a C++ function lies directly below its ebp
NLG_CATCH_ENTER         equ     100h
NLG_CATCH_LEAVE         equ     2               ; these two names are ours

frame   equ     <dword ptr [ebp - 4]>

        .code
; (the piece, the block of its function, what to tell the debugger) -> what the piece gives back: for a catch block the place to go on at
_CallSettingFrame proc stdcall public funclet:dword, pRN:dword, dwInCode:dword
        sub     esp, 4                  ; for `frame`
        push    ebx
        push    ecx
        mov     eax, pRN
        add     eax, REGISTRATION_SIZE
        mov     frame, eax
        mov     eax, funclet
        push    ebp
        push    dwInCode
        mov     ecx, dwInCode
        mov     ebp, frame
        call    _NLG_Notify1            ; for debuggers that step over a jump which is not in the text
        push    esi
        push    edi
        call    eax
public  _NLG_Return
_NLG_Return::                           ; debuggers know this place by its name
        pop     edi
        pop     esi
        mov     ebx, ebp
        pop     ebp
        mov     ecx, dwInCode
        push    ebp
        mov     ebp, ebx
        cmp     ecx, NLG_CATCH_ENTER
        jne     tell
        mov     ecx, NLG_CATCH_LEAVE
tell:
        push    ecx
        call    _NLG_Notify1
        pop     ebp
        pop     ecx
        pop     ebx
        ret
_CallSettingFrame endp
        end
