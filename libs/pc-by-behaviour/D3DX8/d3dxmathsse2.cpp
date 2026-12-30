/* d3dxmathsse2.cpp: vectors, planes and matrices for processors with SSE2. Written anew from the library's code; tested by behaviour, not proven by bytes (../README.md). Nearly everything stands in d3dxmath_both.inl; only the two
 * rotations are the program's from this member alone. The member also has a sse2_D3DXVec2Normalize; the program does not have it, and it is not here. */
#include "ssevec.h"

#define NAME(function) sse2_##function
#include "d3dxmath_both.inl"

__m128 __stdcall sse2_sincos(__m128 vAngle);                                /* d3dxtrigsse2.cpp: cosine, sine, cosine, sine */

/* The matrix that turns about the x axis; the angle in radians */
D3DXMATRIX *WINAPI sse2_D3DXMatrixRotationX(D3DXMATRIX *pOut, FLOAT Angle)
{
    SSE_CONST DWORD _sign_mask_[4] = { 0x80000000, 0, 0, 0 };
    SSE_CONST float _m128_0001_[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    SSE_CONST float _m128_1000_[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    __m128 vCosSin = sse2_sincos(LOAD_SPLAT(&Angle));

    STORE4(pOut->m[0], M128(_m128_1000_));
    pOut->_21 = 0.0f;
    _mm_storel_pi((__m64 *)&pOut->_22, vCosSin);                                    /* cos, sin */
    pOut->_24 = pOut->_31 = 0.0f;
    _mm_storel_pi((__m64 *)&pOut->_32, _mm_xor_ps(SWAP_PAIRS(vCosSin), M128(_sign_mask_)));     /* -sin, cos */
    pOut->_34 = 0.0f;
    STORE4(pOut->m[3], M128(_m128_0001_));
    return pOut;
}

/* The matrix that turns about the y axis; the angle in radians */
D3DXMATRIX *WINAPI sse2_D3DXMatrixRotationY(D3DXMATRIX *pOut, FLOAT Angle)
{
    SSE_CONST float _m128_0001_[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    SSE_CONST float _m128_0100_[4] = { 0.0f, 1.0f, 0.0f, 0.0f };
    SSE_CONST DWORD _sign_mask_[4] = { 0, 0, 0x80000000, 0 };
    SSE_CONST DWORD _m128_1010_[4] = { 0xffffffff, 0, 0xffffffff, 0 };
    __m128 vCosSin = sse2_sincos(LOAD_SPLAT(&Angle));

    vCosSin = _mm_and_ps(SWIZZLE(vCosSin, 0, 0, 1, 1), M128(_m128_1010_));          /* cos, 0, sin, 0 */
    STORE4(pOut->m[0], _mm_xor_ps(M128(_sign_mask_), vCosSin));                     /* cos, 0, -sin, 0 */
    STORE4(pOut->m[1], M128(_m128_0100_));
    STORE4(pOut->m[2], SWIZZLE(vCosSin, 2, 1, 0, 1));                               /* sin, 0, cos, 0 */
    STORE4(pOut->m[3], M128(_m128_0001_));
    return pOut;
}
