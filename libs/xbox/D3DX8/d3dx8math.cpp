// D3DX, mathematics: the only function of this part that the program has. The game turns its matrices with it before it gives them to the vertex
// shaders. The declarations follow d3dx8math.h of the PC's DirectX 8.1.
#include "segments.h"

struct D3DXMATRIX { float m[4][4]; };

#define SWAP(i, j) t = pM->m[i][j]; pOut->m[i][j] = pM->m[j][i]; pOut->m[j][i] = t;

// Swaps rows and columns. pOut and pM may be the same matrix (each pair is swapped through t). Returns pOut.
extern "C" D3DXMATRIX *__stdcall D3DXMatrixTranspose(D3DXMATRIX *pOut, const D3DXMATRIX *pM)
{
    float t;

    SWAP(0, 1)
    SWAP(0, 2)
    SWAP(0, 3)
    SWAP(1, 2)
    SWAP(1, 3)
    SWAP(2, 3)
    if (pOut != pM) {
        pOut->m[0][0] = pM->m[0][0];
        pOut->m[1][1] = pM->m[1][1];
        pOut->m[2][2] = pM->m[2][2];
        pOut->m[3][3] = pM->m[3][3];
    }
    return pOut;
}
