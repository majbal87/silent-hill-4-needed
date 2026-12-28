/* Puts an empty file system on a part of the hard disk: a head, the table of clusters, an empty folder. It is the console's own kind of FAT ("FATX"). From
   the start of the part there follow: the head (4 KB at least); the table, with an entry for each cluster that says where the file goes on (2 bytes each on
   a small part, else 4); and the clusters, the first of which is the top folder. Only that much is written; the rest of the part keeps its old bytes.
   Written from the program; the name is ours after the reference's XapiFormatFATVolume. */
#include "xapip.h"

extern void *__cdecl memset(void *, int, unsigned int);
#pragma intrinsic(memset)

#define PAGE_SIZE 0x1000
#define ROUND_TO_PAGES(n) (((n) + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1))
#define ERROR_DISK_FULL 112
#define STATUS_INSUFFICIENT_RESOURCES ((NTSTATUS)0xC000009AL)
#define IOCTL_DISK_GET_DRIVE_GEOMETRY 0x70000
#define IOCTL_DISK_GET_PARTITION_INFO 0x74004
#define FSCTL_DISMOUNT_VOLUME 0x90020

typedef struct _DISK_GEOMETRY {
    LARGE_INTEGER Cylinders;
    ULONG MediaType;
    ULONG TracksPerCylinder;
    ULONG SectorsPerTrack;
    ULONG BytesPerSector;
} DISK_GEOMETRY;
typedef struct _PARTITION_INFORMATION {
    LARGE_INTEGER StartingOffset;
    LARGE_INTEGER PartitionLength;
    ULONG HiddenSectors;
    ULONG PartitionNumber;
    UCHAR PartitionType, BootIndicator, RecognizedPartition, RewritePartition;
} PARTITION_INFORMATION;

/* The first bytes of the file system */
typedef struct _FAT_VOLUME_METADATA {
    ULONG Signature;
    ULONG SerialNumber;
    ULONG SectorsPerCluster;
    ULONG RootDirFirstCluster;
    WCHAR VolumeName[32];
} FAT_VOLUME_METADATA;
#define FAT_VOLUME_SIGNATURE 0x58544146              /* 'FATX' */
#define FAT_FIRST_OF_32_BITS 0xfff0                  /* from so many clusters on, an entry of the table has 4 bytes */
#define FAT_MEDIA_16 0xfff8                          /* the first entry, which belongs to no cluster; the names of the four are ours */
#define FAT_LAST_16 0xffff                           /* here the file ends: the top folder has one cluster */
#define FAT_MEDIA_32 0xfffffff8
#define FAT_LAST_32 0xffffffff
#define FILE_READ_DATA 1
#define FILE_WRITE_DATA 2
#define XAPI_FORMAT_ATTRIBUTES 0x24830000            /* for XMemAlloc: xmem.c reads the number */

NTKERNELAPI NTSTATUS NTAPI NtDeviceIoControlFile(HANDLE, HANDLE, PVOID, PVOID, IO_STATUS_BLOCK *, ULONG, PVOID, ULONG, PVOID, ULONG);
NTKERNELAPI NTSTATUS NTAPI NtFsControlFile(HANDLE, HANDLE, PVOID, PVOID, IO_STATUS_BLOCK *, ULONG, PVOID, ULONG, PVOID, ULONG);
NTKERNELAPI VOID NTAPI KeQuerySystemTime(LARGE_INTEGER *);
CHAR __fastcall RtlFindFirstSetRightMember(ULONG Set);
PVOID WINAPI XMemAlloc(SIZE_T, DWORD);
VOID WINAPI XMemFree(PVOID, DWORD);

/* Everything on the part is lost. cbCluster: the size of a cluster in bytes; one that is smaller than a page becomes a page. Returns FALSE for a failure,
   with ERROR_DISK_FULL if the part is too small */
BOOL WINAPI XapiFormatFATVolumeEx(POBJECT_STRING VolumeName, ULONG cbCluster)
{
    NTSTATUS Status;
    OBJECT_ATTRIBUTES Obja;
    HANDLE hVolume;
    IO_STATUS_BLOCK IoStatusBlock;
    DISK_GEOMETRY Geometry;
    PARTITION_INFORMATION Partition;
    LARGE_INTEGER SystemTime;
    LARGE_INTEGER ByteOffset;
    ULONG SectorShift;
    ULONGLONG cbVolume;
    ULONG cbBuffer;
    ULONG cbMetadata;
    ULONG cbTable;
    ULONG cbLeft;
    ULONG nClusters;
    BOOLEAN fShortEntries;
    PVOID pvBuffer;
    FAT_VOLUME_METADATA *pMetadata;

    InitializeObjectAttributes(&Obja, VolumeName, OBJ_CASE_INSENSITIVE, NULL, NULL);
    Status = NtOpenFile(&hVolume, SYNCHRONIZE | FILE_READ_DATA | FILE_WRITE_DATA, &Obja, &IoStatusBlock, 0, FILE_SYNCHRONOUS_IO_ALERT | FILE_NO_INTERMEDIATE_BUFFERING);
    if (!NT_SUCCESS(Status)) {
        XapiSetLastNTError(Status);
        return FALSE;
    }

    Status = NtDeviceIoControlFile(hVolume, NULL, NULL, NULL, &IoStatusBlock, IOCTL_DISK_GET_DRIVE_GEOMETRY, NULL, 0, &Geometry, sizeof(Geometry));
    if (!NT_SUCCESS(Status)) {
        NtClose(hVolume);
        XapiSetLastNTError(Status);
        return FALSE;
    }
    SectorShift = (UCHAR)RtlFindFirstSetRightMember(Geometry.BytesPerSector);

    Status = NtDeviceIoControlFile(hVolume, NULL, NULL, NULL, &IoStatusBlock, IOCTL_DISK_GET_PARTITION_INFO, NULL, 0, &Partition, sizeof(Partition));
    if (!NT_SUCCESS(Status)) {
        NtClose(hVolume);
        XapiSetLastNTError(Status);
        return FALSE;
    }

    /* everything is written in pieces of cbBuffer: whole pages and whole sectors */
    cbBuffer = ROUND_TO_PAGES(Geometry.BytesPerSector);
    if (cbCluster < cbBuffer)
        cbCluster = cbBuffer;
    cbMetadata = PAGE_SIZE;
    if (cbMetadata < cbBuffer)
        cbMetadata = cbBuffer;

    cbVolume = Partition.PartitionLength.QuadPart;
    if (cbMetadata >= cbVolume) {
        NtClose(hVolume);
        SetLastError(ERROR_DISK_FULL);
        return FALSE;
    }
    nClusters = (ULONG)((LONGLONG)cbVolume / cbCluster) + 1;
    if (nClusters < FAT_FIRST_OF_32_BITS) {
        cbTable = nClusters * sizeof(USHORT);
        fShortEntries = TRUE;
    } else {
        cbTable = nClusters * sizeof(ULONG);
        fShortEntries = FALSE;
    }
    cbTable = (cbTable + cbBuffer - 1) & ~(cbBuffer - 1);
    cbVolume -= cbMetadata;
    if (cbTable > cbVolume) {
        NtClose(hVolume);
        SetLastError(ERROR_DISK_FULL);
        return FALSE;
    }
    cbVolume -= cbTable;
    if (cbCluster > cbVolume) {
        NtClose(hVolume);
        SetLastError(ERROR_DISK_FULL);
        return FALSE;
    }

    pvBuffer = XMemAlloc(cbBuffer, XAPI_FORMAT_ATTRIBUTES);
    if (!pvBuffer) {
        NtClose(hVolume);
        XapiSetLastNTError(STATUS_INSUFFICIENT_RESOURCES);
        return FALSE;
    }

    /* the head */
    memset(pvBuffer, 0xff, cbBuffer);
    pMetadata = pvBuffer;
    pMetadata->Signature = FAT_VOLUME_SIGNATURE;
    pMetadata->SectorsPerCluster = (UCHAR)(cbCluster >> SectorShift);
    pMetadata->RootDirFirstCluster = 1;
    pMetadata->VolumeName[0] = 0;
    KeQuerySystemTime(&SystemTime);
    pMetadata->SerialNumber = SystemTime.LowPart;

    ByteOffset.QuadPart = 0;
    cbLeft = cbMetadata;
    do {
        Status = NtWriteFile(hVolume, NULL, NULL, NULL, &IoStatusBlock, pvBuffer, cbBuffer, &ByteOffset);
        if (!NT_SUCCESS(Status)) {
            XMemFree(pvBuffer, XAPI_FORMAT_ATTRIBUTES);
            goto Dismount;
        }
        memset(pvBuffer, 0, cbBuffer);
        ByteOffset.QuadPart += cbBuffer;
        cbLeft -= cbBuffer;
    } while (cbLeft);

    /* the table: its first two entries stand for the disk itself and for the folder */
    memset(pvBuffer, 0, cbBuffer);
    ByteOffset.QuadPart = cbMetadata;
    cbLeft = cbTable;
    if (fShortEntries) {
        ((USHORT *)pvBuffer)[0] = FAT_MEDIA_16;
        ((USHORT *)pvBuffer)[1] = FAT_LAST_16;
    } else {
        ((ULONG *)pvBuffer)[0] = FAT_MEDIA_32;
        ((ULONG *)pvBuffer)[1] = FAT_LAST_32;
    }
    do {
        Status = NtWriteFile(hVolume, NULL, NULL, NULL, &IoStatusBlock, pvBuffer, cbBuffer, &ByteOffset);
        if (!NT_SUCCESS(Status))
            goto Free;
        memset(pvBuffer, 0, 2 * sizeof(ULONG));      /* the two entries stand only in the first piece; 0 is a free cluster */
        ByteOffset.QuadPart += cbBuffer;
        cbLeft -= cbBuffer;
    } while (cbLeft);

    /* the folder: ff everywhere means that no entry is used */
    memset(pvBuffer, 0xff, cbBuffer);
    cbLeft = cbCluster;
    do {
        Status = NtWriteFile(hVolume, NULL, NULL, NULL, &IoStatusBlock, pvBuffer, cbBuffer, &ByteOffset);
        if (!NT_SUCCESS(Status))
            goto Free;
        ByteOffset.QuadPart += cbBuffer;
        cbLeft -= cbBuffer;
    } while (cbLeft);

Free:
    XMemFree(pvBuffer, XAPI_FORMAT_ATTRIBUTES);
Dismount:
    NtFsControlFile(hVolume, NULL, NULL, NULL, &IoStatusBlock, FSCTL_DISMOUNT_VOLUME, NULL, 0, NULL, 0);
    NtClose(hVolume);
    if (NT_SUCCESS(Status))
        return TRUE;
    XapiSetLastNTError(Status);
    return FALSE;
}
