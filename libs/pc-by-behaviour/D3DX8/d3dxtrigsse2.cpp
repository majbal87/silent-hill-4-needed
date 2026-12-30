/* d3dxtrigsse2.cpp: sines and cosines for processors with SSE2: four angles at once, and one. Written anew from the library's code; tested by behaviour, not proven by bytes (../README.md). The names of the functions and those of
 * the constants (without the numbers that Intel's compiler hangs on them) are the library's, but for SINCOS0 to SINCOS4 and MMSPI; all others are ours. The member also has a sse2_atan2; the program does not have it, and it is not here. */
#include "ssevec.h"
#include <emmintrin.h>

#define FOUR(name, f) SSE_CONST float name[4] = { f, f, f, f }

FOUR(MMSINVPI, 0.63661975f);            /* 2 / pi */
FOUR(MMSRSHIFT, 8388608.0f);            /* 2 to the power of 23: a float this big has no places behind the point */
/* pi / 2 in four parts. The first ones have few digits, so that their products with a small whole number are exact */
SSE_CONST float MMSPI[4] = { 1.5703125f, 4.83751297e-4f, 7.54953362e-8f, 2.56334407e-12f };
/* sin r = r * (A0 + A1 r^2 + A2 r^4 + A3 r^6), cos r = B0 + B1 r^2 + B2 r^4 + B3 r^6 + B4 r^8 */
FOUR(MMSA0, 1.0f);
FOUR(MMSA1, -0.166666552f);
FOUR(MMSA2, 8.3321603e-3f);
FOUR(MMSA3, -1.95152825e-4f);
FOUR(MMSB0, 1.0f);
FOUR(MMSB1, -0.5f);
FOUR(MMSB2, 4.16666456e-2f);
FOUR(MMSB3, -1.38873165e-3f);
FOUR(MMSB4, 2.44331568e-5f);
/* The same for sse2_sincos: the sine's in the lanes 0 and 2, the cosine's in 1 and 3 */
SSE_CONST float SINCOS0[4] = { 0.0f, 1.0f, 0.0f, 1.0f };
SSE_CONST float SINCOS1[4] = { 1.0f, -0.5f, 1.0f, -0.5f };
SSE_CONST float SINCOS2[4] = { -0.166666552f, 4.16666456e-2f, -0.166666552f, 4.16666456e-2f };
SSE_CONST float SINCOS3[4] = { 8.3321603e-3f, -1.38873165e-3f, 8.3321603e-3f, -1.38873165e-3f };
SSE_CONST float SINCOS4[4] = { -1.95152825e-4f, 2.44331568e-5f, -1.95152825e-4f, 2.44331568e-5f };

SSE_CONST DWORD MMIABSMASK[4] = { 0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff };
SSE_CONST DWORD MMISIGNMASK[4] = { 0x80000000, 0x80000000, 0x80000000, 0x80000000 };
SSE_CONST DWORD MMIOCTMASK[4] = { 0x007fffff, 0x007fffff, 0x007fffff, 0x007fffff };     /* the digits of a float */
SSE_CONST DWORD MMIPARMASK[4] = { 1, 1, 1, 1 };
SSE_CONST DWORD MMITWOMASK[4] = { 2, 2, 2, 2 };

#define M128I(numbers)  (*(const __m128i *)(numbers))
#define AS_INT(v)       (*(__m128i *)&(v))      /* the same bits, seen as four whole numbers, and back */
#define AS_FLOAT(v)     (*(__m128 *)&(v))

/* In which quarter of the circle an angle lies says the number q. The quarters 0, 1, 2, 3 of the sine have the signs + + - -, those of the cosine + - - +, and in every second one sine and cosine change places.
 * vShifted: q in the lowest digits of a float. Gives the signs as the highest bit of each lane, and in *pvOdd all bits of a lane where q is odd */
static __forceinline void QuarterSigns(__m128 vShifted, __m128 *pvOdd, __m128 *pvSinSign, __m128 *pvCosSign)
{
    __m128i vQuarter = _mm_and_si128(AS_INT(vShifted), M128I(MMIOCTMASK));
    __m128i vOne = _mm_and_si128(vQuarter, M128I(MMIPARMASK));
    __m128i vSin = _mm_slli_epi32(_mm_and_si128(_mm_sub_epi32(vQuarter, vOne), M128I(MMITWOMASK)), 30);
    __m128i vCos = _mm_slli_epi32(_mm_and_si128(_mm_add_epi32(vQuarter, vOne), M128I(MMITWOMASK)), 30);

    vOne = _mm_slli_epi32(vOne, 30);                                                /* as a float: 0 or 2 */
    *pvOdd = _mm_cmpneq_ps(AS_FLOAT(vOne), _mm_setzero_ps());
    *pvSinSign = AS_FLOAT(vSin);
    *pvCosSign = AS_FLOAT(vCos);
}

/* Cosine, sine, cosine, sine of one angle, which must stand in all four lanes. The way is that of sse2_SinCos4 below. The parts of pi/2 go through all lanes in turn, so that each lane takes them off in another order; the
 * last digit of the two sines, or of the two cosines, can therefore differ */
__m128 __stdcall sse2_sincos(__m128 vAngle)
{
    __m128 vAbs = _mm_and_ps(vAngle, M128(MMIABSMASK));
    __m128 vSign = _mm_and_ps(vAngle, M128(MMISIGNMASK));
    __m128 vShifted = _mm_add_ps(_mm_mul_ps(vAbs, M128(MMSINVPI)), M128(MMSRSHIFT));
    __m128 vPart = _mm_mul_ps(M128(MMSPI), _mm_sub_ps(vShifted, M128(MMSRSHIFT)));
    __m128 vR, vR2, vOdd, vSinSign, vCosSign, vBoth;

    vR = _mm_sub_ps(vAbs, vPart);
    vPart = ROTATE(vPart);
    vR = _mm_sub_ps(vR, vPart);
    vPart = ROTATE(vPart);
    vR = _mm_sub_ps(vR, vPart);
    vPart = ROTATE(vPart);
    vR = _mm_sub_ps(vR, vPart);
    vR2 = _mm_mul_ps(vR, vR);
    QuarterSigns(vShifted, &vOdd, &vSinSign, &vCosSign);
    vSinSign = _mm_xor_ps(vSinSign, vSign);

    vBoth = _mm_add_ps(_mm_mul_ps(M128(SINCOS4), vR2), M128(SINCOS3));
    vBoth = _mm_add_ps(_mm_mul_ps(vBoth, vR2), M128(SINCOS2));
    vBoth = _mm_add_ps(_mm_mul_ps(vBoth, vR2), M128(SINCOS1));
    vBoth = _mm_mul_ps(vBoth, _mm_unpacklo_ps(vR, vR2));                            /* the sine's times r, the cosine's times r^2 */
    vBoth = _mm_add_ps(vBoth, M128(SINCOS0));

    /* The result is to be cosine, sine. The sine's polynomial stands in front: where q is odd it gives the cosine, and the lanes are right; where q is even they change places */
    vR2 = _mm_andnot_ps(vOdd, vBoth);
    vBoth = _mm_or_ps(_mm_and_ps(vOdd, vBoth), SWAP_PAIRS(vR2));
    return _mm_xor_ps(vBoth, _mm_unpacklo_ps(vCosSign, vSinSign));
}

/* The sines and cosines of four angles in radians. All three must be aligned to 16 bytes; a result may go over the angles.
 * The angle without its sign is divided by pi/2: the quotient q, rounded to a whole number, says in which quarter of the circle it lies, the rest r (at most pi/4 to either side) goes into two polynomials. The bigger the
 * angle, the worse the result: from 2^23 quarters on, q is no longer right. */
void sse2_SinCos4(const float fAngles[4], float fSin[4], float fCos[4])
{
    __m128 vAngles = _mm_load_ps(fAngles);
    __m128 vAbs = _mm_and_ps(vAngles, M128(MMIABSMASK));
    __m128 vSign = _mm_and_ps(vAngles, M128(MMISIGNMASK));
    __m128 vShifted, vQ, vR, vR2, vS, vC, vOdd, vSinSign, vCosSign;

    vShifted = _mm_add_ps(_mm_mul_ps(vAbs, M128(MMSINVPI)), M128(MMSRSHIFT));       /* rounds: q now stands in the lowest digits */
    vQ = _mm_sub_ps(vShifted, M128(MMSRSHIFT));

    vR = _mm_sub_ps(vAbs, _mm_mul_ps(_mm_set_ps1(MMSPI[0]), vQ));
    vR = _mm_sub_ps(vR, _mm_mul_ps(_mm_set_ps1(MMSPI[1]), vQ));
    vR = _mm_sub_ps(vR, _mm_mul_ps(_mm_set_ps1(MMSPI[2]), vQ));
    vR = _mm_sub_ps(vR, _mm_mul_ps(_mm_set_ps1(MMSPI[3]), vQ));
    vR2 = _mm_mul_ps(vR, vR);
    QuarterSigns(vShifted, &vOdd, &vSinSign, &vCosSign);

    vS = _mm_add_ps(_mm_mul_ps(M128(MMSA3), vR2), M128(MMSA2));
    vS = _mm_add_ps(_mm_mul_ps(vS, vR2), M128(MMSA1));
    vS = _mm_add_ps(_mm_mul_ps(vS, vR2), M128(MMSA0));
    vS = _mm_mul_ps(vS, vR);

    vC = _mm_add_ps(_mm_mul_ps(M128(MMSB4), vR2), M128(MMSB3));
    vC = _mm_add_ps(_mm_mul_ps(vC, vR2), M128(MMSB2));
    vC = _mm_add_ps(_mm_mul_ps(vC, vR2), M128(MMSB1));
    vC = _mm_add_ps(_mm_mul_ps(vC, vR2), M128(MMSB0));

    /* (odd ? vC : vS) and (odd ? vS : vC), then the signs; that of the angle counts for the sine only */
    _mm_store_ps(fSin, _mm_xor_ps(_mm_or_ps(_mm_andnot_ps(vOdd, vS), _mm_and_ps(vOdd, vC)), _mm_xor_ps(vSinSign, vSign)));
    _mm_store_ps(fCos, _mm_xor_ps(_mm_or_ps(_mm_and_ps(vOdd, vS), _mm_andnot_ps(vOdd, vC)), vCosSign));
}
