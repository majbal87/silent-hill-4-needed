/* prototypes.inl: the functions of the six SSE and SSE2 files with mathematics in them. Whoever includes it defines SSE(name) and SSE2(name), which make the names; the test program does so twice, for Microsoft's and for
 * ours. "Own" are those of which the program has only the SSE version: on a processor with SSE2 the table takes that too. */

/* ---------------------------------------------------------------- d3dxmathsse.cpp, own */
D3DXVECTOR4 *WINAPI SSE(D3DXVec2Transform)(D3DXVECTOR4 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM);
D3DXVECTOR2 *WINAPI SSE(D3DXVec2TransformCoord)(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM);
D3DXVECTOR2 *WINAPI SSE(D3DXVec2TransformNormal)(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM);
D3DXVECTOR4 *WINAPI SSE(D3DXVec4Normalize)(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV);
D3DXVECTOR2 *WINAPI SSE(D3DXVec2CatmullRom)(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, const D3DXVECTOR2 *pV4, FLOAT s);
D3DXVECTOR3 *WINAPI SSE(D3DXVec3CatmullRom)(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, const D3DXVECTOR3 *pV4, FLOAT s);
D3DXVECTOR4 *WINAPI SSE(D3DXVec4CatmullRom)(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, const D3DXVECTOR4 *pV4, FLOAT s);
D3DXVECTOR2 *WINAPI SSE(D3DXVec2Hermite)(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pT1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pT2, FLOAT s);
D3DXVECTOR3 *WINAPI SSE(D3DXVec3Hermite)(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pT1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pT2, FLOAT s);
D3DXVECTOR4 *WINAPI SSE(D3DXVec4Hermite)(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pT1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pT2, FLOAT s);
D3DXVECTOR2 *WINAPI SSE(D3DXVec2BaryCentric)(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT f, FLOAT g);
D3DXVECTOR3 *WINAPI SSE(D3DXVec3BaryCentric)(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT f, FLOAT g);
D3DXVECTOR4 *WINAPI SSE(D3DXVec4BaryCentric)(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT f, FLOAT g);
D3DXVECTOR3 *WINAPI SSE(D3DXPlaneIntersectLine)(D3DXVECTOR3 *pOut, const D3DXPLANE *pP, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2);

/* ---------------------------------------------------------------- d3dxmathsse.cpp and d3dxmathsse2.cpp */
#define BOTH(returns, name, arguments) returns WINAPI SSE(name) arguments; returns WINAPI SSE2(name) arguments;
BOTH(D3DXVECTOR3 *, D3DXVec3TransformNormal, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM))
BOTH(D3DXVECTOR4 *, D3DXVec3Transform, (D3DXVECTOR4 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM))
BOTH(D3DXVECTOR3 *, D3DXVec3TransformCoord, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM))
BOTH(D3DXVECTOR4 *, D3DXVec4Transform, (D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV, const D3DXMATRIX *pM))
BOTH(D3DXMATRIX *, D3DXMatrixMultiply, (D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2))
BOTH(D3DXVECTOR3 *, D3DXVec3Normalize, (D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV))
BOTH(D3DXPLANE *, D3DXPlaneNormalize, (D3DXPLANE *pOut, const D3DXPLANE *pP))
BOTH(D3DXMATRIX *, D3DXMatrixInverse, (D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM))
BOTH(D3DXMATRIX *, D3DXMatrixMultiplyTranspose, (D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2))
BOTH(D3DXVECTOR4 *, D3DXVec4Cross, (D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3))
BOTH(FLOAT, D3DXMatrixDeterminant, (const D3DXMATRIX *pM))
BOTH(D3DXPLANE *, D3DXPlaneFromPoints, (D3DXPLANE *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3))
BOTH(D3DMATRIX *, D3DXMatrixShadow, (D3DMATRIX *pOut, const D3DXVECTOR4 *pLight, const D3DXPLANE *pPlane))
BOTH(D3DXMATRIX *, D3DXMatrixReflect, (D3DXMATRIX *pOut, const D3DXPLANE *pPlane))

/* ---------------------------------------------------------------- d3dxmathsse2.cpp alone */
D3DXMATRIX *WINAPI SSE2(D3DXMatrixRotationX)(D3DXMATRIX *pOut, FLOAT Angle);
D3DXMATRIX *WINAPI SSE2(D3DXMatrixRotationY)(D3DXMATRIX *pOut, FLOAT Angle);

/* ---------------------------------------------------------------- d3dxquatsse.cpp and d3dxquatsse2.cpp; the first three stand in the first alone */
D3DXQUATERNION *WINAPI SSE(D3DXQuaternionMultiply)(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2);
D3DXQUATERNION *WINAPI SSE(D3DXQuaternionNormalize)(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ);
D3DXQUATERNION *WINAPI SSE(D3DXQuaternionInverse)(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ);
BOTH(D3DXQUATERNION *, D3DXQuaternionRotationMatrix, (D3DXQUATERNION *pOut, const D3DXMATRIX *pM))
BOTH(D3DXQUATERNION *, D3DXQuaternionRotationYawPitchRoll, (D3DXQUATERNION *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll))
#undef BOTH

/* ---------------------------------------------------------------- d3dxtrigsse.cpp, d3dxtrigsse2.cpp. (sse2_sincos takes and returns a register, and Intel's compiler writes its name in another way than ours: see ../tools/cases.h) */
void SSE(SinCos4)(const float fAngles[4], float fSin[4], float fCos[4]);
void SSE2(SinCos4)(const float fAngles[4], float fSin[4], float fCos[4]);
