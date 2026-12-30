/* ssefasttable2.cpp: puts the functions for SSE2 into the table through which D3DX's mathematics is called (libs/pc/D3DX8/math/d3dxmath.h). D3DXCpuOptimizations calls it on a processor with SSE2. Where there is no SSE2
 * version in the program it is the one for SSE; only for the inverse of a quaternion the table keeps what it had, though there is one for SSE. Written anew from the library's code; tested by behaviour, not proven by bytes
 * (../README.md). */
#include "d3dxmath.h"

#define SSE(name)   sse_##name
#define SSE2(name)  sse2_##name
#include "prototypes.inl"

void sse2_D3DXInitFastTable(D3DXFASTTABLE *pTable)
{
    pTable->pfnVec2Transform = sse_D3DXVec2Transform;
    pTable->pfnVec3Transform = sse2_D3DXVec3Transform;
    pTable->pfnVec4Transform = sse2_D3DXVec4Transform;
    pTable->pfnMatrixMultiply = sse2_D3DXMatrixMultiply;
    pTable->pfnMatrixMultiplyTranspose = sse2_D3DXMatrixMultiplyTranspose;
    pTable->pfnVec2TransformNormal = sse_D3DXVec2TransformNormal;
    pTable->pfnVec3TransformNormal = sse2_D3DXVec3TransformNormal;
    pTable->pfnVec3Normalize = sse2_D3DXVec3Normalize;
    pTable->pfnVec4Normalize = sse_D3DXVec4Normalize;
    pTable->pfnVec2TransformCoord = sse_D3DXVec2TransformCoord;
    pTable->pfnVec3TransformCoord = sse2_D3DXVec3TransformCoord;
    pTable->pfnMatrixfDeterminant = sse2_D3DXMatrixDeterminant;
    pTable->pfnPlaneFromPoints = sse2_D3DXPlaneFromPoints;
    pTable->pfnVec4Cross = sse2_D3DXVec4Cross;
    pTable->pfnVec2Hermite = sse_D3DXVec2Hermite;
    pTable->pfnMatrixInverse = sse2_D3DXMatrixInverse;
    pTable->pfnQuaternionMultiply = sse_D3DXQuaternionMultiply;
    pTable->pfnQuaternionNormalize = sse_D3DXQuaternionNormalize;
    pTable->pfnPlaneNormalize = sse2_D3DXPlaneNormalize;
    pTable->pfnPlaneIntersectLine = sse_D3DXPlaneIntersectLine;
    pTable->pfnQuaternionRotationMatrix = sse2_D3DXQuaternionRotationMatrix;
    pTable->pfnQuaternionRotationYawPitchRoll = sse2_D3DXQuaternionRotationYawPitchRoll;
    *(void **)&pTable->pfnMatrixShadow = sse2_D3DXMatrixShadow;                     /* its type says D3DMATRIX, the table's D3DXMATRIX */
    pTable->pfnMatrixReflect = sse2_D3DXMatrixReflect;
    pTable->pfnMatrixRotationX = sse2_D3DXMatrixRotationX;
    pTable->pfnMatrixRotationY = sse2_D3DXMatrixRotationY;
    pTable->pfnVec2CatmullRom = sse_D3DXVec2CatmullRom;
    pTable->pfnVec2BaryCentric = sse_D3DXVec2BaryCentric;
    pTable->pfnVec3Hermite = sse_D3DXVec3Hermite;
    pTable->pfnVec3CatmullRom = sse_D3DXVec3CatmullRom;
    pTable->pfnVec3BaryCentric = sse_D3DXVec3BaryCentric;
    pTable->pfnVec4Hermite = sse_D3DXVec4Hermite;
    pTable->pfnVec4CatmullRom = sse_D3DXVec4CatmullRom;
    pTable->pfnVec4BaryCentric = sse_D3DXVec4BaryCentric;
}
