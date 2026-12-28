/* dxtn.cpp: blocks of 4 x 4 pixels in the DXT formats, turned into colours of four floats and back. Microsoft's own part of D3DX; written after the library's code (the Xbox has another version, with
 * whole numbers).
 * Where the text comes from. The names of the functions, of the tables inside them and of g_Luminance and g_LuminanceInv stand in the member. All other names (structures, arguments, variables) stand nowhere in it.
 * They are ours; but the shape of this algorithm is known from a later public library of Microsoft's that has it too, and some of the names may come from there. That library was not at
 * hand and was not opened, so the two were not compared. */
#include <windows.h>
#include <float.h>
#include <d3dx8.h>
#include "f2i.h"

/* The colours of every DXT block (8 bytes; in DXT2 to DXT5 the second half): two colours of 5, 6 and 5 bits, and two bits for each of the 16 pixels, the first pixel lowest */
struct DXTBLOCK {
    WORD  wColor[2];
    DWORD dwBits;
};

/* The 8 bytes for the alpha in DXT4 and DXT5, in front of the colours: two values, and three bits for each pixel */
struct DXT5ALPHA {
    BYTE bAlpha[2];
    BYTE bBits[6];
};

/* How bright red, green and blue look to the eye, measured by green; and the way back. The colours are stretched by it before a line through them is looked for */
static D3DXCOLOR g_Luminance(0.2125f / 0.7154f, 1.0f, 0.0721f / 0.7154f, 1.0f);
static D3DXCOLOR g_LuminanceInv(0.7154f / 0.2125f, 1.0f, 0.7154f / 0.0721f, 1.0f);

/* ---- colours */

/* A colour of 5, 6 and 5 bits as floats, with alpha 1. The way back is Encode565, further down: it cuts to 0 .. 1 and rounds */
static void Decode565(D3DXCOLOR *pColor, WORD w)
{
    pColor->r = (float) ((w >> 11) & 31) * (1.0f / 31.0f);
    pColor->g = (float) ((w >>  5) & 63) * (1.0f / 63.0f);
    pColor->b = (float) ((w >>  0) & 31) * (1.0f / 31.0f);
    pColor->a = 1.0f;
}

/* In DXT2 and DXT4 the colours are multiplied by their alpha already. This takes it out again ...
 * (The constants stand on the left of the comparisons here and in the rest of the file. In this function and in D3DXEncodeDXT5 the bytes ask for it: turned round, the compiler loads the two numbers in the other
 * order. Our guess: the writer's habit) */
static HRESULT DecodePremult(D3DXCOLOR *pColor)
{
    for (int i = 0; i < 16; i++, pColor++) {
        if (0.0f == pColor->a) {
            pColor->r = 0.0f;
            pColor->g = 0.0f;
            pColor->b = 0.0f;
        } else if (1.0f > pColor->a) {
            float f = 1.0f / pColor->a;

            pColor->r = pColor->r < pColor->a ? pColor->r * f : 1.0f;
            pColor->g = pColor->g < pColor->a ? pColor->g * f : 1.0f;
            pColor->b = pColor->b < pColor->a ? pColor->b * f : 1.0f;
        }
    }
    return S_OK;
}

/* ... and this puts it in */
static HRESULT EncodePremult(D3DXCOLOR *pDst, const D3DXCOLOR *pSrc)
{
    for (int i = 0; i < 16; i++, pDst++, pSrc++) {
        pDst->r = pSrc->r * pSrc->a;
        pDst->g = pSrc->g * pSrc->a;
        pDst->b = pSrc->b * pSrc->a;
        pDst->a = pSrc->a;
    }
    return S_OK;
}

static WORD Encode565(const D3DXCOLOR *pColor)
{
    D3DXCOLOR Color;
    WORD w;

    Color.r = pColor->r < 0.0f ? 0.0f : pColor->r > 1.0f ? 1.0f : pColor->r;
    Color.g = pColor->g < 0.0f ? 0.0f : pColor->g > 1.0f ? 1.0f : pColor->g;
    Color.b = pColor->b < 0.0f ? 0.0f : pColor->b > 1.0f ? 1.0f : pColor->b;

    F2IBegin();
    w = (WORD) ((F2I(Color.r * 31.0f + 0.5f) << 11) | (F2I(Color.g * 63.0f + 0.5f) << 5) | (F2I(Color.b * 31.0f + 0.5f) << 0));
    F2IEnd();
    return w;
}

/* ---- The best two ends. Each pixel becomes one of uSteps values that lie evenly between two ends. Newton's method is to move the ends until the sum of the squares of the errors is as small as it gets; it stops after
 * 8 rounds at the latest. Both functions give the ends in *pX and *pY */

/* For alpha: pPoints are 16 numbers, uSteps is 6 or 8. Step i is pC[i] * X + pD[i] * Y */
static void OptimizeAlpha(float *pX, float *pY, const float *pPoints, UINT uSteps)
{
    static const float pC6[] = { 5.0f / 5.0f, 4.0f / 5.0f, 3.0f / 5.0f, 2.0f / 5.0f, 1.0f / 5.0f, 0.0f / 5.0f };
    static const float pD6[] = { 0.0f / 5.0f, 1.0f / 5.0f, 2.0f / 5.0f, 3.0f / 5.0f, 4.0f / 5.0f, 5.0f / 5.0f };
    static const float pC8[] = { 7.0f / 7.0f, 6.0f / 7.0f, 5.0f / 7.0f, 4.0f / 7.0f, 3.0f / 7.0f, 2.0f / 7.0f, 1.0f / 7.0f, 0.0f / 7.0f };
    static const float pD8[] = { 0.0f / 7.0f, 1.0f / 7.0f, 2.0f / 7.0f, 3.0f / 7.0f, 4.0f / 7.0f, 5.0f / 7.0f, 6.0f / 7.0f, 8.0f / 7.0f };        /* BUG (original): the last must be 7 / 7. The greatest step comes out too large */

    const float *pC = uSteps == 6 ? pC6 : pC8;
    const float *pD = uSteps == 6 ? pD6 : pD8;
    float fX = 1.0f, fY = 0.0f;
    UINT i, uIteration;

    /* begin with the smallest and the greatest. With six steps 0 and 1 have codes of their own and do not count */
    if (uSteps == 8) {
        for (i = 0; i < 16; i++) {
            if (pPoints[i] < fX)
                fX = pPoints[i];
            if (pPoints[i] > fY)
                fY = pPoints[i];
        }
    } else {
        for (i = 0; i < 16; i++) {
            if (pPoints[i] < fX && pPoints[i] > 0.0f)
                fX = pPoints[i];
            if (pPoints[i] > fY && pPoints[i] < 1.0f)
                fY = pPoints[i];
        }
    }

    float fSteps = (float) (uSteps - 1);

    F2IBegin();

    for (uIteration = 0; uIteration < 8; uIteration++) {
        float fScale, dX, dY, d2X, d2Y;
        float pSteps[8];

        if (fY - fX < 1.0f / 256.0f)
            break;
        fScale = fSteps / (fY - fX);

        for (i = 0; i < uSteps; i++)
            pSteps[i] = pC[i] * fX + pD[i] * fY;
        if (uSteps == 6) {
            pSteps[6] = 0.0f;
            pSteps[7] = 1.0f;
        }

        /* the first and second derivative of the error by each end */
        dX = 0.0f;
        dY = 0.0f;
        d2X = 0.0f;
        d2Y = 0.0f;

        for (i = 0; i < 16; i++) {
            float fDot = (pPoints[i] - fX) * fScale;
            UINT iStep;

            if (fDot <= 0.0f)
                iStep = uSteps == 6 && pPoints[i] <= fX * 0.5f ? 6 : 0;
            else if (fDot >= fSteps)
                iStep = uSteps == 6 && pPoints[i] >= (fY + 1.0f) * 0.5f ? 7 : uSteps - 1;
            else
                iStep = F2I(fDot + 0.5f);

            if (iStep < uSteps) {
                float fDiff = pPoints[i] - pSteps[iStep];      /* BUG (original): with this sign the steps below lead away from the best ends; it must be pSteps[iStep] - pPoints[i], as in OptimizeRGB */

                dX += pC[iStep] * fDiff;
                d2X += pC[iStep] * pC[iStep];
                dY += pD[iStep] * fDiff;
                d2Y += pD[iStep] * pD[iStep];
            }
        }

        if (d2X > 0.0f)
            fX -= dX / d2X;
        if (d2Y > 0.0f)
            fY -= dY / d2Y;

        if (fX > fY) {
            float f = fX;
            fX = fY;
            fY = f;
        }

        if (dX * dX < 1.0f / 64.0f && dY * dY < 1.0f / 64.0f)
            break;
    }

    F2IEnd();

    *pX = fX < 0.0f ? 0.0f : fX > 1.0f ? 1.0f : fX;
    *pY = fY < 0.0f ? 0.0f : fY > 1.0f ? 1.0f : fY;
}

/* The same for colours, which are points in space here: it looks for a line through 16 of them. They must be stretched by g_Luminance. uSteps is 3 or 4 */
static void OptimizeRGB(D3DXCOLOR *pX, D3DXCOLOR *pY, const D3DXCOLOR *pPoints, UINT uSteps)
{
    static const float fEpsilon = (0.25f / 64.0f) * (0.25f / 64.0f);
    static const float pC3[] = { 2.0f / 2.0f, 1.0f / 2.0f, 0.0f / 2.0f };
    static const float pD3[] = { 0.0f / 2.0f, 1.0f / 2.0f, 2.0f / 2.0f };
    static const float pC4[] = { 3.0f / 3.0f, 2.0f / 3.0f, 1.0f / 3.0f, 0.0f / 3.0f };
    static const float pD4[] = { 0.0f / 3.0f, 1.0f / 3.0f, 2.0f / 3.0f, 3.0f / 3.0f };

    const float *pC = uSteps == 3 ? pC3 : pC4;
    const float *pD = uSteps == 3 ? pD3 : pD4;
    UINT i, uIteration;

    /* begin with the corners of the box around the pixels */
    D3DXCOLOR X = g_Luminance;
    D3DXCOLOR Y(0.0f, 0.0f, 0.0f, 1.0f);

    for (i = 0; i < 16; i++) {
        if (pPoints[i].r < X.r)
            X.r = pPoints[i].r;
        if (pPoints[i].g < X.g)
            X.g = pPoints[i].g;
        if (pPoints[i].b < X.b)
            X.b = pPoints[i].b;

        if (pPoints[i].r > Y.r)
            Y.r = pPoints[i].r;
        if (pPoints[i].g > Y.g)
            Y.g = pPoints[i].g;
        if (pPoints[i].b > Y.b)
            Y.b = pPoints[i].b;
    }

    D3DXCOLOR AB;

    AB.r = Y.r - X.r;
    AB.g = Y.g - X.g;
    AB.b = Y.b - X.b;

    float fAB = AB.r * AB.r + AB.g * AB.g + AB.b * AB.b;

    /* one colour only */
    if (fAB < FLT_MIN) {
        pX->r = X.r;
        pX->g = X.g;
        pX->b = X.b;
        pY->r = Y.r;
        pY->g = Y.g;
        pY->b = Y.b;
        return;
    }

    /* the box has four diagonals: which of them do the pixels follow best? */
    float fABInv = 1.0f / fAB;
    D3DXCOLOR Dir;

    Dir.r = AB.r * fABInv;
    Dir.g = AB.g * fABInv;
    Dir.b = AB.b * fABInv;

    D3DXCOLOR Mid;

    Mid.r = (X.r + Y.r) * 0.5f;
    Mid.g = (X.g + Y.g) * 0.5f;
    Mid.b = (X.b + Y.b) * 0.5f;

    float fDir[4];

    fDir[0] = fDir[1] = fDir[2] = fDir[3] = 0.0f;

    for (i = 0; i < 16; i++) {
        D3DXCOLOR Pt;
        float f;

        Pt.r = (pPoints[i].r - Mid.r) * Dir.r;
        Pt.g = (pPoints[i].g - Mid.g) * Dir.g;
        Pt.b = (pPoints[i].b - Mid.b) * Dir.b;

        f = Pt.r + Pt.g + Pt.b;
        fDir[0] += f * f;
        f = Pt.r + Pt.g - Pt.b;
        fDir[1] += f * f;
        f = Pt.r - Pt.g + Pt.b;
        fDir[2] += f * f;
        f = Pt.r - Pt.g - Pt.b;
        fDir[3] += f * f;
    }

    float fDirMax = fDir[0];
    UINT iDirMax = 0;

    for (i = 1; i < 4; i++) {
        if (fDir[i] > fDirMax) {
            fDirMax = fDir[i];
            iDirMax = i;
        }
    }

    if (iDirMax & 2) {
        float f = X.g;
        X.g = Y.g;
        Y.g = f;
    }
    if (iDirMax & 1) {
        float f = X.b;
        X.b = Y.b;
        Y.b = f;
    }

    /* so close together that nothing can be gained */
    if (fAB < 1.0f / 4096.0f) {
        pX->r = X.r;
        pX->g = X.g;
        pX->b = X.b;
        pY->r = Y.r;
        pY->g = Y.g;
        pY->b = Y.b;
        return;
    }

    float fSteps = (float) (uSteps - 1);

    F2IBegin();

    for (uIteration = 0; uIteration < 8; uIteration++) {
        D3DXCOLOR pSteps[4];

        for (UINT iStep = 0; iStep < uSteps; iStep++) {
            pSteps[iStep].r = X.r * pC[iStep] + Y.r * pD[iStep];
            pSteps[iStep].g = X.g * pC[iStep] + Y.g * pD[iStep];
            pSteps[iStep].b = X.b * pC[iStep] + Y.b * pD[iStep];
        }

        /* the direction from X to Y, so long that a pixel's product with it is the number of its step */
        D3DXCOLOR Dir;

        Dir.r = Y.r - X.r;
        Dir.g = Y.g - X.g;
        Dir.b = Y.b - X.b;

        float fLen = Dir.r * Dir.r + Dir.g * Dir.g + Dir.b * Dir.b;

        if (fLen < 1.0f / 4096.0f)
            break;

        float fScale = fSteps / fLen;

        Dir.r *= fScale;
        Dir.g *= fScale;
        Dir.b *= fScale;

        /* the first and second derivative of the error by each end */
        float d2X, d2Y;
        D3DXCOLOR dX, dY;

        d2X = d2Y = dX.r = dX.g = dX.b = dY.r = dY.g = dY.b = 0.0f;

        for (i = 0; i < 16; i++) {
            float fDot = (pPoints[i].r - X.r) * Dir.r + (pPoints[i].g - X.g) * Dir.g + (pPoints[i].b - X.b) * Dir.b;
            UINT iStep;

            if (fDot >= fSteps)
                iStep = uSteps - 1;
            else
                iStep = F2I(fDot + 0.5f);

            D3DXCOLOR Diff;

            Diff.r = pSteps[iStep].r - pPoints[i].r;
            Diff.g = pSteps[iStep].g - pPoints[i].g;
            Diff.b = pSteps[iStep].b - pPoints[i].b;

            float fC = pC[iStep] * (1.0f / 8.0f);
            float fD = pD[iStep] * (1.0f / 8.0f);

            d2X  += fC * pC[iStep];
            dX.r += fC * Diff.r;
            dX.g += fC * Diff.g;
            dX.b += fC * Diff.b;

            d2Y  += fD * pD[iStep];
            dY.r += fD * Diff.r;
            dY.g += fD * Diff.g;
            dY.b += fD * Diff.b;
        }

        if (d2X > 0.0f) {
            float f = -1.0f / d2X;

            X.r += dX.r * f;
            X.g += dX.g * f;
            X.b += dX.b * f;
        }
        if (d2Y > 0.0f) {
            float f = -1.0f / d2Y;

            Y.r += dY.r * f;
            Y.g += dY.g * f;
            Y.b += dY.b * f;
        }

        if (dX.r * dX.r < fEpsilon && dX.g * dX.g < fEpsilon && dX.b * dX.b < fEpsilon &&
            dY.r * dY.r < fEpsilon && dY.g * dY.g < fEpsilon && dY.b * dY.b < fEpsilon)
            break;
    }

    F2IEnd();

    pX->r = X.r;
    pX->g = X.g;
    pX->b = X.b;
    pY->r = Y.r;
    pY->g = Y.g;
    pY->b = Y.b;
}

/* ---- Blocks. pBlock is where the block stands in the image, pColor its 16 pixels, row by row */

/* Makes the 8 bytes for the colours. With bColorKey pixels that are more than half clear become wholly clear, and then only three steps are left for the others.
 * What rounding takes from a pixel is handed on to its neighbours: 7/16 to the right, 3/16, 5/16 and 1/16 to the row below (the method of Floyd and Steinberg). */
static HRESULT EncodeDXT1(BYTE *pBlock, const D3DXCOLOR *pColor, BOOL bColorKey)
{
    DXTBLOCK *p = (DXTBLOCK *) pBlock;
    UINT uSteps, i;

    if (bColorKey) {
        UINT uColorKey = 0;

        for (i = 0; i < 16; i++) {
            if (pColor[i].a < 0.5f)
                uColorKey++;
        }

        /* all clear: with the first colour the smaller number, code 3 means clear */
        if (uColorKey == 16) {
            p->wColor[0] = 0x0000;
            p->wColor[1] = 0xffff;
            p->dwBits = 0xffffffff;
            return S_OK;
        }
        uSteps = uColorKey > 0 ? 3 : 4;
    } else {
        uSteps = 4;
    }

    /* first the pixels as they would come out of 5, 6 and 5 bits */
    D3DXCOLOR Color[16];
    D3DXCOLOR Error[16];

    memset(Error, 0, sizeof(Error));
    F2IBegin();

    for (i = 0; i < 16; i++) {
        D3DXCOLOR Clr;

        Clr.r = pColor[i].r + Error[i].r;
        Clr.g = pColor[i].g + Error[i].g;
        Clr.b = pColor[i].b + Error[i].b;

        Color[i].r = (float) F2I(Clr.r * 31.0f + 0.5f) * (1.0f / 31.0f);
        Color[i].g = (float) F2I(Clr.g * 63.0f + 0.5f) * (1.0f / 63.0f);
        Color[i].b = (float) F2I(Clr.b * 31.0f + 0.5f) * (1.0f / 31.0f);
        Color[i].a = 1.0f;

        D3DXCOLOR Diff;

        Diff.r = Clr.r - Color[i].r;
        Diff.g = Clr.g - Color[i].g;
        Diff.b = Clr.b - Color[i].b;

        if (3 != (i & 3)) {
            Error[i + 1].r += Diff.r * (7.0f / 16.0f);
            Error[i + 1].g += Diff.g * (7.0f / 16.0f);
            Error[i + 1].b += Diff.b * (7.0f / 16.0f);
        }
        if (i < 12) {
            if (i & 3) {
                Error[i + 3].r += Diff.r * (3.0f / 16.0f);
                Error[i + 3].g += Diff.g * (3.0f / 16.0f);
                Error[i + 3].b += Diff.b * (3.0f / 16.0f);
            }
            Error[i + 4].r += Diff.r * (5.0f / 16.0f);
            Error[i + 4].g += Diff.g * (5.0f / 16.0f);
            Error[i + 4].b += Diff.b * (5.0f / 16.0f);
            if (3 != (i & 3)) {
                Error[i + 5].r += Diff.r * (1.0f / 16.0f);
                Error[i + 5].g += Diff.g * (1.0f / 16.0f);
                Error[i + 5].b += Diff.b * (1.0f / 16.0f);
            }
        }

        Color[i].r *= g_Luminance.r;
        Color[i].g *= g_Luminance.g;
        Color[i].b *= g_Luminance.b;
    }

    F2IEnd();

    /* then the ends of the line, cut down to what the block can hold */
    D3DXCOLOR ColorA, ColorB, ColorC, ColorD;

    OptimizeRGB(&ColorA, &ColorB, Color, uSteps);

    ColorC.r = ColorA.r * g_LuminanceInv.r;
    ColorC.g = ColorA.g * g_LuminanceInv.g;
    ColorC.b = ColorA.b * g_LuminanceInv.b;
    ColorD.r = ColorB.r * g_LuminanceInv.r;
    ColorD.g = ColorB.g * g_LuminanceInv.g;
    ColorD.b = ColorB.b * g_LuminanceInv.b;

    WORD wColorA = Encode565(&ColorC);
    WORD wColorB = Encode565(&ColorD);

    if (uSteps == 4 && wColorA == wColorB) {
        p->wColor[0] = wColorA;
        p->wColor[1] = wColorB;
        p->dwBits = 0x00000000;
        return S_OK;
    }

    Decode565(&ColorC, wColorA);
    Decode565(&ColorD, wColorB);

    ColorA.r = ColorC.r * g_Luminance.r;
    ColorA.g = ColorC.g * g_Luminance.g;
    ColorA.b = ColorC.b * g_Luminance.b;
    ColorB.r = ColorD.r * g_Luminance.r;
    ColorB.g = ColorD.g * g_Luminance.g;
    ColorB.b = ColorD.b * g_Luminance.b;

    /* which of the two is the greater number says whether the block has three steps or four */
    D3DXCOLOR Step[4];

    if ((3 == uSteps) == (wColorA <= wColorB)) {
        p->wColor[0] = wColorA;
        p->wColor[1] = wColorB;
        Step[0] = ColorA;
        Step[1] = ColorB;
    } else {
        p->wColor[0] = wColorB;
        p->wColor[1] = wColorA;
        Step[0] = ColorB;
        Step[1] = ColorA;
    }

    /* the code of each step, counted along the line: the two ends have codes 0 and 1 */
    static const UINT pSteps3[] = { 0, 2, 1 };
    static const UINT pSteps4[] = { 0, 2, 3, 1 };
    const UINT *pSteps;

    if (3 == uSteps) {
        pSteps = pSteps3;
        D3DXColorLerp(&Step[2], &Step[0], &Step[1], 0.5f);
    } else {
        pSteps = pSteps4;
        D3DXColorLerp(&Step[2], &Step[0], &Step[1], 1.0f / 3.0f);
        D3DXColorLerp(&Step[3], &Step[0], &Step[1], 2.0f / 3.0f);
    }

    D3DXCOLOR Dir;

    Dir.r = Step[1].r - Step[0].r;
    Dir.g = Step[1].g - Step[0].g;
    Dir.b = Step[1].b - Step[0].b;

    float fSteps = (float) (uSteps - 1);
    float fScale = wColorA != wColorB ? fSteps / (Dir.r * Dir.r + Dir.g * Dir.g + Dir.b * Dir.b) : 0.0f;

    Dir.r *= fScale;
    Dir.g *= fScale;
    Dir.b *= fScale;

    /* last the step of each pixel */
    DWORD dw = 0;

    memset(Error, 0, sizeof(Error));
    F2IBegin();

    for (i = 0; i < 16; i++) {
        if (3 == uSteps && pColor[i].a < 0.5f) {
            dw = (3 << 30) | (dw >> 2);
        } else {
            D3DXCOLOR Clr;

            Clr.r = pColor[i].r * g_Luminance.r + Error[i].r;
            Clr.g = pColor[i].g * g_Luminance.g + Error[i].g;
            Clr.b = pColor[i].b * g_Luminance.b + Error[i].b;

            float fDot = (Clr.r - Step[0].r) * Dir.r + (Clr.g - Step[0].g) * Dir.g + (Clr.b - Step[0].b) * Dir.b;
            UINT iStep;

            if (fDot <= 0.0f)
                iStep = 0;
            else if (fDot >= fSteps)
                iStep = 1;
            else
                iStep = pSteps[F2I(fDot + 0.5f)];

            dw = (iStep << 30) | (dw >> 2);

            D3DXCOLOR Diff;

            Diff.r = (Clr.r - Step[iStep].r) * Color[i].a;
            Diff.g = (Clr.g - Step[iStep].g) * Color[i].a;
            Diff.b = (Clr.b - Step[iStep].b) * Color[i].a;

            if (3 != (i & 3)) {
                Error[i + 1].r += Diff.r * (7.0f / 16.0f);
                Error[i + 1].g += Diff.g * (7.0f / 16.0f);
                Error[i + 1].b += Diff.b * (7.0f / 16.0f);
            }
            if (i < 12) {
                if (i & 3) {
                    Error[i + 3].r += Diff.r * (3.0f / 16.0f);
                    Error[i + 3].g += Diff.g * (3.0f / 16.0f);
                    Error[i + 3].b += Diff.b * (3.0f / 16.0f);
                }
                Error[i + 4].r += Diff.r * (5.0f / 16.0f);
                Error[i + 4].g += Diff.g * (5.0f / 16.0f);
                Error[i + 4].b += Diff.b * (5.0f / 16.0f);
                if (3 != (i & 3)) {
                    Error[i + 5].r += Diff.r * (1.0f / 16.0f);
                    Error[i + 5].g += Diff.g * (1.0f / 16.0f);
                    Error[i + 5].b += Diff.b * (1.0f / 16.0f);
                }
            }
        }
    }

    F2IEnd();
    p->dwBits = dw;
    return S_OK;
}

/* DXT1: the pixels take one of four colours: the two of the block and two between them; or, if the first is not the greater number, one between them and clear black */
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

/* DXT5: the alpha of a pixel is one of eight values: the two of the block and six between them; or, if the first is not the greater number, four between them, 0 and 1 */
HRESULT D3DXDecodeDXT5(D3DXCOLOR *pColor, const BYTE *pBlock)
{
    const DXT5ALPHA *p = (const DXT5ALPHA *) pBlock;
    float fAlpha[8];
    DWORD dw;
    HRESULT hr;
    UINT i;

    if (FAILED(hr = D3DXDecodeDXT1(pColor, pBlock + 8)))
        return hr;

    fAlpha[0] = ((float) p->bAlpha[0]) * (1.0f / 255.0f);
    fAlpha[1] = ((float) p->bAlpha[1]) * (1.0f / 255.0f);

    if (p->bAlpha[0] > p->bAlpha[1]) {
        for (i = 1; i < 7; i++)
            fAlpha[i + 1] = (fAlpha[0] * (7 - i) + fAlpha[1] * i) * (1.0f / 7.0f);
    } else {
        for (i = 1; i < 5; i++)
            fAlpha[i + 1] = (fAlpha[0] * (5 - i) + fAlpha[1] * i) * (1.0f / 5.0f);
        fAlpha[6] = 0.0f;
        fAlpha[7] = 1.0f;
    }

    dw = p->bBits[0] | (p->bBits[1] << 8) | (p->bBits[2] << 16);
    for (i = 0; i < 8; i++, dw >>= 3)
        pColor[i].a = fAlpha[dw & 7];

    dw = p->bBits[3] | (p->bBits[4] << 8) | (p->bBits[5] << 16);
    for (i = 8; i < 16; i++, dw >>= 3)
        pColor[i].a = fAlpha[dw & 7];
    return S_OK;
}

/* DXT1 knows alpha only as clear or solid: a pixel with less than a half becomes clear */
HRESULT D3DXEncodeDXT1(BYTE *pBlock, const D3DXCOLOR *pColor)
{
    HRESULT hr;

    if (FAILED(hr = EncodeDXT1(pBlock, pColor, TRUE)))
        return hr;
    return S_OK;
}

/* The alpha is cut down to 4 bits, and what rounding takes goes on to the neighbours, as with the colours */
HRESULT D3DXEncodeDXT3(BYTE *pBlock, const D3DXCOLOR *pColor)
{
    DWORD *pAlpha = (DWORD *) pBlock;
    float fError[16];
    UINT i;

    pAlpha[0] = 0;
    pAlpha[1] = 0;
    memset(fError, 0, sizeof(fError));

    F2IBegin();
    for (i = 0; i < 16; i++) {
        float fAlpha = pColor[i].a + fError[i];
        DWORD dw = F2I(fAlpha * 15.0f + 0.5f);

        pAlpha[i >> 3] >>= 4;
        pAlpha[i >> 3] |= dw << 28;

        float fDiff = fAlpha - (float) dw * (1.0f / 15.0f);

        if (3 != (i & 3))
            fError[i + 1] += fDiff * (7.0f / 16.0f);
        if (i < 12) {
            if (i & 3)
                fError[i + 3] += fDiff * (3.0f / 16.0f);
            fError[i + 4] += fDiff * (5.0f / 16.0f);
            if (3 != (i & 3))
                fError[i + 5] += fDiff * (1.0f / 16.0f);
        }
    }
    F2IEnd();

    return EncodeDXT1(pBlock + 8, pColor, FALSE);
}

/* The colours as in DXT1, and in front of them the alpha: two ends and three bits for each pixel. What rounding takes from an alpha goes on to its neighbours, as with the colours, twice: once to 8 bits, to find
 * the range, and once to the steps between the two ends */
HRESULT D3DXEncodeDXT5(BYTE *pBlock, const D3DXCOLOR *pColor)
{
    DXT5ALPHA *p = (DXT5ALPHA *) pBlock;
    float fAlpha[16];
    float fError[16];
    float fMin, fMax;
    UINT i, uSteps;
    HRESULT hr;

    /* first the values as they would come out of 8 bits, and their range */
    fMin = pColor[0].a;
    fMax = pColor[0].a;
    memset(fError, 0, sizeof(fError));

    F2IBegin();
    for (i = 0; i < 16; i++) {
        float f = pColor[i].a + fError[i];

        fAlpha[i] = (float) F2I(f * 255.0f + 0.5f) * (1.0f / 255.0f);

        if (fAlpha[i] < fMin)
            fMin = fAlpha[i];
        else if (fAlpha[i] > fMax)
            fMax = fAlpha[i];

        float fDiff = f - fAlpha[i];

        if (3 != (i & 3))
            fError[i + 1] += fDiff * (7.0f / 16.0f);
        if (i < 12) {
            if (i & 3)
                fError[i + 3] += fDiff * (3.0f / 16.0f);
            fError[i + 4] += fDiff * (5.0f / 16.0f);
            if (3 != (i & 3))
                fError[i + 5] += fDiff * (1.0f / 16.0f);
        }
    }
    F2IEnd();

    if (FAILED(hr = EncodeDXT1(pBlock + 8, pColor, FALSE)))
        return hr;

    /* every pixel is wholly solid: both ends are 1, and each pixel has the first */
    if (1.0f == fMin) {
        p->bAlpha[0] = 0xff;
        p->bAlpha[1] = 0xff;
        memset(p->bBits, 0, sizeof(p->bBits));
        return S_OK;
    }

    /* six steps if a pixel is wholly clear or wholly solid: that way of writing the block has codes for both */
    uSteps = 0.0f == fMin || 1.0f == fMax ? 6 : 8;

    float fAlphaA, fAlphaB;
    OptimizeAlpha(&fAlphaA, &fAlphaB, fAlpha, uSteps);

    F2IBegin();
    BYTE bAlphaA = (BYTE) F2I(fAlphaA * 255.0f + 0.5f);
    BYTE bAlphaB = (BYTE) F2I(fAlphaB * 255.0f + 0.5f);
    F2IEnd();

    fAlphaA = (float) bAlphaA * (1.0f / 255.0f);
    fAlphaB = (float) bAlphaB * (1.0f / 255.0f);

    if (uSteps == 8 && bAlphaA == bAlphaB) {
        p->bAlpha[0] = bAlphaA;
        p->bAlpha[1] = bAlphaB;
        memset(p->bBits, 0, sizeof(p->bBits));
        return S_OK;
    }

    /* the code of each step, as in EncodeDXT1. With 8 steps the greater alpha must come first, with 6 the smaller: so a reader of the block knows which it is */
    static const UINT pSteps6[] = { 0, 2, 3, 4, 5, 1 };
    static const UINT pSteps8[] = { 0, 2, 3, 4, 5, 6, 7, 1 };
    const UINT *pSteps;
    float fStep[8];

    if (uSteps == 6) {
        p->bAlpha[0] = bAlphaA;
        p->bAlpha[1] = bAlphaB;
        fStep[0] = fAlphaA;
        fStep[1] = fAlphaB;
        for (i = 1; i < 5; i++)
            fStep[i + 1] = (fStep[0] * (5 - i) + fStep[1] * i) * (1.0f / 5.0f);
        fStep[6] = 0.0f;
        fStep[7] = 1.0f;
        pSteps = pSteps6;
    } else {
        p->bAlpha[0] = bAlphaB;
        p->bAlpha[1] = bAlphaA;
        fStep[0] = fAlphaB;
        fStep[1] = fAlphaA;
        for (i = 1; i < 7; i++)
            fStep[i + 1] = (fStep[0] * (7 - i) + fStep[1] * i) * (1.0f / 7.0f);
        pSteps = pSteps8;
    }

    /* last the step of each pixel, eight of them in three bytes */
    float fSteps = (float) (uSteps - 1);
    float fScale = fStep[0] != fStep[1] ? fSteps / (fStep[1] - fStep[0]) : 0.0f;

    memset(fError, 0, sizeof(fError));

    F2IBegin();
    for (UINT iSet = 0; iSet < 2; iSet++) {
        DWORD dw = 0;
        UINT iMin = iSet * 8;
        UINT iLim = iMin + 8;

        for (i = iMin; i < iLim; i++) {
            float f = pColor[i].a + fError[i];
            float fDot = (f - fStep[0]) * fScale;
            UINT iStep;

            if (fDot <= 0.0f)
                iStep = uSteps == 6 && f <= fStep[0] * 0.5f ? 6 : 0;
            else if (fDot >= fSteps)
                iStep = uSteps == 6 && f >= (fStep[1] + 1.0f) * 0.5f ? 7 : 1;
            else
                iStep = pSteps[F2I(fDot + 0.5f)];

            dw = (iStep << 21) | (dw >> 3);

            float fDiff = f - fStep[iStep];

            if (3 != (i & 3))
                fError[i + 1] += fDiff * (7.0f / 16.0f);
            if (i < 12) {
                if (i & 3)
                    fError[i + 3] += fDiff * (3.0f / 16.0f);
                fError[i + 4] += fDiff * (5.0f / 16.0f);
                if (3 != (i & 3))
                    fError[i + 5] += fDiff * (1.0f / 16.0f);
            }
        }

        p->bBits[0 + iSet * 3] = ((BYTE *) &dw)[0];
        p->bBits[1 + iSet * 3] = ((BYTE *) &dw)[1];
        p->bBits[2 + iSet * 3] = ((BYTE *) &dw)[2];
    }
    F2IEnd();
    return S_OK;
}

/* DXT2 and DXT4: DXT3 and DXT5 with colours that are multiplied by their alpha */
HRESULT D3DXDecodeDXT2(D3DXCOLOR *pColor, const BYTE *pBlock)
{
    HRESULT hr;

    if (FAILED(hr = D3DXDecodeDXT3(pColor, pBlock)))
        return hr;
    if (FAILED(hr = DecodePremult(pColor)))
        return hr;
    return S_OK;
}

HRESULT D3DXDecodeDXT4(D3DXCOLOR *pColor, const BYTE *pBlock)
{
    HRESULT hr;

    if (FAILED(hr = D3DXDecodeDXT5(pColor, pBlock)))
        return hr;
    if (FAILED(hr = DecodePremult(pColor)))
        return hr;
    return S_OK;
}

HRESULT D3DXEncodeDXT2(BYTE *pBlock, const D3DXCOLOR *pColor)
{
    D3DXCOLOR Color[16];
    HRESULT hr;

    if (FAILED(hr = EncodePremult(Color, pColor)))
        return hr;
    if (FAILED(hr = D3DXEncodeDXT3(pBlock, Color)))
        return hr;
    return S_OK;
}

HRESULT D3DXEncodeDXT4(BYTE *pBlock, const D3DXCOLOR *pColor)
{
    D3DXCOLOR Color[16];
    HRESULT hr;

    if (FAILED(hr = EncodePremult(Color, pColor)))
        return hr;
    if (FAILED(hr = D3DXEncodeDXT5(pBlock, Color)))
        return hr;
    return S_OK;
}
