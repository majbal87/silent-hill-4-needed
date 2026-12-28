; x to the power y, for C (pow) and for the compiler's own calls (_CIpow: x and y on the x87).
; Written from the program's instructions; the published source does not have it. Most likely hand-written in the original as well: the numbers come
; and go on the x87, which no C routine does. The PC's libcmt.lib has a member of this name, and its record says that the assembler made it. The names
; of the labels are ours, those of the routines come from patterns in Ghidra or are ours (see places.tsv).
LINE4   equ     1
        include runtime.inc
extern  _load_CW:proc
extern  _fload_withFB:proc
extern  _twoToTOS:proc
extern  _fast_exit:near
extern  _check_range_exit:near
extern  _startTwoArgErrorHandling:proc
extern  _powhlp:proc
extern  __fastflag:dword
extern  _infinity:tbyte
extern  _indefinite:tbyte
; _pow_default and _CIpow_default put x and y on the x87 and on the stack; _powstart does the rest: the special numbers first, then 2 to the power (y
; * log2 x). Inside _powstart: [esp] the caller's control word, [esp + 4] the return address, [esp + 8] x and [esp + 10h] y as doubles; once x is
; loaded, st is x and st(1) is y.
; 27Fh is the control word that a program normally has. edx 1Dh is _FpCodePow (fpieee.h). eax for an error is what math.h calls _DOMAIN (1), _SING
; (2); 7: an argument was no number (a NaN) already

        .data
half            dq      0.5
pow_name        db      'pow', 0

        CODESEG
; Two jumps in front, each on a line of 4
pow proc
        jmp     short _pow_default
pow endp

        align   4
_CIpow proc
        jmp     short _CIpow_default
_CIpow_default::
        sub     esp, 14h
        fxch    st(1)                   ; x and y to the stack too
        fstp    qword ptr [esp]
        fst     qword ptr [esp + 8]
        mov     eax, dword ptr [esp + 0ch] ; the upper half of y
        call    _powstart
        add     esp, 14h
        ret
_pow_default::
        lea     edx, [esp + 0ch]        ; where y stands
        call    _fload_withFB
_CIpow endp

; In: st y, eax the upper half of y (or at least its exponent)
_powstart proc
        mov     ecx, eax
        push    eax                     ; room for the control word
        fstcw   word ptr [esp]
        cmp     word ptr [esp], 27fh
        je      short cw_right
        call    _load_CW
cw_right::
        and     ecx, 7ff00000h
        lea     edx, [esp + 8]
        cmp     ecx, 7ff00000h          ; y infinite or no number?
        je      y_special
        call    _fload_withFB
        je      x_special               ; x infinite or no number
        test    eax, 7ff00000h          ; x zero or very small?
        je      x_small
x_ordinary::
        mov     cl, byte ptr [esp + 0fh] ; the sign of x
        and     cl, -80h
        jne     x_negative
count::
        fyl2x                           ; x to the power y is 2 to the power (y * log2 x)
        call    _twoToTOS
        cmp     cl, 1                   ; x negative and y odd
        jne     short positive
        fchs
positive::
        cmp     dword ptr [__fastflag], 0
        jne     _fast_exit
        lea     ecx, [pow_name]
        mov     edx, 1dh
        jmp     _check_range_exit
error::
        cmp     dword ptr [__fastflag], 0
        jne     _fast_exit
        lea     ecx, [pow_name]
        mov     edx, 1dh
        call    _startTwoArgErrorHandling
        pop     edx
        ret
; y is no number
y_none::
        lea     edx, [esp + 8]
        call    _fload_withFB
        test    byte ptr [esp + 16h], 8
        jne     short signal
        inc     ecx
        jmp     short look_at_x
; a signalling one is among them: _DOMAIN
signal::
        faddp   st(1), st
        mov     eax, 1
        jmp     short error
x_none::
        test    byte ptr [esp + 0eh], 8
        jne     short signal
; only quiet ones: the sum of the two is the result, a NaN
quiet::
        faddp   st(1), st
        mov     eax, 7
        jmp     short error
x_special::
        xor     ecx, ecx
        jmp     short look_at_x
y_special::
        xor     ecx, ecx
        and     eax, 0fffffh
        or      eax, dword ptr [esp + 10h]
        jne     short y_none
        lea     edx, [esp + 8]
        call    _fload_withFB
look_at_x::
        mov     eax, dword ptr [esp + 0ch]
        mov     edx, eax
        and     eax, 7ff00000h
        and     edx, 0fffffh
        cmp     eax, 7ff00000h
        jne     short no_signal
        or      edx, dword ptr [esp + 8]
        jne     short x_none
no_signal::
        test    ecx, ecx
        jne     short quiet
        sub     esp, 74h                ; let _powhlp decide; it is C, so the x87 is stored first
        mov     ecx, esp
        push    ecx
        sub     esp, 10h
        fstp    qword ptr [esp]
        fstp    qword ptr [esp + 8]
        fsave   [ecx + 8]
        call    _powhlp
        add     esp, 10h
        pop     ecx
        frstor  [ecx + 8]
        fld     qword ptr [ecx]
        add     esp, 74h
        test    eax, eax
        je      _fast_exit
        mov     eax, 1
        jmp     error
x_small::
        mov     eax, dword ptr [esp + 0ch]
        and     eax, 0fffffh            ; x = 0?
        or      eax, dword ptr [esp + 8]
        jne     x_ordinary
        fstp    st
        mov     eax, dword ptr [esp + 14h]
        and     eax, 7fffffffh
        or      eax, dword ptr [esp + 10h] ; y = 0: the result is 1
        je      short y_zero
        call    _parity
        mov     ch, byte ptr [esp + 0fh]
        shr     ch, 7
        test    dword ptr [esp + 17h], 80h ; y negative: a division by zero
        je      short zero_up
        fld     tbyte ptr [_infinity]
        test    cl, ch
        je      short zero_divide
        fchs
zero_divide::
        mov     eax, 2
        jmp     error
zero_up::
        fldz
        test    cl, ch
        je      _fast_exit
        fchs
        jmp     _fast_exit
y_zero::
        fstp    st
        fld1
        jmp     _fast_exit
x_negative::
        fld     st(1)                   ; only a whole y is allowed
        call    _parity
        fchs
        test    cl, cl
        jne     count
        fstp    st
        fstp    st
        fld     tbyte ptr [_indefinite]
        mov     eax, 1
        jmp     error
_powstart endp

; Is st a whole number, and is it odd? The answer in cl; takes st off
_parity proc
        fld     st
        frndint
        fcomp   st(1)
        mov     cl, 0                   ; cl: 0 not whole, 1 odd, 2 even
        fstsw   ax
        sahf
        jne     short broken
        fmul    qword ptr [half]        ; half of it whole too?
        inc     cl
        fld     st
        frndint
        fcompp
        fstsw   ax
        sahf
        jne     short whole
        inc     cl
whole::
        ret
broken::
        fstp    st
        ret
_parity endp
        end
