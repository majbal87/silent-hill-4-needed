; The frame around a function that is called over a table: from C (_ctrandisp: the numbers on the stack) or from the compiler's own calls
; (_cintrindisp: on the x87). And what follows at the end (_87exit): does the result fit a double, was it exact, who wants to know?
; Written from the program's instructions; the published source does not have it. Most likely hand-written in the original as well: the numbers come
; and go on the x87, which no C routine does. The names of the labels are ours, those of the routines come from patterns in Ghidra or are ours (see
; places.tsv).
LINE4   equ     1
        include runtime.inc
        include fpframe.inc
extern  _trandisp1:near
extern  _trandisp2:near
extern  _87except:proc
extern  _matherr_flag:dword
extern  __fastflag:dword
public  _cintrindisp1
public  _cintrindisp2
public  _ctrandisp1
public  _ctrandisp2
public  _fload

        .const
dbl_max         dq      1.7976931348623157e308   ; the largest double
dbl_min         dq      2.2250738585072014e-308  ; the smallest with all its bits
scale_down      dq      -1536.0
scale_up        dq      1536.0
inf             dq      7ff0000000000000r
zero            dq      0.0

        CODESEG
; For the compiler's own calls. In: edx the table of the function (fpframe.inc), the numbers on the x87. Out: st the result. 2: two numbers
_cintrindisp2 proc
        push    ebp
        mov     ebp, esp
        add     esp, -2d0h              ; the frame, much larger than what is used
        push    ebx
        fstcw   word ptr FCW
        fwait
        cmp     dword ptr [_matherr_flag], 0 ; the program has a _matherr: it will want to see the numbers
        je      short i2_store
i2_go::
        call    _trandisp2
        or      byte ptr HOW, 3
        call    _87exit
        pop     ebx
        leave
        ret
i2_store::
        fxch    st(1)
        fst     qword ptr EXCARG1
        fxch    st(1)
        fst     qword ptr EXCARG2
        jmp     short i2_go
_cintrindisp2 endp

_cintrindisp1 proc
        push    ebp
        mov     ebp, esp
        add     esp, -2d0h
        push    ebx
        fstcw   word ptr FCW
        cmp     dword ptr [_matherr_flag], 0
        je      short i1_store
i1_go::
        call    _trandisp1
        or      byte ptr HOW, 1
        and     byte ptr HOW, -3
        call    _87exit
        pop     ebx
        leave
        ret
i1_store::
        fst     qword ptr EXCARG1
        jmp     short i1_go
_cintrindisp1 endp

; For C: the numbers stand on the stack as doubles. In: edx the table. The function has jumped here, so ebp + 8 is its first argument
_ctrandisp2 proc
        push    ebp
        mov     ebp, esp
        add     esp, -2d0h
        push    ebx
        push    dword ptr [ebp + 0ch]
        push    dword ptr [ebp + 8]
        call    _fload
        add     esp, 8
        push    dword ptr [ebp + 14h]
        push    dword ptr [ebp + 10h]
        call    _fload
        add     esp, 8
        fstcw   word ptr FCW
        or      byte ptr HOW, 2
        mov     byte ptr [ebp - 8fh], 1 ; what this is for is not known: nothing here reads it
        call    _trandisp2
        call    _startargs
        pop     ebx
        leave
        ret
_ctrandisp2 endp

; the arguments are not in EXC yet
_startargs proc
        and     byte ptr HOW, -2
_startargs endp

; Looks at the result and at ERRTYPE, calls _87except if something went wrong, and sets the caller's control word again
_87exit proc
        cmp     dword ptr [__fastflag], 0
        jne     short leave_it
        fst     qword ptr NUMBER  ; as a double, to see whether it fits
        mov     al, byte ptr ERRTYPE
        or      al, al
        je      short inexact
        cmp     al, -1
        je      short check_over
        cmp     al, -2
        je      short check_both
        or      al, al
        je      short leave_it
        movsx   eax, al
        mov     dword ptr EXC, eax
        jmp     report
inexact::
        mov     ax, word ptr FCW
        and     ax, 20h                 ; does the caller want to know that a result is not exact?
        jne     short leave_it
        fstsw   ax
        and     ax, 20h
        je      short leave_it
        mov     dword ptr EXC, 8
        jmp     report
leave_it::
        fldcw   word ptr FCW
        fwait
        ret
check_both::
        mov     ax, word ptr NUMBERH
        and     ax, 7ff0h
        or      ax, ax
        je      short too_small
        cmp     ax, 7ff0h
        je      short too_large
        jmp     short inexact
check_over::
        mov     ax, word ptr NUMBERH
        and     ax, 7ff0h
        cmp     ax, 7ff0h
        je      short too_large
        jmp     short inexact
too_small::
        mov     dword ptr EXC, 4
        fld     qword ptr [scale_up]
        fxch    st(1)
        fscale
        fstp    st(1)
        fld     st
        fabs
        fcomp   qword ptr [dbl_min]
        fstsw   ax
        sahf
        jae     short report
        fmul    qword ptr [zero]
        jmp     short report
too_large::
        mov     dword ptr EXC, 3
        fld     qword ptr [scale_down]
        fxch    st(1)
        fscale
        fstp    st(1)
        fld     st
        fabs
        fcomp   qword ptr [dbl_max]
        fstsw   ax
        sahf
        jbe     short report
        fmul    qword ptr [inf]
report::
        push    esi
        push    edi
        mov     ebx, dword ptr DESCR
        inc     ebx
        mov     dword ptr EXCNAME, ebx
        test    byte ptr HOW, 1
        jne     short have_args
        cld
        lea     esi, [ebp + 8]
        lea     edi, EXCARG1
        movsd
        movsd
        cmp     byte ptr [ebx + 0ch], 1 ; how many numbers?
        je      short have_args
        lea     esi, [ebp + 10h]
        lea     edi, EXCARG2
        movsd
        movsd
have_args::
        fstp    qword ptr EXCRET
        lea     eax, EXC
        lea     ebx, FCW
        push    ebx
        push    eax
        mov     ebx, dword ptr DESCR
        mov     al, byte ptr [ebx + 0eh]
        movsx   eax, al
        push    eax                     ; the number of the function
        call    _87except
        add     esp, 0ch
        pop     edi
        pop     esi
        fld     qword ptr EXCRET
        jmp     leave_it
_87exit endp

_ctrandisp1 proc
        push    ebp
        mov     ebp, esp
        add     esp, -2d0h
        push    ebx
        push    dword ptr [ebp + 0ch]
        push    dword ptr [ebp + 8]
        call    _fload
        add     esp, 8
        fstcw   word ptr FCW
        and     byte ptr HOW, -3
        call    _trandisp1
        call    _startargs
        pop     ebx
        leave
        ret
_ctrandisp1 endp

; Puts the double on the stack onto the x87, a signalling NaN without raising anything
_fload proc
        push    ebp
        mov     ebp, esp
        add     esp, -0ch
        push    ebx
        mov     ax, word ptr [ebp + 0eh]
        mov     bx, ax
        and     ax, 7ff0h
        cmp     ax, 7ff0h
        jne     short ordinary
        or      bx, 7fffh               ; a long double, so that a signal stays one
        mov     word ptr [ebp - 2], bx
        mov     eax, dword ptr [ebp + 0ch]
        mov     ebx, dword ptr [ebp + 8]
        shld    eax, ebx, 0bh
        mov     dword ptr [ebp - 6], eax
        mov     dword ptr [ebp - 0ah], ebx
        fld     tbyte ptr [ebp - 0ah]
        jmp     short fl_done
ordinary::
        fld     qword ptr [ebp + 8]
fl_done::
        pop     ebx
        leave
        ret
_fload endp
        end
