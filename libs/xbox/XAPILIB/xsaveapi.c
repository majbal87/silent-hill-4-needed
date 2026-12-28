/* Saved games: a folder for each, whose name is made from the player's title, with a small text file that holds the title itself.
   The title may have any characters and up to 127 of them, so it cannot be the folder's name. XapiSaveGameHashEncode makes 12 hexadecimal digits of it
   instead, and SaveMeta.xbx in the folder has the line "Name=<title>", in Unicode. Two titles can come to the same digits; so the file is always compared
   before a folder counts as the one with this title. XCreateSaveGame only makes or finds the folder and gives its path; what the game puts into it is its
   own matter. XFindFirstSaveGame, XFindNextSaveGame and XFindClose go through all of them.
   (The reference: Xapi/xsaveapi.c.) */
#include "xapip.h"

typedef unsigned short WCHAR_T;
typedef unsigned __int64 DWORDLONG;
typedef WCHAR_T *PWSTR;
typedef const WCHAR_T *PCWSTR, *LPCWSTR;
typedef WCHAR_T *LPWSTR;
typedef unsigned char *PBYTE;
typedef char *PSTR;
typedef char OCHAR;
typedef char *POSTR;
#define UNICODE_NULL ((WCHAR_T)0)
#define OBJECT_NULL ((char)0)
#define OTEXT(s) s
#define min(a, b) (((a) < (b)) ? (a) : (b))

#define ERROR_SUCCESS 0
#define ERROR_CANNOT_MAKE 82
#define ERROR_NO_MATCH 1169
#define XSAVEGAME_NOCOPY 1
#define MAX_GAMENAME 128
#define MAX_METADATA_LINE 141
#define FILE_ATTRIBUTE_SYSTEM 4
#define SAVE_DIR_HASH_M 0xFFFFFFFFFFC5                          /* 2 to the 48th, less 59: so the rest of a division by it has 12 digits at most */
#define HASHED_SAVE_GAME_CHARACTERS 12
#define g_cchCRLF 2
#define g_cchNoCopyTrue 10

int __cdecl _snwprintf(WCHAR_T *, unsigned int, const WCHAR_T *, ...);
unsigned int __cdecl wcslen(const WCHAR_T *);
WCHAR_T *__cdecl wcsstr(const WCHAR_T *, const WCHAR_T *);
WCHAR_T *__cdecl wcsncpy(WCHAR_T *, const WCHAR_T *, unsigned int);
int __cdecl wcscmp(const WCHAR_T *, const WCHAR_T *);
void *__cdecl memmove(void *, const void *, unsigned int);
void *__cdecl memset(void *, int, unsigned int);
char *__cdecl strcpy(char *, const char *);
unsigned int __cdecl strlen(const char *);
#pragma intrinsic(memset, strcpy, strlen)
#define ocscpy strcpy
#define ocslen strlen
#define RtlZeroMemory(p, n) memset((p), 0, (n))

__declspec(dllimport) void NTAPI KeQuerySystemTime(LARGE_INTEGER *);
char * NTAPI lstrcpynA(char *, const char *, int);
#define lstrcpynO lstrcpynA
NTSTATUS NTAPI XapiNukeDirectory(char *);
BOOL WINAPI CloseHandle(HANDLE);
BOOL WINAPI ReadFile(HANDLE, LPVOID, DWORD, LPDWORD, LPOVERLAPPED);
BOOL WINAPI WriteFile(HANDLE, LPCVOID, DWORD, LPDWORD, LPOVERLAPPED);
DWORD WINAPI SetFilePointer(HANDLE, LONG, PLONG, DWORD);
#define CreateDirectory CreateDirectoryA
#define RemoveDirectory RemoveDirectoryA
#define CreateFile CreateFileA
HANDLE WINAPI CreateFile(PCOSTR, DWORD, DWORD, LPSECURITY_ATTRIBUTES, DWORD, DWORD, HANDLE);
BOOL APIENTRY CreateDirectory(PCOSTR, LPSECURITY_ATTRIBUTES);
BOOL APIENTRY RemoveDirectory(PCOSTR);

#define ERROR_NO_MORE_FILES 18
#define MAX_GAMENAME_FIND 128
/* The first word of a handle for a search says what is looked for, and XFindClose goes by it. This program has only the search for saved games */
#define FH_SIG_SAVEGAME 0x53425645
#define FH_SIG_NICKNAME 0x4E49434B
#define FH_SIG_CONTENT 0x434F4E54
#define FH_SIG_SOUNDTRACK 0xBE4BEA00
#define PWIN32_FIND_DATA LPWIN32_FIND_DATA
typedef struct _XGAME_FIND_DATA {
    WIN32_FIND_DATA wfd;
    OCHAR szSaveGameDirectory[MAX_PATH];
    WCHAR_T szSaveGameName[MAX_GAMENAME];
} XGAME_FIND_DATA, *PXGAME_FIND_DATA;
typedef struct _FINDGAME_HANDLE {
    DWORD dwSignature;
    HANDLE hFindFile;
    int cchRootDir;
    OCHAR szRootDir[MAX_PATH];
} FINDGAME_HANDLE, *PFINDGAME_HANDLE;
typedef struct _FINDCONTENT_HANDLE {
    DWORD dwSignature;
    HANDLE hFindFile;
    DWORD dwFlagFilter;
    int cchRootDir;
    CHAR szRootDir[MAX_PATH];
} FINDCONTENT_HANDLE, *PFINDCONTENT_HANDLE;
typedef struct _SNDTRK_ENUMSTATE {
    DWORD Signature;
    UINT Index;
    UINT MaxIndex;
    HANDLE DbHandle;
} SNDTRK_ENUMSTATE, *PSNDTRK_ENUMSTATE;
PVOID WINAPI XMemAlloc(SIZE_T, DWORD);
void WINAPI XMemFree(PVOID, DWORD);
#define XAPI_FIND_HANDLE_ATTRIBUTES 0x24830000                  /* ours: who asks (the library itself) and what for */
HANDLE APIENTRY FindFirstFileA(PCOSTR, LPWIN32_FIND_DATA);
BOOL APIENTRY FindNextFileA(HANDLE, LPWIN32_FIND_DATA);
#define FindClose CloseHandle
#define FindFirstFile FindFirstFileA
#define FindNextFile FindNextFileA

#include "xmeta.h"

CHAR HexDigitToChar(INT d)
{
    return (d <= 9) ? (d + '0') : (d - 0xA + 'A');
}

/* The name of the folder for a title: the title as one long number in the base 65,536, modulo SAVE_DIR_HASH_M, as 12 hexadecimal digits and a zero.
   cchDestination is not looked at */
VOID XapiSaveGameHashEncode(
    PCWSTR pszSource,
    PSTR pszDestination,
    int cchDestination)
{
    int nChar = 0;
    DWORDLONG qwHashValue = 0;

    while (pszSource[nChar])
    {
        qwHashValue = ((qwHashValue << 16) + pszSource[nChar]) % SAVE_DIR_HASH_M;
        nChar++;
    }

    for (nChar = (HASHED_SAVE_GAME_CHARACTERS - 1); nChar >= 0; nChar--)
    {
        pszDestination[nChar] =
            HexDigitToChar(
                ((INT) (qwHashValue >> (4 * ((HASHED_SAVE_GAME_CHARACTERS - 1) - nChar)))) & 0xF);
    }

    pszDestination[HASHED_SAVE_GAME_CHARACTERS] = '\0';
}

/* Steps over the mark 0xfeff at the front of a text in Unicode. fRewind (our name): begin at the start of the file.
   A slip of the original: with || in place of && it is enough that two bytes could be read, whatever they are. */
BOOL XapiValidateAndSkipUnicodeSignature(HANDLE hMetaFile, BOOL fRewind)
{
    WCHAR_T wchSig;
    DWORD dwRead;

    if (fRewind)
        SetFilePointer(hMetaFile, 0, NULL, FILE_BEGIN);

    return (ReadFile(hMetaFile, &wchSig, sizeof(wchSig), &dwRead, NULL) &&
            (dwRead == sizeof(wchSig)) ||
            (wchSig == g_chUnicodeSignature));
}

/* Looks for a line "<tag>=<value>" from where the file stands, and copies the value, cut to cchValue - 1 characters. The file is read piece by piece into a
   buffer as long as the longest line. If the tag is not in the buffer with its whole line, everything up to the next end of a line is dropped, the rest
   moved to the front, and the buffer filled up again. Afterwards the file stands behind the line */
BOOL XapiFindValueInMetaFile(
    HANDLE hMetaFile,
    LPCWSTR pszTag,
    LPWSTR pszValue,
    int cchValue)
{
    BOOL  fRet = FALSE;
    DWORD dwBytesRead;
    WCHAR_T szBuffer[MAX_METADATA_LINE];
    PWSTR pszNextRead = szBuffer;
    UINT  cchRead = ARRAYSIZE(szBuffer) - 1;
    BOOL  fSkipThroughNextCRLF = FALSE;
    BOOL  fReuseBuffer = FALSE;
    int   nTagLength = wcslen(pszTag);

    szBuffer[cchRead] = UNICODE_NULL;

    while (fReuseBuffer ||
           (ReadFile(hMetaFile,
                     pszNextRead,
                     cchRead * sizeof(WCHAR_T),
                     &dwBytesRead,
                     NULL) &&
            (0 != dwBytesRead)))
    {
        DWORD dwBytesValid = dwBytesRead + ((pszNextRead - szBuffer) * sizeof(WCHAR_T));

        fReuseBuffer = FALSE;

        if (fSkipThroughNextCRLF)
        {
            PWSTR pszCRLF = wcsstr(szBuffer, g_cszCRLF);

            pszNextRead = szBuffer;
            cchRead = ARRAYSIZE(szBuffer) - 1;

            if (pszCRLF)
            {
                DWORD dwBytesSkip;

                pszCRLF += g_cchCRLF;
                dwBytesSkip = ((PBYTE) pszCRLF - (PBYTE) szBuffer);

                if (dwBytesSkip < dwBytesValid)
                {
                    DWORD dwBytesMove = dwBytesValid - dwBytesSkip;

                    memmove(szBuffer,
                            ((PBYTE) szBuffer) + dwBytesSkip,
                            dwBytesMove);

                    pszNextRead = (PWSTR) (((PBYTE) szBuffer) + dwBytesMove);
                    cchRead = ARRAYSIZE(szBuffer) - 1 - (dwBytesMove >> 1);
                }

                fSkipThroughNextCRLF = FALSE;
            }
        }
        else
        {
            PWSTR pszMatchTag = wcsstr(szBuffer, pszTag);

            if (pszMatchTag && (g_chEqual == pszMatchTag[nTagLength]))
            {
                PWSTR pszCRLF;

                pszMatchTag += (nTagLength + 1);

                pszCRLF = wcsstr(pszMatchTag, g_cszCRLF);

                if (pszCRLF)
                {
                    DWORD dwBytesUsed;
                    int cchCopy = min(cchValue - 1, (pszCRLF - pszMatchTag));

                    wcsncpy(pszValue, pszMatchTag, cchCopy);

                    pszValue[cchCopy] = UNICODE_NULL;

                    pszCRLF += g_cchCRLF;
                    dwBytesUsed = ((PBYTE) pszCRLF - (PBYTE) szBuffer);

                    if (dwBytesUsed < dwBytesValid)
                    {
                        SetFilePointer(hMetaFile,
                                       (dwBytesUsed - dwBytesValid),
                                       NULL,
                                       FILE_CURRENT);
                    }

                    fRet = TRUE;
                    break;
                }
                else
                {
                    fSkipThroughNextCRLF = TRUE;
                    pszNextRead = szBuffer;
                    cchRead = ARRAYSIZE(szBuffer) - 1;
                }
            }
            else
            {
                fSkipThroughNextCRLF = TRUE;
                fReuseBuffer = TRUE;
            }
        }
    }

    return fRet;
}

/* The search has found an entry: is it a folder with a saved game? Then its path and its title are added to the entry. FALSE: it is something else */
BOOL XapiFillInSaveGameData(
    PXGAME_FIND_DATA pFindGameData,
    PCOSTR pszRootDir,
    int cchRootDir)
{
    int nNameLen;
    BOOL fRet = FALSE;

    if (0 == (pFindGameData->wfd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY))
    {
        return FALSE;
    }

    nNameLen = ocslen(pFindGameData->wfd.cFileName);

    ocscpy(pFindGameData->szSaveGameDirectory, pszRootDir);
    ocscpy(&(pFindGameData->szSaveGameDirectory[cchRootDir]),
           pFindGameData->wfd.cFileName);

    if (cchRootDir + nNameLen < ARRAYSIZE(pFindGameData->szSaveGameDirectory) - 1)
    {
        pFindGameData->szSaveGameDirectory[cchRootDir + nNameLen] = OTEXT('\\');
        pFindGameData->szSaveGameDirectory[cchRootDir + nNameLen + 1] = OBJECT_NULL;
    }

    if (cchRootDir + nNameLen < (int) ARRAYSIZE(pFindGameData->szSaveGameDirectory) - g_cchSaveMetaFileName)
    {
        HANDLE hMetaFile;

        ocscpy(&(pFindGameData->szSaveGameDirectory[cchRootDir + nNameLen]), g_cszSaveMetaFileName);

        hMetaFile = CreateFile(pFindGameData->szSaveGameDirectory,
                               GENERIC_READ,
                               FILE_SHARE_READ,
                               NULL,
                               OPEN_EXISTING,
                               FILE_ATTRIBUTE_NORMAL,
                               NULL);

        if (INVALID_HANDLE_VALUE != hMetaFile)
        {
            fRet = XapiValidateAndSkipUnicodeSignature(hMetaFile, TRUE);

            if (fRet)
            {
                fRet = XapiFindValueInMetaFile(hMetaFile,
                                               g_cszNameTag,
                                               pFindGameData->szSaveGameName,
                                               ARRAYSIZE(pFindGameData->szSaveGameName));
            }

            CloseHandle(hMetaFile);
        }

        pFindGameData->szSaveGameDirectory[cchRootDir + nNameLen + 1] = OBJECT_NULL;
    }

    return fRet;
}

/* Returns 0 if the file SaveMeta.xbx has this title, ERROR_NO_MATCH if another or none, or an error. OPEN_ALWAYS: if the folder has no such file, an empty
   one is made on the way */
DWORD XapiVerifyGameName(
    PCOSTR lpMetaFilePath,
    LPCWSTR lpSaveGameName)
{
    DWORD dwRet;
    HANDLE hMetaFile = CreateFile( lpMetaFilePath,
                                   SYNCHRONIZE | GENERIC_READ,
                                   0,
                                   NULL,
                                   OPEN_ALWAYS,
                                   FILE_ATTRIBUTE_SYSTEM,
                                   NULL);

    if (INVALID_HANDLE_VALUE != hMetaFile)
    {
        WCHAR_T szName[MAX_GAMENAME];

        if (XapiValidateAndSkipUnicodeSignature(hMetaFile, TRUE) &&
            XapiFindValueInMetaFile(hMetaFile, g_cszNameTag, szName, ARRAYSIZE(szName)) &&
            (0 == wcscmp(szName, lpSaveGameName)))
        {
            dwRet = 0;
        }
        else
        {
            dwRet = ERROR_NO_MATCH;
        }

        CloseHandle(hMetaFile);
    }
    else
    {
        dwRet = GetLastError();
    }

    return dwRet;
}

/* Gives the folder the time of now, so that a saved game that is written again counts as new */
VOID XapiTouchDirectoryTimestamp(LPCSTR pcszDir)
{
    HANDLE hDir = CreateFile(pcszDir,
                             GENERIC_READ | GENERIC_WRITE,
                             FILE_SHARE_READ | FILE_SHARE_WRITE,
                             NULL,
                             OPEN_EXISTING,
                             FILE_FLAG_BACKUP_SEMANTICS,
                             NULL);

    if (INVALID_HANDLE_VALUE != hDir)
    {
        FILE_BASIC_INFORMATION BasicInfo;
        IO_STATUS_BLOCK IoStatusBlock;

        RtlZeroMemory(&BasicInfo, sizeof(BasicInfo));

        KeQuerySystemTime(&BasicInfo.LastWriteTime);

        NtSetInformationFile(
                    hDir,
                    &IoStatusBlock,
                    &BasicInfo,
                    sizeof(BasicInfo),
                    FileBasicInformation
                    );

        CloseHandle(hDir);
    }
}

/* Makes the folder for a title, or finds the one that is there; lpPathBuffer gets its path with a backslash at the end. lpRootPathName: U:\ as a rule. The
   ways of opening are those of CreateFile:
     OPEN_EXISTING   the folder must be there: else ERROR_NO_MATCH or the error of the kernel
     CREATE_NEW      it must not be there: else ERROR_ALREADY_EXISTS (and its time is that of now all the same)
     others          it is made if it is not there; what is in it stays
   ERROR_CANNOT_MAKE: another title has the same 12 digits. XSAVEGAME_NOCOPY: the file gets a second line, "NoCopy=1"; we read it so that the console's menu
   then does not let the player copy this one */
DWORD WINAPI XCreateSaveGame(
    IN PCOSTR lpRootPathName,
    IN LPCWSTR lpSaveGameName,
    IN DWORD dwCreationDisposition,
    IN DWORD dwCreateFlags,
    OUT POSTR lpPathBuffer,
    IN UINT uSize)
{
    OCHAR szDirName[MAX_PATH];
    int nPathLength;
    HANDLE hMetaFile;
    BOOL fNewCreation;
    DWORD dwNameVerifyResult;

    ocscpy(szDirName, lpRootPathName);
    nPathLength = ocslen(szDirName);

    XapiSaveGameHashEncode(lpSaveGameName,
                           &(szDirName[nPathLength]),
                           ARRAYSIZE(szDirName) - nPathLength - g_cchSaveMetaFileName);

    nPathLength = ocslen(szDirName);

    if (OPEN_EXISTING == dwCreationDisposition)
    {
        ocscpy(&(szDirName[nPathLength]), g_cszSaveMetaFileName);
        dwNameVerifyResult = XapiVerifyGameName(szDirName, lpSaveGameName);
        szDirName[nPathLength] = OBJECT_NULL;

        if (ERROR_SUCCESS == dwNameVerifyResult)
        {
            fNewCreation = FALSE;
        }
        else
        {
            return dwNameVerifyResult;
        }
    }
    else
    {
        if (CreateDirectory(szDirName, NULL))
        {
            fNewCreation = TRUE;
        }
        else
        {
            DWORD dwErr = GetLastError();

            dwNameVerifyResult = ERROR_NO_MATCH;

            if (ERROR_ALREADY_EXISTS == dwErr)
            {
                ocscpy(&(szDirName[nPathLength]), g_cszSaveMetaFileName);
                dwNameVerifyResult = XapiVerifyGameName(szDirName, lpSaveGameName);
                szDirName[nPathLength] = OBJECT_NULL;

                if (ERROR_SUCCESS == dwNameVerifyResult)
                {
                    XapiTouchDirectoryTimestamp(szDirName);
                }
                else
                {
                    return ERROR_CANNOT_MAKE;
                }
            }

            if ((CREATE_NEW != dwCreationDisposition) && (ERROR_SUCCESS == dwNameVerifyResult))
            {
                fNewCreation = FALSE;
            }
            else
            {
                return dwErr;
            }
        }
    }

    if (fNewCreation)
    {
        OBJECT_ATTRIBUTES objectAttributes;
        IO_STATUS_BLOCK   ioStatusBlock;
        LARGE_INTEGER     allocationSize;
        OBJECT_STRING     metaFilePathString;
        NTSTATUS          status;

        ocscpy(&(szDirName[nPathLength]), g_cszSaveMetaFileName);
        RtlInitObjectString(&metaFilePathString, szDirName);
        InitializeObjectAttributes(
            &objectAttributes,
            &metaFilePathString,
            OBJ_CASE_INSENSITIVE,
            ObDosDevicesDirectory(),
            NULL
            );

        allocationSize.QuadPart = 1;            /* most likely to take a cluster at once: then a full disk shows here and not while writing */

        status = NtCreateFile(
                      &hMetaFile,
                      SYNCHRONIZE | GENERIC_READ | GENERIC_WRITE,
                      &objectAttributes,
                      &ioStatusBlock,
                      &allocationSize,
                      FILE_ATTRIBUTE_SYSTEM,
                      0,
                      FILE_OPEN_IF,
                      FILE_WRITE_THROUGH | FILE_SYNCHRONOUS_IO_NONALERT
                      );

        szDirName[nPathLength] = OBJECT_NULL;

        if(status < 0)
        {
            DWORD dwErr = RtlNtStatusToDosError(status);

            RemoveDirectory(szDirName);

            return dwErr;
        }
        else
        {
            DWORD dwBytesWritten = 0;
            DWORD dwSize;

            WCHAR_T szBuffer[1 + MAX_METADATA_LINE + g_cchNoCopyTrue];

            _snwprintf(szBuffer,
                       ARRAYSIZE(szBuffer),
                       (XSAVEGAME_NOCOPY & dwCreateFlags) ?
                           L"%lc%ls%lc%ls%ls%ls" :
                           L"%lc%ls%lc%ls%ls",
                       g_chUnicodeSignature,
                       g_cszNameTag,
                       g_chEqual,
                       lpSaveGameName,
                       g_cszCRLF,
                       g_cszNoCopyTrue);

            dwSize = sizeof(WCHAR_T) * wcslen(szBuffer);

            /* A slip of the original: dwBytesWritten stays 0. If a write took only a part, the next would begin at the front again */
            while (dwSize)
            {
                DWORD dwWrittenNow;

                if (!WriteFile(hMetaFile,
                               (PBYTE) szBuffer + dwBytesWritten,
                               dwSize,
                               &dwWrittenNow,
                               NULL))
                {
                    DWORD dwErr = GetLastError();

                    CloseHandle(hMetaFile);

                    RemoveDirectory(szDirName);

                    return dwErr;
                }

                dwSize -= dwWrittenNow;
            }

            CloseHandle(hMetaFile);
        }
    }

    if (NULL != lpPathBuffer)
    {
        lstrcpynO(lpPathBuffer, szDirName, uSize);

        if ((UINT) nPathLength < (uSize - 1))
        {
            lpPathBuffer[nPathLength] = OTEXT('\\');
            lpPathBuffer[nPathLength + 1] = OBJECT_NULL;
        }
    }

    return ERROR_SUCCESS;
}

/* The first saved game in this folder, or INVALID_HANDLE_VALUE: with ERROR_NO_MORE_FILES if only other things are in it, else with the error of
   FindFirstFileA. The handle is a piece of memory and only good for XFindNextSaveGame and XFindClose */
HANDLE
WINAPI
XFindFirstSaveGame(
    IN PCOSTR lpRootPathName,
    OUT PXGAME_FIND_DATA pFindGameData)
{
    OCHAR szDirName[MAX_PATH];
    int cchRootDir;
    HANDLE hRet;

    ocscpy(szDirName, lpRootPathName);
    cchRootDir = ocslen(szDirName);

    ocscpy(&(szDirName[cchRootDir]), g_cszStar);

    hRet = FindFirstFile(szDirName, (PWIN32_FIND_DATA) pFindGameData);

    if (INVALID_HANDLE_VALUE != hRet)
    {
        if (!XapiFillInSaveGameData(pFindGameData, lpRootPathName, cchRootDir))
        {
            BOOL fFound;

            while (fFound = FindNextFile(hRet, (PWIN32_FIND_DATA) pFindGameData))
            {
                if (XapiFillInSaveGameData(pFindGameData, lpRootPathName, cchRootDir))
                {
                    break;
                }
            }

            if (!fFound)
            {

                FindClose(hRet);
                hRet = INVALID_HANDLE_VALUE;
                SetLastError(ERROR_NO_MORE_FILES);
            }
        }
    }

    if (INVALID_HANDLE_VALUE != hRet)
    {
        PFINDGAME_HANDLE pFindGame = XMemAlloc(sizeof(FINDGAME_HANDLE), XAPI_FIND_HANDLE_ATTRIBUTES);

        if (NULL != pFindGame)
        {
            pFindGame->dwSignature = FH_SIG_SAVEGAME;
            pFindGame->hFindFile = hRet;
            pFindGame->cchRootDir = cchRootDir;
            lstrcpynO(pFindGame->szRootDir, lpRootPathName, ARRAYSIZE(pFindGame->szRootDir));

            hRet = (HANDLE) pFindGame;
        }
        else
        {
            FindClose(hRet);
            hRet = INVALID_HANDLE_VALUE;
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        }
    }

    return hRet;
}

BOOL
WINAPI
XFindNextSaveGame(
    IN HANDLE hFindGame,
    OUT PXGAME_FIND_DATA pFindGameData)
{
    BOOL bRet = FALSE;

    {
        PFINDGAME_HANDLE pFindGame = (PFINDGAME_HANDLE) hFindGame;

        while (bRet = FindNextFile(pFindGame->hFindFile, (PWIN32_FIND_DATA) pFindGameData))
        {
            if (XapiFillInSaveGameData(pFindGameData, pFindGame->szRootDir, pFindGame->cchRootDir))
            {
                break;
            }
        }
    }

    return bRet;
}

BOOL
WINAPI
XFindClose(
    IN HANDLE hFindGame)
{
    BOOL fRet = FALSE;

    switch (*((PDWORD) hFindGame))
    {
        case FH_SIG_SAVEGAME:
        {
            PFINDGAME_HANDLE pFindGame = (PFINDGAME_HANDLE) hFindGame;
            HANDLE hFindFile = pFindGame->hFindFile;

            XMemFree(pFindGame, XAPI_FIND_HANDLE_ATTRIBUTES);
            fRet = FindClose(hFindFile);
            break;
        }

        case FH_SIG_CONTENT:
        {
            PFINDCONTENT_HANDLE pFindCont = (PFINDCONTENT_HANDLE) hFindGame;
            HANDLE hFindFile = pFindCont->hFindFile;

            XMemFree(pFindCont, XAPI_FIND_HANDLE_ATTRIBUTES);

            fRet = FindClose(hFindFile);
            break;
        }

        case FH_SIG_SOUNDTRACK:
        {
            PSNDTRK_ENUMSTATE pst = (PSNDTRK_ENUMSTATE) hFindGame;
            HANDLE hFindFile = pst->DbHandle;

            XMemFree(pst, XAPI_FIND_HANDLE_ATTRIBUTES);

            fRet = FindClose(hFindFile);
            break;
        }

        case FH_SIG_NICKNAME:
        {
            XMemFree(hFindGame, XAPI_FIND_HANDLE_ATTRIBUTES);
            fRet = TRUE;
            break;
        }
    }

    return fRet;
}
