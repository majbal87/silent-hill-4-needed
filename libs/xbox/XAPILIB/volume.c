/* Is there a file system on this part of the hard disk, and has it clusters of the size that is wanted? Written from the program; the name is ours after the reference's XapiValidateDiskPartition. */
#include "xapip.h"

#define STATUS_UNRECOGNIZED_VOLUME ((NTSTATUS)0xC000014FL)

/* Returns the kernel's status; STATUS_UNRECOGNIZED_VOLUME also if the clusters are of another size than cbCluster (in bytes) */
NTSTATUS NTAPI XapiValidateDiskPartitionEx(POBJECT_STRING PartitionName, ULONG cbCluster)
{
    NTSTATUS Status;
    OBJECT_ATTRIBUTES Obja;
    HANDLE hVolume;
    IO_STATUS_BLOCK IoStatusBlock;
    FILE_FS_SIZE_INFORMATION SizeInfo;

    InitializeObjectAttributes(&Obja, PartitionName, OBJ_CASE_INSENSITIVE, NULL, NULL);
    Status = NtOpenFile(&hVolume, SYNCHRONIZE | FILE_LIST_DIRECTORY, &Obja, &IoStatusBlock, FILE_SHARE_READ | FILE_SHARE_WRITE,
                        FILE_SYNCHRONOUS_IO_NONALERT | FILE_DIRECTORY_FILE | FILE_OPEN_FOR_FREE_SPACE_QUERY);
    if (NT_SUCCESS(Status)) {
        Status = NtQueryVolumeInformationFile(hVolume, &IoStatusBlock, &SizeInfo, sizeof(SizeInfo), FileFsSizeInformation);
        NtClose(hVolume);
        if (NT_SUCCESS(Status) && SizeInfo.BytesPerSector * SizeInfo.SectorsPerAllocationUnit != cbCluster)
            Status = STATUS_UNRECOGNIZED_VOLUME;
    }
    return Status;
}
