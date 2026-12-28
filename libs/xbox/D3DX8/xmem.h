/* The Xbox's memory functions (in XAPILIB). In the public libraries that D3DX contains, Microsoft put them in place of malloc and free. */
#ifndef XMEM_H
#define XMEM_H

#include "segments.h"

extern "C" void *__stdcall XMemAlloc(unsigned long size, unsigned long attributes);
extern "C" void __stdcall XMemFree(void *address, unsigned long attributes);

/* The attributes for XMemAlloc: which part of the program asks (the lower 24 bits; nothing reads them), then 4: a 16-byte boundary, 2: ordinary
   cached memory. The bit 0x40000000, which only ZLIB_MEMORY has, asks for zeros. All three take memory from the heap. The fields are explained at
   XALLOC_ATTRIBUTES in XAPILIB/xmem.c. The names are ours. */
#define PNG_MEMORY   0x24810000
#define JPEG_MEMORY  0x24810000
#define ZLIB_MEMORY  0x64810000

#endif
