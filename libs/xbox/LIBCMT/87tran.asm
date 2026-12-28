; The bodies of exp, log and pow for the calls over a table (_cintrindisp1, _ctrandisp1). In this program only sinh, cosh and tanh use parts of them,
; but the file comes whole. (pow has a body of its own, in pow.asm.) In all bodies: cl the sign of st, ch that of st(1); fpframe.inc has the other
; names.
; Written from the program's instructions; the published source does not have it. Most likely hand-written in the original as well: the numbers come
; and go on the x87, which no C routine does. The PC's libcmt.lib has a member of this name, and its record says that the assembler made it. The names
; of the labels are ours, those of the routines come from patterns in Ghidra or are ours (see places.tsv).
LINE4   equ     1
        include runtime.inc
        include fpframe.inc
extern  _powhlp:proc
extern  _rttospop:near
extern  _rtzeropop:near
extern  _rtonepop2:near
extern  _rtonepop:near
extern  _tosnan1:near
extern  _rtindfpop2:near
extern  _rtindfpop:near
extern  _rttosnpop:near
public  _infinity
public  exptable
public  _twoxm1
public  _rtinfpopse
public  _usepowhlp

        .data
_infinity       dt      7fff8000000000000000r
minusinf        dt      0ffff8000000000000000r
                dt      400db1716685b9d7a7dcr   ; 22712.70: the number below times the natural logarithm of 2. Not used in this program
explimit        dt      400dffff000000000000r   ; 32767.5: 2 to a power beyond that is no long double
                dt      3ffd95f619980c4336f7r   ; 1 - the square root of 1/2. Not used in this program
half            dq      0.5
exptable        db      3, 'exp', 0, 0, 0, 0, 0, 0, 0, 0, 0, 1, 20, 0
                dd      _ffexp, _rtonepop, _tosnan1, _rtinfnpop

        CODESEG
; x to the power y = 2 to the power (y * log2 x). In: st y, st(1) x. ch says at the end whether the sign turns round
_ffpow proc
        mov     byte ptr ERRTYPE, -2
        or      ch, ch                  ; x negative?
        jne     short xneg
        fxch    st(1)
powlog::
        fyl2x
        jmp     short expo
_ffexp::
        mov     byte ptr ERRTYPE, -2
        xor     ch, ch
        fldl2e
        fmulp   st(1), st               ; e to the power x is 2 to the power (x * log2 e)
expo::
        call    _twoxm1
        fld1                            ; f2xm1 gave 2^rest - 1
        faddp   st(1), st
        test    byte ptr FSWH, 1 ; the rest was negative: 1 / it
        je      short no_inverse
        fld1
        fdivrp  st(1), st
no_inverse::
        test    dl, 40h                 ; the whole part is 0
        jne     short no_scale
        fscale
no_scale::
        or      ch, ch
        je      short fp_done
        fchs
fp_done::
        jmp     _rttospop
xneg::
        call    _parity87
        or      eax, eax
        je      short indf2
        xor     ch, ch
        cmp     eax, 2                  ; eax: 0 not whole, 1 odd, 2 even
        je      short poscheck
        not     ch
poscheck::
        fxch    st(1)
        fabs
        jmp     short powlog
_rtonepop_jmp::
        jmp     _rtonepop2
indf2::
        jmp     _rtindfpop2
; x is 0 and y negative: a division by zero
_zeropowneg::
        fstp    st
        fstp    st
        fld     tbyte ptr [_infinity]
        mov     byte ptr ERRTYPE, 2
        ret
; the natural logarithm, for a number whose kind was not looked at
_fflog_any::
        fldln2
        fxch    st(1)
        ftst
        fstsw   word ptr FSW
        fwait
        test    byte ptr FSWH, 41h
        jne     short indf2
        fyl2x
        ret
; the logarithm of 0
_minusinf::
        mov     byte ptr ERRTYPE, 2
        fstp    st
        fld     tbyte ptr [minusinf]
        ret
_signcheck::
        or      cl, cl
        jne     short to_indf
        ret
; the logarithm to the base ten, and the natural one
_fflog10::
        fldlg2
        jmp     short logcommon
_fflog::
        fldln2
logcommon::
        fxch    st(1)
        or      cl, cl
        jne     short indf2
        fyl2x
        ret
one_jmp::
        jmp     _rtonepop2
; x is 0: the result is 0, or infinite if y is negative; with the sign of x if y is odd
_zeroxpow::
        call    _parity87
        fstp    st
        fstp    st
        or      cl, cl
        jne     short zneg
        fldz
        cmp     eax, 1
        jne     short zdone
        or      ch, ch
        je      short zdone
        fchs
zdone::
        ret
zneg::
        mov     byte ptr ERRTYPE, 2
        fld     tbyte ptr [_infinity]
        cmp     eax, 1
        jne     short zdone
        or      ch, ch
        je      short zdone
        fchs
        jmp     short zdone
_pop_zero::
        fstp    st
to_zero::
        jmp     _rtzeropop
_pop_indf::
        fstp    st
to_indf::
        jmp     _rtindfpop
; from _twoxm1: the power is far beyond what a long double holds: infinite, or 0
overunder::
        pop     eax                     ; do not go back to the body
        ftst
        fstsw   word ptr FSW
        fwait
        test    byte ptr FSWH, 1
        jne     short under
        fstp    st
        fld     tbyte ptr [_infinity]
        or      ch, ch
        je      short ovdone
        fchs
ovdone::
        ret
under::
        mov     byte ptr ERRTYPE, 4
        jmp     _rtzeropop
pop_inf::
        fstp    st
_ffpow endp

; Infinite in place of st, and the result was too large (_OVERFLOW). _rtinfnpop: e to an infinite power, 0 or infinite by its sign
_rtinfpopse proc
        fstp    st
        fld     tbyte ptr [_infinity]
        mov     byte ptr ERRTYPE, 3
        ret
_rtinfnpop::
        or      cl, cl
        jne     short to_zero
        fstp    st
        fld     tbyte ptr [_infinity]
        ret
_rtinfpopse endp

; The first half of 2 to the power st. Out: st 2^|rest| - 1, st(1) the whole part; bit 0 of FSWH: the rest was negative; bit 6 of dl: the whole part
; is 0. If the power is far too large or small it does not return to its caller but to the caller's caller (overunder)
_twoxm1 proc
        fld     st
        fabs
        fld     tbyte ptr [explimit]    ; far too large in any case
        fcompp
        fstsw   word ptr FSW
        fwait
        test    byte ptr FSWH, 41h
        jne     short overunder
        fld     st                      ; whole part and rest
        frndint
        ftst
        fstsw   word ptr FSW
        fwait
        mov     dl, byte ptr FSWH
        fxch    st(1)
        fsub    st, st(1)
        ftst
        fstsw   word ptr FSW
        fabs
        f2xm1
        ret
_twoxm1 endp

; Is st a whole number, and is it odd? Out: eax 0 not whole, 1 odd, 2 even; st stays
_parity87 proc
        fld     st
        frndint
        fcomp   st(1)
        fstsw   ax
        sahf
        jne     short not_whole
        fld     st
        fmul    qword ptr [half]
        fld     st
        frndint
        fcompp
        fstsw   ax
        sahf
        je      short is_even
        mov     eax, 1
pdone::
        ret
not_whole::
        mov     eax, 0
        jmp     short pdone
is_even::
        mov     eax, 2
        jmp     short pdone
_parity87 endp

_usepowhlp proc
        push    esi                     ; x and y infinite: _powhlp decides; it is C, so the x87 is stored first
        sub     esp, 74h
        mov     esi, esp
        push    esi
        sub     esp, 8
        fstp    qword ptr [esp]
        sub     esp, 8
        fstp    qword ptr [esp]
        fsave   [esi + 8]
        call    _powhlp
        add     esp, 14h
        frstor  [esi + 8]
        fld     qword ptr [esi]
        add     esp, 74h
        pop     esi
        test    eax, eax
        je      short udone
        jmp     _rttosnpop
udone::
        ret
_usepowhlp endp
        end
