; flags: /Cp /Zi
; pow, acos and the like come here when something went wrong: fills the struct _exception of math.h on the stack and calls _87except. Written from the library's instructions.
; Hand-written in the original too: the result comes and goes on the x87, and the callers keep to no C order of arguments.
        include crtmath.inc

extern  _87except:proc

; the stack at the entry, as acos and pow leave it
FRAME struct
saved_ebp       dd      ?
back            dd      ?               ; the return address
caller_cw       dd      ?               ; the caller's control word
back_caller     dd      ?               ; the return address of acos, pow ...
arg1            dq      ?
arg2            dq      ?
FRAME ends
EXC             equ     <[ebp - sizeof MATHEXC].MATHEXC>        ; the struct that _87except gets
CALLER          equ     <[ebp].FRAME>

        .code
; eax: what went wrong (ERR_...), ecx: the name of the function, edx: its number, st: the result. -> st: the result, which the program may have changed; the caller's control word is set
_startTwoArgErrorHandling proc
        push    ebp
        mov     ebp, esp
        add     esp, -(sizeof MATHEXC)
        mov     EXC.kind, eax
        mov     eax, dword ptr CALLER.arg2
        mov     dword ptr EXC.arg2, eax
        mov     eax, dword ptr CALLER.arg2[4]
        mov     dword ptr EXC.arg2[4], eax
        jmp     _ContinueErrorHandling
_startTwoArgErrorHandling endp

_startOneArgErrorHandling proc
        push    ebp
        mov     ebp, esp
        add     esp, -(sizeof MATHEXC)
        mov     EXC.kind, eax
_ContinueErrorHandling::
        fstp    EXC.result
        mov     EXC.func, ecx
        mov     eax, dword ptr CALLER.arg1
        mov     ecx, dword ptr CALLER.arg1[4]
        mov     dword ptr EXC.arg1, eax
        mov     dword ptr EXC.arg1[4], ecx
        lea     eax, CALLER.caller_cw
        lea     ecx, EXC
        push    eax
        push    ecx
        push    edx
        call    _87except
        add     esp, 12
        fld     EXC.result
        cmp     word ptr CALLER.caller_cw, CW_DEFAULT
        je      CW_is_restored
        fldcw   word ptr CALLER.caller_cw
CW_is_restored:
        leave
        ret
_startOneArgErrorHandling endp
        end
