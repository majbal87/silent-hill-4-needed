; What pow and acos share: reading the numbers, the control word, the way out. (`Fast`: these two do without the frame and the tables of 87cintr.asm.)
; The control word 27Fh is the one that a program normally has: 53 bits, round to the nearest, no exceptions. If it is set, the functions change
; nothing and give nothing back. Written from the program's instructions; the published source does not have it. Most likely hand-written in the
; original as well: the numbers come and go on the x87, which no C routine does. The names of the labels are ours, those of the routines come from
; patterns in Ghidra or are ours (see places.tsv).
LINE4   equ     1
        include runtime.inc
extern  _startOneArgErrorHandling:proc
extern  _startTwoArgErrorHandling:proc
public  _twoToTOS
public  _load_CW
public  _convertTOStoQNaN
public  _fload_withFB
public  _checkTOS_withFB
public  _fast_exit
public  _math_exit
public  _check_overflow_exit
public  _check_range_exit

        .const
one             dq      1.0
                dw      27fh                    ; a control word and pi times 2 to the power 62; nothing in this program uses them
                dt      403ec90fdaa22168c235r
dbl_max         dq      1.7976931348623157e308   ; the largest double
dbl_min         dq      2.2250738585072014e-308  ; the smallest with all its bits
scale_down      dq      -1536.0
scale_up        dq      1536.0
inf             dq      7ff0000000000000r
zero            dq      0.0

        CODESEG
; st = 2 to the power st
_twoToTOS proc
        fld     st                      ; 2 to the power st: the whole part and the rest apart
        frndint
        fsubr   st(1), st
        fxch    st(1)
        fchs
        f2xm1
        fld1
        faddp   st(1), st
        fscale
        fstp    st(1)
        ret
_twoToTOS endp

; Sets a control word for the calculation. In: on the stack behind the return address the caller's one, which stays there
_load_CW proc
        mov     edx, dword ptr [esp + 4]
        and     edx, 300h               ; keep how exact the caller counts, no exceptions, round to the nearest
        or      edx, 7fh
        mov     word ptr [esp + 6], dx
        fldcw   word ptr [esp + 6]
        ret
_load_CW endp

; st is a NaN and eax the upper half of it as a double. Out: st a quiet NaN; eax 7 if it was quiet already, 1 (_DOMAIN) if not
_convertTOStoQNaN proc
        test    eax, 80000h             ; the quiet bit
        je      short signal
        mov     eax, 7
        ret
signal::
        fadd    qword ptr [one]         ; makes it a quiet one
        mov     eax, 1
        ret
_convertTOStoQNaN endp

; Puts the double at edx on the x87. Out: zero flag set if it is infinite or no number (eax then has its upper half, otherwise only the bits of its
; exponent)
_fload_withFB proc
        mov     eax, dword ptr [edx + 4]
        and     eax, 7ff00000h
        cmp     eax, 7ff00000h
        je      short special
        fld     qword ptr [edx]
        ret
special::
        mov     eax, dword ptr [edx + 4]
        sub     esp, 0ah
        or      eax, 7fff0000h          ; a long double, so that a signal stays one: fld of the double would make it quiet
        mov     dword ptr [esp + 6], eax
        mov     eax, dword ptr [edx + 4]
        mov     ecx, dword ptr [edx]
        shld    eax, ecx, 0bh
        shl     ecx, 0bh
        mov     dword ptr [esp + 4], eax
        mov     dword ptr [esp], ecx
        fld     tbyte ptr [esp]
        add     esp, 0ah
        test    eax, 0                  ; the zero flag: special
        mov     eax, dword ptr [edx + 4]
        ret
_fload_withFB endp

; The same question for a double that the caller has on its stack, for a number that is on the x87 already
_checkTOS_withFB proc
        mov     eax, dword ptr [esp + 8]
        and     eax, 7ff00000h
        cmp     eax, 7ff00000h
        je      short tos_special
        ret
tos_special::
        mov     eax, dword ptr [esp + 8]
        ret
_checkTOS_withFB endp

; The ways out. On the stack: the caller's control word, then where to return to. _fast_exit: no more questions, only sets the control word again
_fast_exit proc
        cmp     word ptr [esp], 27fh
        je      short fe_right
        fldcw   word ptr [esp]
fe_right::
        pop     edx
        ret
_fast_exit endp

; For a result that always fits a double. In: edx the number of the function (_FpCode... in fpieee.h), ecx its name
_math_exit proc
        mov     ax, word ptr [esp]
        cmp     ax, 27fh
        je      short me_right
; BUG (original): the next question is the wrong way round (compare _check_range_exit and _87exit): only who does not want to know is told
        and     ax, 20h                 ; the caller's mask for "not exact"
        je      short me_restore
        fstsw   ax
        and     ax, 20h
        je      short me_restore
        mov     eax, 8
        call    _startOneArgErrorHandling
        pop     edx
        ret
me_restore::
        fldcw   word ptr [esp]
me_right::
        pop     edx
        ret
_math_exit endp

; For a result that can be too large for a double. In: as _math_exit. No source of this library uses it
_check_overflow_exit proc
        sub     esp, 8
        fst     qword ptr [esp]
        mov     eax, dword ptr [esp + 4]
        add     esp, 8
        and     eax, 7ff00000h
        jmp     short not_small
_check_overflow_exit endp

; The same for a result that can also be too small
_check_range_exit proc
        sub     esp, 8
        fst     qword ptr [esp]
        mov     eax, dword ptr [esp + 4]
        add     esp, 8
        and     eax, 7ff00000h
        je      short too_small
not_small::
        cmp     eax, 7ff00000h
        je      short too_large
        mov     ax, word ptr [esp]
        cmp     ax, 27fh
        je      short re_right
        and     ax, 20h                 ; does the caller want to know that a result is not exact?
        jne     short re_restore
        fstsw   ax
        and     ax, 20h
        je      short re_restore
        mov     eax, 8                  ; the kinds of errors: 8 not exact, 4 _UNDERFLOW, 3 _OVERFLOW
report::
        cmp     edx, 1dh                ; _FpCodePow: the only one with two arguments that comes here
        je      short report_two
        call    _startOneArgErrorHandling
        pop     edx
        ret
report_two::
        call    _startTwoArgErrorHandling
        pop     edx
        ret
re_restore::
        fldcw   word ptr [esp]
re_right::
        pop     edx
        ret
too_small::
        fld     qword ptr [scale_up]    ; the result does not fit a double: scale it as the rules of the exceptions want it
        fxch    st(1)
        fscale
        fstp    st(1)
        fld     st
        fabs
        fcomp   qword ptr [dbl_min]     ; still under the smallest one?
        fstsw   ax
        sahf
        mov     eax, 4
        jae     short report
        fmul    qword ptr [zero]
        jmp     short report
too_large::
        fld     qword ptr [scale_down]
        fxch    st(1)
        fscale
        fstp    st(1)
        fld     st
        fabs
        fcomp   qword ptr [dbl_max]     ; still over the largest one?
        fstsw   ax
        sahf
        mov     eax, 3
        jbe     short report
        fmul    qword ptr [inf]
        jmp     short report
_check_range_exit endp
        end
