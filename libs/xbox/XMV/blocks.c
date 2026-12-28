/* Decodes the frames of a film, block by block. DecodePicture at the end is the entrance: it goes to DecodeKeyPicture, to DecodeMovedPicture, or to
   DecodeOtherKeyPicture (otherkey.c). The words block, square, number, key and moved are explained at the head of decoder.h. The names are ours.

   A block is 16 by 16 pixels: four squares of 8 by 8 for the luma, and one square of 8 by 8 for each of the two chroma planes. A moved picture first
   says of all blocks whether they are the same as before. Then the film gives for each other block the pattern (which squares have numbers), the
   motion of a moved block, and the numbers of its squares. Most of it is variable-length codes, read by ReadCode (bits.c) with the tables of
   codesets.c.
   A block that stands for itself (DecodeKeyBlock) can also stand in a moved picture. Its squares are predicted from their neighbours: the first
   number always, and if Predict is set also the first line or the first column of numbers. So the last numbers of the row above (m_pRowAboveY and the
   next two), of the square on the left (LeftY ...) and of the one at the corner (CornerY ...) are kept; next to a moved or
   skipped block they begin again with what grey would give. */
#include "tables.h"

#define MOVED 0x40                  /* in a block's pattern: the block is made from the frame before. The six bits below say which of its squares have
                                       numbers of their own */
#define MOTION_ESCAPE 1099          /* this code says that the motion is written as two plain numbers */
#define FIRST_ESCAPE 119            /* this code says that the first number of a square is written as 8 plain bits */
#define FIRST_OF_GREY 1024          /* the first number of a square of medium grey (128 times 8), before it is quantised */

/* The bit of a pattern for the luma square i (0 to 3); U is bit 1 and V is bit 0 (PATTERN in decoder.h) */
#define PATTERN_LUMA(i) (1 << (5 - (i)))

/* How the numbers of a moved square are cut up for the transform */
#define TRANSFORM_8X8 0
#define TRANSFORM_8X4 1             /* an upper and a lower half */
#define TRANSFORM_4X8 2             /* a left and a right half */

/* How a moved picture says which blocks are the same as before */
#define SKIPS_BLOCK_BY_BLOCK 1      /* 0: no block is */
#define SKIPS_BY_ROWS 2
#define SKIPS_BY_COLUMNS 3

#define max(a, b) ((a) > (b) ? (a) : (b))

/* The inverse quantisation of a number: times twice the quantiser, and Odd more away from 0. Odd is the quantiser, or one less if that is even. */
#define SCALE(to, v) if (v == 0) to = 0; else if (v > 0) to = v * Twice + Odd; else to = v * Twice - Odd;

/* Decodes one square that stands for itself and writes its pixels to pNew. The very first number, which stands for the mean of the square, is written
   as the difference from that of a neighbour, and with Predict also the first line or the first column of numbers, whichever lies against that
   neighbour.
   A square is held column by column here: the places 0 to 7 are its first column.
   Corner, pAbove, pLeft: the very first number of the square to the left above, the first line of the one above, the first column of the one on the
   left. The function puts this square's own line and column into pAbove and pLeft, for the squares below and on the right.
   FirstScale: the quantiser of the first number. Coded: the film has more numbers than the first. pRunBits, pLevelBits: 0 at the beginning of a
   frame; set by the first square that has numbers written as plain bits. */
void __stdcall DecodeKeySquare(XMVDecoder *pDecoder, BYTE *pNew, int Pitch, DWORD FirstScale, DWORD Quant, BOOL Coded, BOOL Predict, int Corner, int *pAbove, int *pLeft,
    const WORD *pFirstCodes, DWORD FirstEscape, const RUNLEVELCODES *pCodes, DWORD *pRunBits, DWORD *pLevelBits)
{
    BYTE Buffer[64 * sizeof(int) + 16];
    int *pSquare = (int *)(((DWORD)Buffer + 15) & ~15);
    int Above = *pAbove;
    int Left = *pLeft;
    int First, Near, Value, Level, Twice, Odd;
    BOOL FromLeft;
    const BYTE *pOrder;
    DWORD i, Code, Run, Last, Sign, Bit, Count, Place;

    /* Take the neighbour that differs more from the corner. If the left one is like the corner, nothing changes downwards there, and so this square
       is likely to be like the one above it */
    if (abs(Corner - Above) <= abs(Corner - Left)) {
        Near = Left;
        FromLeft = 1;
    } else {
        FromLeft = 0;
        Near = Above;
    }

    First = ReadCode(&pDecoder->Bits, pFirstCodes);
    if (First == FirstEscape)
        First = ReadBits(&pDecoder->Bits, 8);
    if (First != 0 && ReadOneBit(&pDecoder->Bits))
        First = -First;

    /* the order in which the numbers come fits the side that they are predicted from; the line or column of the other neighbour counts as zeros */
    if (Predict) {
        if (FromLeft) {
            Zero32(pAbove);
            pOrder = g_OrderFromLeft;
        } else {
            Zero32(pLeft);
            pOrder = g_OrderFromAbove;
        }
    } else {
        Zero32(pAbove);
        Zero32(pLeft);
        pOrder = g_OrderKey;
    }

    *pAbove = First + Near;
    *pLeft = First + Near;

    Zero256(pSquare);
    pSquare[0] = (First + Near) * FirstScale;

    Twice = Quant * 2;
    Odd = (Quant & 1) ? Quant : Quant - 1;

    if (Coded) {
        i = 1;
        do {
            Code = ReadCode(&pDecoder->Bits, pCodes->pCodes);
            if (Code != pCodes->Escape) {
                Run = pCodes->pRun[Code];
                Level = pCodes->pLevel[Code];
                Last = Code >= pCodes->FirstLast;
                if (ReadOneBit(&pDecoder->Bits))
                    Level = -Level;
            } else if (ReadOneBit(&pDecoder->Bits)) {           /* the level is greater than any that has a code with this run */
                Code = ReadCode(&pDecoder->Bits, pCodes->pCodes);
                Run = pCodes->pRun[Code];
                Level = pCodes->pLevel[Code];
                Last = Code >= pCodes->FirstLast;
                if (!Last)
                    Level += pCodes->pMaxLevel[Run];
                else
                    Level += pCodes->pMaxLevelLast[Run];
                if (ReadOneBit(&pDecoder->Bits))
                    Level = -Level;
            } else if (ReadOneBit(&pDecoder->Bits)) {           /* the run is longer than any that has a code with this level */
                Code = ReadCode(&pDecoder->Bits, pCodes->pCodes);
                Run = pCodes->pRun[Code];
                Level = pCodes->pLevel[Code];
                Last = Code >= pCodes->FirstLast;
                if (!Last)
                    Run += pCodes->pMaxRun[Level] + 1;
                else
                    Run += pCodes->pMaxRunLast[Level] + 1;
                if (ReadOneBit(&pDecoder->Bits))
                    Level = -Level;
            } else {                                            /* both are written as plain bits. How many bits each has is said once in a frame, at
                                                                   the first such number */
                Last = ReadOneBit(&pDecoder->Bits);
                if (*pRunBits == 0) {
                    if (Quant >= 8) {
                        for (Count = 0, Bit = 0; Count < 6; Count++) {
                            if (Bit)
                                break;
                            Bit = ReadOneBit(&pDecoder->Bits);
                        }
                        if (Bit)
                            *pLevelBits = Count + 1;
                        else
                            *pLevelBits = 8;
                    } else {
                        *pLevelBits = ReadBits(&pDecoder->Bits, 3);
                        if (*pLevelBits == 0)
                            *pLevelBits = ReadOneBit(&pDecoder->Bits) + 8;
                    }
                    *pRunBits = ReadBits(&pDecoder->Bits, 2) + 3;
                }
                Run = ReadBits(&pDecoder->Bits, *pRunBits);
                Sign = ReadOneBit(&pDecoder->Bits);
                Level = ReadBits(&pDecoder->Bits, *pLevelBits);
                if (Sign)
                    Level = -Level;
            }

            i += Run;
            if (i > 63)
                i = 63;
            /* the first column and the first line are kept unscaled for the neighbours; they already hold the prediction */
            Place = pOrder[i];
            if (Place >> 3 == 0)
                pLeft[Place] += Level;
            else if ((Place & 7) == 0)
                pAbove[Place >> 3] += Level;
            else if (Level > 0)
                pSquare[Place] = Level * Twice + Odd;
            else
                pSquare[Place] = Level * Twice - Odd;
            i++;
        } while (!Last);
    }

    for (i = 1; i < 8; i++) {
        Value = pLeft[i];
        SCALE(pSquare[i], Value)
        Value = pAbove[i];
        SCALE(pSquare[i * 8], Value)
    }

    TransformKeySquare(pNew, Pitch, pSquare);
}

/* Reads the six squares of a block that stands for itself. For each square the numbers of its first line and its first column are kept, because the
   next squares begin from them: pAbove for the square below, pLeft for the one on the right. pCorner: the very first number of the square that stands
   to the left above. pPattern: PATTERN.All. The two luma lists have 8 numbers for each of two squares; pCornerY[0] and [1] are for the upper and the
   lower row of squares. */
void __stdcall DecodeKeyBlock(XMVDecoder *pDecoder, DWORD FirstScale, DWORD Quant, const BYTE *pPattern, BOOL Predict, const RUNLEVELCODES *pCodesY, const RUNLEVELCODES *pCodesUV,
    DWORD *pRunBits, DWORD *pLevelBits, BYTE *pNewY, int PitchY, int *pAboveY, int *pCornerY, int *pLeftY, const WORD *pFirstCodesY, int PitchUV, const WORD *pFirstCodesUV,
    BYTE *pNewU, int *pAboveU, int *pCornerU, int *pLeftU, BYTE *pNewV, int *pAboveV, int *pCornerV, int *pLeftV)
{
    int Corner, NextCorner;
    DWORD i;

    Corner = pAboveY[8];                /* for the next block: the first number of the square above this block's right half, before it is written over */
    pCornerY[1] = pLeftY[0];

    for (i = 0; i < 4; i++) {
        int Next = pAboveY[(i & 1) * 8];

        DecodeKeySquare(pDecoder, pNewY + ((i >> 1) * PitchY + (i & 1)) * 8, PitchY, FirstScale, Quant, *pPattern & PATTERN_LUMA(i), Predict, pCornerY[i >> 1], &pAboveY[(i & 1) * 8],
            &pLeftY[(i >> 1) * 8], pFirstCodesY, FIRST_ESCAPE, pCodesY, pRunBits, pLevelBits);
        pCornerY[i >> 1] = Next;
    }
    pCornerY[0] = Corner;

    NextCorner = pAboveU[0];
    DecodeKeySquare(pDecoder, pNewU, PitchUV, FirstScale, Quant, (*pPattern >> 1) & 1, Predict, *pCornerU, pAboveU, pLeftU, pFirstCodesUV, FIRST_ESCAPE, pCodesUV, pRunBits, pLevelBits);
    *pCornerU = NextCorner;

    NextCorner = pAboveV[0];
    DecodeKeySquare(pDecoder, pNewV, PitchUV, FirstScale, Quant, *pPattern & 1, Predict, *pCornerV, pAboveV, pLeftV, pFirstCodesUV, FIRST_ESCAPE, pCodesUV, pRunBits, pLevelBits);
    *pCornerV = NextCorner;
}

/* Has a square numbers of its own? It is taken to be like its neighbour on the left, or like the one above if that differs from the corner between
   them. */
__inline BYTE Guess(BYTE Left, BYTE Corner, BYTE Above)
{
    return Corner == Above ? Left : Above;
}

/* Decodes a frame that stands for itself (an intra frame) into the new frame. Quant: the quantiser of the whole frame. */
void __stdcall DecodeKeyPicture(XMVDecoder *pDecoder, DWORD Quant)
{
    int LeftY[16], LeftU[8], LeftV[8];
    int CornerY[2], CornerU, CornerV;
    const RUNLEVELCODES *pCodes = 0;
    const RUNLEVELCODES *pKeyCodes = 0;
    DWORD BlockRows = pDecoder->m_BlockRows;
    BYTE *pNewY = pDecoder->m_pNewY;
    BYTE *pNewU = pDecoder->m_pNewU;
    BYTE *pNewV = pDecoder->m_pNewV;
    DWORD BlocksPerRow = pDecoder->m_BlocksPerRow;
    DWORD PitchY = BlocksPerRow * 16;
    DWORD PitchUV = BlocksPerRow * 8;
    const WORD *pFirstCodesY, *pFirstCodesUV;
    DWORD FirstScale, First, RunBits, LevelBits, Code, i, x, y;
    DWORD Y0, Y1, Y2, Y3;
    BOOL CodesPerBlock, Predict;
    int *pAboveY, *pAboveU, *pAboveV;
    PATTERN *pPattern;
    PATTERN Above, Corner, Left;

    if (Quant <= 4)
        FirstScale = 8;
    else
        FirstScale = Quant / 2 + 6;
    RunBits = 0;
    LevelBits = 0;

    ZeroMemory(pDecoder->m_pRowAboveY, BlocksPerRow * 16 * sizeof(int));
    ZeroMemory(pDecoder->m_pRowAboveU, BlocksPerRow * 8 * sizeof(int));
    ZeroMemory(pDecoder->m_pRowAboveV, BlocksPerRow * 8 * sizeof(int));

    First = (FIRST_OF_GREY + FirstScale / 2) / FirstScale;
    for (i = 0; i < BlocksPerRow; i++) {
        pDecoder->m_pRowAboveY[i][0] = First;
        pDecoder->m_pRowAboveY[i][8] = First;
        pDecoder->m_pRowAboveU[i][0] = First;
        pDecoder->m_pRowAboveV[i][0] = First;
    }
    ZeroMemory(pDecoder->m_pPatterns + 1, BlocksPerRow);

    if (pDecoder->m_HasCodesPerBlock)
        CodesPerBlock = ReadOneBit(&pDecoder->Bits);
    else
        CodesPerBlock = 0;
    if (!CodesPerBlock) {
        pCodes = &g_Codes[ReadZeroOneTwo(&pDecoder->Bits)];
        pKeyCodes = &g_KeyCodes[ReadZeroOneTwo(&pDecoder->Bits)];
    }

    if (!ReadOneBit(&pDecoder->Bits)) {
        pFirstCodesY = g_FirstCodesY0;
        pFirstCodesUV = g_FirstCodesUV0;
    } else {
        pFirstCodesY = g_FirstCodesY1;
        pFirstCodesUV = g_FirstCodesUV1;
    }

    for (y = 0; y < BlockRows; y++) {
        pAboveY = pDecoder->m_pRowAboveY[0];
        pPattern = pDecoder->m_pPatterns + 1;
        Corner.All = 0;
        pAboveU = pDecoder->m_pRowAboveU[0];
        CornerY[0] = First;
        CornerU = First;
        pAboveV = pDecoder->m_pRowAboveV[0];
        CornerV = First;
        Zero64(LeftY);
        Zero32(LeftU);
        Zero32(LeftV);
        LeftY[0] = First;
        LeftY[8] = First;
        LeftU[0] = First;
        LeftV[0] = First;

        for (x = 0; x < BlocksPerRow; x++) {
            /* the pattern is written as the difference from a guess */
            Code = ReadCode(&pDecoder->Bits, g_KeyPatternCodes);
            Y0 = (Code >> 5) & 1;
            Y1 = (Code >> 4) & 1;
            Y2 = (Code >> 3) & 1;
            Y3 = (Code >> 2) & 1;
            Above = *pPattern;
            pPattern->Has.Y0 = Guess(pPattern[-1].Has.Y1, Corner.Has.Y3, Above.Has.Y2) ^ Y0;
            pPattern->Has.Y1 = Guess(pPattern->Has.Y0, Above.Has.Y2, Above.Has.Y3) ^ Y1;
            Left = pPattern[-1];
            pPattern->Has.Y2 = Guess(Left.Has.Y3, Left.Has.Y1, pPattern->Has.Y0) ^ Y2;
            pPattern->Has.Y3 = Guess(pPattern->Has.Y2, pPattern->Has.Y0, pPattern->Has.Y1) ^ Y3;
            pPattern->Has.U = (Code >> 1) & 1;
            pPattern->Has.V = Code & 1;
            Corner = Above;

            Predict = ReadOneBit(&pDecoder->Bits);
            if (CodesPerBlock && pPattern->All) {
                i = ReadZeroOneTwo(&pDecoder->Bits);
                pCodes = &g_Codes[i];
                pKeyCodes = &g_KeyCodes[i];
            }
            DecodeKeyBlock(pDecoder, FirstScale, Quant, &pPattern->All, Predict, pKeyCodes, pCodes, &RunBits, &LevelBits, pNewY, PitchY, pAboveY, CornerY, LeftY, pFirstCodesY,
                BlocksPerRow * 8, pFirstCodesUV, pNewU, pAboveU, &CornerU, LeftU, pNewV, pAboveV, &CornerV, LeftV);

            pPattern++;
            pAboveY += 16;
            pAboveU += 8;
            pAboveV += 8;
            pNewY += 16;
            pNewU += 8;
            pNewV += 8;
        }

        pNewY += PitchY * 15;
        pNewU += PitchUV * 7;
        pNewV += PitchUV * 7;
    }

    if (pDecoder->m_SmoothEdges)
        SmoothEdges(pDecoder->m_pNewY, pDecoder->m_pNewU, pDecoder->m_pNewV, Quant, BlocksPerRow, BlockRows);
}

/* Copies a block that is the same as in the frame before. MMX: most likely hand-written assembly in the original as well. */
void __stdcall CopyBlock(const BYTE *pOldY, const BYTE *pOldU, const BYTE *pOldV, BYTE *pNewY, BYTE *pNewU, BYTE *pNewV, DWORD PitchY, DWORD PitchUV)
{
    __asm {
        mov     eax, pNewY
        mov     ebx, eax
        add     ebx, 8
        mov     ecx, pOldY
        mov     edx, ecx
        add     edx, 8
        mov     esi, PitchY
        mov     edi, 16  /* luma: 16 lines of 16 pixels, in two halves */
    NextLineY:
        movq    mm0, [ecx]
        add     ecx, esi
        movq    [eax], mm0
        add     eax, esi
        movq    mm1, [edx]
        add     edx, esi
        movq    [ebx], mm1
        add     ebx, esi
        dec     edi
        jne     NextLineY
        mov     eax, pNewU
        mov     ebx, pNewV
        mov     ecx, pOldU
        mov     edx, pOldV
        mov     esi, PitchUV
        mov     edi, 8  /* the two chroma planes: 8 lines of 8 pixels each */
    NextLineUV:
        movq    mm0, [ecx]
        add     ecx, esi
        movq    [eax], mm0
        add     eax, esi
        movq    mm1, [edx]
        add     edx, esi
        movq    [ebx], mm1
        add     ebx, esi
        dec     edi
        jne     NextLineUV
        emms
    }
}

/* Copies 16 by 11 pixels out of a frame where some lie outside of it: there the last pixel or line is repeated. pSource: the first pixel of a line
   to copy; if some lie outside on the right, the first of the frame's last 16. Outside: how many pixels lie outside; Side: -1 on the left, 1 on the
   right, 0 none. Lines: how many lines are inside.
   MMX: most likely hand-written assembly in the original as well. */
void __stdcall CopyOverEdge(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int Outside, int Side, int Lines)
{
    __asm {
        mov     esi, pSource
        mov     edi, pDestination
        mov     ecx, PitchSource
        mov     edx, PitchDestination
        cmp     Side, 0
        je      Inside  /* the block lies inside, or only above or below */
        mov     ebx, Outside
        shl     ebx, 3
        movd    mm7, ebx  /* how many bits are outside */
        mov     eax, 64
        sub     eax, ebx
        movd    mm6, eax  /* 64 - that: a shift by 64 or more gives 0, also a negative number */
        mov     eax, ebx
        sub     eax, 64
        movd    mm5, eax  /* that - 64 */
        mov     eax, 128
        sub     eax, ebx
        movd    mm4, eax  /* 128 - that */
        mov     eax, Lines
        cmp     ebx, 64
        jle     AtMost8
        mov     ebx, 64
    AtMost8:
        neg     ebx
        add     ebx, 64
        cmp     Side, 0
        jl      OverLeft
    OverRight:
        movq    mm0, [esi]
        movq    mm1, [esi + 8]
        movq    mm2, mm1
        psrlq   mm2, 56  /* the last pixel of the line, eight times */
        movq    mm3, mm2
        psllq   mm3, 8
        por     mm2, mm3
        pshufw  mm2, mm2, 0
        psrlq   mm0, mm7
        movq    mm3, mm1
        psllq   mm3, mm6
        por     mm0, mm3
        movq    mm3, mm1
        psrlq   mm3, mm5
        por     mm0, mm3
        psrlq   mm1, mm7
        movq    mm3, mm2
        psllq   mm3, mm4
        por     mm0, mm3
        movd    mm3, ebx
        psllq   mm2, mm3
        por     mm1, mm2
        movq    [edi], mm0
        movq    [edi + 8], mm1
        add     esi, ecx
        add     edi, edx
        dec     eax
        jne     OverRight
        jmp     Rest
    OverLeft:
        movq    mm0, [esi]
        movq    mm1, [esi + 8]
        movq    mm2, mm0
        psllq   mm2, 56  /* the first pixel of the line, eight times */
        movq    mm3, mm2
        psrlq   mm3, 8
        por     mm2, mm3
        pshufw  mm2, mm2, 255
        psllq   mm1, mm7
        movq    mm3, mm0
        psrlq   mm3, mm6
        por     mm1, mm3
        movq    mm3, mm0
        psllq   mm3, mm5
        por     mm1, mm3
        psllq   mm0, mm7
        movq    mm3, mm2
        psrlq   mm3, mm4
        por     mm1, mm3
        movd    mm3, ebx
        psrlq   mm2, mm3
        por     mm0, mm2
        movq    [edi], mm0
        movq    [edi + 8], mm1
        add     esi, ecx
        add     edi, edx
        dec     eax
        jne     OverLeft
        jmp     Rest
    Inside:
        mov     eax, Lines
    NextLine:
        movq    mm0, [esi]
        movq    mm1, [esi + 8]
        movq    [edi], mm0
        movq    [edi + 8], mm1
        add     esi, ecx
        add     edi, edx
        dec     eax
        jne     NextLine
    Rest:
        mov     eax, 11  /* the lines that are missing: the last one again */
        sub     eax, Lines
    NextRest:
        je      Done
        movq    [edi], mm0
        movq    [edi + 8], mm1
        add     edi, edx
        dec     eax
        jmp     NextRest
    Done:
        emms
    }
}

/* Reads the numbers of one square. They come as pairs of `so many zeros, then this number`; pOrder says where the next place is.
   Returns what Transform8x8 wants to know, and only for that one it means something: a whole square is held column by column, its places 0 to 7 are the
   first column. Bit n is set if line n has a number behind its first one (at n + 8, n + 16 ...). */
DWORD __stdcall ReadSquare(XMVDecoder *pDecoder, DWORD Quant, const RUNLEVELCODES *pCodes, const BYTE *pOrder, short *pSquare, DWORD *pRunBits, DWORD *pLevelBits)
{
    DWORD Lines = 0;
    DWORD i, Code, Run, Last, Sign, Bit, Count;
    DWORD Place;
    int Level, Twice, Odd;

    Zero128(pSquare);

    Twice = Quant * 2;
    Odd = (Quant & 1) ? Quant : Quant - 1;

    i = 0;
    do {
        Code = ReadCode(&pDecoder->Bits, pCodes->pCodes);
        if (Code != pCodes->Escape) {
            Run = pCodes->pRun[Code];
            Level = pCodes->pLevel[Code];
            Last = Code >= pCodes->FirstLast;
            if (ReadOneBit(&pDecoder->Bits))
                Level = -Level;
        } else if (ReadOneBit(&pDecoder->Bits)) {           /* the level is greater than any that has a code with this run */
            Code = ReadCode(&pDecoder->Bits, pCodes->pCodes);
            Run = pCodes->pRun[Code];
            Level = pCodes->pLevel[Code];
            Last = Code >= pCodes->FirstLast;
            if (!Last)
                Level += pCodes->pMaxLevel[Run];
            else
                Level += pCodes->pMaxLevelLast[Run];
            if (ReadOneBit(&pDecoder->Bits))
                Level = -Level;
        } else if (ReadOneBit(&pDecoder->Bits)) {           /* the run is longer than any that has a code with this level */
            Code = ReadCode(&pDecoder->Bits, pCodes->pCodes);
            Run = pCodes->pRun[Code];
            Level = pCodes->pLevel[Code];
            Last = Code >= pCodes->FirstLast;
            if (!Last)
                Run += pCodes->pMaxRun[Level] + 1;
            else
                Run += pCodes->pMaxRunLast[Level] + 1;
            if (ReadOneBit(&pDecoder->Bits))
                Level = -Level;
        } else {                                            /* both are written as plain bits. How many bits each has is said once in a frame, at the
                                                               first such number */
            Last = ReadOneBit(&pDecoder->Bits);
            if (*pRunBits == 0) {
                if (Quant >= 8) {
                    for (Count = 0, Bit = 0; Count < 6; Count++) {
                        if (Bit)
                            break;
                        Bit = ReadOneBit(&pDecoder->Bits);
                    }
                    if (Bit)
                        *pLevelBits = Count + 1;
                    else
                        *pLevelBits = 8;
                } else {
                    *pLevelBits = ReadBits(&pDecoder->Bits, 3);
                    if (*pLevelBits == 0)
                        *pLevelBits = ReadOneBit(&pDecoder->Bits) + 8;
                }
                *pRunBits = ReadBits(&pDecoder->Bits, 2) + 3;
            }
            Run = ReadBits(&pDecoder->Bits, *pRunBits);
            Sign = ReadOneBit(&pDecoder->Bits);
            Level = ReadBits(&pDecoder->Bits, *pLevelBits);
            if (Sign)
                Level = -Level;
        }

        i += Run;
        if (i > 63)
            i = 63;
        Place = pOrder[i];
        if (Place > 7)
            Lines |= 1 << (Place & 7);
        if (Level > 0)
            pSquare[Place] = Level * Twice + Odd;
        else
            pSquare[Place] = Level * Twice - Odd;
        i++;
    } while (!Last);

    return Lines;
}

/* Makes one square from the frame before: takes the pixels from where they were and, if Coded, adds the differences that the film gives.
   X and Y: where the square stands, in pixels. Transform: TRANSFORM_...; with ChooseTransform the film says it for this square.
   Fine: the better filter, where Quarter adds a quarter of a pixel (MoveSquareFine). pCodes: the set of codes for the numbers. Width and Height: of
   the whole plane that pOld points to. */
void __stdcall DecodeMovedSquare(XMVDecoder *pDecoder, DWORD Quant, BOOL Coded, DWORD Transform, BOOL ChooseTransform, const MOTION *pMotion, BOOL Fine, BOOL Quarter,
    const RUNLEVELCODES *pCodes, int X, int Y, int Width, int Height, int Pitch, BYTE *pNew, const BYTE *pOld, DWORD *pRunBits, DWORD *pLevelBits)
{
    short Square[64];
    short Difference[64];
    BYTE Around[11 * 16];           /* the pixels that are needed, if some of them lie outside of the frame */
    int Left, Top, PastRight, PastBottom, PitchOld;
    int Step, Lines, Outside, Side;
    BYTE *pAround;
    const BYTE *pFirst;
    BOOL First, Second;

    /* the whole pixels; the halves are handed on as bit 0 of the motion */
    X = (pMotion->X + X * 2) >> 1;
    Y = (pMotion->Y + Y * 2) >> 1;

    /* 11 lines of 16 pixels are fetched: the filters look at one pixel more on the left and above, and two more on the right and below. PastRight and
       PastBottom: how far that reaches beyond the frame */
    Left = X - 1;
    Top = Y - 1;
    PastRight = Left - Width + 16;
    PastBottom = Top - Height + 11;

    if (Left >= 0 && Top >= 0 && PastRight <= 0 && PastBottom <= 0) {
        pOld += Y * Pitch + X;
        PitchOld = Pitch;
    } else {
        /* a square that lies wholly outside is held where it still touches the edge: there all lines or columns are the same anyway */
        if (Top < -10) {
            Top = -10;
        } else if (PastBottom > 10) {
            Top = Height - 1;
            PastBottom = 10;
        }
        if (Left < -15) {
            Left = -15;
        } else if (PastRight > 15) {
            Left = Width - 1;
            PastRight = 15;
        }

        /* The way through the lines. CopyOverEdge repeats the line that it copied last. So where lines above the frame are missing it goes from below
           upwards, and ends with the frame's first line */
        if (Top < 0) {
            Lines = Top + 11;
            Step = -1;
            pAround = Around + 10 * 16;
            pFirst = pOld + (Lines - 1) * Pitch;
        } else if (PastBottom > 0) {
            Lines = 11 - PastBottom;
            Step = 1;
            pAround = Around;
            pFirst = pOld + Top * Pitch;
        } else {
            Lines = 11;
            Step = 1;
            pAround = Around;
            pFirst = pOld + Top * Pitch;
        }

        if (Left < 0) {
            Outside = -Left;
            Side = -1;
        } else if (PastRight > 0) {
            pFirst += Left - PastRight;
            Outside = PastRight;
            Side = 1;
        } else {
            pFirst += Left;
            Outside = 0;
            Side = 0;
        }
        CopyOverEdge(pFirst, Step * Pitch, pAround, Step * 16, Outside, Side, Lines);

        pOld = Around + 16 + 1;
        PitchOld = 16;
    }

    if (Coded) {
        if (ChooseTransform)
            Transform = ReadZeroOneTwo(&pDecoder->Bits);

        if (Transform == TRANSFORM_8X8) {
            Transform8x8(Difference, Square, ReadSquare(pDecoder, Quant, pCodes, g_Order8x8, Square, pRunBits, pLevelBits));
        } else {
            Zero128(Difference);

            /* which halves have numbers: 0 only the second, 10 both, 11 only the first */
            First = 1;
            Second = 1;
            if (!ReadOneBit(&pDecoder->Bits))
                First = 0;
            else
                Second = !ReadOneBit(&pDecoder->Bits);

            if (Transform == TRANSFORM_8X4) {
                if (First) {
                    ReadSquare(pDecoder, Quant, pCodes, g_Order8x4, Square, pRunBits, pLevelBits);
                    Transform8x4(Difference, Square, 0);
                }
                if (Second) {
                    ReadSquare(pDecoder, Quant, pCodes, g_Order8x4, Square, pRunBits, pLevelBits);
                    Transform8x4(Difference, Square, 1);
                }
            } else {
                if (First) {
                    ReadSquare(pDecoder, Quant, pCodes, g_Order4x8, Square, pRunBits, pLevelBits);
                    Transform4x8(Difference, Square, 0);
                }
                if (Second) {
                    ReadSquare(pDecoder, Quant, pCodes, g_Order4x8, Square, pRunBits, pLevelBits);
                    Transform4x8(Difference, Square, 1);
                }
            }
        }

        if (Fine)
            MoveSquareFineAdd(pOld, PitchOld, pNew, Pitch, pMotion->X & 1, pMotion->Y & 1, Quarter, Difference);
        else if (pDecoder->m_RoundDown)
            MoveSquareRoundedAdd(pOld, PitchOld, pNew, Pitch, pMotion->X & 1, pMotion->Y & 1, Difference);
        else
            MoveSquareAdd(pOld, PitchOld, pNew, Pitch, pMotion->X & 1, pMotion->Y & 1, Difference);
    } else {
        if (Fine)
            MoveSquareFine(pOld, PitchOld, pNew, Pitch, pMotion->X & 1, pMotion->Y & 1, Quarter);
        else if (pDecoder->m_RoundDown)
            MoveSquareRounded(pOld, PitchOld, pNew, Pitch, pMotion->X & 1, pMotion->Y & 1);
        else
            MoveSquare(pOld, PitchOld, pNew, Pitch, pMotion->X & 1, pMotion->Y & 1);
    }
}

/* The middle one of three values. */
signed char __stdcall Median(signed char a, signed char b, signed char c)
{
    if (a > b) {
        if (b > c)
            return b;
        if (a > c)
            return c;
        return a;
    }
    if (a > c)
        return a;
    if (b > c)
        return c;
    return b;
}

/* Decodes a frame that is made from the one before (a predicted frame): reads its settings, then goes over the blocks. The old frame must be the one
   that was decoded just before. */
void __stdcall DecodeMovedPicture(XMVDecoder *pDecoder)
{
    int LeftY[16], LeftU[8], LeftV[8];
    int CornerY[2], CornerU, CornerV;
    BOOL Fine = 0;
    BOOL ChooseTransform = 0;
    DWORD Transform = 0;
    DWORD Code = 0;
    BOOL TakeAbove = 0;
    const RUNLEVELCODES *pCodes = 0;
    const RUNLEVELCODES *pKeyCodes = 0;
    const WORD *pPatternCodes = 0;
    DWORD BlocksPerRow = pDecoder->m_BlocksPerRow;
    DWORD BlockRows = pDecoder->m_BlockRows;
    DWORD RowsPerSlice = BlockRows / pDecoder->m_Slices;
    BYTE *pNewY = pDecoder->m_pNewY;
    BYTE *pNewU = pDecoder->m_pNewU;
    BYTE *pNewV = pDecoder->m_pNewV;
    BYTE *pOldY = pDecoder->m_pOldY;
    BYTE *pOldU = pDecoder->m_pOldU;
    BYTE *pOldV = pDecoder->m_pOldV;
    DWORD PitchY = BlocksPerRow * 16;
    DWORD PitchUV = BlocksPerRow * 8;
    DWORD Quant, FirstScale, First, RunBits, LevelBits, FirstBlock, i, x, y;
    DWORD Mode, Blocks, Bit, Set, MotionCode;
    DWORD j, k, n;                  /* n: the word that is being put together, or the first block of a row. The places on the stack say that both are
                                       one variable */
    DWORD Right, Down;              /* where one of the four luma squares stands in its block, each 0 or 1 (names ours) */
    DWORD *pSkipped;
    BOOL CodesPerBlock, FirstOfSlice, Skipped, Predict, Differs, ChoosePerSquare, Quarter;
    const WORD *pFirstCodesY, *pFirstCodesUV, *pMotionCodes;
    const BYTE *pMotionX, *pMotionY;
    MOTION *pMotion;
    MOTION Near, MotionUV;
    int *pAboveY, *pAboveU, *pAboveV;
    BYTE Pattern;
    int MoveX, MoveY, Move, Half;

    Quant = ReadBits(&pDecoder->Bits, 5);
    if (Quant <= 4)
        FirstScale = 8;
    else
        FirstScale = Quant / 2 + 6;

    memset(pDecoder->m_pRowAboveY, 0, BlocksPerRow * 16 * sizeof(int));
    memset(pDecoder->m_pRowAboveU, 0, BlocksPerRow * 8 * sizeof(int));
    memset(pDecoder->m_pRowAboveV, 0, BlocksPerRow * 8 * sizeof(int));

    RunBits = 0;
    LevelBits = 0;
    First = (FIRST_OF_GREY + FirstScale / 2) / FirstScale;

    for (i = 0; i < BlocksPerRow; i++) {
        pDecoder->m_pRowAboveY[i][0] = First;
        pDecoder->m_pRowAboveY[i][8] = First;
        pDecoder->m_pRowAboveU[i][0] = First;
        pDecoder->m_pRowAboveV[i][0] = First;
    }

    memset(pDecoder->m_pMotion + 1, 0, BlocksPerRow * sizeof(MOTION));

    /* one bit for each block: is it the same as in the frame before? */
    memset(pDecoder->m_pSkipped, 0, (BlockRows * BlocksPerRow + 31) * 4 / 32);
    Mode = ReadBits(&pDecoder->Bits, 2);
    pSkipped = pDecoder->m_pSkipped;
    if (Mode == SKIPS_BLOCK_BY_BLOCK) {     /* the bits stand there one after the other */
        Bit = 0;
        n = 0;
        for (Blocks = pDecoder->m_BlockRows * pDecoder->m_BlocksPerRow; Blocks != 0; Blocks--) {
            n |= ReadOneBit(&pDecoder->Bits) << Bit;
            if (Bit == 31) {
                *pSkipped++ = n;
                Bit = 0;
                n = 0;
            } else {
                Bit++;
            }
        }
        if (n)
            *pSkipped = n;
    } else if (Mode == SKIPS_BY_ROWS) {     /* row by row: a bit says that the whole row is the same */
        for (j = 0; j < pDecoder->m_BlockRows; j++) {
            n = pDecoder->m_BlocksPerRow * j;
            if (ReadOneBit(&pDecoder->Bits)) {
                for (k = 0; k < pDecoder->m_BlocksPerRow; k++)
                    pSkipped[(n + k) / 32] |= 1 << ((n + k) % 32);
            } else {
                for (k = 0; k < pDecoder->m_BlocksPerRow; k++)
                    pSkipped[(n + k) / 32] |= ReadOneBit(&pDecoder->Bits) << ((n + k) % 32);
            }
        }
    } else if (Mode == SKIPS_BY_COLUMNS) {  /* the same, column by column */
        for (j = 0; j < pDecoder->m_BlocksPerRow; j++) {
            if (ReadOneBit(&pDecoder->Bits)) {
                for (k = 0; k < pDecoder->m_BlockRows; k++) {
                    n = pDecoder->m_BlocksPerRow * k;
                    pSkipped[(n + j) / 32] |= 1 << ((n + j) % 32);
                }
            } else {
                for (k = 0; k < pDecoder->m_BlockRows; k++) {
                    n = pDecoder->m_BlocksPerRow * k;
                    pSkipped[(n + j) / 32] |= ReadOneBit(&pDecoder->Bits) << ((n + j) % 32);
                }
            }
        }
    }

    /* The set of codes for the patterns. The quantiser decides which one the shortest code stands for */
    Set = ReadZeroOneTwo(&pDecoder->Bits);
    if (Quant <= 10)
        Set = (Set + 2) % 3;
    else if (Quant <= 20)
        Set = (Set + 1) % 3;
    switch (Set) {
    case 0:
        pPatternCodes = g_PatternCodes0;
        break;
    case 1:
        pPatternCodes = g_PatternCodes1;
        break;
    case 2:
        pPatternCodes = g_PatternCodes2;
        break;
    }

    if (pDecoder->m_HasFinerMotion)
        Fine = ReadOneBit(&pDecoder->Bits);

    if (pDecoder->m_HasHalfTransforms) {
        ChooseTransform = !ReadOneBit(&pDecoder->Bits);
        if (!ChooseTransform)
            Transform = ReadZeroOneTwo(&pDecoder->Bits);
        else
            Transform = 0;
    }

    if (pDecoder->m_HasCodesPerBlock)
        CodesPerBlock = ReadOneBit(&pDecoder->Bits);
    else
        CodesPerBlock = 0;
    if (!CodesPerBlock) {
        Set = ReadZeroOneTwo(&pDecoder->Bits);
        pCodes = &g_Codes[Set];
        pKeyCodes = &g_KeyCodes[Set];
    }

    if (!ReadOneBit(&pDecoder->Bits)) {
        pFirstCodesY = g_FirstCodesY0;
        pFirstCodesUV = g_FirstCodesUV0;
    } else {
        pFirstCodesY = g_FirstCodesY1;
        pFirstCodesUV = g_FirstCodesUV1;
    }

    if (!ReadOneBit(&pDecoder->Bits)) {
        pMotionCodes = g_MotionCodes0;
        pMotionX = g_MotionX0;
        pMotionY = g_MotionY0;
    } else {
        pMotionCodes = g_MotionCodes1;
        pMotionX = g_MotionX1;
        pMotionY = g_MotionY1;
    }

    for (y = 0; y < BlockRows; y++) {
        FirstOfSlice = (y % RowsPerSlice) == 0;
        FirstBlock = y * BlocksPerRow;
        pMotion = pDecoder->m_pMotion + 1;
        pAboveY = pDecoder->m_pRowAboveY[0];
        pAboveU = pDecoder->m_pRowAboveU[0];
        pAboveV = pDecoder->m_pRowAboveV[0];

        CornerY[0] = First;
        CornerU = First;
        CornerV = First;
        memset(LeftY, 0, sizeof(LeftY));
        memset(LeftU, 0, sizeof(LeftU));
        memset(LeftV, 0, sizeof(LeftV));
        LeftY[0] = First;
        LeftY[8] = First;
        LeftU[0] = First;
        LeftV[0] = First;

        for (x = 0; x < BlocksPerRow; x++) {
            Skipped = pDecoder->m_pSkipped[(FirstBlock + x) / 32] & (1 << ((FirstBlock + x) % 32));
            if (Skipped) {
                CopyBlock(pOldY, pOldU, pOldV, pNewY, pNewU, pNewV, PitchY, PitchUV);
            } else {
                Code = ReadCode(&pDecoder->Bits, pPatternCodes);
                Pattern = (BYTE)(Code & ~MOVED);
                if (Code & MOVED) {
                    if (pDecoder->m_HasMotionChoice && x && !FirstOfSlice && !Fine)
                        Differs = max(abs(pMotion[-1].X - pMotion[0].X), abs(pMotion[-1].Y - pMotion[0].Y)) >= 8;
                    else
                        Differs = 0;
                    if (Differs)
                        TakeAbove = ReadOneBit(&pDecoder->Bits);

                    if (CodesPerBlock && Pattern) {
                        i = ReadZeroOneTwo(&pDecoder->Bits);
                        pCodes = &g_Codes[i];
                        pKeyCodes = &g_KeyCodes[i];
                    }

                    if (ChooseTransform && Pattern) {
                        ChoosePerSquare = ReadOneBit(&pDecoder->Bits);
                        if (!ChoosePerSquare)
                            Transform = ReadZeroOneTwo(&pDecoder->Bits);
                    } else {
                        ChoosePerSquare = 0;
                    }

                    /* The motion is written as the difference from what the neighbours let expect: the median of the left one, the one above and the
                       one above on the right; in the first row of a slice the left one alone, and where the film chose (TakeAbove) the one that it
                       named */
                    if (FirstOfSlice || (Differs && !TakeAbove)) {
                        Near = pMotion[-1];
                    } else if (Differs) {
                        Near = pMotion[0];
                    } else {
                        Near.X = Median(pMotion[-1].X, pMotion[0].X, pMotion[1].X);
                        Near.Y = Median(pMotion[-1].Y, pMotion[0].Y, pMotion[1].Y);
                    }

                    MotionCode = ReadCode(&pDecoder->Bits, pMotionCodes);
                    if (MotionCode == MOTION_ESCAPE) {
                        MoveX = (signed char)ReadBits(&pDecoder->Bits, 6);
                        MoveY = (signed char)ReadBits(&pDecoder->Bits, 6);
                    } else {
                        MoveX = pMotionX[MotionCode];
                        MoveY = pMotionY[MotionCode];
                    }
                    /* the tables hold the difference plus 32; a sum beyond 63 half pixels wraps around */
                    Move = Near.X + MoveX - 32;
                    if (Move > 63)
                        Move -= 64;
                    else if (Move < -63)
                        Move += 64;
                    pMotion->X = Move;
                    Move = Near.Y + MoveY - 32;
                    if (Move > 63)
                        Move -= 64;
                    else if (Move < -63)
                        Move += 64;
                    pMotion->Y = Move;

                    /* the chroma has half as many pixels in each direction, so its motion is half as long. What falls between two half pixels goes to
                       the odd one, which is a place between two pixels */
                    Half = pMotion->X / 2;
                    if (!(Half & 1))
                        Half = (((pMotion->X >> 7) << 1) + 1 + pMotion->X) / 2;
                    MotionUV.X = Half;
                    Half = pMotion->Y / 2;
                    if (!(Half & 1))
                        Half = (((pMotion->Y >> 7) << 1) + 1 + pMotion->Y) / 2;
                    MotionUV.Y = Half;

                    if (Fine && ((pMotion->X & 1) || (pMotion->Y & 1)))
                        Quarter = ReadOneBit(&pDecoder->Bits);
                    else
                        Quarter = 0;

                    for (i = 0; i < 4; i++) {
                        Down = i >> 1;
                        /* Stored as if Right were volatile: that is only for the compiler's choice and is our guess. In the program Right is stored
                           once, gets no register and is read from memory; with a plain store our compiler works with i & 1 in place of the variable. */
                        *(volatile DWORD *)&Right = i & 1;
                        DecodeMovedSquare(pDecoder, Quant, Pattern & PATTERN_LUMA(i), Transform, ChoosePerSquare, pMotion, Fine, Quarter, pCodes, (x * 2 + Right) * 8, (y * 2 + Down) * 8,
                            PitchY, BlockRows * 16, PitchY, pNewY + (Down * PitchY + Right) * 8, pDecoder->m_pOldY, &RunBits, &LevelBits);
                    }
                    DecodeMovedSquare(pDecoder, Quant, (Pattern >> 1) & 1, Transform, ChoosePerSquare, &MotionUV, 0, 0, pCodes, x * 8, y * 8,
                        PitchUV, BlockRows * 8, PitchUV, pNewU, pDecoder->m_pOldU, &RunBits, &LevelBits);
                    DecodeMovedSquare(pDecoder, Quant, Pattern & 1, Transform, ChoosePerSquare, &MotionUV, 0, 0, pCodes, x * 8, y * 8,
                        PitchUV, BlockRows * 8, PitchUV, pNewV, pDecoder->m_pOldV, &RunBits, &LevelBits);
                } else {
                    Predict = ReadOneBit(&pDecoder->Bits);
                    if (CodesPerBlock && Pattern) {
                        i = ReadZeroOneTwo(&pDecoder->Bits);
                        pCodes = &g_Codes[i];
                        pKeyCodes = &g_KeyCodes[i];
                    }
                    DecodeKeyBlock(pDecoder, FirstScale, Quant, &Pattern, Predict, pKeyCodes, pCodes, &RunBits, &LevelBits, pNewY, PitchY, pAboveY, CornerY, LeftY, pFirstCodesY,
                        PitchUV, pFirstCodesUV, pNewU, pAboveU, &CornerU, LeftU, pNewV, pAboveV, &CornerV, LeftV);
                }
            }

            /* a key block beside or below a moved or skipped one is predicted from grey */
            if (Skipped || (Code & MOVED)) {
                memset(LeftY, 0, sizeof(LeftY));
                memset(LeftU, 0, sizeof(LeftU));
                memset(LeftV, 0, sizeof(LeftV));
                CornerY[0] = pAboveY[8];
                CornerU = pAboveU[0];
                CornerV = pAboveV[0];
                LeftY[0] = First;
                LeftY[8] = First;
                LeftU[0] = First;
                LeftV[0] = First;
                memset(pAboveY + 1, 0, 15 * sizeof(int));
                pAboveY[0] = First;
                pAboveY[8] = First;
                memset(pAboveU + 1, 0, 7 * sizeof(int));
                pAboveU[0] = First;
                memset(pAboveV + 1, 0, 7 * sizeof(int));
                pAboveV[0] = First;
            }
            if (Skipped || !(Code & MOVED)) {       /* its neighbours see no motion here */
                pMotion->X = 0;
                pMotion->Y = 0;
            }

            pMotion++;
            pAboveY += 16;
            pAboveU += 8;
            pAboveV += 8;
            pNewY += 16;
            pOldY += 16;
            pNewU += 8;
            pNewV += 8;
            pOldU += 8;
            pOldV += 8;
        }

        pNewY += PitchY * 15;
        pNewU += PitchUV * 7;
        pNewV += PitchUV * 7;
        pOldY += PitchY * 15;
        pOldU += PitchUV * 7;
        pOldV += PitchUV * 7;
    }

    if (pDecoder->m_SmoothEdges)
        SmoothEdges(pDecoder->m_pNewY, pDecoder->m_pNewU, pDecoder->m_pNewV, Quant, BlocksPerRow, BlockRows);
}

/* Decodes the next frame, which begins at pDecoder->Bits, into m_pNewY, m_pNewU and m_pNewV. The first bit says whether it stands for itself (0) or
   is made from the frame in m_pOldY and the next two (1). A key picture has 7 bits behind the first that this decoder skips. */
void __stdcall DecodePicture(XMVDecoder *pDecoder)
{
    DWORD Quant;
    BOOL Other = 0;

    if (!ReadOneBit(&pDecoder->Bits)) {
        pDecoder->m_RoundDown = 0;
        SkipBits(&pDecoder->Bits, 7);
        Quant = ReadBits(&pDecoder->Bits, 5);
        if (pDecoder->m_HasOtherKeyPictures)
            Other = ReadOneBit(&pDecoder->Bits);
        if (!Other)
            DecodeKeyPicture(pDecoder, Quant);
        else
            DecodeOtherKeyPicture(pDecoder, Quant);
    } else {
        DecodeMovedPicture(pDecoder);
        pDecoder->m_RoundDown = !pDecoder->m_RoundDown;
    }
}
