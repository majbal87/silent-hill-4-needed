/* The second way to write a frame that stands for itself: each square of 8 by 8 pixels is predicted from the pixels around it, in one of twelve ways
   (WAY_), and the film gives the difference. The films of the game do not use it (decoder.h); without a film to try it on, nobody has seen this code
   at work here. The names are ours.
   DecodeOtherKeyPicture at the end is the entrance, called by DecodePicture in blocks.c. It goes over the squares and calls DecodeOtherSquare for
   each: that one copies the pixels around the square, chooses the way, reads the numbers, and calls MakeSquare or MakeSquareAdd. Behind each square
   its upper and its left edge are smoothed at once, if the film wants smoothing. The way the pixels around a square are laid out: pAbove: 16 of the
   line above it, then 16 of the line above that; pLeft: the pixel at the corner; before it, backwards, the 8 of the column on the left and then 8 of
   the one further left. pAbove begins directly behind the corner. */
#include "xmv_mmx.h"
#include "tables.h"

/* The ways to predict a square. `Two to the right` says where a pixel comes from: for each line further down, two pixels further to the right in the
   line above the square. */
#define WAY_MIX 0                       /* a mixture of both edges, the nearer one counts more (g_Weights) */
#define WAY_TWO_TO_RIGHT 1
#define WAY_ONE_TO_RIGHT 2
#define WAY_HALF_TO_RIGHT 3
#define WAY_DOWN 4                      /* straight down: the mean of the two lines above */
#define WAY_HALF_TO_LEFT 5              /* from here to 7 also the column on the left is used, where the line above ends */
#define WAY_ONE_TO_LEFT 6
#define WAY_TWO_TO_LEFT 7
#define WAY_ACROSS 8                    /* straight across: the mean of the two columns on the left */
#define WAY_FROM_BELOW 9                /* from the column on the left, further down */
#define WAY_LEFT_TO_ABOVE 10            /* on the left as the column on the left, changing evenly to the line above on the right */
#define WAY_ABOVE_TO_LEFT 11            /* at the top as the line above, changing evenly to the column on the left at the bottom */

/* What the neighbours of a square let expect of it; kept in m_pKinds with the count of the numbers. Shifted by 2 it is a way: WAY_MIX, WAY_DOWN or
   WAY_ACROSS. */
#define HINT_NONE 0
#define HINT_ABOVE 1
#define HINT_LEFT 2
#define HINT_MASK 3
#define HINT_BITS 2

/* The kinds of numbers that a square is written with. Each has its own decode tables. */
#define KIND_RARE_WAY 0                 /* all numbers but the first of a luma square, if the code of its way is not one of the first five */
#define KIND_CHROMA 1                   /* all numbers but the first of a chroma square */
#define KIND_EXPECTED 2                 /* the numbers of a luma square, as long as there are fewer than its neighbours let expect */
#define KIND_LATE 3                     /* the numbers behind them */
#define KIND_WAY 4                      /* the way */
#define KIND_FIRST 5                    /* the first number of a luma square; 6 if numbers are expected behind it */
#define KIND_FIRST_CHROMA 7
#define KINDS 9                         /* 8 has tables too, but no function of this program reads it */
#define FINE_QUANT 13                   /* below this quantiser the second half of g_OtherCodes is used */

/* The codes for the first number: 0 to 16, and the same again (17 to 33) if no other number follows. */
#define FIRST_LAST 17
#define FIRST_WITH_BITS 5               /* from here on g_FirstLevels says the smallest value, and plain bits how much more it is. (The codes from 1 on
                                           have a plain bit for the sign.) */

/* The codes for run and level (DecodeOtherSquare takes them apart) */
#define CODE_SHORT_LAST 23              /* 0 to 22: no plain bits; 23 to 45: the same, and it is the last number */
#define CODE_LONGER 46                  /* 46 to 58: with plain bits */
#define CODE_LONGER_LAST 59             /* 59 to 72: the same for the last number */
#define CODE_FORMS 73                   /* 73, and 74 for the last number: two of the bits choose one of four forms */
#define CODE_PLAIN 75                   /* 75 with 11 bits and 76 with 14: run, level and `last` as plain bits */

#define HALF 32768                      /* one half, before 16 bits are cut off */

/* For each code: how many plain bits follow it (run and level, first number, way). */
const BYTE g_ExtraBitsLevels[80] = {
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, 0, 0, 0, 3, 3, 2, 3, 5, 4, 2, 2, 2, 3, 3, 2, 3, 2,
    2, 2, 2, 4, 4, 2, 3, 4, 2, 3, 4, 2, 3, 5, 5, 11, 14, 0, 0, 0,
};
const BYTE g_ExtraBitsFirst[36] = {
    0, 1, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 0, 1, 1,
    1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 0, 0,
};
const BYTE g_ExtraBitsWay[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };

/* Which way (WAY_) a code means: without a hint, with HINT_LEFT, with HINT_ABOVE. In most of the decode tables the first five codes are the short
   ones. */
const int g_WaysEven[12] = { 0, 8, 4, 10, 11, 2, 6, 9, 1, 3, 5, 7 };
const int g_WaysLeft[12] = { 8, 0, 4, 10, 11, 1, 7, 2, 6, 9, 3, 5 };
const int g_WaysAbove[12] = { 4, 0, 8, 11, 10, 3, 5, 2, 6, 9, 1, 7 };

/* From where the plain bits are counted. */
const BYTE g_FirstLevels[12] = { 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193 };
const BYTE g_Longer[13] = { 16, 24, 4, 8, 32, 16, 4, 8, 12, 16, 24, 3, 7 };             /* codes CODE_LONGER to 58: the smallest run or level */
const BYTE g_LongerLast[14] = { 16, 20, 24, 28, 32, 48, 4, 8, 16, 4, 8, 16, 3, 7 };     /* codes CODE_LONGER_LAST to 72 */

/* The numbers of a square are made larger, the further back they stand (in 256ths), if the frame says so; in a luma square only if the code of its way
   is 3 or more. */
const WORD g_PlaceWeights[64] = {
    256, 256, 256, 256, 256, 256, 259, 262, 265, 269, 272, 275, 278, 282, 285, 288,
    292, 295, 299, 303, 306, 310, 314, 317, 321, 325, 329, 333, 337, 341, 345, 349,
    353, 358, 362, 366, 371, 375, 379, 384, 389, 393, 398, 403, 408, 413, 417, 422,
    428, 433, 438, 443, 448, 454, 459, 465, 470, 476, 482, 488, 493, 499, 505, 511,
};

/* In which direction the difference rises, away from the edges that the way predicts from: SLOPE_ (DecodeOtherSquare uses it). The first one is for a
   way of -1, which does not occur. */
#define SLOPE_NONE (-1)
#define SLOPE_BOTH 0
#define SLOPE_DOWN 1                    /* from the upper edge downwards */
#define SLOPE_ACROSS 2                  /* from the left edge to the right */
const signed char g_SlopeOfWay[13] = { -1, 0, -1, -1, 1, 1, 0, 0, 0, 2, 2, 2, 1 };

/* WAY_TWO_TO_RIGHT and WAY_FROM_BELOW: which pixel is taken, for eight pixels in a row. A line further down begins two places (or one place) later. */
const signed char g_AboveSteep[24] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 15, 15, 15, 15, 15, 15, 15, 15 };
const signed char g_LeftSteep[16] = { -2, -3, -4, -5, -6, -7, -8, -8, -8, -8, -8, -8, -8, -8, -8, -8 };

/* A list of decode tables, and how many bits of the film choose one of them: nine kinds of numbers (KIND_), for a coarse and then for a fine
   quantiser. */
typedef struct { WORD Bits; const WORD *const *ppCodes; } CODECHOICE;

CODECHOICE g_OtherCodes[18] = {
    { 3, g_ListCoarse0 }, { 3, g_ListCoarse1 }, { 3, g_ListCoarse2 },
    { 3, g_ListCoarse3 }, { 1, g_ListCoarse4 }, { 3, g_ListCoarse5 },
    { 3, g_ListCoarse6 }, { 3, g_ListCoarse7 }, { 3, g_ListCoarse8 },
    /* below FINE_QUANT */
    { 3, g_ListFine0 }, { 3, g_ListFine1 }, { 3, g_ListFine2 },
    { 3, g_ListFine3 }, { 2, g_ListFine4 }, { 3, g_ListFine5 },
    { 3, g_ListFine6 }, { 3, g_ListFine7 }, { 3, g_ListFine8 },
};

const BYTE *g_ExtraBits[9] = {
    g_ExtraBitsLevels, g_ExtraBitsLevels, g_ExtraBitsLevels, g_ExtraBitsLevels, g_ExtraBitsWay, g_ExtraBitsFirst, g_ExtraBitsFirst, g_ExtraBitsFirst, g_ExtraBitsFirst,
};

/* In which order the numbers stand, by the way. */
const BYTE *g_OrderOfWay[12] = {
    g_Order8x8, g_OrderFromLeft, g_Order8x8, g_OrderFromAbove, g_OrderFromAbove, g_OrderFromAbove,
    g_Order8x8, g_OrderFromLeft, g_OrderFromLeft, g_Order8x8, g_OrderFromAbove, g_OrderFromLeft,
};

#include "otherkey_mmx.inl"                 /* with g_Weights; the order of the tables is that of the program */

/* What a later square needs to know of the way. */
BYTE g_KindOfWay[12] = { HINT_NONE, HINT_NONE, HINT_NONE, HINT_NONE, HINT_ABOVE, HINT_NONE, HINT_NONE, HINT_NONE, HINT_LEFT, HINT_NONE, HINT_NONE, HINT_NONE };

/* Writes a square that is made only from the pixels around it, in the given way (WAY_), to pNew. */
void __stdcall MakeSquare(int Way, BYTE *pNew, int Pitch, const BYTE *pAbove, const BYTE *pLeft)
{
    int Rest = Pitch - 8;
    int x, y;
    short Across[16];
    int Line[8];

    switch (Way) {
    case WAY_MIX:
        PredictEdges(pAbove, pLeft, Across, (short *)Line);
        MixEdges(Across, (short *)Line, pNew, Pitch);
        break;
    case WAY_DOWN: {
        BYTE Mean[8];

        for (x = 0; x < 8; x++)
            Mean[x] = (pAbove[x] + pAbove[x + 16] + 1) >> 1;
        for (y = 0; y < 8; y++) {
            ((DWORD *)pNew)[0] = ((DWORD *)Mean)[0];
            ((DWORD *)pNew)[1] = ((DWORD *)Mean)[1];
            pNew += Pitch;
        }
        break;
    }
    case WAY_ACROSS: {
        const BYTE *pFar;

        pLeft--;
        pFar = pLeft - 8;
        for (y = 0; y < 8; y++) {
            BYTE Mean = (BYTE)((*pLeft + *pFar + 1) >> 1);

            pLeft--;
            pFar--;
            memset(pNew, Mean, 8);
            pNew += Pitch;
        }
        break;
    }
    case WAY_LEFT_TO_ABOVE: {
        int *pLine = Line;

        pLeft--;
        for (x = 0; x < 8; x++)
            *pLine++ = *pAbove++ * x + 4;
        for (y = 0; y < 8; y++) {
            int Left, Part;

            pLine = Line;
            Left = *pLeft--;
            Part = Left * 8;
            for (x = 8; x > 0; x--) {
                *pNew = (*pLine + Part) >> 3;
                Part -= Left;
                pNew++;
                pLine++;
            }
            pNew += Rest;
        }
        break;
    }
    case WAY_ABOVE_TO_LEFT: {
        int *pLine;
        const BYTE *p;

        pLeft--;
        pLine = Line;
        p = pAbove;
        for (x = 8; x > 0; x--)
            *pLine++ = *p++ * 8;
        for (y = 0; y < 8; y++) {
            int Part = *pLeft-- * y + 4;

            pLine = Line;
            p = pAbove;
            for (x = 8; x > 0; x--) {
                int v = *pLine;

                *pNew = (v + Part) >> 3;
                *pLine = v - *p;
                pNew++;
                pLine++;
                p++;
            }
            pNew += Rest;
        }
        break;
    }
    case WAY_TWO_TO_RIGHT: {
        const signed char *pPlace = g_AboveSteep + 2;

        for (y = 0; y < 8; y++) {
            for (x = 8; x > 0; x--)
                *pNew++ = pAbove[*pPlace++];
            pNew += Rest;
            pPlace -= 6;
        }
        break;
    }
    case WAY_ONE_TO_RIGHT:
        for (y = 0; y < 8; y++) {
            const BYTE *p = pAbove + y + 1;

            for (x = 8; x > 0; x--)
                *pNew++ = *p++;
            pNew += Rest;
        }
        break;
    case WAY_HALF_TO_RIGHT:
        for (y = 0; y < 8; y++) {
            const BYTE *p = pAbove + ((y + 1) >> 1);

            for (x = 8; x > 0; x--)
                *pNew++ = *p++;
            pNew += Rest;
        }
        break;
    case WAY_HALF_TO_LEFT:
        for (y = 1; y > -7; y--) {
            const BYTE *p;
            int n;

            x = y;
            n = 8;
            if (x <= 0) {
                n = 7 - ((DWORD)-y >> 1);
                do {
                    *pNew++ = pLeft[x];
                    x += 2;
                } while (x <= 0);
            }
            p = pAbove;
            for (; n > 0; n--)
                *pNew++ = *p++;
            pNew += Rest;
        }
        break;
    case WAY_TWO_TO_LEFT:
        for (y = 0; y < 4; y++) {
            const BYTE *p = pLeft - y;
            int Before, Now, n;

            for (x = y; x > 0; x--) {
                *pNew++ = *p;
                *pNew++ = *p++;
            }
            *pNew++ = *pLeft;
            p = pAbove;
            Before = p[-1];
            for (n = 7 - (y << 1); n > 0; n--) {
                Now = *p;
                *pNew++ = (Now + Before + 1) >> 1;
                p++;
                Before = Now;
            }
            pNew += Rest;
        }
        for (; y < 8; y++) {
            const BYTE *p = pLeft - y;

            for (x = 4; x > 0; x--) {
                *pNew++ = *p;
                *pNew++ = *p++;
            }
            pNew += Rest;
        }
        break;
    case WAY_ONE_TO_LEFT:
        for (y = 0; y < 8; y++) {
            const BYTE *p = pAbove - 1 - y;

            for (x = 8; x > 0; x--)
                *pNew++ = *p++;
            pNew += Rest;
        }
        break;
    case WAY_FROM_BELOW:
        for (y = 0; y < 8; y++) {
            const signed char *pPlace = g_LeftSteep + y;

            for (x = 8; x > 0; x--)
                *pNew++ = pLeft[*pPlace++];
            pNew += Rest;
        }
        break;
    }
}

/* Reads which decode table this frame uses for one kind of number, and puts it into ppCodes[Kind]. The film says it where that kind comes for the
   first time. */
void __stdcall ChooseCodes(XMVDecoder *pDecoder, int Kind, DWORD Quant, const WORD **ppCodes)
{
    int i = Quant < FINE_QUANT ? Kind + KINDS : Kind;

    ppCodes[Kind] = g_OtherCodes[i].ppCodes[ReadBits(&pDecoder->Bits, g_OtherCodes[i].Bits)];
}

/* A pixel is the guess plus the difference that the film gives, held between 0 and 255. That it stands here in three forms is no whim: the compiler
   gives a value that is written out again and again another register than one in a variable, and the program shows which form stood where (or one
   that is the same to the compiler). */
#define CLIP(v) ((v) < 0 ? 0 : (v) <= 255 ? (v) : 255)
#define PUT(Guess) *pNew++ = CLIP(*pDifference + (Guess)); pDifference++
#define PUT_CLIPPED(Guess) v = CLIP(*pDifference + (Guess)); *pNew++ = v; pDifference++
#define PUT_VALUE(Guess) v = *pDifference + (Guess); if (v < 0) v = 0; else if (v > 255) v = 255; *pNew++ = v; pDifference++

/* As MakeSquare, and the 64 differences are added. The cases do the same as there. */
void __stdcall MakeSquareAdd(int Way, const short *pDifference, BYTE *pNew, int Pitch, const BYTE *pAbove, const BYTE *pLeft)
{
    int Rest = Pitch - 8;
    int x, y, v;
    short Across[16];
    int Line[8];

    switch (Way) {
    case WAY_MIX:
        PredictEdges(pAbove, pLeft, Across, (short *)Line);
        MixEdgesAdd(pAbove, pLeft, Across, (short *)Line, pDifference, pNew, Pitch);
        break;
    case WAY_DOWN:
        MeanAdd(pAbove, pDifference, pNew, Pitch);
        break;
    case WAY_ACROSS: {
        const BYTE *pNear, *pFar;
        int Mean;

        pNear = pLeft - 1;
        pFar = pNear - 8;
        for (y = 0; y < 8; y++) {
            Mean = (*pNear + *pFar + 1) >> 1;
            pNear--;
            pFar--;
            for (x = 0; x < 8; x++) {
                PUT(Mean);
            }
            pNew += Rest;
        }
        break;
    }
    case WAY_LEFT_TO_ABOVE: {
        int *pLine = Line;

        pLeft--;
        for (x = 0; x < 8; x++)
            *pLine++ = *pAbove++ * x + 4;
        for (y = 0; y < 8; y++) {
            int Left, Part;

            pLine = Line;
            Left = *pLeft--;
            Part = Left * 8;
            for (x = 8; x > 0; x--) {
                int Guess = (*pLine + Part) >> 3;

                Part -= Left;
                PUT(Guess);
                pLine++;
            }
            pNew += Rest;
        }
        break;
    }
    case WAY_ABOVE_TO_LEFT: {
        int *pLine;
        const BYTE *p;

        pLeft--;
        pLine = Line;
        p = pAbove;
        for (x = 8; x > 0; x--)
            *pLine++ = *p++ * 8;
        for (y = 0; y < 8; y++) {
            int Part = *pLeft-- * y + 4;

            pLine = Line;
            p = pAbove;
            for (x = 8; x > 0; x--) {
                int w = *pLine;
                int Guess = (w + Part) >> 3;

                *pLine = w - *p;
                PUT(Guess);
                pLine++;
                p++;
            }
            pNew += Rest;
        }
        break;
    }
    case WAY_TWO_TO_RIGHT: {
        const signed char *pPlace = g_AboveSteep + 2;

        for (y = 0; y < 8; y++) {
            for (x = 8; x > 0; x--) {
                PUT(pAbove[*pPlace]);
                pPlace++;
            }
            pNew += Rest;
            pPlace -= 6;
        }
        break;
    }
    case WAY_ONE_TO_RIGHT:
        for (y = 0; y < 8; y++) {
            const BYTE *p = pAbove + y + 1;

            for (x = 8; x > 0; x--) {
                PUT(*p);
                p++;
            }
            pNew += Rest;
        }
        break;
    case WAY_HALF_TO_RIGHT:
        for (y = 0; y < 8; y++) {
            const BYTE *p = pAbove + ((y + 1) >> 1);

            for (x = 8; x > 0; x--) {
                PUT(*p);
                p++;
            }
            pNew += Rest;
        }
        break;
    case WAY_HALF_TO_LEFT:
        for (y = 1; y > -7; y--) {
            const BYTE *p;
            int n;

            x = y;
            n = 8;
            if (x <= 0) {
                n = 7 - ((DWORD)-y >> 1);
                do {
                    PUT(pLeft[x]);
                    x += 2;
                } while (x <= 0);
            }
            p = pAbove;
            for (; n > 0; n--) {
                PUT_CLIPPED(*p);
                p++;
            }
            pNew += Rest;
        }
        break;
    case WAY_TWO_TO_LEFT: {
        const BYTE *pStart = pLeft;

        for (y = 0; y < 4; y++, pStart--) {
            const BYTE *p = pStart;
            int Before, Now, n;

            for (x = y; x > 0; x--) {
                PUT_VALUE(*p);
                PUT_VALUE(*p);
                p++;
            }
            PUT_VALUE(*pLeft);
            p = pAbove;
            Before = p[-1];
            for (n = 7 - (y << 1); n > 0; n--) {
                Now = *p;
                PUT_VALUE((Now + Before + 1) >> 1);
                p++;
                Before = Now;
            }
            pNew += Rest;
        }
        for (; y < 8; y++) {
            const BYTE *p = pLeft - y;

            for (x = 4; x > 0; x--) {
                PUT(*p);
                PUT_VALUE(*p);
                p++;
            }
            pNew += Rest;
        }
        break;
    }
    case WAY_ONE_TO_LEFT:
        for (y = 0; y < 8; y++) {
            const BYTE *p = pAbove - 1 - y;

            for (x = 8; x > 0; x--) {
                PUT(*p);
                p++;
            }
            pNew += Rest;
        }
        break;
    case WAY_FROM_BELOW:
        for (y = 0; y < 8; y++) {
            const signed char *pPlace = g_LeftSteep + y;

            for (x = 8; x > 0; x--) {
                PUT(pLeft[*pPlace]);
                pPlace++;
            }
            pNew += Rest;
        }
        break;
    }
}

/* picture.c */
void __stdcall AddDCToBlock(int dc, short *pSource, unsigned char *pDestination, int Pitch);

#define CLIP_HIGH(v) ((v) < 0 ? 0 : (v) > 255 ? 255 : (v))
#define SMALLER(a, b) ((a) < (b) ? (a) : (b))

/* Is a difference of two pixels a small one? */
__inline int IsNear(int Difference, int Near)
{
    return (DWORD)(Difference + Near) <= (DWORD)(Near * 2);
}

/* Returns 1 if the greatest and the smallest of eight values differ by less than the limit.
   It stands in this file, as in the program, in front of the two functions that call it: so the compiler knows that the call changes nothing in
   memory, and reads pixel 8 again behind it. */
#define WIDEN(v) if (low > v) low = v; else if (v > high) high = v;

int __stdcall IsFlat(int v0, int v1, int v2, int v3, int v4, int v5, int v6, int v7, int limit)
{
    int low, high;

    if (v0 >= v7) {
        low = v7;
        high = v0;
    } else {
        low = v0;
        high = v7;
    }
    WIDEN(v2)
    WIDEN(v4)
    if (high - low >= limit)
        return 0;
    WIDEN(v1)
    WIDEN(v3)
    WIDEN(v5)
    WIDEN(v6)
    return high - low < limit;
}

/* The two functions below smooth the edge between two squares. They look at five pixels on each side of it, 0 to 4 and 5 to 9; the edge lies between
   4 and 5. If the frame is nearly even there (at least six of the nine steps between neighbours are small, and pixels 1 to 8 differ by less than twice
   the Limit), one would see a step, and pixels 3 to 6 become a slope. Otherwise only 4 and 5 are moved towards each other: by 5/8 of what the edge is
   rougher than the smoother one of its two sides, at most by half of their distance, and only if the edge is not rougher than Limit (as in
   smooth_mmx.inl). Limit: the quantiser of the frame. */

/* Smooths the upper edge of a square, eight columns. pEdge: the first pixel below the edge. Two pointers walk away from the edge, one up and one
   down. */
void __stdcall SmoothAcrossOther(BYTE *pEdge, int Pitch, int Limit)
{
    int Near = (Limit + 10) >> 3;
    int i, Count, Step, Move, Size, Most, Sign, Sum, Above, Below, Flat;
    int v0, v1, v2, v3, v4, v5, v6, v7, v8, v9;
    BYTE *pUp, *pDown;

    for (i = 0; i < 8; i++) {
        pUp = pEdge - Pitch;
        pDown = pEdge;
        v4 = *pUp;
        v5 = *pDown;
        pUp -= Pitch;
        pDown += Pitch;
        v3 = *pUp;
        v6 = *pDown;
        pUp -= Pitch;
        pDown += Pitch;
        v2 = *pUp;
        v7 = *pDown;
        pUp -= Pitch;
        pDown += Pitch;
        v1 = *pUp;
        v8 = *pDown;
        pUp -= Pitch;
        pDown += Pitch;
        v0 = *pUp;
        v9 = *pDown;

        Count = IsNear(v1 - v2, Near) + IsNear(v2 - v3, Near) + IsNear(v3 - v4, Near) + IsNear(v4 - v5, Near);
        if (Count)
            Count += IsNear(v0 - v1, Near) + IsNear(v5 - v6, Near) + IsNear(v6 - v7, Near) + IsNear(v7 - v8, Near) + IsNear(v8 - v9, Near);
        Flat = Count >= 6 ? IsFlat(v1, v2, v3, v4, v5, v6, v7, v8, Limit * 2) : 0;
        if (Flat) {
            Sum = v2 + v7;
            pEdge[-2 * Pitch] = ((v3 + v2) * 3 + Sum + 4) >> 3;
            pEdge[Pitch] = ((v6 + v7) * 3 + Sum + 4) >> 3;
            Sum <<= 1;
            pEdge[-Pitch] = (Sum + v4 * 3 + v2 + 4) >> 3;
            pEdge[0] = (Sum + v5 * 3 + v7 + 4) >> 3;
        } else {
            Step = v4 - v5;
            Move = ((v3 - v6) * 2 - Step * 5 + 4) >> 3;
            Size = abs(Move);
            if (Size < Limit) {
                Above = ((v1 - v4) * 2 + (v3 - v2) * 5 + 4) >> 3;
                Below = ((v5 - v8) * 2 + (v7 - v6) * 5 + 4) >> 3;
                Size -= SMALLER(abs(Above), abs(Below));
                if (Size > 0 && (Move ^ Step) < 0) {
                    Sign = Step >> 31;
                    Most = abs(Step) >> 1;
                    Size = Size * 5 >> 3;
                    if (Size > Most)
                        Size = Most;
                    Size = (Size ^ Sign) - Sign;
                    pEdge[-Pitch] = v4 - Size;
                    pEdge[0] = v5 + Size;
                }
            }
        }
        pEdge++;
    }
}

/* Smooths the left edge of a square, eight lines. pEdge: the first pixel on the right of the edge. */
void __stdcall SmoothAlongOther(BYTE *pEdge, int Pitch, int Limit)
{
    int Near = (Limit + 10) >> 3;
    int i, Count, Step, Move, Size, Most, Sign, Sum, OnLeft, OnRight, Flat;
    int v0, v1, v2, v3, v4, v5, v6, v7, v8, v9;
    BYTE *p = pEdge - 5;

    for (i = 0; i < 8; i++) {
        v0 = p[0];
        v1 = p[1];
        v2 = p[2];
        v3 = p[3];
        v4 = p[4];
        v5 = p[5];
        v6 = p[6];
        v7 = p[7];
        v8 = p[8];
        v9 = p[9];

        Count = IsNear(v1 - v2, Near) + IsNear(v2 - v3, Near) + IsNear(v3 - v4, Near) + IsNear(v4 - v5, Near);
        if (Count)
            Count += IsNear(v0 - v1, Near) + IsNear(v5 - v6, Near) + IsNear(v6 - v7, Near) + IsNear(v7 - v8, Near) + IsNear(v8 - v9, Near);
        Flat = Count >= 6 ? IsFlat(v1, v2, v3, v4, v5, v6, v7, v8, Limit * 2) : 0;
        if (Flat) {
            Sum = v2 + v7;
            p[3] = ((v3 + v2) * 3 + Sum + 4) >> 3;
            p[6] = ((v6 + v7) * 3 + Sum + 4) >> 3;
            Sum <<= 1;
            p[4] = (Sum + v4 * 3 + v2 + 4) >> 3;
            p[5] = (Sum + v5 * 3 + v7 + 4) >> 3;
        } else {
            Step = v4 - v5;
            Move = ((v3 - v6) * 2 - Step * 5 + 4) >> 3;
            Size = abs(Move);
            if (Size < Limit) {
                OnLeft = ((v1 - v4) * 2 + (v3 - v2) * 5 + 4) >> 3;
                OnRight = ((v5 - v8) * 2 + (v7 - v6) * 5 + 4) >> 3;
                Size -= SMALLER(abs(OnLeft), abs(OnRight));
                if (Size > 0 && (Move ^ Step) < 0) {
                    Sign = Step >> 31;
                    Most = abs(Step) >> 1;
                    Size = Size * 5 >> 3;
                    if (Size > Most)
                        Size = Most;
                    Size = (Size ^ Sign) - Sign;
                    p[4] = v4 - Size;
                    p[5] = v5 + Size;
                }
            }
        }
        p += Pitch;
    }
}

/* The hint counts only if the pixels around the square differ by at least Limit. */
__inline DWORD LimitWay(DWORD Range, DWORD Limit, DWORD Way)
{
    if (Range < Limit)
        return 0;
    return Way;
}

/* The inverse quantisation of a number (as SCALE in blocks.c): times twice the quantiser, and Odd more away from 0. */
__inline int Scale(int Level, int Twice, int Odd)
{
    int Sign = Level >> 15;

    return Level * Twice + (Sign ^ Odd) - Sign;
}

/* Decodes one square that is predicted from the pixels around it, and writes it to pNew.
   ppCodes: the decode tables that this frame has chosen so far, one for each kind of number; the film says which one when it is needed for the first
   time. x, y: which square it is; SquaresPerRow: how many stand in a row. Way: comes in as HINT_..., what the squares above and left were like.
   Expected: how many numbers the neighbours let expect. FirstQuant, FirstInverse: the quantiser of the first number, and 65536 divided by it. Mask:
   63 or 0, whether g_PlaceWeights counts. pSquare: room for the numbers, all 0; it is left so again. Colour: a square of chroma: the film gives no
   way for it. */
void __stdcall DecodeOtherSquare(XMVDecoder *pDecoder, const WORD **ppCodes, short *pSquare, BYTE *pNew, int Pitch, DWORD x, DWORD y, DWORD SquaresPerRow, DWORD Quant, DWORD Mask, DWORD Way,
    DWORD Expected, DWORD FirstQuant, DWORD FirstInverse, BOOL Colour)
{
    short Difference[64];
    BYTE *pAbove = pDecoder->m_pEdgeAbove;
    BYTE *pLeft = pDecoder->m_pEdgeLeft;
    BOOL Flat = 0;                      /* the pixels around are nearly all alike */
    int WayCode = 0;
    DWORD Count = 0;
    DWORD Run = 0;
    int Twice = Quant * 2;
    int Odd;
    int Range, Sum, Kind, KindLater, Code, Extra, Sign, First, Level, Slope, Value, i;
    DWORD Place, EdgeSum;
    BOOL More, Last, Coded;
    const BYTE *pOrder;
    BYTE *p;

    Odd = (Quant & 1) ? Quant : Quant - 1;

    /* copy the pixels around the square; at the edge of the frame put something likely in their place */
    if (x == 0) {
        if (y == 0) {
            memset(pLeft - 31, 128, 64);        /* medium grey */
        } else {
            memcpy(pAbove, pNew - Pitch, 16);
            memcpy(pAbove + 16, pNew - Pitch * 2, 16);
            EdgeSum = 0;
            for (i = 0; i < 8; i++)
                EdgeSum += pAbove[i];
            memset(pLeft - 31, (EdgeSum + 4) >> 3, 32);
        }
    } else if (y == 0) {
        EdgeSum = 0;
        for (i = 0; i < 8; i++) {
            pLeft[-9 - i] = pNew[i * Pitch - 2];
            pLeft[-1 - i] = pNew[i * Pitch - 1];
            EdgeSum += pLeft[-1 - i];
        }
        memset(pLeft, (EdgeSum + 4) >> 3, 33);
    } else {
        if (x == SquaresPerRow - 1) {
            memcpy(pAbove, pNew - Pitch, 8);
            memcpy(pAbove + 16, pNew - Pitch * 2, 8);
            memset(pAbove + 8, pAbove[7], 8);
            memset(pAbove + 24, pAbove[23], 8);
        } else {
            memcpy(pAbove, pNew - Pitch, 16);
            memcpy(pAbove + 16, pNew - Pitch * 2, 16);
        }
        pLeft[0] = (pNew - Pitch)[-1];
        for (i = 0; i < 8; i++) {
            pLeft[-9 - i] = pNew[i * Pitch - 2];
            pLeft[-1 - i] = pNew[i * Pitch - 1];
        }
    }

    /* Choose the way. If the pixels around are nearly alike, none is needed; if they differ little, it follows from the hint; else the film says it */
    Sum = pLeft[0];
    MeasureEdges(pAbove, pLeft - 8, &Range, &Sum);
    if (Range < 3) {
        Flat = 1;
        Way = HINT_NONE;
        Sum = (pAbove[8] + pAbove[9] + Sum + 9) * 6899 >> 17;           /* the mean of 19 pixels: 131072 / 19 */
    } else {
        Way = LimitWay(Range, FirstQuant, Way);
    }
    Way <<= HINT_BITS;                  /* now it is a way */
    if (!Colour) {
        if ((DWORD)Range < FirstQuant * 2) {
            if (x == 0 || y == 0)
                Way = WAY_MIX;
            else if (Way == WAY_DOWN)
                Way = WAY_ABOVE_TO_LEFT;
            else if (Way == WAY_ACROSS)
                Way = WAY_LEFT_TO_ABOVE;
        } else {
            if (!ppCodes[KIND_WAY])
                ChooseCodes(pDecoder, KIND_WAY, Quant, ppCodes);
            WayCode = ReadCode(&pDecoder->Bits, ppCodes[KIND_WAY]);
            if (Way == WAY_ACROSS)
                Way = g_WaysLeft[WayCode];
            else if (Way == WAY_DOWN)
                Way = g_WaysAbove[WayCode];
            else
                Way = g_WaysEven[WayCode];
        }
    }

    /* the first number, and whether more follow */
    if (Colour)
        Kind = KIND_FIRST_CHROMA;
    else
        Kind = (Expected != 0) + KIND_FIRST;
    if (!ppCodes[Kind])
        ChooseCodes(pDecoder, Kind, Quant, ppCodes);
    Code = ReadCode(&pDecoder->Bits, ppCodes[Kind]);
    Extra = g_ExtraBits[Kind][Code];
    if (Extra)
        Extra = ReadBits(&pDecoder->Bits, Extra);
    Last = Code >= FIRST_LAST;
    if (Last)
        Code -= FIRST_LAST;
    if (Code >= FIRST_WITH_BITS)
        Code = g_FirstLevels[Code - FIRST_WITH_BITS] + (Extra >> 1);
    Sign = -(Extra & 1);                /* the lowest of the plain bits is the sign */
    First = (Code ^ Sign) - Sign;
    More = !Last;

    if (More) {
        Coded = 1;
        if (Colour) {
            Kind = KIND_CHROMA;
            KindLater = KIND_CHROMA;
        } else {
            /* the way's code also says something of the numbers: a rare way has its own tables, a likely one no weights */
            if (WayCode > 4) {
                KindLater = KIND_RARE_WAY;
                Expected = 0;
            } else {
                KindLater = KIND_LATE;
            }
            Kind = KIND_EXPECTED;
            if (WayCode < 3)
                Mask = 0;
        }
        pOrder = g_OrderOfWay[Way];
        Place = 1;
        do {
            Count++;
            if (Count >= Expected)
                Kind = KindLater;
            if (!ppCodes[Kind])
                ChooseCodes(pDecoder, Kind, Quant, ppCodes);
            Code = ReadCode(&pDecoder->Bits, ppCodes[Kind]);
            Extra = g_ExtraBits[Kind][Code];
            if (Extra)
                Extra = ReadBits(&pDecoder->Bits, Extra) & ((1 << Extra) - 1);

            /* a code says how many zeros come first (Run), then the number (Level, one less than it is), and whether it is the last one */
            if (Code < CODE_LONGER) {
                if (Code < CODE_SHORT_LAST) {
                    Last = 0;
                } else {
                    Last = 1;
                    Code -= CODE_SHORT_LAST;
                }
                if (Code < 16) {
                    Level = 0;
                    Run = Code;
                } else if (Code < 20) {
                    Level = 1;
                    Run = Code - 16;
                } else if (Code < 22) {
                    Level = 2;
                    Run = Code - 20;
                } else {
                    Level = 3;
                    Run = 0;
                }
            } else {
                Level = 0;
                if (Code < CODE_LONGER_LAST) {
                    Last = 0;
                    if (Code <= 47) {
                        Run = g_Longer[Code - CODE_LONGER] + Extra;
                    } else if (Code <= 49) {
                        Level = 1;
                        Run = g_Longer[Code - CODE_LONGER] + Extra;
                    } else if (Code == 50) {
                        Run = Extra + 32;
                    } else if (Code == 51) {
                        Level = 1;
                        Run = Extra + 16;
                    } else if (Code <= 56) {
                        Run = 0;
                        Level = g_Longer[Code - CODE_LONGER] + Extra;
                    } else {
                        Run = 1;
                        Level = g_Longer[Code - CODE_LONGER] + Extra;
                    }
                } else if (Code < CODE_FORMS) {
                    Last = 1;
                    if (Code <= 64) {
                        Run = g_LongerLast[Code - CODE_LONGER_LAST] + Extra;
                    } else if (Code <= 67) {
                        Level = 1;
                        Run = g_LongerLast[Code - CODE_LONGER_LAST] + Extra;
                    } else if (Code <= 70) {
                        Run = 0;
                        Level = g_LongerLast[Code - CODE_LONGER_LAST] + Extra;
                    } else {
                        Run = 1;
                        Level = g_LongerLast[Code - CODE_LONGER_LAST] + Extra;
                    }
                } else if (Code < CODE_PLAIN) {
                    int Form = Extra & 3;

                    Last = Code - CODE_FORMS;
                    Extra >>= 2;
                    switch (Form) {
                    case 0:
                        Run = 2;
                        Level = Extra + 2;
                        break;
                    case 1:
                        Run = Extra + 3;
                        Level = 2;
                        break;
                    case 2:
                        Run = (Extra & 1) + 3;
                        Level = (Extra >> 1) + 3;
                        break;
                    case 3:
                        Run = (Extra & 3) + 5;
                        Level = (Extra >> 2) + 3;
                        break;
                    }
                } else {                    /* CODE_PLAIN: all three as plain bits */
                    Last = Extra & 1;
                    Run = (Extra >> 1) & 63;
                    Level = Extra >> 7;
                }
            }

            Sign = -(int)ReadOneBit(&pDecoder->Bits);
            Level = ((Level + 1) ^ Sign) - Sign;
            Place += Run;
            if (Place > 63)
                Place = 63;
            pSquare[pOrder[Place]] = (DWORD)(Scale(Level, Twice, Odd) * g_PlaceWeights[Place & Mask]) >> 8;
            Place++;
        } while (!Last);
    } else {
        if (Flat && (DWORD)(First + 1) < 3) {       /* First is -1, 0 or 1 and nothing follows: all pixels become alike. The mean around the square is
                                                       quantised together with First */
            int SumTimes8 = Sum * 8;

            Value = CLIP_HIGH((int)((((SumTimes8 * FirstInverse + HALF) >> 16) + First) * FirstQuant + 4 >> 3));
            Value *= 0x1010101;
            p = pNew;
            for (i = 0; i < 8; i++) {
                ((int *)p)[0] = Value;
                ((int *)p)[1] = Value;
                p += Pitch;
            }
            Coded = 1;
            goto Finish;
        }
        Coded = First;
    }

    if (Coded) {
        Value = First * FirstQuant;
        pSquare[0] = Value;

        /* The prediction gets worse with the distance from its edges, so a first number means that the difference rises away from them. The film's
           numbers count from such a slope: take it off them. That the factors stand for a slope is our reading; they are the program's */
        if ((x | y) && (DWORD)(First + 1) >= 3)
            Slope = g_SlopeOfWay[Way + 1];
        else
            Slope = SLOPE_NONE;
        if (Value != 0 && Slope >= 0) {
            if (Slope == SLOPE_BOTH) {
                i = (Value * 3811 + HALF) >> 16;
                pSquare[1] -= i;
                pSquare[8] -= i;
                i = (Value * 487 + HALF) >> 16;
                pSquare[2] -= i;
                pSquare[16] -= i;
                i = (Value * 506 + HALF) >> 16;
                pSquare[3] -= i;
                pSquare[24] -= i;
                i = (Value * 135 + HALF) >> 16;
                pSquare[4] -= i;
                pSquare[32] -= i;
                pSquare[10] += i;
                pSquare[11] += i;
                pSquare[17] += i;
                pSquare[25] += i;
                i = (Value * 173 + HALF) >> 16;
                pSquare[5] -= i;
                pSquare[40] -= i;
                i = (Value * 61 + HALF) >> 16;
                pSquare[6] -= i;
                pSquare[48] -= i;
                pSquare[13] += i;
                pSquare[41] += i;
                i = (Value * 42 + HALF) >> 16;
                pSquare[7] -= i;
                pSquare[56] -= i;
                pSquare[12] += i;
                pSquare[36] += i;
                pSquare[33] += i;
                i = (Value * 1084 + HALF) >> 16;
                pSquare[9] += i;
            } else {
                short Shift = Slope != SLOPE_ACROSS ? 0 : 3;    /* the first column of numbers (1, 3, 5, 7), or the first line (8, 24, 40, 56) */

                pSquare[1 << Shift] -= (Value * 6269 + HALF) >> 16;
                pSquare[3 << Shift] -= (Value * 708 + HALF) >> 16;
                pSquare[5 << Shift] -= (Value * 172 + HALF) >> 16;
                pSquare[7 << Shift] -= (Value * 73 + HALF) >> 16;
            }
        }

        if (!More && (Value == 0 || Slope < 0)) {
            /* only a first number: all 64 differences are the same, no transform is needed */
            int Same = ((Value + 4) >> 3) & 0xffff;

            for (i = 0; i < 64; i++)
                Difference[i] = Same;
        } else {
            Transform8x8(Difference, pSquare, 255);     /* 255: look at all lines */
        }
        ZeroMemory(pSquare, 64 * sizeof(short));
        if (Flat)
            AddDCToBlock(Sum, Difference, pNew, Pitch);
        else
            MakeSquareAdd(Way, Difference, pNew, Pitch, pAbove, pLeft);
    } else if (Flat) {
        p = pNew;
        for (i = 0; i < 8; i++) {
            memset(p, (BYTE)Sum, 8);
            p += Pitch;
        }
    } else {
        MakeSquare(Way, pNew, Pitch, pAbove, pLeft);
    }

Finish:
    if (!Colour)
        pDecoder->m_pKinds[(y & 1) * SquaresPerRow + x] = (BYTE)(Count << HINT_BITS) | g_KindOfWay[Way];
    /* a square without a difference that goes on evenly from an edge needs no smoothing there */
    if (pDecoder->m_SmoothEdges) {
        if (y > 0 && (Coded || (Way != WAY_MIX && Way != WAY_DOWN)))
            SmoothAcrossOther(pNew, Pitch, Quant);
        if (x > 0 && (Coded || (Way != WAY_MIX && Way != WAY_ACROSS)))
            SmoothAlongOther(pNew, Pitch, Quant);
    }
}

/* Decodes a frame that stands for itself, written the second way, into the new frame. Quant: the quantiser of the whole frame; the chroma's first
   numbers have one a bit larger (QuantUV). The luma squares come row by row; behind each lower right square of a block come the block's two squares
   of chroma. */
void __stdcall DecodeOtherKeyPicture(XMVDecoder *pDecoder, DWORD Quant)
{
    short Square[64];
    const WORD *pCodes[KINDS];
    DWORD PitchUV, PitchY, SquaresPerRow, SquareRows, QuantUV, Inverse, InverseUV, Mask;
    DWORD x, y, RowUV, Way, Expected;
    BYTE *pNewY, *pNewU, *pNewV;

    ZeroMemory(pCodes, sizeof(pCodes));
    ZeroMemory(Square, sizeof(Square));

    PitchY = pDecoder->m_BlocksPerRow * 16;
    PitchUV = pDecoder->m_BlocksPerRow * 8;
    SquaresPerRow = pDecoder->m_BlocksPerRow * 2;
    SquareRows = pDecoder->m_BlockRows * 2;
    QuantUV = Quant;
    if (Quant > 4)
        QuantUV = Quant + (Quant + 3) / 8;
    Inverse = (Quant / 2 + 65536) / Quant;
    InverseUV = (QuantUV / 2 + 65536) / QuantUV;
    Mask = ReadOneBit(&pDecoder->Bits) * 63;

    for (y = 0; y < SquareRows; y++) {
        pNewY = pDecoder->m_pNewY + y * PitchY * 8;
        RowUV = y / 2;
        pNewU = pDecoder->m_pNewU + RowUV * PitchUV * 8;
        pNewV = pDecoder->m_pNewV + RowUV * PitchUV * 8;

        for (x = 0; x < SquaresPerRow; x++) {
            /* what was kept of the square above and of this place; one less is the square to the left above and the one on the left */
            const BYTE *pAbove = pDecoder->m_pKinds + ((y - 1) & 1) * SquaresPerRow + x;
            const BYTE *pHere = pDecoder->m_pKinds + (y & 1) * SquaresPerRow + x;
            BYTE Above, Left, Corner, Least;

            /* the lower two bits: which edge will tell more? The way that this square is likely to have */
            if ((x | y) == 0) {
                Way = HINT_NONE;
            } else if (x == 0) {
                Way = HINT_ABOVE;
            } else if (y == 0) {
                Way = HINT_LEFT;
            } else {
                Above = pAbove[0] & HINT_MASK;
                Left = pHere[-1] & HINT_MASK;
                Corner = pAbove[-1] & HINT_MASK;
                if (Above == Left) {
                    Way = Above;
                } else if (Left == HINT_LEFT && (Above == HINT_NONE || Above == HINT_ABOVE)) {
                    Way = HINT_LEFT;
                } else if (Left == HINT_NONE && Above == HINT_ABOVE) {
                    Way = HINT_ABOVE;
                } else if (Left == HINT_ABOVE && Above == HINT_LEFT) {
                    if (Corner == Left)
                        Way = HINT_LEFT;
                    else if (Quant > 12)
                        Way = HINT_LEFT;
                    else if (Corner == HINT_LEFT)
                        Way = HINT_ABOVE;
                    else
                        Way = Corner;
                } else {
                    Way = HINT_NONE;
                }
            }

            /* the upper bits: how many numbers a square had. Expect the least of the neighbours */
            if ((x | y) == 0) {
                Expected = 16;
            } else if (x == 0) {
                Expected = pAbove[0] >> HINT_BITS;
            } else if (y == 0) {
                Expected = pHere[-1] >> HINT_BITS;
            } else {
                Above = pAbove[0] >> HINT_BITS;
                Left = pHere[-1] >> HINT_BITS;
                if (!(x & y))           /* the corner counts only where both x and y have a bit in common */
                    Least = Left;
                else
                    Least = pAbove[-1] >> HINT_BITS;
                if (Left < Above) {
                    if (Left < Least)
                        Least = Left;
                } else {
                    if (Above < Least)
                        Least = Above;
                }
                Expected = Least;
            }

            DecodeOtherSquare(pDecoder, pCodes, Square, pNewY, PitchY, x, y, SquaresPerRow, Quant, Mask, Way, Expected, Quant, Inverse, 0);

            if (x & y & 1) {            /* behind the fourth square of a block, its two squares of chroma */
                if (x > 1 && y > 1)
                    Way = pDecoder->m_pKinds[x - 1] & HINT_MASK;        /* of the block's first luma square */
                else if (y > 1)
                    Way = HINT_ABOVE;
                else
                    Way = HINT_LEFT;
                DecodeOtherSquare(pDecoder, pCodes, Square, pNewU, PitchUV, x / 2, RowUV, SquaresPerRow / 2, Quant, Mask, Way, 255, QuantUV, InverseUV, 1);
                DecodeOtherSquare(pDecoder, pCodes, Square, pNewV, PitchUV, x / 2, RowUV, SquaresPerRow / 2, Quant, Mask, Way, 255, QuantUV, InverseUV, 1);
                pNewU += 8;
                pNewV += 8;
            }
            pNewY += 8;
        }
    }
}
