/* cases.h: which functions the test calls, and with what. Included by test.cpp alone */
#include "../D3DX8/ssevec.h"

/* Microsoft's, with the names that run.py gives them */
#define SSE(name)   SSE_##name
#define SSE2(name)  SSE2_##name
#include "../D3DX8/prototypes.inl"
void SSE_D3DXInitFastTable(D3DXFASTTABLE *pTable);
void SSE2_D3DXInitFastTable(D3DXFASTTABLE *pTable);
#undef SSE
#undef SSE2
/* ours */
#define SSE(name)   sse_##name
#define SSE2(name)  sse2_##name
#include "../D3DX8/prototypes.inl"

/* sse2_sincos takes its argument in the register xmm0, returns the result there and takes 16 bytes off the stack that nobody wrote to. Intel's compiler calls such a register an unsigned __int64 in the name */
unsigned __int64 __stdcall SSE2_sincos(unsigned __int64);
__m128 __stdcall sse2_sincos(__m128 vAngle);

static void __stdcall TheirSinCos(float *pOut, const float *pfAngle)
{
    __asm {
        mov     eax, pfAngle
        movups  xmm0, [eax]
        sub     esp, 16
        call    SSE2_sincos
        mov     eax, pOut
        movups  [eax], xmm0
    }
}

static void __stdcall OurSinCos(float *pOut, const float *pfAngle)
{
    STORE4(pOut, sse2_sincos(LOAD4(pfAngle)));
}

struct CASE
{
    const char *pszMember, *pszName, *pszArgs;      /* the letters: see Test in test.cpp */
    const void *pTheirs, *pOurs;
    BOOL bReturnsFloat, bNoReturn;
};

#define ONE(member, name, args)     { member, "sse_" #name, args, SSE_##name, sse_##name, FALSE, FALSE },
#define TWO(member, name, args)     { member, "sse2_" #name, args, SSE2_##name, sse2_##name, FALSE, FALSE },
#define BOTH(member, name, args)    ONE(member, name, args) TWO(member "2", name, args)
#define MATH "d3dxmathsse"
#define QUAT "d3dxquatsse"

static const CASE g_Cases[] = {
    { "d3dxtrigsse", "sse_SinCos4", "a4oo", SSE_SinCos4, sse_SinCos4, FALSE, TRUE },
    { "d3dxtrigsse2", "sse2_SinCos4", "a4oo", SSE2_SinCos4, sse2_SinCos4, FALSE, TRUE },
    { "d3dxtrigsse2", "sse2_sincos", "o4", TheirSinCos, OurSinCos, FALSE, TRUE },
    ONE(QUAT, D3DXQuaternionMultiply, "o44")
    ONE(QUAT, D3DXQuaternionNormalize, "o4")
    ONE(QUAT, D3DXQuaternionInverse, "o4")
    BOTH(QUAT, D3DXQuaternionRotationMatrix, "om")
    BOTH(QUAT, D3DXQuaternionRotationYawPitchRoll, "offf")
    ONE(MATH, D3DXVec2Transform, "o2m")
    ONE(MATH, D3DXVec2TransformCoord, "o2m")
    ONE(MATH, D3DXVec2TransformNormal, "o2m")
    ONE(MATH, D3DXVec4Normalize, "o4")
    ONE(MATH, D3DXVec2CatmullRom, "o2222f")
    ONE(MATH, D3DXVec3CatmullRom, "o3333f")
    ONE(MATH, D3DXVec4CatmullRom, "o4444f")
    ONE(MATH, D3DXVec2Hermite, "o2222f")
    ONE(MATH, D3DXVec3Hermite, "o3333f")
    ONE(MATH, D3DXVec4Hermite, "o4444f")
    ONE(MATH, D3DXVec2BaryCentric, "o222ff")
    ONE(MATH, D3DXVec3BaryCentric, "o333ff")
    ONE(MATH, D3DXVec4BaryCentric, "o444ff")
    ONE(MATH, D3DXPlaneIntersectLine, "o433")
    BOTH(MATH, D3DXVec3TransformNormal, "o3m")
    BOTH(MATH, D3DXVec3Transform, "o3m")
    BOTH(MATH, D3DXVec3TransformCoord, "o3m")
    BOTH(MATH, D3DXVec4Transform, "o4m")
    BOTH(MATH, D3DXMatrixMultiply, "omm")
    BOTH(MATH, D3DXVec3Normalize, "o3")
    BOTH(MATH, D3DXPlaneNormalize, "o4")
    BOTH(MATH, D3DXMatrixInverse, "odm")
    BOTH(MATH, D3DXMatrixMultiplyTranspose, "omm")
    BOTH(MATH, D3DXVec4Cross, "o444")
    { "d3dxmathsse", "sse_D3DXMatrixDeterminant", "m", SSE_D3DXMatrixDeterminant, sse_D3DXMatrixDeterminant, TRUE, FALSE },
    { "d3dxmathsse2", "sse2_D3DXMatrixDeterminant", "m", SSE2_D3DXMatrixDeterminant, sse2_D3DXMatrixDeterminant, TRUE, FALSE },
    BOTH(MATH, D3DXPlaneFromPoints, "o333")
    BOTH(MATH, D3DXMatrixShadow, "o44")
    BOTH(MATH, D3DXMatrixReflect, "o4")
    TWO(MATH "2", D3DXMatrixRotationX, "of")
    TWO(MATH "2", D3DXMatrixRotationY, "of")
};
#define CASES ((int)(sizeof(g_Cases) / sizeof(g_Cases[0])))
