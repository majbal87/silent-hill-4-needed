; flags: /Cp /Zi
; Chooses by the kind of the numbers (ordinary, zero, none, infinite) which part of a function counts, and holds the small endings that the functions share. Written from the library's instructions.
; Hand-written in the original too: the numbers come and go on the x87, and several entries lie in one stretch of code. In this program nothing calls it: pow, acos and asin only take the numbers in its data.
        include crtmath.inc
        include fpframe.inc

public  _indefinite, _piby2
public  _rttospopde, _rttospop, _rtnospop, _rttosnpop, _rtnospopde, _rtzeropop, _rtzeronpop, _rtonepop, _rtonenpop
public  _tosnan1, _nosnan2, _tosnan2, _nan2, _rtindfpop, _rtindfnpop, _rttosnpopde, _rtchsifneg

        .data
_indefinite     dt      0ffffc000000000000000r  ; no number: what the x87 itself gives for 0 / 0
_piby2          dt      3fffc90fdaa22168c235r   ; pi / 2
One             dq      1.0
; What fxam says, as a number of four bits (from the top: C2, C1, which is the sign, C0, C3) -> the place of the entry in the function's table: 0 ordinary, 4 zero (and too small to have all its bits),
; 8 no number, 12 infinite
XAMtoTagTab     db      8, 4, 8, 8,  8, 4, 8, 8,  0, 4, 12, 8,  0, 4, 12, 8

; Sets the control word for the function whose table is at edx: 64 bits, to the nearest, no exceptions. For the square root 53 bits, rounded as the caller wants, so that the x87 itself rounds the result
SET_CONTROL_WORD macro
        cmp     byte ptr [edx].FUNCTAB.number, OP_SQRT
        jne     cwdefault
        mov     bx, word ptr CALLER_CW
        or      bh, 2
        and     bh, 0feh
        mov     bl, 3fh
        jmp     setcw
cwdefault:
        mov     bx, 133fh
setcw:
        mov     word ptr OUR_CW, bx
        fldcw   word ptr OUR_CW
        endm

; reg: the upper byte of the status word -> al: the place in the table; the sign bit stays in reg (as bit 2, all others will be cleared)
TAG macro reg
        shl     reg, 1
        sar     reg, 1
        rol     reg, 1
        mov     al, reg
        and     al, 0fh
        xlat
        endm

        .code
; edx: the table of a function with one number, st: the number. Goes on where the table says; then cl: 0 or not 0, the sign
_trandisp1 proc
        SET_CONTROL_WORD
        mov     ebx, offset XAMtoTagTab
        fxam
        mov     dword ptr FUNCTION, edx
        fstsw   word ptr STATUS
        mov     byte ptr ERROR_KIND, 0
        fwait
        mov     cl, byte ptr STATUS_HIGH
        TAG     cl
        movsx   eax, al
        and     ecx, 404h
        mov     ebx, edx
        add     ebx, eax
        add     ebx, FUNCTAB.to_normal
        jmp     dword ptr [ebx]
_trandisp1 endp

; the same with two numbers, x in st(1) and y in st; the table then has 16 entries, four for y in each of the four for x. ch: the sign of x, cl: of y
_trandisp2 proc
        SET_CONTROL_WORD
        mov     ebx, offset XAMtoTagTab
        fxam
        mov     dword ptr FUNCTION, edx
        fstsw   word ptr STATUS
        mov     byte ptr ERROR_KIND, 0
        fxch    st(1)
        mov     cl, byte ptr STATUS_HIGH
        fxam
        fstsw   word ptr STATUS
        fxch    st(1)
        mov     ch, byte ptr STATUS_HIGH
        TAG     ch
        mov     ah, al
        TAG     cl
        shl     ah, 1
        shl     ah, 1
        or      al, ah
        movsx   eax, al
        and     ecx, 404h
        mov     ebx, edx
        add     ebx, eax
        add     ebx, FUNCTAB.to_normal
        jmp     dword ptr [ebx]
_trandisp2 endp

; The endings. In the names of the library: "rt" what comes back, "tos" the number on top or "nos" the one below it, "pop" two numbers lie there, "npop" only one, "de" with a domain error
_rttospopde label near
        call    _rttosnpopde
_rttospop label near
        fxch    st(1)
_rtnospop label near
        fstp    st
_rttosnpop label near
        ret

_rtnospopde label near
        call    _rttosnpopde
        jmp     _rtnospop

_rtzeropop label near
        fstp    st
_rtzeronpop label near
        fstp    st
        fldz
        ret

_rtonepop label near
        fstp    st
_rtonenpop label near
        fstp    st
        fld1
        ret

; one number, and it is none
_tosnan1 label near
        fstp    tbyte ptr LDOUBLE
        fld     tbyte ptr LDOUBLE
        test    byte ptr LDOUBLE_QUIET, 40h
        jz      _tossnan1
        mov     byte ptr ERROR_KIND, ERR_QNAN
        ret
_tossnan1:
        mov     byte ptr ERROR_KIND, ERR_DOMAIN
        fadd    One                             ; makes it the quiet kind
        ret

; two numbers, the one below or the one on top is none
_nosnan2 label near
        fxch    st(1)
_tosnan2 label near
        fstp    tbyte ptr LDOUBLE
        fld     tbyte ptr LDOUBLE
        test    byte ptr LDOUBLE_QUIET, 40h
        jz      _tossnan2
        mov     byte ptr ERROR_KIND, ERR_QNAN
        jmp     _tosnan2ret
_tossnan2:
        mov     byte ptr ERROR_KIND, ERR_DOMAIN
_tosnan2ret:
        faddp   st(1), st
        ret

; both are none
_nan2 label near
        fstp    tbyte ptr LDOUBLE
        fld     tbyte ptr LDOUBLE
        test    byte ptr LDOUBLE_QUIET, 40h
        jz      _snan2
        fxch    st(1)
        fstp    tbyte ptr LDOUBLE
        fld     tbyte ptr LDOUBLE
        test    byte ptr LDOUBLE_QUIET, 40h
        jz      _snan2
        mov     byte ptr ERROR_KIND, ERR_QNAN
        jmp     _nan2ret
_snan2:
        mov     byte ptr ERROR_KIND, ERR_DOMAIN
_nan2ret:
        faddp   st(1), st
        ret

; no result: "indefinite"
_rtindfpop label near
        fstp    st
_rtindfnpop label near
        fstp    st
        fld     _indefinite
        cmp     byte ptr ERROR_KIND, 0          ; an error is noted already?
        jg      retj
_rttosnpopde label near
        mov     byte ptr ERROR_KIND, ERR_DOMAIN
retj:
        or      cl, cl
        ret

_rtchsifneg label near
        or      cl, cl
        jz      chsifnegret
        fchs
chsifnegret:
        ret
        end
