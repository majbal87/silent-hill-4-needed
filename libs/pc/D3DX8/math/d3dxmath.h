/* d3dxmath.h: what the files of D3DX's mathematics share. Every function of the SDK's d3dx8math.h that is worth it exists several times: in C (c_, d3dxmath.cpp), for the x87 by hand (x86_, d3dxmathx86.cpp), for
 * AMD's 3DNow! (x3d_) and for Intel's SSE and SSE2 (sse_, sse2_). The game calls the name of the SDK, which jumps through a table of addresses; D3DXCpuOptimizations (cpudetect.cpp) fills the table with the best ones
 * for the processor.
 * The names D3DXFASTTABLE, g_D3DXFastTable, g_D3DXFastTableC, g_CpuOptimization and those of the functions are Microsoft's, from the library file; the order of the table is the library's; the names of its fields are ours. */
#ifndef D3DXMATH_H
#define D3DXMATH_H
#include <windows.h>
#include <d3dx8.h>

/* The answer of D3DXCpuOptimizations. The words are those of a later SDK (DirectX 9's d3dx9math.h); the numbers are the same here */
typedef enum _D3DX_CPU_OPTIMIZATION
{
    D3DX_NOT_OPTIMIZED = 0,
    D3DX_3DNOW_OPTIMIZED,
    D3DX_SSE2_OPTIMIZED,
    D3DX_SSE_OPTIMIZED
} D3DX_CPU_OPTIMIZATION;

struct D3DXFASTTABLE
{
    D3DXVECTOR4    *(WINAPI *pfnVec2Transform)(D3DXVECTOR4 *, const D3DXVECTOR2 *, const D3DXMATRIX *);
    D3DXVECTOR4    *(WINAPI *pfnVec3Transform)(D3DXVECTOR4 *, const D3DXVECTOR3 *, const D3DXMATRIX *);
    D3DXVECTOR4    *(WINAPI *pfnVec4Transform)(D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXMATRIX *);
    D3DXMATRIX     *(WINAPI *pfnMatrixMultiply)(D3DXMATRIX *, const D3DXMATRIX *, const D3DXMATRIX *);
    D3DXMATRIX     *(WINAPI *pfnMatrixMultiplyTranspose)(D3DXMATRIX *, const D3DXMATRIX *, const D3DXMATRIX *);
    D3DXVECTOR2    *(WINAPI *pfnVec2TransformNormal)(D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXMATRIX *);
    D3DXVECTOR3    *(WINAPI *pfnVec3TransformNormal)(D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXMATRIX *);
    D3DXVECTOR3    *(WINAPI *pfnVec3Normalize)(D3DXVECTOR3 *, const D3DXVECTOR3 *);
    D3DXVECTOR4    *(WINAPI *pfnVec4Normalize)(D3DXVECTOR4 *, const D3DXVECTOR4 *);
    D3DXVECTOR2    *(WINAPI *pfnVec2TransformCoord)(D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXMATRIX *);
    D3DXVECTOR3    *(WINAPI *pfnVec3TransformCoord)(D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXMATRIX *);
    FLOAT           (WINAPI *pfnMatrixfDeterminant)(const D3DXMATRIX *);
    D3DXPLANE      *(WINAPI *pfnPlaneFromPointNormal)(D3DXPLANE *, const D3DXVECTOR3 *, const D3DXVECTOR3 *);
    D3DXPLANE      *(WINAPI *pfnPlaneFromPoints)(D3DXPLANE *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *);
    D3DXVECTOR3    *(WINAPI *pfnVec3Project)(D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DVIEWPORT8 *, const D3DXMATRIX *, const D3DXMATRIX *, const D3DXMATRIX *);
    D3DXVECTOR3    *(WINAPI *pfnVec3Unproject)(D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DVIEWPORT8 *, const D3DXMATRIX *, const D3DXMATRIX *, const D3DXMATRIX *);
    D3DXVECTOR4    *(WINAPI *pfnVec4Cross)(D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *);
    D3DXVECTOR2    *(WINAPI *pfnVec2Hermite)(D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, FLOAT);
    D3DXMATRIX     *(WINAPI *pfnMatrixInverse)(D3DXMATRIX *, FLOAT *, const D3DXMATRIX *);
    D3DXQUATERNION *(WINAPI *pfnQuaternionMultiply)(D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *);
    D3DXQUATERNION *(WINAPI *pfnQuaternionNormalize)(D3DXQUATERNION *, const D3DXQUATERNION *);
    D3DXPLANE      *(WINAPI *pfnPlaneNormalize)(D3DXPLANE *, const D3DXPLANE *);
    D3DXVECTOR3    *(WINAPI *pfnPlaneIntersectLine)(D3DXVECTOR3 *, const D3DXPLANE *, const D3DXVECTOR3 *, const D3DXVECTOR3 *);
    void            (WINAPI *pfnQuaternionToAxisAngle)(const D3DXQUATERNION *, D3DXVECTOR3 *, FLOAT *);
    D3DXQUATERNION *(WINAPI *pfnQuaternionRotationMatrix)(D3DXQUATERNION *, const D3DXMATRIX *);
    D3DXQUATERNION *(WINAPI *pfnQuaternionRotationYawPitchRoll)(D3DXQUATERNION *, FLOAT, FLOAT, FLOAT);
    D3DXMATRIX     *(WINAPI *pfnMatrixTranslation)(D3DXMATRIX *, FLOAT, FLOAT, FLOAT);
    D3DXMATRIX     *(WINAPI *pfnMatrixShadow)(D3DXMATRIX *, const D3DXVECTOR4 *, const D3DXPLANE *);
    D3DXMATRIX     *(WINAPI *pfnMatrixReflect)(D3DXMATRIX *, const D3DXPLANE *);
    D3DXQUATERNION *(WINAPI *pfnQuaternionRotationAxis)(D3DXQUATERNION *, const D3DXVECTOR3 *, FLOAT);
    D3DXMATRIX     *(WINAPI *pfnMatrixRotationX)(D3DXMATRIX *, FLOAT);
    D3DXMATRIX     *(WINAPI *pfnMatrixRotationY)(D3DXMATRIX *, FLOAT);
    D3DXMATRIX     *(WINAPI *pfnMatrixRotationZ)(D3DXMATRIX *, FLOAT);
    D3DXMATRIX     *(WINAPI *pfnMatrixScaling)(D3DXMATRIX *, FLOAT, FLOAT, FLOAT);
    D3DXPLANE      *(WINAPI *pfnPlaneTransform)(D3DXPLANE *, const D3DXPLANE *, const D3DXMATRIX *);
    D3DXQUATERNION *(WINAPI *pfnQuaternionSlerp)(D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, FLOAT);
    D3DXQUATERNION *(WINAPI *pfnQuaternionBaryCentric)(D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, FLOAT, FLOAT);
    D3DXMATRIX     *(WINAPI *pfnMatrixTranspose)(D3DXMATRIX *, const D3DXMATRIX *);
    D3DXMATRIX     *(WINAPI *pfnMatrixRotationQuaternion)(D3DXMATRIX *, const D3DXQUATERNION *);
    D3DXMATRIX     *(WINAPI *pfnMatrixTransformation)(D3DXMATRIX *, const D3DXVECTOR3 *, const D3DXQUATERNION *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXQUATERNION *, const D3DXVECTOR3 *);
    D3DXMATRIX     *(WINAPI *pfnMatrixRotationYawPitchRoll)(D3DXMATRIX *, FLOAT, FLOAT, FLOAT);
    D3DXMATRIX     *(WINAPI *pfnMatrixAffineTransformation)(D3DXMATRIX *, FLOAT, const D3DXVECTOR3 *, const D3DXQUATERNION *, const D3DXVECTOR3 *);
    D3DXMATRIX     *(WINAPI *pfnMatrixRotationAxis)(D3DXMATRIX *, const D3DXVECTOR3 *, FLOAT);
    D3DXQUATERNION *(WINAPI *pfnQuaternionSquad)(D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, FLOAT);
    D3DXQUATERNION *(WINAPI *pfnQuaternionInverse)(D3DXQUATERNION *, const D3DXQUATERNION *);
    void            (WINAPI *pfnQuaternionSquadSetup)(D3DXQUATERNION *, D3DXQUATERNION *, D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *, const D3DXQUATERNION *);
    D3DXVECTOR2    *(WINAPI *pfnVec2Normalize)(D3DXVECTOR2 *, const D3DXVECTOR2 *);
    D3DXVECTOR2    *(WINAPI *pfnVec2CatmullRom)(D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, FLOAT);
    D3DXVECTOR2    *(WINAPI *pfnVec2BaryCentric)(D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, const D3DXVECTOR2 *, FLOAT, FLOAT);
    D3DXVECTOR3    *(WINAPI *pfnVec3Hermite)(D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, FLOAT);
    D3DXVECTOR3    *(WINAPI *pfnVec3CatmullRom)(D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, FLOAT);
    D3DXVECTOR3    *(WINAPI *pfnVec3BaryCentric)(D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, const D3DXVECTOR3 *, FLOAT, FLOAT);
    D3DXVECTOR4    *(WINAPI *pfnVec4Hermite)(D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, FLOAT);
    D3DXVECTOR4    *(WINAPI *pfnVec4CatmullRom)(D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, FLOAT);
    D3DXVECTOR4    *(WINAPI *pfnVec4BaryCentric)(D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, const D3DXVECTOR4 *, FLOAT, FLOAT);
    D3DXQUATERNION *(WINAPI *pfnQuaternionLn)(D3DXQUATERNION *, const D3DXQUATERNION *);
    D3DXQUATERNION *(WINAPI *pfnQuaternionExp)(D3DXQUATERNION *, const D3DXQUATERNION *);
};

extern D3DXFASTTABLE g_D3DXFastTable;               /* through this one all calls go */
extern D3DXFASTTABLE g_D3DXFastTableC;              /* the functions in C; it never changes */
extern D3DX_CPU_OPTIMIZATION g_CpuOptimization;     /* what the table was filled for */

extern "C" D3DX_CPU_OPTIMIZATION WINAPI D3DXCpuOptimizations(BOOL Enable);

/* Each writes its own functions over those that stand in the table */
void x86_D3DXInitFastTable(D3DXFASTTABLE *pTable);
void x3d_D3DXInitFastTable(D3DXFASTTABLE *pTable);
void sse_D3DXInitFastTable(D3DXFASTTABLE *pTable);
void sse2_D3DXInitFastTable(D3DXFASTTABLE *pTable);

#endif
