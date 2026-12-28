/* The driver of the USB chip (OHCI): the start of the chip, and opening, closing, stopping and pausing of endpoints.
   The upper part of the driver comes in through HCD_SubmitRequest, which hands each kind of request to a function OHCD_f..., and through HCD_CancelRequest.
   At the start USBD_Init calls HCD_DriverEntry (the memory) and HCD_EnumHardware; that leads by way of USBD_NewHostController to HCD_NewHostController,
   which sets the chip going.
   The chip reads the descriptors of an endpoint whenever it likes. So those that it has are not taken back at once: the endpoint is paused, the request goes
   on one of the lists PendingCancels, PendingAborts or PendingCloses, and OHCD_IsrDpc (isr.cpp) does the rest a frame or two later. That is why these answer
   USBD_STATUS_PENDING or USBD_STATUS_CANCELING.
   The flags of an endpoint (OHCD_ENDPOINT_FLAG_) and of a request (OHCD_URB_) stand in ohcd.h. (The reference: Usb/ohcd.cpp, which says that its names and
   layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "ohcd.h"

extern "C" {
LONG __fastcall OHCD_fOpenEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
LONG __fastcall OHCD_fIsochOpenEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
LONG __fastcall OHCD_fIsochAttachBuffer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
LONG __fastcall OHCD_fIsochStartTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
LONG __fastcall OHCD_fIsochStopTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
LONG __fastcall OHCD_fIsochCloseEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
LONG __fastcall OHCD_fQueueTransferRequest(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
LONG __fastcall OHCD_fGetEndpointState(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
LONG __fastcall OHCD_fSetEndpointState(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
void __fastcall OHCD_fDequeueControlTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
void __fastcall OHCD_fDequeueBulkTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb);
void __fastcall OHCD_fDequeueInterruptTransfer(OHCD_ENDPOINT *Endpoint, URB *Urb);
void __fastcall OHCD_fCancelQueuedUrbs(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
void __fastcall OHCD_fPauseEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
}

extern "C" OHCD_ENDPOINT *OHCD_PoolAllocateEndpoint(void)
{
    OHCD_ENDPOINT *endpoint = OHCD_GlobalPool.FreeEndpoints;

    if (endpoint != NULL) {
        OHCD_GlobalPool.FreeEndpoints = endpoint->Next;
    }
    return endpoint;
}

extern "C" void *__cdecl memset(void *, int, unsigned int);
#pragma intrinsic(memset)
extern "C" {
LONG __fastcall OHCD_ScheduleAddEndpointPeriodic(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
void __fastcall OHCD_ScheduleAddEndpointControlOrBulk(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
}

/* Opens an endpoint of any kind but a steady stream: fills in the block that the chip reads and hangs it into the timetable. The chip skips it until the
   first request comes (OHCD_fProgramTransfer).
   EndpointHandle of the request is the answer. An endpoint for reports can be refused with USBD_STATUS_NO_BANDWIDTH */
extern "C" LONG __fastcall OHCD_fOpenEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    LONG status = USBD_STATUS_SUCCESS;
    OHCD_ENDPOINT *endpoint;
    KIRQL oldIrql = KeRaiseIrqlToDpcLevel();

    endpoint = OHCD_PoolAllocateEndpoint();
    if (endpoint == NULL) {
        status = USBD_STATUS_NO_MEMORY;
    } else {
        memset(endpoint, 0, sizeof(OHCD_ENDPOINT));
        endpoint->PhysicalAddress = (ULONG)endpoint - OHCD_GlobalPool.VirtualToPhysical;
        endpoint->EndpointType = Urb->OpenEndpoint.EndpointType;
        endpoint->PollingInterval = Urb->OpenEndpoint.Interval;
        endpoint->Bandwidth = USBD_CalculateUsbBandwidth(Urb->OpenEndpoint.MaxPacketSize, endpoint->EndpointType, Urb->OpenEndpoint.LowSpeed);
        endpoint->HcEndpointDescriptor.Control.FunctionAddress = Urb->OpenEndpoint.FunctionAddress;
        endpoint->HcEndpointDescriptor.Control.EndpointAddress = Urb->OpenEndpoint.EndpointAddress;     /* four bits: the direction, in the highest bit, falls away */
        if (endpoint->EndpointType == USB_ENDPOINT_TYPE_CONTROL) {
            endpoint->HcEndpointDescriptor.Control.Direction = 0;
        } else {
            endpoint->HcEndpointDescriptor.Control.Direction = USB_ENDPOINT_DIRECTION_IN(Urb->OpenEndpoint.EndpointAddress) ? USB_TRANSFER_DIRECTION_IN : USB_TRANSFER_DIRECTION_OUT;
        }
        endpoint->HcEndpointDescriptor.Control.Speed = Urb->OpenEndpoint.LowSpeed & 1;
        endpoint->HcEndpointDescriptor.Control.Skip = 1;
        endpoint->HcEndpointDescriptor.Control.Format = 0;
        endpoint->HcEndpointDescriptor.Control.MaximumPacketSize = Urb->OpenEndpoint.MaxPacketSize;
        endpoint->HcEndpointDescriptor.NextED = 0;
        endpoint->HcEndpointDescriptor.HeadPHaltCarry = 0;
        endpoint->HcEndpointDescriptor.TailP = 0;
        /* go on with the kind of packet that was next when it was closed (OHCD_fProcessClosePendingList) */
        if (Urb->OpenEndpoint.DataToggleBits != NULL) {
            ULONG mask = 1 << endpoint->HcEndpointDescriptor.Control.EndpointAddress;
            if (endpoint->HcEndpointDescriptor.Control.Direction == USB_TRANSFER_DIRECTION_IN) {
                mask <<= 16;
            }
            if (*Urb->OpenEndpoint.DataToggleBits & mask) {
                endpoint->HcEndpointDescriptor.HeadPHaltCarry = OHCI_HEADP_TOGGLE;
            }
        }
        if (endpoint->EndpointType != USB_ENDPOINT_TYPE_CONTROL && endpoint->EndpointType != USB_ENDPOINT_TYPE_BULK) {
            status = OHCD_ScheduleAddEndpointPeriodic(DeviceExtension, endpoint);
        } else {
            OHCD_ScheduleAddEndpointControlOrBulk(DeviceExtension, endpoint);
        }
        if (USBD_SUCCESS(status)) {
            Urb->OpenEndpoint.EndpointHandle = endpoint;
        } else {
            Urb->OpenEndpoint.EndpointHandle = NULL;
            endpoint->Next = OHCD_GlobalPool.FreeEndpoints;
            OHCD_GlobalPool.FreeEndpoints = endpoint;
        }
    }
    Urb->Header.Status = status;
    KfLowerIrql(oldIrql);
    return status;
}

extern "C" LONG __fastcall OHCD_fGetEndpointState(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    OHCD_ENDPOINT *endpoint = (OHCD_ENDPOINT *)Urb->GetSetEndpointState.EndpointHandle;
    ULONG state = endpoint->HcEndpointDescriptor.HeadPHaltCarry & OHCI_HEADP_HALTED;        /* the same number as USB_ENDPOINT_STATE_HALTED */

    Urb->GetSetEndpointState.EndpointState = state;
    if (endpoint->QueuedUrbCount != 0 || endpoint->ProgrammedUrbCount != 0) {
        Urb->GetSetEndpointState.EndpointState = state | USB_ENDPOINT_STATE_TRANSFERS_QUEUED;
    }
    return USBD_STATUS_SUCCESS;
}

extern "C" LONG __fastcall OHCD_fSetEndpointState(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    OHCD_ENDPOINT *endpoint = (OHCD_ENDPOINT *)Urb->GetSetEndpointState.EndpointHandle;
    ULONG state = Urb->GetSetEndpointState.EndpointState;

    if (state & USB_ENDPOINT_STATE_DATA_TOGGLE_RESET) {
        endpoint->HcEndpointDescriptor.HeadPHaltCarry &= ~OHCI_HEADP_TOGGLE;
    }
    if (state & USB_ENDPOINT_STATE_DATA_TOGGLE_SET) {
        endpoint->HcEndpointDescriptor.HeadPHaltCarry |= OHCI_HEADP_TOGGLE;
    }
    if (!(state & USB_ENDPOINT_STATE_KEEP_HALT)) {
        ULONG head = endpoint->HcEndpointDescriptor.HeadPHaltCarry;
        if (head & OHCI_HEADP_HALTED) {
            head &= ~OHCI_HEADP_HALTED;
            endpoint->HcEndpointDescriptor.HeadPHaltCarry = head;
        }
    }
    return USBD_STATUS_SUCCESS;
}

/* This and the next two take one request out of the queue in which it waits. It must be in it: the search does not look for the end */
extern "C" void __fastcall OHCD_fDequeueControlTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    URB *previous = NULL;
    URB *current = DeviceExtension->ControlUrbHeadP;

    while (current != Urb) {
        previous = current;
        current = current->CommonTransfer.Hca.HcdUrbLink;
    }
    if (previous == NULL) {
        DeviceExtension->ControlUrbHeadP = current->CommonTransfer.Hca.HcdUrbLink;
    } else {
        previous->CommonTransfer.Hca.HcdUrbLink = current->CommonTransfer.Hca.HcdUrbLink;
    }
    if (Urb == DeviceExtension->ControlUrbTailP) {
        DeviceExtension->ControlUrbTailP = previous;
    }
}

extern "C" void __fastcall OHCD_fDequeueBulkTransfer(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    URB *previous = NULL;
    URB *current = DeviceExtension->BulkUrbHeadP;

    while (current != Urb) {
        previous = current;
        current = current->CommonTransfer.Hca.HcdUrbLink;
    }
    if (previous == NULL) {
        DeviceExtension->BulkUrbHeadP = current->CommonTransfer.Hca.HcdUrbLink;
    } else {
        previous->CommonTransfer.Hca.HcdUrbLink = current->CommonTransfer.Hca.HcdUrbLink;
    }
    if (Urb == DeviceExtension->BulkUrbTailP) {
        DeviceExtension->BulkUrbTailP = previous;
    }
}

extern "C" void __fastcall OHCD_fDequeueInterruptTransfer(OHCD_ENDPOINT *Endpoint, URB *Urb)
{
    URB *previous = NULL;
    URB *current = Endpoint->PendingUrbHeadP;

    while (current != Urb) {
        previous = current;
        current = current->CommonTransfer.Hca.HcdUrbLink;
    }
    if (previous == NULL) {
        Endpoint->PendingUrbHeadP = current->CommonTransfer.Hca.HcdUrbLink;
    } else {
        previous->CommonTransfer.Hca.HcdUrbLink = current->CommonTransfer.Hca.HcdUrbLink;
    }
    if (Urb == Endpoint->PendingUrbTailP) {
        Endpoint->PendingUrbTailP = previous;
    }
}

// Calls off all requests of an endpoint that the chip does not have yet. The control requests of all endpoints wait in one row, the bulk requests
// in another, so those of the other endpoints must stay in it.
// A slip of the original: previousUrb gets a value only from a request that stays. If none up to the end of the row does, the end is set to whatever stood in that memory.
extern "C" void __fastcall OHCD_fCancelQueuedUrbs(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint)
{
    URB *previousUrb;
    URB **head;
    URB **tail;
    URB *urb;

    if (Endpoint->QueuedUrbCount != 0) {
        switch (Endpoint->EndpointType) {
        case USB_ENDPOINT_TYPE_CONTROL:
            head = &DeviceExtension->ControlUrbHeadP;
            tail = &DeviceExtension->ControlUrbTailP;
            break;
        case USB_ENDPOINT_TYPE_BULK:
            head = &DeviceExtension->BulkUrbHeadP;
            tail = &DeviceExtension->BulkUrbTailP;
            break;
        case USB_ENDPOINT_TYPE_INTERRUPT:
            head = &Endpoint->PendingUrbHeadP;
            tail = &Endpoint->PendingUrbTailP;
            break;
        default:
            return;
        }
        do {
            urb = *head;
            if (urb->CommonTransfer.EndpointHandle == Endpoint) {
                *head = urb->CommonTransfer.Hca.HcdUrbLink;
                urb->Header.Status = USBD_STATUS_CANCELED;
                Endpoint->QueuedUrbCount--;
                USBD_CompleteRequest(urb);
            } else {
                previousUrb = urb;
                head = &urb->CommonTransfer.Hca.HcdUrbLink;
            }
        } while (*tail != urb);
        *tail = previousUrb;
    }
}

/* Tells the chip to leave an endpoint alone. It may still be at work on it in this frame, so the driver touches the descriptors only from PauseFrame on; the
   interrupt at the start of a frame wakes OHCD_IsrDpc for that. If an interrupt has come and OHCD_IsrDpc has not run yet, it waits one frame longer
   (OHCD_ENDPOINT_FLAG_DELAY_PAUSE) */
extern "C" void __fastcall OHCD_fPauseEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint)
{
    Endpoint->PendingPauseCount++;
    if (!(Endpoint->Flags & OHCD_ENDPOINT_FLAG_PAUSING)) {
        Endpoint->HcEndpointDescriptor.Control.Skip = 1;
        Endpoint->PauseFrame = OHCD_Get32BitFrameNumber(DeviceExtension) + 1;
        if (DeviceExtension->IsrDpc_Context.InterruptsSignaled != 0) {
            Endpoint->Flags |= OHCD_ENDPOINT_FLAG_DELAY_PAUSE;
        }
        DeviceExtension->OperationalRegisters->HcInterruptStatus = OHCI_INTERRUPT_START_OF_FRAME;
        DeviceExtension->OperationalRegisters->HcInterruptEnable = OHCI_INTERRUPT_START_OF_FRAME;
        Endpoint->Flags |= OHCD_ENDPOINT_FLAG_PAUSING;
    }
}

/* The kernel calls this when it shuts down (HalRegisterShutdownNotification): no more interrupts, and the chip goes into the state "reset" of its bus, in
   which by the standard it works through no lists any more */
extern "C" void __stdcall OHCD_ShutDown(HAL_SHUTDOWN_REGISTRATION *ShutdownRegistration)
{
    OHCD_DEVICE_EXTENSION *deviceExtension = CONTAINING_RECORD(ShutdownRegistration, OHCD_DEVICE_EXTENSION, ShutdownRegistration);
    KIRQL oldIrql = KfRaiseIrql(OHCD_InterruptObject[deviceExtension->HostControllerNumber].Irql);

    deviceExtension->OperationalRegisters->HcInterruptDisable = OHCD_INTERRUPTS;
    deviceExtension->OperationalRegisters->HcControl.ul = OHCI_CONTROL_STATE(HC_OPSTATE_USB_RESET) | OHCI_CONTROL_BULK_RATIO_3_TO_1;
    KfLowerIrql(oldIrql);
}

/* Calls a request off. One that still waits in a queue ends here with USBD_STATUS_CANCELED, and the answer is USBD_STATUS_SUCCESS. If the chip has it
   already, or its endpoint is being closed, the answer is USBD_STATUS_CANCELING, and the request ends later */
extern "C" LONG __stdcall HCD_CancelRequest(PVOID HcdDeviceExtension, URB *Urb)
{
    OHCD_DEVICE_EXTENSION *deviceExtension = (OHCD_DEVICE_EXTENSION *)HcdDeviceExtension;
    OHCD_ENDPOINT *endpoint;
    LONG status;
    KIRQL oldIrql;

    if (Urb->CommonTransfer.Hca.HcdUrbFlags & OHCD_URB_CANCELED) {
        return USBD_STATUS_CANCELING;
    }
    oldIrql = KeRaiseIrqlToDpcLevel();
    endpoint = (OHCD_ENDPOINT *)Urb->CommonTransfer.EndpointHandle;
    if (!(endpoint->Flags & OHCD_ENDPOINT_FLAG_CLOSING)) {
        if (Urb->CommonTransfer.Hca.HcdUrbFlags & OHCD_URB_QUEUED) {
            switch (endpoint->EndpointType) {
            case USB_ENDPOINT_TYPE_CONTROL:
                OHCD_fDequeueControlTransfer(deviceExtension, Urb);
                break;
            case USB_ENDPOINT_TYPE_BULK:
                OHCD_fDequeueBulkTransfer(deviceExtension, Urb);
                break;
            case USB_ENDPOINT_TYPE_INTERRUPT:
                OHCD_fDequeueInterruptTransfer(endpoint, Urb);
                break;
            default:
                status = USBD_STATUS_REQUEST_FAILED;
                goto done;
            }
            endpoint->QueuedUrbCount--;
            Urb->CommonTransfer.Hca.HcdUrbFlags |= OHCD_URB_CANCELED;
            Urb->Header.Status = USBD_STATUS_CANCELED;
            USBD_CompleteRequest(Urb);
            status = USBD_STATUS_SUCCESS;
            goto done;
        }
        Urb->CommonTransfer.Hca.HcdUrbFlags |= OHCD_URB_CANCELED;
        Urb->CommonTransfer.Hca.HcdUrbLink = deviceExtension->PendingCancels;
        deviceExtension->PendingCancels = Urb;
        OHCD_fPauseEndpoint(deviceExtension, endpoint);
    }
    status = USBD_STATUS_CANCELING;
done:
    KfLowerIrql(oldIrql);
    return status;
}

/* Closes an endpoint; what it still had to do is called off. The endpoint leaves the timetable at once, its memory is free only later
   (OHCD_fProcessClosePendingList) */
extern "C" LONG __fastcall OHCD_fCloseEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    OHCD_ENDPOINT *endpoint = (OHCD_ENDPOINT *)Urb->CloseEndpoint.EndpointHandle;
    KIRQL oldIrql;

    oldIrql = KeRaiseIrqlToDpcLevel();
    endpoint->Flags |= OHCD_ENDPOINT_FLAG_CLOSING;
    OHCD_fCancelQueuedUrbs(DeviceExtension, endpoint);
    if (endpoint->EndpointType != USB_ENDPOINT_TYPE_CONTROL && endpoint->EndpointType != USB_ENDPOINT_TYPE_BULK) {
        OHCD_ScheduleRemoveEndpointPeriodic(DeviceExtension, endpoint);
    } else {
        OHCD_ScheduleRemoveEndpointControlOrBulk(DeviceExtension, endpoint);
    }
    OHCD_fPauseEndpoint(DeviceExtension, endpoint);
    Urb->CloseEndpoint.HcdNextClose = DeviceExtension->PendingCloses;
    DeviceExtension->PendingCloses = Urb;
    KfLowerIrql(oldIrql);
    return USBD_STATUS_PENDING;
}

/* Calls off all requests of an endpoint, which stays open. Done at once if the chip has none of them, else later (OHCD_fProcessAbortPendingList) */
extern "C" LONG __fastcall OHCD_fAbortEndpoint(OHCD_DEVICE_EXTENSION *DeviceExtension, URB *Urb)
{
    OHCD_ENDPOINT *endpoint = (OHCD_ENDPOINT *)Urb->AbortEndpoint.EndpointHandle;
    LONG status = USBD_STATUS_SUCCESS;
    KIRQL oldIrql;

    oldIrql = KeRaiseIrqlToDpcLevel();
    OHCD_fCancelQueuedUrbs(DeviceExtension, endpoint);
    if (endpoint->ProgrammedUrbCount != 0) {
        Urb->AbortEndpoint.HcdNextAbort = DeviceExtension->PendingAborts;
        DeviceExtension->PendingAborts = Urb;
        OHCD_fPauseEndpoint(DeviceExtension, endpoint);
        status = USBD_STATUS_PENDING;
    }
    KfLowerIrql(oldIrql);
    return status;
}

/* The way in for every request. Unless it returns USBD_STATUS_PENDING, the request is over, and its CompleteProc has been called here already. If it is
   pending, that comes later: from OHCD_IsrDpc, or when the request is called off before the chip has it */
extern "C" LONG __stdcall HCD_SubmitRequest(PVOID HcdDeviceExtension, URB *Urb)
{
    OHCD_DEVICE_EXTENSION *deviceExtension = (OHCD_DEVICE_EXTENSION *)HcdDeviceExtension;
    LONG status;

    switch (Urb->Header.Function) {
    case URB_FUNCTION_OPEN_ENDPOINT:
        status = OHCD_fOpenEndpoint(deviceExtension, Urb);
        break;
    case URB_FUNCTION_GET_ENDPOINT_STATE:
        status = OHCD_fGetEndpointState(deviceExtension, Urb);
        break;
    case URB_FUNCTION_SET_ENDPOINT_STATE:
        status = OHCD_fSetEndpointState(deviceExtension, Urb);
        break;
    case URB_FUNCTION_GET_FRAME_NUMBER:
        Urb->GetFrame.FrameNumber = OHCD_Get32BitFrameNumber(deviceExtension);
        status = USBD_STATUS_SUCCESS;
        break;
    case URB_FUNCTION_ISOCH_OPEN_ENDPOINT:
        status = OHCD_fIsochOpenEndpoint(deviceExtension, Urb);
        break;
    case URB_FUNCTION_ISOCH_ATTACH_BUFFER:
        status = OHCD_fIsochAttachBuffer(deviceExtension, Urb);
        break;
    case URB_FUNCTION_ISOCH_START_TRANSFER:
        status = OHCD_fIsochStartTransfer(deviceExtension, Urb);
        break;
    case URB_FUNCTION_ISOCH_STOP_TRANSFER:
        status = OHCD_fIsochStopTransfer(deviceExtension, Urb);
        break;
    case URB_FUNCTION_CONTROL_TRANSFER:
    case URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER:
        status = OHCD_fQueueTransferRequest(deviceExtension, Urb);
        break;
    case URB_FUNCTION_CLOSE_ENDPOINT:
        status = OHCD_fCloseEndpoint(deviceExtension, Urb);
        break;
    case URB_FUNCTION_ABORT_ENDPOINT:
        status = OHCD_fAbortEndpoint(deviceExtension, Urb);
        break;
    case URB_FUNCTION_ISOCH_CLOSE_ENDPOINT:
        status = OHCD_fIsochCloseEndpoint(deviceExtension, Urb);
        break;
    default:
        status = USBD_STATUS_INVALID_URB_FUNCTION;
        break;
    }
    if (!USBD_PENDING(status)) {
        Urb->Header.Status = status;
        USBD_CompleteRequest(Urb);
    }
    return status;
}

typedef struct _XBOX_HARDWARE_INFO { ULONG Flags; UCHAR GpuRevision; UCHAR McpRevision; UCHAR reserved[2]; } XBOX_HARDWARE_INFO;
extern "C" {
__declspec(dllimport) XBOX_HARDWARE_INFO XboxHardwareInfo;
__declspec(dllimport) ULONG __stdcall HalGetInterruptVector(ULONG BusInterruptLevel, KIRQL *Irql);
__declspec(dllimport) void __stdcall KeInitializeDpc(KDPC *Dpc, void (__stdcall *DeferredRoutine)(KDPC *, PVOID, PVOID, PVOID), PVOID DeferredContext);
__declspec(dllimport) void __stdcall KeStallExecutionProcessor(ULONG MicroSeconds);
__declspec(dllimport) void __stdcall KeInitializeInterrupt(KINTERRUPT *Interrupt, BOOLEAN (__stdcall *ServiceRoutine)(KINTERRUPT *, PVOID), PVOID ServiceContext, ULONG Vector, KIRQL Irql, ULONG InterruptMode, BOOLEAN ShareVector);
__declspec(dllimport) BOOLEAN __stdcall KeConnectInterrupt(KINTERRUPT *Interrupt);
__declspec(dllimport) void __stdcall HalRegisterShutdownNotification(HAL_SHUTDOWN_REGISTRATION *ShutdownRegistration, BOOLEAN Register);
LONG __stdcall USBD_NewHostController(PCI_DEVICE_DESCRIPTOR *PciDevice, ULONG HcdExtensionSize);
void __stdcall OHCD_DevSysTakeControl(OHCD_DEVICE_EXTENSION *DeviceExtension);
ULONG __stdcall OHCD_DevSysCheckHardware(OHCD_DEVICE_EXTENSION *DeviceExtension);
void __fastcall OHCD_fPoolInit(HCD_RESOURCE_REQUIREMENTS *ResourceRequirements);
void __fastcall OHCD_ScheduleInitialize(OHCD_DEVICE_EXTENSION *DeviceExtension);
void __fastcall OHCD_RootHubInitialize(OHCD_DEVICE_EXTENSION *DeviceExtension);
void __stdcall OHCD_IsrDpc(KDPC *Dpc, PVOID DeviceExtensionPtr, PVOID Bogus1, PVOID Bogus2);
BOOLEAN __stdcall OHCD_InterruptService(KINTERRUPT *Interrupt, PVOID ServiceContext);
}

/* The names of the three are ours */
#define PCI_RESOURCE_MEMORY     3               /* as Windows numbers the kinds of resources; nothing here reads it */
#define OHCI_REGISTERS_BASE     0xFED00000
#define OHCI_INTERRUPT_LEVEL    1

extern "C" void __stdcall HCD_DriverEntry(HCD_RESOURCE_REQUIREMENTS *ResourceRequirements)
{
    OHCD_fPoolInit(ResourceRequirements);
}

/* Names the chip to the upper part of the driver: where its registers are and which interrupt it has. These are fixed, nothing is searched for. With
   McpRevision 0xA1 there is no USB at all; which consoles have that number the code does not say */
extern "C" void __stdcall HCD_EnumHardware(void)
{
    PCI_DEVICE_DESCRIPTOR pciDevice;

    if (XboxHardwareInfo.McpRevision != 0xA1) {
        pciDevice.ResourceData.Address[0].Type = PCI_RESOURCE_MEMORY;
        pciDevice.ResourceData.Address[0].Length = 0x1000;
        pciDevice.ResourceData.Address[0].Base = OHCI_REGISTERS_BASE;
        pciDevice.ResourceData.Interrupt.Vector = HalGetInterruptVector(OHCI_INTERRUPT_LEVEL, &pciDevice.ResourceData.Interrupt.Irql);
        USBD_NewHostController(&pciDevice, sizeof(OHCD_DEVICE_EXTENSION));
    }
}

/* Sets the chip going. The order matters: take the chip over, reset it, give it its tables, let it run; only then connect the interrupt, and last look at
   the sockets (OHCD_RootHubInitialize), because a device that is found there is reset and asked at once */
extern "C" LONG __stdcall HCD_NewHostController(PVOID HcdExtension, UCHAR HostControllerNumber, PCI_DEVICE_DESCRIPTOR *PciDevice)
{
    OHCD_DEVICE_EXTENSION *deviceExtension = (OHCD_DEVICE_EXTENSION *)HcdExtension;
    volatile OHCI_OPERATIONAL_REGISTERS *registers;
    HC_COMMAND_STATUS HcCommandStatus;
    HC_FRAME_INTERVAL interval;
    KIRQL oldIrql;

    HostControllerNumber--;
    deviceExtension->HostControllerNumber = HostControllerNumber;
    deviceExtension->OperationalRegistersLength = PciDevice->ResourceData.Address[0].Length;
    deviceExtension->OperationalRegisters = (OHCI_OPERATIONAL_REGISTERS *)PciDevice->ResourceData.Address[0].Base;
    OHCD_DevSysCheckHardware(deviceExtension);
    OHCD_DevSysTakeControl(deviceExtension);
    registers = (volatile OHCI_OPERATIONAL_REGISTERS *)deviceExtension->OperationalRegisters;
    registers->HcRhDescriptorA.ul = OHCI_RH_NO_POWER_SWITCHING | OHCI_RH_NO_OVER_CURRENT_PROTECTION;
    registers->HcRhDescriptorB.ul = 0;
    registers->HcRhStatus.ul = OHCI_RH_CLEAR_REMOTE_WAKEUP_ENABLE;
    KeInitializeDpc(&deviceExtension->IsrDpc, OHCD_IsrDpc, deviceExtension);
    deviceExtension->HCCA = OHCD_GlobalPool.Hcca[HostControllerNumber];
    HcCommandStatus.ul = registers->HcCommandStatus.ul;
    /* By the standard a reset takes at most 10 microseconds, and within 2 milliseconds after it the chip must be set to run: so no other thread may come in
       between */
    oldIrql = KeRaiseIrqlToDpcLevel();
    registers->HcCommandStatus.ul = HcCommandStatus.ul | OHCI_COMMAND_RESET;
    KeStallExecutionProcessor(10);
    OHCD_ScheduleInitialize(deviceExtension);
    registers->HcControl.ul = OHCI_CONTROL_STATE(HC_OPSTATE_USB_OPERATIONAL) | OHCI_CONTROL_PERIODIC_LIST | OHCI_CONTROL_ISOCHRONOUS
                            | OHCI_CONTROL_CONTROL_LIST | OHCI_CONTROL_BULK_LIST | OHCI_CONTROL_BULK_RATIO_3_TO_1;
    interval.ul = registers->HcFmInterval.ul;
    interval.FrameInterval = OHCD_FRAME_LENGTH;
    interval.FSLargestDataPacket = OHCD_FRAME_DATA;
    interval.FrameIntervalToggle ^= 1;                          /* the chip takes the new length when this bit changes */
    registers->HcFmInterval.ul = interval.ul;
    if (!(XboxHardwareInfo.Flags & XBOX_FLAG_INTERNAL_HUB)) {
        /* two empty endpoints at the head of the control list, which are never used or closed. What they are good for is not known */
        ULONG count;

        for (count = 2; count; count--) {
            OHCD_ENDPOINT *endpoint = OHCD_PoolAllocateEndpoint();

            memset(endpoint, 0, sizeof(OHCD_ENDPOINT));
            endpoint->PhysicalAddress = (ULONG)endpoint - OHCD_GlobalPool.VirtualToPhysical;
            endpoint->EndpointType = USB_ENDPOINT_TYPE_CONTROL;
            endpoint->HcEndpointDescriptor.Control.MaximumPacketSize = 8;
            OHCD_ScheduleAddEndpointControlOrBulk(deviceExtension, endpoint);
        }
    }
    KfLowerIrql(oldIrql);
    KeInitializeInterrupt(&OHCD_InterruptObject[HostControllerNumber], OHCD_InterruptService, deviceExtension,
                          PciDevice->ResourceData.Interrupt.Vector, PciDevice->ResourceData.Interrupt.Irql, 0, FALSE);
    KeConnectInterrupt(&OHCD_InterruptObject[HostControllerNumber]);
    deviceExtension->ShutdownRegistration.NotificationRoutine = OHCD_ShutDown;
    deviceExtension->ShutdownRegistration.Priority = 1;
    deviceExtension->ShutdownRegistration.ListEntry.Blink = &deviceExtension->ShutdownRegistration.ListEntry;
    deviceExtension->ShutdownRegistration.ListEntry.Flink = &deviceExtension->ShutdownRegistration.ListEntry;
    HalRegisterShutdownNotification(&deviceExtension->ShutdownRegistration, TRUE);
    registers->HcInterruptEnable = OHCD_INTERRUPTS;
    OHCD_RootHubInitialize(deviceExtension);
    return 0;
}

