; flags: /Cp /Zi
; The angle whose cosine is x, for C (acos) and for the compiler's own calls (_CIacos: x on the x87). Written from the library's instructions.
; Hand-written in the original too: the numbers come and go on the x87, which no C routine does.
        include crtmath.inc

extern  _indefinite:tbyte
extern  __fastflag:dword
extern  _piby2:tbyte
extern  _startOneArgErrorHandling:proc
extern  _fload_withFB:proc
extern  _convertTOStoQNaN:proc
extern  _checkTOS_withFB:proc
extern  _math_exit:proc
extern  _fast_exit:proc
extern  _load_CW:proc
public  acos

        .data
_NAME_          db      'acos', 0
                align   8

        .code
_CIacos proc
        sub     esp, 12
        fst     qword ptr [esp]         ; x to the stack too, where C would have put it
        call    _checkTOS_withFB        ; eax: the exponent of x, or its upper half and the zero flag if x is special
        call    start
        add     esp, 12
        ret
acos label near
        lea     edx, [esp + 4]
        call    _fload_withFB
start:                                  ; from here on: x at [esp + 8], after the push
        push    edx                     ; room for the control word
        fstcw   word ptr [esp]
        jz      inf_or_nan
        cmp     word ptr [esp], CW_DEFAULT
        je      CW_is_set_to_default
        call    _load_CW
CW_is_set_to_default:
        cmp     eax, 3ff00000h          ; -1 < x < 1?
        jae     x_huge
        fld1                            ; the angle of the point (x, sqrt((1 + x) * (1 - x)))
        fadd    st, st(1)
        fld1
        fsub    st, st(2)
        fmulp   st(1), st
        fsqrt
        fxch    st(1)
        fpatan
exit:
        cmp     __fastflag, 0
        jne     _fast_exit
        mov     edx, OP_ACOS
        lea     ecx, _NAME_
        jmp     _math_exit
x_huge:
        ja      not_in_range
        mov     eax, dword ptr [esp + 12]
        mov     ecx, eax
        and     eax, 0fffffh            ; exactly 1 or -1?
        or      eax, dword ptr [esp + 8]
        jnz     not_in_range
        and     ecx, 80000000h
        fstp    st
        jz      ret_zero
        fldpi                           ; x = -1
        jmp     exit
ret_zero:
        fldz
        jmp     exit
not_infinity:
        call    _convertTOStoQNaN
        jmp     _Error_handling
inf_or_nan:
        test    eax, 0fffffh
        jnz     not_infinity
        cmp     dword ptr [esp + 8], 0
        jne     not_infinity
not_in_range:
        fstp    st
        fld     _indefinite
        mov     eax, ERR_DOMAIN
_Error_handling:
        cmp     __fastflag, 0
        jne     _fast_exit
        mov     edx, OP_ACOS
        lea     ecx, _NAME_
        call    _startOneArgErrorHandling
        pop     edx
        ret
_CIacos endp
        end
