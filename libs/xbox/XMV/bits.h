/* The film's data, read bit by bit (bits.c), and the plain types of this library. The names are ours, but for DWORD and the other types of Windows. */
#pragma once
#include "segments.h"
typedef unsigned long DWORD;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef __int64 LONGLONG;
typedef int BOOL;

typedef struct {
    DWORD Current;      /* the 32 bits being read */
    DWORD BitsLeft;     /* how many of them were not read yet */
    DWORD *pNext;
} BITSTREAM;

DWORD __fastcall ReadOneBit(BITSTREAM *pBits);
DWORD __stdcall ReadZeroOneTwo(BITSTREAM *pBits);
DWORD __stdcall ReadBits(BITSTREAM *pBits, DWORD Count);
void __fastcall SkipBits(BITSTREAM *pBits, DWORD Count);
DWORD __fastcall ReadCode(BITSTREAM *pBits, const WORD *pTable);

/* the C runtime's; with /Oi the compiler writes them in place */
int __cdecl abs(int n);
void *__cdecl memset(void *pWhere, int Value, unsigned int Bytes);
void *__cdecl memcpy(void *pTo, const void *pFrom, unsigned int Bytes);
