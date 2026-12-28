; flags: /Cp /Zi
; The next whole number below, with SSE2; without it floor.c does it. Written from the library's instructions.
; Hand-written in the original too: the object names the assembler as what made it.
        include crtmath.inc

extern  __libm_error_support:proc
extern  __use_sse2_mathfcns:dword
extern  _floor_default:proc

FLOOR_NAN       equ     1005            ; the number for __libm_error_support (libm_error.c)
LESS            equ     1               ; for cmppd: which comparison

        .const
; two numbers each, because the instructions take 16 bytes; only the first counts
_One            dq      1.0, 1.0
_Bns            dd      1023 + 52, 0, 1023 + 52, 0              ; less the exponent as it stands in the double: how many bits of the number lie behind the point
_NegOne         dq      -1.0, 4330000000000000r                 ; the second is 2 to the power 52, and nothing uses it
_NegZero        dq      8000000000000000r, 8000000000000000r
_S              dd      7ffh, 0, 0, 0                           ; the exponent without the sign

        .code
floor proc
        NEEDS_SSE2 _floor_default
        jmp     _floor_pentium4
floor endp

_floor_pentium4 proc
        movq    xmm0, qword ptr [esp + 4]
        movapd  xmm2, oword ptr _Bns
        movapd  xmm1, xmm0
        movapd  xmm7, xmm0
        psrlq   xmm0, 52
        movd    eax, xmm0               ; sign and exponent
        andpd   xmm0, oword ptr _S
        psubd   xmm2, xmm0
        psrlq   xmm1, xmm2              ; x without what stands behind the point ...
        test    eax, 800h
        jnz     negat
        cmp     eax, 3ffh
        jl      ret_zero                ; 0 <= x < 1
        psllq   xmm1, xmm2              ; ... and back to its place
        cmp     eax, 1023 + 51
        jg      return_x                ; so large that it is whole, or infinite, or no number
        movq    qword ptr [esp + 4], xmm1
        fld     qword ptr [esp + 4]
        ret
return_x:
        ucomisd xmm7, xmm7
        jnp     not_nan
        mov     edx, FLOOR_NAN          ; __libm_error_support(&x, &x, &x, FLOOR_NAN)
        sub     esp, 16
        mov     dword ptr [esp + 12], edx
        mov     edx, esp
        add     edx, 16 + 4
        mov     dword ptr [esp + 8], edx
        mov     dword ptr [esp + 4], edx
        mov     dword ptr [esp], edx
        call    __libm_error_support
        add     esp, 16
not_nan:
        fld     qword ptr [esp + 4]
        ret
negat:
        movq    xmm0, qword ptr [esp + 4]
        psllq   xmm1, xmm2
        movapd  xmm3, xmm0
        cmppd   xmm0, xmm1, LESS        ; was there anything behind the point? Then x lies below
        cmp     eax, 800h + 3ffh
        jl      ret_neg_one             ; -1 < x < 0, or -0
        cmp     eax, 800h + 1023 + 51
        jg      return_x
        andpd   xmm0, oword ptr _One
        subsd   xmm1, xmm0
        movq    qword ptr [esp + 4], xmm1
        fld     qword ptr [esp + 4]
        ret
ret_zero:
        fldz
        ret
ret_neg_one:                            ; -1, but -0 for -0
        cmppd   xmm3, oword ptr _NegZero, LESS
        orpd    xmm3, oword ptr _NegZero
        andpd   xmm3, oword ptr _NegOne
        movq    qword ptr [esp + 4], xmm3
        fld     qword ptr [esp + 4]
        ret
_floor_pentium4 endp
        end
