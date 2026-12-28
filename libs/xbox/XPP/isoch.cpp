/* Endpoints that carry sound in a steady stream ("isochronous"): so many bytes in every frame, and nothing is sent again if it gets lost. The owner opens
   the endpoint, attaches some buffers of up to eight frames each, starts the stream, and attaches the next buffer whenever one is reported done
   (OHCD_fIsochProcessTD calls its TransferComplete). Opened with USBD_ISOCH_OPEN_LOOP, the same buffers go round and round.
   The descriptors are a ring in one piece of memory: NextFreeTD is the place for the next buffer, and the AttachedBuffers places in front of it are the ones
   that wait.
   Nothing in this program uses it: no source makes such a request, and no class driver asks for such endpoints at the start, so the pool has none.
   OHCD_fIsochOpenEndpoint raises the interrupt level for all of its work here; in the older version only for the last step.
   A slip of the original: OHCD_fIsochAttachBuffer, OHCD_fIsochStartTransfer and OHCD_fIsochStopTransfer call the request's CompleteProc themselves, and
   HCD_SubmitRequest then calls it a second time.
   (The reference: Usb/isoch.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "ohcd.h"

extern "C" void *__cdecl memset(void *, int, unsigned int);
extern "C" void *__cdecl memcpy(void *, const void *, unsigned int);
#pragma intrinsic(memset, memcpy)

/* The chip's descriptor for a stream: up to eight packets, FrameCount + 1 of them, the first in the frame StartingFrame. Offset_PSW: where each packet
   begins, counted from the start of the page BufferPage0 (0x1000 and more: in the page of BufferEnd); the chip writes over it how each packet went
   (USBD_ISOCH_PACKET_STATUS_WORD) */
typedef struct _OHCI_ISOCHRONOUS_TRANSFER_DESCRIPTOR {
    ULONG StartingFrame : 16; ULONG Format : 1; ULONG FutureSoftwareUse : 4; ULONG DelayInterrupt : 3;
    ULONG FrameCount : 3; ULONG FutureSoftwareUse2 : 1; ULONG ConditionCode : 4;
    ULONG BufferPage0; ULONG NextTD; ULONG BufferEnd; USHORT Offset_PSW[8];
} OHCI_ISOCHRONOUS_TRANSFER_DESCRIPTOR;
struct _OHCD_ISOCH_ENDPOINT;
typedef struct _OHCD_ISOCH_TRANSFER_DESCRIPTOR {
    OHCI_ISOCHRONOUS_TRANSFER_DESCRIPTOR IsochTransferDescriptor;
    struct _OHCD_ISOCH_ENDPOINT *Endpoint;
    PFNUSBD_ISOCH_TRANSFER_COMPLETE TransferComplete;
    PVOID Context;
    UCHAR TdIndex; UCHAR TdIndexPrev; USHORT Pad;
    USHORT Offsets[8];                          /* a copy of Offset_PSW as it was, for the next round of a loop */
} OHCD_ISOCH_TRANSFER_DESCRIPTOR, *POHCD_ISOCH_TRANSFER_DESCRIPTOR;
/* Up to Bandwidth the same as OHCD_ENDPOINT, so that the timetable and OHCD_fPauseEndpoint can deal with both */
typedef struct _OHCD_ISOCH_ENDPOINT {
    OHCI_ENDPOINT_DESCRIPTOR HcEndpointDescriptor;
    UCHAR Flags; UCHAR EndpointType; UCHAR ScheduleIndex; UCHAR PollingInterval;
    ULONG PhysicalAddress;
    struct _OHCD_ENDPOINT *Next;
    ULONG PauseFrame;
    UCHAR PendingPauseCount; UCHAR Padding; USHORT Bandwidth;
    UCHAR MaxAttachedBuffers; UCHAR AttachedBuffers; UCHAR NextFreeTD; UCHAR Alignment;
    ULONG NextUnusedFrame;                      /* the frame behind the last buffer that waits */
    OHCD_ISOCH_TRANSFER_DESCRIPTOR *TransferDescriptors;
} OHCD_ISOCH_ENDPOINT, *POHCD_ISOCH_ENDPOINT;

/* OHCD_ISOCH_ENDPOINT::Flags */
#define OHCD_ISOCH_EDFL_CIRCULAR_DMA 0x01       /* opened as a loop */
#define OHCD_ISOCH_EDFL_TRANSFERING  0x02       /* the stream runs */
#define OHCD_ISOCH_EDFL_STOPPING     0x04       /* it was stopped, and the chip may still be at it */
#define OHCD_ISOCH_EDFL_PAUSING      OHCD_ENDPOINT_FLAG_PAUSING

extern "C" {
__declspec(dllimport) ULONG __stdcall MmGetPhysicalAddress(PVOID BaseAddress);
__declspec(dllimport) void __stdcall MmLockUnlockBufferPages(PVOID BaseAddress, ULONG NumberOfBytes, BOOLEAN UnlockPages);
__declspec(dllimport) void __stdcall MmLockUnlockPhysicalPage(ULONG PhysicalAddress, BOOLEAN UnlockPage);
__declspec(dllimport) LONG __stdcall KeDelayExecutionThread(UCHAR WaitMode, BOOLEAN Alertable, LARGE_INTEGER *Interval);
LONG __fastcall OHCD_ScheduleAddEndpointPeriodic(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
void __fastcall OHCD_fPauseEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
}

/* Memory for an endpoint with its ring, or 0. While it is free its first word leads to the next one */
extern "C" ULONG_PTR __stdcall OHCD_IsochPoolAllocateEndpoint()
{
    ULONG_PTR retVal;
    retVal = OHCD_GlobalPool.IsochFreeEndpoints;
    if(retVal)
    {
        OHCD_GlobalPool.IsochFreeEndpoints = *((PULONG_PTR)retVal);
    }
    return retVal;
}

// Opens an endpoint for a steady stream. One piece of memory holds the ring of descriptors and, behind it, the endpoint.
// The order of the statements is for the compiler and our guess: the bits of Control are set side by side so that they
// become one store, and the address of the next descriptor is worked out before anything else in the loop.
extern "C" LONG __fastcall OHCD_fIsochOpenEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    ULONG maxBuffers = OHCD_GlobalPool.IsochMaxBuffers;
    KIRQL oldIrql = KeRaiseIrqlToDpcLevel();
    ULONG endpointMemory = OHCD_IsochPoolAllocateEndpoint();
    LONG status;
    UCHAR index;
    OHCD_ISOCH_ENDPOINT *endpoint;
    ULONG tdPhysical;

    if (endpointMemory == 0) {
        status = USBD_STATUS_NO_MEMORY;
    } else {
        memset((void *)endpointMemory, 0, maxBuffers * sizeof(OHCD_ISOCH_TRANSFER_DESCRIPTOR) + sizeof(OHCD_ISOCH_ENDPOINT));
        endpoint = (OHCD_ISOCH_ENDPOINT *)(endpointMemory + maxBuffers * sizeof(OHCD_ISOCH_TRANSFER_DESCRIPTOR));
        endpoint->TransferDescriptors = (OHCD_ISOCH_TRANSFER_DESCRIPTOR *)endpointMemory;
        endpoint->PhysicalAddress = (ULONG)endpoint - OHCD_GlobalPool.VirtualToPhysical;
        endpoint->EndpointType = USB_ENDPOINT_TYPE_ISOCHRONOUS;
        endpoint->PollingInterval = 1;
        endpoint->Bandwidth = USBD_CalculateUsbBandwidth(Urb->IsochOpenEndpoint.MaxPacketSize, USB_ENDPOINT_TYPE_ISOCHRONOUS, FALSE);
        endpoint->MaxAttachedBuffers = (UCHAR)maxBuffers;
        endpoint->Flags = (UCHAR)(Urb->IsochOpenEndpoint.Flags & USBD_ISOCH_OPEN_LOOP);        /* the same bit as OHCD_ISOCH_EDFL_CIRCULAR_DMA */
        endpoint->HcEndpointDescriptor.Control.FunctionAddress = Urb->IsochOpenEndpoint.FunctionAddress;
        endpoint->HcEndpointDescriptor.Control.EndpointAddress = Urb->IsochOpenEndpoint.EndpointAddress;
        endpoint->HcEndpointDescriptor.Control.Direction =
            USB_ENDPOINT_DIRECTION_IN(Urb->IsochOpenEndpoint.EndpointAddress) ? USB_TRANSFER_DIRECTION_IN : USB_TRANSFER_DIRECTION_OUT;
        endpoint->HcEndpointDescriptor.Control.Speed = 0;
        endpoint->HcEndpointDescriptor.Control.Skip = 1;
        endpoint->HcEndpointDescriptor.Control.Format = 1;
        endpoint->HcEndpointDescriptor.Control.MaximumPacketSize = Urb->IsochOpenEndpoint.MaxPacketSize;
        tdPhysical = (ULONG)endpoint->TransferDescriptors - OHCD_GlobalPool.VirtualToPhysical;
        endpoint->HcEndpointDescriptor.HeadPHaltCarry = (tdPhysical & ~0xF) | (endpoint->HcEndpointDescriptor.HeadPHaltCarry & 0xF);
        endpoint->HcEndpointDescriptor.TailP = tdPhysical;
        for (index = 0; index < maxBuffers; index++) {
            /* where the chip finds the next descriptor of the ring */
            tdPhysical = (ULONG)&endpoint->TransferDescriptors[index] - OHCD_GlobalPool.VirtualToPhysical + sizeof(OHCD_ISOCH_TRANSFER_DESCRIPTOR);
            endpoint->TransferDescriptors[index].TdIndexPrev = index - 1;
            endpoint->TransferDescriptors[index].TdIndex = index;
            endpoint->TransferDescriptors[index].Endpoint = endpoint;
            endpoint->TransferDescriptors[index].Context = NULL;
            endpoint->TransferDescriptors[index].TransferComplete = NULL;
            endpoint->TransferDescriptors[index].IsochTransferDescriptor.Format = 1;
            endpoint->TransferDescriptors[index].IsochTransferDescriptor.NextTD = tdPhysical;
        }
        endpoint->TransferDescriptors[index - 1].IsochTransferDescriptor.NextTD = 0;
        endpoint->TransferDescriptors[0].TdIndexPrev = index - 1;
        status = OHCD_ScheduleAddEndpointPeriodic(DeviceExtension, (OHCD_ENDPOINT *)endpoint);
        if (USBD_SUCCESS(status)) {
            Urb->IsochOpenEndpoint.EndpointHandle = endpoint;
        } else {
            Urb->IsochOpenEndpoint.EndpointHandle = NULL;
            *(ULONG *)endpointMemory = OHCD_GlobalPool.IsochFreeEndpoints;
            OHCD_GlobalPool.IsochFreeEndpoints = endpointMemory;
        }
    }
    Urb->Header.Status = status;
    KfLowerIrql(oldIrql);
    return status;
}

/* Begins to close it; the end is OHCD_fIsochCompleteCloseEndpoint, when the chip has let go of the endpoint. The owners of buffers that still wait are not
   told */
extern "C" LONG __fastcall OHCD_fIsochCloseEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    OHCD_ENDPOINT *endpoint = (OHCD_ENDPOINT *)Urb->IsochCloseEndpoint.EndpointHandle;
    KIRQL oldIrql;

    oldIrql = KeRaiseIrqlToDpcLevel();
    OHCD_ScheduleRemoveEndpointPeriodic(DeviceExtension, endpoint);
    OHCD_fPauseEndpoint(DeviceExtension, endpoint);
    Urb->IsochCloseEndpoint.HcdNextClose = DeviceExtension->PendingCloses;
    DeviceExtension->PendingCloses = Urb;
    KfLowerIrql(oldIrql);
    return USBD_STATUS_PENDING;
}

// The end of closing: lets go of the pages of all buffers that still wait, the oldest first, and gives the memory back. The count ends at 0xff, one below zero; nobody reads it
// any more, because the endpoint is gone after this.
extern "C" void __fastcall OHCD_fIsochCompleteCloseEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    OHCD_ISOCH_ENDPOINT *endpoint = (OHCD_ISOCH_ENDPOINT *)Urb->CloseEndpoint.EndpointHandle;
    ULONG index = endpoint->NextFreeTD - endpoint->AttachedBuffers + endpoint->MaxAttachedBuffers;
    OHCD_ISOCH_TRANSFER_DESCRIPTOR *td;
    ULONG *endpointMemory;

    while (endpoint->AttachedBuffers--) {
        index %= endpoint->MaxAttachedBuffers;
        td = &endpoint->TransferDescriptors[index];
        index++;
        MmLockUnlockPhysicalPage(td->IsochTransferDescriptor.BufferPage0, TRUE);
        if (((td->IsochTransferDescriptor.BufferPage0 ^ td->IsochTransferDescriptor.BufferEnd) & ~(PAGE_SIZE - 1)) != 0) {      /* it goes over into a second page */
            MmLockUnlockPhysicalPage(td->IsochTransferDescriptor.BufferEnd, TRUE);
        }
    }
    endpointMemory = (ULONG *)((ULONG)endpoint - endpoint->MaxAttachedBuffers * sizeof(OHCD_ISOCH_TRANSFER_DESCRIPTOR));
    *endpointMemory = OHCD_GlobalPool.IsochFreeEndpoints;
    OHCD_GlobalPool.IsochFreeEndpoints = (ULONG)endpointMemory;
    Urb->Header.Status = USBD_STATUS_SUCCESS;
    USBD_CompleteRequest(Urb);
}

// Puts one more buffer of up to eight frames behind those that wait. Pattern says how many bytes each frame gets. While the stream runs, the buffer gets its
// frame here: the one behind the last buffer, or the next frame if that has passed already.
extern "C" USBD_STATUS __fastcall OHCD_fIsochAttachBuffer(POHCD_DEVICE_EXTENSION DeviceExtension, PURB Urb)
{
    POHCD_ISOCH_ENDPOINT endpoint = (POHCD_ISOCH_ENDPOINT)Urb->IsochAttachBuffer.EndpointHandle;
    USBD_STATUS status = USBD_STATUS_SUCCESS;
    POHCD_ISOCH_TRANSFER_DESCRIPTOR transferDescriptor;
    PUSBD_ISOCH_BUFFER_DESCRIPTOR bufferDescriptor;
    ULONG initialByteOffset, byteOffset;
    ULONG frameIndex;
    ULONG tdIndex;
    ULONG bufferSize;
    KIRQL oldIrql;

    oldIrql = KeRaiseIrqlToDpcLevel();

    if(endpoint->MaxAttachedBuffers == endpoint->AttachedBuffers)
    {
        status = USBD_STATUS_ISOCH_TOO_MANY_BUFFERS;
        goto ExitIsochAttachBuffers;
    }

    bufferDescriptor = Urb->IsochAttachBuffer.BufferDescriptor;
    tdIndex = endpoint->NextFreeTD;
    transferDescriptor =  endpoint->TransferDescriptors + tdIndex;
    endpoint->NextFreeTD = (endpoint->NextFreeTD+1)%endpoint->MaxAttachedBuffers;

    transferDescriptor->TransferComplete = bufferDescriptor->TransferComplete;
    transferDescriptor->Context = bufferDescriptor->Context;
    transferDescriptor->Endpoint = endpoint;

    transferDescriptor->IsochTransferDescriptor.DelayInterrupt = Urb->IsochAttachBuffer.InterruptDelay;

    transferDescriptor->IsochTransferDescriptor.FrameCount = bufferDescriptor->FrameCount-1;
    initialByteOffset = byteOffset = BYTE_OFFSET(bufferDescriptor->TransferBuffer);
    for(frameIndex = 0; frameIndex < bufferDescriptor->FrameCount; frameIndex++)
    {
        transferDescriptor->IsochTransferDescriptor.Offset_PSW[frameIndex] = (USHORT)(byteOffset|(OHCI_CC_NOT_ACCESSED << 12));
        byteOffset += bufferDescriptor->Pattern[frameIndex];
    }
    bufferSize = (byteOffset-initialByteOffset);

    MmLockUnlockBufferPages(bufferDescriptor->TransferBuffer, bufferSize, FALSE);
    transferDescriptor->IsochTransferDescriptor.BufferPage0 = MmGetPhysicalAddress(bufferDescriptor->TransferBuffer);
    transferDescriptor->IsochTransferDescriptor.BufferEnd = MmGetPhysicalAddress((UCHAR *)bufferDescriptor->TransferBuffer + bufferSize - 1);

    if(endpoint->Flags&OHCD_ISOCH_EDFL_CIRCULAR_DMA)
    {
        RtlCopyMemory((PVOID)(&transferDescriptor->Offsets), (PVOID)transferDescriptor->IsochTransferDescriptor.Offset_PSW, sizeof(USHORT)*8);
    }

    if(endpoint->Flags&OHCD_ISOCH_EDFL_TRANSFERING)
    {
        ULONG frame = OHCD_Get32BitFrameNumber(DeviceExtension)+1;
        if( 0 < (((LONG)endpoint->NextUnusedFrame) - ((LONG)frame)) )
        {
            frame = endpoint->NextUnusedFrame;
        }
        transferDescriptor->IsochTransferDescriptor.StartingFrame = frame;
        endpoint->NextUnusedFrame = frame + bufferDescriptor->FrameCount;
    }

    endpoint->AttachedBuffers++;

    /* The chip stops at TailP. In a full ring the place behind the last buffer is the first one, and the chip would take that for an empty ring: so the end
       stays one place back then, until OHCD_fIsochProcessTD moves it on */
    if(endpoint->AttachedBuffers != endpoint->MaxAttachedBuffers)
    {
        endpoint->HcEndpointDescriptor.TailP = transferDescriptor->IsochTransferDescriptor.NextTD;
    }

ExitIsochAttachBuffers:
    KeLowerIrql(oldIrql);
    Urb->Header.Status = status;
    USBD_CompleteRequest(Urb);
    return status;
}

// Starts the stream, at once or in a frame that the caller names (no more than 1,024 frames after the next one). Every waiting buffer gets the number of the frame in which it begins.
// `startFrame` beside `frame`, and `index` worked out in two steps, are for the compiler and our guess.
extern "C" LONG __fastcall OHCD_fIsochStartTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    LONG status = USBD_STATUS_SUCCESS;
    OHCD_ISOCH_ENDPOINT *endpoint = (OHCD_ISOCH_ENDPOINT *)Urb->IsochStartTransfer.EndpointHandle;
    ULONG frame;
    ULONG startFrame;
    LONG delta;
    UCHAR index;
    LARGE_INTEGER wait;
    KIRQL oldIrql;

    oldIrql = KeRaiseIrqlToDpcLevel();
    if (endpoint->Flags & OHCD_ISOCH_EDFL_TRANSFERING) {
        status = USBD_STATUS_ISOCH_ALREADY_STARTED;
    } else {
        frame = OHCD_Get32BitFrameNumber(DeviceExtension);
        /* It was stopped before. Only if this is just the second frame after the stop (PauseFrame) does it wait a millisecond first */
        if (endpoint->Flags & OHCD_ISOCH_EDFL_STOPPING) {
            endpoint->Flags &= ~OHCD_ISOCH_EDFL_STOPPING;
            if (endpoint->PauseFrame == frame) {
                KfLowerIrql(oldIrql);
                wait.HighPart = -1;
                wait.LowPart = (ULONG)-10000;                   /* one millisecond, in units of 100 nanoseconds */
                KeDelayExecutionThread(0, FALSE, &wait);
                oldIrql = KeRaiseIrqlToDpcLevel();
            }
            frame = OHCD_Get32BitFrameNumber(DeviceExtension);
        }
        if ((endpoint->Flags & OHCD_ISOCH_EDFL_CIRCULAR_DMA) && endpoint->MaxAttachedBuffers != endpoint->AttachedBuffers) {
            status = USBD_STATUS_ISOCH_ATTACH_MORE_BUFFERS;
        } else {
            startFrame = frame + 1;
            if (!(Urb->IsochStartTransfer.Flags & USBD_ISOCH_START_AT_ONCE)) {
                delta = Urb->IsochStartTransfer.FrameNumber - startFrame;
                if (delta < 0 || delta > 1024) {
                    status = USBD_STATUS_BAD_START_FRAME;
                    goto done;
                }
                startFrame = Urb->IsochStartTransfer.FrameNumber;
            }
            /* the oldest buffer that waits */
            index = endpoint->MaxAttachedBuffers - endpoint->AttachedBuffers + endpoint->NextFreeTD;
            index %= endpoint->MaxAttachedBuffers;
            do {
                endpoint->TransferDescriptors[index].IsochTransferDescriptor.StartingFrame = startFrame;
                startFrame += endpoint->TransferDescriptors[index].IsochTransferDescriptor.FrameCount + 1;
                index = (index + 1) % endpoint->MaxAttachedBuffers;
            } while (index != endpoint->NextFreeTD);
            endpoint->HcEndpointDescriptor.Control.Skip = 0;
            endpoint->Flags |= OHCD_ISOCH_EDFL_TRANSFERING;
            endpoint->NextUnusedFrame = startFrame;
        }
    }
done:
    KfLowerIrql(oldIrql);
    Urb->Header.Status = status;
    USBD_CompleteRequest(Urb);
    return status;
}

/* Stops the stream. The buffers stay attached, and the stream can be started again */
extern "C" LONG __fastcall OHCD_fIsochStopTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    OHCD_ISOCH_ENDPOINT *endpoint = (OHCD_ISOCH_ENDPOINT *)Urb->IsochStopTransfer.EndpointHandle;
    LONG status = USBD_STATUS_SUCCESS;
    KIRQL oldIrql;

    oldIrql = KeRaiseIrqlToDpcLevel();
    if (endpoint->Flags & OHCD_ISOCH_EDFL_TRANSFERING) {
        endpoint->HcEndpointDescriptor.Control.Skip = 1;
        endpoint->PauseFrame = OHCD_Get32BitFrameNumber(DeviceExtension) + 2;
        endpoint->Flags &= ~OHCD_ISOCH_EDFL_TRANSFERING;
        endpoint->Flags |= OHCD_ISOCH_EDFL_STOPPING;
    } else {
        status = USBD_STATUS_ISOCH_NOT_STARTED;
    }
    KfLowerIrql(oldIrql);
    Urb->Header.Status = status;
    USBD_CompleteRequest(Urb);
    return status;
}

// The chip is through with one buffer: tells its owner how it went. In a loop the buffer goes to the end of the row again; else its pages are let go.
// The chip stops at the descriptor in TailP. A full ring had to keep one back there; now that one place is free, the row may go on to its end.
extern "C" void __fastcall OHCD_fIsochProcessTD(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ISOCH_TRANSFER_DESCRIPTOR *TransferDescriptor)
{
    OHCD_ISOCH_ENDPOINT *endpoint = TransferDescriptor->Endpoint;
    USBD_ISOCH_TRANSFER_STATUS transferStatus;
    void (__stdcall *transferComplete)(USBD_ISOCH_TRANSFER_STATUS *, PVOID);
    PVOID callbackContext;
    ULONG tdPhysical;
    ULONG frame;
    BOOLEAN wasFull;

    transferStatus.Status = TransferDescriptor->IsochTransferDescriptor.ConditionCode;
    transferStatus.FrameCount = TransferDescriptor->IsochTransferDescriptor.FrameCount + 1;
    TransferDescriptor->IsochTransferDescriptor.NextTD = 0;
    memcpy(transferStatus.PacketStatus, TransferDescriptor->IsochTransferDescriptor.Offset_PSW, sizeof(transferStatus.PacketStatus));
    callbackContext = TransferDescriptor->Context;
    transferComplete = TransferDescriptor->TransferComplete;
    tdPhysical = (ULONG)TransferDescriptor - OHCD_GlobalPool.VirtualToPhysical;
    endpoint->TransferDescriptors[TransferDescriptor->TdIndexPrev].IsochTransferDescriptor.NextTD = tdPhysical;
    if (endpoint->Flags & OHCD_ISOCH_EDFL_CIRCULAR_DMA) {
        frame = OHCD_Get32BitFrameNumber(DeviceExtension) + 1;
        if ((LONG)(endpoint->NextUnusedFrame - frame) >= 0) {
            frame = endpoint->NextUnusedFrame;
        }
        TransferDescriptor->IsochTransferDescriptor.StartingFrame = frame;
        endpoint->NextUnusedFrame = TransferDescriptor->IsochTransferDescriptor.FrameCount + frame + 1;
        memcpy(TransferDescriptor->IsochTransferDescriptor.Offset_PSW, TransferDescriptor->Offsets, sizeof(TransferDescriptor->Offsets));
        endpoint->NextFreeTD = (endpoint->NextFreeTD + 1) % endpoint->MaxAttachedBuffers;
        wasFull = TRUE;
    } else {
        MmLockUnlockPhysicalPage(TransferDescriptor->IsochTransferDescriptor.BufferPage0, TRUE);
        if (((TransferDescriptor->IsochTransferDescriptor.BufferPage0 ^ TransferDescriptor->IsochTransferDescriptor.BufferEnd) & ~(PAGE_SIZE - 1)) != 0) {
            MmLockUnlockPhysicalPage(TransferDescriptor->IsochTransferDescriptor.BufferEnd, TRUE);
        }
        wasFull = endpoint->AttachedBuffers == endpoint->MaxAttachedBuffers;
        endpoint->AttachedBuffers--;
    }
    if (wasFull) {
        endpoint->HcEndpointDescriptor.TailP = tdPhysical;
    }
    transferComplete(&transferStatus, callbackContext);
}
