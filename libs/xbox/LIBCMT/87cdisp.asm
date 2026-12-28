; Chooses by the kind of the number (ordinary, zero, no number, infinite) which part of a function calculates, and the small endings that the
; functions share. 87cintr.asm calls _trandisp1 or _trandisp2; these jump to a routine of the function's table (fpframe.inc), which returns
; to 87cintr.asm, often by way of one of the _rt... pieces below.
; Names: rt: return. tos: the top of the x87, st. pop: take a number off. indf: the indefinite NaN. tosnan: the top of the x87 is a NaN.
; Written from the program's instructions; the published source does not have it. Most likely hand-written in the original as well: the numbers
; come and go on the x87, which no C routine does.
; The names of the labels are ours, those of the routines come from patterns in Ghidra or are ours (see places.tsv).
LINE4   equ     1
        include runtime.inc
        include fpframe.inc
public  _indefinite
public  _trandisp1
public  _trandisp2
public  _rttospop
public  _rttospop1
public  _rttospopindef
public  _rtzeropop
public  _rtonepop2
public  _rtonepop
public  _tosnan1
public  _nosnan2
public  _tosnan2
public  _rtindfpop2
public  _rtindfpop
public  _rttosnpop
public  _rtchsifneg

        .data
_indefinite     dt      0ffffc000000000000000r
                dt      3fffc90fdaa22168c235r   ; pi / 2. Not used in this program
one87           dq      1.0
kinds           db      8, 4, 8, 8, 8, 4, 8, 8, 0, 4, 12, 8, 0, 4, 12, 8        ; what fxam says -> place in the function's table: 0 ordinary, 4 zero, 8 no number (NaN), 12 infinite

        CODESEG
; One number: st. In: edx the table of the function, ebp the frame. To the body: cl the sign of st (0 or 4)
_trandisp1 proc
        cmp     byte ptr [edx + 0eh], 5 ; _FpCodeSquareRoot: with 53 bits, and rounded as the caller wants
        jne     short d1_64
        mov     bx, word ptr FCW
        or      bh, 2
        and     bh, -2
        mov     bl, 3fh
        jmp     short d1_go
d1_64::
        mov     bx, 133fh               ; round to the nearest, 64 bits, no exceptions
d1_go::
        mov     word ptr OURCW, bx
        fldcw   word ptr OURCW
        mov     ebx, offset kinds
        fxam                            ; what kind of number is it?
        mov     dword ptr DESCR, edx
        fstsw   word ptr FSW
        mov     byte ptr ERRTYPE, 0
        fwait
        mov     cl, byte ptr FSWH
        shl     cl, 1                   ; the sign bit stays in cl, the kind goes to the lower bits
        sar     cl, 1
        rol     cl, 1
        mov     al, cl
        and     al, 0fh
        xlat                            ; kind to place in the table
        movsx   eax, al
        and     ecx, 404h
        mov     ebx, edx
        add     ebx, eax
        add     ebx, 10h
        jmp     dword ptr [ebx]
_trandisp1 endp

; Two numbers: st and st(1). The table then has 16 places, four for each kind of st(1). To the body: cl the sign of st, ch that of st(1)
_trandisp2 proc
        cmp     byte ptr [edx + 0eh], 5
        jne     short d2_64
        mov     bx, word ptr FCW
        or      bh, 2
        and     bh, -2
        mov     bl, 3fh
        jmp     short d2_go
d2_64::
        mov     bx, 133fh
d2_go::
        mov     word ptr OURCW, bx
        fldcw   word ptr OURCW
        mov     ebx, offset kinds
        fxam
        mov     dword ptr DESCR, edx
        fstsw   word ptr FSW
        mov     byte ptr ERRTYPE, 0
        fxch    st(1)
        mov     cl, byte ptr FSWH
        fxam
        fstsw   word ptr FSW
        fxch    st(1)
        mov     ch, byte ptr FSWH
        shl     ch, 1
        sar     ch, 1
        rol     ch, 1
        mov     al, ch
        and     al, 0fh
        xlat
        mov     ah, al
        shl     cl, 1
        sar     cl, 1
        rol     cl, 1
        mov     al, cl
        and     al, 0fh
        xlat
        shl     ah, 1
        shl     ah, 1
        or      al, ah
        movsx   eax, al
        and     ecx, 404h
        mov     ebx, edx
        add     ebx, eax
        add     ebx, 10h
        jmp     dword ptr [ebx]
        call    _rttosnpop              ; never reached
_trandisp2 endp

; The result is st: take st(1) off. _rttospop1: the argument itself is the result
_rttospop proc
        fxch    st(1)
pop1::
        fstp    st
_rttospop1::
        ret
; the result is st(1), and the argument was not allowed (_DOMAIN)
_rttospopindef::
        call    _rttosnpop
        jmp     short pop1
        fstp    st                      ; never reached
_rttospop endp

; 0 in place of st; the next ones 1 in place of st and st(1), and 1 in place of st
_rtzeropop proc
        fstp    st
        fldz
        ret
_rtonepop2::
        fstp    st
_rtzeropop endp

_rtonepop proc
        fstp    st
        fld1
        ret
; st is a NaN: a quiet one is the result (7), of the other kind a quiet one is made (1, _DOMAIN)
_tosnan1::
        fstp    tbyte ptr LDOUBLE
        fld     tbyte ptr LDOUBLE
        test    byte ptr QUIET, 40h
        je      short sig1
        mov     byte ptr ERRTYPE, 7
        ret
sig1::
        mov     byte ptr ERRTYPE, 1
        fadd    qword ptr [one87]       ; makes it a quiet one
        ret
; the same for two numbers: _nosnan2 looks only at st(1), _tosnan2 at both. The sum of the two is the result: a NaN
_nosnan2::
        fxch    st(1)
        fstp    tbyte ptr LDOUBLE
        fld     tbyte ptr LDOUBLE
        test    byte ptr QUIET, 40h
        je      short sig2
        mov     byte ptr ERRTYPE, 7
        jmp     short add2
sig2::
        mov     byte ptr ERRTYPE, 1
add2::
        faddp   st(1), st
        ret
_tosnan2::
        fstp    tbyte ptr LDOUBLE
        fld     tbyte ptr LDOUBLE
        test    byte ptr QUIET, 40h
        je      short sig3
        fxch    st(1)
        fstp    tbyte ptr LDOUBLE
        fld     tbyte ptr LDOUBLE
        test    byte ptr QUIET, 40h
        je      short sig3
        mov     byte ptr ERRTYPE, 7
        jmp     short add3
sig3::
        mov     byte ptr ERRTYPE, 1
add3::
        faddp   st(1), st
        ret
_rtonepop endp

; `No such number` in place of st and st(1), or of st: _DOMAIN, unless a kind of error is set already
_rtindfpop2 proc
        fstp    st
_rtindfpop2 endp

_rtindfpop proc
        fstp    st
        fld     tbyte ptr [_indefinite]
        cmp     byte ptr ERRTYPE, 0
        jg      short signs
_rtindfpop endp

_rttosnpop proc
        mov     byte ptr ERRTYPE, 1
signs::
        or      cl, cl
        ret
_rttosnpop endp

; Turns the sign round if cl says that the argument was negative
_rtchsifneg proc
        or      cl, cl
        je      short cs_done
        fchs
cs_done::
        ret
_rtchsifneg endp
        end
