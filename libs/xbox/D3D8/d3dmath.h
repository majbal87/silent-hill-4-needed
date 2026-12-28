/* Vectors and matrices (math.cpp), and Exp and Log (convert.cpp). A vector is a row and stands left of the matrix, as in Direct3D. All names are ours but for
   D3DVECTOR. */
#ifndef D3D8_MATH_H
#define D3D8_MATH_H
#include "device.h"
#ifndef D3DVECTOR_DEFINED
struct D3DVECTOR { float x, y, z; };
#endif
namespace D3D {
float WINAPI Exp(float x);                  /* 0x1864d0: e to the power of x */
float WINAPI Log(float x);                  /* 0x186530: the natural logarithm */
void WINAPI TransformVector(D3DVECTOR *pOut, CONST D3DVECTOR *pIn, float w, CONST D3DMATRIX *pMatrix);
void WINAPI MatrixProduct4x4(D3DMATRIX *pOut, CONST D3DMATRIX *pLeft, CONST D3DMATRIX *pRight);
void WINAPI SpecularParameters(float Power, float *pBias, float *pSlope);
float WINAPI InverseSqrt(float x);          /* 1 / sqrt(x), roughly: see math.cpp */
void WINAPI Normalize(D3DVECTOR *pVector);
DWORD WINAPI InvertMatrix(D3DMATRIX *pOut, CONST D3DMATRIX *pIn, BOOL Scale);
}
#endif
