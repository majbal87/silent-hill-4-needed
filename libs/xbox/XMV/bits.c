/* Reads the film's data bit by bit. The names are ours. The bits come from 32-bit words, each from the highest bit down; Bits.Current holds the word
   being read, and pNext points to the one behind it. ReadBits and SkipBits also go on over the end of a word. Nobody checks whether the data has an
   end. */
#include "bits.h"

#define ALL_BITS 0xffffffff

DWORD __fastcall ReadOneBit(BITSTREAM *pBits)
{
    if (pBits->BitsLeft) {
        pBits->BitsLeft--;
        return (pBits->Current >> pBits->BitsLeft) & 1;
    }
    pBits->Current = *pBits->pNext++;
    pBits->BitsLeft = 31;
    return pBits->Current >> 31;
}

/* One of three values: 0 is written as 0, 1 as 10, 2 as 11. */
DWORD __stdcall ReadZeroOneTwo(BITSTREAM *pBits)
{
    if (ReadOneBit(pBits))
        return ReadOneBit(pBits) + 1;
    else
        return 0;
}

/* The next Count bits as a number, the first one highest. Count: 1 to 32. */
DWORD __stdcall ReadBits(BITSTREAM *pBits, DWORD Count)
{
    DWORD BitsLeft = pBits->BitsLeft;
    DWORD First;

    if (Count <= BitsLeft) {
        BitsLeft -= Count;
        pBits->BitsLeft = BitsLeft;
        return (pBits->Current >> BitsLeft) & (ALL_BITS >> (32 - Count));
    }

    /* What is left of this word, then the rest from the next one. This processor takes a shift by 32 for a shift by 0, so the first part is made 0 by
       hand if nothing was left */
    First = (pBits->Current & (ALL_BITS >> (32 - BitsLeft))) * (BitsLeft != 0);
    BitsLeft = Count - BitsLeft;        /* from here on: how many are still missing */
    pBits->Current = *pBits->pNext++;
    pBits->BitsLeft = 32 - BitsLeft;
    return (First << BitsLeft) | (pBits->Current >> (32 - BitsLeft));
}

void __fastcall SkipBits(BITSTREAM *pBits, DWORD Count)
{
    DWORD BitsLeft = pBits->BitsLeft;

    if (Count > BitsLeft) {
        Count -= BitsLeft;
        pBits->pNext += Count / 32;
        pBits->Current = *pBits->pNext++;
        BitsLeft = 32;
        Count %= 32;
    }
    pBits->BitsLeft = BitsLeft - Count;
}

/* Reads one code and gives its value. A decode table begins with the number of bits to look at; behind it stands one cell for each pattern of these
   bits: the length of the code in the lowest 4 bits, its value above. Length 0: the code is longer, and the value is the way from this cell to a
   smaller table of the same form for the bits that follow. The first number of such a smaller table holds in its upper bits how many bits were read
   before it.
   Most likely hand-written assembly in the original as well: it keeps two values in cl and ch and leaves a value on the stack over a loop, which the
   compiler never does. */
__declspec(naked) DWORD __fastcall ReadCode(BITSTREAM *pBits, const WORD *pTable)
{
    __asm {
        push ebx
        push esi
        push edi
        mov esi, edx
        push ecx
        mov edi, [ecx]BITSTREAM.pNext
        mov ebx, [ecx]BITSTREAM.BitsLeft
        mov edx, [ecx]BITSTREAM.Current
        movzx ecx, word ptr [esi]
    NextTable:
        and ecx, 15
        mov ch, cl
        test ebx, ebx
        jg HaveBits
        mov edx, [edi]
        add edi, 4
        add ebx, 32
    HaveBits:
        cmp bl, cl
        jl OverTheBorder
        neg cl
        add cl, bl
        mov eax, edx
        shr eax, cl
        jmp Look
    OverTheBorder:                  /* the bits stand in two words: 16 of this one, 16 of the next */
        mov eax, edx
        shl eax, 16
        mov ax, word ptr [edi + 2]
        neg cl
        add cl, bl
        add cl, 16
        shr eax, cl
    Look:
        mov cl, 32
        sub cl, ch
        shl eax, cl
        shr eax, cl
        inc eax
        shl eax, 1
        add esi, eax
        movzx eax, word ptr [esi]
        mov ecx, eax
        sar eax, 4
        and ecx, 15
        jne Found
        shl eax, 1
        add esi, eax
        movzx ecx, word ptr [esi]
        mov eax, ecx
        sar eax, 4
        sub ebx, eax
        jmp NextTable
    Found:
        sub ebx, ecx
        pop ecx
        jg Done
        mov edx, [edi]
        add edi, 4
        add ebx, 32
    Done:
        mov [ecx]BITSTREAM.pNext, edi
        mov [ecx]BITSTREAM.BitsLeft, ebx
        mov [ecx]BITSTREAM.Current, edx
        pop edi
        pop esi
        pop ebx
        ret
    }
}
