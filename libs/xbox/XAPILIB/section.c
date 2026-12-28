/* The parts of the program file that are loaded only when they are wanted. A handle is the address of the part's entry in the head of the program. Written from the program; the functions' names are
   those of the open table of the numbers in .XTLID (libs/README.md, "Names"), XGetSectionHandleA after the others. */
#include "xapip.h"

typedef struct _XBE_SECTION {
    ULONG Flags;
    PVOID VirtualAddress;
    ULONG VirtualSize;                               /* +8 */
    ULONG PointerToRawData, SizeOfRawData;
    PCOSTR SectionName;                              /* +14 */
    BYTE after[0x20];
} XBE_SECTION, *PXBE_SECTION;
#define XBE_NUMBER_OF_SECTIONS (*(ULONG *)0x1011c)
#define XBE_SECTION_HEADERS (*(PXBE_SECTION *)0x10120)
#define ERROR_NOT_FOUND 1168

NTKERNELAPI NTSTATUS NTAPI XeLoadSection(PXBE_SECTION);
NTKERNELAPI NTSTATUS NTAPI XeUnloadSection(PXBE_SECTION);
NTKERNELAPI BOOLEAN NTAPI RtlEqualString(POBJECT_STRING, POBJECT_STRING, BOOLEAN);

/* Looks a part up by its name, large and small letters alike. INVALID_HANDLE_VALUE if there is none. The handle need not be closed */
HANDLE WINAPI XGetSectionHandleA(PCOSTR pSectionName)
{
    OBJECT_STRING Wanted, Name;
    PXBE_SECTION pSection, pEnd;

    RtlInitObjectString(&Wanted, pSectionName);
    pSection = XBE_SECTION_HEADERS;
    pEnd = pSection + XBE_NUMBER_OF_SECTIONS;
    for (; pSection < pEnd; pSection++) {
        RtlInitObjectString(&Name, pSection->SectionName);
        if (RtlEqualString(&Wanted, &Name, TRUE))
            return pSection;
    }
    SetLastError(ERROR_NOT_FOUND);
    return INVALID_HANDLE_VALUE;
}

/* Reads the part from the disc, if it is not in memory yet, and returns its address, which is fixed. Each call needs an XFreeSectionByHandle */
LPVOID WINAPI XLoadSectionByHandle(HANDLE hSection)
{
    PXBE_SECTION pSection = hSection;
    NTSTATUS Status = XeLoadSection(pSection);

    if (!NT_SUCCESS(Status)) {
        XapiSetLastNTError(Status);
        return NULL;
    }
    return pSection->VirtualAddress;
}

BOOL WINAPI XFreeSectionByHandle(HANDLE hSection)
{
    NTSTATUS Status = XeUnloadSection(hSection);

    if (!NT_SUCCESS(Status)) {
        XapiSetLastNTError(Status);
        return FALSE;
    }
    return TRUE;
}

DWORD WINAPI XGetSectionSize(HANDLE hSection)
{
    return ((PXBE_SECTION)hSection)->VirtualSize;
}
