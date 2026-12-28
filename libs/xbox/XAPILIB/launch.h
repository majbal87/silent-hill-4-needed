/* What the two files that start other programs share (launch.c, launchx.c). The names are those of the reference unless a comment says that one is ours. */
#define PAGE_SIZE 0x1000
#define MAX_LAUNCH_PATH 520
#define MAX_LAUNCH_DATA_SIZE 3072

/* Four kilobytes of memory that the kernel keeps through a restart (MmPersistContiguousMemory): the program that ends writes down which one is to start, and
   data for it. LaunchDataPage of the kernel leads to it, or is 0.
   dwLaunchDataType says what the data are: LDT_NONE (-1) none, LDT_LAUNCH_DASHBOARD (1) for the console's own menu */
typedef struct _LAUNCH_DATA { BYTE Data[MAX_LAUNCH_DATA_SIZE]; } LAUNCH_DATA, *PLAUNCH_DATA;
typedef struct _LAUNCH_DATA_HEADER {
    DWORD dwLaunchDataType;
    DWORD dwTitleId;
    CHAR  szLaunchPath[MAX_LAUNCH_PATH];            /* what the drive D: is to be, a semicolon, and the program's path on it; or one full path. Empty: the menu */
    DWORD dwFlags;
} LAUNCH_DATA_HEADER;

/* The empty part of the page tells the program that is started where it came from (our names): this head, then the kind of its launch data (4 bytes), then two texts, one behind the other:
   what its drive D: was, and the file on it */
typedef struct _LAUNCH_ORIGIN_HEADER {
    WORD wFlags;
    WORD cchDevice;                                 /* length of the first text with its zero */
} LAUNCH_ORIGIN_HEADER;
#define LAUNCH_ORIGIN_VALID 1

typedef struct _LAUNCH_DATA_PAGE {
    LAUNCH_DATA_HEADER Header;
    BYTE Origin[PAGE_SIZE - sizeof(LAUNCH_DATA_HEADER) - MAX_LAUNCH_DATA_SIZE];      /* +214 */
    LAUNCH_DATA LaunchData;                         /* +400 */
} LAUNCH_DATA_PAGE, *PLAUNCH_DATA_PAGE;

#include "dm.h"

NTKERNELAPI PVOID NTAPI MmAllocateContiguousMemory(ULONG);
NTKERNELAPI void NTAPI MmPersistContiguousMemory(PVOID, ULONG, BOOLEAN);
NTKERNELAPI __declspec(noreturn) void NTAPI HalReturnToFirmware(ULONG);
extern NTKERNELAPI PLAUNCH_DATA_PAGE LaunchDataPage[];

char * NTAPI lstrcpynA(char *, const char *, int);
NTSTATUS WINAPI XWriteTitleInfoNoReboot(PCOSTR, PCOSTR, BOOL, DWORD, DWORD, PLAUNCH_DATA);
DWORD WINAPI XWriteTitleInfoAndRebootA(LPCSTR, LPCSTR, DWORD, DWORD, PLAUNCH_DATA);
DWORD WINAPI XapiLaunchNewImage(LPCSTR, PLAUNCH_DATA, DWORD, DWORD);      /* our name */
