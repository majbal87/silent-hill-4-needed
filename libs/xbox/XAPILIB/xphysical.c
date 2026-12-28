/* Memory in one piece for the graphics and sound chips. (Not in the reference; written from the program.) */
#include "xapip.h"

#define MAXULONG_PTR 0xffffffff

NTKERNELAPI PVOID NTAPI MmAllocateContiguousMemoryEx(SIZE_T, ULONG_PTR, ULONG_PTR, ULONG, ULONG);
NTKERNELAPI void NTAPI MmFreeContiguousMemory(PVOID);

/* ulPhysicalAddress: where it must lie, or -1 for anywhere; the alignment counts only then. Returns the address for the program, or NULL */
LPVOID WINAPI XPhysicalAlloc(SIZE_T dwSize, ULONG_PTR ulPhysicalAddress, ULONG_PTR ulAlignment, DWORD flProtect)
{
    ULONG_PTR LowestAddress, HighestAddress;
    PVOID p;

    if (ulPhysicalAddress != MAXULONG_PTR) {
        ulAlignment = 0;
        LowestAddress = ulPhysicalAddress;
        HighestAddress = dwSize + ulPhysicalAddress - 1;
    } else {
        LowestAddress = 0;
        HighestAddress = MAXULONG_PTR;
    }
    p = MmAllocateContiguousMemoryEx(dwSize, LowestAddress, HighestAddress, ulAlignment, flProtect);
    if (!p)
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return p;
}

/* The same, somewhere between two physical addresses */
LPVOID WINAPI XPhysicalAllocEx(SIZE_T dwSize, ULONG_PTR ulLowestAddress, ULONG_PTR ulHighestAddress, ULONG_PTR ulAlignment, DWORD flProtect)
{
    PVOID p = MmAllocateContiguousMemoryEx(dwSize, ulLowestAddress, ulHighestAddress, ulAlignment, flProtect);

    if (!p)
        SetLastError(ERROR_NOT_ENOUGH_MEMORY);
    return p;
}

void WINAPI XPhysicalFree(LPVOID lpAddress)
{
    MmFreeContiguousMemory(lpAddress);
}
