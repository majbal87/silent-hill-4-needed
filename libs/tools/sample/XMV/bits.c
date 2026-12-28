/* Reads the film's data bit by bit. The names are ours. */
typedef unsigned long DWORD;

typedef struct {
    DWORD Current;      /* the 32 bits being read */
    int BitsLeft;       /* how many of them were not read yet */
    DWORD *pNext;
} BITSTREAM;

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
