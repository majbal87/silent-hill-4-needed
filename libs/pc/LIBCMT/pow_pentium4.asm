; flags: /Cp /Zi
; pow_pentium4.asm: pow for processors with SSE2 (from the Pentium 4 on). pow.asm comes here, for the function pow and for the compiler's own call _CIpow, if the processor has SSE2 and the program has
; left all reports of floating-point errors off; else it does the work on the old floating-point unit.
; The source does not ship with the compiler; written anew from the library's code. The original is assembly too (the object says that ML made it); by its names it seems to come from Intel's mathematical
; library. The names of the tables, constants and labels, and of the function for errors, are the member's own; the names of the numbers (TOP_..., POW_... and so on) and what is said here about the
; steps are ours, read off the code.
;
; How it works. x to the power y is 2^(y * log2 x).
;   1. x = 2^n * m with m from 1 to 2. Three tables hold reciprocals: m * r1 is within 1/256 of 1, m * r1 * r2 within 1/10,000, m * r1 * r2 * r3 within 1/1,700,000 (tried with 300,000 numbers). So
;      log2 m = -log2 r1 - log2 r2 - log2 r3 + the logarithm of that last number, for which a series of four terms is enough. The logarithms of the reciprocals stand in tables beside them. r3 has the
;      factor log2(e) in it: so what the last number is away from log2(e) is the first term of the series itself.
;   2. The logarithm must have more bits than a double, because y can make its error 1024 times larger. So it is kept in two doubles, and products that must be exact are made of halves:
;      HALFSIG cuts a number behind 26 bits, and the product of two such halves fits into a double.
;   3. y * log2 x = k/128 + z, with a whole number k. 2^(k/128) is 2^(k div 128), which is only an exponent, times an entry of exp2_tbl. 2^z is a series of five terms.
; Many instructions stand far from those they belong to: probably so that the processor can work on several things at a time.
; What is not a usual number (zero, infinite, not a number, x below 0, a result too large or too small) goes a way of its own; the ways for errors end in __libm_error_support (libm_error.c).
        .686
        .xmm
        .model  flat

extrn   ___libm_error_support:near

; The arguments, doubles both, behind the address of return
X               equ     qword ptr [esp + 4]
Y               equ     qword ptr [esp + 12]
Y_HIGH          equ     dword ptr [esp + 16]

; The upper 16 bits of a double: 1 of sign, 11 of exponent, 4 of mantissa
TOP_SIGN        = 8000h
TOP_EXPONENT    = 7ff0h                 ; the exponent alone; all ones: infinite, or not a number
TOP_ONE         = 3ff0h                 ; of 1.0
TOP_128         = 4060h
TOP_128TH       = 3f80h                 ; of 1/128
TOP_2_TO_64     = 43f0h
TOP_2_TO_11     = 40a0h
TOP_TINY        = 3c70h                 ; of 2^-56
; The upper 32 bits
HIGH_SIGN       = 80000000h
HIGH_NO_SIGN    = 7fffffffh
HIGH_INFINITE   = 7ff00000h

; A power of two as a whole number of 128ths, as step 3 has it: shifted left by 45 it is a double's exponent
STEPS           = 128
ONE_IN_STEPS    = 1023 * STEPS          ; 1.0: a double's exponent counts from 1023

; What __libm_error_support is told
POW_OVERFLOW    = 24
POW_UNDERFLOW   = 25
POW_ZERO_ZERO   = 26                    ; 0 to the power 0
POW_ZERO_NEG    = 27                    ; 0 to a negative power
POW_INVALID     = 28                    ; a negative number to a power that is not whole, and 1 to an infinite power
POW_NAN_ZERO    = 29                    ; not a number, to the power 0
POW_NAN         = 1006                  ; one of the two is not a number

        .const
        align   16
        include pow_pentium4.inc                        ; rcp_t1, log2_t1, rcp_t2, log2_t2, rcp_t3, log2_t3, clv, exp2_tbl

        align   16
Shifter         dq      2 dup (4338000000000000r)       ; 1.5 * 2^52: added and taken off again it leaves a whole number
SIGMASK         dq      2 dup (000fffffffffffffh)       ; the mantissa
ONEMASK         dq      2 dup (1.0)
ABSVALMASK      dq      2 dup (7fffffffffffffffh)       ; all but the sign
cev             dq      3f55d87fe78a6731r               ; the series of 2^z: (ln 2)^5 / 5!
                dq      3fac6b08d704a0bfr               ; ^3 / 3!
                dq      3f83b2ab6fba4e77r               ; ^4 / 4!
                dq      3fcebfbdff82c58er               ; ^2 / 2!
                dq      3fe62e42fefa39efr               ; ln 2. The rule of all five: libs/tools/pow_tables.py
HALFSIG         dq      0fffffffff8000000h              ; the upper 26 bits of a number (25 and the leading 1)
LHN             dq      0bff7154740000000r              ; minus log2(e), cut off behind 22 bits: minus rcp_t3[0]
sNaN            dq      7ff0000000000001h               ; not a number; working with it reports an invalid operation
INF             dq      7ff0000000000000h
NEG_INF         dq      0fff0000000000000h
NEG_ZERO        dq      8000000000000000h
EMIN            dq      0010000000000000h               ; 2^-1022, the smallest number with a leading 1
QIND            dq      0fff8000000000000h              ; not a number: what the processor gives for an invalid operation
        align   16

; movsd between two registers. ML 7.0 knows this name only as the old instruction that copies strings; the original has a macro for it too (the member has two labels made by the assembler at each of these
; places). The instruction is movups with one byte more in front
movsd_  macro   to, from
        db      0f2h                    ; (14 places; a byte written as a number needs a line in as-numbers.tsv)
        movups  to, from
        endm

        .code

; For the compiler's call _CIpow: st = st(1) to the power st
        public  __CIpow_pentium4
__CIpow_pentium4 proc
        push    ebp
        mov     ebp, esp
        sub     esp, 16
        and     esp, -16
        fxch
        fstp    qword ptr [esp]
        fstp    qword ptr [esp + 8]
        call    __pow_pentium4
        leave
        ret

; double pow(double x, double y), the result in st
        public  __pow_pentium4
__pow_pentium4 label near
        movlpd  xmm0, X
        movlpd  xmm7, SIGMASK
        movlpd  xmm2, ONEMASK
        andpd   xmm7, xmm0
        movsd_  xmm4, xmm0
        psrlq   xmm0, 44                                ; sign, exponent, and the first 8 bits of the mantissa
        pextrw  eax, xmm0, 0
        orpd    xmm7, xmm2                              ; m
        pextrw  ecx, xmm4, 3
        and     eax, 0ffh
        add     eax, 1
        and     eax, 1feh                               ; twice the index of table 1
        mulsd   xmm7, rcp_t1[eax * 4]                   ; m * r1
        movlpd  xmm5, rcp_t1[eax * 4]
        add     eax, eax
        movapd  xmm6, log2_t1[eax * 4]      ; the logarithm so far: the upper number in the lower half of the register, the lower one in the upper half
        mov     edx, TOP_EXPONENT - 1
        sub     edx, ecx
        sub     ecx, 10h
        or      ecx, edx
        cmp     ecx, HIGH_SIGN                          ; one of the two below 0: x is negative, 0, too small for a leading 1, infinite or not a number
        jae     SPECIAL_X
        mov     ecx, 0                                  ; the sign of the result: 0, or 2048 * STEPS for a minus
        mov     edx, (1023 shl 8) - 129                 ; so n is 1 more from entry 64 of table 1 on, as that table wants it

; Here with: edx, what turns the upper bits into n; xmm0, these bits; xmm4, x, or x * 2^64; xmm7 = m * r1; xmm5 = r1; xmm6 = -log2 r1; ecx, the sign
BACK_MAIN:
BACK_DENORMAL:
        movd    xmm1, edx
        psubq   xmm0, xmm1
        psrlq   xmm0, 8
        cvtdq2pd xmm0, xmm0                             ; n
        movlpd  xmm1, HALFSIG
        movsd_  xmm3, xmm7
        psrlq   xmm7, 38
        pextrw  eax, xmm7, 0
        andpd   xmm4, SIGMASK
        and     eax, 0ffh
        add     eax, 1
        and     eax, 1feh                               ; twice the index of table 2
        mulsd   xmm3, rcp_t2[eax * 4]                   ; m * r1 * r2
        mulsd   xmm5, rcp_t2[eax * 4]                   ; r1 * r2, exact
        add     eax, eax
        addpd   xmm6, log2_t2[eax * 4]
        orpd    xmm4, ONEMASK               ; m
        addsd   xmm6, xmm0                              ; + n, exact
        andpd   xmm1, xmm4                              ; m's upper half
        movsd_  xmm2, xmm3
        psrlq   xmm3, 31
        pextrw  eax, xmm3, 0
        movlpd  xmm0, HALFSIG
        subsd   xmm4, xmm1                              ; m's lower half
        movlpd  xmm7, LHN
        and     eax, 1ffh
        add     eax, 1
        and     eax, 3feh                               ; twice the index of table 3
        mulsd   xmm5, rcp_t3[eax * 4]                   ; r = r1 * r2 * r3, exact
        mulsd   xmm2, rcp_t3[eax * 4]                   ; m * r, rounded
        addpd   xmm6, log2_t3[eax * 8]      ; L1, exact, and beside it the sum of the lower numbers
        andpd   xmm0, xmm5                              ; r's upper half
        subsd   xmm5, xmm0                              ; r's lower half
        addsd   xmm7, xmm2                              ; t = m * r - LHN
        movsd_  xmm3, xmm0
        mulsd   xmm0, xmm1
        mulsd   xmm1, xmm5
        mulsd   xmm3, xmm4
        subsd   xmm2, xmm0                              ; how much m * r was rounded: take the four products of the halves off, the largest first
        mulsd   xmm4, xmm5
        movsd_  xmm0, xmm6
        subsd   xmm2, xmm1
        addsd   xmm6, xmm7                              ; L = L1 + t
        movlpd  xmm1, Y
        pextrw  eax, xmm1, 3
        subsd   xmm2, xmm3
        subsd   xmm0, xmm6
        movlpd  xmm3, HALFSIG
        pextrw  edx, xmm6, 3
        subsd   xmm2, xmm4                              ; the error of m * r
        movsd_  xmm4, xmm6
        addsd   xmm0, xmm7                              ; what L1 + t lost by rounding
        subsd   xmm7, xmm2                              ; t without the error
        subsd   xmm6, xmm2                              ; L without it
        unpcklpd xmm7, xmm7
        and     eax, TOP_EXPONENT
        cmp     eax, TOP_EXPONENT
        jae     SPECIAL_Y
        and     edx, TOP_EXPONENT
        sub     eax, TOP_ONE
        add     eax, edx                                ; the exponent of y * L, or 1 less
        mov     edx, TOP_2_TO_11
        sub     edx, eax
        sub     eax, TOP_TINY
        or      edx, eax
        cmp     edx, HIGH_SIGN
        jae     RETURN_ONE                              ; perhaps too large, or so small that the result is 1

; y * log2 x, both in halves
BACK_XY_CHECK:
        subsd   xmm4, xmm6
        subsd   xmm2, xmm4                              ; what L lost when the error was taken off
        movlpd  xmm4, HALFSIG
        andpd   xmm3, xmm1                              ; y's upper half
        andpd   xmm4, xmm6                              ; L's upper half
        subsd   xmm0, xmm2                              ; all that L lost
        xorpd   xmm2, xmm2
        mov     edx, TOP_128
        pinsrw  xmm2, edx, 3
        movsd_  xmm5, xmm3
        mulsd   xmm3, xmm4
        subsd   xmm6, xmm4                              ; L's lower half
        subsd   xmm1, xmm5                              ; y's lower half
        mulsd   xmm3, xmm2                              ; the product of the upper halves, exact, in 128ths
        mulsd   xmm5, xmm6
        movapd  xmm2, clv
        mulsd   xmm4, xmm1
        cvtsd2si eax, xmm3                              ; k
        mulsd   xmm6, xmm1
        movapd  xmm1, clv[16]
        addsd   xmm5, xmm4
        pshufd  xmm4, xmm6, 0eeh                        ; the sum of the logarithms' lower numbers
        addsd   xmm5, xmm6                              ; the sum of the other three products
        mov     edx, 1024 * STEPS - 129
        sub     edx, eax
        add     eax, 964 * STEPS - 1
        or      edx, eax
        sub     eax, 964 * STEPS - 1
        cmp     edx, 0
        jle     UF_OF_CASES                             ; the result is not safely a usual number: k is not between -964 * STEPS and 1024 * STEPS - 129

; 2 to that power
        add     ecx, eax
        and     eax, STEPS - 1
        and     ecx, -STEPS
        add     ecx, ONE_IN_STEPS                       ; sign and exponent of the result
        addsd   xmm4, xmm0                              ; all that L lacks
        movsd_  xmm0, xmm3
        addsd   xmm3, Shifter
        mulpd   xmm2, xmm7                              ; the logarithm's series: clv[0] t and clv[1] t
        subsd   xmm3, Shifter                           ; k as a double
        mulpd   xmm7, xmm7
        subsd   xmm0, xmm3                              ; what is left over of a 128th
        add     eax, eax
        add     eax, eax
        add     eax, eax
        add     eax, eax
        movapd  xmm3, exp2_tbl[eax]
        movapd  xmm6, cev
        mulpd   xmm1, xmm7                              ; clv[2] t^2 and clv[3] t^2
        addpd   xmm2, xmm1
        pshufd  xmm1, xmm2, 0eeh
        mulsd   xmm2, xmm7
        xorpd   xmm7, xmm7
        mov     edx, TOP_128TH
        addsd   xmm2, xmm1                              ; the series but for its first term, which is in L
        pinsrw  xmm7, edx, 3
        addsd   xmm2, xmm4
        movlpd  xmm4, cev[32]
        movd    xmm1, ecx
        mulsd   xmm2, Y
        mulsd   xmm0, xmm7
        psllq   xmm1, 45
        pshufd  xmm1, xmm1, 44h                         ; 2^(k div 128) with the sign, twice
        movapd  xmm7, cev[16]
        addsd   xmm5, xmm2
        mulpd   xmm3, xmm1                              ; T: that times the entry of the table, in two numbers
        addsd   xmm0, xmm5                              ; z
        unpcklpd xmm0, xmm0
        mulpd   xmm6, xmm0
        mulsd   xmm4, xmm0
        mulpd   xmm0, xmm0
        addpd   xmm7, xmm6
        mulpd   xmm7, xmm0
        mulsd   xmm0, xmm3
        pshufd  xmm6, xmm7, 0eeh
        mulsd   xmm0, xmm7
        pshufd  xmm5, xmm3, 0eeh
        mulsd   xmm6, xmm3
        mulsd   xmm4, xmm3
        addsd   xmm0, xmm5                              ; T * (2^z - 1) and T's lower number, the smallest terms first
        sub     esp, 16
        addsd   xmm0, xmm6
        addsd   xmm0, xmm4
        addsd   xmm0, xmm3                              ; + T
        movlpd  qword ptr [esp + 4], xmm0
        fld     qword ptr [esp + 4]
        add     esp, 16
        ret


; ---- x is not a usual positive number
SPECIAL_X:
        movlpd  xmm1, Y
        movlpd  xmm3, ABSVALMASK
        movd    eax, xmm1
        movsd_  xmm2, xmm1
        andpd   xmm1, xmm3
        psrlq   xmm1, 32
        movd    ecx, xmm1
        cmp     ecx, HIGH_INFINITE
        jae     Y_INF_NAN_CHECK_X
        or      eax, ecx
        cmp     eax, 0
        je      Y_ZERO
        cmp     edx, 0
        jge     DENORMAL_POS_X                          ; x is 0 or more, and small
        neg     edx
        add     edx, TOP_EXPONENT - 1                   ; the top of x again

        ; Is y a whole number? Its upper 12 bits become ones, and so many are shifted out as lie before the point: then 0 must be left
        psllq   xmm3, 52
        orpd    xmm2, xmm3
        mov     ecx, 1023 - 12
        movd    xmm3, ecx
        psrlq   xmm1, 20
        psubd   xmm1, xmm3
        pxor    xmm3, xmm3
        pmaxsw  xmm1, xmm3
        psllq   xmm2, xmm1
        pcmpeqd xmm2, xmm3
        pmovmskb eax, xmm2                              ; the lower 8 bits all ones: whole
        mov     ecx, edx
        and     edx, HIGH_NO_SIGN shr 16
        cmp     edx, TOP_EXPONENT
        jae     INF_NAN_X
        and     eax, 0ffh
        cmp     eax, 0ffh
        jne     RET_INVALID

        ; Is it odd? Shifted one place less, only the bit for 1 is left
        movlpd  xmm1, Y
        movlpd  xmm2, Y
        mov     ecx, 1023 - 11
        movd    xmm3, ecx
        andpd   xmm1, ABSVALMASK
        psrlq   xmm1, 52
        psubd   xmm1, xmm3
        movlpd  xmm3, NEG_ZERO
        psllq   xmm2, xmm1
        pcmpeqd xmm2, xmm3
        pmovmskb eax, xmm2
        and     eax, 0ffh
        mov     ecx, 2048 * STEPS - 0ffh
        add     ecx, eax
        and     ecx, 2048 * STEPS                       ; the sign of the result: minus for an odd y
        cmp     edx, 10h
        jb      DENORMAL_X
        mov     edx, (1023 shl 8) - 129 + (2048 shl 8)  ; the sign goes too
        movlpd  xmm3, SIGMASK                           ; (nobody needs these two any more)
        movlpd  xmm2, ONEMASK
        jmp     BACK_MAIN

; y is infinite or not a number, x not usual
Y_INF_NAN_CHECK_X:
        movlpd  xmm7, X
        movlpd  xmm4, X
        movd    edx, xmm7
        psrlq   xmm7, 32
        movd    eax, xmm7
        mov     ecx, eax
        and     eax, HIGH_NO_SIGN
        cmp     eax, HIGH_INFINITE
        jb      Y_INF_NAN
        ja      X_NAN
        cmp     edx, 0
        ja      X_NAN
        jmp     Y_INF_NAN

; x is too small for a leading 1: with x * 2^64 back into the usual way
DENORMAL_POS_X:
        mov     ecx, 0
DENORMAL_X:
        xorpd   xmm0, xmm0
        mov     eax, TOP_2_TO_64
        pinsrw  xmm0, eax, 3
        movlpd  xmm7, SIGMASK
        movlpd  xmm2, ONEMASK
        mulsd   xmm0, xmm4
        movd    edx, xmm4
        psrlq   xmm4, 32
        movd    eax, xmm4
        cmp     edx, 0
        je      ZERO_X
BACK_DEN:
        andpd   xmm7, xmm0
        movsd_  xmm4, xmm0
        andpd   xmm0, ABSVALMASK
        psrlq   xmm0, 44
        pextrw  eax, xmm0, 0
        orpd    xmm7, xmm2
        and     eax, 0ffh
        add     eax, 1
        and     eax, 1feh
        mulsd   xmm7, rcp_t1[eax * 4]
        movlpd  xmm5, rcp_t1[eax * 4]
        add     eax, eax
        movapd  xmm6, log2_t1[eax * 4]
        mov     edx, ((1023 + 64) shl 8) - 129
        jmp     BACK_DENORMAL

; Its lower 32 bits are 0. eax: the upper ones
ZERO_X:
        mov     edx, eax
        and     edx, HIGH_NO_SIGN
        cmp     edx, 0
        jne     BACK_DEN
        mov     edx, Y_HIGH
        and     edx, HIGH_SIGN
        cmp     edx, 0
        je      ZERO_X_POS_Y
        shl     ecx, 13                                 ; the sign comes to its place: 1 / -0 is minus infinite for an odd y
        and     eax, ecx
        mov     edx, HIGH_INFINITE
        or      edx, eax
        movd    xmm0, edx
        psllq   xmm0, 32
        movlpd  xmm1, ONEMASK
        movlpd  xmm2, X
        divsd   xmm1, xmm2                              ; only to report a division by zero
        mov     edx, POW_ZERO_NEG
        jmp     CALL_LIBM_ERROR
ZERO_X_POS_Y:
        shl     ecx, 13
        and     eax, ecx
        cmp     eax, 0
        jne     RET_NEG_ZERO
        fldz
        ret

; x is infinite or not a number, y is not. eax: is y whole (above)
INF_NAN_X:
        movlpd  xmm3, SIGMASK
        xorpd   xmm1, xmm1
        andpd   xmm3, xmm4
        pcmpeqd xmm1, xmm3
        pmovmskb ecx, xmm1
        and     ecx, 0ffh
        cmp     ecx, 0ffh
        jne     X_NAN
        pextrw  ecx, xmm4, 3
        and     ecx, TOP_SIGN
        cmp     ecx, 0
        je      X_INF
        and     eax, 0ffh                               ; minus infinite
        cmp     eax, 0ffh
        jne     X_NINF
        movlpd  xmm1, Y                                 ; odd?
        movlpd  xmm2, Y
        mov     ecx, 1023 - 11
        movd    xmm3, ecx
        andpd   xmm1, ABSVALMASK
        psrlq   xmm1, 52
        psubd   xmm1, xmm3
        pxor    xmm3, xmm3
        psllq   xmm2, xmm1
        pcmpeqd xmm2, xmm3
        pmovmskb eax, xmm2
        and     eax, 0ffh
        cmp     eax, 0ffh
        je      X_NINF
        movlpd  xmm1, Y
        pextrw  eax, xmm1, 3
        and     eax, TOP_SIGN
        cmp     eax, 0
        je      RET_NINF
RET_NEG_ZERO:
        fld     NEG_ZERO
        ret
RET_NINF:
        fld     NEG_INF
        ret
X_NINF:                                                 ; and y is not odd
        movlpd  xmm1, Y
        pextrw  eax, xmm1, 3
        and     eax, TOP_SIGN
        cmp     eax, 0
        je      RET_INF
        fldz
        ret
X_INF:
        movlpd  xmm1, Y
        pextrw  eax, xmm1, 3
        and     eax, TOP_SIGN
        cmp     eax, 0
        je      RET_INF
        fldz
        ret
X_NAN:
        addsd   xmm4, xmm4
        movsd_  xmm0, xmm4
        mov     edx, POW_NAN
        jmp     CALL_LIBM_ERROR

; x is negative (or -0), y not whole
RET_INVALID:
        movlpd  xmm2, X
        movd    eax, xmm2
        psrlq   xmm2, 32
        movd    edx, xmm2
        and     edx, HIGH_NO_SIGN
        or      eax, edx
        mov     ecx, 0
        cmp     eax, 0
        je      ZERO_X
        movlpd  xmm1, sNaN
        movlpd  xmm0, QIND
        mulsd   xmm1, xmm1                              ; only to report an invalid operation
        mov     edx, POW_INVALID
        jmp     CALL_LIBM_ERROR


; ---- y is infinite or not a number, x a usual positive number
SPECIAL_Y:
        movlpd  xmm4, X
        movlpd  xmm2, Y
        movd    eax, xmm4
        cmp     eax, 0
        jne     Y_INF_NAN
        psrlq   xmm4, 32
        movd    edx, xmm4
        cmp     edx, 3ff00000h
        je      RET_ONE                                 ; x is 1
        cmp     edx, 0bff00000h
        jne     Y_INF_NAN
        movlpd  xmm3, SIGMASK                           ; x is -1. Nobody comes here: every negative x has gone by SPECIAL_X
        xorpd   xmm1, xmm1
        andpd   xmm3, xmm2
        pcmpeqd xmm1, xmm3
        pmovmskb eax, xmm1
        cmp     eax, 0ffh
        jne     RET_Y_NAN
        fld1
        ret
; xmm2: y. ecx: the upper 32 bits of x and edx the lower ones, if x is not usual
Y_INF_NAN:
        movlpd  xmm3, SIGMASK
        xorpd   xmm1, xmm1
        andpd   xmm3, xmm2
        pcmpeqd xmm1, xmm3
        pmovmskb eax, xmm1
        and     eax, 0ffh
        cmp     eax, 0ffh
        jne     RET_Y_NAN
        pextrw  eax, xmm2, 3
        movlpd  xmm4, X
        and     eax, TOP_SIGN
        xor     ecx, 0bff00000h
        or      edx, ecx
        cmp     edx, 0
        je      RET_ONE                                 ; x is -1
        cmp     eax, 0
        je      Y_INF
        pextrw  eax, xmm4, 3                            ; to the power minus infinite
        and     eax, TOP_EXPONENT
        cmp     eax, TOP_ONE
        jb      RET_INF
        fldz
        ret
Y_INF:
        pextrw  eax, xmm4, 3
        and     eax, TOP_EXPONENT
        cmp     eax, TOP_ONE
        jae     RET_INF
        fldz
        ret
RET_INF:
        fld     INF
        ret
RET_Y_NAN:
        addsd   xmm2, xmm2
        movsd_  xmm0, xmm2
        mov     edx, POW_NAN
        jmp     CALL_LIBM_ERROR

; y is 0: the result is 1 for every x, but for 0 and for what is not a number it is an error that the program may handle
Y_ZERO:
        movd    eax, xmm4
        psrlq   xmm4, 32
        movd    edx, xmm4
        and     edx, HIGH_NO_SIGN
        mov     ecx, eax
        or      eax, edx
        movlpd  xmm0, ONEMASK
        mov     edx, POW_ZERO_ZERO
        cmp     eax, 0
        je      CALL_LIBM_ERROR
        movd    eax, xmm4
        mov     edx, POW_NAN_ZERO
        and     eax, HIGH_NO_SIGN
        cmp     eax, HIGH_INFINITE
        ja      CALL_LIBM_ERROR
        jb      Y_ZERO_RET
        cmp     ecx, 0
        ja      CALL_LIBM_ERROR
Y_ZERO_RET:
        sub     esp, 16
        movlpd  qword ptr [esp + 4], xmm0
        fld     qword ptr [esp + 4]
        add     esp, 16
        ret

; 1 or -1 to an infinite power. The name says 1, and newer rules want 1, but this version gives `not a number`
RET_ONE:
        movlpd  xmm1, QIND
        movlpd  xmm0, Y
        addsd   xmm0, xmm1
        mov     edx, POW_INVALID

; xmm0: the result, edx: what happened. The function may put another result in its place
CALL_LIBM_ERROR:
        sub     esp, 28
        movlpd  qword ptr [esp + 16], xmm0
        mov     [esp + 12], edx
        mov     edx, esp
        add     edx, 16
        mov     [esp + 8], edx                          ; the result's address
        add     edx, 24
        mov     [esp + 4], edx                          ; y's
        sub     edx, 8
        mov     [esp], edx                              ; x's
        call    ___libm_error_support
        fld     qword ptr [esp + 16]
        add     esp, 28
        ret


; ---- The result's exponent lies near the ends of what a double can hold, or beyond. eax: k, xmm3: the product in 128ths, ecx: the sign.
; Two powers of two are used here in place of one. For a large result: 2^(n - 1) and then twice. For a small one: 2^(n + 1022) and 2^-1022; and as such a number has fewer bits, the lower ones are kept
; apart and added only at the end, so that it is rounded once and not twice
UF_OF_CASES:
        cmp     eax, 0
        jle     UNDERFLOW_CASES
        cmp     eax, 2048 * STEPS
        jae     RET_INF_OF
        push    esi
        mov     edx, eax
        and     eax, STEPS - 1
        add     ecx, 2046 * STEPS                       ; the second factor: 2^1023
        sub     edx, STEPS
        and     edx, -STEPS                             ; the first one: 2^(n - 1 - 1023)
        push    edi
        mov     edi, TOP_ONE                            ; 1.0: "once more the same"
        jmp     OF_CONT
UNDERFLOW_CASES:
        cmp     eax, -2044 * STEPS
        jle     RET_ZERO_UF
        push    esi
        mov     edx, eax
        and     eax, STEPS - 1
        add     ecx, 1 * STEPS                          ; 2^-1022
        and     edx, -STEPS
        add     edx, 2045 * STEPS                       ; 2^(n + 1022)
        push    edi
        mov     edi, 0

; The same as above, but for what follows it
OF_CONT:
        addsd   xmm4, xmm0
        movsd_  xmm0, xmm3
        addsd   xmm3, Shifter
        mov     esi, edx
        sub     esi, ONE_IN_STEPS
        mulpd   xmm2, xmm7
        subsd   xmm3, Shifter
        mulpd   xmm7, xmm7
        subsd   xmm0, xmm3
        add     eax, eax
        add     eax, eax
        add     eax, eax
        add     eax, eax
        movapd  xmm3, exp2_tbl[eax]
        movapd  xmm6, cev
        mulpd   xmm1, xmm7
        addpd   xmm2, xmm1
        pshufd  xmm1, xmm2, 0eeh
        mulsd   xmm2, xmm7
        addsd   xmm2, xmm1
        addsd   xmm2, xmm4
        movlpd  xmm4, cev[32]
        movd    xmm1, edx
        sub     edx, ONE_IN_STEPS
        neg     edx
        sar     edx, 7
        add     edx, 2                                  ; how many bits of T a small result will not have, and 2 more
        mov     eax, edx
        and     eax, 20h
        add     edx, eax                                ; from 32 on 32 more: none is left then
        xorpd   xmm7, xmm7
        mov     eax, TOP_128TH
        pinsrw  xmm7, eax, 3
        mulsd   xmm2, qword ptr [esp + 8 + 12]          ; y; esi and edi lie on top
        mulsd   xmm0, xmm7
        psllq   xmm1, 45
        pshufd  xmm1, xmm1, 44h
        movapd  xmm7, cev[16]
        addsd   xmm5, xmm2
        mulpd   xmm3, xmm1
        addsd   xmm0, xmm5
        unpcklpd xmm0, xmm0
        mulpd   xmm6, xmm0
        mulsd   xmm4, xmm0
        mulpd   xmm0, xmm0
        addpd   xmm7, xmm6
        mulpd   xmm7, xmm0
        mulsd   xmm0, xmm3
        pshufd  xmm6, xmm7, 0eeh
        mulsd   xmm0, xmm7
        pshufd  xmm5, xmm3, 0eeh
        mulsd   xmm6, xmm3
        mulsd   xmm4, xmm3
        movd    xmm7, ecx
        psllq   xmm7, 45                                ; the second factor, with the sign
        movd    xmm2, edx
        pcmpeqd xmm1, xmm1
        psllq   xmm1, xmm2
        addsd   xmm0, xmm5
        addsd   xmm0, xmm6
        andpd   xmm1, xmm3                              ; T's upper bits
        addsd   xmm0, xmm4                              ; all but T
        xorpd   xmm6, xmm6
        pcmpeqd xmm4, xmm4
        psllq   xmm4, xmm2
        subsd   xmm3, xmm1                              ; T's lower bits
        movsd_  xmm2, xmm1
        addsd   xmm1, xmm0
        andpd   xmm1, xmm4                              ; the result's upper bits
        pinsrw  xmm6, edi, 3
        pop     edi
        subsd   xmm2, xmm1
        addsd   xmm0, xmm2
        addsd   xmm0, xmm3                              ; and all that is not in them
        cmp     esi, 0
        jg      SCALE2
        pop     esi
        mulsd   xmm0, xmm7                              ; both times the second factor, then together: the only rounding
        mulsd   xmm1, xmm7
        addsd   xmm0, xmm1
        mulsd   xmm6, xmm0
        addsd   xmm0, xmm6                              ; twice, for a large result
        pextrw  eax, xmm0, 3
        and     eax, TOP_EXPONENT
        mov     edx, POW_OVERFLOW
        cmp     eax, TOP_EXPONENT
        je      CALL_LIBM_ERROR
        mov     edx, POW_UNDERFLOW
        cmp     eax, 0
        je      CALL_LIBM_ERROR
        sub     esp, 16
        movlpd  qword ptr [esp + 4], xmm0
        fld     qword ptr [esp + 4]
        add     esp, 16
        ret
SCALE2:                                                 ; the first factor is above 1: a small result has all its bits (a large one is infinite anyway), so together at once
        pop     esi
        addsd   xmm0, xmm1
        mulsd   xmm0, xmm7
        mulsd   xmm6, xmm0
        addsd   xmm0, xmm6
        pextrw  eax, xmm0, 3
        and     eax, TOP_EXPONENT
        mov     edx, POW_OVERFLOW
        cmp     eax, TOP_EXPONENT
        je      CALL_LIBM_ERROR
        mov     edx, POW_UNDERFLOW
        cmp     eax, 0
        je      CALL_LIBM_ERROR
        sub     esp, 16
        movlpd  qword ptr [esp + 4], xmm0
        fld     qword ptr [esp + 4]
        add     esp, 16
        ret

; Far too small: 0 with the sign, and the processor reports it
RET_ZERO_UF:
        movlpd  xmm0, EMIN
        movd    xmm1, ecx
        mulsd   xmm0, xmm0
        psllq   xmm1, 45
        orpd    xmm0, xmm1
        mov     edx, POW_UNDERFLOW
        jmp     CALL_LIBM_ERROR
; Far too large
RET_INF_OF:
        mov     edx, POW_OVERFLOW
        cmp     ecx, 0
        je      RET_INF_OF2
        movlpd  xmm0, NEG_INF
        jmp     CALL_LIBM_ERROR
RET_INF_OF2:
        movlpd  xmm0, INF
        jmp     CALL_LIBM_ERROR

; By the exponents alone, y * L was perhaps not between 2^-56 and 2^11. The product itself decides
RETURN_ONE:
        pshufd  xmm4, xmm1, 44h
        mulpd   xmm4, xmm6
        pextrw  eax, xmm4, 3
        and     eax, TOP_EXPONENT
        mov     edx, TOP_2_TO_11
        sub     edx, eax
        sub     eax, TOP_TINY
        or      edx, eax
        cmp     edx, HIGH_SIGN
        jb      BACK_XY_CHECK
CONT_OF_UF:
        cmp     eax, HIGH_SIGN
        jb      OF_UF
RET_ONE2:                                               ; so small that the result is 1, with the sign
        or      ecx, ONE_IN_STEPS
        movd    xmm0, ecx
        psllq   xmm0, 45
        sub     esp, 16
        movlpd  qword ptr [esp + 4], xmm0
        fld     qword ptr [esp + 4]
        add     esp, 16
        ret
OF_UF:                                                  ; |x| below 1 and y above 0, or the other way round: 0. Else infinite
        movlpd  xmm4, X
        pextrw  edx, xmm4, 3
        and     edx, TOP_EXPONENT
        sub     edx, TOP_ONE
        pextrw  eax, xmm1, 3
        xor     eax, edx
        and     eax, TOP_SIGN
        cmp     eax, 0
        jne     RET_ZERO_UF
        jmp     RET_INF_OF
__CIpow_pentium4 endp
        align   16
        end
