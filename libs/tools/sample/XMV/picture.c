/* Two helpers for the squares of 8 by 8 points. The names are ours. */

/* Adds one value to the 64 differences of a square and writes them as points. MMX: hand-written assembly in the original too, the compiler does not make such code from C. */
void __stdcall AddDCToBlock(int dc, short *pSource, unsigned char *pDestination, int Pitch)
{
    __asm {
        mov ecx, 8
        movd mm1, dc
        punpcklwd mm1, mm1
        punpcklwd mm1, mm1
        mov eax, Pitch
        mov edx, pDestination
        mov ebx, pSource
    NextLine:
        movq mm2, [ebx]
        paddw mm2, mm1
        movq mm3, [ebx + 8]
        paddw mm3, mm1
        packuswb mm2, mm3
        movq [edx], mm2
        add edx, eax
        add ebx, 16
        dec ecx
        jne NextLine
        emms
    }
}

/* Do eight values in a row differ by less than the limit? */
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
