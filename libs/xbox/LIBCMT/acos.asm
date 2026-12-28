; The angle whose cosine is x, for C (acos) and for the compiler's own calls (_CIacos: x on the x87).
; Written from the program's instructions; the published source does not have it. Most likely hand-written in the original as well: the numbers come
; and go on the x87, which no C routine does. The PC's libcmt.lib has a member of this name, and its record says that the assembler made it. The names
; of the labels are ours, those of the routines come from patterns in Ghidra or are ours (see places.tsv).
        include runtime.inc
extern  _checkTOS_withFB:proc
extern  _fload_withFB:proc
extern  _load_CW:proc
extern  _convertTOStoQNaN:proc
extern  _fast_exit:near
extern  _math_exit:near
extern  _startOneArgErrorHandling:proc
extern  __fastflag:dword
extern  _indefinite:tbyte

        .data
acos_name       db      'acos', 0

        CODESEG
; edx 0Dh is _FpCodeAcos (fpieee.h). eax for an error: 1 _DOMAIN; 7: x was no number (a NaN) already
_CIacos proc
        sub     esp, 0ch
        fst     qword ptr [esp]         ; x to the stack too
        call    _checkTOS_withFB        ; eax: the upper half of x if x is special
        call    _acosstart
        add     esp, 0ch
        ret
_CIacos endp

acos proc
        lea     edx, [esp + 4]
        call    _fload_withFB
acos endp

; In: st x, x as a double behind the return address, eax its exponent; zero flag: it is infinite or no number, and eax its upper half
_acosstart proc
        push    edx
        fstcw   word ptr [esp]
        je      short special
        cmp     word ptr [esp], 27fh
        je      short cw_right
        call    _load_CW
cw_right::
        cmp     eax, 3ff00000h          ; is x between -1 and 1?
        jae     short one_or_more
        fld1                            ; atan2(sqrt((1 + x) * (1 - x)), x)
        fadd    st, st(1)
        fld1
        fsub    st, st(2)
        fmulp   st(1), st
        fsqrt
        fxch    st(1)
        fpatan
finish::
        cmp     dword ptr [__fastflag], 0
        jne     _fast_exit
        mov     edx, 0dh
        lea     ecx, [acos_name]
        jmp     _math_exit
one_or_more::
        ja      short outside
        mov     eax, dword ptr [esp + 0ch]
        mov     ecx, eax
        and     eax, 0fffffh
        or      eax, dword ptr [esp + 8]
        jne     short outside
        and     ecx, 80000000h
        fstp    st
        je      short is_one
        fldpi                           ; x = -1
        jmp     short finish
is_one::
        fldz
        jmp     short finish
no_number::
        call    _convertTOStoQNaN
        jmp     short error
special::
        test    eax, 0fffffh
        jne     short no_number
        cmp     dword ptr [esp + 8], 0
        jne     short no_number
outside::
        fstp    st
        fld     tbyte ptr [_indefinite]
        mov     eax, 1
error::
        cmp     dword ptr [__fastflag], 0
        jne     _fast_exit
        mov     edx, 0dh
        lea     ecx, [acos_name]
        call    _startOneArgErrorHandling
        pop     edx
        ret
_acosstart endp
        end
