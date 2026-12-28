/* The two inverse transforms (inverse DCT) for half squares: from the numbers of a film back to differences of pixels, 8 wide and 4 high or 4 wide
   and 8 high. DecodeMovedSquare in blocks.c calls them, if the film has m_HasHalfTransforms. The names are ours.
   Plain C. The one for 8 lines or columns is the well-known fast way with whole numbers (after Wang, also in public MPEG-2 decoders): first all
   lines, then all columns. W1 to W7 are 2048 * sqrt(2) * cos(n * pi / 16). The full square of 8 by 8 is in transform_mmx.c. The two directions share
   their variables, so x0 to x8 mean something else in each of them. */
#include "decoder.h"

#define W1 2841
#define W2 2676
#define W3 2408
#define W5 1609
#define W6 1108
#define W7 565
#define SQRT_HALF 181       /* 256 * sqrt(0.5) */

#define C2 1892             /* the same for four: 2048 * cos(n * pi / 16) */
#define C4 1448
#define C6 784

/* pIn: 4 lines of 8 numbers. pOut: the square of 8 by 8 that both halves go into. Half: 0 the upper one, 1 the lower one. */
void __stdcall Transform8x4(short *pOut, short *pIn, DWORD Half)
{
    int Pitch = 8;
    short *pLine;
    short *p0, *p1, *p2, *p3;
    int x0, x1, x2, x3, x4, x5, x6, x7, x8;
    int i;

    pOut += Half * 32;

    /* the lines, 8 numbers each */
    pLine = pOut;
    for (i = 0; i < 4; i++) {
        x4 = pIn[1];
        x3 = pIn[2];
        x7 = pIn[3];
        x1 = pIn[4] << 11;
        x6 = pIn[5];
        x2 = pIn[6];
        x5 = pIn[7];
        x0 = (pIn[0] << 11) + 128;

        x8 = W7 * (x4 + x5);
        x4 = x8 + (W1 - W7) * x4;
        x5 = x8 - (W1 + W7) * x5;
        x8 = W3 * (x6 + x7);
        x6 = x8 - (W3 - W5) * x6;
        x7 = x8 - (W3 + W5) * x7;

        x8 = x0 + x1;
        x0 -= x1;
        x1 = W6 * (x3 + x2);
        x2 = x1 - (W2 + W6) * x2;
        x3 = x1 + (W2 - W6) * x3;
        x1 = x4 + x6;
        x4 -= x6;
        x6 = x5 + x7;
        x5 -= x7;

        x7 = x8 + x3;
        x8 -= x3;
        x3 = x0 + x2;
        x0 -= x2;
        x2 = (SQRT_HALF * (x4 + x5) + 128) >> 8;
        x4 = (SQRT_HALF * (x4 - x5) + 128) >> 8;

        pLine[0] = (x7 + x1) >> 8;
        pLine[1] = (x3 + x2) >> 8;
        pLine[2] = (x0 + x4) >> 8;
        pLine[3] = (x8 + x6) >> 8;
        pLine[4] = (x8 - x6) >> 8;
        pLine[5] = (x0 - x4) >> 8;
        pLine[6] = (x3 - x2) >> 8;
        pLine[7] = (x7 - x1) >> 8;

        pLine += 8;
        pIn += 8;
    }

    /* the columns, 4 numbers each */
    p0 = pOut;
    p1 = p0 + Pitch;
    p2 = p1 + Pitch;
    p3 = p2 + Pitch;
    for (i = 0; i < 8; i++) {
        x4 = p0[i];
        x6 = p1[i];
        x8 = p2[i];
        x7 = p3[i];
        x5 = C4 * (x4 + x8);
        x0 = C4 * (x4 - x8);
        x2 = C2 * x6 + C6 * x7;
        x3 = C6 * x6 - C2 * x7;
        p0[i] = (x5 + x2 + 32768) >> 16;
        p1[i] = (x0 + x3 + 32768) >> 16;
        p2[i] = (x0 - x3 + 32768) >> 16;
        p3[i] = (x5 - x2 + 32768) >> 16;
    }
}

/* pIn: 8 lines of 4 numbers. pOut: as above. Half: 0 the left one, 1 the right one. */
void __stdcall Transform4x8(short *pOut, short *pIn, DWORD Half)
{
    int Pitch = 8;
    short *pLine;
    short *p0, *p1, *p2, *p3, *p4, *p5, *p6, *p7;
    int x0, x1, x2, x3, x4, x5, x6, x7, x8;
    int i;

    pOut += Half * 4;

    /* the lines, 4 numbers each */
    pLine = pOut;
    for (i = 0; i < 8; i++) {
        x4 = pIn[0];
        x6 = pIn[1];
        x8 = pIn[2];
        x7 = pIn[3];
        x5 = C4 * (x4 + x8);
        x0 = C4 * (x4 - x8);
        x2 = C2 * x6 + C6 * x7;
        x3 = C6 * x6 - C2 * x7;
        pLine[0] = (x5 + x2 + 64) >> 7;
        pLine[1] = (x0 + x3 + 64) >> 7;
        pLine[2] = (x0 - x3 + 64) >> 7;
        pLine[3] = (x5 - x2 + 64) >> 7;

        pLine += 8;
        pIn += 4;
    }

    /* the columns, 8 numbers each */
    p0 = pOut;
    p1 = p0 + Pitch;
    p2 = p1 + Pitch;
    p3 = p2 + Pitch;
    p4 = p3 + Pitch;
    p5 = p4 + Pitch;
    p6 = p5 + Pitch;
    p7 = p6 + Pitch;
    for (i = 0; i < 4; i++) {
        x0 = (p0[i] << 8) + 8192;
        x1 = p4[i] << 8;
        x2 = p6[i];
        x3 = p2[i];
        x4 = p1[i];
        x5 = p7[i];
        x6 = p5[i];
        x7 = p3[i];

        x8 = W7 * (x4 + x5) + 4;
        x4 = (x8 + (W1 - W7) * x4) >> 3;
        x5 = (x8 - (W1 + W7) * x5) >> 3;
        x8 = W3 * (x6 + x7) + 4;
        x6 = (x8 - (W3 - W5) * x6) >> 3;
        x7 = (x8 - (W3 + W5) * x7) >> 3;

        x8 = x0 + x1;
        x0 -= x1;
        x1 = W6 * (x3 + x2) + 4;
        x2 = (x1 - (W2 + W6) * x2) >> 3;
        x3 = (x1 + (W2 - W6) * x3) >> 3;
        x1 = x4 + x6;
        x4 -= x6;
        x6 = x5 + x7;
        x5 -= x7;

        x7 = x8 + x3;
        x8 -= x3;
        x3 = x0 + x2;
        x0 -= x2;
        x2 = (SQRT_HALF * (x4 + x5) + 128) >> 8;
        x4 = (SQRT_HALF * (x4 - x5) + 128) >> 8;

        p0[i] = (x7 + x1) >> 14;
        p1[i] = (x3 + x2) >> 14;
        p2[i] = (x0 + x4) >> 14;
        p3[i] = (x8 + x6) >> 14;
        p4[i] = (x8 - x6) >> 14;
        p5[i] = (x0 - x4) >> 14;
        p6[i] = (x3 - x2) >> 14;
        p7[i] = (x7 - x1) >> 14;
    }
}
