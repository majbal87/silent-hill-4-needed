/* dxtn.cpp: blocks of 4 x 4 points in the DXT formats, turned into colours of four floats and back. Microsoft's own part of D3DX; written anew from the library's code (the Xbox has another version, with
 * whole numbers). Begun: three functions of 23. */
#include <windows.h>
#include <d3dx8.h>

/* The first half of every DXT block: two colours, and two bits for each of the 16 points */
struct DXTBLOCK {
    WORD  wColor[2];
    DWORD dwBits;
};

static void Decode565(D3DXCOLOR *pColor, WORD w)
{
    pColor->r = (float) ((w >> 11) & 31) * (1.0f / 31.0f);
    pColor->g = (float) ((w >>  5) & 63) * (1.0f / 63.0f);
    pColor->b = (float) ((w >>  0) & 31) * (1.0f / 31.0f);
    pColor->a = 1.0f;
}

/* DXT1: the points take one of four colours: the two of the block and two between them; or, if the first is not the greater number, one between them and clear black */
HRESULT D3DXDecodeDXT1(D3DXCOLOR *pColor, const BYTE *pBlock)
{
    const DXTBLOCK *p = (const DXTBLOCK *) pBlock;
    D3DXCOLOR c[4];

    Decode565(&c[0], p->wColor[0]);
    Decode565(&c[1], p->wColor[1]);

    if (p->wColor[0] <= p->wColor[1]) {
        D3DXColorLerp(&c[2], &c[0], &c[1], 0.5f);
        c[3] = D3DXCOLOR(0.0f, 0.0f, 0.0f, 0.0f);
    } else {
        D3DXColorLerp(&c[2], &c[0], &c[1], 1.0f / 3.0f);
        D3DXColorLerp(&c[3], &c[0], &c[1], 2.0f / 3.0f);
    }

    DWORD dw = p->dwBits;

    for (int i = 0; i < 16; i++, dw >>= 2)
        pColor[i] = c[dw & 3];
    return S_OK;
}

/* DXT3: 16 times four bits of alpha, then a DXT1 block with the colours */
HRESULT D3DXDecodeDXT3(D3DXCOLOR *pColor, const BYTE *pBlock)
{
    const DWORD *pAlpha = (const DWORD *) pBlock;
    DWORD dw;
    HRESULT hr;
    int i;

    if (FAILED(hr = D3DXDecodeDXT1(pColor, pBlock + 8)))
        return hr;

    dw = pAlpha[0];
    for (i = 0; i < 8; i++, dw >>= 4)
        pColor[i].a = (float) (dw & 0xf) * (1.0f / 15.0f);

    dw = pAlpha[1];
    for (i = 8; i < 16; i++, dw >>= 4)
        pColor[i].a = (float) (dw & 0xf) * (1.0f / 15.0f);
    return S_OK;
}
