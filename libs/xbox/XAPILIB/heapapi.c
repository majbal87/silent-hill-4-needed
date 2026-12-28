/* The names of Windows for the program's one heap. (LocalFree is in localfree.c.) Written from the program. */
#include "xapip.h"

HANDLE XapiProcessHeap;
PVOID NTAPI RtlAllocateHeap(PVOID HeapHandle, ULONG Flags, SIZE_T Size);
BOOLEAN NTAPI RtlFreeHeap(PVOID HeapHandle, ULONG Flags, PVOID BaseAddress);
#define LMEM_ZEROINIT 0x40
#define HEAP_ZERO_MEMORY 8

BOOL WINAPI HeapFree(HANDLE hHeap, DWORD dwFlags, LPVOID lpMem)
{
    return RtlFreeHeap(hHeap, dwFlags, lpMem);
}

HANDLE WINAPI GetProcessHeap(VOID)
{
    return XapiProcessHeap;
}

/* Of the flags only "filled with zeros" counts. What Windows can do with memory that moves does not exist here */
HANDLE WINAPI LocalAlloc(UINT uFlags, SIZE_T uBytes)
{
    return RtlAllocateHeap(XapiProcessHeap, uFlags & LMEM_ZEROINIT ? HEAP_ZERO_MEMORY : 0, uBytes);
}
