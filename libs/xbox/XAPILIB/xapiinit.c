/* What must be done before the game's main: the heap, the drives D:, T: and U:, the parental control, an update of the game, the drive Z:. Something wrong ends in the console's own menu, with a
   number that says why. XapiInitProcess, at the end of the file, does it all, once.
   A drive letter is only a second name in the kernel (\??\D:) for a device or a folder: D: is the disc, T: and U: are folders on the hard disk named after
   the number of the game, Z: is working memory on the hard disk (pathmisc.c).
   Written from the program. The names XapiInitProcess, XapiMapLetterToDirectory and XapiBootToDash are known from elsewhere; the others are ours. */
#include "xapip.h"
#include "launch.h"

extern unsigned int __cdecl strlen(const char *);
extern char *__cdecl strcpy(char *, const char *);
extern void *__cdecl memset(void *, int, unsigned int);
extern int __cdecl sprintf(char *, const char *, ...);
int __cdecl _snwprintf(WCHAR *, unsigned int, const WCHAR *, ...);
#pragma intrinsic(memset, strlen, strcpy)
#define CONSTANT_OBJECT_STRING(s)   { sizeof( s ) - sizeof( char ), sizeof( s ), s }
#define STATUS_SUCCESS ((NTSTATUS)0)
#define RtlZeroMemory(p, n) memset((p), 0, (n))

#include "xmeta.h"

/* The head of the program that runs */
typedef struct _XBE_CERTIFICATE {
    DWORD SizeOfCertificate;
    DWORD TimeDateStamp;
    DWORD TitleID;
    WCHAR TitleName[40];
    DWORD AlternateTitleIDs[16];
    DWORD AllowedMediaTypes;
    DWORD GameRegion;
    DWORD GameRatings;                               /* +a4 */
} XBE_CERTIFICATE;
#define XeCertificate() (*(XBE_CERTIFICATE **)0x10118)
#define XeInitFlags() (*(ULONG *)0x10124)
#define XINIT_MOUNT_UTILITY_DRIVE 1
#define XINIT_FORMAT_UTILITY_DRIVE 2
#define XINIT_DONT_SETUP_HARD_DISK 8                 /* the game wants neither T:, U: nor Z: */
#define XINIT_DONT_MODIFY_HARD_DISK 16
#define XeHeapReserve() (*(ULONG *)0x10134)
#define XeHeapCommit() (*(ULONG *)0x10138)
#define XDASH_TITLE_ID 0xFFFE0000                    /* the console's own menu */

#define XAPI_DATA_CLUSTER_SIZE 0x4000                /* our name: the disk's part for saved games and the games' data has clusters of 16 KB */

/* What the menu is told */
typedef struct _LD_LAUNCH_DASHBOARD {
    DWORD dwReason;
    DWORD dwContext;
    DWORD dwParameter1;
    DWORD dwParameter2;
    BYTE  Reserved[MAX_LAUNCH_DATA_SIZE - 16];
} LD_LAUNCH_DASHBOARD;
#define XLD_LAUNCH_DASHBOARD_ERROR 1
#define XLD_LAUNCH_DASHBOARD_MEMORY 2                /* the hard disk is full */
#define XLD_ERROR_INVALID_XBE 1
#define XLD_ERROR_INVALID_HARD_DISK 2
#define XLD_ERROR_XBE_PARENTAL_CONTROL 4
#define HalFatalErrorRebootRoutine 4
#define LDT_NONE (-1)
#define STATUS_DISK_FULL ((NTSTATUS)0xC000007FL)
#define STATUS_NOT_A_DIRECTORY ((NTSTATUS)0xC0000103L)
#define FILE_ATTRIBUTE_SYSTEM 4
#define READ_CONTROL 0x20000
#define FILE_ADD_FILE 2
#define FILE_ADD_SUBDIRECTORY 4
#define FILE_WRITE_EA 0x10

typedef struct _HAL_SHUTDOWN_REGISTRATION HAL_SHUTDOWN_REGISTRATION;
extern HAL_SHUTDOWN_REGISTRATION XapiShutdownRegistration;
NTKERNELAPI VOID NTAPI HalRegisterShutdownNotification(HAL_SHUTDOWN_REGISTRATION *, BOOLEAN);
NTKERNELAPI VOID NTAPI KeQuerySystemTime(LARGE_INTEGER *);
NTKERNELAPI VOID NTAPI MmFreeContiguousMemory(PVOID);
typedef struct _XBOX_HARDWARE_INFO { ULONG Flags; UCHAR Rest[4]; } XBOX_HARDWARE_INFO;
extern NTKERNELAPI XBOX_HARDWARE_INFO XboxHardwareInfo[];
#define XBOX_HW_FLAG_NO_DISC_DRIVE 8

typedef struct _RTL_HEAP_PARAMETERS { ULONG Length; ULONG Rest[11]; } RTL_HEAP_PARAMETERS;
#define HEAP_GROWABLE 2
extern HANDLE XapiProcessHeap;
PVOID NTAPI RtlCreateHeap(ULONG Flags, PVOID HeapBase, SIZE_T ReserveSize, SIZE_T CommitSize, PVOID Lock, RTL_HEAP_PARAMETERS *Parameters);

VOID WINAPI XapiInitAutoPowerDown(VOID);
NTSTATUS NTAPI XapiValidateDiskPartitionEx(POBJECT_STRING, ULONG);
BOOL WINAPI XMountUtilityDrive(BOOL fFormatClean);
DWORD WINAPI XGetParentalControlSetting(VOID);
DWORD WINAPI XapiLaunchTitleUpdate(VOID);
DWORD WINAPI XLaunchNewImageA(LPCSTR lpTitlePath, PLAUNCH_DATA pLaunchData);
HANDLE WINAPI XGetSectionHandleA(PCOSTR pSectionName);
LPVOID WINAPI XLoadSectionByHandle(HANDLE hSection);
BOOL WINAPI XFreeSectionByHandle(HANDLE hSection);
DWORD WINAPI XGetSectionSize(HANDLE hSection);

OBJECT_STRING DDrive        = CONSTANT_OBJECT_STRING("\\??\\D:");
OBJECT_STRING CdDevice      = CONSTANT_OBJECT_STRING("\\Device\\CdRom0");
OBJECT_STRING DataPartition = CONSTANT_OBJECT_STRING("\\Device\\Harddisk0\\partition1\\");
OBJECT_STRING TDrive        = CONSTANT_OBJECT_STRING("\\??\\T:");
OBJECT_STRING TitleData     = CONSTANT_OBJECT_STRING("\\Device\\Harddisk0\\partition1\\TDATA");
OBJECT_STRING UDrive        = CONSTANT_OBJECT_STRING("\\??\\U:");
OBJECT_STRING UserData      = CONSTANT_OBJECT_STRING("\\Device\\Harddisk0\\partition1\\UDATA");

/* Writes a part of the program into a file of the folder pszPath, if the file is not there or empty. The name is put behind the path for a moment */
NTSTATUS WINAPI XapiWriteSectionToFile(HANDLE hSection, PSTR pszPath, int cchPath, PCOSTR pszFile)
{
    NTSTATUS Status;
    OBJECT_ATTRIBUTES Obja;
    HANDLE hFile;
    OBJECT_STRING FileName;
    IO_STATUS_BLOCK IoStatusBlock;
    FILE_NETWORK_OPEN_INFORMATION FileInfo;
    PVOID pvSection;
    int cch = strlen(pszPath);

    lstrcpynA(pszPath + cch, pszFile, cchPath - cch);
    RtlInitObjectString(&FileName, pszPath);
    InitializeObjectAttributes(&Obja, &FileName, OBJ_CASE_INSENSITIVE, NULL, NULL);
    Status = NtCreateFile(&hFile, SYNCHRONIZE | GENERIC_WRITE, &Obja, &IoStatusBlock, NULL, FILE_ATTRIBUTE_SYSTEM, FILE_SHARE_READ, FILE_OPEN_IF,
                          FILE_SYNCHRONOUS_IO_NONALERT | FILE_WRITE_THROUGH);
    pszPath[cch] = 0;
    if (NT_SUCCESS(Status)) {
        Status = NtQueryInformationFile(hFile, &IoStatusBlock, &FileInfo, sizeof(FileInfo), FileNetworkOpenInformation);
        if (NT_SUCCESS(Status) && FileInfo.EndOfFile.LowPart == 0 && FileInfo.EndOfFile.HighPart == 0) {
            pvSection = XLoadSectionByHandle(hSection);
            if (pvSection) {
                Status = NtWriteFile(hFile, NULL, NULL, NULL, &IoStatusBlock, pvSection, XGetSectionSize(hSection), NULL);
                XFreeSectionByHandle(hSection);
            }
        }
        NtClose(hFile);
    } else if (Status == STATUS_OBJECT_NAME_COLLISION) {
        Status = STATUS_SUCCESS;
    }
    return Status;
}

/* Lets a drive letter stand for a folder below DirectoryName. If it is the game's own folder (pszTitleName is given), the name and the pictures that the console's menu shows are put into it.
   fCreate: make the folder if it is not there. fTouch: give it the time of now */
NTSTATUS WINAPI XapiMapLetterToDirectory(POBJECT_STRING DriveName, POBJECT_STRING DirectoryName, PCOSTR pszDirectory, BOOL fCreate, const WCHAR *pszTitleName, BOOL fTouch)
{
    NTSTATUS Status;
    OBJECT_ATTRIBUTES Obja;
    HANDLE hDirectory;
    IO_STATUS_BLOCK IoStatusBlock;
    OBJECT_STRING Directory;
    CHAR szPath[MAX_PATH];

    /* the folder above (TDATA, UDATA) is made if it is not there */
    InitializeObjectAttributes(&Obja, DirectoryName, OBJ_CASE_INSENSITIVE, NULL, NULL);
    Status = NtCreateFile(&hDirectory, SYNCHRONIZE | FILE_LIST_DIRECTORY, &Obja, &IoStatusBlock, NULL, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_OPEN_IF,
                          FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT);
    if (NT_SUCCESS(Status))
        NtClose(hDirectory);
    else if (Status == STATUS_NOT_A_DIRECTORY)
        Status = STATUS_SUCCESS;
    if (!NT_SUCCESS(Status))
        goto Done;

    /* the path of both, with one backslash between them */
    strcpy(szPath, DirectoryName->Buffer);
    if (szPath[DirectoryName->Length - 1] != '\\')
        szPath[DirectoryName->Length] = '\\';
    else
        DirectoryName->Length--;
    strcpy(&szPath[DirectoryName->Length + 1], pszDirectory);
    RtlInitObjectString(&Directory, szPath);
    InitializeObjectAttributes(&Obja, &Directory, OBJ_CASE_INSENSITIVE, NULL, NULL);
    Status = NtCreateFile(&hDirectory, SYNCHRONIZE | READ_CONTROL | FILE_WRITE_ATTRIBUTES | FILE_WRITE_EA | FILE_ADD_SUBDIRECTORY | FILE_ADD_FILE | FILE_LIST_DIRECTORY,
                          &Obja, &IoStatusBlock, NULL, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE, fCreate ? FILE_OPEN_IF : FILE_OPEN,
                          FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT);
    if (!NT_SUCCESS(Status))
        goto Done;

    if (fTouch) {
        FILE_BASIC_INFORMATION BasicInfo;

        RtlZeroMemory(&BasicInfo, sizeof(BasicInfo));
        KeQuerySystemTime(&BasicInfo.LastWriteTime);
        NtSetInformationFile(hDirectory, &IoStatusBlock, &BasicInfo, sizeof(BasicInfo), FileBasicInformation);
    }

    /* What the menu shows of the game: TitleMeta.xbx has its name as text, from a part of the program or put together here from the certificate;
       TitleImage.xbx and SaveImage.xbx are the pictures for the game and for its saved games. Files that are there and not empty stay as they are */
    if (pszTitleName) {
        HANDLE hTitleInfo = XGetSectionHandleA("$$XTINFO");
        HANDLE hTitleImage = XGetSectionHandleA("$$XTIMAGE");
        HANDLE hSaveImage = XGetSectionHandleA("$$XSIMAGE");

        if (hTitleInfo != INVALID_HANDLE_VALUE || *pszTitleName) {
            HANDLE hFile;
            OBJECT_STRING FileName;
            FILE_NETWORK_OPEN_INFORMATION FileInfo;
            WCHAR wszText[142];
            int cch = strlen(szPath);

            lstrcpynA(szPath + cch, g_cszTitleMetaFileName, sizeof(szPath) - cch);
            RtlInitObjectString(&FileName, szPath);
            InitializeObjectAttributes(&Obja, &FileName, OBJ_CASE_INSENSITIVE, NULL, NULL);
            Status = NtCreateFile(&hFile, SYNCHRONIZE | GENERIC_WRITE, &Obja, &IoStatusBlock, NULL, FILE_ATTRIBUTE_SYSTEM, FILE_SHARE_READ, FILE_OPEN_IF,
                                  FILE_SYNCHRONOUS_IO_NONALERT | FILE_WRITE_THROUGH);
            szPath[cch] = 0;
            if (NT_SUCCESS(Status)) {
                Status = NtQueryInformationFile(hFile, &IoStatusBlock, &FileInfo, sizeof(FileInfo), FileNetworkOpenInformation);
                if (NT_SUCCESS(Status) && FileInfo.EndOfFile.LowPart == 0 && FileInfo.EndOfFile.HighPart == 0) {
                    PVOID pvSection;

                    if (hTitleInfo != INVALID_HANDLE_VALUE && (pvSection = XLoadSectionByHandle(hTitleInfo)) != NULL) {
                        Status = NtWriteFile(hFile, NULL, NULL, NULL, &IoStatusBlock, pvSection, XGetSectionSize(hTitleInfo), NULL);
                        XFreeSectionByHandle(hTitleInfo);
                    } else {
                        cch = _snwprintf(wszText, ARRAYSIZE(wszText), L"%lc%ls%lc%ls%ls", g_chUnicodeSignature, g_cszTitleNameTag, g_chEqual, pszTitleName, g_cszCRLF);
                        cch *= sizeof(WCHAR);
                        Status = NtWriteFile(hFile, NULL, NULL, NULL, &IoStatusBlock, wszText, cch, NULL);
                    }
                }
                NtClose(hFile);
            } else if (Status == STATUS_OBJECT_NAME_COLLISION) {
                Status = STATUS_SUCCESS;
            }
        }
        if (NT_SUCCESS(Status) && hTitleImage != INVALID_HANDLE_VALUE)
            Status = XapiWriteSectionToFile(hTitleImage, szPath, sizeof(szPath), g_cszTitleImageFileName);
        if (NT_SUCCESS(Status) && hSaveImage != INVALID_HANDLE_VALUE)
            Status = XapiWriteSectionToFile(hSaveImage, szPath, sizeof(szPath), g_cszSaveImageFileName);
    }

    NtClose(hDirectory);
    if (NT_SUCCESS(Status))
        Status = IoCreateSymbolicLink(DriveName, &Directory);
Done:
    return Status;
}

/* T: is the game's folder for its own data, U: the one for saved games */
NTSTATUS WINAPI XapiMapTitleDrives(DWORD dwTitleId, const WCHAR *pszTitleName)
{
    NTSTATUS Status;
    CHAR szDirectory[12];

    sprintf(szDirectory, "%08lx", dwTitleId);
    Status = XapiMapLetterToDirectory(&TDrive, &TitleData, szDirectory, TRUE, NULL, FALSE);
    if (NT_SUCCESS(Status))
        Status = XapiMapLetterToDirectory(&UDrive, &UserData, szDirectory, TRUE, pszTitleName, FALSE);
    return Status;
}

/* Leaves the game for the console's own menu, which gets the reason (XLD_). Does not return, unless the restart cannot be prepared */
VOID WINAPI XapiBootToDash(DWORD dwReason, DWORD dwParameter1, DWORD dwParameter2)
{
    LD_LAUNCH_DASHBOARD LaunchData;

    if (XeCertificate()->TitleID != XDASH_TITLE_ID) {
        RtlZeroMemory(&LaunchData, sizeof(LaunchData));
        LaunchData.dwReason = dwReason;
        LaunchData.dwContext = 0;
        LaunchData.dwParameter1 = dwParameter1;
        LaunchData.dwParameter2 = dwParameter2;
        XLaunchNewImageA(NULL, (PLAUNCH_DATA)&LaunchData);
    } else {
        HalReturnToFirmware(HalFatalErrorRebootRoutine);         /* it is the menu itself that cannot go on */
    }
}

NTSTATUS WINAPI XapiValidateDiskPartition(POBJECT_STRING PartitionName)
{
    return XapiValidateDiskPartitionEx(PartitionName, XAPI_DATA_CLUSTER_SIZE);
}

/* "if (dwReason)" at the end is what puts the call of XapiBootToDash behind the first error, as in the program. The two questions before XapiMapTitleDrives must stand apart: the compiler makes one
   test of them, but only after it has given out the registers */
VOID WINAPI XapiInitProcess(VOID)
{
    RTL_HEAP_PARAMETERS HeapParameters;
    NTSTATUS Status;
    PLAUNCH_DATA_PAGE pPage = NULL;
    DWORD dwReason = 0;
    DWORD dwParameter1;
    DWORD dwParameter2 = 0;

    HalRegisterShutdownNotification(&XapiShutdownRegistration, TRUE);
    XapiInitAutoPowerDown();

    RtlZeroMemory(&HeapParameters, sizeof(HeapParameters));
    HeapParameters.Length = sizeof(HeapParameters);
    XapiProcessHeap = RtlCreateHeap(HEAP_GROWABLE, NULL, XeHeapReserve(), XeHeapCommit(), NULL, &HeapParameters);
    if (!XapiProcessHeap) {
        dwReason = XLD_LAUNCH_DASHBOARD_ERROR;
        dwParameter1 = XLD_ERROR_INVALID_XBE;
        goto BootToDash;
    }

    if (!(XeInitFlags() & XINIT_DONT_SETUP_HARD_DISK)) {
        Status = XapiValidateDiskPartition(&DataPartition);
        if (!NT_SUCCESS(Status)) {
            dwReason = XLD_LAUNCH_DASHBOARD_ERROR;
            dwParameter1 = XLD_ERROR_INVALID_HARD_DISK;
            goto BootToDash;
        }
    }

    if (!(XboxHardwareInfo->Flags & XBOX_HW_FLAG_NO_DISC_DRIVE)) {
        Status = IoCreateSymbolicLink(&DDrive, &CdDevice);
        if (!NT_SUCCESS(Status) && Status != STATUS_OBJECT_NAME_COLLISION) {
            dwReason = XLD_LAUNCH_DASHBOARD_ERROR;
            dwParameter1 = XLD_ERROR_INVALID_XBE;
            goto BootToDash;
        }
    }

    if (!(XeInitFlags() & XINIT_DONT_SETUP_HARD_DISK) && !(XeInitFlags() & XINIT_DONT_MODIFY_HARD_DISK)) {
        Status = XapiMapTitleDrives(XeCertificate()->TitleID, XeCertificate()->TitleName);
        if (!NT_SUCCESS(Status)) {
            if (Status == STATUS_DISK_FULL) {
                dwReason = XLD_LAUNCH_DASHBOARD_MEMORY;
                dwParameter1 = 'T';                              /* which drive, and most likely how much room is wanted */
                dwParameter2 = 16;
            } else {
                dwReason = XLD_LAUNCH_DASHBOARD_ERROR;
                dwParameter1 = XLD_ERROR_INVALID_HARD_DISK;
            }
            goto BootToDash;
        }
    }

    if (!(XeInitFlags() & XINIT_DONT_SETUP_HARD_DISK) && (XeInitFlags() & XINIT_MOUNT_UTILITY_DRIVE)) {
        if (!XMountUtilityDrive(XeInitFlags() & XINIT_FORMAT_UTILITY_DRIVE))
            XapiBootToDash(XLD_LAUNCH_DASHBOARD_ERROR, XLD_ERROR_INVALID_HARD_DISK, 0);
    }

    /* a game whose rating has a lower number than the owner has chosen may not run; 0, or no setting, forbids none */
    {
        DWORD dwRating = XeCertificate()->GameRatings;

        if (dwRating < XGetParentalControlSetting()) {
            dwReason = XLD_LAUNCH_DASHBOARD_ERROR;
            dwParameter1 = XLD_ERROR_XBE_PARENTAL_CONTROL;
            dwParameter2 = dwRating;
            goto BootToDash;
        }
    }

    /* The program before us may have left a note (launchx.c): then the kind of its data stands there */
    if (LaunchDataPage && *LaunchDataPage) {
        BYTE *pb;

        pPage = *LaunchDataPage;
        pb = pPage->Origin;
        if (((LAUNCH_ORIGIN_HEADER *)pb)->wFlags & LAUNCH_ORIGIN_VALID)
            pPage->Header.dwLaunchDataType = *(DWORD *)(pb + sizeof(LAUNCH_ORIGIN_HEADER));
    }
    XapiLaunchTitleUpdate();                                     /* does not come back if it starts an update */
    if (pPage && pPage->Header.dwLaunchDataType == LDT_NONE) {
        *LaunchDataPage = NULL;
        MmFreeContiguousMemory(pPage);
    }

BootToDash:
    if (dwReason)
        XapiBootToDash(dwReason, dwParameter1, dwParameter2);
}
