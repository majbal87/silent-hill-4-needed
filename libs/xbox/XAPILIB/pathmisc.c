/* Free space, cluster and sector size of a disk, and the drive Z: (a part of the hard disk that each game may use as its working memory).
   The hard disk has a few parts for this ("cache partitions"), fewer than there are games. A table on the disk says which game has which part, the one that
   was used last in front. A game that comes back finds its part as it left it, if no other game has got it meanwhile; one that has none gets a free part or
   the one that was not used for the longest time, and that is formatted.
   (The reference: Xapi/pathmisc.c.) */
#include "xapip.h"

extern int __cdecl _snprintf(char *, unsigned int, const char *, ...);
extern void *__cdecl memset(void *, int, unsigned int);
extern void *__cdecl memmove(void *, const void *, unsigned int);
#pragma intrinsic(memset)

#define CONSTANT_OBJECT_STRING(s)   { sizeof( s ) - sizeof( char ), sizeof( s ), s }

/* Which game uses which of the disk's parts for working memory: a table in sector 4 of the hard disk, between two marks */
typedef struct _X_CACHE_DB_ENTRY {
    DWORD dwTitleId;
    ULONG nCacheIndex;                      /* which part, from 0 on; as a part of the hard disk it is number XDISK_FIRST_CACHE_PARTITION + this */
    BOOL  fUsed;                            /* what is on it is to be kept for this game */
} X_CACHE_DB_ENTRY, *PX_CACHE_DB_ENTRY;
typedef struct _XBOX_CACHE_DB_SECTOR {
    ULONG SectorBeginSignature;
    ULONG Version;
    UCHAR Data[0x1f0];
    ULONG SectorEndSignature;
    ULONG Reserved;
} XBOX_CACHE_DB_SECTOR, *PXBOX_CACHE_DB_SECTOR;
#define XBOX_HD_SECTOR_SIZE 512
#define XBOX_CACHE_DB_SECTOR_INDEX 4
#define XBOX_CACHE_DB_SECTOR_BEGIN_SIGNATURE 0x97315286
#define XBOX_CACHE_DB_SECTOR_END_SIGNATURE 0xaa550000
#define XBOX_CACHE_DB_CUR_VERSION 2
#define XBOX_CACHE_DB_MAX_ENTRY_COUNT 41
#define XDISK_FIRST_CACHE_PARTITION 3

/* The beginning of the certificate in the head of the program; 0x10118 holds its address */
typedef struct _XBE_CERT_HEAD { DWORD SizeOfCertificate; DWORD TimeDateStamp; DWORD TitleID; WCHAR TitleName[40]; DWORD AlternateTitleIDs[16]; } XBE_CERT_HEAD;
#define XeCertificate() (*(XBE_CERT_HEAD **)0x10118)

extern NTKERNELAPI ULONG HalDiskCachePartitionCount[];

#include "xmeta.h"

static const OBJECT_STRING ZDrive      = CONSTANT_OBJECT_STRING( "\\??\\Z:" );
static const OBJECT_STRING NDrive      = CONSTANT_OBJECT_STRING( "\\??\\N:" );                  /* ours */
static const char CacheDriveFormat[]   = "\\Device\\Harddisk0\\Partition%d\\";
static OBJECT_STRING WDrive            = CONSTANT_OBJECT_STRING( "\\??\\W:" );
static OBJECT_STRING XDrive            = CONSTANT_OBJECT_STRING( "\\??\\X:" );
const OBJECT_STRING XapiHardDisk       = CONSTANT_OBJECT_STRING( "\\Device\\Harddisk0\\partition0" );

/* The line of the cache table that belongs to this game now; -1 before the drive is there. (Our name; in the reference it is a local variable.) */
ULONG g_iCacheDBIndex = (ULONG)-1;
ULONG g_Unread32e80c = (ULONG)-1;       /* another -1 directly behind it. Nothing in the program reads it; that it belongs to this file is a guess from its place */

/* The size of a cluster of the utility drive: two bits of the program's header choose 16, 32, 64 or 128 KB */
#define XeUtilityDriveClusterSize() (0x4000 << (*(ULONG *)0x10124 >> 30))
#define XapiFormatFATVolume(v) XapiFormatFATVolumeEx(v, dwClusterSize)
#define XapiValidateDiskPartition(v) XapiValidateDiskPartitionEx(v, dwClusterSize)
BOOL WINAPI XapiFormatFATVolumeEx(POBJECT_STRING, ULONG);
NTSTATUS NTAPI XapiValidateDiskPartitionEx(POBJECT_STRING, ULONG);

/* As in Windows, in bytes; each of the three pointers may be NULL. There are no users with a share of their own here, so what is free for the caller is all
   that is free */
BOOL WINAPI GetDiskFreeSpaceExA(
    PCOSTR lpDirectoryName,
    PULARGE_INTEGER lpFreeBytesAvailableToCaller,
    PULARGE_INTEGER lpTotalNumberOfBytes,
    PULARGE_INTEGER lpTotalNumberOfFreeBytes)
{
    NTSTATUS Status;
    OBJECT_ATTRIBUTES Obja;
    HANDLE Handle;
    OBJECT_STRING FileName;
    IO_STATUS_BLOCK IoStatusBlock;
    FILE_FS_SIZE_INFORMATION NormalSizeInfo;
    ULARGE_INTEGER BytesPerAllocationUnit;
    ULARGE_INTEGER FreeBytesAvailableToCaller;
    ULARGE_INTEGER TotalNumberOfBytes;

    RtlInitObjectString(&FileName, lpDirectoryName);

    InitializeObjectAttributes(
        &Obja,
        &FileName,
        OBJ_CASE_INSENSITIVE,
        ObDosDevicesDirectory(),
        NULL
        );

    Status = NtOpenFile(
                &Handle,
                (ACCESS_MASK)FILE_LIST_DIRECTORY | SYNCHRONIZE,
                &Obja,
                &IoStatusBlock,
                FILE_SHARE_READ | FILE_SHARE_WRITE,
                FILE_SYNCHRONOUS_IO_NONALERT | FILE_DIRECTORY_FILE | FILE_OPEN_FOR_FREE_SPACE_QUERY
                );

    if ( !NT_SUCCESS(Status) ) {
        XapiSetLastNTError(Status);
        if ( GetLastError() == ERROR_FILE_NOT_FOUND ) {
            SetLastError(ERROR_PATH_NOT_FOUND);
            }
        return FALSE;
        }

    Status = NtQueryVolumeInformationFile(
                Handle,
                &IoStatusBlock,
                &NormalSizeInfo,
                sizeof(NormalSizeInfo),
                FileFsSizeInformation
                );

    NtClose(Handle);
    if ( !NT_SUCCESS(Status) ) {
        XapiSetLastNTError(Status);
        return FALSE;
        }

    BytesPerAllocationUnit.QuadPart =
        NormalSizeInfo.BytesPerSector * NormalSizeInfo.SectorsPerAllocationUnit;

    FreeBytesAvailableToCaller.QuadPart =
        BytesPerAllocationUnit.QuadPart * NormalSizeInfo.AvailableAllocationUnits.QuadPart;

    TotalNumberOfBytes.QuadPart =
        BytesPerAllocationUnit.QuadPart * NormalSizeInfo.TotalAllocationUnits.QuadPart;

    if ( ARGUMENT_PRESENT(lpFreeBytesAvailableToCaller) ) {
        lpFreeBytesAvailableToCaller->QuadPart = FreeBytesAvailableToCaller.QuadPart;
        }

    if ( ARGUMENT_PRESENT(lpTotalNumberOfBytes) ) {
        lpTotalNumberOfBytes->QuadPart = TotalNumberOfBytes.QuadPart;
        }

    if ( ARGUMENT_PRESENT(lpTotalNumberOfFreeBytes) ) {
        lpTotalNumberOfFreeBytes->QuadPart = FreeBytesAvailableToCaller.QuadPart;
        }

    return TRUE;
}

/* Chooses the game's part and writes the table back. fAlwaysFormat: the game wants it empty each time; then its line goes to the end of the table and is not
   marked as used, so that the part counts as free for others.
   Out: the number of the part, and whether it must be formatted because it was not this game's */
NTSTATUS NTAPI XapiSelectCachePartition(
    IN BOOL fAlwaysFormat,
    OUT PULONG pnCachePartition,
    OUT PBOOL pfForceFormat)
{
    OBJECT_ATTRIBUTES oa;
    NTSTATUS          Status;
    IO_STATUS_BLOCK   statusBlock;
    HANDLE            hVolume;
    DWORD             dwTitleId = XeCertificate()->TitleID;
    ULONG             CachePartitionCount;
    ULONG             nCachePartition;

    InitializeObjectAttributes(&oa,
                               (POBJECT_STRING) &XapiHardDisk,
                               OBJ_CASE_INSENSITIVE,
                               NULL,
                               NULL);

    Status = NtOpenFile(&hVolume,
                        SYNCHRONIZE | GENERIC_READ | GENERIC_WRITE,
                        &oa,
                        &statusBlock,
                        FILE_SHARE_READ | FILE_SHARE_WRITE,
                        FILE_SYNCHRONOUS_IO_ALERT);

    if (NT_SUCCESS(Status))
    {
        UCHAR rgbSectorBuffer[XBOX_HD_SECTOR_SIZE];
        LARGE_INTEGER byteOffset;

        byteOffset.QuadPart = XBOX_CACHE_DB_SECTOR_INDEX * XBOX_HD_SECTOR_SIZE;

        Status = NtReadFile(hVolume,
                            0,
                            NULL,
                            NULL,
                            &statusBlock,
                            rgbSectorBuffer,
                            sizeof(rgbSectorBuffer),
                            &byteOffset);

        if (NT_SUCCESS(Status))
        {
            PXBOX_CACHE_DB_SECTOR pCacheDBSec = (PXBOX_CACHE_DB_SECTOR) rgbSectorBuffer;
            PX_CACHE_DB_ENTRY pCacheDB = (PX_CACHE_DB_ENTRY) pCacheDBSec->Data;
            ULONG i;
            ULONG iLastDBIndex;                     /* our name */
            ULONG iPrevDBIndex = (*HalDiskCachePartitionCount - 1);

            /* no table there yet, or one of another version: begin with an empty one */
            if ((XBOX_CACHE_DB_SECTOR_BEGIN_SIGNATURE != pCacheDBSec->SectorBeginSignature) ||
                (XBOX_CACHE_DB_SECTOR_END_SIGNATURE != pCacheDBSec->SectorEndSignature) ||
                (XBOX_CACHE_DB_CUR_VERSION != pCacheDBSec->Version))
            {
                memset(rgbSectorBuffer, 0, sizeof(rgbSectorBuffer));
                pCacheDBSec->SectorBeginSignature = XBOX_CACHE_DB_SECTOR_BEGIN_SIGNATURE;
                pCacheDBSec->Version = XBOX_CACHE_DB_CUR_VERSION;
                pCacheDBSec->SectorEndSignature = XBOX_CACHE_DB_SECTOR_END_SIGNATURE;
            }

            *pfForceFormat = TRUE;

            CachePartitionCount = *HalDiskCachePartitionCount;
            if (CachePartitionCount > XBOX_CACHE_DB_MAX_ENTRY_COUNT)
            {
                CachePartitionCount = XBOX_CACHE_DB_MAX_ENTRY_COUNT;
            }

            iLastDBIndex = CachePartitionCount - 1;
            nCachePartition = 0;

            /* has the game one from the last time? */
            for (i = 0; i < CachePartitionCount; i++)
            {
                if ((dwTitleId == pCacheDB[i].dwTitleId) && pCacheDB[i].fUsed)
                {
                    nCachePartition = pCacheDB[i].nCacheIndex + XDISK_FIRST_CACHE_PARTITION;
                    iPrevDBIndex = i;
                    *pfForceFormat = FALSE;
                    break;
                }
            }

            if (0 == nCachePartition)
            {
                UINT j;

                /* if not, look for a part that no used line of the table has; the last one that is found is taken */
                for (j = 0; j < CachePartitionCount; j++)
                {
                    for (i = 0; i < CachePartitionCount; i++)
                    {
                        if ((pCacheDB[i].fUsed) && (pCacheDB[i].nCacheIndex == j))
                        {
                            break;
                        }
                    }

                    if (i == CachePartitionCount)
                    {
                        nCachePartition = j + XDISK_FIRST_CACHE_PARTITION;
                    }
                }
            }

            /* all are taken: the one in the last line, which was not used for the longest time */
            if (0 == nCachePartition)
            {
                nCachePartition = pCacheDB[iLastDBIndex].nCacheIndex + XDISK_FIRST_CACHE_PARTITION;
            }

            if (nCachePartition >= CachePartitionCount + XDISK_FIRST_CACHE_PARTITION)
            {
                nCachePartition = (CachePartitionCount - 1) + XDISK_FIRST_CACHE_PARTITION;
            }

            *pnCachePartition = nCachePartition;

            g_iCacheDBIndex = fAlwaysFormat ? iLastDBIndex : 0;

            /* move the lines between the old place and the new one by one, and write the game's line into the gap */
            if (g_iCacheDBIndex < iPrevDBIndex)
            {
                memmove(&(pCacheDB[1]),
                        &(pCacheDB[0]),
                        iPrevDBIndex * sizeof(X_CACHE_DB_ENTRY));
            }
            else if (g_iCacheDBIndex > iPrevDBIndex)
            {
                memmove(&(pCacheDB[iPrevDBIndex]),
                        &(pCacheDB[iPrevDBIndex + 1]),
                        (iLastDBIndex - iPrevDBIndex) * sizeof(X_CACHE_DB_ENTRY));
            }

            pCacheDB[g_iCacheDBIndex].dwTitleId = dwTitleId;
            pCacheDB[g_iCacheDBIndex].nCacheIndex = (nCachePartition - XDISK_FIRST_CACHE_PARTITION);
            pCacheDB[g_iCacheDBIndex].fUsed = (!fAlwaysFormat);

            NtWriteFile(hVolume,
                        0,
                        NULL,
                        NULL,
                        &statusBlock,
                        rgbSectorBuffer,
                        sizeof(rgbSectorBuffer),
                        &byteOffset);
        }

        NtClose(hVolume);
    }

    return Status;
}

/* Makes the drive Z:. fFormatClean: it must be empty; else it may still have what the game left there the last time. A part on which no good file system is
   found is formatted once and looked at again */
BOOL WINAPI XMountUtilityDrive(BOOL fFormatClean)
{
    BOOL fRet = TRUE;
    BOOL fForceFormat;
    ULONG nPartition;
    NTSTATUS Status;

    Status = XapiSelectCachePartition(fFormatClean, &nPartition, &fForceFormat);

    if (NT_SUCCESS(Status))
    {
        char szCacheDrive[MAX_PATH];
        OBJECT_STRING VolString, DriveString;
        BOOL fDoFormat = (fFormatClean || fForceFormat);
        ULONG dwClusterSize = XeUtilityDriveClusterSize();

        _snprintf(szCacheDrive,
                  ARRAYSIZE(szCacheDrive),
                  CacheDriveFormat,
                  nPartition);

        RtlInitObjectString(&VolString, szCacheDrive);

        RtlInitObjectString(&DriveString, szCacheDrive);
        DriveString.Length -= sizeof(char);

        if (fDoFormat)
        {
            fRet = XapiFormatFATVolume(&DriveString);
        }

        if (fRet)
        {
            Status = XapiValidateDiskPartition(&VolString);

            if (!NT_SUCCESS(Status) && !fDoFormat)
            {
                if (XapiFormatFATVolume(&DriveString))
                {
                    Status = XapiValidateDiskPartition(&VolString);
                }
            }

            if (NT_SUCCESS(Status))
            {
                Status = IoCreateSymbolicLink((POBJECT_STRING) &ZDrive, &DriveString);
            }

            fRet = NT_SUCCESS(Status);
            if (!fRet)
            {
                XapiSetLastNTError(Status);
            }
        }
    }
    else
    {
        fRet = FALSE;
        XapiSetLastNTError(Status);
    }

    return fRet;
}

/* The size of a cluster in bytes, 0 for a failure */
DWORD
WINAPI
XGetDiskClusterSizeA(
    PCOSTR lpRootPathName
    )
{
    NTSTATUS Status;
    OBJECT_ATTRIBUTES Obja;
    HANDLE Handle;
    OBJECT_STRING FileName;
    IO_STATUS_BLOCK IoStatusBlock;
    FILE_FS_SIZE_INFORMATION NormalSizeInfo;

    RtlInitObjectString(&FileName, lpRootPathName);

    InitializeObjectAttributes(
        &Obja,
        &FileName,
        OBJ_CASE_INSENSITIVE,
        ObDosDevicesDirectory(),
        NULL
        );

    Status = NtOpenFile(
                &Handle,
                (ACCESS_MASK)FILE_LIST_DIRECTORY | SYNCHRONIZE,
                &Obja,
                &IoStatusBlock,
                FILE_SHARE_READ | FILE_SHARE_WRITE,
                FILE_SYNCHRONOUS_IO_NONALERT | FILE_DIRECTORY_FILE | FILE_OPEN_FOR_FREE_SPACE_QUERY
                );

    if ( !NT_SUCCESS(Status) ) {
        XapiSetLastNTError(Status);
        if ( GetLastError() == ERROR_FILE_NOT_FOUND ) {
            SetLastError(ERROR_PATH_NOT_FOUND);
            }
        return 0;
        }

    Status = NtQueryVolumeInformationFile(
                Handle,
                &IoStatusBlock,
                &NormalSizeInfo,
                sizeof(NormalSizeInfo),
                FileFsSizeInformation
                );

    NtClose(Handle);
    if ( !NT_SUCCESS(Status) ) {
        XapiSetLastNTError(Status);
        return 0;
        }

    return (ULONG) (NormalSizeInfo.BytesPerSector * NormalSizeInfo.SectorsPerAllocationUnit);
}

/* The size of a sector in bytes, 0 for a failure. Reads without a buffer in between (FILE_FLAG_NO_BUFFERING) must be whole multiples of it */
DWORD WINAPI XGetDiskSectorSizeA(PCOSTR lpRootPathName)
{
    NTSTATUS Status;
    OBJECT_ATTRIBUTES Obja;
    HANDLE Handle;
    OBJECT_STRING FileName;
    IO_STATUS_BLOCK IoStatusBlock;
    FILE_FS_SIZE_INFORMATION NormalSizeInfo;

    RtlInitObjectString(&FileName, lpRootPathName);

    InitializeObjectAttributes(
        &Obja,
        &FileName,
        OBJ_CASE_INSENSITIVE,
        ObDosDevicesDirectory(),
        NULL
        );

    Status = NtOpenFile(
                &Handle,
                (ACCESS_MASK)FILE_LIST_DIRECTORY | SYNCHRONIZE,
                &Obja,
                &IoStatusBlock,
                FILE_SHARE_READ | FILE_SHARE_WRITE,
                FILE_SYNCHRONOUS_IO_NONALERT | FILE_DIRECTORY_FILE | FILE_OPEN_FOR_FREE_SPACE_QUERY
                );

    if ( !NT_SUCCESS(Status) ) {
        XapiSetLastNTError(Status);
        if ( GetLastError() == ERROR_FILE_NOT_FOUND ) {
            SetLastError(ERROR_PATH_NOT_FOUND);
            }
        return 0;
        }

    Status = NtQueryVolumeInformationFile(
                Handle,
                &IoStatusBlock,
                &NormalSizeInfo,
                sizeof(NormalSizeInfo),
                FileFsSizeInformation
                );

    NtClose(Handle);
    if ( !NT_SUCCESS(Status) ) {
        XapiSetLastNTError(Status);
        return 0;
        }

    return NormalSizeInfo.BytesPerSector;
}

