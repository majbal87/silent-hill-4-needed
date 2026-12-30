/* d3dxmathsse.cpp: vectors, planes and matrices for processors with SSE. Written anew from the library's code; tested by behaviour, not proven by bytes (../README.md). What stands here the program has only once, and uses it on
 * processors with SSE2 too; the rest is in d3dxmath_both.inl. The names of the functions, of their parameters and of the constants are the library's or the SDK's, all others are ours. The member also has a
 * sse_D3DXVec2Normalize, sse_D3DXMatrixRotationX, sse_D3DXMatrixRotationY and sse_D3DXColorAdjustSaturation; the program does not have them, and they are not here. */
#include "ssevec.h"

#define NAME(function) sse_##function
#include "d3dxmath_both.inl"

/* A vector of two in the lanes 0 and 1, zeros behind it */
static __forceinline __m128 LoadXY(const D3DXVECTOR2 *pV)
{
    return _mm_loadl_pi(_mm_setzero_ps(), (const __m64 *)&pV->x);
}

static __forceinline void StoreXY(D3DXVECTOR2 *pOut, __m128 v)
{
    _mm_storel_pi((__m64 *)&pOut->x, v);
}

/* ---------------------------------------------------------------- vectors of two times a matrix */
/* What sse_D3DXVec2Transform and sse_D3DXVec2TransformCoord share */
static __forceinline __m128 TransformPoint2(const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    __m128 v = _mm_add_ps(_mm_mul_ps(LOAD_SPLAT(&pV->x), LOAD4(pM->m[0])), LOAD4(pM->m[3]));

    return _mm_add_ps(v, _mm_mul_ps(LOAD_SPLAT(&pV->y), LOAD4(pM->m[1])));
}

/* (x, y, 0, 1) times the matrix, all four numbers of the result */
D3DXVECTOR4 *WINAPI sse_D3DXVec2Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    STORE4(pOut, TransformPoint2(pV, pM));
    return pOut;
}

/* The same, and then divided by w.
 * BUG (original): 1 / w is to be worked out from the processor's estimate r with a step of Newton's method, r + r - r*r*w. The library's code does the step, but then takes only its last part, r*r*w. That is about 1 / w too,
 * but instead of a much better number than r it is a worse one: its error is twice that of r. sse_D3DXVec3TransformCoord does it right. (The part of the step that nobody uses is left out here) */
D3DXVECTOR2 *WINAPI sse_D3DXVec2TransformCoord(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    __m128 v = TransformPoint2(pV, pM);
    __m128 r = _mm_rcp_ps(v);

    r = _mm_mul_ps(_mm_mul_ps(r, r), v);
    StoreXY(pOut, _mm_mul_ps(v, SPLAT(r, 3)));
    return pOut;
}

/* Turns a direction: x * row 0 + y * row 1 */
D3DXVECTOR2 *WINAPI sse_D3DXVec2TransformNormal(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    StoreXY(pOut, _mm_add_ps(_mm_mul_ps(LOAD_SPLAT(&pV->x), LOAD4(pM->m[0])), _mm_mul_ps(LOAD_SPLAT(&pV->y), LOAD4(pM->m[1]))));
    return pOut;
}

/* Brings a vector to the length 1. Zeros become NaNs, other than in sse_D3DXVec3Normalize */
D3DXVECTOR4 *WINAPI sse_D3DXVec4Normalize(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV)
{
    Normalize4(&pOut->x, &pV->x);
    return pOut;
}

/* ---------------------------------------------------------------- curves: four vectors, each times a weight that depends on s */
/* The weights are polynomials: K0 + K1 s + K2 s^2 + K3 s^3, one in each lane */
SSE_CONST float _CRS0_[4] = { 0.0f, 1.0f, 0.0f, 0.0f };                     /* Catmull-Rom */
SSE_CONST float _CRS1_[4] = { -0.5f, 0.0f, 0.5f, 0.0f };
SSE_CONST float _CRS2_[4] = { 1.0f, -2.5f, 2.0f, -0.5f };
SSE_CONST float _CRS3_[4] = { -0.5f, 1.5f, -1.5f, 0.5f };
SSE_CONST float _HS0_[4] = { 1.0f, 0.0f, 0.0f, 0.0f };                      /* Hermite */
SSE_CONST float _HS1_[4] = { 0.0f, 1.0f, 0.0f, 0.0f };
SSE_CONST float _HS2_[4] = { -3.0f, -2.0f, 3.0f, -1.0f };
SSE_CONST float _HS3_[4] = { 2.0f, 1.0f, -2.0f, 1.0f };

/* The weights of the points V1 to V4 of a Catmull-Rom curve */
static __forceinline __m128 CatmullRomWeights(const FLOAT *ps)
{
    __m128 s = _mm_load_ss(ps);
    __m128 s2 = _mm_mul_ss(s, s);
    __m128 s3 = _mm_mul_ss(s, s2);
    __m128 vWeights = _mm_add_ps(_mm_mul_ps(SPLAT(s, 0), M128(_CRS1_)), M128(_CRS0_));

    vWeights = _mm_add_ps(vWeights, _mm_mul_ps(SPLAT(s2, 0), M128(_CRS2_)));
    return _mm_add_ps(vWeights, _mm_mul_ps(SPLAT(s3, 0), M128(_CRS3_)));
}

/* The weights of V1, T1, V2, T2 of a Hermite curve */
static __forceinline __m128 HermiteWeights(const FLOAT *ps)
{
    __m128 s = _mm_load_ss(ps);
    __m128 s2 = _mm_mul_ss(s, s);
    __m128 s3 = _mm_mul_ss(s, s2);
    __m128 vWeights = _mm_add_ss(_mm_mul_ps(SPLAT(s, 0), M128(_HS1_)), M128(_HS0_));

    vWeights = _mm_add_ps(vWeights, _mm_mul_ps(SPLAT(s2, 0), M128(_HS2_)));
    return _mm_add_ps(vWeights, _mm_mul_ps(SPLAT(s3, 0), M128(_HS3_)));
}

/* The sum of four vectors, each times its weight */
static __forceinline __m128 Blend(const __m128 &vWeights, const __m128 &v1, const __m128 &v2, const __m128 &v3, const __m128 &v4)
{
    __m128 v = _mm_add_ps(_mm_mul_ps(v1, SPLAT(vWeights, 0)), _mm_mul_ps(v2, SPLAT(vWeights, 1)));

    v = _mm_add_ps(v, _mm_mul_ps(v3, SPLAT(vWeights, 2)));
    return _mm_add_ps(v, _mm_mul_ps(v4, SPLAT(vWeights, 3)));
}

/* The same for vectors of two; two of them fit into one register, so the order of the sum is (1 + 3) + (2 + 4) */
static __forceinline __m128 Blend2(__m128 vWeights, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, const D3DXVECTOR2 *pV4)
{
    __m128 v = _mm_add_ps(_mm_mul_ps(_mm_loadh_pi(LoadXY(pV1), (const __m64 *)pV2), SWIZZLE(vWeights, 0, 0, 1, 1)), _mm_mul_ps(_mm_loadh_pi(LoadXY(pV3), (const __m64 *)pV4), SWIZZLE(vWeights, 2, 2, 3, 3)));

    return _mm_add_ps(v, _mm_movehl_ps(v, v));
}

/* The point at s on the Catmull-Rom curve from V2 (s = 0) to V3 (s = 1); V1 and V4 are the points before and after. Here for vectors of two, below for three and four */
D3DXVECTOR2 *WINAPI sse_D3DXVec2CatmullRom(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, const D3DXVECTOR2 *pV4, FLOAT s)
{
    StoreXY(pOut, Blend2(CatmullRomWeights(&s), pV1, pV2, pV3, pV4));
    return pOut;
}

/* The same for vectors of three */
D3DXVECTOR3 *WINAPI sse_D3DXVec3CatmullRom(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, const D3DXVECTOR3 *pV4, FLOAT s)
{
    StoreZ0XY(pOut, Blend(CatmullRomWeights(&s), LoadZ0XY(pV1), LoadZ0XY(pV2), LoadZ0XY(pV3), LoadZ0XY(pV4)));
    return pOut;
}

/* The same for vectors of four */
D3DXVECTOR4 *WINAPI sse_D3DXVec4CatmullRom(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, const D3DXVECTOR4 *pV4, FLOAT s)
{
    STORE4(pOut, Blend(CatmullRomWeights(&s), LOAD4(pV1), LOAD4(pV2), LOAD4(pV3), LOAD4(pV4)));
    return pOut;
}

/* The point at s on the Hermite curve from V1 (s = 0), left with the tangent T1, to V2 (s = 1), reached with the tangent T2. Here for vectors of two, below for three and four */
D3DXVECTOR2 *WINAPI sse_D3DXVec2Hermite(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pT1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pT2, FLOAT s)
{
    StoreXY(pOut, Blend2(HermiteWeights(&s), pV1, pT1, pV2, pT2));
    return pOut;
}

/* The same for vectors of three */
D3DXVECTOR3 *WINAPI sse_D3DXVec3Hermite(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pT1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pT2, FLOAT s)
{
    StoreZ0XY(pOut, Blend(HermiteWeights(&s), LoadZ0XY(pV1), LoadZ0XY(pT1), LoadZ0XY(pV2), LoadZ0XY(pT2)));
    return pOut;
}

/* The same for vectors of four */
D3DXVECTOR4 *WINAPI sse_D3DXVec4Hermite(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pT1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pT2, FLOAT s)
{
    STORE4(pOut, Blend(HermiteWeights(&s), LOAD4(pV1), LOAD4(pT1), LOAD4(pV2), LOAD4(pT2)));
    return pOut;
}

/* ---------------------------------------------------------------- a point in a triangle */
/* V1 + f (V2 - V1) + g (V3 - V1), for registers */
static __forceinline __m128 BaryCentric(__m128 v1, __m128 v2, __m128 v3, const FLOAT *pf, const FLOAT *pg)
{
    __m128 v = _mm_add_ps(_mm_mul_ps(_mm_sub_ps(v2, v1), LOAD_SPLAT(pf)), v1);

    return _mm_add_ps(v, _mm_mul_ps(_mm_sub_ps(v3, v1), LOAD_SPLAT(pg)));
}

/* The point V1 + f (V2 - V1) + g (V3 - V1). Here for vectors of two, below for three and four */
D3DXVECTOR2 *WINAPI sse_D3DXVec2BaryCentric(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT f, FLOAT g)
{
    StoreXY(pOut, BaryCentric(LoadXY(pV1), LoadXY(pV2), LoadXY(pV3), &f, &g));
    return pOut;
}

/* The same for vectors of three */
D3DXVECTOR3 *WINAPI sse_D3DXVec3BaryCentric(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT f, FLOAT g)
{
    StoreZ0XY(pOut, BaryCentric(LoadZ0XY(pV1), LoadZ0XY(pV2), LoadZ0XY(pV3), &f, &g));
    return pOut;
}

/* The same for vectors of four */
D3DXVECTOR4 *WINAPI sse_D3DXVec4BaryCentric(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT f, FLOAT g)
{
    STORE4(pOut, BaryCentric(LOAD4(pV1), LOAD4(pV2), LOAD4(pV3), &f, &g));
    return pOut;
}

/* ---------------------------------------------------------------- a plane and a line */
/* z*c + x*a + y*b, from products that stand in the lanes z, 0, x, y */
static __forceinline __m128 AddZ0XY(__m128 vProducts)
{
    return _mm_add_ss(_mm_add_ss(vProducts, SPLAT(vProducts, 2)), SPLAT(vProducts, 3));
}

/* Where the straight line through V1 and V2 meets a plane. NULL, and nothing written, if it runs along the plane (or if a number is NaN) */
D3DXVECTOR3 *WINAPI sse_D3DXPlaneIntersectLine(D3DXVECTOR3 *pOut, const D3DXPLANE *pP, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2)
{
    __m128 vPlane = LOAD4(pP);
    __m128 vNormal = SWAP_HALVES(vPlane);                                           /* c, d, a, b, to go with z, 0, x, y */
    __m128 v1 = LoadZ0XY(pV1), v2 = LoadZ0XY(pV2);
    __m128 vDot1 = AddZ0XY(_mm_mul_ps(v1, vNormal));
    __m128 vDot2 = AddZ0XY(_mm_mul_ps(vNormal, v2));
    __m128 vSlope = _mm_sub_ss(vDot1, vDot2);
    __m128 vPart;

    if (_mm_comieq_ss(vSlope, _mm_setzero_ps()))
        return NULL;
    vPart = _mm_mul_ss(_mm_add_ss(vDot1, SPLAT(vPlane, 3)), Reciprocal(vSlope));    /* how far along from V1 (0) to V2 (1) */
    StoreZ0XY(pOut, _mm_add_ps(v1, _mm_mul_ps(SPLAT(vPart, 0), _mm_sub_ps(v2, v1))));
    return pOut;
}
