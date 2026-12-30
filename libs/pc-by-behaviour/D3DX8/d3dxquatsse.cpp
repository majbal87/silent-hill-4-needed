/* d3dxquatsse.cpp: quaternions for processors with SSE. Written anew from the library's code; tested by behaviour, not proven by bytes (../README.md). The names of the functions and of the constants are the library's (without the
 * numbers that Intel's compiler hangs on the constants), all others are ours. */
#include "ssevec.h"
#include <math.h>

void sse_SinCos4(const float fAngles[4], float fSin[4], float fCos[4]);        /* d3dxtrigsse.cpp */

#define NAME(function) sse_##function
#include "d3dxquat_both.inl"

/* The product of two quaternions, "first Q1, then Q2". Each number of Q2 is multiplied with all of Q1, brought into the right order, and the signs that the rule asks for come from three masks (p: plus, m: minus; the
 * highest lane first) */
D3DXQUATERNION *WINAPI sse_D3DXQuaternionMultiply(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2)
{
    SSE_CONST DWORD _mpmp_sign_mask_[4] = { 0, 0x80000000, 0, 0x80000000 };
    SSE_CONST DWORD _mmpp_sign_mask_[4] = { 0, 0, 0x80000000, 0x80000000 };
    SSE_CONST DWORD _mppm_sign_mask_[4] = { 0x80000000, 0, 0, 0x80000000 };
    __m128 q1 = LOAD4(pQ1);
    __m128 q2 = LOAD4(pQ2);
    __m128 vSum = _mm_mul_ps(SPLAT(q2, 3), q1);

    vSum = _mm_add_ps(vSum, _mm_mul_ps(_mm_xor_ps(SPLAT(q2, 0), M128(_mpmp_sign_mask_)), SWIZZLE(q1, 3, 2, 1, 0)));
    vSum = _mm_add_ps(vSum, _mm_mul_ps(_mm_xor_ps(SPLAT(q2, 1), M128(_mmpp_sign_mask_)), SWIZZLE(q1, 2, 3, 0, 1)));
    vSum = _mm_add_ps(vSum, _mm_mul_ps(_mm_xor_ps(SPLAT(q2, 2), M128(_mppm_sign_mask_)), SWIZZLE(q1, 1, 0, 3, 2)));
    STORE4(pOut, vSum);
    return pOut;
}

/* Brings a quaternion to the length 1. Zeros become NaNs */
D3DXQUATERNION *WINAPI sse_D3DXQuaternionNormalize(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    Normalize4(&pOut->x, &pQ->x);
    return pOut;
}

/* The quaternion that undoes pQ: x, y and z with the other sign, all divided by the sum of the squares */
D3DXQUATERNION *WINAPI sse_D3DXQuaternionInverse(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    SSE_CONST float _mul_[4] = { -1.0f, -1.0f, -1.0f, 1.0f };
    __m128 q = LOAD4(pQ);
    __m128 vSquares = _mm_mul_ps(q, q);
    __m128 vPairs = _mm_add_ps(vSquares, _mm_movehl_ps(vSquares, vSquares));        /* x^2 + z^2, y^2 + w^2 */
    __m128 vLengthSq = _mm_add_ss(vPairs, SPLAT(vPairs, 1));
    __m128 vFactor = Reciprocal(vLengthSq);

    STORE4(pOut, _mm_mul_ps(_mm_mul_ps(q, M128(_mul_)), SPLAT(vFactor, 0)));
    return pOut;
}
