// D3DX, mathematics: two functions so far. The declarations follow d3dx8math.h of the PC's DirectX 8.1.
struct D3DXMATRIX { float m[4][4]; };

struct D3DXCOLOR {
    float r, g, b, a;
    int operator == (const D3DXCOLOR &c) const;
};

#define SWAP(i, j) t = pM->m[i][j]; pOut->m[i][j] = pM->m[j][i]; pOut->m[j][i] = t;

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

int D3DXCOLOR::operator == (const D3DXCOLOR &c) const
{
    return r == c.r && g == c.g && b == c.b && a == c.a;
}
