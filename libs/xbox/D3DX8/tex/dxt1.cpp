/* dxt1.cpp: makes and reads the blocks of the compressed format DXT1. Written from the program's bytes. The name of the file is ours, and so are the
 * names in it. That these two were a file of their own is a guess: they stand in the program in front of the functions they call, and in one file our
 * compiler always writes the called ones first. Their bytes are the same either way. */
#include "cd3dximage.h"
#include "dxtn.h"

/* A pixel with less than half of the alpha becomes clear. pColor is changed when there is one */
void EncodeDXT1(DXTCOLOR *pColor, DXTBLOCK *pBlock)
{
    LONG *pl = (LONG *) pColor;         /* as numbers with a sign: below 0 means that the highest bit of the alpha is set */
    int i;

    for (i = 0; i < 16; i++)
        if (pl[i] >= 0)
            break;
    if (i == 16) {
        EncodeOpaque(pColor, pBlock);
        return;
    }

    /* a colour that no solid pixel has; the clear pixels get it */
    LONG lKey = 0;

    for (;;) {
        for (i = 0; i < 16; i++)
            if (pl[i] < 0 && (pl[i] & 0xffffff) == lKey)
                break;
        if (i == 16)
            break;
        lKey++;
    }
    for (i = 0; i < 16; i++)
        if (pl[i] >= 0)
            pl[i] = lKey;

    EncodeColors(pColor, pBlock, DXTCOLOR(lKey), DXTCOLOR(lKey));
}

void DecodeDXT1(const DXTBLOCK *pBlock, DXTCOLOR *pColor)
{
    DecodeColors(pBlock, pColor);
    for (int i = 0; i < 16; i++)
        if (!(((DWORD *) pColor)[i] & 0xff000000))         /* a clear pixel: its colour is made black too */
            ((DWORD *) pColor)[i] = 0;
}
