/* The memory that the USB chip works in, one piece of whole pages: 0x100 bytes for the chip's own table (OHCI_HCCA); then for each endpoint with a steady stream its ring of descriptors with the endpoint behind it,
   and one ordinary endpoint; then the other endpoints; and in all that is left the transfer descriptors. (The reference: Usb/pool.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "ohcd.h"

extern "C" void *__cdecl memset(void *, int, unsigned int);
#pragma intrinsic(memset)
extern "C" {
__declspec(dllimport) PVOID __stdcall MmAllocateContiguousMemory(ULONG NumberOfBytes);
__declspec(dllimport) void __stdcall MmLockUnlockBufferPages(PVOID BaseAddress, ULONG NumberOfBytes, BOOLEAN UnlockPages);
__declspec(dllimport) ULONG __stdcall MmGetPhysicalAddress(PVOID BaseAddress);
}

/* Gives a descriptor back to the list of the free ones */
extern "C" __inline void __stdcall OHCD_PoolFreeTD(OHCD_TRANSFER_DESCRIPTOR *TD)
{
    TD->HcTransferDescriptor.NextTD = 0xFFFFFFFF;
    TD->HostControllerNumber = OHCD_TD_FREE;
    TD->NextFree = OHCD_GlobalPool.FreeTDs;
    OHCD_GlobalPool.FreeTDs = TD;
}

/* Takes the memory once and for all, from what the class drivers have asked for, and divides it up. What the rounding to whole pages leaves over becomes
   descriptors too; those raise the two quotas, half and half if there are bulk endpoints. The memory must be in one piece also for the chip, because
   VirtualToPhysical is one number for all of it. That the kernel may have none is not looked at */
extern "C" void __fastcall OHCD_fPoolInit(HCD_RESOURCE_REQUIREMENTS *pResourceRequirements)
{
    /* a descriptor in the ring has 64 bytes, four times the size of the chip's ordinary one (OHCD_ISOCH_TRANSFER_DESCRIPTOR in isoch.cpp) */
    ULONG isochEndpointSize = pResourceRequirements->IsochMaxBuffers * sizeof(OHCI_TRANSFER_DESCRIPTOR) * 4 + sizeof(OHCD_ENDPOINT);
    ULONG poolSize;
    ULONG pageCount;
    ULONG poolMemory;
    ULONG poolEnd;
    ULONG index;
    ULONG transferDescriptorsCount;
    OHCD_TRANSFER_DESCRIPTOR *transferDescriptor;

    if (pResourceRequirements->EndpointCount < pResourceRequirements->IsochEndpointCount) {
        pResourceRequirements->EndpointCount = pResourceRequirements->IsochEndpointCount;
    }
    /* 8 descriptors of 32 bytes more: room for the chip's own table (OHCI_HCCA, 0x100 bytes) */
    poolSize = pResourceRequirements->IsochEndpointCount * isochEndpointSize
             + (pResourceRequirements->TDCount + 8) * sizeof(OHCD_TRANSFER_DESCRIPTOR)
             + pResourceRequirements->EndpointCount * sizeof(OHCD_ENDPOINT);
    pageCount = (poolSize + PAGE_SIZE - 1) >> 12;
    if ((pageCount << 12) < poolSize + pageCount * 16) {
        pageCount++;
    }
    poolSize = pageCount << 12;

    poolMemory = (ULONG)MmAllocateContiguousMemory(poolSize);
    MmLockUnlockBufferPages((PVOID)poolMemory, poolSize, FALSE);
    OHCD_GlobalPool.VirtualToPhysical = poolMemory - MmGetPhysicalAddress((PVOID)poolMemory);
    memset((PVOID)poolMemory, 0, poolSize);
    poolEnd = poolMemory + poolSize;
    OHCD_GlobalPool.Hcca[0] = (OHCI_HCCA *)poolMemory;
    poolMemory += sizeof(OHCI_HCCA);

    index = 0;
    OHCD_GlobalPool.FreeEndpoints = NULL;
    OHCD_GlobalPool.IsochMaxBuffers = pResourceRequirements->IsochMaxBuffers;
    OHCD_GlobalPool.IsochFreeEndpoints = 0;
    for (; index < pResourceRequirements->IsochEndpointCount; index++) {

        *(ULONG *)poolMemory = OHCD_GlobalPool.IsochFreeEndpoints;
        OHCD_GlobalPool.IsochFreeEndpoints = poolMemory;
        poolMemory += isochEndpointSize;
        ((OHCD_ENDPOINT *)poolMemory)->Next = OHCD_GlobalPool.FreeEndpoints;
        OHCD_GlobalPool.FreeEndpoints = (OHCD_ENDPOINT *)poolMemory;
        poolMemory += sizeof(OHCD_ENDPOINT);
    }
    for (; index < pResourceRequirements->EndpointCount; index++) {
        ((OHCD_ENDPOINT *)poolMemory)->Next = OHCD_GlobalPool.FreeEndpoints;
        OHCD_GlobalPool.FreeEndpoints = (OHCD_ENDPOINT *)poolMemory;
        poolMemory += sizeof(OHCD_ENDPOINT);
    }

    transferDescriptorsCount = 0;
    OHCD_GlobalPool.FreeTDs = NULL;
    OHCD_GlobalPool.FirstTD = (OHCD_TRANSFER_DESCRIPTOR *)poolMemory;
    while (poolMemory + sizeof(OHCD_TRANSFER_DESCRIPTOR) <= poolEnd) {
        transferDescriptor = (OHCD_TRANSFER_DESCRIPTOR *)poolMemory;
        transferDescriptor->PhysicalAddress = (ULONG)transferDescriptor - OHCD_GlobalPool.VirtualToPhysical;
        OHCD_PoolFreeTD(transferDescriptor);
        poolMemory += sizeof(OHCD_TRANSFER_DESCRIPTOR);
        transferDescriptorsCount++;
    }
    OHCD_GlobalPool.LastTD = transferDescriptor;
    OHCD_GlobalPool.LostDoneHeadCount = 0;
    OHCD_GlobalPool.LostMinimumDoneListLength = 1000;
    OHCD_GlobalPool.ControlQuota = pResourceRequirements->ControlTDQuota;
    OHCD_GlobalPool.BulkQuota = pResourceRequirements->BulkTDQuota;
    if (transferDescriptorsCount > pResourceRequirements->TDCount) {
        UCHAR extra = (UCHAR)(transferDescriptorsCount - pResourceRequirements->TDCount);
        if (OHCD_GlobalPool.BulkQuota != 0) {
            UCHAR half = extra >> 1;
            OHCD_GlobalPool.BulkQuota += half;
            extra -= half;
        }
        OHCD_GlobalPool.ControlQuota += extra;
        pResourceRequirements->TDCount = transferDescriptorsCount;
    }
    OHCD_GlobalPool.ControlQuotaRemaining = OHCD_GlobalPool.ControlQuota;
    OHCD_GlobalPool.BulkQuotaRemaining = OHCD_GlobalPool.BulkQuota;
}
