; flags: /Cp /Zi
; adj_fdiv.asm: right divisions on a processor that divides wrongly. The first Pentiums have five empty entries in the table from which their division reads the next digits of a quotient.
; With /QIfdiv the compiler puts a question before each FDIV: if _adjust_fdiv is 1 (testfdiv.c finds that out at the start), it calls one of the routines below in its place, a routine for each form of
; the instruction. The game is not compiled so. In its whole program one place calls it: exp and pow of the runtime (87tran), for 1 / x at a negative exponent, by __safe_fdivr.
;
; The idea. The fault can show only if the divisor's mantissa, behind its leading 1, begins with one of five patterns of four bits (1, 4, 7, 10, 13 of 16) and then has ones, at least three. So the routine
; looks at the divisor. If it is a good one, or nothing that can be divided by, the processor may divide. If not, both numbers are multiplied by 15/16 first: that takes the divisor out of the bad
; patterns and leaves the quotient as it is. The remainder (FPREM, FPREM1) rests on the same table, but it would come out multiplied too, and dividing it again would lose bits. So there the original works
; in small steps, or rather, it was meant to: see below.
;
; The source does not ship with the compiler; written anew from the library's code, which was assembly in the original too (the object says that ML made it). The names of the routines, tables and labels
; are the member's own; the macros, the names of the places on the stack, and the labels of the 64 forms are ours. /Zi in the first line: with it the assembler also writes down names that nothing uses
; (fprem_scale, one, fpcw), and the member has them.
        .586                            ; code and data on lines of 16 bytes, as in the member
        .model  flat
        option  noscoped                ; the table below leads to labels inside a routine

; An extended number: 8 bytes of mantissa, then 2 of sign and exponent. Kept in 12 bytes
TOP_OF_MANTISSA = 4                     ; the mantissa's upper 32 bits; the highest of them is the leading 1
TOP_AND_SIGN    = 6                     ; its upper 16 bits, and sign and exponent above them
SIGN_EXPONENT   = 8

EXPONENT        = 7fffh                 ; all ones: infinite, or not a number. 0: zero, or a number too small for a leading 1 (denormal)
SIGN            = 8000h

; The processor's control word
ALL_MASKED      = 03fh                  ; no exception stops the program
EXTENDED        = 300h                  ; count with all 64 bits
ROUND_NEAREST   = 0f3ffh                ; (and)

        .data

; Which divisors are in danger, by the four bits behind the leading 1: 0 is a good one
fdiv_risc_table label byte
        db      0, 1, 0, 0, 4, 0, 0, 7, 0, 0, 10, 0, 0, 13, 0, 0
fdiv_scale_1    dd      0.9375          ; 15/16
fdiv_scale_2    dd      1.0625          ; 17/16
one_shl_63      dd      5f000000r       ; 2 to the 63rd
fprem_risc_table label byte
        db      0, 1, 0, 0, 4, 0, 0, 7, 0, 0, 10, 0, 0, 13, 0, 0
fprem_scale     dq      0.9375          ; nothing reads it
one_shl_64      dq      43f0000000000000r
one_shr_64      dq      3bf0000000000000r       ; 1 / 2 to the 64th
one             dq      1.0             ; nothing reads it
half            dq      0.5
big_number      dt      7ffeffff000000000000r   ; nearly the largest number there is

; Where the 64 forms of a division with two registers are worked out: 8 for each register, in the order of the macro FORMS
dispatch_table  label   dword
        irp     n, <0, 1, 2, 3, 4, 5, 6, 7>
          irp     form, <div_to_top, none_1, divr_to_top, none_3, div, divp, divr, divrp>
        dd      form&_st&n
          endm
        endm
fpcw            dw      0               ; nothing reads it

        .code

; ---- The division itself: st = NUMER / DENOM. The caller has put both on the stack, with room behind them. Eax is lost
DENOM           equ     tbyte ptr [esp + 4]     ; behind the address of return
NUMER           equ     tbyte ptr [esp + 10h]
OLD_CONTROL     equ     [esp + 1ch]             ; the control word as the caller has it
OWN_CONTROL     equ     [esp + 20h]

        public  _fdiv_main_routine
_fdiv_main_routine proc
        fld     NUMER
        fld     DENOM
retry:
        mov     eax, dword ptr DENOM + TOP_OF_MANTISSA
        add     eax, eax                ; the leading 1 goes into carry
        jnc     denormal
        xor     eax, 0e000000h          ; are the bits 5 to 7 behind it all ones?
        test    eax, 0e000000h
        jz      scale_if_needed
        fdivp   st(1), st
        ret

scale_if_needed:
        shr     eax, 28                 ; the bits 1 to 4
        cmp     fdiv_risc_table[eax], 0
        jnz     divide_scaled
        fdivp   st(1), st
        ret

divide_scaled:
        mov     eax, dword ptr DENOM + SIGN_EXPONENT
        and     eax, EXPONENT
        jz      invalid_denom
        cmp     eax, EXPONENT
        je      invalid_denom
        fnstcw  OLD_CONTROL             ; the multiplying must lose no bit and report nothing
        mov     eax, OLD_CONTROL
        or      eax, ALL_MASKED + EXTENDED
        and     eax, ROUND_NEAREST
        mov     OWN_CONTROL, eax
        fldcw   OWN_CONTROL
        mov     eax, dword ptr NUMER + SIGN_EXPONENT
        and     eax, EXPONENT
        cmp     eax, 1                  ; the smallest exponent: times 15/16 the number would lose its leading 1
        je      small_numer
        fmul    fdiv_scale_1
        fxch
        fmul    fdiv_scale_1
        fxch
        fldcw   OLD_CONTROL             ; the division itself rounds and reports as the caller wants it
        fdivp   st(1), st
        ret
small_numer:                            ; 17/16 leads out of the bad patterns too
        fmul    fdiv_scale_2
        fxch
        fmul    fdiv_scale_2
        fxch
        fldcw   OLD_CONTROL
        fdivp   st(1), st
        ret

denormal:                               ; no leading 1
        mov     eax, dword ptr DENOM
        or      eax, dword ptr DENOM + TOP_OF_MANTISSA
        jnz     denormal_divide_scaled
invalid_denom:                          ; zero, infinite, not a number: the processor knows what to say
        fdivp   st(1), st
        ret

denormal_divide_scaled:
        mov     eax, dword ptr DENOM + SIGN_EXPONENT
        and     eax, EXPONENT
        jnz     invalid_denom           ; an exponent without a leading 1 is no number
        fnstcw  OLD_CONTROL
        mov     eax, OLD_CONTROL
        or      eax, ALL_MASKED + EXTENDED
        and     eax, ROUND_NEAREST
        mov     OWN_CONTROL, eax
        fldcw   OWN_CONTROL
        mov     eax, dword ptr NUMER + SIGN_EXPONENT
        and     eax, EXPONENT
        jz      denormal_numer
        cmp     eax, EXPONENT
        je      invalid_numer
        mov     eax, dword ptr NUMER + TOP_OF_MANTISSA
        add     eax, eax
        jnc     invalid_numer           ; an exponent without a leading 1
        jmp     numer_ok
denormal_numer:
        mov     eax, dword ptr NUMER + TOP_OF_MANTISSA
        add     eax, eax
        jc      invalid_numer           ; a leading 1 without an exponent
numer_ok:                               ; times 2 to the 63rd the divisor has a leading 1. Its copy on the stack gets that, so that its pattern can be read; the register keeps the divisor as it is
        fxch
        fstp    st
        fld     st
        fmul    one_shl_63
        fstp    DENOM
        fld     NUMER
        fxch
        fwait
        fldcw   OLD_CONTROL
        jmp     retry
invalid_numer:
        fldcw   OLD_CONTROL
        fdivp   st(1), st
        ret
_fdiv_main_routine endp


; ---- A division of two registers. Eax tells which one:
;   bit 0       1: the top register goes afterwards (FDIVP, FDIVRP)
;   bit 1       1: the other way round (FDIVR, FDIVRP)
;   bit 2       1: the result goes into the other register; 0: into the top one. Then the top one cannot go, so the forms 1 and 3 do not exist
;   bits 3-5    the other register, st(n)
; For FDIVP st(1), st the compiler puts 13 into al: the other register is 1, the result goes there, the top register goes
FRAME           = 2ch                   ; the numbers and the control words for _fdiv_main_routine, and one more number
TO_DENOM        equ     tbyte ptr [esp]
TO_NUMER        equ     tbyte ptr [esp + 0ch]
KEPT            equ     tbyte ptr [esp + 20h]

go_back macro                           ; end of a form
        add     esp, FRAME
        ret
        endm
no_form macro                           ; "this instruction does not exist"
        add     esp, FRAME
        int     6
        endm

; The eight forms for one register n (1 to 7): take both numbers off the registers, divide, put back what the form leaves there
swap    macro   n                       ; the top register with st(n); nothing to do for 0
          if n
        fxch    st(n)
          endif
        endm

FORMS   macro   n
div_to_top_st&n:                        ; st = st / st(n); st(n) stays
        fstp    TO_NUMER
        swap    n-1
        fld     st
        fstp    TO_DENOM
        fstp    KEPT
        call    _fdiv_main_routine
        swap    n-1
        fld     KEPT
        fxch    st(n)
        go_back
none_1_st&n:
        no_form
divr_to_top_st&n:                       ; st = st(n) / st; st(n) stays
        fstp    TO_DENOM
        swap    n-1
        fstp    TO_NUMER
        call    _fdiv_main_routine
        swap    n-1
        fld     TO_NUMER
        fxch    st(n)
        go_back
none_3_st&n:
        no_form
div_st&n:                               ; st(n) = st(n) / st; st stays
        fxch    st(n)
        fstp    TO_NUMER
        swap    n-1
        fld     st
        fstp    TO_DENOM
        fstp    KEPT
        call    _fdiv_main_routine
        swap    n-1
        fld     KEPT
        go_back
divp_st&n:                              ; st(n) = st(n) / st; st goes
        fstp    TO_DENOM
        swap    n-1
        fstp    TO_NUMER
        call    _fdiv_main_routine
        swap    n-1
        go_back
divr_st&n:                              ; st(n) = st / st(n); st stays
        fstp    TO_NUMER
        swap    n-1
        fstp    TO_DENOM
        call    _fdiv_main_routine
        swap    n-1
        fld     TO_NUMER
        go_back
divrp_st&n:                             ; st(n) = st / st(n); st goes
        fstp    TO_NUMER
        swap    n-1
        fstp    TO_DENOM
        call    _fdiv_main_routine
        swap    n-1
        go_back
        endm

        public  __adj_fdiv_r
__adj_fdiv_r proc
        sub     esp, FRAME
        and     eax, 3fh
        jmp     dispatch_table[eax * 4]

div_to_top_st0:                         ; a number by itself: always 1 (or not a number), so the processor may do it
        fdiv    st, st(0)
        go_back
none_1_st0:
        no_form
divr_to_top_st0:
        fdivr   st, st(0)
        go_back
none_3_st0:
        no_form
div_st0:
        fdiv    st(0), st
        go_back
divp_st0:
        fdivp   st(0), st
        go_back
divr_st0:
        fdivr   st(0), st
        go_back
divrp_st0:
        fdivrp  st(0), st
        go_back

        irp     n, <1, 2, 3, 4, 5, 6, 7>
        FORMS   n
        endm
__adj_fdiv_r endp


; ---- The two most common forms as routines: st(1) / st and st / st(1), both numbers go
        public  __fdivp_sti_st
__fdivp_sti_st proc
        sub     esp, FRAME
        fstp    TO_DENOM
        fstp    TO_NUMER
        call    _fdiv_main_routine
        add     esp, FRAME
        ret
__fdivp_sti_st endp

        public  __fdivrp_sti_st
__fdivrp_sti_st proc
        sub     esp, FRAME
        fstp    TO_NUMER
        fstp    TO_DENOM
        call    _fdiv_main_routine
        add     esp, FRAME
        ret
__fdivrp_sti_st endp


; ---- The top register by a number in memory (fdiv), or the other way round (fdivr). The number is the argument; the routine takes it off the stack, and all registers but st stay as they are
STACK_TOP       = 3800h                 ; in the status word: which of the eight registers is the top one. The stack grows from 7 down to 0, so at 0 all eight may hold something, and there is no room for one more

divide_by_memory macro operation, routine, load, number, bytes, full, high_word, infinite, plain
        push    eax
          ifnb  <infinite>              ; infinite or not a number: the processor may do it
        mov     eax, [esp + high_word]
        and     eax, infinite
        cmp     eax, infinite
        je      plain
          endif
        fnstsw  ax
        and     eax, STACK_TOP
        jz      full
        load    number [esp + 8]
        call    routine
        pop     eax
        ret     bytes
full:                                   ; what lies under the top register waits on the stack meanwhile
        fxch
        sub     esp, 12
        fstp    tbyte ptr [esp]
        load    number [esp + 8 + 12]
        call    routine
        fld     tbyte ptr [esp]
        fxch
        add     esp, 12
        pop     eax
        ret     bytes
          ifnb  <infinite>
plain:
        operation number [esp + 8]
        pop     eax
        ret     bytes
          endif
        endm

        public  __adj_fdiv_m32
__adj_fdiv_m32 proc
        divide_by_memory fdiv, __fdivp_sti_st, fld, <dword ptr>, 4, spill_fpstack, 8, 7f800000h, memory_divide_m32
__adj_fdiv_m32 endp

        public  __adj_fdiv_m64
__adj_fdiv_m64 proc
        divide_by_memory fdiv, __fdivp_sti_st, fld, <qword ptr>, 8, spill_fpstack_m64, 12, 7ff00000h, memory_divide_m64
__adj_fdiv_m64 endp

        public  __adj_fdiv_m16i
__adj_fdiv_m16i proc
        divide_by_memory fidiv, __fdivp_sti_st, fild, <word ptr>, 4, spill_fpstack_m16i
__adj_fdiv_m16i endp

        public  __adj_fdiv_m32i
__adj_fdiv_m32i proc
        divide_by_memory fidiv, __fdivp_sti_st, fild, <dword ptr>, 4, spill_fpstack_m32i
__adj_fdiv_m32i endp

        public  __adj_fdivr_m32
__adj_fdivr_m32 proc
        divide_by_memory fdivr, __fdivrp_sti_st, fld, <dword ptr>, 4, spill_fpstack_m32r, 8, 7f800000h, memory_divide_m32r
__adj_fdivr_m32 endp

        public  __adj_fdivr_m64
__adj_fdivr_m64 proc
        divide_by_memory fdivr, __fdivrp_sti_st, fld, <qword ptr>, 8, spill_fpstack_m64r, 12, 7ff00000h, memory_divide_m64r
__adj_fdivr_m64 endp

        public  __adj_fdivr_m16i
__adj_fdivr_m16i proc
        divide_by_memory fidivr, __fdivrp_sti_st, fild, <word ptr>, 4, spill_fpstack_m16ir
__adj_fdivr_m16i endp

        public  __adj_fdivr_m32i
__adj_fdivr_m32i proc
        divide_by_memory fidivr, __fdivrp_sti_st, fild, <dword ptr>, 4, spill_fpstack_m32ir
__adj_fdivr_m32i endp


; ---- st(1) / st and st / st(1) once more, for a caller that wants its eax back
        public  __safe_fdiv
__safe_fdiv proc
        push    eax
        sub     esp, FRAME
        fstp    TO_DENOM
        fstp    TO_NUMER
        call    _fdiv_main_routine
        add     esp, FRAME
        pop     eax
        ret
__safe_fdiv endp

        public  __safe_fdivr
__safe_fdivr proc
        push    eax
        sub     esp, FRAME
        fstp    TO_NUMER
        fstp    TO_DENOM
        call    _fdiv_main_routine
        add     esp, FRAME
        pop     eax
        ret
__safe_fdivr endp


; ---- The remainder: st = what is left of st when st(1) is taken off as often as it goes; st(1) stays. FPREM cuts the quotient off, FPREM1 rounds it. The instruction does not always come to the end:
; if the exponents are 64 or more apart it only makes the number smaller, says so in the flag C2, and the caller must do it again. At the end the flags C0, C3 and C1 hold the quotient's last three bits
;
; THE REPAIR NEVER RUNS, in Microsoft's library file as in the game: the two tests for a leading 1 (marked below) ask with JNZ whether the bits BEHIND it are zero, where JNC would ask for the leading 1.
; A dangerous divisor always has ones there, so the way always leads to the processor's own FPREM. For Silent Hill 4 it means nothing: nothing in the game asks for a remainder here.
REM_FRAME       = 30h
REM_DENOM       = 0                     ; the divisor, multiplied perhaps
REM_DENOM_KEPT  = 0ch                   ; the divisor as it came
REM_NUMER       = 18h
REM_OLD_CONTROL = 24h
REM_OWN_CONTROL = 28h
REM_STATUS      = 2ch

; What edx tells the common part
SCALED          = 1                     ; both numbers were multiplied by 2 to the 64th, so the result must be divided again
KEPT_IS_SET     = 2                     ; REM_DENOM_KEPT holds the divisor as it came

C0              = 100h                  ; flags of the status word; after a comparison C0 means `smaller`
QUOTIENT_BITS   = 4300h                 ; C3, C1, C0

; The common part for numbers with a leading 1. remainder: fprem or fprem1. flags: the register in which it looks for KEPT_IS_SET
IN_COMMON       = 4 + 12                ; the address of return and three registers lie on top of the frame
STACK_AT macro what
        exitm   <[esp + IN_COMMON + what]>
        endm

remainder_common macro remainder, flags, patch, patch_loop, large, already_saved, large_loop, no_sub, hardware_ok, done, do_not_de_scale, exit
        push    eax
        push    ebx
        push    ecx
        mov     eax, STACK_AT(REM_DENOM + TOP_AND_SIGN)
        xor     eax, 700h               ; the same two questions as for a division: three ones behind the first four bits?
        test    eax, 700h
        jnz     hardware_ok
        shr     eax, 11
        and     eax, 15
        cmp     fprem_risc_table[eax], 0
        jz      hardware_ok

        mov     eax, STACK_AT(REM_DENOM + TOP_AND_SIGN)
        and     eax, EXPONENT shl 16
        cmp     eax, EXPONENT shl 16
        je      hardware_ok
        mov     eax, STACK_AT(REM_NUMER + TOP_AND_SIGN)
        and     eax, EXPONENT shl 16
        jz      hardware_ok
        cmp     eax, EXPONENT shl 16
        je      hardware_ok
        mov     eax, STACK_AT(REM_NUMER + TOP_OF_MANTISSA)
        add     eax, eax
        jnz     hardware_ok             ; the mistake: JNC is meant
        mov     eax, STACK_AT(REM_DENOM + TOP_OF_MANTISSA)
        add     eax, eax
        jnz     hardware_ok             ; the mistake again. Nobody comes past here

        mov     eax, STACK_AT(REM_DENOM + SIGN_EXPONENT)
        and     eax, EXPONENT
        add     eax, 63
        mov     ebx, STACK_AT(REM_NUMER + SIGN_EXPONENT)
        and     ebx, EXPONENT
        sub     ebx, eax
        ja      large

; The exponents are at most 63 apart. While they are less than 10 apart the code takes the processor's remainder as right. Else it makes the number smaller first, in rounds: each takes the remainder by the
; divisor times a power of two, chosen so that the two are only 4 to 7 powers of two apart
patch:
        mov     eax, STACK_AT(REM_DENOM + SIGN_EXPONENT)
        and     eax, EXPONENT
        add     eax, 10
        mov     ebx, STACK_AT(REM_NUMER + SIGN_EXPONENT)
        and     ebx, EXPONENT
        sub     ebx, eax
        js      hardware_ok
patch_loop:
        fld     tbyte ptr STACK_AT(REM_NUMER)
        mov     eax, STACK_AT(REM_DENOM + SIGN_EXPONENT)
        mov     ebx, STACK_AT(REM_NUMER + SIGN_EXPONENT)
        and     ebx, EXPONENT
        mov     ecx, ebx
        sub     ebx, eax
        and     ebx, 7
        or      ebx, 4
        sub     ecx, ebx
        mov     ebx, eax
        and     ebx, SIGN
        or      ecx, ebx
        mov     STACK_AT(REM_DENOM + SIGN_EXPONENT), ecx        ; the divisor with another exponent, for one load
        fld     tbyte ptr STACK_AT(REM_DENOM)
        mov     STACK_AT(REM_DENOM + SIGN_EXPONENT), eax
        fxch
        fprem
        fstp    tbyte ptr STACK_AT(REM_NUMER)
        fstp    st
        jmp     patch

; The exponents are further apart. As the instruction does, this only makes the number smaller: long division by hand, 33 to 64 bits of the quotient, each one a comparison and perhaps a subtraction
large:
        test    flags, KEPT_IS_SET
        jnz     already_saved
        fld     tbyte ptr STACK_AT(REM_DENOM)
        fstp    tbyte ptr STACK_AT(REM_DENOM_KEPT)
already_saved:
        fnstcw  STACK_AT(REM_OLD_CONTROL)
        mov     eax, STACK_AT(REM_OLD_CONTROL)
        or      eax, ALL_MASKED + EXTENDED
        mov     STACK_AT(REM_OWN_CONTROL), eax
        fldcw   STACK_AT(REM_OWN_CONTROL)
        mov     eax, STACK_AT(REM_DENOM + SIGN_EXPONENT)
        and     eax, EXPONENT
        mov     ebx, STACK_AT(REM_NUMER + SIGN_EXPONENT)
        and     ebx, EXPONENT
        sub     ebx, eax
        and     ebx, 63
        or      ebx, 32
        add     ebx, 1
        mov     ecx, ebx                ; how many bits
        mov     eax, STACK_AT(REM_DENOM + SIGN_EXPONENT)
        mov     ebx, STACK_AT(REM_NUMER + SIGN_EXPONENT)
        and     ebx, EXPONENT
        and     eax, SIGN
        or      ebx, eax
        mov     STACK_AT(REM_DENOM + SIGN_EXPONENT), ebx        ; the divisor moved up to the number
        fld     tbyte ptr STACK_AT(REM_DENOM)
        fabs
        fld     tbyte ptr STACK_AT(REM_NUMER)
        fabs
large_loop:
        fcom
        fnstsw  ax
        and     eax, C0
        jnz     no_sub
        fsub    st, st(1)
no_sub:
        fxch
        fmul    half
        fxch
        sub     ecx, 1
        jnz     large_loop
        mov     ebx, STACK_AT(REM_NUMER + SIGN_EXPONENT)
        fstp    tbyte ptr STACK_AT(REM_NUMER)
        fstp    st
        fld     tbyte ptr STACK_AT(REM_DENOM_KEPT)
        fld     big_number              ; a remainder that cannot come to the end: it sets C2, "do it again"
        remainder
        fstp    st
        fld     tbyte ptr STACK_AT(REM_NUMER)
        fldcw   STACK_AT(REM_OLD_CONTROL)
        and     ebx, SIGN
        jz      done
        fchs
        jmp     done

hardware_ok:
        fld     tbyte ptr STACK_AT(REM_DENOM)
        fld     tbyte ptr STACK_AT(REM_NUMER)
        remainder
done:
        test    edx, SCALED + KEPT_IS_SET
        jz      exit
        fnstsw  word ptr STACK_AT(REM_STATUS)
        test    edx, SCALED
        jz      do_not_de_scale
        fnstcw  STACK_AT(REM_OLD_CONTROL)
        mov     eax, STACK_AT(REM_OLD_CONTROL)
        or      eax, EXTENDED
        mov     STACK_AT(REM_OWN_CONTROL), eax
        fldcw   STACK_AT(REM_OWN_CONTROL)
        fmul    one_shr_64
        fldcw   STACK_AT(REM_OLD_CONTROL)
do_not_de_scale:
        mov     eax, STACK_AT(REM_STATUS)
        fxch
        fstp    st
        fld     tbyte ptr STACK_AT(REM_DENOM_KEPT)
        fxch
        and     eax, QUOTIENT_BITS      ; what came after the remainder has overwritten these flags: put them back. Only loading the whole state of the unit (28 bytes; the status word is the second) can do that
        sub     esp, 28
        fnstenv [esp]
        and     dword ptr [esp + 4], 0ffffh - QUOTIENT_BITS
        or      dword ptr [esp + 4], eax
        fldenv  [esp]
        add     esp, 28
exit:
        pop     ecx
        pop     ebx
        pop     eax
        ret
        endm

; What the compiler calls: st and st(1) as for the instruction. A divisor too small for a leading 1 is multiplied by 2 to the 64th first, the number too
remainder_entry macro common, denormal, big_numer, scaling_done, hardware_ok
        push    edx
        sub     esp, REM_FRAME
        fstp    tbyte ptr [esp + REM_NUMER]
        fstp    tbyte ptr [esp + REM_DENOM]
          ifidn <common>, <__fprem_common>
        xor     edx, edx
          else
        mov     edx, 0
          endif
        mov     eax, [esp + REM_DENOM + TOP_AND_SIGN]
        test    eax, EXPONENT shl 16
        jz      denormal
        call    common
        add     esp, REM_FRAME
        pop     edx
        ret

denormal:
        fld     tbyte ptr [esp + REM_DENOM]
        fld     tbyte ptr [esp + REM_NUMER]
        mov     eax, [esp + REM_DENOM]
        or      eax, [esp + REM_DENOM + TOP_OF_MANTISSA]
        jz      hardware_ok             ; by zero
        fxch
        fstp    tbyte ptr [esp + REM_DENOM_KEPT]
        fld     tbyte ptr [esp + REM_DENOM]
        fxch
        or      edx, KEPT_IS_SET
        fnstcw  [esp + REM_OLD_CONTROL]
        mov     eax, [esp + REM_OLD_CONTROL]
        or      eax, ALL_MASKED + EXTENDED
        mov     [esp + REM_OWN_CONTROL], eax
        fldcw   [esp + REM_OWN_CONTROL]
        mov     eax, [esp + REM_NUMER + SIGN_EXPONENT]
        and     eax, EXPONENT
        cmp     eax, EXPONENT - 1 - 64
        ja      big_numer
        or      edx, SCALED
        fmul    one_shl_64
        fstp    tbyte ptr [esp + REM_NUMER]
        fmul    one_shl_64
        fstp    tbyte ptr [esp + REM_DENOM]
        jmp     scaling_done
big_numer:                              ; the number would become infinite. Only the divisor is multiplied: the result does not come to the end then anyway, and must be asked for again
        fnstcw  [esp + REM_OLD_CONTROL]         ; a slip of the original: our own word stands in the processor by now, so the caller's is lost
        mov     eax, [esp + REM_OLD_CONTROL]
        or      eax, EXTENDED
        mov     [esp + REM_OWN_CONTROL], eax
        fldcw   [esp + REM_OWN_CONTROL]
        fstp    st
        fmul    one_shl_64
        fstp    tbyte ptr [esp + REM_DENOM]
scaling_done:
        fldcw   [esp + REM_OLD_CONTROL]
        call    common
        add     esp, REM_FRAME
        pop     edx
        ret
hardware_ok:
        fprem                           ; for FPREM1 too: by zero both are not a number
        add     esp, REM_FRAME
        pop     edx
        ret
        endm

        public  __fprem_common
__fprem_common proc
        remainder_common fprem, edx, rem_patch, rem_patch_loop, rem_large, already_saved, rem_large_loop, rem_no_sub, remainder_hardware_ok, rem_done, do_not_de_scale, rem_exit
__fprem_common endp

        public  __adj_fprem
__adj_fprem proc
        remainder_entry __fprem_common, fprem_denormal, big_numer_rem_de, scaling_done, remainder_hardware_ok_l
__adj_fprem endp

; ebx here is a slip of the original: the answer lies in edx. As this part never runs, nobody has noticed
        public  __fprem1_common
__fprem1_common proc
        remainder_common fprem1, ebx, rem1_patch, rem1_patch_loop, rem1_large, already_saved1, rem1_large_loop, rem1_no_sub, remainder1_hardware_ok, rem1_done, do_not_de_scale1, rem1_exit
__fprem1_common endp

        public  __adj_fprem1
__adj_fprem1 proc
        remainder_entry __fprem1_common, denormal1, big_numer_rem1_de, scaling_done1, remainder1_hardware_ok_l
__adj_fprem1 endp


        public  __safe_fprem
__safe_fprem proc
        call    __adj_fprem
        ret
__safe_fprem endp

        public  __safe_fprem1
__safe_fprem1 proc
        call    __adj_fprem1
        ret
__safe_fprem1 endp


; ---- Arc tangent and tangent have routines too, but these only pass the work on to the processor
        public  __adj_fpatan
__adj_fpatan proc
        fpatan
        ret
__adj_fpatan endp

        public  __adj_fptan
__adj_fptan proc
        fptan
        ret
__adj_fptan endp
        end
