; flags: /Cp /Zi
; The bodies of exp, log, log10 and pow for the calls through a table (see 87disp.asm), one stretch of code with many entries. Written from the library's instructions.
; Hand-written in the original too: the numbers come and go on the x87, which no C routine does. In this program nothing calls it: pow only takes _infinity from its data.
; cl and ch: 0 or not 0, the signs of the numbers (of y and of x where there are two). edx: free. "for..." in a label: for which kind of number the function's table leads there
        include crtmath.inc
        include fpframe.inc

extern  _adjust_fdiv:dword
extern  _rtindfpop:near
extern  _rtindfnpop:near
extern  _rtnospop:near
extern  _rtonepop:near
extern  _rtonenpop:near
extern  _rttospop:near
extern  _rttosnpop:near
extern  _rttosnpopde:near
extern  _rtzeronpop:near
extern  _tosnan1:near
extern  _tosnan2:near
extern  _nosnan2:near
extern  _nan2:near
extern  _powhlp:near
extern  _safe_fdivr:near
public  _infinity, _minfinity, _logemax, _OP_EXPjmptab
public  _fFEXP, _rtinfpopse, _rtinfnpopse, _fFLN, _rtinfpop, _rtinfnpop, _ffexpm1

        .data
_infinity       dt      7fff8000000000000000r
_minfinity      dt      0ffff8000000000000000r
_logemax        dt      400db1716685b9d7a7dcr   ; 22712.70: the number below times the natural logarithm of 2: e to a power beyond that is too large for 80 bits
_log2max        dt      400dffff000000000000r   ; 32767.5: 2 to a power beyond that is
_smallarg       dt      3ffd95f619980c4336f7r   ; 1 - the square root of 1/2
_half           dq      0.5
_OP_EXPjmptab   FUNCTAB <3, 'exp', 1, OP_EXP, 0, fFEXP, _rtonenpop, _tosnan1, _rtforexpinf>

        .code
; pow for ordinary numbers: st(1) is x, st is y
fFYTOX:
        mov     byte ptr ERROR_KIND, LOOK_SMALL
        or      ch, ch
        jnz     negYTOX
        fxch    st(1)
fFXTOY:
        fyl2x                                   ; x to the power y is 2 to the power (y * log2 x)
        jmp     fF2X

; exp for an ordinary number
_fFEXP label near
fFEXP:
        mov     byte ptr ERROR_KIND, LOOK_SMALL
        xor     ch, ch
        fldl2e
        fmulp   st(1), st                       ; e to the power x is 2 to the power (x * log2 e)
; 2 to the power st; ch not 0: with a minus
fF2X:
        call    _ffexpm1
        fld1                                    ; 2 to the power of the rest, minus 1, has come back
        faddp   st(1), st
        test    byte ptr STATUS_HIGH, 1         ; was the rest below 0?
        jz      ExpNoInvert
        fld1
        cmp     _adjust_fdiv, 1                 ; a Pentium that divides wrongly?
        je      badP5_fdivr
        fdivrp  st(1), st
        jmp     fdivr_done
badP5_fdivr:
        call    _safe_fdivr
fdivr_done:
ExpNoInvert:
        test    dl, 40h                         ; the whole part is 0
        jnz     ExpScaled
        fscale
ExpScaled:
        or      ch, ch
        jz      expret
        fchs
expret:
        jmp     _rttospop

; x negative: allowed for a whole y only
negYTOX:
        call    _isintTOS
        or      eax, eax
        jz      negYTOXerror
        xor     ch, ch
        cmp     eax, 2
        je      evenexp
        not     ch
evenexp:
        fxch    st(1)
        fabs
        jmp     fFXTOY

_rtfor0to0:
        jmp     _rtonepop

negYTOXerror:
c_0to0:
Yl2XArgNegative:
        jmp     _rtindfpop

_rtinfpopse label near
        fstp    st
_rtinfnpopse label near
        fstp    st
        fld     _infinity
        mov     byte ptr ERROR_KIND, ERR_SING
        ret

; the natural logarithm, looking at the number itself
_fFLN label near
fFLN:
        fldln2
        fxch    st(1)
        ftst
        fstsw   word ptr STATUS
        fwait
        test    byte ptr STATUS_HIGH, 41h       ; zero or less, or none?
        jnz     Yl2XArgNegative
        fyl2x
        ret

_rtforln0:
        mov     byte ptr ERROR_KIND, ERR_SING
        fstp    st
        fld     _minfinity
        ret

_rtforloginf:
        or      cl, cl
        jnz     tranindfnpop
        ret

; the logarithms again, for a sign that is known
fFLOGm:
        fldlg2
        jmp     fFYL2Xm
fFLNm:
        fldln2
fFYL2Xm:
        fxch    st(1)
        or      cl, cl
        jnz     Yl2XArgNegative
        fyl2x
        ret

_rtforyto0:
        jmp     _rtonepop

; 0 to the power y: with a minus if x is -0 and y odd
_rtfor0tox:
        call    _isintTOS
        fstp    st
        fstp    st
        or      cl, cl
        jnz     _rtfor0toneg
        fldz
        cmp     eax, 1
        jne     zerotoxdone
        or      ch, ch
        jz      zerotoxdone
        fchs
zerotoxdone:
        ret
_rtfor0toneg:
        mov     byte ptr ERROR_KIND, ERR_SING
        fld     _infinity
        cmp     eax, 1
        jne     zerotoxdone
        or      ch, ch
        jz      zerotoxdone
        fchs
        jmp     zerotoxdone

tranzeropop:
        fstp    st
tranzeronpop:
        jmp     _rtzeronpop
tranindfpop:
        fstp    st
tranindfnpop:
        jmp     _rtindfnpop

; _ffexpm1 comes here with a power that is far too large, up or down, and does not go back
ExpArgOutOfRange:
        pop     eax
        ftst
        fstsw   word ptr STATUS
        fwait
        test    byte ptr STATUS_HIGH, 1
        jnz     zeronpopue
        fstp    st
        fld     _infinity
        or      ch, ch
        jz      _expbigret
        fchs
_expbigret:
        ret
zeronpopue:
        mov     byte ptr ERROR_KIND, ERR_UNDERFLOW
        jmp     _rtzeronpop

_rtinfpop label near
        fstp    st
_rtinfnpop label near
        fstp    st
        fld     _infinity
setOVERFLOW:
        mov     byte ptr ERROR_KIND, ERR_OVERFLOW
        ret

; e to the power infinite
_rtforexpinf:
        or      cl, cl
        jnz     tranzeronpop
        fstp    st
        fld     _infinity
        ret

; st -> st: 2 to the power |rest| minus 1, st(1): the whole part. dl, 40h: that is 0. The status word tells the sign of the rest
_ffexpm1 label near
        fld     st
        fabs
        fld     _log2max
        fcompp
        fstsw   word ptr STATUS
        fwait
        test    byte ptr STATUS_HIGH, 41h
        jnz     ExpArgOutOfRange
        fld     st
        frndint
        ftst
        fstsw   word ptr STATUS
        fwait
        mov     dl, byte ptr STATUS_HIGH
        fxch    st(1)
        fsub    st, st(1)
        ftst
        fstsw   word ptr STATUS
        fabs
        f2xm1
        ret

; is st a whole number? -> eax: 0 no, 1 odd, 2 even
_isintTOS:
        fld     st
        frndint
        fcomp   st(1)
        fstsw   ax
        sahf
        jne     notanint
        fld     st
        fmul    _half
        fld     st
        frndint
        fcompp
        fstsw   ax
        sahf
        je      evenint
        mov     eax, 1
_isintTOSret:
        ret
notanint:
        mov     eax, 0
        jmp     _isintTOSret
evenint:
        mov     eax, 2
        jmp     _isintTOSret

; x or y infinite: _powhlp decides. It is C, so the whole x87 is put away first: 8 bytes for its result, 108 for the x87
_usepowhlp:
        push    esi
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
        jz      noerror
        jmp     _rttosnpopde
noerror:
        ret
        end
