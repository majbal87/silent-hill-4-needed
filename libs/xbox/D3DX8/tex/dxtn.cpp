/* dxtn.cpp: makes and reads the blocks of the compressed formats DXT3 and DXT5, and the part for the colours that DXT1 has too (dxt1.cpp). Written
 * from the program's bytes; what it is like, and whose the names are: dxtn.h.
 *
 * How a block of colours is made: the 16 colours are points in space. Their mean and the direction in which they spread most give a line; its two
 * ends, cut down to 5, 6 and 5 bits, go into the block, and each pixel gets one of the steps of the line: it is cut into as many equal parts as it
 * has steps, and the part counts on which the pixel falls. If the first end is the greater number, the line has four steps; if not, it has three, and
 * the fourth value means "clear". */
#include <math.h>
#include <string.h>
#include "cd3dximage.h"
#include "dxtn.h"

/* how much each part of a colour counts for the eye: blue, green, red. The colours are stretched by it before the line is looked for */
static float g_fWeight[3] = { 0.082f, 0.6094f, 0.3086f };

/* The two bits for a step on the line, from the first end to the second: with four steps, and with three. BLOCK_CLEAR: with three steps the fourth
   value */
#define BLOCK_CLEAR 3
static int g_iStep4[4] = { 0, 2, 3, 1 };
static int g_iStep3[4] = { 0, 2, 1, 3 };

/* to and from the space in which the line is looked for */
static void ColorToFloat(const BYTE *pb, float *pf)
{
    for (int i = 0; i < 3; i++)
        pf[i] = pb[i] * g_fWeight[i] * (1.0f / 255.0f);
}

static void FloatToColor(const float *pf, BYTE *pb)
{
    for (int i = 0; i < 3; i++)
        pb[i] = (BYTE) (pf[i] / g_fWeight[i] * 255.0f);
}

/* to and from the 16 bits of a block's end */
static void ColorTo565(const DXTCOLOR *pc, WORD *pw)
{
    *pw = (WORD) (((WORD) (pc->r >> 3) << 11) | ((WORD) (pc->g >> 2) << 5) | (WORD) (pc->b >> 3));
}

static void ColorFrom565(const WORD *pw, DXTCOLOR *pc)
{
    WORD w = *pw;
    DXTCOLOR c;

    c.b = (BYTE) w;
    w >>= 5;
    c.g = (BYTE) w;
    w >>= 6;
    c.r = (BYTE) w;

    /* the upper bits fill the lower ones too, so that the brightest becomes 255 */
    c.b <<= 3;
    c.g <<= 2;
    c.r <<= 3;
    c.b |= c.b >> 5;
    c.g |= c.g >> 6;
    c.r |= c.r >> 5;
    *pc = c;
}

/* the square of a matrix that is equal on both sides of the diagonal; only the upper half is read and written */
static void Square(const float m[3][3], float r[3][3])
{
    r[0][0] = m[0][0] * m[0][0] + m[0][1] * m[0][1] + m[0][2] * m[0][2];
    r[0][1] = m[0][0] * m[0][1] + m[0][1] * m[1][1] + m[0][2] * m[1][2];
    r[0][2] = m[0][0] * m[0][2] + m[0][1] * m[1][2] + m[0][2] * m[2][2];
    r[1][1] = m[0][1] * m[0][1] + m[1][1] * m[1][1] + m[1][2] * m[1][2];
    r[1][2] = m[0][1] * m[0][2] + m[1][1] * m[1][2] + m[1][2] * m[2][2];
    r[2][2] = m[0][2] * m[0][2] + m[1][2] * m[1][2] + m[2][2] * m[2][2];
}

/* Cuts the two ends down to what the block can hold, and writes them there in the order that says whether it has clear pixels. The ends come back as
   they are now */
static void RoundEnds(float *pfA, float *pfB, int nSolid, DXTBLOCK *pBlock)
{
    DXTCOLOR c;

    FloatToColor(pfA, &c.b);
    ColorTo565(&c, &pBlock->wColor[0]);
    FloatToColor(pfB, &c.b);
    ColorTo565(&c, &pBlock->wColor[1]);

    if ((pBlock->wColor[0] > pBlock->wColor[1]) ^ (nSolid == 16)) {
        WORD w = pBlock->wColor[0];
        pBlock->wColor[0] = pBlock->wColor[1];
        pBlock->wColor[1] = w;
    }

    ColorFrom565(&pBlock->wColor[0], &c);
    ColorToFloat(&c.b, pfA);
    ColorFrom565(&pBlock->wColor[1], &c);
    ColorToFloat(&c.b, pfB);
}

/* Cuts the line off where a colour would be below 0 or above the most there is */
static void ClipLine(float *pfA, float *pfB)
{
    for (int i = 0; i < 3; i++) {
        if ((pfA[i] < 0.0f) ^ (pfB[i] < 0.0f)) {
            float f = -(pfA[i] / (pfB[i] - pfA[i])), *pf;

            if (pfA[i] < 0.0f) {
                pf = pfA;
            } else {
                pf = pfB;
                f = f - 1.0f;
            }
            pf[2] += (pfB[2] - pfA[2]) * f;
            pf[1] += (pfB[1] - pfA[1]) * f;
            pf[0] += (pfB[0] - pfA[0]) * f;
        }
        if ((pfA[i] > g_fWeight[i]) ^ (pfB[i] > g_fWeight[i])) {
            float f = (g_fWeight[i] - pfA[i]) / (pfB[i] - pfA[i]), *pf;

            if (pfA[i] > g_fWeight[i]) {
                pf = pfA;
            } else {
                pf = pfB;
                f = f - 1.0f;
            }
            pf[2] += (pfB[2] - pfA[2]) * f;
            pf[1] += (pfB[1] - pfA[1]) * f;
            pf[0] += (pfB[0] - pfA[0]) * f;
        }
    }
}

/* All solid pixels get one colour. wSolid has a bit for each pixel that is not clear */
static void EncodeOneColor(const DXTCOLOR *pColor, DXTBLOCK *pBlock, WORD wSolid)
{
    DXTCOLOR c = pColor[0];

    ColorTo565(&pColor[0], &pBlock->wColor[0]);
    pBlock->wColor[1] = pBlock->wColor[0];
    pBlock->dwBits = 0;

    if (wSolid != 0xffff) {
        WORD wBit = 1;
        DWORD dwClear = BLOCK_CLEAR;

        for (int i = 0; i < 16; i++, wBit <<= 1, dwClear <<= 2) {
            if (!(wSolid & wBit))
                pBlock->dwBits |= dwClear;
            else
                c = pColor[i];
        }
        ColorTo565(&c, &pBlock->wColor[0]);
        pBlock->wColor[1] = pBlock->wColor[0];
    }
}

struct DXTRGB { BYTE b, g, r; };        /* a DXTCOLOR without its alpha */

/* pBlock may be NULL; then all is black and clear */
void DecodeColors(const DXTBLOCK *pBlock, DXTCOLOR *pColor)
{
    DXTCOLOR c[4];

    if (!pBlock) {
        memset(pColor, 0, 16 * sizeof(DXTCOLOR));
        return;
    }

    ColorFrom565(&pBlock->wColor[0], &c[0]);
    ColorFrom565(&pBlock->wColor[1], &c[1]);
    c[0].a = c[1].a = c[2].a = 0xff;

    if (pBlock->wColor[0] > pBlock->wColor[1]) {
        for (int i = 0; i < 3; i++) {
            WORD w0 = (&c[0].b)[i], w1 = (&c[1].b)[i];

            (&c[2].b)[i] = (BYTE) ((2 * w0 + w1 + 1) / 3);
            (&c[3].b)[i] = (BYTE) ((w0 + 2 * w1 + 1) / 3);
        }
        c[3].a = 0xff;
    } else {
        for (int i = 0; i < 3; i++) {
            (&c[2].b)[i] = (BYTE) (((&c[0].b)[i] + (&c[1].b)[i]) / 2);
            (&c[3].b)[i] = 0;
        }
        c[3].a = 0;
    }

    DWORD dwBits = pBlock->dwBits;

    for (int i = 0; i < 16; i++) {
        int n = dwBits & 3;
        DXTRGB *pRGB = (DXTRGB *) &pColor[i];

        *pRGB = *(const DXTRGB *) &c[n];
        pColor[i].a = c[n].a;
        dwBits >>= 2;
    }
}

/* the alpha: four bits for each pixel, copied into the lower four too */
void DecodeDXT3(const BYTE *pBlock, DXTCOLOR *pColor)
{
    DecodeColors((const DXTBLOCK *) (pBlock + 8), pColor);

    for (int i = 0; i < 4; i++) {
        WORD w = ((const WORD *) pBlock)[i];

        for (int j = 0; j < 4; j++) {
            pColor[4 * i + j].a = (BYTE) ((w & 0xf) | (w << 4));
            w >>= 4;
        }
    }
}

/* The alpha: two ends, then 16 times three bits that choose one of eight values. If the first end is the greater one, six values lie between the
   ends; if not, four, and the last two are 0 and 255 */
void DecodeDXT5(const BYTE *pBlock, DXTCOLOR *pColor)
{
    int a[8];
    DWORD dwBits = 0;

    DecodeColors((const DXTBLOCK *) (pBlock + 8), pColor);

    a[0] = pBlock[0];
    a[1] = pBlock[1];
    if (a[0] > a[1]) {
        a[2] = (6 * a[0] + 1 * a[1]) / 7;
        a[3] = (5 * a[0] + 2 * a[1]) / 7;
        a[4] = (4 * a[0] + 3 * a[1]) / 7;
        a[5] = (3 * a[0] + 4 * a[1]) / 7;
        a[6] = (2 * a[0] + 5 * a[1]) / 7;
        a[7] = (1 * a[0] + 6 * a[1]) / 7;
    } else {
        a[2] = (4 * a[0] + 1 * a[1]) / 5;
        a[3] = (3 * a[0] + 2 * a[1]) / 5;
        a[4] = (2 * a[0] + 3 * a[1]) / 5;
        a[5] = (1 * a[0] + 4 * a[1]) / 5;
        a[6] = 0;
        a[7] = 255;
    }

    /* eight pixels share three bytes */
    for (int i = 0; i < 16; i++) {
        if ((i & 7) == 0) {
            if (i == 0)
                dwBits = (((pBlock[4] << 8) | pBlock[3]) << 8) | pBlock[2];
            else
                dwBits = (((pBlock[7] << 8) | pBlock[6]) << 8) | pBlock[5];
        }
        pColor[i].a = (BYTE) a[dwBits & 7];
        dwBits >>= 3;
    }
}

/* Makes the 8 bytes of the colours. Pixels whose red, green and blue all lie between cKeyLow and cKeyHigh are clear, whatever their alpha. How the
   line is found stands at the head of the file */
void EncodeColors(const DXTCOLOR *pColor, DXTBLOCK *pBlock, DXTCOLOR cKeyLow, DXTCOLOR cKeyHigh)
{
    float fPoint[16][4], fMatrix2[3][3], fMean[4], fAxis[4], fB[4], fA[4], fMatrix[3][3];
    int i, j, k, iBest, nSolid;
    WORD wSolid = 0, wBit;                  /* wSolid: a bit for each pixel that is not clear, the first pixel lowest */
    float f, fBest, fLength, fMin, fMax;

    if (!pBlock)
        return;

    nSolid = 0;
    for (i = 15; i >= 0; i--) {
        wSolid <<= 1;
        if (cKeyLow.r <= pColor[i].r && pColor[i].r <= cKeyHigh.r &&
            cKeyLow.g <= pColor[i].g && pColor[i].g <= cKeyHigh.g &&
            cKeyLow.b <= pColor[i].b && pColor[i].b <= cKeyHigh.b) {
            wSolid &= ~1;
        } else {
            wSolid |= 1;
            nSolid++;
        }
    }

    /* all clear */
    if (!nSolid) {
        pBlock->wColor[0] = 0;
        pBlock->wColor[1] = 0xffff;
        pBlock->dwBits = 0xffffffff;
        return;
    }

    /* all the same: no line is needed */
    BOOL bSame = TRUE;

    for (i = 0; i < 16; i++)
        if (bSame && i > 0 && (pColor[i].r != pColor[i - 1].r || pColor[i].g != pColor[i - 1].g || pColor[i].b != pColor[i - 1].b))
            bSame = FALSE;
    if (bSame) {
        EncodeOneColor(pColor, pBlock, wSolid);
        return;
    }

    for (i = 0; i < 16; i++)
        ColorToFloat(&pColor[i].b, fPoint[i]);

    /* the mean, and each pixel as its distance from it */
    f = 1.0f / nSolid;
    for (j = 0; j < 3; j++) {
        float *pfMean = &fMean[j];

        *pfMean = 0.0f;
        wBit = 1;
        for (i = 0; i < 16; i++) {
            if (wSolid & wBit)
                *pfMean += fPoint[i][j];
            wBit <<= 1;
        }
        *pfMean *= f;
    }
    for (j = 0; j < 3; j++)
        for (i = 0; i < 16; i++)
            fPoint[i][j] -= fMean[j];

    /* how the parts of the colour change with each other */
    for (i = 0; i < 3; i++)
        for (j = i; j < 3; j++) {
            fMatrix[i][j] = 0.0f;
            wBit = 1;
            for (k = 0; k < 16; k++) {
                if (wSolid & wBit)
                    fMatrix[i][j] += fPoint[k][i] * fPoint[k][j];
                wBit <<= 1;
            }
        }

    /* Squared again and again, the matrix goes over into one that holds only the direction of the greatest spread, in each of its columns */
    for (k = 0; k < 9; k++) {
        Square(fMatrix, fMatrix2);
        Square(fMatrix2, fMatrix);
        f = fMatrix[0][0] + fMatrix[1][1] + fMatrix[2][2];
        if (f == 0.0f) {
            EncodeOneColor(pColor, pBlock, wSolid);
            return;
        }
        f = 3.0f / f;
        for (i = 0; i < 3; i++)
            for (j = i; j < 3; j++)
                fMatrix[i][j] *= f;
    }
    fMatrix[1][0] = fMatrix[0][1];
    fMatrix[2][0] = fMatrix[0][2];
    fMatrix[2][1] = fMatrix[1][2];

    /* the column with the greatest number on the diagonal is the most exact */
    fBest = 0.0f;
    for (i = 0; i < 3; i++)
        if (fMatrix[i][i] > fBest) {
            fBest = fMatrix[i][i];
            iBest = i;
        }
    f = 1.0f / (float) sqrt(fBest);
    for (i = 0; i < 3; i++)
        fAxis[i] = fMatrix[i][iBest] * f;

    fLength = 0.0f;
    for (i = 0; i < 3; i++)
        fLength += fAxis[i] * fAxis[i];
    if (fLength == 0.0f) {
        EncodeOneColor(pColor, pBlock, wSolid);
        return;
    }

    /* the first and the last pixel along that direction are the ends */
    wBit = 1;
    fMax = -99999.0f;
    fMin = 99999.0f;
    for (i = 0; i < 16; i++) {
        if (wSolid & wBit) {
            f = 0.0f;
            for (j = 0; j < 3; j++)
                f += fAxis[j] * fPoint[i][j];
            f /= fLength;
            if (f < fMin)
                fMin = f;
            if (f > fMax)
                fMax = f;
        }
        wBit <<= 1;
    }
    for (j = 0; j < 3; j++) {
        fA[j] = fMin * fAxis[j] + fMean[j];
        fB[j] = fMax * fAxis[j] + fMean[j];
    }
    ClipLine(fA, fB);
    RoundEnds(fA, fB, nSolid, pBlock);

    fLength = 0.0f;
    for (j = 0; j < 3; j++) {
        f = fB[j] - fA[j];
        fLength += f * f;
    }
    if (fLength == 0.0f && nSolid == 16) {
        EncodeOneColor(pColor, pBlock, wSolid);
        return;
    }

    /* which step each pixel gets, the last pixel first */
    for (i = 15, wBit = 0x8000; i >= 0; i--, wBit >>= 1) {
        if (wSolid & wBit) {
            f = 0.0f;
            for (j = 0; j < 3; j++) {
                fPoint[i][j] += fMean[j];
                f += (fPoint[i][j] - fA[j]) * (fB[j] - fA[j]);
            }
            f /= fLength;
            if (nSolid == 16) {
                f *= 4.0f;
                if (f < 0.0f)
                    f = 0.0f;
                else if (f >= 4.0f)
                    f = 3.0f;
                pBlock->dwBits <<= 2;
                pBlock->dwBits |= g_iStep4[(int) f];
            } else {
                f *= 3.0f;
                if (f < 0.0f)
                    f = 0.0f;
                else if (f >= 3.0f)
                    f = 2.0f;
                pBlock->dwBits <<= 2;
                pBlock->dwBits |= g_iStep3[(int) f];
            }
        } else {
            pBlock->dwBits <<= 2;
            pBlock->dwBits |= BLOCK_CLEAR;
        }
    }
}

/* No colour lies between 255 and 0, so no pixel is clear */
void EncodeOpaque(const DXTCOLOR *pColor, DXTBLOCK *pBlock)
{
    EncodeColors(pColor, pBlock, DXTCOLOR(255, 255, 255), DXTCOLOR(0, 0, 0));
}

/* the alpha is cut down to its upper four bits, without rounding */
void EncodeDXT3(const DXTCOLOR *pColor, BYTE *pBlock)
{
    WORD *pw = (WORD *) pBlock;

    for (int i = 0; i < 4; i++) {
        for (int j = 3; j >= 0; j--) {
            *pw <<= 4;
            *pw |= pColor[4 * i + j].a >> 4;
        }
        pw++;
    }
    EncodeOpaque(pColor, (DXTBLOCK *) (pBlock + 8));
}

/* The alpha: its greatest and smallest value become the ends, with six values between them. If 0 and 255 both occur beside at least two other values,
 * the ends are the smallest and the greatest of those, with four values between them, and 0 and 255 have values of their own (bSix) */
void EncodeDXT5(const DXTCOLOR *pColor, BYTE *pBlock)
{
    BYTE bMax, bMin;
    BOOL bSix;
    int i;
    DWORD dwBits = 0;

    bMax = bMin = pColor[0].a;
    for (i = 1; i < 16; i++) {
        if (pColor[i].a > bMax)
            bMax = pColor[i].a;
        if (pColor[i].a < bMin)
            bMin = pColor[i].a;
    }

    if (bMax == 255 && bMin == 0) {
        /* from here on bMax goes down to the smallest of the other values, and bMin up to the greatest */
        for (i = 0; i < 16; i++) {
            if (pColor[i].a < bMax && pColor[i].a != 0)
                bMax = pColor[i].a;
            if (pColor[i].a > bMin && pColor[i].a != 255)
                bMin = pColor[i].a;
        }
        if (bMax < bMin) {              /* the ends in this order tell the reader that 0 and 255 are among the eight values */
            bSix = TRUE;
        } else {
            bSix = FALSE;
            bMax = 255;
            bMin = 0;
        }
    } else {
        bSix = FALSE;
    }

    pBlock[0] = bMax;
    pBlock[1] = bMin;

    if (bMax != bMin) {
        int nMax = bMax;
        int nRange = nMax - bMin;
        int nHalf = nRange >> 1;
        int nSteps = bSix ? 5 : 7;

        for (i = 15; i >= 0; i--) {
            dwBits <<= 3;
            if (bSix && pColor[i].a == 0) {
                dwBits |= 6;
            } else if (bSix && pColor[i].a == 255) {
                dwBits |= 7;
            } else {
                int n = ((nMax - pColor[i].a) * nSteps + nHalf) / nRange;

                if (n >= nSteps)
                    dwBits |= 1;
                else if (n > 0)
                    dwBits |= n + 1;
            }
            if ((i & 7) == 0) {
                if (i == 8) {
                    pBlock[5] = (BYTE) dwBits;
                    dwBits >>= 8;
                    pBlock[6] = (BYTE) dwBits;
                    dwBits >>= 8;
                    pBlock[7] = (BYTE) dwBits;
                } else {
                    pBlock[2] = (BYTE) dwBits;
                    dwBits >>= 8;
                    pBlock[3] = (BYTE) dwBits;
                    dwBits >>= 8;
                    pBlock[4] = (BYTE) dwBits;
                }
            }
        }
    } else {
        pBlock[7] = 0;
        pBlock[6] = 0;
        pBlock[5] = 0;
        pBlock[4] = 0;
        pBlock[3] = 0;
        pBlock[2] = 0;
    }
    EncodeOpaque(pColor, (DXTBLOCK *) (pBlock + 8));
}
