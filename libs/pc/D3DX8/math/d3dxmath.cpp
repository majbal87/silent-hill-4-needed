/* d3dxmath.cpp: vectors, matrices, quaternions and planes in C, and 72 functions with the SDK's names: 57 only jump through a table, 15 are ordinary C++ (LookAt, Perspective, Ortho, ColorAdjust, FresnelTerm). Microsoft's own part of D3DX; written anew from the library's code.
 * The names of the functions are the library's. d3dxmath.h says how the sets of functions go together.
 * What holds everywhere: a vector is a row and stands to the left of the matrix, so M1 * M2 means first M1, then M2, and a matrix moves things by its fourth row. Angles are in radians. A function returns pOut, and
 * pOut may be one of the arguments unless its comment says otherwise. */
#include <math.h>
#include <float.h>
#include "d3dxmath.h"

/* The name of the SDK is nothing but a jump through the table: the arguments lie ready for the function there, so it is written by hand. At first the table leads to init_, which asks for the processor,
 * fills the table and calls the right function through it */
#define THROUGH_TABLE(type, name, parameters, arguments)                \
    type WINAPI init_D3DX##name parameters                              \
    {                                                                   \
        D3DXCpuOptimizations(TRUE);                                     \
        return g_D3DXFastTable.pfn##name arguments;                     \
    }                                                                   \
    __declspec(naked) type WINAPI D3DX##name parameters                 \
    {                                                                   \
        __asm jmp g_D3DXFastTable.pfn##name                             \
    }

/* All functions that go through the table, before their definition, because the tables stand at the top */
#define DECLARE(type, name, parameters) type WINAPI init_D3DX##name parameters; type WINAPI c_D3DX##name parameters;
DECLARE(D3DXVECTOR2 *, Vec2Normalize, (D3DXVECTOR2 *, const D3DXVECTOR2 *))
DECLARE(D3DXVECTOR2 *, Vec2Hermite, (D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, FLOAT))
DECLARE(D3DXVECTOR2 *, Vec2CatmullRom, (D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, FLOAT))
DECLARE(D3DXVECTOR2 *, Vec2BaryCentric, (D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, FLOAT, FLOAT))
DECLARE(D3DXVECTOR4 *, Vec2Transform, (D3DXVECTOR4 *, const D3DXVECTOR2 *, const D3DXMATRIX *))
DECLARE(D3DXVECTOR2 *, Vec2TransformCoord, (D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXMATRIX *))
DECLARE(D3DXVECTOR2 *, Vec2TransformNormal, (D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXMATRIX *))
DECLARE(D3DXVECTOR3 *, Vec3Normalize, (D3DXVECTOR3 *, const D3DXVECTOR3 *))
DECLARE(D3DXVECTOR3 *, Vec3Hermite, (D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, FLOAT))
DECLARE(D3DXVECTOR3 *, Vec3CatmullRom, (D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, FLOAT))
DECLARE(D3DXVECTOR3 *, Vec3BaryCentric, (D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, FLOAT, FLOAT))
DECLARE(D3DXVECTOR4 *, Vec3Transform, (D3DXVECTOR4 *, const D3DXVECTOR3 *, const D3DXMATRIX *))
DECLARE(D3DXVECTOR3 *, Vec3TransformCoord, (D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXMATRIX *))
DECLARE(D3DXVECTOR3 *, Vec3TransformNormal, (D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXMATRIX *))
DECLARE(D3DXVECTOR3 *, Vec3Project, (D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DVIEWPORT8 *, const D3DXMATRIX *, const D3DXMATRIX *, const D3DXMATRIX *))
DECLARE(D3DXVECTOR3 *, Vec3Unproject, (D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DVIEWPORT8 *, const D3DXMATRIX *, const D3DXMATRIX *, const D3DXMATRIX *))
DECLARE(D3DXVECTOR4 *, Vec4Cross, (D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *))
DECLARE(D3DXVECTOR4 *, Vec4Normalize, (D3DXVECTOR4 *, const D3DXVECTOR4 *))
DECLARE(D3DXVECTOR4 *, Vec4Hermite, (D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, FLOAT))
DECLARE(D3DXVECTOR4 *, Vec4CatmullRom, (D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, FLOAT))
DECLARE(D3DXVECTOR4 *, Vec4BaryCentric, (D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, FLOAT, FLOAT))
DECLARE(D3DXVECTOR4 *, Vec4Transform, (D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXMATRIX *))
DECLARE(FLOAT, MatrixfDeterminant, (const D3DXMATRIX *))
DECLARE(D3DXMATRIX *, MatrixMultiply, (D3DXMATRIX *, const D3DXMATRIX *, const D3DXMATRIX *))
DECLARE(D3DXMATRIX *, MatrixTranspose, (D3DXMATRIX *, const D3DXMATRIX *))
DECLARE(D3DXMATRIX *, MatrixMultiplyTranspose, (D3DXMATRIX *, const D3DXMATRIX *, const D3DXMATRIX *))
DECLARE(D3DXMATRIX *, MatrixInverse, (D3DXMATRIX *, FLOAT *, const D3DXMATRIX *))
DECLARE(D3DXMATRIX *, MatrixScaling, (D3DXMATRIX *, FLOAT, FLOAT, FLOAT))
DECLARE(D3DXMATRIX *, MatrixTranslation, (D3DXMATRIX *, FLOAT, FLOAT, FLOAT))
DECLARE(D3DXMATRIX *, MatrixRotationX, (D3DXMATRIX *, FLOAT))
DECLARE(D3DXMATRIX *, MatrixRotationY, (D3DXMATRIX *, FLOAT))
DECLARE(D3DXMATRIX *, MatrixRotationZ, (D3DXMATRIX *, FLOAT))
DECLARE(D3DXMATRIX *, MatrixRotationAxis, (D3DXMATRIX *, const D3DXVECTOR3 *, FLOAT))
DECLARE(D3DXMATRIX *, MatrixRotationQuaternion, (D3DXMATRIX *, const D3DXQUATERNION *))
DECLARE(D3DXMATRIX *, MatrixRotationYawPitchRoll, (D3DXMATRIX *, FLOAT, FLOAT, FLOAT))
DECLARE(D3DXMATRIX *, MatrixTransformation, (D3DXMATRIX *, const D3DXVECTOR3 *, const D3DXQUATERNION *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXQUATERNION *, const D3DXVECTOR3 *))
DECLARE(D3DXMATRIX *, MatrixAffineTransformation, (D3DXMATRIX *, FLOAT, const D3DXVECTOR3 *, const D3DXQUATERNION *, const D3DXVECTOR3 *))
DECLARE(D3DXMATRIX *, MatrixShadow, (D3DXMATRIX *, const D3DXVECTOR4 *, const D3DXPLANE *))
DECLARE(D3DXMATRIX *, MatrixReflect, (D3DXMATRIX *, const D3DXPLANE *))
DECLARE(void, QuaternionToAxisAngle, (const D3DXQUATERNION *, D3DXVECTOR3 *, FLOAT *))
DECLARE(D3DXQUATERNION *, QuaternionRotationMatrix, (D3DXQUATERNION *, const D3DXMATRIX *))
DECLARE(D3DXQUATERNION *, QuaternionRotationAxis, (D3DXQUATERNION *, const D3DXVECTOR3 *, FLOAT))
DECLARE(D3DXQUATERNION *, QuaternionRotationYawPitchRoll, (D3DXQUATERNION *, FLOAT, FLOAT, FLOAT))
DECLARE(D3DXQUATERNION *, QuaternionMultiply, (D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *))
DECLARE(D3DXQUATERNION *, QuaternionNormalize, (D3DXQUATERNION *, const D3DXQUATERNION *))
DECLARE(D3DXQUATERNION *, QuaternionInverse, (D3DXQUATERNION *, const D3DXQUATERNION *))
DECLARE(D3DXQUATERNION *, QuaternionLn, (D3DXQUATERNION *, const D3DXQUATERNION *))
DECLARE(D3DXQUATERNION *, QuaternionExp, (D3DXQUATERNION *, const D3DXQUATERNION *))
DECLARE(D3DXQUATERNION *, QuaternionSlerp, (D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, FLOAT))
DECLARE(D3DXQUATERNION *, QuaternionSquad, (D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, FLOAT))
DECLARE(void, QuaternionSquadSetup, (D3DXQUATERNION *, D3DXQUATERNION *, D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *))
DECLARE(D3DXQUATERNION *, QuaternionBaryCentric, (D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, FLOAT, FLOAT))
DECLARE(D3DXPLANE *, PlaneNormalize, (D3DXPLANE *, const D3DXPLANE *))
DECLARE(D3DXVECTOR3 *, PlaneIntersectLine, (D3DXVECTOR3 *, const D3DXPLANE *, const D3DXVECTOR3 *, const D3DXVECTOR3 *))
DECLARE(D3DXPLANE *, PlaneFromPointNormal, (D3DXPLANE *, const D3DXVECTOR3 *, const D3DXVECTOR3 *))
DECLARE(D3DXPLANE *, PlaneFromPoints, (D3DXPLANE *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *))
DECLARE(D3DXPLANE *, PlaneTransform, (D3DXPLANE *, const D3DXPLANE *, const D3DXMATRIX *))

/* The order is that of D3DXFASTTABLE */
#define TABLE(set)                                                                                                                                      \
    set##D3DXVec2Transform, set##D3DXVec3Transform, set##D3DXVec4Transform, set##D3DXMatrixMultiply, set##D3DXMatrixMultiplyTranspose,                  \
    set##D3DXVec2TransformNormal, set##D3DXVec3TransformNormal, set##D3DXVec3Normalize, set##D3DXVec4Normalize, set##D3DXVec2TransformCoord,            \
    set##D3DXVec3TransformCoord, set##D3DXMatrixfDeterminant, set##D3DXPlaneFromPointNormal, set##D3DXPlaneFromPoints, set##D3DXVec3Project,            \
    set##D3DXVec3Unproject, set##D3DXVec4Cross, set##D3DXVec2Hermite, set##D3DXMatrixInverse, set##D3DXQuaternionMultiply,                              \
    set##D3DXQuaternionNormalize, set##D3DXPlaneNormalize, set##D3DXPlaneIntersectLine, set##D3DXQuaternionToAxisAngle,                                 \
    set##D3DXQuaternionRotationMatrix, set##D3DXQuaternionRotationYawPitchRoll, set##D3DXMatrixTranslation, set##D3DXMatrixShadow,                      \
    set##D3DXMatrixReflect, set##D3DXQuaternionRotationAxis, set##D3DXMatrixRotationX, set##D3DXMatrixRotationY, set##D3DXMatrixRotationZ,              \
    set##D3DXMatrixScaling, set##D3DXPlaneTransform, set##D3DXQuaternionSlerp, set##D3DXQuaternionBaryCentric, set##D3DXMatrixTranspose,                \
    set##D3DXMatrixRotationQuaternion, set##D3DXMatrixTransformation, set##D3DXMatrixRotationYawPitchRoll, set##D3DXMatrixAffineTransformation,         \
    set##D3DXMatrixRotationAxis, set##D3DXQuaternionSquad, set##D3DXQuaternionInverse, set##D3DXQuaternionSquadSetup, set##D3DXVec2Normalize,           \
    set##D3DXVec2CatmullRom, set##D3DXVec2BaryCentric, set##D3DXVec3Hermite, set##D3DXVec3CatmullRom, set##D3DXVec3BaryCentric, set##D3DXVec4Hermite,   \
    set##D3DXVec4CatmullRom, set##D3DXVec4BaryCentric

/* The last two, QuaternionLn and QuaternionExp, are missing in the first table in the library too: their places hold zero, so a program that called one of them before any other function would crash */
D3DXFASTTABLE g_D3DXFastTable = { TABLE(init_) };
D3DXFASTTABLE g_D3DXFastTableC = { TABLE(c_), c_D3DXQuaternionLn, c_D3DXQuaternionExp };

/* Are the two equal but for 2^-23? */
static inline BOOL WithinEpsilon(FLOAT f1, FLOAT f2)
{
    FLOAT fDelta = f1 - f2;

    return -FLT_EPSILON <= fDelta && fDelta <= FLT_EPSILON;
}

/* Sine and cosine in one instruction */
static inline void sincosf(FLOAT fAngle, FLOAT *pfSin, FLOAT *pfCos)
{
    __asm {
        mov     eax, pfSin
        mov     edx, pfCos
        fld     fAngle
        fsincos
        fstp    dword ptr [edx]
        fstp    dword ptr [eax]
    }
}


/*
 * Vectors of two numbers. Those of three have the same functions, those of four all but the last two:
 *   Normalize        the vector with a length of 1. One that has it already is only copied; one without a length (its square up to FLT_MIN) becomes 0
 *   Hermite          a point on the curve from V1 (s = 0) to V2 (s = 1) that leaves V1 in the direction T1 and comes to V2 in the direction T2
 *   CatmullRom       a point on the curve from V1 (s = 0) to V2 (s = 1), V0 and V3 being the points before and after: so the pieces of a long curve join smoothly
 *   BaryCentric      V1 + f * (V2 - V1) + g * (V3 - V1): a point in the triangle, if f, g and 1 - f - g are not negative
 *   Transform        (x, y, 0, 1) * M, all four numbers of the result (three numbers: (x, y, z, 1) * M; four: V * M)
 *   TransformCoord   the same divided by its w: for points
 *   TransformNormal  (x, y, 0, 0) * M without z and w: for directions, so the fourth row does not count
 */

THROUGH_TABLE(D3DXVECTOR2 *, Vec2Normalize, (D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV), (pOut, pV))

D3DXVECTOR2 *WINAPI c_D3DXVec2Normalize(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV)
{
    FLOAT fNorm = D3DXVec2LengthSq(pV);

    if (WithinEpsilon(fNorm, 1.0f)) {
        if (pOut != pV)
            *pOut = *pV;
    } else if (fNorm > FLT_MIN) {
        *pOut = *pV / sqrtf(fNorm);
    } else {
        pOut->x = 0.0f;
        pOut->y = 0.0f;
    }
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR2 *, Vec2Hermite, (D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pT1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pT2, FLOAT s), (pOut, pV1, pT1, pV2, pT2, s))

D3DXVECTOR2 *WINAPI c_D3DXVec2Hermite(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pT1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pT2, FLOAT s)
{
    FLOAT s2 = s * s;
    FLOAT s3 = s * s2;
    FLOAT fV1 = 2.0f * s3 - 3.0f * s2 + 1.0f;
    FLOAT fT1 = s3 - 2.0f * s2 + s;
    FLOAT fV2 = 3.0f * s2 - 2.0f * s3;
    FLOAT fT2 = s3 - s2;

    pOut->x = fV1 * pV1->x + fT1 * pT1->x + fV2 * pV2->x + fT2 * pT2->x;
    pOut->y = fV1 * pV1->y + fT1 * pT1->y + fV2 * pV2->y + fT2 * pT2->y;
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR2 *, Vec2CatmullRom, (D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV0, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT s), (pOut, pV0, pV1, pV2, pV3, s))

D3DXVECTOR2 *WINAPI c_D3DXVec2CatmullRom(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV0, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT s)
{
    FLOAT s2 = s * s;
    FLOAT s3 = s * s2;
    FLOAT f0 = 2.0f * s2 - s3 - s;
    FLOAT f1 = 3.0f * s3 - 5.0f * s2 + 2.0f;
    FLOAT f2 = 4.0f * s2 - 3.0f * s3 + s;
    FLOAT f3 = s3 - s2;

    pOut->x = 0.5f * (f0 * pV0->x + f1 * pV1->x + f2 * pV2->x + f3 * pV3->x);
    pOut->y = 0.5f * (f0 * pV0->y + f1 * pV1->y + f2 * pV2->y + f3 * pV3->y);
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR2 *, Vec2BaryCentric, (D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT f, FLOAT g), (pOut, pV1, pV2, pV3, f, g))

D3DXVECTOR2 *WINAPI c_D3DXVec2BaryCentric(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT f, FLOAT g)
{
    pOut->x = pV1->x + f * (pV2->x - pV1->x) + g * (pV3->x - pV1->x);
    pOut->y = pV1->y + f * (pV2->y - pV1->y) + g * (pV3->y - pV1->y);
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR4 *, Vec2Transform, (D3DXVECTOR4 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM), (pOut, pV, pM))

D3DXVECTOR4 *WINAPI c_D3DXVec2Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    D3DXVECTOR4 V;

    V.x = pV->x * pM->_11 + pV->y * pM->_21 + pM->_41;
    V.y = pV->x * pM->_12 + pV->y * pM->_22 + pM->_42;
    V.z = pV->x * pM->_13 + pV->y * pM->_23 + pM->_43;
    V.w = pV->x * pM->_14 + pV->y * pM->_24 + pM->_44;
    *pOut = V;
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR2 *, Vec2TransformCoord, (D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM), (pOut, pV, pM))

D3DXVECTOR2 *WINAPI c_D3DXVec2TransformCoord(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    FLOAT w;

    /* x * first row + y * second row + fourth row, three columns at once: x, y, w. Written by hand in the library too: this compiler never puts fxch between two sums */
    __asm {
        mov     eax, pV
        mov     edx, pM
        mov     ecx, pOut

        fld     dword ptr [eax]
        fmul    dword ptr [edx]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 4]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 12]
        fxch    st(2)

        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 16]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 20]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 28]
        fxch    st(2)

        faddp   st(3), st
        faddp   st(3), st
        faddp   st(3), st

        fld     dword ptr [edx + 48]
        faddp   st(1), st
        fld     dword ptr [edx + 52]
        faddp   st(2), st
        fld     dword ptr [edx + 60]
        faddp   st(3), st

        fstp    dword ptr [ecx]
        fstp    dword ptr [ecx + 4]
        fstp    w
    }
    if (!WithinEpsilon(w, 1.0f))
        *pOut /= w;
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR2 *, Vec2TransformNormal, (D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM), (pOut, pV, pM))

D3DXVECTOR2 *WINAPI c_D3DXVec2TransformNormal(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    D3DXVECTOR2 V;

    V.x = pV->x * pM->_11 + pV->y * pM->_21;
    V.y = pV->x * pM->_12 + pV->y * pM->_22;
    *pOut = V;
    return pOut;
}


/*
 * Vectors of three numbers
 */

THROUGH_TABLE(D3DXVECTOR3 *, Vec3Normalize, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV), (pOut, pV))

D3DXVECTOR3 *WINAPI c_D3DXVec3Normalize(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV)
{
    FLOAT fNorm = D3DXVec3LengthSq(pV);

    if (WithinEpsilon(fNorm, 1.0f)) {
        if (pOut != pV)
            *pOut = *pV;
    } else if (fNorm > FLT_MIN) {
        *pOut = *pV / sqrtf(fNorm);
    } else {
        pOut->x = 0.0f;
        pOut->y = 0.0f;
        pOut->z = 0.0f;
    }
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR3 *, Vec3Hermite, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pT1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pT2, FLOAT s), (pOut, pV1, pT1, pV2, pT2, s))

D3DXVECTOR3 *WINAPI c_D3DXVec3Hermite(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pT1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pT2, FLOAT s)
{
    FLOAT s2 = s * s;
    FLOAT s3 = s * s2;
    FLOAT fV1 = 2.0f * s3 - 3.0f * s2 + 1.0f;
    FLOAT fT1 = s3 - 2.0f * s2 + s;
    FLOAT fV2 = 3.0f * s2 - 2.0f * s3;
    FLOAT fT2 = s3 - s2;

    pOut->x = fV1 * pV1->x + fT1 * pT1->x + fV2 * pV2->x + fT2 * pT2->x;
    pOut->y = fV1 * pV1->y + fT1 * pT1->y + fV2 * pV2->y + fT2 * pT2->y;
    pOut->z = fV1 * pV1->z + fT1 * pT1->z + fV2 * pV2->z + fT2 * pT2->z;
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR3 *, Vec3CatmullRom, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV0, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT s), (pOut, pV0, pV1, pV2, pV3, s))

D3DXVECTOR3 *WINAPI c_D3DXVec3CatmullRom(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV0, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT s)
{
    FLOAT s2 = s * s;
    FLOAT s3 = s * s2;
    FLOAT f0 = 2.0f * s2 - s3 - s;
    FLOAT f1 = 3.0f * s3 - 5.0f * s2 + 2.0f;
    FLOAT f2 = 4.0f * s2 - 3.0f * s3 + s;
    FLOAT f3 = s3 - s2;

    pOut->x = 0.5f * (f0 * pV0->x + f1 * pV1->x + f2 * pV2->x + f3 * pV3->x);
    pOut->y = 0.5f * (f0 * pV0->y + f1 * pV1->y + f2 * pV2->y + f3 * pV3->y);
    pOut->z = 0.5f * (f0 * pV0->z + f1 * pV1->z + f2 * pV2->z + f3 * pV3->z);
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR3 *, Vec3BaryCentric, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT f, FLOAT g), (pOut, pV1, pV2, pV3, f, g))

D3DXVECTOR3 *WINAPI c_D3DXVec3BaryCentric(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT f, FLOAT g)
{
    pOut->x = pV1->x + f * (pV2->x - pV1->x) + g * (pV3->x - pV1->x);
    pOut->y = pV1->y + f * (pV2->y - pV1->y) + g * (pV3->y - pV1->y);
    pOut->z = pV1->z + f * (pV2->z - pV1->z) + g * (pV3->z - pV1->z);
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR4 *, Vec3Transform, (D3DXVECTOR4 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM), (pOut, pV, pM))

D3DXVECTOR4 *WINAPI c_D3DXVec3Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    D3DXVECTOR4 V;

    V.x = pV->x * pM->_11 + pV->y * pM->_21 + pV->z * pM->_31 + pM->_41;
    V.y = pV->x * pM->_12 + pV->y * pM->_22 + pV->z * pM->_32 + pM->_42;
    V.z = pV->x * pM->_13 + pV->y * pM->_23 + pV->z * pM->_33 + pM->_43;
    V.w = pV->x * pM->_14 + pV->y * pM->_24 + pV->z * pM->_34 + pM->_44;
    *pOut = V;
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR3 *, Vec3TransformCoord, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM), (pOut, pV, pM))

D3DXVECTOR3 *WINAPI c_D3DXVec3TransformCoord(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    FLOAT w;

    /* As in c_D3DXVec2TransformCoord, four columns at once, in the order x, z, y, w */
    __asm {
        mov     eax, pV
        mov     edx, pM
        mov     ecx, pOut

        fld     dword ptr [eax]
        fmul    dword ptr [edx]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 8]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 4]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 12]
        fxch    st(3)

        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 16]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 24]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 20]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 28]
        fxch    st(3)

        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st

        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 32]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 40]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 36]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 44]
        fxch    st(3)

        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st
        faddp   st(4), st

        fld     dword ptr [edx + 48]
        faddp   st(1), st
        fld     dword ptr [edx + 52]
        faddp   st(2), st
        fld     dword ptr [edx + 56]
        faddp   st(3), st
        fld     dword ptr [edx + 60]
        faddp   st(4), st

        fstp    dword ptr [ecx]
        fstp    dword ptr [ecx + 4]
        fstp    dword ptr [ecx + 8]
        fstp    w
    }
    if (!WithinEpsilon(w, 1.0f))
        *pOut /= w;
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR3 *, Vec3TransformNormal, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM), (pOut, pV, pM))

D3DXVECTOR3 *WINAPI c_D3DXVec3TransformNormal(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    D3DXVECTOR3 V;

    V.x = pV->x * pM->_11 + pV->y * pM->_21 + pV->z * pM->_31;
    V.y = pV->x * pM->_12 + pV->y * pM->_22 + pV->z * pM->_32;
    V.z = pV->x * pM->_13 + pV->y * pM->_23 + pV->z * pM->_33;
    *pOut = V;
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR3 *, Vec3Project, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld),
              (pOut, pV, pViewport, pProjection, pView, pWorld))

/* Where a point is seen on the screen: pV * World * View * Projection, and from -1 .. 1 into the viewport (pixels, y down, and its range of z). Without pViewport it stays in -1 .. 1.
 * A matrix that is not given counts as the one that changes nothing; so only those that are there are multiplied: World is bit 2 of the case, View bit 1, Projection bit 0 */
D3DXVECTOR3 *WINAPI c_D3DXVec3Project(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld)
{
    D3DXMATRIXA16 mat;
    const D3DXMATRIX *pMat = &mat;

    switch (((((pWorld != NULL) << 1) | (pView != NULL)) << 1) | (pProjection != NULL)) {
    case 0:
        D3DXMatrixIdentity(&mat);
        break;
    case 1:
        pMat = pProjection;
        break;
    case 2:
        pMat = pView;
        break;
    case 3:
        D3DXMatrixMultiply(&mat, pView, pProjection);
        break;
    case 4:
        pMat = pWorld;
        break;
    case 5:
        D3DXMatrixMultiply(&mat, pWorld, pProjection);
        break;
    case 6:
        D3DXMatrixMultiply(&mat, pWorld, pView);
        break;
    case 7:
        D3DXMatrixMultiply(&mat, pWorld, pView);
        D3DXMatrixMultiply(&mat, &mat, pProjection);
        break;
    }

    D3DXVec3TransformCoord(pOut, pV, pMat);
    if (pViewport) {
        pOut->x = (pOut->x + 1.0f) * (FLOAT)pViewport->Width * 0.5f + (FLOAT)pViewport->X;
        pOut->y = (1.0f - pOut->y) * (FLOAT)pViewport->Height * 0.5f + (FLOAT)pViewport->Y;
        pOut->z = pOut->z * (pViewport->MaxZ - pViewport->MinZ) + pViewport->MinZ;
    }
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR3 *, Vec3Unproject, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld),
              (pOut, pV, pViewport, pProjection, pView, pWorld))

/* The way back from c_D3DXVec3Project: from the viewport into the space from which World leads, by the inverse of World * View * Projection */
D3DXVECTOR3 *WINAPI c_D3DXVec3Unproject(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld)
{
    D3DXMATRIXA16 mat;

    switch (((((pWorld != NULL) << 1) | (pView != NULL)) << 1) | (pProjection != NULL)) {
    case 0:
        D3DXMatrixIdentity(&mat);
        break;
    case 1:
        D3DXMatrixInverse(&mat, NULL, pProjection);
        break;
    case 2:
        D3DXMatrixInverse(&mat, NULL, pView);
        break;
    case 3:
        D3DXMatrixMultiply(&mat, pView, pProjection);
        D3DXMatrixInverse(&mat, NULL, &mat);
        break;
    case 4:
        D3DXMatrixInverse(&mat, NULL, pWorld);
        break;
    case 5:
        D3DXMatrixMultiply(&mat, pWorld, pProjection);
        D3DXMatrixInverse(&mat, NULL, &mat);
        break;
    case 6:
        D3DXMatrixMultiply(&mat, pWorld, pView);
        D3DXMatrixInverse(&mat, NULL, &mat);
        break;
    case 7:
        D3DXMatrixMultiply(&mat, pWorld, pView);
        D3DXMatrixMultiply(&mat, &mat, pProjection);
        D3DXMatrixInverse(&mat, NULL, &mat);
        break;
    }

    if (pViewport) {
        pOut->x = (pV->x - (FLOAT)pViewport->X) / (FLOAT)pViewport->Width * 2.0f - 1.0f;
        pOut->y = -((pV->y - (FLOAT)pViewport->Y) / (FLOAT)pViewport->Height * 2.0f - 1.0f);
        pOut->z = (pV->z - pViewport->MinZ) / (pViewport->MaxZ - pViewport->MinZ);
        D3DXVec3TransformCoord(pOut, pOut, &mat);
    } else {
        D3DXVec3TransformCoord(pOut, pV, &mat);
    }
    return pOut;
}


/*
 * Vectors of four numbers
 */

THROUGH_TABLE(D3DXVECTOR4 *, Vec4Cross, (D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3), (pOut, pV1, pV2, pV3))

/* In four dimensions it takes three vectors to have one that is perpendicular to all of them */
D3DXVECTOR4 *WINAPI c_D3DXVec4Cross(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3)
{
    D3DXVECTOR4 V;

    V.x = pV1->y * (pV2->z * pV3->w - pV2->w * pV3->z) - pV1->z * (pV2->y * pV3->w - pV2->w * pV3->y) + pV1->w * (pV2->y * pV3->z - pV2->z * pV3->y);
    V.y = pV1->x * (pV2->w * pV3->z - pV2->z * pV3->w) - pV1->z * (pV2->w * pV3->x - pV2->x * pV3->w) + pV1->w * (pV2->z * pV3->x - pV2->x * pV3->z);
    V.z = pV1->x * (pV2->y * pV3->w - pV2->w * pV3->y) - pV1->y * (pV2->x * pV3->w - pV2->w * pV3->x) + pV1->w * (pV2->x * pV3->y - pV2->y * pV3->x);
    V.w = pV1->x * (pV2->z * pV3->y - pV2->y * pV3->z) - pV1->y * (pV2->z * pV3->x - pV2->x * pV3->z) + pV1->z * (pV2->y * pV3->x - pV2->x * pV3->y);
    *pOut = V;
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR4 *, Vec4Normalize, (D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV), (pOut, pV))

D3DXVECTOR4 *WINAPI c_D3DXVec4Normalize(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV)
{
    FLOAT fNorm = D3DXVec4LengthSq(pV);

    if (WithinEpsilon(fNorm, 1.0f)) {
        if (pOut != pV)
            *pOut = *pV;
    } else if (fNorm > FLT_MIN) {
        *pOut = *pV / sqrtf(fNorm);
    } else {
        pOut->x = 0.0f;
        pOut->y = 0.0f;
        pOut->z = 0.0f;
        pOut->w = 0.0f;
    }
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR4 *, Vec4Hermite, (D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pT1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pT2, FLOAT s), (pOut, pV1, pT1, pV2, pT2, s))

D3DXVECTOR4 *WINAPI c_D3DXVec4Hermite(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pT1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pT2, FLOAT s)
{
    FLOAT s2 = s * s;
    FLOAT s3 = s * s2;
    FLOAT fV1 = 2.0f * s3 - 3.0f * s2 + 1.0f;
    FLOAT fT1 = s3 - 2.0f * s2 + s;
    FLOAT fV2 = 3.0f * s2 - 2.0f * s3;
    FLOAT fT2 = s3 - s2;

    pOut->x = fV1 * pV1->x + fT1 * pT1->x + fV2 * pV2->x + fT2 * pT2->x;
    pOut->y = fV1 * pV1->y + fT1 * pT1->y + fV2 * pV2->y + fT2 * pT2->y;
    pOut->z = fV1 * pV1->z + fT1 * pT1->z + fV2 * pV2->z + fT2 * pT2->z;
    pOut->w = fV1 * pV1->w + fT1 * pT1->w + fV2 * pV2->w + fT2 * pT2->w;
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR4 *, Vec4CatmullRom, (D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV0, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT s), (pOut, pV0, pV1, pV2, pV3, s))

D3DXVECTOR4 *WINAPI c_D3DXVec4CatmullRom(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV0, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT s)
{
    FLOAT s2 = s * s;
    FLOAT s3 = s * s2;
    FLOAT f0 = 2.0f * s2 - s3 - s;
    FLOAT f1 = 3.0f * s3 - 5.0f * s2 + 2.0f;
    FLOAT f2 = 4.0f * s2 - 3.0f * s3 + s;
    FLOAT f3 = s3 - s2;

    pOut->x = 0.5f * (f0 * pV0->x + f1 * pV1->x + f2 * pV2->x + f3 * pV3->x);
    pOut->y = 0.5f * (f0 * pV0->y + f1 * pV1->y + f2 * pV2->y + f3 * pV3->y);
    pOut->z = 0.5f * (f0 * pV0->z + f1 * pV1->z + f2 * pV2->z + f3 * pV3->z);
    pOut->w = 0.5f * (f0 * pV0->w + f1 * pV1->w + f2 * pV2->w + f3 * pV3->w);
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR4 *, Vec4BaryCentric, (D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT f, FLOAT g), (pOut, pV1, pV2, pV3, f, g))

D3DXVECTOR4 *WINAPI c_D3DXVec4BaryCentric(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT f, FLOAT g)
{
    pOut->x = pV1->x + f * (pV2->x - pV1->x) + g * (pV3->x - pV1->x);
    pOut->y = pV1->y + f * (pV2->y - pV1->y) + g * (pV3->y - pV1->y);
    pOut->z = pV1->z + f * (pV2->z - pV1->z) + g * (pV3->z - pV1->z);
    pOut->w = pV1->w + f * (pV2->w - pV1->w) + g * (pV3->w - pV1->w);
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR4 *, Vec4Transform, (D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV, const D3DXMATRIX *pM), (pOut, pV, pM))

D3DXVECTOR4 *WINAPI c_D3DXVec4Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV, const D3DXMATRIX *pM)
{
    D3DXVECTOR4 V;

    V.x = pV->x * pM->_11 + pV->y * pM->_21 + pV->z * pM->_31 + pV->w * pM->_41;
    V.y = pV->x * pM->_12 + pV->y * pM->_22 + pV->z * pM->_32 + pV->w * pM->_42;
    V.z = pV->x * pM->_13 + pV->y * pM->_23 + pV->z * pM->_33 + pV->w * pM->_43;
    V.w = pV->x * pM->_14 + pV->y * pM->_24 + pV->z * pM->_34 + pV->w * pM->_44;
    *pOut = V;
    return pOut;
}


/*
 * Matrices
 */

THROUGH_TABLE(FLOAT, MatrixfDeterminant, (const D3DXMATRIX *pM), (pM))

/* What the two lower rows give for a pair of columns. (Without the brackets around the whole this compiler loads the factors of three products the other way round) */
#define LOWER_ROWS(c, d) (pM->_3##c * pM->_4##d - pM->_4##c * pM->_3##d)

FLOAT WINAPI c_D3DXMatrixfDeterminant(const D3DXMATRIX *pM)
{
    FLOAT f34 = LOWER_ROWS(3, 4);
    FLOAT f24 = LOWER_ROWS(2, 4);
    FLOAT f23 = LOWER_ROWS(2, 3);
    FLOAT f14 = LOWER_ROWS(1, 4);
    FLOAT f13 = LOWER_ROWS(1, 3);
    FLOAT f12 = LOWER_ROWS(1, 2);

    return pM->_11 * (pM->_22 * f34 - pM->_23 * f24 + pM->_24 * f23)
         - pM->_12 * (pM->_21 * f34 - pM->_23 * f14 + pM->_24 * f13)
         + pM->_13 * (pM->_21 * f24 - pM->_22 * f14 + pM->_24 * f12)
         - pM->_14 * (pM->_21 * f23 - pM->_22 * f13 + pM->_23 * f12);
}

THROUGH_TABLE(D3DXMATRIX *, MatrixMultiply, (D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2), (pOut, pM1, pM2))

D3DXMATRIX *WINAPI c_D3DXMatrixMultiply(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2)
{
    D3DXMATRIX Temp;
    D3DXMATRIX *pM = (pOut == pM1 || pOut == pM2) ? &Temp : pOut;

    pM->_11 = pM1->_11 * pM2->_11 + pM1->_12 * pM2->_21 + pM1->_13 * pM2->_31 + pM1->_14 * pM2->_41;
    pM->_12 = pM1->_11 * pM2->_12 + pM1->_12 * pM2->_22 + pM1->_13 * pM2->_32 + pM1->_14 * pM2->_42;
    pM->_13 = pM1->_11 * pM2->_13 + pM1->_12 * pM2->_23 + pM1->_13 * pM2->_33 + pM1->_14 * pM2->_43;
    pM->_14 = pM1->_11 * pM2->_14 + pM1->_12 * pM2->_24 + pM1->_13 * pM2->_34 + pM1->_14 * pM2->_44;

    pM->_21 = pM1->_21 * pM2->_11 + pM1->_22 * pM2->_21 + pM1->_23 * pM2->_31 + pM1->_24 * pM2->_41;
    pM->_22 = pM1->_21 * pM2->_12 + pM1->_22 * pM2->_22 + pM1->_23 * pM2->_32 + pM1->_24 * pM2->_42;
    pM->_23 = pM1->_21 * pM2->_13 + pM1->_22 * pM2->_23 + pM1->_23 * pM2->_33 + pM1->_24 * pM2->_43;
    pM->_24 = pM1->_21 * pM2->_14 + pM1->_22 * pM2->_24 + pM1->_23 * pM2->_34 + pM1->_24 * pM2->_44;

    pM->_31 = pM1->_31 * pM2->_11 + pM1->_32 * pM2->_21 + pM1->_33 * pM2->_31 + pM1->_34 * pM2->_41;
    pM->_32 = pM1->_31 * pM2->_12 + pM1->_32 * pM2->_22 + pM1->_33 * pM2->_32 + pM1->_34 * pM2->_42;
    pM->_33 = pM1->_31 * pM2->_13 + pM1->_32 * pM2->_23 + pM1->_33 * pM2->_33 + pM1->_34 * pM2->_43;
    pM->_34 = pM1->_31 * pM2->_14 + pM1->_32 * pM2->_24 + pM1->_33 * pM2->_34 + pM1->_34 * pM2->_44;

    pM->_41 = pM1->_41 * pM2->_11 + pM1->_42 * pM2->_21 + pM1->_43 * pM2->_31 + pM1->_44 * pM2->_41;
    pM->_42 = pM1->_41 * pM2->_12 + pM1->_42 * pM2->_22 + pM1->_43 * pM2->_32 + pM1->_44 * pM2->_42;
    pM->_43 = pM1->_41 * pM2->_13 + pM1->_42 * pM2->_23 + pM1->_43 * pM2->_33 + pM1->_44 * pM2->_43;
    pM->_44 = pM1->_41 * pM2->_14 + pM1->_42 * pM2->_24 + pM1->_43 * pM2->_34 + pM1->_44 * pM2->_44;

    if (pM != pOut)
        *pOut = *pM;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixTranspose, (D3DXMATRIX *pOut, const D3DXMATRIX *pM), (pOut, pM))

/* fTemp holds the first of the two, so that pOut may be pM */
#define SWAP(i, j) fTemp = pM->m[i][j]; pOut->m[i][j] = pM->m[j][i]; pOut->m[j][i] = fTemp;

D3DXMATRIX *WINAPI c_D3DXMatrixTranspose(D3DXMATRIX *pOut, const D3DXMATRIX *pM)
{
    FLOAT fTemp;

    SWAP(0, 1)
    SWAP(0, 2)
    SWAP(0, 3)
    SWAP(1, 2)
    SWAP(1, 3)
    SWAP(2, 3)
    if (pOut != pM) {
        pOut->_11 = pM->_11;
        pOut->_22 = pM->_22;
        pOut->_33 = pM->_33;
        pOut->_44 = pM->_44;
    }
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixMultiplyTranspose, (D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2), (pOut, pM1, pM2))

/* M1 * M2 with rows and columns exchanged: the form in which a vertex shader wants its matrices */
D3DXMATRIX *WINAPI c_D3DXMatrixMultiplyTranspose(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2)
{
    D3DXMATRIX Temp;
    D3DXMATRIX *pM = (pOut == pM1 || pOut == pM2) ? &Temp : pOut;

    pM->_11 = pM1->_11 * pM2->_11 + pM1->_12 * pM2->_21 + pM1->_13 * pM2->_31 + pM1->_14 * pM2->_41;
    pM->_12 = pM1->_21 * pM2->_11 + pM1->_22 * pM2->_21 + pM1->_23 * pM2->_31 + pM1->_24 * pM2->_41;
    pM->_13 = pM1->_31 * pM2->_11 + pM1->_32 * pM2->_21 + pM1->_33 * pM2->_31 + pM1->_34 * pM2->_41;
    pM->_14 = pM1->_41 * pM2->_11 + pM1->_42 * pM2->_21 + pM1->_43 * pM2->_31 + pM1->_44 * pM2->_41;

    pM->_21 = pM1->_11 * pM2->_12 + pM1->_12 * pM2->_22 + pM1->_13 * pM2->_32 + pM1->_14 * pM2->_42;
    pM->_22 = pM1->_21 * pM2->_12 + pM1->_22 * pM2->_22 + pM1->_23 * pM2->_32 + pM1->_24 * pM2->_42;
    pM->_23 = pM1->_31 * pM2->_12 + pM1->_32 * pM2->_22 + pM1->_33 * pM2->_32 + pM1->_34 * pM2->_42;
    pM->_24 = pM1->_41 * pM2->_12 + pM1->_42 * pM2->_22 + pM1->_43 * pM2->_32 + pM1->_44 * pM2->_42;

    pM->_31 = pM1->_11 * pM2->_13 + pM1->_12 * pM2->_23 + pM1->_13 * pM2->_33 + pM1->_14 * pM2->_43;
    pM->_32 = pM1->_21 * pM2->_13 + pM1->_22 * pM2->_23 + pM1->_23 * pM2->_33 + pM1->_24 * pM2->_43;
    pM->_33 = pM1->_31 * pM2->_13 + pM1->_32 * pM2->_23 + pM1->_33 * pM2->_33 + pM1->_34 * pM2->_43;
    pM->_34 = pM1->_41 * pM2->_13 + pM1->_42 * pM2->_23 + pM1->_43 * pM2->_33 + pM1->_44 * pM2->_43;

    pM->_41 = pM1->_11 * pM2->_14 + pM1->_12 * pM2->_24 + pM1->_13 * pM2->_34 + pM1->_14 * pM2->_44;
    pM->_42 = pM1->_21 * pM2->_14 + pM1->_22 * pM2->_24 + pM1->_23 * pM2->_34 + pM1->_24 * pM2->_44;
    pM->_43 = pM1->_31 * pM2->_14 + pM1->_32 * pM2->_24 + pM1->_33 * pM2->_34 + pM1->_34 * pM2->_44;
    pM->_44 = pM1->_41 * pM2->_14 + pM1->_42 * pM2->_24 + pM1->_43 * pM2->_34 + pM1->_44 * pM2->_44;

    if (pM != pOut)
        *pOut = *pM;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixInverse, (D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM), (pOut, pDeterminant, pM))

/* Cramer's rule. The determinants of two rows and two columns are needed again and again, so they are worked out first: those of the left two columns for the lower half of the answer, those of the right two for the
 * upper half. Without an inverse (determinant 0, or so small that its reciprocal is no number) the answer is NULL.
 * That the variables are used several times over is the original's way: it shows in where each value lies on the stack. Which variable took which value was found by that; the names are ours */
D3DXMATRIX *WINAPI c_D3DXMatrixInverse(D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM)
{
    FLOAT a1, a2, a3, a4;                       /* the first column, rows 1 to 4 */
    FLOAT b1, b2, b3, b4;                       /* the second column, the fourth, again the second; then the second row of the answer */
    FLOAT c1, c2, c3, c4;                       /* the third column; then the first row of the answer */
    FLOAT f12, f13, f14, f23, f24, f34;         /* determinants of two columns, in the rows that the name says */
    FLOAT v31, v32, v33, v34;                   /* the third row of the answer */
    FLOAT v41, v42, v43, v44;                   /* the fourth */
    FLOAT fDet;

    a1 = pM->_11;
    b1 = pM->_12;
    a2 = pM->_21;
    b2 = pM->_22;
    a3 = pM->_31;
    b3 = pM->_32;
    a4 = pM->_41;
    b4 = pM->_42;

    f12 = a1 * b2 - a2 * b1;
    f13 = a1 * b3 - a3 * b1;
    f14 = a1 * b4 - a4 * b1;
    f23 = a2 * b3 - a3 * b2;
    f24 = a2 * b4 - a4 * b2;
    f34 = a3 * b4 - a4 * b3;

    c1 = pM->_13;
    b1 = pM->_14;
    c2 = pM->_23;
    b2 = pM->_24;
    c3 = pM->_33;
    b3 = pM->_34;
    c4 = pM->_43;
    b4 = pM->_44;

    v44 = c1 * f23 - c2 * f13 + c3 * f12;
    v43 = c2 * f14 - c4 * f12 - c1 * f24;
    v42 = c1 * f34 - c3 * f14 + c4 * f13;
    v41 = c3 * f24 - c4 * f23 - c2 * f34;
    v34 = b2 * f13 - b3 * f12 - b1 * f23;
    v33 = b1 * f24 - b2 * f14 + b4 * f12;
    v32 = b3 * f14 - b4 * f13 - b1 * f34;
    v31 = b2 * f34 - b3 * f24 + b4 * f23;

    f12 = c1 * b2 - c2 * b1;
    f13 = c1 * b3 - c3 * b1;
    f14 = c1 * b4 - c4 * b1;
    f23 = c2 * b3 - c3 * b2;
    f24 = c2 * b4 - c4 * b2;
    f34 = c3 * b4 - c4 * b3;

    a1 = pM->_11;
    b1 = pM->_12;
    a2 = pM->_21;
    b2 = pM->_22;
    a3 = pM->_31;
    b3 = pM->_32;
    a4 = pM->_41;
    b4 = pM->_42;

    c4 = b2 * f13 - b3 * f12 - b1 * f23;        /* the first row, from its end */
    c3 = b1 * f24 - b2 * f14 + b4 * f12;
    c2 = b3 * f14 - b4 * f13 - b1 * f34;
    c1 = b2 * f34 - b3 * f24 + b4 * f23;
    b4 = a1 * f23 - a2 * f13 + a3 * f12;        /* the second row */
    b3 = a2 * f14 - a4 * f12 - a1 * f24;
    b2 = a1 * f34 - a3 * f14 + a4 * f13;
    b1 = a3 * f24 - a4 * f23 - a2 * f34;

    fDet = a1 * c1 + a2 * c2 + a3 * c3 + a4 * c4;
    if (pDeterminant)
        *pDeterminant = fDet;

    f13 = 1.0f / fDet;
    if (!_finite(f13))
        return NULL;

    pOut->_11 = c1 * f13;
    pOut->_12 = c2 * f13;
    pOut->_13 = c3 * f13;
    pOut->_14 = c4 * f13;
    pOut->_21 = b1 * f13;
    pOut->_22 = b2 * f13;
    pOut->_23 = b3 * f13;
    pOut->_24 = b4 * f13;
    pOut->_31 = v31 * f13;
    pOut->_32 = v32 * f13;
    pOut->_33 = v33 * f13;
    pOut->_34 = v34 * f13;
    pOut->_41 = v41 * f13;
    pOut->_42 = v42 * f13;
    pOut->_43 = v43 * f13;
    pOut->_44 = v44 * f13;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixScaling, (D3DXMATRIX *pOut, FLOAT sx, FLOAT sy, FLOAT sz), (pOut, sx, sy, sz))

D3DXMATRIX *WINAPI c_D3DXMatrixScaling(D3DXMATRIX *pOut, FLOAT sx, FLOAT sy, FLOAT sz)
{
    pOut->_12 = pOut->_13 = pOut->_14 = pOut->_21 = pOut->_23 = pOut->_24 = pOut->_31 = pOut->_32 = pOut->_34 = pOut->_41 = pOut->_42 = pOut->_43 = 0.0f;
    pOut->_11 = sx;
    pOut->_22 = sy;
    pOut->_33 = sz;
    pOut->_44 = 1.0f;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixTranslation, (D3DXMATRIX *pOut, FLOAT x, FLOAT y, FLOAT z), (pOut, x, y, z))

D3DXMATRIX *WINAPI c_D3DXMatrixTranslation(D3DXMATRIX *pOut, FLOAT x, FLOAT y, FLOAT z)
{
    pOut->_12 = pOut->_13 = pOut->_14 = pOut->_21 = pOut->_23 = pOut->_24 = pOut->_31 = pOut->_32 = pOut->_34 = 0.0f;
    pOut->_11 = pOut->_22 = pOut->_33 = pOut->_44 = 1.0f;
    pOut->_41 = x;
    pOut->_42 = y;
    pOut->_43 = z;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixRotationX, (D3DXMATRIX *pOut, FLOAT Angle), (pOut, Angle))

/* Rotation round the x axis (below: y, z). A positive angle turns y towards z (z towards x, x towards y) */
D3DXMATRIX *WINAPI c_D3DXMatrixRotationX(D3DXMATRIX *pOut, FLOAT Angle)
{
    FLOAT s, c;

    sincosf(Angle, &s, &c);
    pOut->_11 = 1.0f; pOut->_12 = 0.0f; pOut->_13 = 0.0f; pOut->_14 = 0.0f;
    pOut->_21 = 0.0f; pOut->_22 = c;    pOut->_23 = s;    pOut->_24 = 0.0f;
    pOut->_31 = 0.0f; pOut->_32 = -s;   pOut->_33 = c;    pOut->_34 = 0.0f;
    pOut->_41 = 0.0f; pOut->_42 = 0.0f; pOut->_43 = 0.0f; pOut->_44 = 1.0f;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixRotationY, (D3DXMATRIX *pOut, FLOAT Angle), (pOut, Angle))

D3DXMATRIX *WINAPI c_D3DXMatrixRotationY(D3DXMATRIX *pOut, FLOAT Angle)
{
    FLOAT s, c;

    sincosf(Angle, &s, &c);
    pOut->_11 = c;    pOut->_12 = 0.0f; pOut->_13 = -s;   pOut->_14 = 0.0f;
    pOut->_21 = 0.0f; pOut->_22 = 1.0f; pOut->_23 = 0.0f; pOut->_24 = 0.0f;
    pOut->_31 = s;    pOut->_32 = 0.0f; pOut->_33 = c;    pOut->_34 = 0.0f;
    pOut->_41 = 0.0f; pOut->_42 = 0.0f; pOut->_43 = 0.0f; pOut->_44 = 1.0f;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixRotationZ, (D3DXMATRIX *pOut, FLOAT Angle), (pOut, Angle))

D3DXMATRIX *WINAPI c_D3DXMatrixRotationZ(D3DXMATRIX *pOut, FLOAT Angle)
{
    FLOAT s, c;

    sincosf(Angle, &s, &c);
    pOut->_11 = c;    pOut->_12 = s;    pOut->_13 = 0.0f; pOut->_14 = 0.0f;
    pOut->_21 = -s;   pOut->_22 = c;    pOut->_23 = 0.0f; pOut->_24 = 0.0f;
    pOut->_31 = 0.0f; pOut->_32 = 0.0f; pOut->_33 = 1.0f; pOut->_34 = 0.0f;
    pOut->_41 = 0.0f; pOut->_42 = 0.0f; pOut->_43 = 0.0f; pOut->_44 = 1.0f;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixRotationAxis, (D3DXMATRIX *pOut, const D3DXVECTOR3 *pV, FLOAT Angle), (pOut, pV, Angle))

/* Rotation round any axis through the origin; pV may have any length */
D3DXMATRIX *WINAPI c_D3DXMatrixRotationAxis(D3DXMATRIX *pOut, const D3DXVECTOR3 *pV, FLOAT Angle)
{
    FLOAT s, c;

    sincosf(Angle, &s, &c);

    FLOAT fDiff = 1.0f - c;
    D3DXVECTOR3 V = *pV;

    D3DXVec3Normalize(&V, &V);

    FLOAT xyDiff = V.x * V.y * fDiff;
    FLOAT yzDiff = V.y * V.z * fDiff;
    FLOAT zxDiff = V.z * V.x * fDiff;

    pOut->_11 = V.x * V.x * fDiff + c;
    pOut->_12 = xyDiff + V.z * s;
    pOut->_13 = zxDiff - V.y * s;
    pOut->_14 = 0.0f;
    pOut->_21 = xyDiff - V.z * s;
    pOut->_22 = V.y * V.y * fDiff + c;
    pOut->_23 = yzDiff + V.x * s;
    pOut->_24 = 0.0f;
    pOut->_31 = zxDiff + V.y * s;
    pOut->_32 = yzDiff - V.x * s;
    pOut->_33 = V.z * V.z * fDiff + c;
    pOut->_34 = 0.0f;
    pOut->_41 = 0.0f;
    pOut->_42 = 0.0f;
    pOut->_43 = 0.0f;
    pOut->_44 = 1.0f;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixRotationQuaternion, (D3DXMATRIX *pOut, const D3DXQUATERNION *pQ), (pOut, pQ))

/* The matrix of the same rotation. pQ must have a length of 1 */
D3DXMATRIX *WINAPI c_D3DXMatrixRotationQuaternion(D3DXMATRIX *pOut, const D3DXQUATERNION *pQ)
{
    FLOAT x2 = pQ->x * 2.0f;
    FLOAT y2 = pQ->y * 2.0f;
    FLOAT z2 = pQ->z * 2.0f;

    FLOAT wx2 = pQ->w * x2;
    FLOAT wy2 = pQ->w * y2;
    FLOAT wz2 = pQ->w * z2;
    FLOAT xx2 = pQ->x * x2;
    FLOAT xy2 = pQ->x * y2;
    FLOAT xz2 = pQ->x * z2;
    FLOAT yy2 = pQ->y * y2;
    FLOAT yz2 = pQ->y * z2;
    FLOAT zz2 = pQ->z * z2;

    pOut->_11 = 1.0f - yy2 - zz2;
    pOut->_12 = xy2 + wz2;
    pOut->_13 = xz2 - wy2;
    pOut->_14 = 0.0f;
    pOut->_21 = xy2 - wz2;
    pOut->_22 = 1.0f - xx2 - zz2;
    pOut->_23 = yz2 + wx2;
    pOut->_24 = 0.0f;
    pOut->_31 = xz2 + wy2;
    pOut->_32 = yz2 - wx2;
    pOut->_33 = 1.0f - xx2 - yy2;
    pOut->_34 = 0.0f;
    pOut->_41 = 0.0f;
    pOut->_42 = 0.0f;
    pOut->_43 = 0.0f;
    pOut->_44 = 1.0f;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixRotationYawPitchRoll, (D3DXMATRIX *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll), (pOut, Yaw, Pitch, Roll))

/* First Roll round the z axis, then Pitch round x, then Yaw round y */
D3DXMATRIX *WINAPI c_D3DXMatrixRotationYawPitchRoll(D3DXMATRIX *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll)
{
    D3DXQUATERNION Q;

    D3DXQuaternionRotationYawPitchRoll(&Q, Yaw, Pitch, Roll);
    D3DXMatrixRotationQuaternion(pOut, &Q);
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixTransformation, (D3DXMATRIX *pOut, const D3DXVECTOR3 *pScalingCenter, const D3DXQUATERNION *pScalingRotation, const D3DXVECTOR3 *pScaling, const D3DXVECTOR3 *pRotationCenter,
              const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation), (pOut, pScalingCenter, pScalingRotation, pScaling, pRotationCenter, pRotation, pTranslation))

/* BUG (original): without pScalingRotation, pScalingCenter is not looked at, so it scales from the origin.
 * Out = (centre of scaling)^-1 * (rotation of scaling)^-1 * scaling * rotation of scaling * centre of scaling * (centre of rotation)^-1 * rotation * centre of rotation * translation; what is not given is left out */
D3DXMATRIX *WINAPI c_D3DXMatrixTransformation(D3DXMATRIX *pOut, const D3DXVECTOR3 *pScalingCenter, const D3DXQUATERNION *pScalingRotation, const D3DXVECTOR3 *pScaling, const D3DXVECTOR3 *pRotationCenter,
                                              const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation)
{
    D3DXMATRIXA16 matS, matR, matRI;       /* scaling, a rotation, its inverse */

    if (pScaling) {
        if (pScalingRotation) {
            matS._12 = matS._13 = matS._14 = matS._21 = matS._23 = matS._24 = matS._31 = matS._32 = matS._34 = matS._41 = matS._42 = matS._43 = 0.0f;
            matS._11 = pScaling->x;
            matS._22 = pScaling->y;
            matS._33 = pScaling->z;
            matS._44 = 1.0f;
            D3DXMatrixRotationQuaternion(&matR, pScalingRotation);
            if (pScalingCenter) {
                D3DXMatrixTranspose(&matRI, &matR);
                D3DXMatrixIdentity(pOut);
                pOut->_41 -= pScalingCenter->x;
                pOut->_42 -= pScalingCenter->y;
                pOut->_43 -= pScalingCenter->z;
                D3DXMatrixMultiply(pOut, pOut, &matRI);
                D3DXMatrixMultiply(pOut, pOut, &matS);
                D3DXMatrixMultiply(pOut, pOut, &matR);
                pOut->_41 += pScalingCenter->x;
                pOut->_42 += pScalingCenter->y;
                pOut->_43 += pScalingCenter->z;
            } else {
                D3DXMatrixTranspose(pOut, &matR);
                D3DXMatrixMultiply(pOut, pOut, &matS);
                D3DXMatrixMultiply(pOut, pOut, &matR);
            }
        } else {
            pOut->_12 = pOut->_13 = pOut->_14 = pOut->_21 = pOut->_23 = pOut->_24 = pOut->_31 = pOut->_32 = pOut->_34 = pOut->_41 = pOut->_42 = pOut->_43 = 0.0f;
            pOut->_11 = pScaling->x;
            pOut->_22 = pScaling->y;
            pOut->_33 = pScaling->z;
            pOut->_44 = 1.0f;
        }
    } else {
        D3DXMatrixIdentity(pOut);
    }

    if (pRotation) {
        D3DXMatrixRotationQuaternion(&matR, pRotation);
        if (pRotationCenter) {
            pOut->_41 -= pRotationCenter->x;
            pOut->_42 -= pRotationCenter->y;
            pOut->_43 -= pRotationCenter->z;
            D3DXMatrixMultiply(pOut, pOut, &matR);
            pOut->_41 += pRotationCenter->x;
            pOut->_42 += pRotationCenter->y;
            pOut->_43 += pRotationCenter->z;
        } else {
            D3DXMatrixMultiply(pOut, pOut, &matR);
        }
    }

    if (pTranslation) {
        pOut->_41 += pTranslation->x;
        pOut->_42 += pTranslation->y;
        pOut->_43 += pTranslation->z;
    }
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixAffineTransformation, (D3DXMATRIX *pOut, FLOAT Scaling, const D3DXVECTOR3 *pRotationCenter, const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation),
              (pOut, Scaling, pRotationCenter, pRotation, pTranslation))

/* Out = scaling * (centre of rotation)^-1 * rotation * centre of rotation * translation: the same for a scaling that is equal in all directions */
D3DXMATRIX *WINAPI c_D3DXMatrixAffineTransformation(D3DXMATRIX *pOut, FLOAT Scaling, const D3DXVECTOR3 *pRotationCenter, const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation)
{
    pOut->_12 = pOut->_13 = pOut->_14 = pOut->_21 = pOut->_23 = pOut->_24 = pOut->_31 = pOut->_32 = pOut->_34 = pOut->_41 = pOut->_42 = pOut->_43 = 0.0f;
    pOut->_11 = Scaling;
    pOut->_22 = Scaling;
    pOut->_33 = Scaling;
    pOut->_44 = 1.0f;

    if (pRotation) {
        D3DXMATRIXA16 matR;

        D3DXMatrixRotationQuaternion(&matR, pRotation);
        if (pRotationCenter) {
            pOut->_41 -= pRotationCenter->x;
            pOut->_42 -= pRotationCenter->y;
            pOut->_43 -= pRotationCenter->z;
            D3DXMatrixMultiply(pOut, pOut, &matR);
            pOut->_41 += pRotationCenter->x;
            pOut->_42 += pRotationCenter->y;
            pOut->_43 += pRotationCenter->z;
        } else {
            D3DXMatrixMultiply(pOut, pOut, &matR);
        }
    }

    if (pTranslation) {
        pOut->_41 += pTranslation->x;
        pOut->_42 += pTranslation->y;
        pOut->_43 += pTranslation->z;
    }
    return pOut;
}

/* The view matrix: takes the world into the space of a camera that stands at pEye and looks at pAt, with pUp pointing up. RH: right-handed, the camera looks along -z; LH: left-handed, along +z */
D3DXMATRIX *WINAPI D3DXMatrixLookAtRH(D3DXMATRIX *pOut, const D3DXVECTOR3 *pEye, const D3DXVECTOR3 *pAt, const D3DXVECTOR3 *pUp)
{
    D3DXVECTOR3 XAxis, YAxis, ZAxis;

    D3DXVec3Subtract(&ZAxis, pEye, pAt);
    D3DXVec3Normalize(&ZAxis, &ZAxis);
    D3DXVec3Cross(&XAxis, pUp, &ZAxis);
    D3DXVec3Normalize(&XAxis, &XAxis);
    D3DXVec3Cross(&YAxis, &ZAxis, &XAxis);

    pOut->_11 = XAxis.x;
    pOut->_21 = XAxis.y;
    pOut->_31 = XAxis.z;
    pOut->_41 = -D3DXVec3Dot(&XAxis, pEye);
    pOut->_12 = YAxis.x;
    pOut->_22 = YAxis.y;
    pOut->_32 = YAxis.z;
    pOut->_42 = -D3DXVec3Dot(&YAxis, pEye);
    pOut->_13 = ZAxis.x;
    pOut->_23 = ZAxis.y;
    pOut->_33 = ZAxis.z;
    pOut->_43 = -D3DXVec3Dot(&ZAxis, pEye);
    pOut->_14 = 0.0f;
    pOut->_24 = 0.0f;
    pOut->_34 = 0.0f;
    pOut->_44 = 1.0f;
    return pOut;
}

D3DXMATRIX *WINAPI D3DXMatrixLookAtLH(D3DXMATRIX *pOut, const D3DXVECTOR3 *pEye, const D3DXVECTOR3 *pAt, const D3DXVECTOR3 *pUp)
{
    D3DXVECTOR3 XAxis, YAxis, ZAxis;

    D3DXVec3Subtract(&ZAxis, pAt, pEye);
    D3DXVec3Normalize(&ZAxis, &ZAxis);
    D3DXVec3Cross(&XAxis, pUp, &ZAxis);
    D3DXVec3Normalize(&XAxis, &XAxis);
    D3DXVec3Cross(&YAxis, &ZAxis, &XAxis);

    pOut->_11 = XAxis.x;
    pOut->_21 = XAxis.y;
    pOut->_31 = XAxis.z;
    pOut->_41 = -D3DXVec3Dot(&XAxis, pEye);
    pOut->_12 = YAxis.x;
    pOut->_22 = YAxis.y;
    pOut->_32 = YAxis.z;
    pOut->_42 = -D3DXVec3Dot(&YAxis, pEye);
    pOut->_13 = ZAxis.x;
    pOut->_23 = ZAxis.y;
    pOut->_33 = ZAxis.z;
    pOut->_43 = -D3DXVec3Dot(&ZAxis, pEye);
    pOut->_14 = 0.0f;
    pOut->_24 = 0.0f;
    pOut->_34 = 0.0f;
    pOut->_44 = 1.0f;
    return pOut;
}

/* Projections with perspective: w and h are the width and height of what is seen at the near plane zn. Depth goes from 0 at zn to 1 at the far plane zf */
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveRH(D3DXMATRIX *pOut, FLOAT w, FLOAT h, FLOAT zn, FLOAT zf)
{
    pOut->_11 = 2.0f * zn / w; pOut->_12 = 0.0f;          pOut->_13 = 0.0f;               pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;          pOut->_22 = 2.0f * zn / h; pOut->_23 = 0.0f;               pOut->_24 = 0.0f;
    pOut->_31 = 0.0f;          pOut->_32 = 0.0f;          pOut->_33 = zf / (zn - zf);     pOut->_34 = -1.0f;
    pOut->_41 = 0.0f;          pOut->_42 = 0.0f;          pOut->_43 = pOut->_33 * zn;     pOut->_44 = 0.0f;
    return pOut;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveLH(D3DXMATRIX *pOut, FLOAT w, FLOAT h, FLOAT zn, FLOAT zf)
{
    pOut->_11 = 2.0f * zn / w; pOut->_12 = 0.0f;          pOut->_13 = 0.0f;               pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;          pOut->_22 = 2.0f * zn / h; pOut->_23 = 0.0f;               pOut->_24 = 0.0f;
    pOut->_31 = 0.0f;          pOut->_32 = 0.0f;          pOut->_33 = zf / (zf - zn);     pOut->_34 = 1.0f;
    pOut->_41 = 0.0f;          pOut->_42 = 0.0f;          pOut->_43 = -pOut->_33 * zn;    pOut->_44 = 0.0f;
    return pOut;
}

/* The same from fovy, the angle that is seen from the lowest to the highest edge, and Aspect, width divided by height */
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveFovRH(D3DXMATRIX *pOut, FLOAT fovy, FLOAT Aspect, FLOAT zn, FLOAT zf)
{
    FLOAT s, c, h, w;

    sincosf(fovy * 0.5f, &s, &c);
    h = c / s;
    w = h / Aspect;

    pOut->_11 = w;             pOut->_12 = 0.0f;          pOut->_13 = 0.0f;               pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;          pOut->_22 = h;             pOut->_23 = 0.0f;               pOut->_24 = 0.0f;
    pOut->_31 = 0.0f;          pOut->_32 = 0.0f;          pOut->_33 = zf / (zn - zf);     pOut->_34 = -1.0f;
    pOut->_41 = 0.0f;          pOut->_42 = 0.0f;          pOut->_43 = pOut->_33 * zn;     pOut->_44 = 0.0f;
    return pOut;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveFovLH(D3DXMATRIX *pOut, FLOAT fovy, FLOAT Aspect, FLOAT zn, FLOAT zf)
{
    FLOAT s, c, h, w;

    sincosf(fovy * 0.5f, &s, &c);
    h = c / s;
    w = h / Aspect;

    pOut->_11 = w;             pOut->_12 = 0.0f;          pOut->_13 = 0.0f;               pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;          pOut->_22 = h;             pOut->_23 = 0.0f;               pOut->_24 = 0.0f;
    pOut->_31 = 0.0f;          pOut->_32 = 0.0f;          pOut->_33 = zf / (zf - zn);     pOut->_34 = 1.0f;
    pOut->_41 = 0.0f;          pOut->_42 = 0.0f;          pOut->_43 = -pOut->_33 * zn;    pOut->_44 = 0.0f;
    return pOut;
}

/* The same from the four edges of what is seen (left, right, bottom, top) at the near plane */
D3DXMATRIX *WINAPI D3DXMatrixPerspectiveOffCenterRH(D3DXMATRIX *pOut, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf)
{
    FLOAT fInvW = 1.0f / (r - l);
    FLOAT fInvH = 1.0f / (t - b);

    pOut->_11 = 2.0f * zn * fInvW; pOut->_12 = 0.0f;              pOut->_13 = 0.0f;           pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;              pOut->_22 = 2.0f * zn * fInvH; pOut->_23 = 0.0f;           pOut->_24 = 0.0f;
    pOut->_31 = (l + r) * fInvW;   pOut->_32 = (b + t) * fInvH;   pOut->_33 = zf / (zn - zf); pOut->_34 = -1.0f;
    pOut->_41 = 0.0f;              pOut->_42 = 0.0f;              pOut->_43 = pOut->_33 * zn; pOut->_44 = 0.0f;
    return pOut;
}

D3DXMATRIX *WINAPI D3DXMatrixPerspectiveOffCenterLH(D3DXMATRIX *pOut, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf)
{
    FLOAT fInvW = 1.0f / (r - l);
    FLOAT fInvH = 1.0f / (t - b);

    pOut->_11 = 2.0f * zn * fInvW; pOut->_12 = 0.0f;              pOut->_13 = 0.0f;            pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;              pOut->_22 = 2.0f * zn * fInvH; pOut->_23 = 0.0f;            pOut->_24 = 0.0f;
    pOut->_31 = -(l + r) * fInvW;  pOut->_32 = -(b + t) * fInvH;  pOut->_33 = zf / (zf - zn);  pOut->_34 = 1.0f;
    pOut->_41 = 0.0f;              pOut->_42 = 0.0f;              pOut->_43 = -pOut->_33 * zn; pOut->_44 = 0.0f;
    return pOut;
}

/* Projections without perspective: things far away stay as large as they are. w and h, or the four edges, are the same at every depth */
D3DXMATRIX *WINAPI D3DXMatrixOrthoRH(D3DXMATRIX *pOut, FLOAT w, FLOAT h, FLOAT zn, FLOAT zf)
{
    pOut->_11 = 2.0f / w;      pOut->_12 = 0.0f;          pOut->_13 = 0.0f;               pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;          pOut->_22 = 2.0f / h;      pOut->_23 = 0.0f;               pOut->_24 = 0.0f;
    pOut->_31 = 0.0f;          pOut->_32 = 0.0f;          pOut->_33 = 1.0f / (zn - zf);   pOut->_34 = 0.0f;
    pOut->_41 = 0.0f;          pOut->_42 = 0.0f;          pOut->_43 = pOut->_33 * zn;     pOut->_44 = 1.0f;
    return pOut;
}

D3DXMATRIX *WINAPI D3DXMatrixOrthoLH(D3DXMATRIX *pOut, FLOAT w, FLOAT h, FLOAT zn, FLOAT zf)
{
    pOut->_11 = 2.0f / w;      pOut->_12 = 0.0f;          pOut->_13 = 0.0f;               pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;          pOut->_22 = 2.0f / h;      pOut->_23 = 0.0f;               pOut->_24 = 0.0f;
    pOut->_31 = 0.0f;          pOut->_32 = 0.0f;          pOut->_33 = 1.0f / (zf - zn);   pOut->_34 = 0.0f;
    pOut->_41 = 0.0f;          pOut->_42 = 0.0f;          pOut->_43 = -pOut->_33 * zn;    pOut->_44 = 1.0f;
    return pOut;
}

D3DXMATRIX *WINAPI D3DXMatrixOrthoOffCenterRH(D3DXMATRIX *pOut, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf)
{
    FLOAT fInvW = 1.0f / (r - l);
    FLOAT fInvH = 1.0f / (t - b);

    pOut->_11 = 2.0f * fInvW;     pOut->_12 = 0.0f;             pOut->_13 = 0.0f;             pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;             pOut->_22 = 2.0f * fInvH;     pOut->_23 = 0.0f;             pOut->_24 = 0.0f;
    pOut->_31 = 0.0f;             pOut->_32 = 0.0f;             pOut->_33 = 1.0f / (zn - zf); pOut->_34 = 0.0f;
    pOut->_41 = -(l + r) * fInvW; pOut->_42 = -(b + t) * fInvH; pOut->_43 = pOut->_33 * zn;   pOut->_44 = 1.0f;
    return pOut;
}

D3DXMATRIX *WINAPI D3DXMatrixOrthoOffCenterLH(D3DXMATRIX *pOut, FLOAT l, FLOAT r, FLOAT b, FLOAT t, FLOAT zn, FLOAT zf)
{
    FLOAT fInvW = 1.0f / (r - l);
    FLOAT fInvH = 1.0f / (t - b);

    pOut->_11 = 2.0f * fInvW;     pOut->_12 = 0.0f;             pOut->_13 = 0.0f;             pOut->_14 = 0.0f;
    pOut->_21 = 0.0f;             pOut->_22 = 2.0f * fInvH;     pOut->_23 = 0.0f;             pOut->_24 = 0.0f;
    pOut->_31 = 0.0f;             pOut->_32 = 0.0f;             pOut->_33 = 1.0f / (zf - zn); pOut->_34 = 0.0f;
    pOut->_41 = -(l + r) * fInvW; pOut->_42 = -(b + t) * fInvH; pOut->_43 = -pOut->_33 * zn;  pOut->_44 = 1.0f;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixShadow, (D3DXMATRIX *pOut, const D3DXVECTOR4 *pLight, const D3DXPLANE *pPlane), (pOut, pLight, pPlane))

/* Lays everything flat on a plane, seen from the light: its shadow. pLight is a place if its w is 1, a direction if w is 0 */
D3DXMATRIX *WINAPI c_D3DXMatrixShadow(D3DXMATRIX *pOut, const D3DXVECTOR4 *pLight, const D3DXPLANE *pPlane)
{
    D3DXPLANE P;
    FLOAT fDot;

    D3DXPlaneNormalize(&P, pPlane);
    fDot = D3DXPlaneDot(&P, pLight);
    P = -P;

    pOut->_11 = P.a * pLight->x + fDot;
    pOut->_21 = P.b * pLight->x;
    pOut->_31 = P.c * pLight->x;
    pOut->_41 = P.d * pLight->x;
    pOut->_12 = P.a * pLight->y;
    pOut->_22 = P.b * pLight->y + fDot;
    pOut->_32 = P.c * pLight->y;
    pOut->_42 = P.d * pLight->y;
    pOut->_13 = P.a * pLight->z;
    pOut->_23 = P.b * pLight->z;
    pOut->_33 = P.c * pLight->z + fDot;
    pOut->_43 = P.d * pLight->z;
    pOut->_14 = P.a * pLight->w;
    pOut->_24 = P.b * pLight->w;
    pOut->_34 = P.c * pLight->w;
    pOut->_44 = P.d * pLight->w + fDot;
    return pOut;
}

THROUGH_TABLE(D3DXMATRIX *, MatrixReflect, (D3DXMATRIX *pOut, const D3DXPLANE *pPlane), (pOut, pPlane))

/* The mirror image on a plane */
D3DXMATRIX *WINAPI c_D3DXMatrixReflect(D3DXMATRIX *pOut, const D3DXPLANE *pPlane)
{
    D3DXPLANE P;

    D3DXPlaneNormalize(&P, pPlane);

    FLOAT fa = -2.0f * P.a;
    FLOAT fb = -2.0f * P.b;
    FLOAT fc = -2.0f * P.c;

    pOut->_11 = fa * P.a + 1.0f;
    pOut->_12 = fb * P.a;
    pOut->_13 = fc * P.a;
    pOut->_14 = 0.0f;
    pOut->_21 = fa * P.b;
    pOut->_22 = fb * P.b + 1.0f;
    pOut->_23 = fc * P.b;
    pOut->_24 = 0.0f;
    pOut->_31 = fa * P.c;
    pOut->_32 = fb * P.c;
    pOut->_33 = fc * P.c + 1.0f;
    pOut->_34 = 0.0f;
    pOut->_41 = fa * P.d;
    pOut->_42 = fb * P.d;
    pOut->_43 = fc * P.d;
    pOut->_44 = 1.0f;
    return pOut;
}


/*
 * Quaternions: rotations as four numbers: x, y, z are the axis times the sine of half the angle, w is its cosine. So one that is a rotation has a length of 1
 */

THROUGH_TABLE(void, QuaternionToAxisAngle, (const D3DXQUATERNION *pQ, D3DXVECTOR3 *pAxis, FLOAT *pAngle), (pQ, pAxis, pAngle))

/* Each of the two results may be NULL. The axis does not come out with a length of 1, but with the sine of half the angle: it is x, y, z divided by the length of the whole quaternion */
void WINAPI c_D3DXQuaternionToAxisAngle(const D3DXQUATERNION *pQ, D3DXVECTOR3 *pAxis, FLOAT *pAngle)
{
    FLOAT fNorm = D3DXQuaternionLengthSq(pQ);

    if (fNorm > FLT_MIN) {
        if (pAxis) {
            FLOAT fScale = 1.0f / sqrtf(fNorm);

            pAxis->x = pQ->x * fScale;
            pAxis->y = pQ->y * fScale;
            pAxis->z = pQ->z * fScale;
        }
        if (pAngle)
            *pAngle = 2.0f * acosf(pQ->w);
    } else {
        if (pAxis) {
            pAxis->x = 1.0f;
            pAxis->y = 0.0f;
            pAxis->z = 0.0f;
        }
        if (pAngle)
            *pAngle = 0.0f;
    }
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionRotationMatrix, (D3DXQUATERNION *pOut, const D3DXMATRIX *pM), (pOut, pM))

/* The biggest of the four numbers is found from the diagonal by a square root, the other three by dividing by it */
D3DXQUATERNION *WINAPI c_D3DXQuaternionRotationMatrix(D3DXQUATERNION *pOut, const D3DXMATRIX *pM)
{
    FLOAT s;
    FLOAT fTrace = pM->_11 + pM->_22 + pM->_33;

    if (fTrace > 0.0f) {
        s = sqrtf(fTrace + 1.0f) * 0.5f;
        pOut->w = s;
        s = 0.25f / s;
        pOut->x = (pM->_23 - pM->_32) * s;
        pOut->y = (pM->_31 - pM->_13) * s;
        pOut->z = (pM->_12 - pM->_21) * s;
    } else {
        FLOAT fDiag[3];
        INT iNext[3] = { 1, 2, 0 };
        INT i, j, k;

        fDiag[0] = pM->_11 - pM->_22 - pM->_33;
        fDiag[1] = pM->_22 - pM->_11 - pM->_33;
        fDiag[2] = pM->_33 - (pM->_11 + pM->_22);

        i = fDiag[0] >= fDiag[1] ? 0 : 1;
        i = fDiag[i] >= fDiag[2] ? i : 2;
        j = iNext[i];
        k = iNext[j];

        s = sqrtf(fDiag[i] + 1.0f) * 0.5f;
        ((FLOAT *)pOut)[i] = s;
        s = 0.25f / s;
        ((FLOAT *)pOut)[j] = (pM->m[i][j] + pM->m[j][i]) * s;
        ((FLOAT *)pOut)[k] = (pM->m[i][k] + pM->m[k][i]) * s;
        pOut->w = (pM->m[j][k] - pM->m[k][j]) * s;
    }
    return pOut;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionRotationAxis, (D3DXQUATERNION *pOut, const D3DXVECTOR3 *pV, FLOAT Angle), (pOut, pV, Angle))

/* pV may have any length */
D3DXQUATERNION *WINAPI c_D3DXQuaternionRotationAxis(D3DXQUATERNION *pOut, const D3DXVECTOR3 *pV, FLOAT Angle)
{
    D3DXVECTOR3 V;
    FLOAT s;

    D3DXVec3Normalize(&V, pV);
    sincosf(Angle * 0.5f, &s, &pOut->w);
    pOut->x = V.x * s;
    pOut->y = V.y * s;
    pOut->z = V.z * s;
    return pOut;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionRotationYawPitchRoll, (D3DXQUATERNION *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll), (pOut, Yaw, Pitch, Roll))

/* First Roll round the z axis, then Pitch round x, then Yaw round y */
D3DXQUATERNION *WINAPI c_D3DXQuaternionRotationYawPitchRoll(D3DXQUATERNION *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll)
{
    FLOAT sr, cr, sp, cp, sy, cy;

    sincosf(Roll * 0.5f, &sr, &cr);
    sincosf(Pitch * 0.5f, &sp, &cp);
    sincosf(Yaw * 0.5f, &sy, &cy);

    pOut->x = cy * sp * cr + sy * cp * sr;
    pOut->y = sy * cp * cr - cy * sp * sr;
    pOut->z = cy * cp * sr - sy * sp * cr;
    pOut->w = cy * cp * cr + sy * sp * sr;
    return pOut;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionMultiply, (D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2), (pOut, pQ1, pQ2))

/* First the rotation Q1, then Q2. (In most books that is written Q2 * Q1) */
D3DXQUATERNION *WINAPI c_D3DXQuaternionMultiply(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2)
{
    /* Each number of Q2 times all four of Q1; four sums at once on the x87's stack, in the order x, y, z, w when they are done. Written by hand in the library too, like c_D3DXVec2TransformCoord */
    __asm {
        mov     eax, pQ2
        mov     edx, pQ1
        mov     ecx, pOut

        fld     dword ptr [eax + 12]    ; w of Q2
        fmul    dword ptr [edx]
        fld     dword ptr [eax + 12]
        fmul    dword ptr [edx + 8]
        fld     dword ptr [eax + 12]
        fmul    dword ptr [edx + 4]
        fld     dword ptr [eax + 12]
        fmul    dword ptr [edx + 12]
        fxch    st(3)

        fld     dword ptr [eax]         ; x
        fmul    dword ptr [edx + 12]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 4]
        fld     dword ptr [eax]
        fmul    dword ptr [edx + 8]
        fld     dword ptr [eax]
        fmul    dword ptr [edx]
        fxch    st(3)

        faddp   st(4), st
        fsubp   st(4), st
        faddp   st(4), st
        fsubp   st(4), st

        fld     dword ptr [eax + 4]     ; y
        fmul    dword ptr [edx + 8]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 12]
        fld     dword ptr [eax + 4]
        fmul    dword ptr [edx + 4]
        fxch    st(3)

        faddp   st(4), st
        faddp   st(4), st
        fsubp   st(4), st
        fsubp   st(4), st

        fld     dword ptr [eax + 8]     ; z
        fmul    dword ptr [edx + 4]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 12]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx]
        fld     dword ptr [eax + 8]
        fmul    dword ptr [edx + 8]
        fxch    st(3)

        fsubp   st(4), st
        faddp   st(4), st
        faddp   st(4), st
        fsubp   st(4), st

        fstp    dword ptr [ecx]
        fstp    dword ptr [ecx + 4]
        fstp    dword ptr [ecx + 8]
        fstp    dword ptr [ecx + 12]
    }
    return pOut;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionNormalize, (D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ), (pOut, pQ))

D3DXQUATERNION *WINAPI c_D3DXQuaternionNormalize(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    FLOAT fNorm = D3DXQuaternionLengthSq(pQ);

    if (WithinEpsilon(fNorm, 1.0f)) {
        if (pOut != pQ)
            *pOut = *pQ;
    } else if (fNorm > FLT_MIN) {
        *pOut = *pQ / sqrtf(fNorm);
    } else {
        pOut->x = 0.0f;
        pOut->y = 0.0f;
        pOut->z = 0.0f;
        pOut->w = 0.0f;
    }
    return pOut;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionInverse, (D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ), (pOut, pQ))

#define SMALLEST_NORM   1.0842022e-019f     /* 2^-63, the root of FLT_MIN (2^-126) */

/* The rotation back: (-x, -y, -z, w), divided by the square of the length. One without a length becomes 0 */
D3DXQUATERNION *WINAPI c_D3DXQuaternionInverse(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    FLOAT fNorm = D3DXQuaternionLengthSq(pQ);

    if (fNorm > SMALLEST_NORM) {
        D3DXQuaternionConjugate(pOut, pQ);
        if (!WithinEpsilon(fNorm, 1.0f))
            *pOut /= fNorm;
    } else {
        pOut->x = 0.0f;
        pOut->y = 0.0f;
        pOut->z = 0.0f;
        pOut->w = 0.0f;
    }
    return pOut;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionLn, (D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ), (pOut, pQ))

/* The natural logarithm of a quaternion with a length of 1: from (axis times the sine of an angle, its cosine) to (axis times the angle, 0). The angle here is half that of the rotation */
D3DXQUATERNION *WINAPI c_D3DXQuaternionLn(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    if (pQ->w < 1.0f) {
        FLOAT fTheta = acosf(pQ->w);
        FLOAT fSin = sinf(fTheta);

        if (!WithinEpsilon(fSin, 0.0f)) {
            FLOAT fScale = fTheta / fSin;

            pOut->x = pQ->x * fScale;
            pOut->y = pQ->y * fScale;
            pOut->z = pQ->z * fScale;
        } else {
            pOut->x = pQ->x;
            pOut->y = pQ->y;
            pOut->z = pQ->z;
        }
    } else {
        pOut->x = pQ->x;
        pOut->y = pQ->y;
        pOut->z = pQ->z;
    }
    pOut->w = 0.0f;
    return pOut;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionExp, (D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ), (pOut, pQ))

/* The way back; pQ->w is not looked at */
D3DXQUATERNION *WINAPI c_D3DXQuaternionExp(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    FLOAT fTheta = sqrtf(pQ->x * pQ->x + pQ->y * pQ->y + pQ->z * pQ->z);
    FLOAT fSin;

    sincosf(fTheta, &fSin, &pOut->w);
    if (WithinEpsilon(fSin, 0.0f)) {
        if (pOut != pQ) {
            pOut->x = pQ->x;
            pOut->y = pQ->y;
            pOut->z = pQ->z;
        }
    } else {
        FLOAT fScale = fSin / fTheta;

        pOut->x = pQ->x * fScale;
        pOut->y = pQ->y * fScale;
        pOut->z = pQ->z * fScale;
    }
    return pOut;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionSlerp, (D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, FLOAT t), (pOut, pQ1, pQ2, t))

/* Between two rotations: Q1 for t = 0, Q2 for t = 1, with even speed on the arc between them, the shorter way round. Where the two are nearly the same, on the straight line */
D3DXQUATERNION *WINAPI c_D3DXQuaternionSlerp(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, FLOAT t)
{
    FLOAT s = 1.0f - t;
    FLOAT fCos = D3DXQuaternionDot(pQ1, pQ2);
    FLOAT fSign = fCos >= 0.0f ? 1.0f : -1.0f;

    fCos *= fSign;
    if (1.0f - fCos > FLT_EPSILON) {
        FLOAT fSin = sqrtf(1.0f - fCos * fCos);
        FLOAT fOmega = atan2f(fSin, fCos);
        FLOAT fInvSin = 1.0f / fSin;

        s = sinf(s * fOmega) * fInvSin;
        t = sinf(t * fOmega) * fInvSin;
    }
    t *= fSign;

    pOut->x = s * pQ1->x + t * pQ2->x;
    pOut->y = s * pQ1->y + t * pQ2->y;
    pOut->z = s * pQ1->z + t * pQ2->z;
    pOut->w = s * pQ1->w + t * pQ2->w;
    return pOut;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionSquad, (D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pA, const D3DXQUATERNION *pB, const D3DXQUATERNION *pC, FLOAT t), (pOut, pQ1, pA, pB, pC, t))

/* A smooth curve from Q1 (t = 0) to C (t = 1). A, B and C come from the function below */
D3DXQUATERNION *WINAPI c_D3DXQuaternionSquad(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pA, const D3DXQUATERNION *pB, const D3DXQUATERNION *pC, FLOAT t)
{
    D3DXQUATERNION QA, QB;

    D3DXQuaternionSlerp(&QA, pQ1, pC, t);
    D3DXQuaternionSlerp(&QB, pA, pB, t);
    D3DXQuaternionSlerp(pOut, &QA, &QB, 2.0f * t * (1.0f - t));
    return pOut;
}

THROUGH_TABLE(void, QuaternionSquadSetup, (D3DXQUATERNION *pAOut, D3DXQUATERNION *pBOut, D3DXQUATERNION *pCOut, const D3DXQUATERNION *pQ0, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, const D3DXQUATERNION *pQ3),
              (pAOut, pBOut, pCOut, pQ0, pQ1, pQ2, pQ3))

/* The points between which c_D3DXQuaternionSquad moves from Q1 to Q2, so that the way through a row of quaternions has no corners */
void WINAPI c_D3DXQuaternionSquadSetup(D3DXQUATERNION *pAOut, D3DXQUATERNION *pBOut, D3DXQUATERNION *pCOut, const D3DXQUATERNION *pQ0, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, const D3DXQUATERNION *pQ3)
{
    D3DXQUATERNION Q0, Q1, Q2, Q3, LnA, LnB, Inv, Exp;

    Q0 = *pQ0;
    Q1 = *pQ1;
    Q2 = *pQ2;
    Q3 = *pQ3;

    /* A quaternion and its negative are the same rotation: take the one that is nearer to its neighbour */
    if (D3DXQuaternionLengthSq(&(Q0 + Q1)) < D3DXQuaternionLengthSq(&(Q0 - Q1)))
        Q0 = -Q0;
    if (D3DXQuaternionLengthSq(&(Q1 + Q2)) < D3DXQuaternionLengthSq(&(Q1 - Q2)))
        Q2 = -Q2;
    if (D3DXQuaternionLengthSq(&(Q2 + Q3)) < D3DXQuaternionLengthSq(&(Q2 - Q3)))
        Q3 = -Q3;

    D3DXQuaternionInverse(&Inv, &Q1);
    D3DXQuaternionLn(&LnA, &(Inv * Q0));
    D3DXQuaternionLn(&LnB, &(Inv * Q2));
    D3DXQuaternionExp(&Exp, &((LnB + LnA) * -0.25f));
    *pAOut = Q1 * Exp;

    D3DXQuaternionInverse(&Inv, &Q2);
    D3DXQuaternionLn(&LnA, &(Inv * Q1));
    D3DXQuaternionLn(&LnB, &(Inv * Q3));
    D3DXQuaternionExp(&Exp, &((LnB + LnA) * -0.25f));
    *pBOut = Q2 * Exp;

    *pCOut = Q2;
}

THROUGH_TABLE(D3DXQUATERNION *, QuaternionBaryCentric, (D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, const D3DXQUATERNION *pQ3, FLOAT f, FLOAT g), (pOut, pQ1, pQ2, pQ3, f, g))

/* What BaryCentric does for vectors, on arcs in place of straight lines */
D3DXQUATERNION *WINAPI c_D3DXQuaternionBaryCentric(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, const D3DXQUATERNION *pQ3, FLOAT f, FLOAT g)
{
    D3DXQUATERNION QA, QB;
    FLOAT s = f + g;

    if (WithinEpsilon(s, 0.0f)) {
        if (pOut != pQ1)
            *pOut = *pQ1;
    } else {
        D3DXQuaternionSlerp(&QA, pQ1, pQ2, s);
        D3DXQuaternionSlerp(&QB, pQ1, pQ3, s);
        D3DXQuaternionSlerp(pOut, &QA, &QB, g / s);
    }
    return pOut;
}


/*
 * Planes: a * x + b * y + c * z + d = 0. (a, b, c) is the plane's normal
 */

THROUGH_TABLE(D3DXPLANE *, PlaneNormalize, (D3DXPLANE *pOut, const D3DXPLANE *pP), (pOut, pP))

/* The same plane with a normal of length 1, so that d is the distance of the origin from it: positive on the side to which the normal points */
D3DXPLANE *WINAPI c_D3DXPlaneNormalize(D3DXPLANE *pOut, const D3DXPLANE *pP)
{
    FLOAT fNorm = D3DXVec3LengthSq((const D3DXVECTOR3 *)pP);

    if (WithinEpsilon(fNorm, 1.0f)) {
        if (pOut != pP)
            *pOut = *pP;
    } else if (fNorm > FLT_MIN) {
        FLOAT fScale = 1.0f / sqrtf(fNorm);

        pOut->a = pP->a * fScale;
        pOut->b = pP->b * fScale;
        pOut->c = pP->c * fScale;
        pOut->d = pP->d * fScale;
    } else {
        pOut->a = 0.0f;
        pOut->b = 0.0f;
        pOut->c = 0.0f;
        pOut->d = 0.0f;
    }
    return pOut;
}

THROUGH_TABLE(D3DXVECTOR3 *, PlaneIntersectLine, (D3DXVECTOR3 *pOut, const D3DXPLANE *pP, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2), (pOut, pP, pV1, pV2))

/* Where the straight line through V1 and V2 meets the plane; it need not be between the two. NULL if it is parallel to the plane */
D3DXVECTOR3 *WINAPI c_D3DXPlaneIntersectLine(D3DXVECTOR3 *pOut, const D3DXPLANE *pP, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2)
{
    FLOAT fDelta = D3DXPlaneDotNormal(pP, pV1) - D3DXPlaneDotNormal(pP, pV2);
    FLOAT t;

    if (fDelta == 0.0f)
        return NULL;
    t = D3DXPlaneDotCoord(pP, pV1) / fDelta;
    if (!_finite(t))
        return NULL;

    return D3DXVec3Lerp(pOut, pV1, pV2, t);
}

THROUGH_TABLE(D3DXPLANE *, PlaneFromPointNormal, (D3DXPLANE *pOut, const D3DXVECTOR3 *pPoint, const D3DXVECTOR3 *pNormal), (pOut, pPoint, pNormal))

/* The normal is taken as it is, with any length. pOut must not lie over pPoint, which is read once more at the end */
D3DXPLANE *WINAPI c_D3DXPlaneFromPointNormal(D3DXPLANE *pOut, const D3DXVECTOR3 *pPoint, const D3DXVECTOR3 *pNormal)
{
    pOut->a = pNormal->x;
    pOut->b = pNormal->y;
    pOut->c = pNormal->z;
    pOut->d = -D3DXVec3Dot(pPoint, pNormal);
    return pOut;
}

THROUGH_TABLE(D3DXPLANE *, PlaneFromPoints, (D3DXPLANE *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3), (pOut, pV1, pV2, pV3))

/* The plane through three points, with a normal of length 1. pOut must not lie over pV1, which is read once more at the end */
D3DXPLANE *WINAPI c_D3DXPlaneFromPoints(D3DXPLANE *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3)
{
    D3DXVECTOR3 V12 = *pV1 - *pV2;
    D3DXVECTOR3 V13 = *pV1 - *pV3;

    D3DXVec3Cross((D3DXVECTOR3 *)pOut, &V12, &V13);
    D3DXVec3Normalize((D3DXVECTOR3 *)pOut, (const D3DXVECTOR3 *)pOut);
    pOut->d = -D3DXPlaneDotNormal(pOut, pV1);
    return pOut;
}

THROUGH_TABLE(D3DXPLANE *, PlaneTransform, (D3DXPLANE *pOut, const D3DXPLANE *pP, const D3DXMATRIX *pM), (pOut, pP, pM))

/* The plane as a vector of four, times M. To move a plane along with points that are multiplied by a matrix, M must be the inverse of that matrix with rows and columns exchanged */
D3DXPLANE *WINAPI c_D3DXPlaneTransform(D3DXPLANE *pOut, const D3DXPLANE *pP, const D3DXMATRIX *pM)
{
    const D3DXPLANE *p = pP;        /* only for the compiler: read through pP itself, it adds the four products in another order. Our guess */
    D3DXPLANE P;

    P.a = p->a * pM->_11 + p->b * pM->_21 + p->c * pM->_31 + p->d * pM->_41;
    P.b = p->a * pM->_12 + p->b * pM->_22 + p->c * pM->_32 + p->d * pM->_42;
    P.c = p->a * pM->_13 + p->b * pM->_23 + p->c * pM->_33 + p->d * pM->_43;
    P.d = p->a * pM->_14 + p->b * pM->_24 + p->c * pM->_34 + p->d * pM->_44;
    *pOut = P;
    return pOut;
}


/*
 * Colours, and how much light a surface throws back
 */

/* From grey (0) to the colour as it is (1) and beyond. The three weights say how bright red, green and blue are to the eye */
D3DXCOLOR *WINAPI D3DXColorAdjustSaturation(D3DXCOLOR *pOut, const D3DXCOLOR *pC, FLOAT s)
{
    FLOAT fGrey = pC->r * 0.2125f + pC->g * 0.7154f + pC->b * 0.0721f;

    pOut->r = fGrey + s * (pC->r - fGrey);
    pOut->g = fGrey + s * (pC->g - fGrey);
    pOut->b = fGrey + s * (pC->b - fGrey);
    pOut->a = pC->a;
    return pOut;
}

/* From a middle grey (0) to the colour as it is (1) and beyond */
D3DXCOLOR *WINAPI D3DXColorAdjustContrast(D3DXCOLOR *pOut, const D3DXCOLOR *pC, FLOAT c)
{
    pOut->r = 0.5f + c * (pC->r - 0.5f);
    pOut->g = 0.5f + c * (pC->g - 0.5f);
    pOut->b = 0.5f + c * (pC->b - 0.5f);
    pOut->a = pC->a;
    return pOut;
}

static inline FLOAT _D3DX_SQR(FLOAT f)
{
    return f * f;
}

/* How much of the light a surface throws back: Fresnel's formula for light that is not polarised, from the cosine of the angle at which it falls in and the refraction index. fPerp and fPar are the two directions
 * of polarisation. The brackets around _D3DX_SQR(1.0f - c2) look needless, but this compiler multiplies in the order that brackets give: without them the bytes differ */
FLOAT WINAPI D3DXFresnelTerm(FLOAT CosTheta, FLOAT RefractionIndex)
{
    FLOAT c2, a2, a, fPerp, fPar, fResult;

    if (CosTheta < FLT_MIN)
        return 1.0f;

    c2 = _D3DX_SQR(CosTheta);
    a2 = fabsf(_D3DX_SQR(RefractionIndex) - 1.0f + c2);
    a = sqrtf(a2);

    fPerp = (a2 - 2.0f * a * CosTheta + c2)
          / (a2 + 2.0f * a * CosTheta + c2);
    fPar = fPerp * (a2 - 2.0f * a * (1.0f - c2) / CosTheta + (_D3DX_SQR(1.0f - c2)) / c2)
                 / (a2 + 2.0f * a * (1.0f - c2) / CosTheta + (_D3DX_SQR(1.0f - c2)) / c2);

    fResult = 0.5f * (fPerp + fPar);
    if (fResult > 1.0f)
        fResult = 1.0f;
    if (fResult < 0.0f)
        fResult = 0.0f;
    return fResult;
}
