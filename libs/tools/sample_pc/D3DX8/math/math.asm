; math.asm: sine, arc tangent, logarithm, power and so on, for AMD's 3DNow!. After the library's code; an .asm file there too: its record names lib-src\math.asm and Microsoft's assembler. The names of the functions
; and constants are the library's, those of the macros and labels are ours.
; The numbers come and go in mm0 (a second one in mm1), in the low half; the other mm registers are used freely. a_cos, a_sin and a_tan also use eax, ebx, ecx, edx and esi, a_ldexp eax and edx, a_fmod eax.
; No function gives the registers back with femms. x3d.h says what the instructions do. Several work without a jump: a comparison makes a mask of ones or zeros, and with pand, pandn and por it chooses between
; two results that were both worked out. pcmpgtd compares whole numbers; for two floats that are not negative the answer is the same as for the numbers.
; D3DX calls only a_sincos, a_cos, a_sin, a_acos and a_atan2; the others are in the game because the file is one piece
; Both sections stand on a line of 64 bytes in the library. ML 7.0 can only say 16 or 4096, and `align 32` needs the greater one; EDITBIN then puts it right, with these words:
; editbin: /SECTION:.text,as /SECTION:.data,as
        .586
        .K3D

        assume    cs:flat, ds:flat, ss:flat

_DATA   segment page public use32 'DATA'

; Two numbers each; the low one first
PMOne   real4     1.0, -1.0
HalfVal real4     0.5, 0.5
        real4     0.5, -0.5                     ; no name leads to this pair
ones    real4     1.0, 1.0
        real4     2.0, 2.0                      ; nor to this one
pinfs   dd        7f800000h, 7f800000h          ; infinity; the exponent's bits
smh_masks dd      807fffffh, 807fffffh          ; all but the exponent
sign_mask dd      7fffffffh, 7fffffffh          ; all but the sign
sh_masks dd       80000000h, 80000000h          ; the sign
two_126s dd       126, 126
        dd        0, 80000000h                  ; without a name
        real4     1.4426950, 1.4426950          ; without a name; 1 / ln 2
; for sine and cosine: pi / 4 in two parts, -(number + a small rest), so that n * pi / 4 can be taken away exactly
pio4ht  real4     -0.78515625, -0.000241913396
; the factors of the series, each as a part of the one before: -1 / (7 * 8) for the cosine, -1 / (6 * 7) for the sine, and so on
mo56_42 real4     -0.0178571436, -0.0238095243
pio4s   real4     0.785398185, 0.785398185      ; pi / 4
mo30_20 real4     -0.0333333351, -0.0500000007
mo12_6  real4     -0.0833333358, -0.166666672
mo2s    real4     -0.5, -0.5
        dd        1, 1                          ; without a name

; One number each
sgn     dd        80000000h                     ; the sign
mabs    dd        7fffffffh                     ; all but the sign
mant    dd        007fffffh                     ; the digits
expo    dd        7f800000h                     ; the exponent
one     real4     1.0
half    real4     0.5
two     real4     2.0
oob     dd        0, 7fffffffh                  ; what arc sine and arc cosine answer to a number beyond 1: the first of the two, so 0. The second is no number (NaN)
; a_exp: e^r = 1 + 2 P / (Q - P) with P = r (n0 + n1 r^2), Q = d0 + r^2
n0      real4     5.00109053
n1      real4     0.0832428709
d0      real4     10.0021811
; a_atan, a_atan2: atan(z) = z + z^3 (pp0 + pp1 z^2 + pp2 z^4) / (qq0 + qq1 z^2 + qq2 z^4 + z^6)
qq0     real4     19.6966705
qq1     real4     28.8424683
qq2     real4     11.3353882
pp0     real4     -6.56555510
pp1     real4     -5.67486715
pp2     real4     -0.823362947
; a_asin, a_acos: asin(g) = g + g^3 (asp0 + asp1 g^2) / (asq0 + asq1 g^2 + g^4) for g below bnd
bnd     real4     0.575
asp0    real4     0.915201485
asp1    real4     -0.501162291
asq0    real4     5.49123049
asq1    real4     -5.47865438
pio2    real4     1.57079637
npio2   real4     -1.57079637
ooln2   real4     1.44269502                    ; 1 / ln 2
upper   real4     88.7228394                    ; the greatest and the smallest number whose e^x is still a number
lower   real4     -87.3365479
ln2hi   real4     0.693145752                   ; ln 2 in two parts
ln2lo   real4     1.42860677e-6
rt2     real4     1.41421354
edec    dd        00800000h                     ; one step of the exponent
bias    dd        127
; a_log, a_pow: ln(m) = 2f + 2f^3 (c0 + c1 f^2 + c2 f^4), f = (m - 1) / (m + 1)
c2      real4     0.149352580
c1      real4     0.199887976
c0      real4     0.333333880
tl2e    real4     2.88539004                    ; 2 / ln 2
maxn    real4     -3.40282347e38                ; the smallest number of all: the logarithm of 0
; a_pow: 2^r = 1 + 2 P / (Q - P) with P = r (p0 + p1 r^2), Q = q0 + q1 r^2 + r^4
q1      real4     376.005524
p1      real4     28.9322605
q0      real4     7306.22119
p0      real4     2532.14331
mine    real4     -126.0
maxe    real4     128.0
max     real4     3.40282347e38
rle10   real4     0.434294552                   ; 1 / ln 10
fouropi real4     1.27323949                    ; 4 / pi
xmax    real4     25735.9277                    ; 8192 pi
_DATA   ends

_TEXT   segment page public use32 'CODE'

; mm0 = the arc tangent of mm0. If x is above 1, it takes atan(x) = pi / 2 - atan(1 / x)
        align     32
_a_atan  proc near public
        movd      mm7, sgn
        movd      mm5, mabs
        pand      mm7, mm0                ; the sign of x
        movd      mm6, one
        pand      mm0, mm5                ; |x|
        pcmpgtd   mm6, mm0                ; is |x| below 1?
        pfrcp     mm2, mm0
        movq      mm1, mm0
        pfrcpit1  mm0, mm2
        movd      mm3, qq2
        pfrcpit2  mm0, mm2                ; 1 / |x|
        movd      mm4, pp2
        pfmin     mm0, mm1                ; z, the smaller of |x| and 1 / |x|
        movq      mm1, mm0
        pfmul     mm0, mm0                ; z^2
        movd      mm5, pp1
        pfadd     mm3, mm0
        pfmul     mm4, mm0
        movd      mm2, qq1
        pfmul     mm3, mm0
        pfadd     mm4, mm5
        movd      mm5, pp0
        pfadd     mm3, mm2
        pfmul     mm4, mm0
        movd      mm2, qq0
        pfmul     mm3, mm0
        pfadd     mm4, mm5
        pfadd     mm3, mm2
        pfmul     mm0, mm4
        pfmul     mm0, mm1                ; z^3 P
        pfrcp     mm5, mm3
        movd      mm4, pio2
        pfrcpit1  mm3, mm5
        pfrcpit2  mm3, mm5
        pfmul     mm0, mm3                ; z^3 P / Q
        pfadd     mm0, mm1                ; atan(z)
        pfsub     mm4, mm0                ; pi / 2 - atan(z)
        pandn     mm6, mm4                ; 0 if |x| is below 1
        pfmax     mm0, mm6                ; the greater of the two is the right one, because atan(z) is never above pi / 4
        por       mm0, mm7
        ret
_a_atan  endp

; mm0 = the angle of the point x = mm0, y = mm1, from -pi to pi
        align     32
_a_atan2 proc near public
        movd      mm7, sgn
        movd      mm6, sgn
        movd      mm5, mabs
        pand      mm7, mm0                ; the signs of x and y
        pand      mm6, mm1
        psrld     mm7, 1
        por       mm7, mm6                ; bit 30: x is negative, bit 31: y is negative
        pand      mm1, mm5                ; |y|
        pand      mm0, mm5                ; |x|
        movq      mm6, mm1
        movq      mm2, mm0
        pcmpgtd   mm6, mm0                ; does the point lie nearer to the y axis?
        pfmax     mm0, mm1                ; the greater one
        pslld     mm6, 31                 ; bit 31: nearer to the y axis
        pfmin     mm1, mm2                ; the smaller one
        pfrcp     mm2, mm0
        movd      mm5, pp1
        pfrcpit1  mm0, mm2
        movd      mm4, pp2
        pfrcpit2  mm0, mm2
        movd      mm3, qq2
        pfmul     mm0, mm1                ; z = smaller / greater
        movq      mm1, mm0
        pfmul     mm0, mm0                ; z^2
        pfadd     mm3, mm0
        pfmul     mm4, mm0
        movd      mm2, qq1
        pfmul     mm3, mm0
        pfadd     mm4, mm5
        movd      mm5, pp0
        pfadd     mm3, mm2
        pfmul     mm4, mm0
        movd      mm2, qq0
        pfmul     mm3, mm0
        pfadd     mm4, mm5
        pfadd     mm3, mm2
        pfmul     mm0, mm4
        movq      mm4, mm7                ; both signs, for the end
        pfmul     mm0, mm1                ; z^3 P
        pfrcp     mm5, mm3
        pslld     mm7, 1                  ; bit 31: x is negative
        pfrcpit1  mm3, mm5
        pfrcpit2  mm3, mm5
        movq      mm5, mm7
        pxor      mm7, mm6                ; the angle counts backwards if just one of the two is so
        pfmul     mm0, mm3                ; z^3 P / Q
        movd      mm3, npio2
        pxor      mm5, mm3                ; pi / 2, or pi / 2 if x is negative
        psrad     mm6, 31                 ; a mask again
        pfadd     mm0, mm1                ; atan(z)
        pandn     mm6, mm5                ; 0 if it is nearer to the y axis
        movd      mm1, sgn
        pfsub     mm6, mm3                ; where the angle begins: pi / 2 near the y axis, else 0, or pi if x is negative
        por       mm0, mm7
        pand      mm1, mm4                ; y's sign
        pfadd     mm0, mm6
        por       mm0, mm1
        ret
_a_atan2 endp

; The common beginning of a_acos and a_asin: mm1 = g = |x| if |x| is below bnd (0.575), and else the root of (1 - |x|) / 2, because asin(x) = pi / 2 - 2 asin(that).
; Then mm7 = g^3 P, mm0 = Q, mm4 = about 1 / Q, sharpened once in mm0; mm6 = the sign of x, mm2 = the mask "|x| is below bnd", mm3 = the mask "|x| is above 1"
ASIN_BEGIN  macro
        movd      mm6, sgn
        movd      mm7, mabs
        movd      mm4, half
        pand      mm6, mm0                ; the sign of x
        movd      mm5, one
        pand      mm0, mm7                ; |x|
        movq      mm3, mm0
        pcmpgtd   mm3, mm5                ; above 1? That has no arc sine
        movq      mm5, mm0
        pfmul     mm0, mm4
        movd      mm2, bnd
        pfsubr    mm0, mm4                ; (1 - |x|) / 2
        pfrsqrt   mm7, mm0
        movq      mm1, mm7
        pfmul     mm7, mm7
        pcmpgtd   mm2, mm5                ; is |x| below bnd?
        pfrsqit1  mm7, mm0
        movd      mm4, asq1
        pfrcpit2  mm7, mm1                ; 1 / root
        pfmul     mm7, mm0                ; the root
        movq      mm0, mm2
        pand      mm5, mm2
        pandn     mm0, mm7
        movd      mm7, asp1
        por       mm0, mm5                ; g
        movq      mm1, mm0
        pfmul     mm0, mm0                ; g^2
        movd      mm5, asp0
        pfmul     mm7, mm0
        pfadd     mm4, mm0
        pfadd     mm7, mm5
        movd      mm5, asq0
        pfmul     mm7, mm0
        pfmul     mm0, mm4
        pfadd     mm0, mm5
        pfmul     mm7, mm1                ; g^3 P
        pfrcp     mm4, mm0
        pfrcpit1  mm0, mm4
        endm

; mm0 = the arc cosine of mm0; 0 for a number that is not between -1 and 1
        align     32
_a_acos  proc near public
        ASIN_BEGIN
        movd      mm5, npio2
        pfrcpit2  mm0, mm4
        pfmul     mm0, mm7                ; g^3 P / Q
        movq      mm4, mm2
        pandn     mm2, mm5                ; 0 below bnd, else -pi / 2
        movd      mm5, pio2
        movq      mm7, mm4
        pxor      mm2, mm6                ; with x's sign turned round
        pfadd     mm1, mm0                ; asin(g)
        movd      mm0, oob
        pfadd     mm2, mm5                ; where it begins: pi / 2 below bnd, else 0, or pi if x is negative
        pslld     mm7, 31
        pandn     mm4, mm1                ; asin(g) again, but 0 below bnd
        pxor      mm7, mm6                ; it is taken away if x is positive below bnd or negative above it
        pfadd     mm1, mm4                ; so asin(g) or 2 asin(g)
        pand      mm0, mm3
        por       mm1, mm7
        pfadd     mm2, mm1
        pandn     mm3, mm2
        por       mm0, mm3
        ret
_a_acos  endp

; mm0 = the arc sine of mm0; 0 for a number that is not between -1 and 1
        align     32
_a_asin  proc near public
        ASIN_BEGIN
        pfrcpit2  mm0, mm4
        movd      mm4, pio2
        pfmul     mm7, mm0                ; g^3 P / Q
        movd      mm0, oob
        pfadd     mm1, mm7                ; asin(g)
        movq      mm5, mm1
        pfadd     mm1, mm1
        pfsubr    mm1, mm4                ; pi / 2 - 2 asin(g)
        pand      mm5, mm2
        pandn     mm2, mm1
        pand      mm0, mm3
        por       mm2, mm5                ; the one that is right
        por       mm2, mm6                ; x's sign
        pandn     mm3, mm2
        por       mm0, mm3
        ret
_a_asin  endp

; mm0 = the natural logarithm of mm0. x = m * 2^e with m between 1 / root 2 and root 2. x's sign does not count. 0 (and what is too small for an exponent) gives the smallest number of all
        align     32
_a_log   proc near public
        movd      mm6, mant
        movq      mm4, mm0
        movd      mm2, expo
        pand      mm0, mm6                ; the digits of x
        movd      mm3, one
        pand      mm4, mm2                ; its exponent
        por       mm0, mm3                ; m, between 1 and 2
        movd      mm3, rt2
        psrld     mm4, 23                 ; e + 127
        movq      mm2, mm0
        pxor      mm5, mm5
        movd      mm6, edec
        pcmpgtd   mm0, mm3                ; is m above root 2?
        pcmpeqd   mm5, mm4                ; is x 0?
        psubd     mm4, mm0                ; then e is 1 more
        movd      mm3, bias
        pand      mm0, mm6
        movd      mm6, one
        psubd     mm2, mm0                ; and m half as great
        psubd     mm4, mm3                ; e
        movq      mm0, mm2
        pfadd     mm2, mm6                ; m + 1
        pfsub     mm0, mm6                ; m - 1
        pi2fd     mm4, mm4                ; e as a float
        movd      mm7, ln2lo
        pfrcp     mm6, mm2
        movd      mm3, ln2hi
        pfrcpit1  mm2, mm6
        pfmul     mm7, mm4
        pfmul     mm3, mm4
        movd      mm4, c2
        pfrcpit2  mm2, mm6
        movd      mm1, c1
        pfmul     mm2, mm0                ; f = (m - 1) / (m + 1)
        movq      mm0, mm2
        pfadd     mm0, mm0                ; 2f
        pfmul     mm2, mm2                ; f^2
        movq      mm6, mm2
        pfmul     mm2, mm4
        movd      mm4, c0
        pfadd     mm2, mm1
        pfmul     mm2, mm6
        movd      mm1, maxn
        pfmul     mm6, mm0                ; 2f^3
        pfadd     mm2, mm4
        pfmul     mm2, mm6
        pfadd     mm2, mm0                ; ln(m)
        movq      mm0, mm5
        pand      mm5, mm1
        pfadd     mm2, mm7                ; + e * ln 2, first the small part
        pfadd     mm2, mm3
        pandn     mm0, mm2
        por       mm0, mm5
        ret
_a_log   endp

; mm0 = the logarithm of mm0 to the base 10
        align     32
_a_log10 proc near public
        call      _a_log
        movd      mm1, rle10
        pfmul     mm0, mm1
        ret
_a_log10 endp

; mm0 = e to the power mm0. x = n * ln 2 + r with a whole number n. Too great an x gives the greatest number of all, too small a one 0
        align     32
_a_exp   proc near public
        movd      mm4, ooln2
        movq      mm6, mm0
        movd      mm1, upper
        movq      mm5, mm0
        movd      mm3, sgn
        pfmul     mm4, mm0                ; x / ln 2
        pfcmpge   mm6, mm1                ; too great?
        movd      mm1, half
        pand      mm3, mm0
        movd      mm2, lower
        por       mm3, mm1                ; 0.5 with x's sign
        movd      mm7, ln2hi
        pfadd     mm4, mm3
        movd      mm1, ln2lo
        pf2id     mm4, mm4                ; n, the nearest whole number
        pfcmpge   mm5, mm2                ; not too small?
        pi2fd     mm3, mm4
        pfmul     mm7, mm3
        pfmul     mm1, mm3
        movd      mm3, d0
        pfsub     mm0, mm7                ; r = x - n * ln 2, in two steps
        movd      mm7, n1
        pfsub     mm0, mm1
        movq      mm1, mm0
        pfmul     mm0, mm0                ; r^2
        movq      mm2, mm0
        pfadd     mm0, mm3                ; Q
        movq      mm3, mm2                ; nothing uses it
        pfmul     mm2, mm7
        movd      mm7, n0
        pfadd     mm2, mm7
        pfmul     mm2, mm1                ; P
        pfsub     mm0, mm2                ; Q - P
        pfrcp     mm1, mm0
        pfrcpit1  mm0, mm1
        pfadd     mm2, mm2                ; 2 P
        movd      mm3, one
        pfrcpit2  mm0, mm1
        pslld     mm4, 23
        pfmul     mm2, mm0
        movd      mm0, max
        pfadd     mm2, mm3                ; e^r
        pand      mm0, mm6
        paddd     mm2, mm4                ; times 2^n: n is simply added to the exponent
        pand      mm2, mm5
        pandn     mm6, mm2
        por       mm0, mm2
        ret
_a_exp   endp

; mm0 = the root of mm0
        align     32
_a_sqrt  proc near public
        pfrsqrt   mm1, mm0
        movq      mm2, mm1
        pfmul     mm1, mm1
        pfrsqit1  mm1, mm0
        pfrcpit2  mm1, mm2                ; 1 / root
        pfmul     mm0, mm1
        ret
_a_sqrt  endp

; mm0 = mm0 without its sign, both halves
        align     32
_a_fabs  proc near public
        pand      mm0, qword ptr sign_mask
        ret
_a_fabs  endp

; mm0 = the nearest whole number that is not below mm0, both halves. x must fit into a whole number of 32 bits; so in a_floor, a_modf, a_fmod
        align     32
_a_ceil  proc near public
        pxor      mm4, mm4
        movq      mm3, qword ptr sh_masks
        pf2id     mm2, mm0                ; x without its places after the point
        movq      mm1, qword ptr ones
        pi2fd     mm2, mm2
        pand      mm3, mm0
        pfsub     mm0, mm2                ; what was cut off
        pfcmpgt   mm0, mm4                ; more than 0?
        pand      mm0, mm1                ; then 1 has to be added
        por       mm2, mm3                ; x's sign, so that -0.5 gives -0
        por       mm0, mm3
        pfadd     mm0, mm2
        ret
_a_ceil  endp

; mm0 = the nearest whole number that is not above mm0, both halves
        align     32
_a_floor proc near public
        pf2id     mm2, mm0
        pxor      mm1, mm1
        pi2fd     mm2, mm2                ; x without its places after the point
        movq      mm3, mm2
        pfsubr    mm2, mm0                ; what was cut off
        pfcmpgt   mm1, mm2                ; less than 0?
        movq      mm0, qword ptr ones
        pand      mm0, mm1
        pfsubr    mm0, mm3                ; then 1 is taken away
        ret
_a_floor endp

; mm0 = m * 2^e with m between 0.5 and 1; the low half of the result is m, the high half e as a whole number
        align     32
_a_frexp proc near public
        movq      mm2, qword ptr smh_masks
        movq      mm1, mm0
        movq      mm3, qword ptr pinfs
        pand      mm0, mm2                ; x's sign and digits
        movq      mm2, qword ptr PMOne
        pand      mm1, mm3                ; x's exponent
        movq      mm3, qword ptr HalfVal
        por       mm0, mm2                ; between 1 and 2
        movq      mm2, qword ptr two_126s
        psrld     mm1, 23
        pfmul     mm0, mm3                ; m
        psubd     mm1, mm2                ; e
        punpckldq mm0, mm1
        ret
_a_frexp endp

; mm0 = mm0 * 2^mm1, mm1 a whole number. Too great a result becomes infinity, too small a one 0
        align     32
_a_ldexp proc near public
        movq      mm2, mm0
        pand      mm0, qword ptr sign_mask
        psrld     mm0, 23                 ; the exponent of x
        paddd     mm0, mm1
        movd      eax, mm0                ; the new one
        pand      mm2, qword ptr smh_masks ; x's sign and digits
        mov       edx, eax
        and       eax, 0ffffff00h         ; does it fit into 8 bits?
        jne       misfit
        pslld     mm0, 23
        paddd     mm0, mm2
        ret
        align     32
misfit:
        and       edx, 80000000h
        pxor      mm0, mm0
        jne       ldexp_done              ; too small: 0

        ; infinity, with x's sign
        movq      mm0, mm2
        pand      mm0, qword ptr sh_masks
        por       mm0, qword ptr pinfs
ldexp_done:
        nop
        ret
_a_ldexp endp

; The low half of mm0 = what stands after the point in mm0, the high half = what stands before it
        align     32
_a_modf  proc near public
        pf2id     mm1, mm0
        pi2fd     mm1, mm1
        pfsub     mm0, mm1
        punpckldq mm0, mm1
        ret
_a_modf  endp

; mm0 = what is left of mm0 when it is divided by mm1. For mm1 = 0 no number (7fffffffh, NaN)
        align     32
_a_fmod  proc near public
        movd      eax, mm1
        cmp       eax, 0
        je        by_zero
        movq      mm2, mm0
        movq      mm3, mm1
        pfrcp     mm0, mm1
        pfrcpit1  mm1, mm0
        pfrcpit2  mm1, mm0                ; 1 / y
        pfmul     mm2, mm1                ; x / y
        pf2id     mm1, mm2
        pi2fd     mm1, mm1
        pfsub     mm2, mm1                ; what stands after the point
        movq      mm0, mm3
        pfmul     mm0, mm2
        ret
        align     32
by_zero:
        movq      mm0, qword ptr sign_mask
        ret
_a_fmod  endp

; SINCOS, the common part of cosine, sine and tangent. x is brought into 0 ... pi / 4 and the eighth of the circle, n, is remembered; there two short series give cosine and sine at once, in the two halves of a
; register. Comes out with mm0 = (cosine, sine). For |x| of 8192 pi or more: (1, 0)
SINCOS      macro
        movd      eax, mm0
        movq      mm1, mm0
        movd      mm3, mabs
        mov       ebx, eax                ; the sign of x
        mov       edx, eax                ; bit 0: x is negative
        pand      mm0, mm3
        and       ebx, 80000000h
        shr       edx, 31
        xor       eax, ebx                ; |x|; as whole numbers floats compare in the same way
        cmp       eax, xmax
        movd      mm2, fouropi
        jl        in_range
        movd      mm0, one
        jmp       sc_done
        align     32
in_range:
        movq      mm1, mm0
        pfmul     mm0, mm2
        movq      mm3, qword ptr pio4ht
        pf2id     mm0, mm0                ; n = |x| * 4 / pi, without what stands after the point
        movq      mm7, qword ptr mo56_42
        movd      ecx, mm0
        pi2fd     mm0, mm0
        mov       esi, ecx
        movq      mm6, qword ptr mo30_20
        punpckldq mm0, mm0                ; (n, n)
        movq      mm5, qword ptr ones
        pfmul     mm0, mm3                ; n * pi / 4, in two parts
        movq      mm3, qword ptr pio4s
        pfadd     mm1, mm0
        shr       esi, 2                  ; bit 0 of esi: n is 4 or more (or 12 ... 15, and so on), the other half of the circle
        punpckhdq mm0, mm0
        xor       edx, esi                ; bit 0: the sine is negative
        pfadd     mm1, mm0                ; t = |x| - n * pi / 4
        test      ecx, 1
        punpckldq mm1, mm1                ; (t, t)
        je        forward
        pfsubr    mm1, mm3                ; in every other eighth it counts from the other end: pi / 4 - t
forward:
        movq      mm2, mm5
        shl       edx, 31                 ; the sine's sign, at its place
        punpckldq mm2, mm1                ; (1, t)
        pfmul     mm1, mm1                ; t^2
        mov       esi, ecx
        movq      mm4, qword ptr mo12_6
        shr       esi, 1                  ; bit 0: bit 1 of n
        pfmul     mm7, mm1                ; the series from its end: (t^2 / -56, t^2 / -42)
        xor       ecx, esi                ; bit 0 of ecx: cosine and sine change places
        pfmul     mm6, mm1                ; (t^2 / -30, t^2 / -20)
        shl       esi, 31                 ; the cosine is negative in the second and third quarter; together with edx that gives its sign
        pfadd     mm7, mm5
        xor       ebx, esi
        pfmul     mm4, mm1                ; (t^2 / -12, t^2 / -6)
        pfmul     mm7, mm6
        movq      mm6, qword ptr mo2s
        pfadd     mm7, mm5
        pfmul     mm6, mm1
        pfmul     mm4, mm7
        movd      mm0, edx
        pfadd     mm4, mm5
        punpckldq mm6, mm5                ; (t^2 / -2, 1)
        psrlq     mm5, 32                 ; (1, 0)
        pfmul     mm4, mm6
        punpckldq mm0, mm0
        movd      mm1, ebx
        pfadd     mm4, mm5                ; (cosine, sine / t)
        test      ecx, 1
        pfmul     mm4, mm2                ; (cosine, sine)
        je        in_place
        punpckldq mm5, mm4                ; (in mm5 and mm4) changes the halves over
        punpckhdq mm4, mm5
in_place:
        pxor      mm4, mm1                ; the signs: what only the cosine gets
        pxor      mm0, mm4                ; what both get
sc_done:
        endm

; mm0 = (cosine, sine) of mm0. One function with two names
        align     32
_a_cos   proc near public
_a_sincos proc near public
        SINCOS
        nop
        ret
_a_sincos endp
_a_cos   endp

; mm0 = the sine of mm0
        align     32
_a_sin   proc near public
        SINCOS
        punpckhdq mm0, mm0
        ret
_a_sin   endp

; mm0 = the tangent of mm0
        align     32
_a_tan   proc near public
        SINCOS
        movq      mm1, mm0                ; (cosine, sine)
        pfrcp     mm2, mm0
        punpckhdq mm1, mm1
        pfrcpit1  mm0, mm2
        pfrcpit2  mm0, mm2                ; 1 / cosine
        pfmul     mm0, mm1
        ret
_a_tan   endp

; mm0 = mm0 to the power mm1, by way of 2^(y * log2(|x|)). If y is odd and x negative, the result is negative; whether a y with places after the point is allowed at all for a negative x is not asked.
; Too great a result becomes the greatest number of all, too small a one 0
        align     32
_a_pow   proc near public
        movq      mm6, mm1
        pf2id     mm6, mm6
        pslld     mm6, 31                 ; bit 31: y is odd
        pand      mm6, mm0                ; the sign of the result

        ; log2(|x|) = e + (2 / ln 2) * (f + f^3 (c0 + c1 f^2 + c2 f^4)), as in a_log
        movd      mm5, mant
        movq      mm4, mm0
        movd      mm2, expo
        pand      mm0, mm5                ; the digits of x
        movd      mm3, one
        pand      mm4, mm2
        por       mm0, mm3                ; m, between 1 and 2
        movd      mm3, rt2
        psrld     mm4, 23                 ; e + 127
        movq      mm2, mm0
        pxor      mm5, mm5
        pcmpgtd   mm0, mm3                ; is m above root 2?
        pcmpeqd   mm5, mm4                ; is x 0?
        movd      mm3, edec
        psubd     mm4, mm0                ; then e is 1 more
        pand      mm0, mm3
        movd      mm3, bias
        psubd     mm2, mm0                ; and m half as great
        psubd     mm4, mm3                ; e
        movd      mm3, one
        movq      mm0, mm2
        pfadd     mm2, mm3                ; m + 1
        pfsub     mm0, mm3                ; m - 1
        movd      mm7, c2
        pfrcp     mm3, mm2
        pfrcpit1  mm2, mm3
        pi2fd     mm4, mm4
        pfrcpit2  mm2, mm3
        pfmul     mm0, mm2                ; f
        movq      mm2, mm0
        pfmul     mm0, mm0                ; f^2
        movq      mm3, mm0
        pfmul     mm0, mm7
        movd      mm7, tl2e
        pfmul     mm2, mm7                ; 2f / ln 2
        movd      mm7, c1
        pfadd     mm0, mm7
        movd      mm7, c0
        pfmul     mm0, mm3
        pfmul     mm3, mm2
        pfadd     mm0, mm7
        movd      mm7, maxn
        pfmul     mm3, mm0
        movq      mm0, mm5
        pfadd     mm2, mm3                ; log2(m)
        pand      mm5, mm7
        pfadd     mm2, mm4                ; log2(|x|)
        pandn     mm0, mm2

        ; 2 to that power, times y: n + r with a whole number n
        pfmul     mm0, mm1
        por       mm0, mm5                ; or the smallest number of all if x is 0, whatever y is
        pf2id     mm4, mm0                ; n
        movq      mm5, mm0
        pi2fd     mm1, mm4
        movd      mm3, q1
        pfsub     mm0, mm1                ; r
        movq      mm1, mm0
        pfmul     mm0, mm0                ; r^2
        movd      mm7, p1
        movq      mm2, mm0
        pfadd     mm0, mm3
        movq      mm3, mm2
        pfmul     mm2, mm7
        movd      mm7, p0
        pfmul     mm0, mm3
        movd      mm3, q0
        pfadd     mm2, mm7
        movd      mm7, two
        pfadd     mm0, mm3                ; Q
        pfmul     mm2, mm1                ; P
        pfsub     mm0, mm2                ; Q - P
        pfmul     mm2, mm7                ; 2 P
        pfrcp     mm1, mm0
        movd      mm7, one
        pfrcpit1  mm0, mm1
        pslld     mm4, 23
        pfrcpit2  mm0, mm1
        movd      mm3, mine
        pfmul     mm2, mm0
        movd      mm1, maxe
        pfadd     mm2, mm7                ; 2^r
        movq      mm0, mm5
        pfcmpge   mm5, mm3                ; not too small?
        pfcmpge   mm0, mm1                ; too great?
        movd      mm1, max
        paddd     mm4, mm2                ; times 2^n: n is simply added to the exponent
        pand      mm1, mm0
        pand      mm5, mm4
        pandn     mm0, mm5
        por       mm0, mm1
        pxor      mm0, mm6
        ret
_a_pow   endp

_TEXT   ends
        end
