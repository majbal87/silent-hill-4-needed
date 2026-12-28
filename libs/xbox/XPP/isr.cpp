/* What happens when the USB chip calls. OHCD_InterruptService runs at once, deals with two small reasons, notes the others and orders OHCD_IsrDpc, which
   does the work a little later, at a level where the rest of the driver cannot run in between.
   Finished descriptors are taken off the chip's list. Each goes back to the pool, and the last one of a request completes it (OHCD_fProcessDoneTD,
   OHCD_fProcessFailedTD); those of a steady stream go to isoch.cpp.
   Requests that are to be called off and endpoints that are to be emptied or closed have to wait until the chip has let go of the endpoint, one frame after
   OHCD_fPauseEndpoint. The three functions OHCD_fProcess...PendingList do what is ready; if something is left, the chip is told to call again at the start of
   the next frame.
   Changes at the chip's own sockets go to roothub.cpp.
   Beside that OHCD_IsrDpc keeps the length of the frames in step with the sound chip (OHCD_FollowSoundClock).
   (The reference: Usb/isr.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "ohcd.h"

extern "C" {
__declspec(dllimport) void __stdcall MmLockUnlockBufferPages(PVOID BaseAddress, ULONG NumberOfBytes, BOOLEAN UnlockPages);
__declspec(dllimport) BOOLEAN __stdcall KeInsertQueueDpc(KDPC *Dpc, PVOID SystemArgument1, PVOID SystemArgument2);
void __fastcall OHCD_fProgramControlTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension);
void __fastcall OHCD_fProgramBulkTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension);
void __fastcall OHCD_fProgramInterruptTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
void __fastcall OHCD_RootHubProcessInterrupt(OHCD_DEVICE_EXTENSION *DeviceExtension);
void __fastcall OHCD_fIsochProcessTD(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_TRANSFER_DESCRIPTOR *TransferDescriptor);
void __fastcall OHCD_fIsochCompleteCloseEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
void __fastcall OHCD_fCompleteRequest(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint, URB *Urb);
void __fastcall OHCD_fCreditTDQuota(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
void __fastcall OHCD_fProcessFailedTD(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_TRANSFER_DESCRIPTOR *TD);
void __fastcall OHCD_fProcessDoneTD(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_TRANSFER_DESCRIPTOR *TD);
void __fastcall OHCD_fCleanEndpointTDs(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
}

extern "C" {
void __cdecl _disable(void);
void __cdecl _enable(void);
}
#pragma intrinsic(_disable, _enable)

ULONG IsrEntryCount;                            /* nothing in this program reads it */

/* The interrupt itself. Returns whether it was the chip's. The chip's interrupts stay off until OHCD_IsrDpc has run, or are switched on again here if there
   is nothing for it to do */
extern "C" BOOLEAN __stdcall OHCD_InterruptService(KINTERRUPT *Interrupt, PVOID ServiceContext)
{
    OHCD_DEVICE_EXTENSION *deviceExtension = (OHCD_DEVICE_EXTENSION *)ServiceContext;
    OHCI_OPERATIONAL_REGISTERS *registers = deviceExtension->OperationalRegisters;
    ULONG enabled;
    ULONG signaled;

    IsrEntryCount++;
    enabled = registers->HcInterruptEnable;
    signaled = registers->HcInterruptStatus & enabled;
    if (signaled != 0 && (enabled & OHCI_INTERRUPT_MASTER)) {
        registers->HcInterruptDisable = OHCI_INTERRUPT_MASTER;
        if (signaled & OHCI_INTERRUPT_SCHEDULING_OVERRUN) {
            registers->HcInterruptStatus = OHCI_INTERRUPT_SCHEDULING_OVERRUN;
            signaled &= ~OHCI_INTERRUPT_SCHEDULING_OVERRUN;
        }
        if (signaled & OHCI_INTERRUPT_FRAME_OVERFLOW) {
            /* the highest bit of the chip's counter has changed: this puts the same bit into FrameHighPart and carries over */
            ULONG frame = deviceExtension->HCCA->FrameNumber;
            deviceExtension->FrameHighPart = deviceExtension->FrameHighPart - ((frame ^ deviceExtension->FrameHighPart) & 0x8000) + 0x10000;
            registers->HcInterruptStatus = OHCI_INTERRUPT_FRAME_OVERFLOW;
            signaled &= ~OHCI_INTERRUPT_FRAME_OVERFLOW;
        }
        if (signaled != 0) {
            deviceExtension->IsrDpc_Context.InterruptsSignaled = signaled;
            KeInsertQueueDpc(&deviceExtension->IsrDpc, 0, 0);
        } else {
            deviceExtension->OperationalRegisters->HcInterruptEnable = OHCI_INTERRUPT_MASTER;
        }
        return TRUE;
    }
    return FALSE;
}

/* The number of the frame (a millisecond) since the start. FrameHighPart has the bits from 15 on; if bit 15 of the counter is another one already, the
   interrupt for it has not been served yet, and the last term adds what it will add */
extern "C" ULONG __fastcall OHCD_Get32BitFrameNumber(OHCD_DEVICE_EXTENSION *DeviceExtension)
{
    ULONG high = DeviceExtension->FrameHighPart;
    ULONG frame = DeviceExtension->HCCA->FrameNumber;

    return ((frame & 0x7FFF) | high) + ((frame ^ high) & 0x8000);
}

/* Keeps the milliseconds of the USB chip as long as those of the sound chip, so that sound over USB (the headset) neither runs dry nor piles up: compares the two clocks, from 20 frames after the last change
   on at each call, and makes the frame one bit longer or shorter when they drift apart. That it serves the headset is our reading; the bytes only show the two clocks. All names here are ours.
   The interrupts are off while both clocks are read (cli and sti; the compiler has the two functions built in) */
#define SAMPLES_PER_FRAME 48
#define FRAMES_BEFORE_CHECK 20
#define FRAMES_WITHOUT_CHANGE 25000             /* a drift that stays is corrected once more after so many frames */
#define FRAME_LENGTH_MAX 0x2EE1                 /* a frame of 12,000 bits, which the standard asks for, is 0x2EDF here: the register holds one less */
#define FRAME_LENGTH_MIN 0x2ED1

/* The two clocks jumped, or are compared for the first time: what they show now is the new start */
#define OHCD_START_COMPARING(_DeviceExtension_, _Difference_, _Frame_) \
    { \
        (_DeviceExtension_)->ClockDrift = 0; \
        (_DeviceExtension_)->ClockStart = (_Difference_); \
        (_DeviceExtension_)->ClockCheckFrame = (_Frame_); \
    }

extern "C" void __fastcall OHCD_FollowSoundClock(OHCD_DEVICE_EXTENSION *DeviceExtension)
{
    ULONG high = DeviceExtension->FrameHighPart;
    ULONG low;
    ULONG samples;
    ULONG frame;
    ULONG elapsed;
    LONG difference;
    LONG drift;                                 /* in milliseconds, since the start */
    LONG oldDrift;
    LONG change;
    HC_FRAME_INTERVAL interval;

    _disable();
    low = DeviceExtension->HCCA->FrameNumber;
    samples = SOUND_SAMPLE_COUNTER;
    _enable();
    frame = ((low & 0x7FFF) | high) + ((low ^ high) & 0x8000);
    elapsed = frame - DeviceExtension->ClockCheckFrame;
    if (elapsed < FRAMES_BEFORE_CHECK) {
        return;
    }
    difference = frame * SAMPLES_PER_FRAME - samples;
    if (DeviceExtension->ClockStart == 0) {
        OHCD_START_COMPARING(DeviceExtension, difference, frame);
        return;
    }
    drift = difference - DeviceExtension->ClockStart;
    /* cut to whole milliseconds; with this a negative drift counts from 95 samples on, a positive one from 48 */
    if (drift < 0) {
        drift += SAMPLES_PER_FRAME - 1;
    }
    drift /= SAMPLES_PER_FRAME;
    oldDrift = DeviceExtension->ClockDrift;
    change = drift - oldDrift;
    if (change == 0) {
        if (drift == 0 || elapsed <= FRAMES_WITHOUT_CHANGE) {
            return;
        }
        DeviceExtension->ClockCheckFrame = frame;
    } else {
        DeviceExtension->ClockDrift = drift;
        DeviceExtension->ClockCheckFrame = frame;
        /* Two questions with the same lines behind them: for the compiler and our guess. With `> 3 || < -3` in one question the bytes are others. */
        if (change > 3) {
            OHCD_START_COMPARING(DeviceExtension, difference, frame);
            return;
        }
        if (change < -3) {
            OHCD_START_COMPARING(DeviceExtension, difference, frame);
            return;
        }
        /* Nothing to do while the drift gets smaller */
        if (drift == 0 || !((change > 0 && oldDrift >= 0) || (change < 0 && oldDrift <= 0))) {
            return;
        }
    }
    interval = DeviceExtension->OperationalRegisters->HcFmInterval;
    if (drift > 0) {                            /* the frames run ahead of the samples: make them longer */
        if (interval.FrameInterval < FRAME_LENGTH_MAX) {
            interval.FrameInterval++;
        }
    } else {
        if (interval.FrameInterval > FRAME_LENGTH_MIN) {
            interval.FrameInterval--;
        }
    }
    interval.FrameIntervalToggle ^= 1;                                          /* the chip takes the new length when this bit changes */
    DeviceExtension->OperationalRegisters->HcFmInterval = interval;
}

/* A request that the chip had is over, well or not (its Status is set already): lets go of the memory of its data and tells its owner. The owner may send
   the next request from within that call */
extern "C" void __fastcall OHCD_fCompleteRequest(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint, URB *Urb)
{
    Endpoint->ProgrammedUrbCount--;
    if (Urb->CommonTransfer.TransferBuffer != NULL) {
        MmLockUnlockBufferPages(Urb->CommonTransfer.TransferBuffer, Urb->CommonTransfer.Hca.HcdOriginalLength, TRUE);
    }
    /* It was to be called off but ended before that, by itself or because its endpoint was emptied: nobody need wait for it any more.
       OHCD_fProcessCancelPendingList has taken its request off the list before it comes here, so it is not found then */
    if (Urb->CommonTransfer.Hca.HcdUrbFlags & OHCD_URB_CANCELED) {
        URB *previous = NULL;
        URB *current = DeviceExtension->PendingCancels;

        while (current != NULL && Urb != current) {
            previous = current;
            current = current->CommonTransfer.Hca.HcdUrbLink;
        }
        if (current != NULL) {
            if (previous == NULL) {
                DeviceExtension->PendingCancels = current->CommonTransfer.Hca.HcdUrbLink;
            } else {
                previous->CommonTransfer.Hca.HcdUrbLink = current->CommonTransfer.Hca.HcdUrbLink;
            }
            current->CommonTransfer.Hca.HcdUrbLink = NULL;
            if (--Endpoint->PendingPauseCount == 0) {
                Endpoint->Flags &= ~OHCD_ENDPOINT_FLAG_PAUSING;
                Endpoint->HcEndpointDescriptor.Control.Skip = 0;
            }
        }
    }
    Urb->CommonTransfer.Hca.HcdUrbFlags |= OHCD_URB_DONE;
    USBD_CompleteRequest(Urb);
}

/* A descriptor of this endpoint is free again: counts it, and sees whether a request that waits fits in now */
extern "C" void __fastcall OHCD_fCreditTDQuota(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint)
{
    switch (Endpoint->EndpointType) {
    case USB_ENDPOINT_TYPE_CONTROL:
        OHCD_GlobalPool.ControlQuotaRemaining++;
        OHCD_fProgramControlTransfer(DeviceExtension);
        break;
    case USB_ENDPOINT_TYPE_BULK:
        OHCD_GlobalPool.BulkQuotaRemaining++;
        OHCD_fProgramBulkTransfer(DeviceExtension);
        break;
    case USB_ENDPOINT_TYPE_INTERRUPT:
        Endpoint->TDInUseCount--;
        OHCD_fProgramInterruptTransfer(DeviceExtension, Endpoint);
        break;
    }
}

// A descriptor came back with an error, or with less data than was asked for (code 9), which is no error if the caller allows it. The rest of the request's descriptors
// go back too; only after an allowed short answer the closing step of a control transfer is still to be done.
// The chip stops an endpoint at every error (OHCI_HEADP_HALTED). Endpoint 0 and one with an allowed short answer go on at once; any other stays stopped
// until its class driver sends URB_FUNCTION_SET_ENDPOINT_STATE.
// The first of the two statements for code 0xf does nothing: the next one stores the same number over it. The program has both.
extern "C" void __fastcall OHCD_fProcessFailedTD(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_TRANSFER_DESCRIPTOR *TD)
{
    URB *urb = TD->Urb;
    OHCD_ENDPOINT *endpoint = TD->Endpoint;
    UCHAR errorCondition = TRUE;
    ULONG head;
    UCHAR lastTD;

    if (TD->HcTransferDescriptor.ConditionCode == OHCI_CC_DATA_UNDERRUN && urb->CommonTransfer.ShortTransferOK) {
        ULONG transferred;

        /* what the packet has minus what is left of it, as in OHCD_fProcessDoneTD */
        if (TD->HcTransferDescriptor.CurrentBufferPointer != 0) {
            LONG low = BYTE_OFFSET(TD->HcTransferDescriptor.CurrentBufferPointer);
            LONG endLow = BYTE_OFFSET(TD->HcTransferDescriptor.BufferEnd);

            if (endLow >= low) {
                transferred = TD->Bytes - endLow + low;
            } else {
                transferred = TD->Bytes - endLow + low - PAGE_SIZE;
            }
            transferred--;
        } else {
            transferred = TD->Bytes;
        }
        urb->CommonTransfer.TransferBufferLength += transferred;
        urb->Header.Status = USBD_STATUS_SUCCESS;
        errorCondition = FALSE;
    } else {
        if (TD->HcTransferDescriptor.ConditionCode == OHCI_CC_NOT_ACCESSED2) {
            urb->Header.Status = USBD_STATUS_CANCELED;
        }
        urb->Header.Status = TD->HcTransferDescriptor.ConditionCode | USBD_STATUS_HALTED;
    }
    /* the chip has gone on to the next descriptor. Give back this one and those behind it, up to the last one of the request or, after a short answer, up to
       the closing step; that one stays and becomes the first */
    head = endpoint->HcEndpointDescriptor.HeadPHaltCarry & ~0xF;
    do {
        lastTD = TD->Flags & OHCD_TD_FLAG_LAST;
        OHCD_PoolFreeTD(TD);
        OHCD_fCreditTDQuota(DeviceExtension, endpoint);
        TD = (OHCD_TRANSFER_DESCRIPTOR *)(OHCD_GlobalPool.VirtualToPhysical + head);
        head = TD->HcTransferDescriptor.NextTD;
    } while ((TD->Type != OHCD_TD_STATUS || errorCondition) && !lastTD);
    endpoint->HcEndpointDescriptor.HeadPHaltCarry = (TD->PhysicalAddress & ~0xF) | (endpoint->HcEndpointDescriptor.HeadPHaltCarry & 0xF);
    if (lastTD) {
        OHCD_fCompleteRequest(DeviceExtension, endpoint, urb);
    }
    if (endpoint->EndpointType == USB_ENDPOINT_TYPE_CONTROL || !errorCondition) {
        endpoint->HcEndpointDescriptor.HeadPHaltCarry &= ~OHCI_HEADP_HALTED;
    }
}

/* The chip is through with a descriptor, or it was taken back from the chip (ConditionCode OHCI_CC_NOT_ACCESSED2): counts its bytes and gives it back. The
   last one of a request completes the request */
extern "C" void __fastcall OHCD_fProcessDoneTD(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_TRANSFER_DESCRIPTOR *TD)
{
    URB *urb = TD->Urb;
    OHCD_ENDPOINT *endpoint = TD->Endpoint;
    ULONG transferred;
    UCHAR lastTD;

    if (TD->Type == OHCD_TD_SETUP) {
        /* the 8 bytes of the question lie at the front of a descriptor of their own (OHCD_fProgramTransfer), and BufferEnd is the last of them */
        OHCD_PoolFreeTD((OHCD_TRANSFER_DESCRIPTOR *)(TD->HcTransferDescriptor.BufferEnd + OHCD_GlobalPool.VirtualToPhysical - (sizeof(USB_CONTROL_SETUP_PACKET) - 1)));
        OHCD_GlobalPool.ControlQuotaRemaining++;
    }
    if (TD->HcTransferDescriptor.ConditionCode != OHCI_CC_NO_ERROR) {
        OHCD_fProcessFailedTD(DeviceExtension, TD);
        return;
    }
    /* The pointer is 0 when all bytes were moved, else it shows the first one that was not. What is left goes from there up to BufferEnd, which may lie in
       another page: so only the places within the pages are compared */
    if (TD->HcTransferDescriptor.CurrentBufferPointer != 0) {
        LONG low = BYTE_OFFSET(TD->HcTransferDescriptor.CurrentBufferPointer);
        LONG endLow = BYTE_OFFSET(TD->HcTransferDescriptor.BufferEnd);

        transferred = TD->Bytes - endLow;
        if (endLow >= low) {
            transferred += low;
        } else {
            transferred = transferred + low - PAGE_SIZE;
        }
        transferred--;
    } else {
        transferred = TD->Bytes;
    }
    urb->CommonTransfer.TransferBufferLength += transferred;
    lastTD = TD->Flags & OHCD_TD_FLAG_LAST;
    OHCD_PoolFreeTD(TD);
    OHCD_fCreditTDQuota(DeviceExtension, endpoint);
    if (lastTD) {
        urb->Header.Status = USBD_STATUS_SUCCESS;
        OHCD_fCompleteRequest(DeviceExtension, endpoint, urb);
    }
}

// Takes back the requests that somebody has called off. That is safe only when the chip leaves the endpoint alone, one frame after it was told to; those that are not so far wait on.
// Gives back whether any still wait.
extern "C" BOOLEAN __fastcall OHCD_fProcessCancelPendingList(POHCD_DEVICE_EXTENSION DeviceExtension, ULONG CurrentFrame)
{
    PURB            stillPending = NULL;
    PURB            urb;
    POHCD_ENDPOINT  endpoint;

    while(DeviceExtension->PendingCancels)
    {
        urb = DeviceExtension->PendingCancels;
        DeviceExtension->PendingCancels = urb->CommonTransfer.Hca.HcdUrbLink;
        endpoint = (POHCD_ENDPOINT)urb->CommonTransfer.EndpointHandle;
        if(CurrentFrame < endpoint->PauseFrame)
        {
            urb->CommonTransfer.Hca.HcdUrbLink = stillPending;
            stillPending = urb;
        } else if(endpoint->Flags&OHCD_ENDPOINT_FLAG_DELAY_PAUSE)
        {
            /* when the endpoint was paused, descriptors may have been done that nobody had looked at yet. That has happened now; one frame more */
            endpoint->PauseFrame = CurrentFrame+1;
            endpoint->Flags &= ~OHCD_ENDPOINT_FLAG_DELAY_PAUSE;
            urb->CommonTransfer.Hca.HcdUrbLink = stillPending;
            stillPending = urb;
        } else
        {
            ULONG                       firstTDPhysical;
            ULONG                       priorTDPhysical;
            ULONG                       currentTDPhysical;
            POHCD_TRANSFER_DESCRIPTOR   currentTD;

            /* Find the first descriptor of the request; those in front of it belong to other requests and stay */
            priorTDPhysical = 0;
            firstTDPhysical =
            currentTDPhysical = READ_HEADP(&endpoint->HcEndpointDescriptor);
            currentTD = OHCD_PoolTDFromPhysicalAddress(currentTDPhysical);
            while(
                (urb != currentTD->Urb) &&
                (currentTDPhysical != endpoint->HcEndpointDescriptor.TailP)
            )
            {
                priorTDPhysical = currentTDPhysical;
                currentTDPhysical = currentTD->HcTransferDescriptor.NextTD;
                currentTD = OHCD_PoolTDFromPhysicalAddress(currentTDPhysical);
            }

            /* Make it look as if the chip had come to it and failed: OHCD_fProcessFailedTD then gives back the whole request and leaves HeadP behind it.
               After that the front of the chain is hung on again */
            WRITE_HEADP(&endpoint->HcEndpointDescriptor, currentTD->HcTransferDescriptor.NextTD);
            currentTD->HcTransferDescriptor.ConditionCode = OHCI_CC_NOT_ACCESSED2;
            OHCD_fProcessDoneTD(DeviceExtension, currentTD);
            if(0 != priorTDPhysical)
            {
                currentTD = OHCD_PoolTDFromPhysicalAddress(priorTDPhysical);
                currentTD->HcTransferDescriptor.NextTD = READ_HEADP(&endpoint->HcEndpointDescriptor);
                WRITE_HEADP(&endpoint->HcEndpointDescriptor, firstTDPhysical);
            }
            if( 0 == --endpoint->PendingPauseCount)
            {
                endpoint->Flags &= ~OHCD_ENDPOINT_FLAG_PAUSING;
                endpoint->HcEndpointDescriptor.Control.Skip = 0;
            }
        }
    }
    DeviceExtension->PendingCancels = stillPending;
    return stillPending ? TRUE : FALSE;
}

/* Takes back all descriptors of an endpoint, also the empty one at the end. Its requests end as USBD_STATUS_CANCELED. The chip must have let go of the
   endpoint */
extern "C" void __fastcall OHCD_fCleanEndpointTDs(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint)
{
    UCHAR done = FALSE;

    while (!done) {
        ULONG head = Endpoint->HcEndpointDescriptor.HeadPHaltCarry;
        ULONG current = head & ~0xF;
        OHCD_TRANSFER_DESCRIPTOR *td;

        if (current == 0) {
            break;
        }
        td = (OHCD_TRANSFER_DESCRIPTOR *)(OHCD_GlobalPool.VirtualToPhysical + current);
        if (current != Endpoint->HcEndpointDescriptor.TailP) {
            td->HcTransferDescriptor.ConditionCode |= OHCI_CC_NOT_ACCESSED2;
            Endpoint->HcEndpointDescriptor.HeadPHaltCarry = (td->HcTransferDescriptor.NextTD & ~0xF) | (Endpoint->HcEndpointDescriptor.HeadPHaltCarry & 0xF);
            OHCD_fProcessDoneTD(DeviceExtension, td);
        } else {
            Endpoint->HcEndpointDescriptor.TailP = 0;
            Endpoint->HcEndpointDescriptor.HeadPHaltCarry = head & 0xF;
            OHCD_PoolFreeTD(td);
            done = TRUE;
        }
    }
}

// The same for endpoints of which everything was called off (OHCD_fAbortEndpoint).
// A slip of the original: the link to the next one is written at +0x14 (HcdNextAbort, OHCD_fAbortEndpoint does it too) but read at +0x24. The program has it so.
extern "C" BOOLEAN __fastcall OHCD_fProcessAbortPendingList(OHCD_DEVICE_EXTENSION *DeviceExtension, ULONG CurrentFrame)
{
    URB *stillPending = NULL;

    while (DeviceExtension->PendingAborts != NULL) {
        URB *urb = DeviceExtension->PendingAborts;
        OHCD_ENDPOINT *endpoint;

        DeviceExtension->PendingAborts = urb->CommonTransfer.Hca.HcdUrbLink;
        endpoint = (OHCD_ENDPOINT *)urb->AbortEndpoint.EndpointHandle;
        if (CurrentFrame < endpoint->PauseFrame) {
            urb->AbortEndpoint.HcdNextAbort = stillPending;
            stillPending = urb;
        } else if (endpoint->Flags & OHCD_ENDPOINT_FLAG_DELAY_PAUSE) {
            endpoint->PauseFrame = CurrentFrame + 1;
            endpoint->Flags &= ~OHCD_ENDPOINT_FLAG_DELAY_PAUSE;
            urb->AbortEndpoint.HcdNextAbort = stillPending;
            stillPending = urb;
        } else {
            OHCD_fCleanEndpointTDs(DeviceExtension, endpoint);
            if (--endpoint->PendingPauseCount == 0) {
                endpoint->Flags &= ~OHCD_ENDPOINT_FLAG_PAUSING;
                endpoint->HcEndpointDescriptor.Control.Skip = 0;
            }
            urb->Header.Status = USBD_STATUS_SUCCESS;
            USBD_CompleteRequest(urb);
        }
    }
    DeviceExtension->PendingAborts = stillPending;
    return stillPending ? TRUE : FALSE;
}

/* And for endpoints that are being closed. The endpoint goes back to the pool; which of the two kinds of packets would have come next is noted for the
   device, so that it goes on rightly when it is opened again.
   Unlike in the two functions above, a delayed pause does not get another frame here: the endpoint only waits until the next call */
extern "C" BOOLEAN __fastcall OHCD_fProcessClosePendingList(OHCD_DEVICE_EXTENSION *DeviceExtension, ULONG CurrentFrame)
{
    URB *notClosedYet = NULL;

    while (DeviceExtension->PendingCloses != NULL) {
        URB *urb = DeviceExtension->PendingCloses;
        OHCD_ENDPOINT *endpoint;

        DeviceExtension->PendingCloses = urb->CloseEndpoint.HcdNextClose;
        endpoint = (OHCD_ENDPOINT *)urb->CloseEndpoint.EndpointHandle;
        if (CurrentFrame < endpoint->PauseFrame) {
            urb->CloseEndpoint.HcdNextClose = notClosedYet;
            notClosedYet = urb;
        } else if (endpoint->Flags & OHCD_ENDPOINT_FLAG_DELAY_PAUSE) {
            endpoint->Flags &= ~OHCD_ENDPOINT_FLAG_DELAY_PAUSE;
            urb->CloseEndpoint.HcdNextClose = notClosedYet;
            notClosedYet = urb;
        } else if (urb->Header.Function == URB_FUNCTION_ISOCH_CLOSE_ENDPOINT) {
            OHCD_fIsochCompleteCloseEndpoint(DeviceExtension, urb);
        } else {
            OHCD_fCleanEndpointTDs(DeviceExtension, endpoint);
            if (urb->CloseEndpoint.DataToggleBits != NULL) {
                ULONG mask = 1 << endpoint->HcEndpointDescriptor.Control.EndpointAddress;

                if (endpoint->HcEndpointDescriptor.Control.Direction == USB_TRANSFER_DIRECTION_IN) {
                    mask <<= 16;
                }
                if (endpoint->HcEndpointDescriptor.HeadPHaltCarry & OHCI_HEADP_TOGGLE) {
                    *urb->CloseEndpoint.DataToggleBits |= mask;
                } else {
                    *urb->CloseEndpoint.DataToggleBits &= ~mask;
                }
            }
            endpoint->Next = OHCD_GlobalPool.FreeEndpoints;
            OHCD_GlobalPool.FreeEndpoints = endpoint;
            urb->Header.Status = USBD_STATUS_SUCCESS;
            USBD_CompleteRequest(urb);
        }
    }
    DeviceExtension->PendingCloses = notClosedYet;
    return notClosedYet ? TRUE : FALSE;
}

/* The work for an interrupt (see the head of the file). Switches the chip's interrupts on again at the end */
extern "C" void __stdcall OHCD_IsrDpc(KDPC *Dpc, PVOID DeviceExtensionPtr, PVOID Bogus1, PVOID Bogus2)
{
    OHCD_DEVICE_EXTENSION *deviceExtension = (OHCD_DEVICE_EXTENSION *)DeviceExtensionPtr;
    OHCI_OPERATIONAL_REGISTERS *registers = deviceExtension->OperationalRegisters;
    UCHAR fItemsStillPending = FALSE;
    ULONG interruptsSignaled = deviceExtension->IsrDpc_Context.InterruptsSignaled;
    ULONG currentFrame;
    OHCD_TRANSFER_DESCRIPTOR *completedTDs = NULL;

    deviceExtension->IsrDpc_Context.InterruptsSignaled = 0;
    OHCD_FollowSoundClock(deviceExtension);
    if (interruptsSignaled & OHCI_INTERRUPT_DONE_HEAD) {
        ULONG *doneHeadPointer = &deviceExtension->HCCA->DoneHead;
        ULONG physical = *doneHeadPointer & ~0xF;

        /* the chip puts the newest in front: turn the list round first, so that the oldest is dealt with first */
        *doneHeadPointer = 0;
        while (physical != 0) {
            OHCD_TRANSFER_DESCRIPTOR *td = (OHCD_TRANSFER_DESCRIPTOR *)(OHCD_GlobalPool.VirtualToPhysical + physical);

            physical = td->HcTransferDescriptor.NextTD;
            td->HcTransferDescriptor.NextTDVirtual = (OHCI_TRANSFER_DESCRIPTOR *)completedTDs;
            completedTDs = td;
        }
        while (completedTDs != NULL) {
            OHCD_TRANSFER_DESCRIPTOR *td = completedTDs;

            completedTDs = (OHCD_TRANSFER_DESCRIPTOR *)td->HcTransferDescriptor.NextTDVirtual;
            if (td->HcTransferDescriptor.Format) {
                OHCD_fIsochProcessTD(deviceExtension, td);
            } else {
                OHCD_fProcessDoneTD(deviceExtension, td);
            }
        }
        interruptsSignaled &= ~OHCI_INTERRUPT_DONE_HEAD;
        registers->HcInterruptStatus = OHCI_INTERRUPT_DONE_HEAD;            /* only now may the chip write the next list */
        deviceExtension->OperationalRegisters->HcCommandStatus.ul = OHCI_COMMAND_CONTROL_LIST_FILLED | OHCI_COMMAND_BULK_LIST_FILLED;
    }
    if (interruptsSignaled & OHCI_INTERRUPT_START_OF_FRAME) {
        interruptsSignaled &= ~OHCI_INTERRUPT_START_OF_FRAME;
        registers->HcInterruptStatus = OHCI_INTERRUPT_START_OF_FRAME;
        registers->HcInterruptDisable = OHCI_INTERRUPT_START_OF_FRAME;
    }
    currentFrame = OHCD_Get32BitFrameNumber(deviceExtension);
    if (OHCD_fProcessCancelPendingList(deviceExtension, currentFrame)) {
        fItemsStillPending = TRUE;
    }
    if (OHCD_fProcessAbortPendingList(deviceExtension, currentFrame)) {
        fItemsStillPending = TRUE;
    }
    if (OHCD_fProcessClosePendingList(deviceExtension, currentFrame)) {
        fItemsStillPending = TRUE;
    }
    if (fItemsStillPending) {
        deviceExtension->OperationalRegisters->HcInterruptStatus = OHCI_INTERRUPT_START_OF_FRAME;
        deviceExtension->OperationalRegisters->HcInterruptEnable = OHCI_INTERRUPT_START_OF_FRAME;
    }
    if (interruptsSignaled & OHCI_INTERRUPT_ROOT_HUB) {
        OHCD_RootHubProcessInterrupt(deviceExtension);
        interruptsSignaled &= ~OHCI_INTERRUPT_ROOT_HUB;
        registers->HcInterruptStatus = OHCI_INTERRUPT_ROOT_HUB;
    }
    if (interruptsSignaled != 0) {              /* OHCI_INTERRUPT_UNRECOVERABLE is left: it is only cleared */
        registers->HcInterruptStatus = interruptsSignaled;
    }
    registers->HcInterruptEnable = OHCI_INTERRUPT_MASTER;
}
