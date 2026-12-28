/* Starting a program with a note where it came from, and looking for an update of the game on the hard disk (T:\$U\...) before the game itself runs.
   An update is a second program with the game's own name in the folder $U of the game's data, beside a signed contentmeta.xbx that lists the versions of the
   game that it replaces. At its start every game looks for one (XapiLaunchTitleUpdate) and, if it fits, starts it in its place. The update finds the drive
   D: moved to the hard disk; from the note (LAUNCH_ORIGIN_HEADER, launch.h) it learns where the first program was, and sets D: back.
   The older version of the library that the reference has knows nothing of this: all of it is written from the program, and the names of the functions, of their arguments and of the two structures
   are ours. */
#include "xapip.h"

extern unsigned int __cdecl strlen(const char *);
extern void *__cdecl memset(void *, int, unsigned int);
extern void *__cdecl memcpy(void *, const void *, unsigned int);
extern int __cdecl memcmp(const void *, const void *, unsigned int);
extern char *__cdecl strcpy(char *, const char *);
extern char *__cdecl strncpy(char *, const char *, unsigned int);
extern int __cdecl _strnicmp(const char *, const char *, unsigned int);
extern int __cdecl _snprintf(char *, unsigned int, const char *, ...);
#pragma intrinsic(memset, memcpy, memcmp, strlen, strcpy)

#define ARRAYSIZE(a) (sizeof(a) / sizeof(a[0]))
#define LDT_NONE (-1)
#define LDT_LAUNCH_DASHBOARD 1
#define HalQuickRebootRoutine 2
#define DMTELL_REBOOT 2
#define ERROR_INVALID_DATA 13
#define ERROR_INSUFFICIENT_BUFFER 122
#define S_OK 0
#define FAILED(hr) ((LONG)(hr) < 0)
#define SUCCEEDED(hr) ((LONG)(hr) >= 0)
#define HRESULT_FROM_WIN32(x) ((LONG)(x) <= 0 ? ((LONG)(x)) : ((LONG)(((x) & 0x0000FFFF) | 0x80070000)))
#define MAX_LAUNCH_DEVICE_PATH 360
#define LAUNCH_FROM_UTILITY_DRIVE 2                 /* flag of XapiLaunchNewImage: y:\... is allowed. Our name; no source of this program sets it */

#include "launch.h"

/* The certificate of a program (sizes as in the Xbox program itself) */
typedef struct _XBE_CERTIFICATE {
    DWORD SizeOfCertificate;
    DWORD TimeDateStamp;
    DWORD TitleID;
    WCHAR TitleName[40];
    DWORD AlternateTitleIDs[16];
    DWORD AllowedMediaTypes;
    DWORD GameRegion;
    DWORD GameRatings;
    DWORD DiskNumber;
    DWORD Version;                                  /* +ac */
    BYTE  Keys[0x120];                              /* +b0 */
    BYTE  New[0x1c];                                /* later programs have more; it is not read here */
} XBE_CERTIFICATE;
#define XBE_CERTIFICATE_SIZE 0x1d0
#define XeCertificate() (*(XBE_CERTIFICATE **)0x10118)
#define XDASH_TITLE_ID 0xFFFE0000                   /* our name: the console's own menu */

typedef struct _XBE_HEADER {
    BYTE  before[0x104];
    DWORD BaseAddress;                              /* +104 */
    BYTE  between[0x10];
    DWORD Certificate;                              /* +118, an address in memory */
    BYTE  after[0x5c];
    BYTE  New[0xc];                                 /* the same here */
} XBE_HEADER;
#define XBE_HEADER_SIZE 0x178

/* The head of contentmeta.xbx, which says to which game a download belongs */
typedef struct _CONTENT_META_HEADER {
    BYTE  Signature[20];
    DWORD Magic;                                    /* 'XCSF' */
    DWORD HeaderSize;
    DWORD Type;
    DWORD Flags;                                    /* +20 */
    BYTE  between[0x10];
    DWORD VersionsOffset;                           /* +34: the list of versions of the game that the update is for */
    DWORD VersionsSize;
    BYTE  VersionsHash[20];                         /* +3c */
    BYTE  after[0x38];
} CONTENT_META_HEADER;
#define CONTENT_META_HAS_VERSIONS 1

typedef struct _CONTENT_VERSIONS { DWORD Count; DWORD Versions[16]; } CONTENT_VERSIONS;

BOOL WINAPI XapiReadContentMetaHeader(HANDLE hFile, DWORD dwTitleId, BOOL fVerify, CONTENT_META_HEADER *pHeader);
NTSTATUS NTAPI ExQueryNonVolatileSetting(ULONG, PULONG, PVOID, ULONG, PULONG);
void NTAPI XcSHAInit(PVOID);
void NTAPI XcSHAUpdate(PVOID, PVOID, ULONG);
void NTAPI XcSHAFinal(PVOID, PVOID);
#define XC_DIGEST_LEN 20
#define XC_SHA_CONTEXT_SIZE 0x74
HANDLE WINAPI CreateFileA(PCOSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
BOOL WINAPI ReadFile(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
DWORD WINAPI SetFilePointer(HANDLE, LONG, PLONG, DWORD);
BOOL WINAPI CloseHandle(HANDLE);
NTKERNELAPI NTSTATUS NTAPI NtOpenSymbolicLinkObject(HANDLE *, POBJECT_ATTRIBUTES);
NTKERNELAPI NTSTATUS NTAPI NtQuerySymbolicLinkObject(HANDLE, POBJECT_STRING, PULONG);
extern NTKERNELAPI OBJECT_STRING XeImageFileName[];
extern OBJECT_STRING DDrive;                        /* \??\D: */

static char g_szUtilityLaunchDevice[] = "\\Device\\Harddisk0\\Partition2\\";
static char g_szUpdateDeviceFormat[]  = "\\Device\\Harddisk0\\Partition1\\TDATA\\%08x\\$u\\%s";
static OBJECT_STRING YDrive            = { 6, 7, "\\??\\Y:" };                    /* 0x32e860, ours; nothing in the program uses it */

/* The full path of a file of the update. *pcchPath: in the room, out the length with the zero */
BOOL WINAPI XapiFormatUpdatePath(LPCSTR pszFile, LPSTR pszPath, DWORD *pcchPath)
{
    int cch = _snprintf(pszPath, *pcchPath, "t:\\$u\\%s", pszFile);

    if (cch < 0) {
        *pcchPath = strlen(pszFile) + sizeof("t:\\$u\\");
        SetLastError(ERROR_INSUFFICIENT_BUFFER);
        return FALSE;
    }
    *pcchPath = cch + 1;
    return TRUE;
}

/* Reads the certificate out of a program file */
LONG WINAPI XapiReadCertificate(LPCSTR pszPath, XBE_CERTIFICATE *pCertificate)
{
    LONG hr = S_OK;
    XBE_HEADER Header;
    DWORD dw;
    HANDLE hFile = CreateFileA(pszPath, GENERIC_READ, 0, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, NULL);

    if (hFile != INVALID_HANDLE_VALUE && ReadFile(hFile, &Header, XBE_HEADER_SIZE, &dw, NULL)) {
        if (dw == XBE_HEADER_SIZE && Header.Certificate >= Header.BaseAddress) {
            dw = Header.Certificate - Header.BaseAddress;
            if (!SetFilePointer(hFile, dw, NULL, FILE_BEGIN) || !ReadFile(hFile, pCertificate, XBE_CERTIFICATE_SIZE, &dw, NULL))
                goto Error;
            if (dw == XBE_CERTIFICATE_SIZE)
                goto Done;
        }
        SetLastError(ERROR_INVALID_DATA);
    }
Error:
    hr = HRESULT_FROM_WIN32(GetLastError());
Done:
    if (hFile != INVALID_HANDLE_VALUE)
        CloseHandle(hFile);
    return hr;
}

/* Where this program came from, if the one that started it wrote it down, and the data it left */
BOOL WINAPI XapiGetLaunchOrigin(LPSTR *ppszDevice, DWORD *pdwLaunchDataType, PLAUNCH_DATA pLaunchData)
{
    BOOL fRet = FALSE;
    PLAUNCH_DATA_PAGE pPage;

    *pdwLaunchDataType = LDT_NONE;
    *ppszDevice = NULL;
    if (LaunchDataPage && *LaunchDataPage) {
        BYTE *pb;

        pPage = *LaunchDataPage;
        pb = pPage->Origin;
        if (((LAUNCH_ORIGIN_HEADER *)pb)->wFlags & LAUNCH_ORIGIN_VALID) {
            pb += sizeof(LAUNCH_ORIGIN_HEADER);
            *pdwLaunchDataType = *(DWORD *)pb;
            pb += sizeof(DWORD);
            *ppszDevice = (LPSTR)pb;
            fRet = TRUE;
        } else {
            *pdwLaunchDataType = pPage->Header.dwLaunchDataType;
        }
    }
    if (*pdwLaunchDataType != LDT_NONE)
        memcpy(pLaunchData, &pPage->LaunchData, sizeof(*pLaunchData));
    return fRet;
}

/* What the drive D: stands for: the disc, or a folder on the hard disk. If the kernel does not say, the disc */
void WINAPI XapiGetDDrivePath(LPSTR pszPath, DWORD cchPath)
{
    OBJECT_ATTRIBUTES Obja;
    HANDLE hLink;
    NTSTATUS Status;
    OBJECT_STRING Target;
    CHAR szTarget[MAX_PATH * 2];

    *pszPath = 0;
    InitializeObjectAttributes(&Obja, &DDrive, OBJ_CASE_INSENSITIVE, NULL, NULL);
    Status = NtOpenSymbolicLinkObject(&hLink, &Obja);
    if (NT_SUCCESS(Status)) {
        Target.Length = 0;
        Target.MaximumLength = sizeof(szTarget);
        Target.Buffer = szTarget;
        Status = NtQuerySymbolicLinkObject(hLink, &Target, NULL);
        NtClose(hLink);
    }
    if (NT_SUCCESS(Status))
        lstrcpynA(pszPath, szTarget, cchPath < (DWORD)Target.Length + 1 ? cchPath : Target.Length + 1);
    else
        lstrcpynA(pszPath, "\\Device\\Cdrom0", cchPath);
}

/* Writes down for the next program where it came from; if there is not enough room for it, nothing. The kind of the data moves into the note, because in the
   page's head LDT_NONE becomes 0 here: XapiInitProcess of the next program puts it back */
void WINAPI XapiSetLaunchOrigin(LPCSTR pszDevice, LPCSTR pszFile)
{
    PLAUNCH_DATA_PAGE pPage = *LaunchDataPage;
    DWORD cchDevice = strlen(pszDevice) + 1;

    if (cchDevice + strlen(pszFile) + sizeof(LAUNCH_ORIGIN_HEADER) + sizeof(DWORD) < sizeof(pPage->Origin)) {
        BYTE *pb = pPage->Origin;

        *(WORD *)pb = LAUNCH_ORIGIN_VALID;
        pb += sizeof(WORD);
        *(WORD *)pb = (WORD)cchDevice;
        pb += sizeof(WORD);
        *(DWORD *)pb = pPage->Header.dwLaunchDataType;
        pb += sizeof(DWORD);
        if (pPage->Header.dwLaunchDataType == LDT_NONE)
            pPage->Header.dwLaunchDataType = 0;
        strcpy((LPSTR)pb, pszDevice);
        strcpy((LPSTR)pb + cchDevice, pszFile);
    }
}

/* Is there an update for this version of the game? S_OK if pszFile exists in it and belongs to the game */
LONG WINAPI XapiCheckTitleUpdate(LPCSTR pszFile, DWORD dwTitleId, DWORD dwVersion, DWORD dwReserved)
{
    HANDLE hFile = INVALID_HANDLE_VALUE;
    LONG hr;
    DWORD dw = MAX_PATH;
    DWORD i;
    CHAR szPath[MAX_PATH];
    CONTENT_META_HEADER Header;
    CONTENT_VERSIONS Versions;
    OVERLAPPED Overlapped;
    BYTE ShaContext[XC_SHA_CONTEXT_SIZE];
    BYTE Digest[XC_DIGEST_LEN];
    XBE_CERTIFICATE Certificate;

    if (!XapiFormatUpdatePath("contentmeta.xbx", szPath, &dw))
        goto Bad;
    hFile = CreateFileA(szPath, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (hFile == INVALID_HANDLE_VALUE)
        goto Bad;
    if (!XapiReadContentMetaHeader(hFile, dwTitleId, TRUE, &Header) || !(Header.Flags & CONTENT_META_HAS_VERSIONS))
        goto Bad;

    memset(&Overlapped, 0, sizeof(Overlapped));
    Overlapped.Offset = Header.VersionsOffset;
    if (Header.VersionsSize != sizeof(Versions))
        goto Bad;
    if (!ReadFile(hFile, &Versions, sizeof(Versions), &dw, &Overlapped) || dw != sizeof(Versions))
        goto Bad;
    XcSHAInit(ShaContext);
    XcSHAUpdate(ShaContext, &Versions, sizeof(Versions));
    XcSHAFinal(ShaContext, Digest);
    if (memcmp(Digest, Header.VersionsHash, sizeof(Digest)) != 0)
        goto Bad;
    if (Versions.Count > ARRAYSIZE(Versions.Versions))
        goto Bad;
    for (i = 0; i < Versions.Count; i++) {
        if (Versions.Versions[i] == dwVersion)
            break;
    }
    if (i == Versions.Count)
        goto Bad;

    dw = MAX_PATH;
    if (!XapiFormatUpdatePath(pszFile, szPath, &dw)) {
        hr = HRESULT_FROM_WIN32(GetLastError());
        goto Bad;
    }
    hr = XapiReadCertificate(szPath, &Certificate);
    if (SUCCEEDED(hr) && Certificate.TitleID == dwTitleId)
        goto Done;
Bad:
    hr = HRESULT_FROM_WIN32(ERROR_INVALID_DATA);
Done:
    if (hFile != INVALID_HANDLE_VALUE)
        CloseHandle(hFile);
    return hr;
}

#define IS_LETTER(c, upper) ((c) == (upper) || (c) == (upper) + 'a' - 'A')

/* Starts a program: from the disc (d:\...), from the update (t:\$u\...) or, with LAUNCH_FROM_UTILITY_DRIVE, from the utility drive (y:\...). NULL is the
   console's own menu. Comes back only if it fails: any other path is ERROR_INVALID_PARAMETER */
DWORD WINAPI XapiLaunchNewImage(LPCSTR lpTitlePath, PLAUNCH_DATA pLaunchData, DWORD dwFlags, DWORD dwLaunchDataType)
{
    DWORD dwTitleId;
    BOOL fDevicePath;
    BOOL fFromDisc;
    LPCSTR pszPath;
    LPCSTR pszDevice;
    NTSTATUS Status;
    CHAR szPath[MAX_LAUNCH_DEVICE_PATH];
    CHAR szDDrivePath[MAX_LAUNCH_DEVICE_PATH];

    if (NULL == lpTitlePath) {
        return XWriteTitleInfoAndRebootA(NULL,
                                         NULL,
                                         (NULL != pLaunchData) ? LDT_LAUNCH_DASHBOARD : LDT_NONE,
                                         XeCertificate()->TitleID,
                                         pLaunchData);
    }

    dwTitleId = XeCertificate()->TitleID;
    fFromDisc = FALSE;
    fDevicePath = TRUE;
    XapiGetDDrivePath(szDDrivePath, sizeof(szDDrivePath));

    if (IS_LETTER(lpTitlePath[0], 'D') && lpTitlePath[1] == ':' && lpTitlePath[2] == '\\') {
        pszPath = lpTitlePath + 3;
        lpTitlePath = pszPath;
        pszDevice = szDDrivePath;
        fFromDisc = TRUE;
    } else {
        int cch;

        if (IS_LETTER(lpTitlePath[0], 'T') && lpTitlePath[1] == ':' && lpTitlePath[2] == '\\' && lpTitlePath[3] == '$' &&
            IS_LETTER(lpTitlePath[4], 'U') && lpTitlePath[5] == '\\') {
            lpTitlePath += 6;
            cch = _snprintf(szPath, sizeof(szPath), g_szUpdateDeviceFormat, dwTitleId, lpTitlePath);
        } else if ((dwFlags & LAUNCH_FROM_UTILITY_DRIVE) && IS_LETTER(lpTitlePath[0], 'Y') && lpTitlePath[1] == ':' && lpTitlePath[2] == '\\') {
            lpTitlePath += 3;
            cch = _snprintf(szPath, sizeof(szPath), "%s%s", g_szUtilityLaunchDevice, lpTitlePath);
        } else {
            return ERROR_INVALID_PARAMETER;
        }
        if (cch < 0)
            return ERROR_INVALID_PARAMETER;
        pszDevice = NULL;
        pszPath = szPath;
        fDevicePath = FALSE;
    }

    Status = XWriteTitleInfoNoReboot(pszPath, pszDevice, fDevicePath, pLaunchData ? dwLaunchDataType : LDT_NONE, dwTitleId, pLaunchData);
    if (!fFromDisc || pLaunchData)
        XapiSetLaunchOrigin(szDDrivePath, lpTitlePath);
    if (NT_SUCCESS(Status)) {
        DmTell(DMTELL_REBOOT, NULL);
        HalReturnToFirmware(HalQuickRebootRoutine);
    }
    return RtlNtStatusToDosError(Status);
}

/* Called at the start of every game: if there is an update of the file that runs, that one is started in its place */
DWORD WINAPI XapiLaunchTitleUpdate(void)
{
    DWORD dwTitleId = XeCertificate()->TitleID;
    BOOL fOrigin;
    LPSTR pszDevice;
    DWORD dwLaunchDataType;
    DWORD cchDevice;
    OBJECT_STRING Device;
    CHAR szFile[MAX_LAUNCH_DEVICE_PATH];
    CHAR szPath[MAX_LAUNCH_DEVICE_PATH];
    CHAR szDDrivePath[MAX_LAUNCH_DEVICE_PATH];
    LAUNCH_DATA LaunchData;

    if (dwTitleId == XDASH_TITLE_ID)
        return 0;

    fOrigin = XapiGetLaunchOrigin(&pszDevice, &dwLaunchDataType, &LaunchData);
    if (!fOrigin) {
        XapiGetDDrivePath(szDDrivePath, sizeof(szDDrivePath));
        pszDevice = szDDrivePath;
    }

    /* The file that runs, seen from D:. Its counterpart in the update has the same name */
    cchDevice = strlen(pszDevice);
    if (XeImageFileName->Length > cchDevice && _strnicmp(XeImageFileName->Buffer, pszDevice, cchDevice) == 0) {
        cchDevice++;
        strncpy(szFile, XeImageFileName->Buffer + cchDevice, XeImageFileName->Length - cchDevice);
        szFile[XeImageFileName->Length - cchDevice] = 0;
        if (_snprintf(szPath, sizeof(szPath), "%s%s", "t:\\$u\\", szFile) < 0)
            return 0;
        if (SUCCEEDED(XapiCheckTitleUpdate(szFile, dwTitleId, XeCertificate()->Version, 0)))
            XapiLaunchNewImage(szPath, dwLaunchDataType != LDT_NONE ? &LaunchData : NULL, 0, dwLaunchDataType);
    }

    if (fOrigin) {
        /* no update: D: must stand for the place where the program before was */
        Device.MaximumLength = Device.Length = (USHORT)strlen(pszDevice);
        Device.Buffer = pszDevice;
        IoDeleteSymbolicLink(&DDrive);
        IoCreateSymbolicLink(&DDrive, &Device);
    }
    return 0;
}
