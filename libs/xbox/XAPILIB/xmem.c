/* The one place where all libraries ask for memory: a number says who asks and what for, and whether it is a piece of the heap or memory in one piece for the chips. Written from the program;
   the names of the fields are ours. */
#include "xapip.h"

extern void *__cdecl memset(void *, int, unsigned int);
#pragma intrinsic(memset)

typedef union _XALLOC_ATTRIBUTES {
    struct {
        DWORD dwObject : 24;                         /* who asks and what for; nothing here reads it */
        DWORD dwAlignment : 4;                       /* a power of two; 0 means 4096 */
        DWORD dwProtection : 2;                      /* the place in the table below */
        DWORD fZero : 1;
        DWORD fPhysical : 1;                         /* in one piece */
    };
    DWORD dwAttributes;
} XALLOC_ATTRIBUTES;
#define XALLOC_ALIGNMENT_4K 12
#define XALLOC_ALIGNMENT_IN_LOW_16M 1                /* no alignment, but an order: below 16 MB */
#define XPHYSICAL_ANYWHERE 0xffffffff                /* our name */
#define LMEM_ZEROINIT 0x40

#define PAGE_READONLY 2
#define PAGE_NOCACHE 0x200
#define PAGE_WRITECOMBINE 0x400
static DWORD XapiProtections[4] = { PAGE_READONLY, PAGE_READWRITE | PAGE_NOCACHE, PAGE_READWRITE, PAGE_READWRITE | PAGE_WRITECOMBINE };

LPVOID WINAPI XPhysicalAlloc(SIZE_T dwSize, ULONG_PTR ulPhysicalAddress, ULONG_PTR ulAlignment, DWORD flProtect);
LPVOID WINAPI XPhysicalAllocEx(SIZE_T dwSize, ULONG_PTR ulLowestAddress, ULONG_PTR ulHighestAddress, ULONG_PTR ulAlignment, DWORD flProtect);
void WINAPI XPhysicalFree(LPVOID lpAddress);
HANDLE WINAPI LocalAlloc(UINT uFlags, SIZE_T uBytes);
HANDLE WINAPI LocalFree(HANDLE hMem);

/* Returns NULL if there is not enough. For memory out of the heap only fZero counts; alignment and protection are for memory in one piece.
   The number 0x24830000, which several files of this library use, is read so: heap, readable and writable, alignment 16, asked for by 0x830000 */
LPVOID WINAPI XMemAlloc(SIZE_T dwSize, XALLOC_ATTRIBUTES Attributes)
{
    LPVOID p;

    if (Attributes.fPhysical) {
        if (Attributes.dwAlignment == 0)
            Attributes.dwAlignment = XALLOC_ALIGNMENT_4K;
        if (Attributes.dwAlignment == XALLOC_ALIGNMENT_IN_LOW_16M)
            p = XPhysicalAllocEx(dwSize, 0, 16 * 1024 * 1024 - 1, 4096, XapiProtections[Attributes.dwProtection]);
        else
            p = XPhysicalAlloc(dwSize, XPHYSICAL_ANYWHERE, 1 << Attributes.dwAlignment, XapiProtections[Attributes.dwProtection]);
        if (p && Attributes.fZero)
            memset(p, 0, dwSize);
    } else {
        p = LocalAlloc(Attributes.fZero ? LMEM_ZEROINIT : 0, dwSize);
    }
    return p;
}

/* The attributes must be those with which the memory was asked for: they say where it goes back to */
void WINAPI XMemFree(PVOID pAddress, XALLOC_ATTRIBUTES Attributes)
{
    if (Attributes.fPhysical)
        XPhysicalFree(pAddress);
    else
        LocalFree(pAddress);
}
