/* Cuts a request into transfer descriptors and hands them to the USB chip. It comes in at OHCD_fQueueTransferRequest, which puts it into a queue
   (OHCD_fQueue...), and leaves the queue when enough descriptors are free (OHCD_fProgram...): at once, or when OHCD_fCreditTDQuota (isr.cpp) gives one back.
   OHCD_fProgramTransfer does the cutting.
   A control transfer is the question (OHCD_TD_SETUP; its 8 bytes lie in a second descriptor, which serves only as memory), the data if there are any
   (OHCD_TD_DATA), and an empty packet the other way that closes it (OHCD_TD_STATUS). All others are only data. Behind the last one stands an empty
   descriptor (OHCD_TD_EMPTY): the chip stops in front of it, and the next request begins by filling it in.
   (The reference: Usb/transfer.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "ohcd.h"

extern "C" {
__declspec(dllimport) ULONG __stdcall MmGetPhysicalAddress(PVOID BaseAddress);
__declspec(dllimport) void __stdcall MmLockUnlockBufferPages(PVOID BaseAddress, ULONG NumberOfBytes, BOOLEAN UnlockPages);
USHORT __fastcall OHCD_fGetTDsRequired(URB *Urb, OHCD_ENDPOINT *Endpoint);
ULONG __fastcall OHCD_fMapTransfer(PVOID *CurrentVa, ULONG *BytesRemaining, ULONG *BytesMapped);
void __fastcall OHCD_fProgramTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint, URB *Urb);
void __fastcall OHCD_fProgramInterruptTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
void __fastcall OHCD_fProgramBulkTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension);
void __fastcall OHCD_fProgramControlTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension);
LONG __fastcall OHCD_fQueueInterruptTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint, URB *Urb);
LONG __fastcall OHCD_fQueueBulkTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
LONG __fastcall OHCD_fQueueControlTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
}

// Takes a descriptor off the list of the free ones. A slip of the original: with an empty list it goes on and writes close to address 0.
extern "C" __inline OHCD_TRANSFER_DESCRIPTOR *__stdcall OHCD_PoolAllocateTD(UCHAR HostControllerNumber)
{
    OHCD_TRANSFER_DESCRIPTOR *td = OHCD_GlobalPool.FreeTDs;

    if (td != NULL) {
        OHCD_GlobalPool.FreeTDs = td->NextFree;
    }
    td->HcTransferDescriptor.Format = 0;
    td->HostControllerNumber = HostControllerNumber;
    return td;
}

/* This and the next take so many descriptors from the share of the control requests, or of the bulk requests. Returns FALSE if there are not enough left;
   then nothing is taken */
extern "C" __inline BOOL __stdcall OHCD_PoolDebitControlTDQuota(USHORT Count)
{
    if (OHCD_GlobalPool.ControlQuotaRemaining < Count) {
        return FALSE;
    }
    OHCD_GlobalPool.ControlQuotaRemaining -= Count;
    return TRUE;
}

extern "C" __inline BOOL __stdcall OHCD_PoolDebitBulkTDQuota(USHORT Count)
{
    if (OHCD_GlobalPool.BulkQuotaRemaining < Count) {
        return FALSE;
    }
    OHCD_GlobalPool.BulkQuotaRemaining -= Count;
    return TRUE;
}

// How many descriptors a request needs: one for each packet, and three more for a control transfer (the question, its 8 bytes, the closing packet).
extern "C" USHORT __fastcall OHCD_fGetTDsRequired(URB *Urb, OHCD_ENDPOINT *Endpoint)
{
    USHORT numTDsRequired = 0;
    USHORT maxPacketSize = Endpoint->HcEndpointDescriptor.Control.MaximumPacketSize;

    if (Urb->CommonTransfer.TransferBufferLength != 0) {
        numTDsRequired = (USHORT)(Urb->CommonTransfer.TransferBufferLength / maxPacketSize);
        if (Urb->CommonTransfer.TransferBufferLength % maxPacketSize != 0) {
            numTDsRequired++;
        }
    }
    if (Endpoint->EndpointType == USB_ENDPOINT_TYPE_CONTROL) {
        numTDsRequired += 3;
    }
    return numTDsRequired;
}

/* The next piece of the data that lies in one page: returns its physical address, puts its length into BytesMapped, and moves CurrentVa and BytesRemaining
   on behind it */
extern "C" ULONG __fastcall OHCD_fMapTransfer(PVOID *CurrentVa, ULONG *BytesRemaining, ULONG *BytesMapped)
{
    ULONG physical = MmGetPhysicalAddress(*CurrentVa);

    *BytesMapped = PAGE_SIZE - BYTE_OFFSET(*CurrentVa);
    if (*BytesMapped > *BytesRemaining) {
        *BytesMapped = *BytesRemaining;
    }
    *BytesRemaining -= *BytesMapped;
    *CurrentVa = (UCHAR *)*CurrentVa + *BytesMapped;
    return physical;
}

// Cuts a request into descriptors, one for each packet, and puts them behind those that the endpoint has. A packet that lies across the border of two pages takes what is left of
// the first page (prevPageResidual...) and the rest from the second; a descriptor can name two pages.
// The order in which the fields are set, and the block round firstTD and setupBuffer, are for the compiler and our guess: they decide which stores become one and where on the stack things lie.
// A slip of the original: a request without data that is no control transfer would write close to address 0 (previousTD).
extern "C" void __fastcall OHCD_fProgramTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint, URB *Urb)
{
    ULONG maxPacketSize = Endpoint->HcEndpointDescriptor.Control.MaximumPacketSize;
    ULONG bytesRemaining = Urb->CommonTransfer.TransferBufferLength;
    ULONG bytesMapped = 0;
    UCHAR hostControllerNumber = DeviceExtension->HostControllerNumber;
    UCHAR dataToggle = 0;
    ULONG prevPageResidualPa = 0;
    ULONG prevPageResidualBytes = 0;
    OHCD_TRANSFER_DESCRIPTOR *previousTD = NULL;
    OHCD_TRANSFER_DESCRIPTOR *td;
    PVOID currentVa;
    ULONG currentPa;

    Endpoint->QueuedUrbCount--;
    Endpoint->ProgrammedUrbCount++;
    Urb->CommonTransfer.Hca.HcdUrbFlags = (Urb->CommonTransfer.Hca.HcdUrbFlags & ~OHCD_URB_QUEUED) | OHCD_URB_PROGRAMMED;
    /* the first descriptor is the empty one that the last request left behind; an endpoint that is new or was emptied has none */
    if (Endpoint->HcEndpointDescriptor.TailP != 0) {
        td = (OHCD_TRANSFER_DESCRIPTOR *)(Endpoint->HcEndpointDescriptor.TailP + OHCD_GlobalPool.VirtualToPhysical);
    } else {
        td = OHCD_PoolAllocateTD(hostControllerNumber);
        Endpoint->HcEndpointDescriptor.HeadPHaltCarry = (td->PhysicalAddress & ~0xF) | (Endpoint->HcEndpointDescriptor.HeadPHaltCarry & 0xF);
    }
    {
        OHCD_TRANSFER_DESCRIPTOR *firstTD = td;
        OHCD_TRANSFER_DESCRIPTOR *setupBuffer;

        if (Endpoint->EndpointType == USB_ENDPOINT_TYPE_CONTROL) {
            setupBuffer = OHCD_PoolAllocateTD(OHCD_TD_SETUP_BUFFER - hostControllerNumber);
            ((ULONG *)setupBuffer)[0] = *(ULONG *)&Urb->ControlTransfer.SetupPacket;
            ((ULONG *)setupBuffer)[1] = *((ULONG *)&Urb->ControlTransfer.SetupPacket + 1);
            td = OHCD_PoolAllocateTD(hostControllerNumber);
            firstTD->HcTransferDescriptor.ConditionCode = OHCI_CC_NOT_ACCESSED;
            firstTD->HcTransferDescriptor.ErrorCount = 0;
            dataToggle = OHCI_TD_DATA0;                         /* the data begin with the other kind, OHCI_TD_DATA1, and take turns from there */
            firstTD->HcTransferDescriptor.DataToggle = dataToggle;
            firstTD->HcTransferDescriptor.DelayInterrupt = USBD_DELAY_INTERRUPT_NONE;
            firstTD->HcTransferDescriptor.Direction_PID = OHCI_TD_DIRECTION_SETUP;
            firstTD->HcTransferDescriptor.BufferRounding = 0;
            firstTD->HcTransferDescriptor.CurrentBufferPointer = setupBuffer->PhysicalAddress;
            firstTD->HcTransferDescriptor.NextTD = td->PhysicalAddress;
            firstTD->HcTransferDescriptor.BufferEnd = setupBuffer->PhysicalAddress + sizeof(USB_CONTROL_SETUP_PACKET) - 1;
            firstTD->Endpoint = Endpoint;
            firstTD->Flags = 0;
            firstTD->Type = OHCD_TD_SETUP;
            firstTD->Bytes = 0;
            firstTD->Urb = Urb;
        }
    }
    if (bytesRemaining != 0) {
        MmLockUnlockBufferPages(Urb->CommonTransfer.TransferBuffer, bytesRemaining, FALSE);
        currentVa = Urb->CommonTransfer.TransferBuffer;
    } else {
        Urb->CommonTransfer.TransferDirection = USB_TRANSFER_DIRECTION_OUT;     /* so that the closing packet comes from the device */
    }
    if (bytesRemaining != 0) {
        do {
            /* one turn for each page; as many packets as it fills, and in the last page also what is left */
            currentPa = OHCD_fMapTransfer(&currentVa, &bytesRemaining, &bytesMapped);
            while (prevPageResidualBytes + bytesMapped >= maxPacketSize || (bytesMapped != 0 && bytesRemaining == 0)) {
                if (prevPageResidualBytes != 0) {
                    ULONG needed = maxPacketSize - prevPageResidualBytes;

                    td->HcTransferDescriptor.CurrentBufferPointer = prevPageResidualPa;
                    if (bytesMapped < needed) {
                        needed = bytesMapped;
                    }
                    currentPa += needed;
                    td->Bytes = (UCHAR)(prevPageResidualBytes + needed);
                    bytesMapped -= needed;
                    prevPageResidualBytes = 0;
                } else {
                    td->HcTransferDescriptor.CurrentBufferPointer = currentPa;
                    if (bytesMapped < maxPacketSize) {
                        currentPa += bytesMapped;
                        td->Bytes = (UCHAR)bytesMapped;
                        bytesMapped = 0;
                    } else {
                        currentPa += maxPacketSize;
                        td->Bytes = (UCHAR)maxPacketSize;
                        bytesMapped -= maxPacketSize;
                    }
                }
                td->HcTransferDescriptor.BufferEnd = currentPa - 1;
                td->Endpoint = Endpoint;
                td->Flags = 0;
                td->Type = OHCD_TD_DATA;
                td->HcTransferDescriptor.BufferRounding = 0;
                td->HcTransferDescriptor.ConditionCode = OHCI_CC_NOT_ACCESSED;
                dataToggle ^= 1;                                /* without a question 1, 0, 1 ...: then the chip goes by the endpoint's own count */
                td->HcTransferDescriptor.DataToggle = dataToggle;
                td->HcTransferDescriptor.DelayInterrupt = USBD_DELAY_INTERRUPT_NONE;
                td->HcTransferDescriptor.Direction_PID = Urb->CommonTransfer.TransferDirection;
                td->HcTransferDescriptor.ErrorCount = 0;
                td->Urb = Urb;
                previousTD = td;
                td = OHCD_PoolAllocateTD(hostControllerNumber);
                previousTD->HcTransferDescriptor.NextTD = td->PhysicalAddress;
            }
            prevPageResidualPa = currentPa;
            prevPageResidualBytes = bytesMapped;
        } while (bytesRemaining != 0);
        if (previousTD != NULL && Urb->CommonTransfer.ShortTransferOK) {
            previousTD->HcTransferDescriptor.BufferRounding = 1;
        }
    }
    if (Endpoint->EndpointType == USB_ENDPOINT_TYPE_CONTROL) {
        td->HcTransferDescriptor.BufferRounding = 0;
        /* the closing packet goes against the data */
        td->HcTransferDescriptor.Direction_PID = (Urb->CommonTransfer.TransferDirection != USB_TRANSFER_DIRECTION_IN) + 1;
        td->HcTransferDescriptor.DelayInterrupt = Urb->CommonTransfer.InterruptDelay;
        td->HcTransferDescriptor.DataToggle = OHCI_TD_DATA1;
        td->HcTransferDescriptor.ConditionCode = OHCI_CC_NOT_ACCESSED;
        td->HcTransferDescriptor.ErrorCount = 0;
        td->HcTransferDescriptor.CurrentBufferPointer = 0;
        td->HcTransferDescriptor.BufferEnd = 0;
        previousTD = td;
        td->Endpoint = Endpoint;
        td->Flags = OHCD_TD_FLAG_LAST;
        td->Type = OHCD_TD_STATUS;
        td->Urb = Urb;
        td->Bytes = 0;
        td = OHCD_PoolAllocateTD(hostControllerNumber);
        previousTD->HcTransferDescriptor.NextTD = td->PhysicalAddress;
    } else {
        previousTD->HcTransferDescriptor.DelayInterrupt = Urb->CommonTransfer.InterruptDelay;
        previousTD->Flags = OHCD_TD_FLAG_LAST;
    }
    td->Type = OHCD_TD_EMPTY;
    Urb->CommonTransfer.Hca.HcdOriginalLength = (USHORT)Urb->CommonTransfer.TransferBufferLength;
    Urb->CommonTransfer.TransferBufferLength = 0;               /* from here on it counts the bytes that were moved */
    Endpoint->HcEndpointDescriptor.TailP = td->PhysicalAddress; /* with this the chip has the request */
    if (Endpoint->PendingPauseCount == 0) {
        Endpoint->HcEndpointDescriptor.Control.Skip = 0;
    }
    if (Endpoint->EndpointType == USB_ENDPOINT_TYPE_CONTROL) {
        DeviceExtension->OperationalRegisters->HcCommandStatus.ul = OHCI_COMMAND_CONTROL_LIST_FILLED;
    } else if (Endpoint->EndpointType == USB_ENDPOINT_TYPE_BULK) {
        DeviceExtension->OperationalRegisters->HcCommandStatus.ul = OHCI_COMMAND_BULK_LIST_FILLED;
    }
}

// Hands the waiting requests of an endpoint for reports to the chip, as long as it has no more than three descriptors there.
extern "C" void __fastcall OHCD_fProgramInterruptTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint)
{
    while (Endpoint->PendingUrbHeadP != NULL) {
        URB *urb = Endpoint->PendingUrbHeadP;

        if (Endpoint->TDInUseCount + urb->CommonTransfer.Hca.HcdTDCount > HCD_INTERRUPT_TD_QUOTA) {
            break;
        }
        Endpoint->PendingUrbHeadP = urb->CommonTransfer.Hca.HcdUrbLink;
        if (Endpoint->PendingUrbHeadP == NULL) {
            Endpoint->PendingUrbTailP = NULL;
        }
        Endpoint->TDInUseCount += urb->CommonTransfer.Hca.HcdTDCount;
        OHCD_fProgramTransfer(DeviceExtension, Endpoint, urb);
    }
}

// Hands the waiting bulk requests to the chip, as long as their share of the descriptors lasts.
extern "C" void __fastcall OHCD_fProgramBulkTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension)
{
    while (DeviceExtension->BulkUrbHeadP != NULL) {
        URB *urb = DeviceExtension->BulkUrbHeadP;

        /* (BOOLEAN), here and in the next function: the program asks only the lowest byte of the answer */
        if (!(BOOLEAN)OHCD_PoolDebitBulkTDQuota(urb->CommonTransfer.Hca.HcdTDCount)) {
            break;
        }
        DeviceExtension->BulkUrbHeadP = urb->CommonTransfer.Hca.HcdUrbLink;
        if (DeviceExtension->BulkUrbHeadP == NULL) {
            DeviceExtension->BulkUrbTailP = NULL;
        }
        OHCD_fProgramTransfer(DeviceExtension, (OHCD_ENDPOINT *)urb->CommonTransfer.EndpointHandle, urb);
    }
}

// The same for the control requests.
extern "C" void __fastcall OHCD_fProgramControlTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension)
{
    while (DeviceExtension->ControlUrbHeadP != NULL) {
        URB *urb = DeviceExtension->ControlUrbHeadP;

        if (!(BOOLEAN)OHCD_PoolDebitControlTDQuota(urb->CommonTransfer.Hca.HcdTDCount)) {
            break;
        }
        DeviceExtension->ControlUrbHeadP = urb->CommonTransfer.Hca.HcdUrbLink;
        if (DeviceExtension->ControlUrbHeadP == NULL) {
            DeviceExtension->ControlUrbTailP = NULL;
        }
        OHCD_fProgramTransfer(DeviceExtension, (OHCD_ENDPOINT *)urb->CommonTransfer.EndpointHandle, urb);
    }
}

/* The three "queue" functions put a request at the end of its queue and see at once whether the chip can have it. One that would need more descriptors than
   its share ever has is refused */
extern "C" LONG __fastcall OHCD_fQueueInterruptTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint, URB *Urb)
{
    if (Urb->CommonTransfer.Hca.HcdTDCount > HCD_INTERRUPT_TD_QUOTA) {
        return USBD_STATUS_TRANSFER_TOO_LONG;
    }
    if (Endpoint->PendingUrbTailP != NULL) {
        Endpoint->PendingUrbTailP->CommonTransfer.Hca.HcdUrbLink = Urb;
    } else {
        Endpoint->PendingUrbHeadP = Urb;
    }
    Endpoint->PendingUrbTailP = Urb;
    OHCD_fProgramInterruptTransfer(DeviceExtension, Endpoint);
    return USBD_STATUS_PENDING;
}

extern "C" LONG __fastcall OHCD_fQueueBulkTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    if (Urb->CommonTransfer.Hca.HcdTDCount > OHCD_GlobalPool.BulkQuota) {
        return USBD_STATUS_TRANSFER_TOO_LONG;
    }
    if (DeviceExtension->BulkUrbHeadP != NULL) {
        DeviceExtension->BulkUrbTailP->CommonTransfer.Hca.HcdUrbLink = Urb;
    } else {
        DeviceExtension->BulkUrbHeadP = Urb;
    }
    DeviceExtension->BulkUrbTailP = Urb;
    OHCD_fProgramBulkTransfer(DeviceExtension);
    return USBD_STATUS_PENDING;
}

extern "C" LONG __fastcall OHCD_fQueueControlTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    if (Urb->CommonTransfer.Hca.HcdTDCount > OHCD_GlobalPool.ControlQuota) {
        return USBD_STATUS_TRANSFER_TOO_LONG;
    }
    if (DeviceExtension->ControlUrbHeadP != NULL) {
        DeviceExtension->ControlUrbTailP->CommonTransfer.Hca.HcdUrbLink = Urb;
    } else {
        DeviceExtension->ControlUrbHeadP = Urb;
    }
    DeviceExtension->ControlUrbTailP = Urb;
    OHCD_fProgramControlTransfer(DeviceExtension);
    return USBD_STATUS_PENDING;
}

/* A control, bulk or interrupt transfer. Returns USBD_STATUS_PENDING if it was taken; the end comes from OHCD_IsrDpc */
extern "C" LONG __fastcall OHCD_fQueueTransferRequest(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    OHCD_ENDPOINT *endpoint = (OHCD_ENDPOINT *)Urb->CommonTransfer.EndpointHandle;
    LONG status;
    KIRQL oldIrql;

    Urb->CommonTransfer.Hca.HcdTDCount = OHCD_fGetTDsRequired(Urb, endpoint);
    oldIrql = KeRaiseIrqlToDpcLevel();
    endpoint->QueuedUrbCount++;
    Urb->CommonTransfer.Hca.HcdUrbLink = NULL;
    Urb->CommonTransfer.Hca.HcdUrbFlags = OHCD_URB_QUEUED;
    switch (endpoint->EndpointType) {
    case USB_ENDPOINT_TYPE_CONTROL:
        status = OHCD_fQueueControlTransfer(DeviceExtension, Urb);
        break;
    case USB_ENDPOINT_TYPE_BULK:
        status = OHCD_fQueueBulkTransfer(DeviceExtension, Urb);
        break;
    case USB_ENDPOINT_TYPE_INTERRUPT:
        status = OHCD_fQueueInterruptTransfer(DeviceExtension, endpoint, Urb);
        break;
    default:
        status = USBD_STATUS_REQUEST_FAILED;
        break;
    }
    if (USBD_ERROR(status)) {
        Urb->CommonTransfer.Hca.HcdUrbFlags = 0;
        endpoint->QueuedUrbCount--;
    }
    KfLowerIrql(oldIrql);
    return status;
}
