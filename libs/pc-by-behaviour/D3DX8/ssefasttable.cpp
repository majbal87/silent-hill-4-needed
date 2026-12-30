/* ssefasttable.cpp: puts the functions for SSE into the table through which D3DX's mathematics is called (libs/pc/D3DX8/math/d3dxmath.h). D3DXCpuOptimizations calls it on a processor with SSE but without SSE2. Written anew
 * from the library's code; tested by behaviour, not proven by bytes (../README.md). */
#include "d3dxmath.h"

#define SSE(name)   sse_##name
#define SSE2(name)  sse2_##name
#include "prototypes.inl"

void sse_D3DXInitFastTable(D3DXFASTTABLE *pTable)
{
    pTable->pfnVec2Transform = sse_D3DXVec2Transform;
    pTable->pfnVec3Transform = sse_D3DXVec3Transform;
    pTable->pfnVec4Transform = sse_D3DXVec4Transform;
    pTable->pfnMatrixMultiply = sse_D3DXMatrixMultiply;
    pTable->pfnMatrixMultiplyTranspose = sse_D3DXMatrixMultiplyTranspose;
    pTable->pfnVec2TransformNormal = sse_D3DXVec2TransformNormal;
    pTable->pfnVec3TransformNormal = sse_D3DXVec3TransformNormal;
    pTable->pfnVec3Normalize = sse_D3DXVec3Normalize;
    pTable->pfnVec4Normalize = sse_D3DXVec4Normalize;
    pTable->pfnVec2TransformCoord = sse_D3DXVec2TransformCoord;
    pTable->pfnVec3TransformCoord = sse_D3DXVec3TransformCoord;
    pTable->pfnMatrixfDeterminant = sse_D3DXMatrixDeterminant;
    pTable->pfnPlaneFromPoints = sse_D3DXPlaneFromPoints;
    pTable->pfnVec4Cross = sse_D3DXVec4Cross;
    pTable->pfnVec2Hermite = sse_D3DXVec2Hermite;
    pTable->pfnMatrixInverse = sse_D3DXMatrixInverse;
    pTable->pfnQuaternionMultiply = sse_D3DXQuaternionMultiply;
    pTable->pfnQuaternionNormalize = sse_D3DXQuaternionNormalize;
    pTable->pfnPlaneNormalize = sse_D3DXPlaneNormalize;
    pTable->pfnPlaneIntersectLine = sse_D3DXPlaneIntersectLine;
    pTable->pfnQuaternionRotationMatrix = sse_D3DXQuaternionRotationMatrix;
    pTable->pfnQuaternionRotationYawPitchRoll = sse_D3DXQuaternionRotationYawPitchRoll;
    *(void **)&pTable->pfnMatrixShadow = sse_D3DXMatrixShadow;                      /* its type says D3DMATRIX, the table's D3DXMATRIX */
    pTable->pfnMatrixReflect = sse_D3DXMatrixReflect;
    pTable->pfnQuaternionInverse = sse_D3DXQuaternionInverse;
    pTable->pfnVec2CatmullRom = sse_D3DXVec2CatmullRom;
    pTable->pfnVec2BaryCentric = sse_D3DXVec2BaryCentric;
    pTable->pfnVec3Hermite = sse_D3DXVec3Hermite;
    pTable->pfnVec3CatmullRom = sse_D3DXVec3CatmullRom;
    pTable->pfnVec3BaryCentric = sse_D3DXVec3BaryCentric;
    pTable->pfnVec4Hermite = sse_D3DXVec4Hermite;
    pTable->pfnVec4CatmullRom = sse_D3DXVec4CatmullRom;
    pTable->pfnVec4BaryCentric = sse_D3DXVec4BaryCentric;
}
