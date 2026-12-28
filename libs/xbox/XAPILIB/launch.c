/* Starts another program: writes the page that survives the restart, and restarts the console.
   The reference (Xapi/launch.c) has the same functions without the hook table and without fDevicePath. */
#include "xapip.h"

extern unsigned int __cdecl strlen(const char *);
extern void *__cdecl memset(void *, int, unsigned int);
extern void *__cdecl memcpy(void *, const void *, unsigned int);
#pragma intrinsic(memset, memcpy, strlen)
#define RtlZeroMemory(p, n) memset((p), 0, (n))

#define CONSTANT_OBJECT_STRING(s)   { sizeof( s ) - sizeof( char ), sizeof( s ), s }
#define ARRAYSIZE(a) (sizeof(a) / sizeof(a[0]))
#define STATUS_SUCCESS ((NTSTATUS)0x00000000L)
#define STATUS_NO_MEMORY ((NTSTATUS)0xC0000017L)
#define LDT_NONE (-1)
#define TITLE_PATH_DELIMITER ';'
#define HalQuickRebootRoutine 2
#define DMTELL_REBOOT 2                         /* to the debugger: the console starts again now */

#include "launch.h"

static const OBJECT_STRING g_DDosDevicePrefix =  CONSTANT_OBJECT_STRING("\\??\\D:");
static const CHAR g_szDVDDevicePrefix[] =        "\\Device\\Cdrom0";
static const int  g_cchDVDDevicePrefix =         ARRAYSIZE(g_szDVDDevicePrefix) - 1;

/* A table of other ways to start a program; other parts of the library can put one in. In this game it has one place, and that is empty. Both names are ours. */
typedef DWORD (WINAPI *PLAUNCH_ROUTINE)(LPCSTR, PLAUNCH_DATA, DWORD, DWORD);
extern PLAUNCH_ROUTINE XapiLaunchRoutineTableBegin[];
extern PLAUNCH_ROUTINE XapiLaunchRoutineTableEnd[];

/* Starts another program in place of this one, and gives it pLaunchData. lpTitlePath NULL: the console's own menu. If it comes back at all, it has failed,
   and the answer is the error */
DWORD WINAPI XLaunchNewImageA(
    LPCSTR lpTitlePath,
    PLAUNCH_DATA pLaunchData)
{
    PLAUNCH_ROUTINE *ppRoutine;

    for (ppRoutine = XapiLaunchRoutineTableBegin; ppRoutine < XapiLaunchRoutineTableEnd; ppRoutine++)
    {
        if (*ppRoutine)
        {
            return (*ppRoutine)(lpTitlePath, pLaunchData, 1, 0);
        }
    }

    return XapiLaunchNewImage(lpTitlePath, pLaunchData, 0, 0);
}

/* Fills in the page that survives the restart (launch.h), but does not restart. pszDDrivePath: what the drive D: is to be then; NULL is the disc.
   fDevicePath (our name): the path is one seen from the drive D:, so the drive's own path is written in front of it */
NTSTATUS WINAPI XWriteTitleInfoNoReboot(
    PCOSTR pszLaunchPath,
    PCOSTR pszDDrivePath,
    BOOL fDevicePath,
    DWORD dwLaunchDataType,
    DWORD dwTitleId,
    PLAUNCH_DATA pLaunchData)
{
    PSTR pszOutput;
    int cch;

    if (NULL == *LaunchDataPage)
    {
        *LaunchDataPage = MmAllocateContiguousMemory(PAGE_SIZE);
    }

    if (NULL == *LaunchDataPage)
    {
        return STATUS_NO_MEMORY;
    }

    MmPersistContiguousMemory(*LaunchDataPage, PAGE_SIZE, TRUE);

    if (NULL == pszDDrivePath)
    {
        pszDDrivePath = g_szDVDDevicePrefix;
    }

    pszOutput = (*LaunchDataPage)->Header.szLaunchPath;

    RtlZeroMemory(*LaunchDataPage, PAGE_SIZE);

    (*LaunchDataPage)->Header.dwLaunchDataType = dwLaunchDataType;
    (*LaunchDataPage)->Header.dwTitleId = dwTitleId;

    if (dwLaunchDataType != LDT_NONE)
    {
        memcpy((*LaunchDataPage)->LaunchData.Data,
               pLaunchData,
               sizeof((*LaunchDataPage)->LaunchData));
    }

    cch = 0;

    if (NULL != pszLaunchPath)
    {
        if (pszDDrivePath && fDevicePath)
        {
            lstrcpynA(pszOutput,
                      pszDDrivePath,
                      ARRAYSIZE((*LaunchDataPage)->Header.szLaunchPath) - 1);
            cch = strlen(pszOutput);
            pszOutput[cch++] = TITLE_PATH_DELIMITER;
        }

        lstrcpynA(&(pszOutput[cch]),
                  pszLaunchPath,
                  ARRAYSIZE((*LaunchDataPage)->Header.szLaunchPath) - (cch));
    }

    return STATUS_SUCCESS;
}

/* The same, and then the restart. Comes back only for a failure */
DWORD WINAPI XWriteTitleInfoAndRebootA(
    LPCSTR pszLaunchPath,
    LPCSTR pszDDrivePath,
    DWORD dwLaunchDataType,
    DWORD dwTitleId,
    PLAUNCH_DATA pLaunchData)
{
    NTSTATUS Status = XWriteTitleInfoNoReboot(pszLaunchPath,
                                              pszDDrivePath,
                                              TRUE,
                                              dwLaunchDataType,
                                              dwTitleId,
                                              pLaunchData);

    if (NT_SUCCESS(Status))
    {
        DmTell(DMTELL_REBOOT, NULL);

        HalReturnToFirmware(HalQuickRebootRoutine);
    }

    return RtlNtStatusToDosError(Status);
}
