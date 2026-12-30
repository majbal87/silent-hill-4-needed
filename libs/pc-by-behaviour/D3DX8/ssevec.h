/* ssevec.h: what the SSE and SSE2 files of D3DX's mathematics share here. A register of these processors holds four floats, its lanes; lane 0 is the lowest and stands first in memory. The names in this file are ours.
 * All of these files are tested by behaviour, not proven by bytes: see ../README.md. */
#ifndef SSEVEC_H
#define SSEVEC_H
#include "d3dxmath.h"
#include <xmmintrin.h>

#define SSE_CONST static const __declspec(align(16))

/* The lanes x, y, z, w (numbers from 0 to 3) of v, in this order */
#define SWIZZLE(v, x, y, z, w)  _mm_shuffle_ps(v, v, _MM_SHUFFLE(w, z, y, x))
#define SPLAT(v, lane)          SWIZZLE(v, lane, lane, lane, lane)
#define ROTATE(v)               SWIZZLE(v, 1, 2, 3, 0)      /* every lane takes its right neighbour */
#define SWAP_HALVES(v)          SWIZZLE(v, 2, 3, 0, 1)
#define SWAP_PAIRS(v)           SWIZZLE(v, 1, 0, 3, 2)

/* Four floats of a constant as a register */
#define M128(floats)            (*(const __m128 *)(floats))

/* A row of a matrix, a vector of four, a plane, a quaternion. They need not be aligned */
#define LOAD4(p)                _mm_loadu_ps((const float *)(p))
#define STORE4(p, v)            _mm_storeu_ps((float *)(p), v)
#define LOAD_SPLAT(p)           _mm_load1_ps(p)

/* A vector of three in the lanes z, 0, x, y: this way it takes one load of a float and one of two, and nothing behind it is read */
static __forceinline __m128 LoadZ0XY(const D3DXVECTOR3 *pV)
{
    return _mm_loadh_pi(_mm_load_ss(&pV->z), (const __m64 *)&pV->x);
}

static __forceinline void StoreZ0XY(D3DXVECTOR3 *pOut, __m128 v)
{
    _mm_storeh_pi((__m64 *)&pOut->x, v);
    _mm_store_ss(&pOut->z, v);
}

/* The lanes 0, 1, 2 as a vector of three */
static __forceinline void StoreXYZ(D3DXVECTOR3 *pOut, __m128 v)
{
    _mm_storel_pi((__m64 *)&pOut->x, v);
    _mm_store_ss(&pOut->z, _mm_movehl_ps(v, v));
}

/* 1 / sqrt(x) in lane 0. The processor's own answer r is good to about 12 bits; one step of Newton's method, 0.5 * r * (3 - x*r*r), doubles that */
static __forceinline __m128 ReciprocalSqrt(__m128 x)
{
    __m128 r = _mm_rsqrt_ss(x);
    __m128 rest = _mm_sub_ss(_mm_set_ss(3.0f), _mm_mul_ss(_mm_mul_ss(x, r), r));

    return _mm_mul_ss(_mm_mul_ss(_mm_set_ss(0.5f), r), rest);
}

/* 1 / x in lane 0, the same way: r + r - x*r*r */
static __forceinline __m128 Reciprocal(__m128 x)
{
    __m128 r = _mm_rcp_ss(x);

    return _mm_sub_ss(_mm_add_ss(r, r), _mm_mul_ss(_mm_mul_ss(r, x), r));
}

/* Brings a vector of four to the length 1. A vector of zeros becomes four NaNs: nothing asks for it. The step of Newton's method is that of ReciprocalSqrt, but multiplied in another order, which can change the last digit */
static __forceinline void Normalize4(float *pOut, const float *pV)
{
    __m128 v = LOAD4(pV);
    __m128 vSquares = _mm_mul_ps(v, v);
    __m128 vLengthSq = _mm_add_ss(_mm_add_ss(vSquares, SPLAT(vSquares, 1)), _mm_add_ss(SPLAT(vSquares, 2), SPLAT(vSquares, 3)));
    __m128 r = _mm_rsqrt_ss(vLengthSq);
    __m128 vFactor = _mm_sub_ss(_mm_set_ss(3.0f), _mm_mul_ss(vLengthSq, _mm_mul_ss(r, r)));

    vFactor = _mm_mul_ss(_mm_mul_ss(vFactor, _mm_set_ss(0.5f)), r);
    STORE4(pOut, _mm_mul_ps(v, SPLAT(vFactor, 0)));
}

#endif
