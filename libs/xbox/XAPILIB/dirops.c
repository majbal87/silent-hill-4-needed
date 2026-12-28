/* Makes and removes folders, and lists what is in one. Written from the program; the name of the function that copies an entry is ours. */
#include "xapip.h"

extern void *__cdecl memcpy(void *, const void *, unsigned int);
#pragma intrinsic(memcpy)

BOOL WINAPI CreateDirectoryA(PCOSTR lpPathName, LPSECURITY_ATTRIBUTES lpSecurityAttributes)
{
    NTSTATUS Status;
    OBJECT_ATTRIBUTES Obja;
    HANDLE Handle;
    OBJECT_STRING FileName;
    IO_STATUS_BLOCK IoStatusBlock;

    RtlInitObjectString(&FileName, lpPathName);
    InitializeObjectAttributes(&Obja, &FileName, OBJ_CASE_INSENSITIVE, ObDosDevicesDirectory(), NULL);
    Status = NtCreateFile(&Handle, FILE_LIST_DIRECTORY | SYNCHRONIZE, &Obja, &IoStatusBlock, NULL, FILE_ATTRIBUTE_NORMAL, FILE_SHARE_READ | FILE_SHARE_WRITE, FILE_CREATE,
                          FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT);
    if (NT_SUCCESS(Status)) {
        NtClose(Handle);
        return TRUE;
    } else {
        XapiSetLastNTError(Status);
        return FALSE;
    }
}

/* As with a file (filemisc.c): opened, marked, closed */
BOOL WINAPI RemoveDirectoryA(PCOSTR lpPathName)
{
    NTSTATUS Status;
    OBJECT_ATTRIBUTES Obja;
    HANDLE Handle;
    OBJECT_STRING FileName;
    IO_STATUS_BLOCK IoStatusBlock;
    FILE_DISPOSITION_INFORMATION Disposition;

    RtlInitObjectString(&FileName, lpPathName);
    InitializeObjectAttributes(&Obja, &FileName, OBJ_CASE_INSENSITIVE, ObDosDevicesDirectory(), NULL);
    Status = NtOpenFile(&Handle, DELETE | SYNCHRONIZE, &Obja, &IoStatusBlock, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                        FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT);
    if (!NT_SUCCESS(Status)) {
        XapiSetLastNTError(Status);
        return FALSE;
    }
    Disposition.DeleteFile = TRUE;
    Status = NtSetInformationFile(Handle, &IoStatusBlock, &Disposition, sizeof(Disposition), FileDispositionInformation);
    NtClose(Handle);
    if (NT_SUCCESS(Status)) {
        return TRUE;
    } else {
        XapiSetLastNTError(Status);
        return FALSE;
    }
}

typedef struct _DIRECTORY_ENTRY_BUFFER {             /* one entry with the longest name */
    FILE_DIRECTORY_INFORMATION DirInfo;
    char Names[256];
} DIRECTORY_ENTRY_BUFFER;

/* An entry as the kernel gives it, in the form of Windows. There are no second, short names here */
VOID WINAPI XapiFindDataFromEntry(PFILE_DIRECTORY_INFORMATION DirectoryInfo, LPWIN32_FIND_DATA lpFindFileData)
{
    lpFindFileData->dwFileAttributes = DirectoryInfo->FileAttributes;
    lpFindFileData->ftCreationTime = *(LPFILETIME)&DirectoryInfo->CreationTime;
    lpFindFileData->ftLastAccessTime = *(LPFILETIME)&DirectoryInfo->LastAccessTime;
    lpFindFileData->ftLastWriteTime = *(LPFILETIME)&DirectoryInfo->LastWriteTime;
    lpFindFileData->nFileSizeHigh = DirectoryInfo->EndOfFile.HighPart;
    lpFindFileData->nFileSizeLow = DirectoryInfo->EndOfFile.LowPart;
    memcpy(lpFindFileData->cFileName, DirectoryInfo->FileName, DirectoryInfo->FileNameLength);
    lpFindFileData->cFileName[DirectoryInfo->FileNameLength] = 0;
    lpFindFileData->cAlternateFileName[0] = 0;
}

/* Opens the folder and gives the first entry that fits the last part of the path (* and ? stand for others; *.* is everything). The handle is that of the
   folder: the kernel keeps in it what was looked for and how far it got. It is closed with CloseHandle */
HANDLE WINAPI FindFirstFileA(PCOSTR lpFileName, LPWIN32_FIND_DATA lpFindFileData)
{
    HANDLE hFindFile;
    NTSTATUS Status;
    OBJECT_STRING PathName;
    OBJECT_STRING FileName;
    OBJECT_ATTRIBUTES Obja;
    IO_STATUS_BLOCK IoStatusBlock;
    DIRECTORY_ENTRY_BUFFER Buffer;
    ULONG cchPath;

    RtlInitObjectString(&PathName, lpFileName);
    InitializeObjectAttributes(&Obja, &PathName, OBJ_CASE_INSENSITIVE, ObDosDevicesDirectory(), NULL);

    /* the folder, up to its last backslash, and what to look for in it */
    for (cchPath = PathName.Length; cchPath > 0; cchPath--) {
        if (PathName.Buffer[cchPath - 1] == '\\')
            break;
    }
    FileName.MaximumLength = FileName.Length = (USHORT)(PathName.Length - cchPath);
    FileName.Buffer = PathName.Buffer + cchPath;
    PathName.MaximumLength = PathName.Length = (USHORT)cchPath;
    if (PathName.Length == 0 || FileName.Length == 0) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return INVALID_HANDLE_VALUE;
    }
    if (FileName.Length == 3 && FileName.Buffer[0] == '*' && FileName.Buffer[1] == '.' && FileName.Buffer[2] == '*')
        FileName.Length = 0;                         /* everything */

    Status = NtOpenFile(&hFindFile, FILE_LIST_DIRECTORY | SYNCHRONIZE, &Obja, &IoStatusBlock, FILE_SHARE_READ | FILE_SHARE_WRITE,
                        FILE_DIRECTORY_FILE | FILE_SYNCHRONOUS_IO_NONALERT | FILE_OPEN_FOR_BACKUP_INTENT);
    if (!NT_SUCCESS(Status)) {
        XapiSetLastNTError(Status);
        return INVALID_HANDLE_VALUE;
    }
    Status = NtQueryDirectoryFile(hFindFile, NULL, NULL, NULL, &IoStatusBlock, &Buffer, sizeof(Buffer), FileDirectoryInformation, &FileName, FALSE);
    if (!NT_SUCCESS(Status)) {
        NtClose(hFindFile);
        XapiSetLastNTError(Status);
        return INVALID_HANDLE_VALUE;
    }
    XapiFindDataFromEntry(&Buffer.DirInfo, lpFindFileData);
    return hFindFile;
}

BOOL WINAPI FindNextFileA(HANDLE hFindFile, LPWIN32_FIND_DATA lpFindFileData)
{
    NTSTATUS Status;
    IO_STATUS_BLOCK IoStatusBlock;
    DIRECTORY_ENTRY_BUFFER Buffer;

    Status = NtQueryDirectoryFile(hFindFile, NULL, NULL, NULL, &IoStatusBlock, &Buffer, sizeof(Buffer), FileDirectoryInformation, NULL, FALSE);
    if (!NT_SUCCESS(Status)) {
        XapiSetLastNTError(Status);
        return FALSE;
    }
    XapiFindDataFromEntry(&Buffer.DirInfo, lpFindFileData);
    return TRUE;
}
