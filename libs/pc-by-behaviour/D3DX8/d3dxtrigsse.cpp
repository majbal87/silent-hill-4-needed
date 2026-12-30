/* d3dxtrigsse.cpp: four sines and four cosines at once, for processors with SSE. Written anew from the library's code; tested by behaviour, not proven by bytes (../README.md). The name of the function and those of the constants
 * (without the numbers that Intel's compiler hangs on them) are the library's, all others are ours. The member also has vmlsAcos4, acos2_ss, sse_sin4 and sse_sincos; the program does not have them, and they are not here. */
#include "ssevec.h"

#define FOUR(name, f) SSE_CONST float name[4] = { f, f, f, f }

FOUR(MMSINVPI, 0.63661975f);            /* 2 / pi */
FOUR(MMSRSHIFT, 8388608.0f);            /* 2 to the power of 23: a float this big has no places behind the point */
/* pi / 2 in four parts. The first ones have few digits, so that their products with a small whole number are exact */
FOUR(MMSPI1, 1.5703125f);
FOUR(MMSPI2, 4.83751297e-4f);
FOUR(MMSPI3, 7.54953362e-8f);
FOUR(MMSPI4, 2.56334407e-12f);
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

SSE_CONST DWORD MMIABSMASK[4] = { 0x7fffffff, 0x7fffffff, 0x7fffffff, 0x7fffffff };
SSE_CONST DWORD MMISIGNMASK[4] = { 0x80000000, 0x80000000, 0x80000000, 0x80000000 };

#define MMIOCTMASK 0x007fffff           /* the digits of a float */

/* The sines and cosines of four angles in radians. All three must be aligned to 16 bytes; a result may go over the angles.
 * The angle without its sign is divided by pi/2: the quotient q, rounded to a whole number, says in which quarter of the circle it lies, the rest r (at most pi/4 to either side) goes into two polynomials. In every second
 * quarter sine and cosine change places. The bigger the angle, the worse the result: from 2^23 quarters on, q is no longer right. */
void sse_SinCos4(const float fAngles[4], float fSin[4], float fCos[4])
{
    __m128 vAngles = _mm_load_ps(fAngles);
    __m128 vAbs = _mm_and_ps(vAngles, M128(MMIABSMASK));
    __m128 vSign = _mm_and_ps(vAngles, M128(MMISIGNMASK));
    __m128 vShifted, vQ, vR, vR2, vS, vC, vOdd;
    __declspec(align(16)) DWORD dwOdd[4], dwSinSign[4], dwCosSign[4];
    DWORD dwQ[4];
    int i;

    vShifted = _mm_add_ps(_mm_mul_ps(vAbs, M128(MMSINVPI)), M128(MMSRSHIFT));       /* rounds: q now stands in the lowest digits */
    vQ = _mm_sub_ps(vShifted, M128(MMSRSHIFT));

    vR = _mm_sub_ps(vAbs, _mm_mul_ps(M128(MMSPI1), vQ));
    vR = _mm_sub_ps(vR, _mm_mul_ps(M128(MMSPI2), vQ));
    vR = _mm_sub_ps(vR, _mm_mul_ps(M128(MMSPI3), vQ));
    vR = _mm_sub_ps(vR, _mm_mul_ps(M128(MMSPI4), vQ));
    vR2 = _mm_mul_ps(vR, vR);

    /* Whole numbers of four lanes came only with SSE2, so this goes one by one. The quarters 0, 1, 2, 3 of the sine have the signs + + - -, those of the cosine + - - +. A 1 or 2 is shifted to the highest bits, the sign's */
    _mm_storeu_ps((float *)dwQ, vShifted);
    for (i = 0; i < 4; i++) {
        DWORD dwQuarter = dwQ[i] & MMIOCTMASK;
        DWORD dwOne = dwQuarter & 1;

        dwSinSign[i] = ((dwQuarter - dwOne) & 2) << 30;
        dwCosSign[i] = ((dwQuarter + dwOne) & 2) << 30;
        dwOdd[i] = dwOne << 30;                                                     /* as a float: 0 or 2 */
    }
    vOdd = _mm_cmpneq_ps(M128(dwOdd), _mm_setzero_ps());

    vS = _mm_add_ps(_mm_mul_ps(M128(MMSA3), vR2), M128(MMSA2));
    vS = _mm_add_ps(_mm_mul_ps(vS, vR2), M128(MMSA1));
    vS = _mm_add_ps(_mm_mul_ps(vS, vR2), M128(MMSA0));
    vS = _mm_mul_ps(vS, vR);

    vC = _mm_add_ps(_mm_mul_ps(M128(MMSB4), vR2), M128(MMSB3));
    vC = _mm_add_ps(_mm_mul_ps(vC, vR2), M128(MMSB2));
    vC = _mm_add_ps(_mm_mul_ps(vC, vR2), M128(MMSB1));
    vC = _mm_add_ps(_mm_mul_ps(vC, vR2), M128(MMSB0));

    /* (odd ? vC : vS) and (odd ? vS : vC), then the signs; that of the angle counts for the sine only */
    _mm_store_ps(fSin, _mm_xor_ps(_mm_or_ps(_mm_andnot_ps(vOdd, vS), _mm_and_ps(vOdd, vC)), _mm_xor_ps(M128(dwSinSign), vSign)));
    _mm_store_ps(fCos, _mm_xor_ps(_mm_or_ps(_mm_and_ps(vOdd, vS), _mm_andnot_ps(vOdd, vC)), M128(dwCosSign)));
}
