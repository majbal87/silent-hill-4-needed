/* Two repairs of the kernel that runs under the game, done before anything else. (1) Old versions of the kernel (builds 3944, 4034, 4039, 4817 and 4818) have one wrong bit in an instruction, that bit is set right. (2) The segment for
   code reaches from now on only to the first page of the kernel's part for its own start, so that nothing behind that can run. Written from the program. The names of the functions are ours; those of the structures are the common ones of Windows. */
#include "xapip.h"
#include "dm.h"

typedef struct _XBOX_KRNL_VERSION { USHORT Major, Minor, Build, Qfe; } XBOX_KRNL_VERSION;
typedef struct _XBOX_HARDWARE_INFO { ULONG Flags; UCHAR Rest[4]; } XBOX_HARDWARE_INFO;
extern NTKERNELAPI XBOX_KRNL_VERSION XboxKrnlVersion[];
extern NTKERNELAPI XBOX_HARDWARE_INFO XboxHardwareInfo[];
#define XBOX_HW_FLAG_DEVKIT_KERNEL 2
NTKERNELAPI ULONG NTAPI MmQueryAddressProtect(PVOID);
NTKERNELAPI VOID NTAPI MmSetAddressProtect(PVOID, ULONG, ULONG);

/* The kernel in memory: a program file of Windows */
#define XBOX_KRNL_BASE 0x80010000
typedef struct _IMAGE_NT_HEADERS {
    ULONG Signature;
    USHORT Machine;
    USHORT NumberOfSections;                         /* +6 */
    ULONG TimeDateStamp, PointerToSymbolTable, NumberOfSymbols;
    USHORT SizeOfOptionalHeader;                     /* +14 */
    USHORT Characteristics;
    UCHAR OptionalHeader[1];                         /* +18 */
} IMAGE_NT_HEADERS;
typedef struct _IMAGE_SECTION_HEADER {
    UCHAR Name[8];
    ULONG VirtualSize;
    ULONG VirtualAddress;                            /* +c */
    ULONG Rest[6];
} IMAGE_SECTION_HEADER;
#define KRNL_NT_HEADERS() ((IMAGE_NT_HEADERS *)(XBOX_KRNL_BASE + *(ULONG *)(XBOX_KRNL_BASE + 0x3c)))

#define HIWORD(l) ((USHORT)((ULONG)(l) >> 16))

/* An entry of the processor's table of segments */
typedef union _KGDTENTRY {
    struct {
        USHORT LimitLow;
        USHORT BaseLow;
        ULONG BaseMid : 8;
        ULONG Type : 5;
        ULONG Dpl : 2;
        ULONG Pres : 1;
        ULONG LimitHi : 4;
        ULONG Sys : 1;
        ULONG Reserved_0 : 1;
        ULONG Default_Big : 1;
        ULONG Granularity : 1;
        ULONG BaseHi : 8;
    };
    ULARGE_INTEGER Both;
} KGDTENTRY;

ULARGE_INTEGER XapiOldCodeSegment;                   /* shutdown.c puts it back */
ULARGE_INTEGER NTAPI XapiSwapCodeSegment(ULARGE_INTEGER Entry);

/* The second repair. If the kernel's last part is the one for its own start ("INIT"), the segment for code ends from now on with the first page of that (the
   page that Limit names still belongs to the segment) */
VOID NTAPI XapiLimitCodeSegment(VOID)
{
    IMAGE_NT_HEADERS *pHeaders = KRNL_NT_HEADERS();
    IMAGE_SECTION_HEADER *pLast = (IMAGE_SECTION_HEADER *)(pHeaders->OptionalHeader + pHeaders->SizeOfOptionalHeader) + pHeaders->NumberOfSections - 1;

    if (*(ULONG *)pLast->Name == 'TINI') {
        KGDTENTRY Entry;
        ULONG Limit = (XBOX_KRNL_BASE + pLast->VirtualAddress) >> 12;

        Entry.BaseLow = 0;
        Entry.BaseMid = 0;
        Entry.Type = 0x1b;                           /* code, may be read */
        Entry.Dpl = 0;
        Entry.Pres = 1;
        Entry.LimitHi = HIWORD(Limit);
        Entry.Sys = 0;
        Entry.Reserved_0 = 0;
        Entry.Default_Big = 1;
        Entry.Granularity = 1;                       /* counted in pages */
        Entry.BaseHi = 0;
        Entry.LimitLow = (USHORT)Limit;
        XapiOldCodeSegment = XapiSwapCodeSegment(Entry.Both);
    }
}

void __cdecl _disable(void);                         /* functions that the compiler has built in */
void __cdecl _enable(void);
#pragma intrinsic(_disable, _enable)

#define OLD_INSTRUCTION 0x20c5048d                   /* lea eax, [eax*8 + 20h] (its first four bytes) */
#define NEW_INSTRUCTION 0x28c5048d                   /* lea eax, [eax*8 + 28h] */

/* Both repairs. The place of the instruction is known for five builds of the kernel, for the console in the shops and (but for 4034) for that of the
   developers. What stands there is compared first: if it is right already, or something else, it stays as it is. The second repair is left out if a debugger
   is there */
VOID NTAPI XapiPatchKernel(VOID)
{
    BOOLEAN fRetail = !(XboxHardwareInfo->Flags & XBOX_HW_FLAG_DEVKIT_KERNEL);
    ULONG *pInstruction;

    switch (XboxKrnlVersion->Build) {
    case 3944:
        pInstruction = (ULONG *)(fRetail ? 0x8002abba : 0x80039749);
        break;
    case 4034:
        pInstruction = (ULONG *)(fRetail ? 0x8002ab88 : 0);
        break;
    case 4039:
        pInstruction = (ULONG *)(fRetail ? 0x8002ab98 : 0x800398cd);
        break;
    case 4817:
    case 4818:
        pInstruction = (ULONG *)(fRetail ? 0x800299a0 : 0x8003838f);
        break;
    default:
        pInstruction = NULL;
    }

    if (pInstruction && *pInstruction == OLD_INSTRUCTION) {
        ULONG Protect = MmQueryAddressProtect(pInstruction);

        MmSetAddressProtect(pInstruction, 4, PAGE_READWRITE);
        _disable();                                  /* cli: no interrupt while the instruction is changed */
        *pInstruction = NEW_INSTRUCTION;
        _enable();
        MmSetAddressProtect(pInstruction, 4, Protect);
    }
    if (!DmGetCurrentDmi())
        XapiLimitCodeSegment();
}
