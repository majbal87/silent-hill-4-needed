; flags: /Cp /Zi
; What acos, asin, pow and their like share: how they begin (load a double, set the control word) and how they end (range and exactness of the result, errors). Written from the library's instructions.
; Hand-written in the original too: the numbers come and go on the x87, and the routines leave their answer in the flags.
        include crtmath.inc

extern  _startOneArgErrorHandling:proc
extern  _startTwoArgErrorHandling:proc
public  _DEFAULT_CW_in_mem
public  _pi_by_2_to_61

        .const
One             dq      1.0
_DEFAULT_CW_in_mem dw   CW_DEFAULT
_pi_by_2_to_61  dt      403ec90fdaa22168c235r   ; 2 * pi * 2^61: whole turns, to be taken off an angle that is too large for fsin. Not used in this program
DblMax          dq      7fefffffffffffffr       ; the largest double
DblMin          dq      00010000000000000r      ; the smallest with all its bits
IeeeAdjO        dq      -1536.0                 ; a result too large or too small is told with an exponent that many lower or higher
IeeeAdjU        dq      1536.0
_infinity       dq      7ff0000000000000r
_zero           dq      0.0

        .code
; st = 2 to the power st
_twoToTOS proc
        fld     st
        frndint                         ; the whole part, for fscale
        fsubr   st(1), st               ; f2xm1 takes only -1 to 1
        fxch    st(1)
        fchs
        f2xm1
        fld1
        faddp   st(1), st
        fscale
        fstp    st(1)
        ret
_twoToTOS endp

; The caller's control word stands at [esp + 4]. Sets the one to work with: the caller's precision, to the nearest, no exceptions
_load_CW proc
        mov     edx, dword ptr [esp + 4]
        and     edx, 300h               ; its precision
        or      edx, 7fh
        mov     word ptr [esp + 6], dx
        fldcw   word ptr [esp + 6]
        ret
_load_CW endp

; st is no number; eax: the upper half of its double. -> eax: the kind of the error; the signalling kind becomes a quiet one
_convertTOStoQNaN proc
        test    eax, 80000h             ; the quiet kind?
        jz      tosIsSNaN
        mov     eax, ERR_QNAN
        ret
tosIsSNaN:
        fadd    One
        mov     eax, ERR_DOMAIN
        ret
_convertTOStoQNaN endp

; st = the double at [edx]. -> eax: its exponent's bits, and zero flag off; or, when it is infinite or no number: eax its upper half, and zero flag on
_fload_withFB proc
        mov     eax, dword ptr [edx + 4]
        and     eax, 7ff00000h
        cmp     eax, 7ff00000h
        je      fpload_special
        fld     qword ptr [edx]
        ret
fpload_special:                         ; made into 80 bits by hand: fld would turn the signalling kind into a quiet one
        mov     eax, dword ptr [edx + 4]
        sub     esp, 10
        or      eax, 7fff0000h
        mov     dword ptr [esp + 6], eax
        mov     eax, dword ptr [edx + 4]
        mov     ecx, dword ptr [edx]
        shld    eax, ecx, 11
        shl     ecx, 11
        mov     dword ptr [esp + 4], eax
        mov     dword ptr [esp], ecx
        fld     tbyte ptr [esp]
        add     esp, 10
        test    eax, 0                  ; only for the zero flag
        mov     eax, dword ptr [edx + 4]
        ret
_fload_withFB endp

; the same for a number that is on the x87 already and stands as a double at [esp + 4]
_checkTOS_withFB proc
        mov     eax, dword ptr [esp + 8]
        and     eax, 7ff00000h
        cmp     eax, 7ff00000h
        je      special_exp
        ret
special_exp:
        mov     eax, dword ptr [esp + 8]
        ret
_checkTOS_withFB endp

; The endings. The caller's control word stands on the stack, above it where to return; the result is in st.
; Without a look at errors:
_fast_exit proc
        cmp     word ptr [esp], CW_DEFAULT
        je      fast_exit_CW_is_restored
        fldcw   word ptr [esp]
fast_exit_CW_is_restored:
        pop     edx
        ret
_fast_exit endp

; The result can only be not exact. ecx: the name of the function, edx: its number
_math_exit proc
        mov     ax, word ptr [esp]
        cmp     ax, CW_DEFAULT
        je      CW_is_restored
        and     ax, 20h                 ; the mask for a result that is not exact
        jz      restore_CW              ; the other way round than in _check_range_exit: there a program that masks this exception does not hear of it
        fstsw   ax
        and     ax, 20h
        jz      restore_CW
        mov     eax, ERR_INEXACT
        call    _startOneArgErrorHandling
        pop     edx
        ret
restore_CW:
        fldcw   word ptr [esp]
CW_is_restored:
        pop     edx
        ret
_math_exit endp

; The result can be too large
_check_overflow_exit proc
        sub     esp, 8
        fst     qword ptr [esp]
        mov     eax, dword ptr [esp + 4]
        add     esp, 8
        and     eax, 7ff00000h
        jmp     _check_overflow_start
_check_overflow_exit endp

; ... or too small
_check_range_exit proc
        sub     esp, 8
        fst     qword ptr [esp]
        mov     eax, dword ptr [esp + 4]
        add     esp, 8
        and     eax, 7ff00000h
        jz      haveunderflow
_check_overflow_start::
        cmp     eax, 7ff00000h
        je      haveoverflow
        mov     ax, word ptr [esp]
        cmp     ax, CW_DEFAULT
        je      CW_is_restored
        and     ax, 20h
        jnz     restore_CW
        fstsw   ax
        and     ax, 20h
        jz      restore_CW
        mov     eax, ERR_INEXACT
have_error:
        cmp     edx, OP_POW
        je      have_error_in_pow
        call    _startOneArgErrorHandling
        pop     edx
        ret
have_error_in_pow:
        call    _startTwoArgErrorHandling
        pop     edx
        ret
restore_CW:
        fldcw   word ptr [esp]
CW_is_restored:
        pop     edx
        ret
haveunderflow:
        fld     IeeeAdjU
        fxch    st(1)
        fscale                          ; times 2 to the power 1536
        fstp    st(1)
        fld     st
        fabs
        fcomp   DblMin
        fstsw   ax
        sahf
        mov     eax, ERR_UNDERFLOW
        jae     have_error
        fmul    _zero                   ; too small even so
        jmp     have_error
haveoverflow:
        fld     IeeeAdjO
        fxch    st(1)
        fscale
        fstp    st(1)
        fld     st
        fabs
        fcomp   DblMax
        fstsw   ax
        sahf
        mov     eax, ERR_OVERFLOW
        jbe     have_error
        fmul    _infinity               ; too large even so
        jmp     have_error
_check_range_exit endp
        end
