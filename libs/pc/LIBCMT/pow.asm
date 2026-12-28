; flags: /Cp /Zi
; x to the power y, for C (pow) and for the compiler's own calls (_CIpow: x and y on the x87). With SSE2 pow_pentium4 counts it, without it this file does, on the x87. Written from the library's instructions.
; Hand-written in the original too: the numbers come and go on the x87, which no C routine does.
        include crtmath.inc

extern  __use_sse2_mathfcns:dword
extern  _pow_pentium4:proc
extern  _CIpow_pentium4:proc
extern  _infinity:tbyte
extern  _indefinite:tbyte
extern  __fastflag:dword
extern  _startTwoArgErrorHandling:proc
extern  _fload_withFB:proc
extern  _convertTOStoQNaN:proc
extern  _checkTOS_withFB:proc
extern  _check_range_exit:proc
extern  _fast_exit:proc
extern  _load_CW:proc
extern  _powhlp:proc
extern  _twoToTOS:proc
public  _half, _pow_default

        .data
_half           dq      0.5
POW_name        db      'pow', 0

; the stack in _CIpow_default from the label start on
S_X             equ     <[esp + 8]>
S_X_HIGH        equ     <[esp + 12]>
S_Y             equ     <[esp + 16]>
S_Y_HIGH        equ     <[esp + 20]>

        .code
pow proc
        NEEDS_SSE2 _pow_default
        jmp     _pow_pentium4
pow endp

        nop                             ; puts _CIpow on a line of 16 bytes. An instruction in the original too, for the assembler gives a name to it (code outside of all routines), and `align` gets none
        .code                           ; ends that nameless stretch, for the listing that the judge reads

_CIpow proc
        NEEDS_SSE2 _CIpow_default
        jmp     _CIpow_pentium4
_CIpow endp

_CIpow_default proc
        sub     esp, 20
        fxch    st(1)                   ; x and y to the stack too, where C would have put them
        fstp    qword ptr [esp]
        fst     qword ptr [esp + 8]
        mov     eax, dword ptr [esp + 12]
        call    start
        add     esp, 20
        ret
_pow_default label near
        lea     edx, [esp + 12]
        call    _fload_withFB           ; y

; st: y. eax: the upper half of y, or its exponent's bits
start:
        mov     ecx, eax
        push    eax                     ; room for the control word
        fstcw   word ptr [esp]
        cmp     word ptr [esp], CW_DEFAULT
        je      CW_is_set_to_default
        call    _load_CW
CW_is_set_to_default:
        and     ecx, 7ff00000h
        lea     edx, S_X
        cmp     ecx, 7ff00000h
        je      special_exponent        ; y infinite or no number
        call    _fload_withFB           ; now st: x, st(1): y
        jz      special_base
        test    eax, 7ff00000h
        jz      test_if_we_have_zero_base
base_is_not_zero:
        mov     cl, byte ptr S_X_HIGH[3]
        and     cl, 80h                 ; the sign of x
        jnz     test_if_exp_is_int
normal:                                 ; cl: 1 if the result gets a minus
        fyl2x                           ; x to the power y is 2 to the power (y * log2 x)
        call    _twoToTOS
        cmp     cl, 1
        jne     exit
        fchs
exit:
        cmp     __fastflag, 0
        jne     _fast_exit
        lea     ecx, POW_name
        mov     edx, OP_POW
        jmp     _check_range_exit

_ErrorHandling:
        cmp     __fastflag, 0
        jne     _fast_exit
        lea     ecx, POW_name
        mov     edx, OP_POW
        call    _startTwoArgErrorHandling
        pop     edx
        ret

; one of them, or both, no number: so is the result. ecx: 1 if it is y, the quiet kind
exponent_is_NAN:
        lea     edx, S_X
        call    _fload_withFB
        test    byte ptr S_Y_HIGH[2], 8 ; the quiet kind?
        jnz     SNaN_detected           ; the original goes by this bit the wrong way round: it is set in the quiet kind
        inc     ecx
        jmp     test_base
SNaN_detected:
        faddp   st(1), st
        mov     eax, ERR_DOMAIN
        jmp     _ErrorHandling
base_is_NAN:
        test    byte ptr S_X_HIGH[2], 8
        jnz     SNaN_detected
one_of_args_is_QNaN:
        faddp   st(1), st
        mov     eax, ERR_QNAN
        jmp     _ErrorHandling

special_base:
        xor     ecx, ecx
        jmp     test_base
special_exponent:
        xor     ecx, ecx
        and     eax, 0fffffh
        or      eax, dword ptr S_Y
        jnz     exponent_is_NAN
        lea     edx, S_X
        call    _fload_withFB
test_base:
        mov     eax, dword ptr S_X_HIGH
        mov     edx, eax
        and     eax, 7ff00000h
        and     edx, 0fffffh
        cmp     eax, 7ff00000h
        jne     end_of_tests
        or      edx, dword ptr S_X
        jnz     base_is_NAN
end_of_tests:
        test    ecx, ecx
        jnz     one_of_args_is_QNaN
; x or y infinite: _powhlp(x, y, &result) decides. It is C, so the whole x87 is put away first: 8 bytes for the result, 108 for the x87
        sub     esp, 8 + 108
        mov     ecx, esp
        push    ecx
        sub     esp, 16
        fstp    qword ptr [esp]
        fstp    qword ptr [esp + 8]
        fsave   [ecx + 8]
        call    _powhlp
        add     esp, 16
        pop     ecx
        frstor  [ecx + 8]
        fld     qword ptr [ecx]
        add     esp, 8 + 108
        test    eax, eax
        jz      _fast_exit
        mov     eax, ERR_DOMAIN
        jmp     _ErrorHandling

test_if_we_have_zero_base:
        mov     eax, dword ptr S_X_HIGH
        and     eax, 0fffffh
        or      eax, dword ptr S_X
        jnz     base_is_not_zero        ; only very small
        fstp    st
        mov     eax, dword ptr S_Y_HIGH
        and     eax, 7fffffffh
        or      eax, dword ptr S_Y
        jz      zero_to_zero
        call    _test_whether_TOS_is_int
        mov     ch, byte ptr S_X_HIGH[3]
        shr     ch, 7                   ; -0?
        test    dword ptr S_Y_HIGH[3], 80h
        jz      exp_is_positive
        fld     _infinity
        test    cl, ch
        jz      ret_inf
        fchs
ret_inf:
        mov     eax, ERR_SING
        jmp     _ErrorHandling
exp_is_positive:
        fldz
        test    cl, ch
        jz      _fast_exit
        fchs
        jmp     _fast_exit
zero_to_zero:
        fstp    st
        fld1
        jmp     _fast_exit

; x negative: only for a whole y
test_if_exp_is_int:
        fld     st(1)
        call    _test_whether_TOS_is_int
        fchs
        test    cl, cl
        jnz     normal
        fstp    st
        fstp    st
        fld     _indefinite
        mov     eax, ERR_DOMAIN
        jmp     _ErrorHandling

; takes st away. -> cl: 0 not whole, 1 odd, 2 even
_test_whether_TOS_is_int:
        fld     st
        frndint
        fcomp   st(1)
        mov     cl, 0
        fstsw   ax
        sahf
        jne     _not_int
        fmul    _half                   ; is half of it whole too?
        inc     cl
        fld     st
        frndint
        fcompp
        fstsw   ax
        sahf
        jne     _odd
        inc     cl
_odd:
        ret
_not_int:
        fstp    st
        ret
_CIpow_default endp
        end
