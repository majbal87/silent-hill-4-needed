; The bodies of sinh, cosh and tanh and their tables (fpframe.inc says what a table holds), for the calls over a table. All three are made of e^x and
; e^-x (_expsub, _exphyp_inv). Written from the program's instructions; the published source does not have it. Most likely hand-written in the
; original as well: the numbers come and go on the x87, which no C routine does. The names of the labels are ours, those of the routines come from
; patterns in Ghidra or are ours (see places.tsv).
LINE4   equ     1
        include runtime.inc
        include fpframe.inc
extern  _twoxm1:near
extern  _rtinfpopse:near
extern  _rttospop:near
extern  _rttospop1:near
extern  _rtonepop:near
extern  _tosnan1:near
extern  _rtchsifneg:near
extern  _infinity:tbyte
public  _sinhtable
public  _coshtable
public  _tanhtable

        .data
tanhlimit       dt      4003987e0c9996699000r   ; 19.06
_sinhtable      db      4, 'sinh', 0, 0, 0, 0, 0, 0, 0, 0, 1, 31, 0
                dd      _ffsinh, _rttospop1, _tosnan1, _rtinfsigned
_coshtable      db      4, 'cosh', 0, 0, 0, 0, 0, 0, 0, 0, 1, 19, 0
                dd      _ffcosh, _rtonepop, _tosnan1, _rtinfpos
_tanhtable      db      4, 'tanh', 0, 0, 0, 0, 0, 0, 0, 0, 1, 33, 0
                dd      _fftanh, _rttospop1, _tosnan1, _rtone87

        CODESEG
_ffsinh proc
        mov     byte ptr ERRTYPE, -1
        call    _expsub
        or      bl, bl
        je      short sinh_over
        call    _exphyp_inv
        fsubp   st(1), st               ; e^x - e^-x, and half of that
        jmp     short halve
_ffsinh endp

_fftanh proc
        fld     st
        fabs                            ; far from 0 it is 1 or -1
        fld     tbyte ptr [tanhlimit]
        fcompp
        fstsw   word ptr FSW
        fwait
        test    byte ptr FSWH, 41h
        jne     short tanh_one
        call    _expsub
        or      bl, bl
        je      short tanh_one
        fld     st
        call    _exphyp_plus
        fxch    st(1)
        call    _exphyp_inv
        fsubp   st(1), st
        fdivrp  st(1), st               ; sinh / cosh
        ret
_ffcosh::
        mov     byte ptr ERRTYPE, -1
        call    _expsub
        or      bl, bl
        je      short cosh_over
        call    _exphyp_plus            ; e^x + e^-x
halve::
        fld1
        fchs
        fxch    st(1)
        fscale
        jmp     _rttospop
_rtinfsigned::
        fstp    st
        fld     tbyte ptr [_infinity]
        jmp     _rtchsifneg
_rtinfpos::
        fstp    st
        fld     tbyte ptr [_infinity]
        ret
_rtdone::
        ret
sinh_over::
        call    _rtinfpopse
to_sign::
        jmp     _rtchsifneg
cosh_over::
        jmp     _rtinfpopse
tanh_one::
        mov     byte ptr ERRTYPE, 8
_rtone87::
        call    _rtonepop
        jmp     short to_sign
_fftanh endp

; In: st the number x. Out: st e^x, or e^x - 1 if x is so small that the whole part of x * log2 e is 0 (that keeps the digits); bl 0: x is much too far
; from 0, on either side; bh 0: 1 was taken off
_expsub proc
        fldl2e                          ; e to the power x is 2 to the power (x * log2 e)
        fmulp   st(1), st
        xor     ebx, ebx
        call    _twoxm1
        not     bl
        test    byte ptr FSWH, 1
        je      short es_pos
        call    _exphyp_inv
        fxch    st(1)
        fstp    st
es_pos::
        test    dl, 40h
        jne     short es_done
        not     bh
        fld1
        faddp   st(1), st
        fscale
es_done::
        jmp     _rttospop
_expsub endp

; e^x + e^-x out of what _expsub gave
_exphyp_plus proc
        call    _exphyp_inv
        faddp   st(1), st
        or      bh, bh
        jne     short hp_done
        fld1
        fadd    st(1), st
        faddp   st(1), st
hp_done::
        ret
_exphyp_plus endp

; Puts e^-x (or e^-x - 1, if bh is 0) on top
_exphyp_inv proc
        fld     st
        fld1
        or      bh, bh
        jne     short hi_go
        fadd    st, st(1)
        fchs
        fxch    st(1)
hi_go::
        fdivrp  st(1), st
        ret
_exphyp_inv endp
        end
