/* The driver for hubs: a controller of the console is one, with its two slots.
   Each hub has one request (USBHUB_DEVICE_NODE::Urb), which is under way nearly all the time, and one function hands on to the next when it is done:
     getting to know the hub   USBHUB_AddDevice, USBHUB_EnumHubStage1, USBHUB_EnumHubStage2, USBHUB_EnumHubComplete, and USBHUB_PoweringPorts, which gives
                               power to one socket after the other
     waiting                   for the hub to report that something has changed (USBHUB_ChangeNotifyComplete): a bit for the hub and one for each socket
     looking at the changes    USBHUB_PortStatusChange1 takes the next bit and asks the hub what it is, USBHUB_PortStatusChange2 or USBHUB_HubStatusChange
                               gets the answer, USBHUB_PortProcessChange deals with it
                               and tells the hub that the change was seen; if none is left, it waits again
     going                     USBHUB_RemoveDevice marks the hub, the request that is under way comes back with an error, and the two endpoints are closed
                               (USBHUB_RemoveHubStage1, USBHUB_RemoveHubStage2)
   Resetting or switching off a socket for the enumeration has a request of its own, one for all hubs (USBHUB_DisableResetPort).
   (The reference: Usb/hub.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361. What is new in this
   version, the count of busy hubs and the wait after the ports are switched on, is written from the program.) */
#include "usb.h"

extern "C" {
__declspec(dllimport) BOOLEAN __stdcall KeCancelTimer(KTIMER *Timer);
__declspec(dllimport) BOOLEAN __stdcall KeSetTimer(KTIMER *Timer, LARGE_INTEGER DueTime, KDPC *Dpc);
}

typedef struct _USBHUB_DEVICE_NODE {
    UCHAR InUse : 1;
    UCHAR RemovePending : 1;                            /* the hub is gone; whoever sees this next begins to close it */
    UCHAR PoweringPorts : 1;                            /* not used here */
    UCHAR NotResponding : 1;                            /* given up after errors: no request is under way any more */
    UCHAR Busy : 1 /* our name */;                      /* it still has sockets to look at (USBHUB_SetBusy) */
    UCHAR Padding : 3;
    UCHAR InterruptEndpointAddress;
    UCHAR PortCount;                                    /* how many sockets, 7 at most */
    UCHAR PortProcessIndex;                             /* the socket that is being dealt with, from 1 on; 0 is the hub itself */
    UCHAR PortStatusChangeBitmap;                       /* what has changed and was not looked at yet: bit 0 the hub, bit n socket n */
    UCHAR PortConnectedBitmap;                          /* the sockets with a device that was reported: here bit 0 is socket 1 */
    UCHAR ErrorCount;                                   /* in a row */
    UCHAR InterruptEndpointMaxPacket;
    URB Urb;
    /* RequestBuffer: the hub's report, a bit for each socket and one for the hub. PortStatus: its answer about a socket (bits USB_PORT_, usb.h) or about
       itself (USBHUB_CHANGE_) */
    union { UCHAR RequestBuffer[4]; struct { USHORT Status; USHORT StatusChange; } PortStatus; };
    PVOID InterruptEndpointHandle;
} USBHUB_DEVICE_NODE, *PUSBHUB_DEVICE_NODE;

/* What is needed only once, because only one device at a time is got to know. ResetContext is the device whose socket is reset or switched off; NULL once
   the end of the reset was reported */
typedef struct _USBHUB_ENUM_BLOCK {
    UCHAR EnumBuffer[48]; URB ResetUrb; PVOID ResetContext; ULONG Pad; KTIMER WatchdogTimer; KDPC WatchdogTimerDpc; ULONG WatchdogReason;
    USBHUB_DEVICE_NODE *PoweringNode;                   /* +b0, our name: the hub whose ports were switched on last, as long as its first report is waited for */
} USBHUB_ENUM_BLOCK;

typedef struct _USBHUB_INFO { USHORT NodeCount; USHORT NodesInUse; USBHUB_DEVICE_NODE *Nodes; PUCHAR EndpointMemory; } USBHUB_INFO;

extern "C" void *__cdecl memset(void *, int, unsigned int);
#pragma intrinsic(memset)

extern USBHUB_ENUM_BLOCK GLOBAL_HubEnum;
extern USBHUB_INFO GLOBAL_HubInfo;
extern "C" __declspec(dllimport) void __stdcall KeInitializeTimerEx(KTIMER *Timer, ULONG Type);
void __stdcall USBHUB_WatchdogTimerProc(KDPC *Dpc, PVOID pvHubDevice, PVOID Unused1, PVOID Unused2);
void __stdcall USBHUB_SetEnumWatchdog(ULONG dwReason);
/* USBHUB_ENUM_BLOCK::WatchdogReason: what is waited for. The names are ours */
#define USBHUB_WATCHDOG_REQUEST     0       /* the answer to a request */
#define USBHUB_WATCHDOG_RESET       1
#define USBHUB_WATCHDOG_DISABLE     2
#define USBHUB_WATCHDOG_POWERING    3       /* the first report of a hub whose ports were switched on */
/* Of the USB standard for hubs: what can be switched on or off at a port, and what a port has to report (C_). The names are ours after the standard's */
#define USBHUB_DESCRIPTOR_TYPE              0x29
#define USBHUB_DESCRIPTOR_PORT_COUNT        2           /* which byte of the hub's description has the number of its sockets */
#define USBHUB_FEATURE_PORT_ENABLE          1
#define USBHUB_FEATURE_PORT_RESET           4
#define USBHUB_FEATURE_PORT_POWER           8
#define USBHUB_FEATURE_C_PORT_CONNECTION    0x10
#define USBHUB_FEATURE_C_PORT_ENABLE        0x11
#define USBHUB_FEATURE_C_PORT_SUSPEND       0x12
#define USBHUB_FEATURE_C_PORT_OVER_CURRENT  0x13
#define USBHUB_FEATURE_C_PORT_RESET         0x14
/* The same for the hub itself: what it has to report, and which bits of its StatusChange say so */
#define USBHUB_FEATURE_C_LOCAL_POWER        0
#define USBHUB_FEATURE_C_OVER_CURRENT       1
#define USBHUB_CHANGE_LOCAL_POWER           1
#define USBHUB_CHANGE_OVER_CURRENT          2
#define USBHUB_MAX_PORTS                    7           /* so that the report of the changes, a bit for each and one for the hub, is one byte. Our name, as the next */
#define USBHUB_MAX_ERRORS                   3           /* in a row; at the next the hub is given up */
void __stdcall USBD_HubBusy(void);
void __stdcall USBD_HubIdle(void);
void __stdcall USBHUB_EnumHubStage1(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_EnumHubStage2(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_EnumHubComplete(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_PoweringPorts(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_ChangeNotifyComplete(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_ClearInterruptStallComplete(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_PortStatusChange2(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_PortStatusChange1(IUsbDevice *HubDevice);
void __stdcall USBHUB_HubStatusChange(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_ClearHubFeatureComplete(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_PortProcessChange(IUsbDevice *HubDevice);
void __stdcall USBHUB_ClearPortFeatureComplete(URB *Urb, IUsbDevice *HubDevice);
extern "C" void __stdcall USBHUB_AddDevice(IUsbDevice *HubDevice);
extern "C" void __stdcall USBHUB_RemoveDevice(IUsbDevice *HubDevice);
void __stdcall USBHUB_RemoveHubStage1(IUsbDevice *HubDevice);
void __stdcall USBHUB_RemoveHubStage2(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_RemoveHubComplete(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_DisableResetPort(IUsbDevice *HubDevice, UCHAR PortNumber, PVOID Context, UCHAR Disable);
void __stdcall USBHUB_ResetComplete(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_DisableComplete(URB *Urb, IUsbDevice *HubDevice);
void __stdcall USBHUB_RelatchPortSpeed(IUsbDevice *HubDevice);
void __stdcall USBHUB_RelatchPortSpeedComplete(URB *Urb, IUsbDevice *HubDevice);
extern "C" __declspec(dllimport) void __stdcall KeInitializeDpc(KDPC *Dpc, void (__stdcall *DeferredRoutine)(KDPC *, PVOID, PVOID, PVOID), PVOID DeferredContext);

extern "C" void __stdcall USBHUB_Init(IUsbInit *Unused);

#pragma data_seg(".XPP$Data")
extern "C" XPP_DEVICE_TYPE *USBHUB_Types[1] = { NULL };

/* 0x981: class 9 (USB_DEVICE_CLASS_HUB), named in the description of the device (USBD_CLASS_OF_DEVICE). The game does not hear of hubs: they get no kind
   (SetClassSpecificType), and the only one in the table is NULL */
extern "C" USB_CLASS_DRIVER_DESCRIPTION USBHUB_Description = { 0x981, USBHUB_Init, USBHUB_AddDevice, USBHUB_RemoveDevice, 1, USBHUB_Types };

#pragma data_seg(".XPP$ClassY")
extern "C" USB_CLASS_DRIVER_DESCRIPTION *USBHUB_DescriptionPointer = &USBHUB_Description;
#pragma data_seg()
#pragma data_seg(".XPP$Data")

USBHUB_INFO GLOBAL_HubInfo;

USBHUB_ENUM_BLOCK GLOBAL_HubEnum;

/* Room for six hubs, or for fourteen with USBD_fMoreHubs. Four controllers and the hub inside some consoles (XBOX_FLAG_INTERNAL_HUB) make five; what the
   sixth is for the code does not say */
extern "C" void __stdcall USBHUB_Init(IUsbInit *Unused)
{
    GLOBAL_HubInfo.NodeCount = 6 + USBD_MORE_HUBS * (USBD_fMoreHubs != 0);
    GLOBAL_HubInfo.NodesInUse = 0;
    GLOBAL_HubInfo.Nodes = (USBHUB_DEVICE_NODE *)USBD_AllocatePool(GLOBAL_HubInfo.NodeCount * sizeof(USBHUB_DEVICE_NODE), USBHUB_TAG);
    memset(GLOBAL_HubInfo.Nodes, 0, GLOBAL_HubInfo.NodeCount * sizeof(USBHUB_DEVICE_NODE));
    KeInitializeTimerEx(&GLOBAL_HubEnum.WatchdogTimer, 0);
    GLOBAL_HubEnum.PoweringNode = NULL;
}

/* Notes whether a hub still has ports to look at, and keeps the count of such hubs. (Our name) */
void __stdcall USBHUB_SetBusy(USBHUB_DEVICE_NODE *Node, BOOL Busy)
{
    if (Node->Busy && !Busy) {
        USBD_HubIdle();
        Node->Busy = FALSE;
    } else if (!Node->Busy && Busy) {
        USBD_HubBusy();
        Node->Busy = TRUE;
    }
}

/* The time for something has run out (WatchdogReason) */
void __stdcall USBHUB_WatchdogTimerProc(KDPC *Dpc, PVOID pvHubDevice, PVOID Unused1, PVOID Unused2)
{
    IUsbDevice *hubDevice = (IUsbDevice *)pvHubDevice;
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)hubDevice->GetExtension();

    switch (GLOBAL_HubEnum.WatchdogReason) {
    case USBHUB_WATCHDOG_REQUEST:
        hubDevice->CancelRequest(&node->Urb);
        break;
    case USBHUB_WATCHDOG_RESET:
        hubDevice->ResetComplete(USBD_STATUS_REQUEST_FAILED, GLOBAL_HubEnum.ResetContext);
        break;
    case USBHUB_WATCHDOG_DISABLE:
        hubDevice->DisableComplete(USBD_STATUS_REQUEST_FAILED, GLOBAL_HubEnum.ResetContext);
        break;
    case USBHUB_WATCHDOG_POWERING:
        if (GLOBAL_HubEnum.PoweringNode) {
            USBHUB_SetBusy(GLOBAL_HubEnum.PoweringNode, FALSE);
            GLOBAL_HubEnum.PoweringNode = NULL;
        }
        break;
    }
}

/* Ten seconds for a request, 75 ms for the first report of a hub, half a second to reset a port or to switch it off. If a hub's first report is still waited for, that ends here */
void __stdcall USBHUB_SetEnumWatchdog(ULONG dwReason)
{
    LARGE_INTEGER due;

    if (GLOBAL_HubEnum.PoweringNode) {
        KeCancelTimer(&GLOBAL_HubEnum.WatchdogTimer);
        USBHUB_SetBusy(GLOBAL_HubEnum.PoweringNode, FALSE);
        GLOBAL_HubEnum.PoweringNode = NULL;
    }
    if (dwReason == USBHUB_WATCHDOG_REQUEST) {
        due.QuadPart = FROM_NOW_MS(10000);
    } else if (dwReason == USBHUB_WATCHDOG_POWERING) {
        due.QuadPart = FROM_NOW_MS(75);
    } else {
        due.QuadPart = FROM_NOW_MS(500);
    }
    GLOBAL_HubEnum.WatchdogReason = dwReason;
    KeSetTimer(&GLOBAL_HubEnum.WatchdogTimer, due, &GLOBAL_HubEnum.WatchdogTimerDpc);
}

/* A new hub: finds a free place for it, opens endpoint 0 and asks for the description of its configuration */
extern "C" void __stdcall USBHUB_AddDevice(IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node;
    ULONG index = 0;

    if (GLOBAL_HubInfo.NodesInUse < GLOBAL_HubInfo.NodeCount) {
        while (GLOBAL_HubInfo.Nodes[index].InUse) {
            index++;
        }
        GLOBAL_HubInfo.NodesInUse++;
        node = &GLOBAL_HubInfo.Nodes[index];
        HubDevice->SetExtension(node);
        node->InUse = TRUE;
        node->RemovePending = FALSE;
        node->NotResponding = FALSE;
        node->PortConnectedBitmap = 0;
        node->ErrorCount = 0;
        node->Urb.Header.Length = sizeof(URB_OPEN_ENDPOINT);
        node->Urb.Header.Function = URB_FUNCTION_OPEN_DEFAULT_ENDPOINT;
        node->Urb.Header.CompleteProc = NULL;
        HubDevice->SubmitRequest(&node->Urb);
        USB_BUILD_CONTROL_TRANSFER(&node->Urb.ControlTransfer, NULL, GLOBAL_HubEnum.EnumBuffer, sizeof(GLOBAL_HubEnum.EnumBuffer), USB_TRANSFER_DIRECTION_IN,
                                   (PURB_COMPLETE_PROC)USBHUB_EnumHubStage1, HubDevice, TRUE,
                                   USB_DEVICE_TO_HOST, USB_REQUEST_GET_DESCRIPTOR, USB_CONFIGURATION_DESCRIPTOR_TYPE << 8, 0, sizeof(GLOBAL_HubEnum.EnumBuffer));
        KeInitializeDpc(&GLOBAL_HubEnum.WatchdogTimerDpc, USBHUB_WatchdogTimerProc, HubDevice);
        USBHUB_SetEnumWatchdog(USBHUB_WATCHDOG_REQUEST);
        HubDevice->SubmitRequest(&node->Urb);
    } else {
        HubDevice->AddComplete(USBD_STATUS_NO_MEMORY);
    }
}

/* The hub has described its configuration: find the way on which it reports changes, open it, and choose the configuration */
void __stdcall USBHUB_EnumHubStage1(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();
    USB_CONFIGURATION_DESCRIPTOR *configuration;
    USB_ENDPOINT_DESCRIPTOR *endpoint;
    ULONG totalLength;
    ULONG offset;

    KeCancelTimer(&GLOBAL_HubEnum.WatchdogTimer);
    if (USBD_ERROR(Urb->Header.Status)) {
        goto failed;
    }
    configuration = (USB_CONFIGURATION_DESCRIPTOR *)GLOBAL_HubEnum.EnumBuffer;
    endpoint = (USB_ENDPOINT_DESCRIPTOR *)GLOBAL_HubEnum.EnumBuffer;
    offset = 0;
    if (configuration->wTotalLength > sizeof(GLOBAL_HubEnum.EnumBuffer)) {
        goto failed;
    }
    totalLength = configuration->wTotalLength;
    if (Urb->ControlTransfer.TransferBufferLength < totalLength) {
        goto failed;
    }
    do {
        offset += endpoint->bLength;
        if (endpoint->bLength == 0 || offset >= totalLength) {
            goto failed;
        }
        endpoint = (USB_ENDPOINT_DESCRIPTOR *)&GLOBAL_HubEnum.EnumBuffer[offset];
    } while (endpoint->bDescriptorType != USB_ENDPOINT_DESCRIPTOR_TYPE);
    if (endpoint->wMaxPacketSize <= sizeof(node->RequestBuffer)) {
        node->InterruptEndpointMaxPacket = (UCHAR)endpoint->wMaxPacketSize;
    } else {
        node->InterruptEndpointMaxPacket = sizeof(node->RequestBuffer);
    }
    node->InterruptEndpointAddress = endpoint->bEndpointAddress;
    /* the chip is to ask it in every 16th frame */
    USB_BUILD_OPEN_ENDPOINT(&Urb->OpenEndpoint, endpoint->bEndpointAddress, endpoint->bmAttributes & USB_ENDPOINT_TYPE_MASK, node->InterruptEndpointMaxPacket, 16);
    if (USBD_ERROR(HubDevice->SubmitRequest(Urb))) {
        goto failed;
    }
    node->InterruptEndpointHandle = Urb->OpenEndpoint.EndpointHandle;
    USB_BUILD_SET_CONFIGURATION(&Urb->ControlTransfer, configuration->bConfigurationValue, (PURB_COMPLETE_PROC)USBHUB_EnumHubStage2, HubDevice);
    USBHUB_SetEnumWatchdog(USBHUB_WATCHDOG_REQUEST);
    HubDevice->SubmitRequest(Urb);
    return;

failed:
    USBHUB_RemoveHubStage2(Urb, HubDevice);
}

/* The configuration is chosen: ask for the description that only hubs have. Its first 8 bytes are enough */
void __stdcall USBHUB_EnumHubStage2(URB *Urb, IUsbDevice *HubDevice)
{
    KeCancelTimer(&GLOBAL_HubEnum.WatchdogTimer);
    if (USBD_ERROR(Urb->Header.Status)) {
        USBHUB_RemoveHubStage1(HubDevice);
    } else {
        USB_BUILD_CONTROL_TRANSFER(&Urb->ControlTransfer, NULL, GLOBAL_HubEnum.EnumBuffer, 8, USB_TRANSFER_DIRECTION_IN, (PURB_COMPLETE_PROC)USBHUB_EnumHubComplete, HubDevice, TRUE,
                                   USB_DEVICE_TO_HOST | USB_CLASS_COMMAND | USB_COMMAND_TO_DEVICE, USB_REQUEST_GET_DESCRIPTOR, USBHUB_DESCRIPTOR_TYPE << 8, 0, 8);
        USBHUB_SetEnumWatchdog(USBHUB_WATCHDOG_REQUEST);
        HubDevice->SubmitRequest(Urb);
    }
}

/* The hub is known and is reported as ready (AddComplete), so the next device can have its turn. Only then do its sockets get power, socket 1 first */
void __stdcall USBHUB_EnumHubComplete(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    KeCancelTimer(&GLOBAL_HubEnum.WatchdogTimer);
    if (USBD_ERROR(Urb->Header.Status)) {
        USBHUB_RemoveHubStage1(HubDevice);
    } else {
        node->PortCount = GLOBAL_HubEnum.EnumBuffer[USBHUB_DESCRIPTOR_PORT_COUNT];
        if (node->PortCount > USBHUB_MAX_PORTS) {
            node->PortCount = USBHUB_MAX_PORTS;
        }
        USBHUB_SetEnumWatchdog(USBHUB_WATCHDOG_POWERING);
        GLOBAL_HubEnum.PoweringNode = node;
        USBHUB_SetBusy(node, TRUE);
        HubDevice->AddComplete(USBD_STATUS_SUCCESS);
        node->PortProcessIndex = 1;
        USB_BUILD_CONTROL_TRANSFER(&node->Urb.ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)USBHUB_PoweringPorts, HubDevice, FALSE,
                                   USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_OTHER, USB_REQUEST_SET_FEATURE, USBHUB_FEATURE_PORT_POWER, 1, 0);
        HubDevice->SubmitRequest(&node->Urb);
    }
}

/* A socket has power: sends the same request for the next one, or after the last one begins to wait for the hub's reports. Whether the request went well is
   not looked at */
void __stdcall USBHUB_PoweringPorts(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    if (node->PortProcessIndex == node->PortCount) {
        node->PortProcessIndex = 0;
        node->Urb.ControlTransfer.EndpointHandle = node->InterruptEndpointHandle;
        node->Urb.ControlTransfer.TransferBuffer = node->RequestBuffer;
        node->Urb.Header.Length = sizeof(URB_BULK_OR_INTERRUPT_TRANSFER);
        node->Urb.Header.Function = URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER;
        node->Urb.Header.CompleteProc = (PURB_COMPLETE_PROC)USBHUB_ChangeNotifyComplete;
        node->Urb.Header.CompleteContext = HubDevice;
        node->Urb.ControlTransfer.TransferBufferLength = node->InterruptEndpointMaxPacket;
        node->Urb.ControlTransfer.TransferDirection = USB_TRANSFER_DIRECTION_IN;
        node->Urb.ControlTransfer.ShortTransferOK = TRUE;
        node->Urb.ControlTransfer.InterruptDelay = USBD_DELAY_INTERRUPT_0_MS;
    } else {
        node->PortProcessIndex++;
        Urb->ControlTransfer.SetupPacket.wIndex = node->PortProcessIndex;
    }
    HubDevice->SubmitRequest(&node->Urb);
}

/* The hub has reported changes, or the request for its report failed. A hub that is gone comes in here too, because its request fails. After an error the
   endpoint must be set free again, in the hub first (USBHUB_ClearInterruptStallComplete does the rest) */
void __stdcall USBHUB_ChangeNotifyComplete(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    if (node->RemovePending) {
        USBHUB_RemoveHubStage1(HubDevice);
    } else if (USBD_SUCCESS(Urb->Header.Status)) {
        UCHAR bits;

        if (node == GLOBAL_HubEnum.PoweringNode) {
            KeCancelTimer(&GLOBAL_HubEnum.WatchdogTimer);
            GLOBAL_HubEnum.PoweringNode = NULL;
        }
        USBHUB_SetBusy(node, TRUE);
        node->ErrorCount = 0;
        bits = 1 << (node->PortCount + 1);
        node->PortStatusChangeBitmap = (UCHAR)(bits - 1) & node->RequestBuffer[0];
        USBHUB_PortStatusChange1(HubDevice);
    } else {
        node->ErrorCount++;
        if (node->ErrorCount > USBHUB_MAX_ERRORS) {
            node->NotResponding = TRUE;
            HubDevice->DeviceNotResponding();
        } else {
            USB_BUILD_CONTROL_TRANSFER(&Urb->ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)USBHUB_ClearInterruptStallComplete, HubDevice, FALSE,
                                       USB_HOST_TO_DEVICE | USB_COMMAND_TO_ENDPOINT, USB_REQUEST_CLEAR_FEATURE, USB_FEATURE_ENDPOINT_STALL,
                                       node->InterruptEndpointAddress, 0);
            HubDevice->SubmitRequest(Urb);
        }
    }
}

/* The hub has set its endpoint free: do the same on our side, begin with the first kind of packet, and ask for the report again */
void __stdcall USBHUB_ClearInterruptStallComplete(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    if (node->RemovePending) {
        USBHUB_RemoveHubStage1(HubDevice);
    } else if (USBD_ERROR(Urb->Header.Status)) {
        node->NotResponding = TRUE;
        HubDevice->DeviceNotResponding();
    } else {
        Urb->Header.CompleteProc = NULL;
        Urb->Header.Length = sizeof(URB_GET_SET_ENDPOINT_STATE);
        Urb->Header.Function = URB_FUNCTION_SET_ENDPOINT_STATE;
        Urb->GetSetEndpointState.EndpointHandle = node->InterruptEndpointHandle;
        Urb->GetSetEndpointState.EndpointState = USB_ENDPOINT_STATE_DATA_TOGGLE_RESET;
        HubDevice->SubmitRequest(Urb);
        Urb->Header.Length = sizeof(URB_BULK_OR_INTERRUPT_TRANSFER);
        Urb->Header.Function = URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER;
        Urb->Header.CompleteProc = (PURB_COMPLETE_PROC)USBHUB_ChangeNotifyComplete;
        Urb->Header.CompleteContext = HubDevice;
        Urb->ControlTransfer.EndpointHandle = node->InterruptEndpointHandle;
        Urb->ControlTransfer.TransferBuffer = node->RequestBuffer;
        Urb->ControlTransfer.TransferBufferLength = node->InterruptEndpointMaxPacket;
        Urb->ControlTransfer.TransferDirection = USB_TRANSFER_DIRECTION_IN;
        Urb->ControlTransfer.ShortTransferOK = TRUE;
        Urb->ControlTransfer.InterruptDelay = USBD_DELAY_INTERRUPT_0_MS;
        HubDevice->SubmitRequest(Urb);
    }
}

/* The state of a socket has come (PortStatus); after an error the hub is asked again */
void __stdcall USBHUB_PortStatusChange2(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    if (node->RemovePending) {
        USBHUB_RemoveHubStage1(HubDevice);
    } else if (USBD_SUCCESS(Urb->Header.Status)) {
        node->ErrorCount = 0;
        USBHUB_PortProcessChange(HubDevice);
    } else {
        node->ErrorCount++;
        if (node->ErrorCount > USBHUB_MAX_ERRORS) {
            node->NotResponding = TRUE;
            HubDevice->DeviceNotResponding();
        } else {
            Urb->ControlTransfer.TransferBufferLength = sizeof(node->RequestBuffer);
            HubDevice->SubmitRequest(Urb);
        }
    }
}

// A hub has reported changes, a bit for itself and one for each socket. This takes the next bit and asks what changed there; when none is left, it waits for the next report.
void __stdcall USBHUB_PortStatusChange1(IUsbDevice *HubDevice)
{
    PUSBHUB_DEVICE_NODE hubNode = (PUSBHUB_DEVICE_NODE)HubDevice->GetExtension();
    UCHAR mask = 1;

    for (hubNode->PortProcessIndex = 0; hubNode->PortProcessIndex <= hubNode->PortCount; hubNode->PortProcessIndex++, mask <<= 1) {
        if (hubNode->PortStatusChangeBitmap & mask) {
            hubNode->PortStatusChangeBitmap &= ~mask;
            break;
        }
    }

    if(hubNode->PortProcessIndex > hubNode->PortCount)
    {
        USB_BUILD_BULK_OR_INTERRUPT_TRANSFER(
                (PURB_BULK_OR_INTERRUPT_TRANSFER)&hubNode->Urb,
                hubNode->InterruptEndpointHandle,
                hubNode->RequestBuffer,
                hubNode->InterruptEndpointMaxPacket,
                USB_TRANSFER_DIRECTION_IN,
                (PURB_COMPLETE_PROC)USBHUB_ChangeNotifyComplete,
                (PVOID)HubDevice,
                TRUE
                );
        USBHUB_SetBusy(hubNode, FALSE);
    }
    else if(0==hubNode->PortProcessIndex)
    {
        USB_BUILD_CONTROL_TRANSFER(
            (PURB_CONTROL_TRANSFER)&hubNode->Urb,
            NULL,
            hubNode->RequestBuffer,
            sizeof(hubNode->RequestBuffer),
            USB_TRANSFER_DIRECTION_IN,
            (PURB_COMPLETE_PROC)USBHUB_HubStatusChange,
            (PVOID)HubDevice,
            FALSE,
            USB_DEVICE_TO_HOST | USB_CLASS_COMMAND | USB_COMMAND_TO_DEVICE,
            USB_REQUEST_GET_STATUS,
            0,
            0,
            sizeof(hubNode->RequestBuffer)
            );
    }
    else
    {
        USB_BUILD_CONTROL_TRANSFER(
            (PURB_CONTROL_TRANSFER)&hubNode->Urb,
            NULL,
            hubNode->RequestBuffer,
            sizeof(hubNode->RequestBuffer),
            USB_TRANSFER_DIRECTION_IN,
            (PURB_COMPLETE_PROC)USBHUB_PortStatusChange2,
            (PVOID)HubDevice,
            FALSE,
            USB_DEVICE_TO_HOST | USB_CLASS_COMMAND | USB_COMMAND_TO_OTHER,
            USB_REQUEST_GET_STATUS,
            0,
            hubNode->PortProcessIndex,
            sizeof(hubNode->RequestBuffer)
            );
    }

    HubDevice->SubmitRequest(&hubNode->Urb);
}

/* The state of the hub itself has come. Nothing is done about a change of its power or too much current; the hub is only told that it was seen. If both have
   changed, the second has to come with the next report */
void __stdcall USBHUB_HubStatusChange(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    if (node->RemovePending) {
        USBHUB_RemoveHubStage1(HubDevice);
    } else if (USBD_ERROR(Urb->Header.Status)) {
        node->ErrorCount++;
        if (node->ErrorCount > USBHUB_MAX_ERRORS) {
            node->NotResponding = TRUE;
            HubDevice->DeviceNotResponding();
        } else {
            Urb->ControlTransfer.TransferBufferLength = sizeof(node->RequestBuffer);
            HubDevice->SubmitRequest(Urb);
        }
    } else {
        USHORT change = node->PortStatus.StatusChange;
        USHORT feature;

        node->ErrorCount = 0;
        if (change & USBHUB_CHANGE_LOCAL_POWER) {
            feature = USBHUB_FEATURE_C_LOCAL_POWER;
            node->PortStatus.StatusChange &= ~USBHUB_CHANGE_LOCAL_POWER;
        } else if (change & USBHUB_CHANGE_OVER_CURRENT) {
            feature = USBHUB_FEATURE_C_OVER_CURRENT;
            node->PortStatus.StatusChange &= ~USBHUB_CHANGE_OVER_CURRENT;
        } else {
            USBHUB_PortStatusChange1(HubDevice);
            return;
        }
        USB_BUILD_CONTROL_TRANSFER(&node->Urb.ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)USBHUB_ClearHubFeatureComplete, HubDevice, FALSE,
                                   USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_DEVICE, USB_REQUEST_CLEAR_FEATURE, feature, 0, 0);
        HubDevice->SubmitRequest(&node->Urb);
    }
}

/* The hub has cleared the note: on to the next bit */
void __stdcall USBHUB_ClearHubFeatureComplete(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    if (node->RemovePending) {
        USBHUB_RemoveHubStage1(HubDevice);
    } else if (USBD_ERROR(Urb->Header.Status)) {
        node->ErrorCount++;
        if (node->ErrorCount > USBHUB_MAX_ERRORS) {
            node->NotResponding = TRUE;
            HubDevice->DeviceNotResponding();
        } else {
            Urb->ControlTransfer.TransferBufferLength = sizeof(node->RequestBuffer);        /* a slip of the original: this request has no data, and no buffer */
            HubDevice->SubmitRequest(Urb);
        }
    } else {
        node->ErrorCount = 0;
        USBHUB_PortStatusChange1(HubDevice);
    }
}

/* Deals with one change of a socket and has the hub clear the note of it; runs again until StatusChange is empty. The end of a reset comes first, then a
   device that has come or gone; of the other three it only clears the note */
void __stdcall USBHUB_PortProcessChange(IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();
    USHORT change = node->PortStatus.StatusChange;
    USHORT feature;

    if (change & USB_PORT_RESET) {
        if (GLOBAL_HubEnum.WatchdogReason == USBHUB_WATCHDOG_RESET && GLOBAL_HubEnum.ResetContext != NULL) {
            LONG resetStatus = USBD_STATUS_SUCCESS;
            PVOID context;

            KeCancelTimer(&GLOBAL_HubEnum.WatchdogTimer);
            if ((node->PortStatus.Status & USB_PORT_ENABLED) && !(node->PortStatus.Status & USB_PORT_RESET)) {
                if (node->PortStatus.Status & USB_PORT_LOW_SPEED) {
                    resetStatus = USBD_STATUS_LOWSPEED;
                }
            } else {
                resetStatus = USBD_STATUS_REQUEST_FAILED;
            }
            context = GLOBAL_HubEnum.ResetContext;
            GLOBAL_HubEnum.ResetContext = NULL;
            HubDevice->ResetComplete(resetStatus, context);
        }
        node->PortStatus.StatusChange &= ~USB_PORT_RESET;
        feature = USBHUB_FEATURE_C_PORT_RESET;
    } else if (change & USB_PORT_CONNECTED) {
        UCHAR port = node->PortProcessIndex;
        UCHAR mask = (UCHAR)(1 << (port - 1));

        /* A device is there. If one was there before, it is another one now. USBHUB_RelatchPortSpeed reports it and has the note cleared */
        if (node->PortStatus.Status & USB_PORT_CONNECTED) {
            if (node->PortConnectedBitmap & mask) {
                HubDevice->DeviceDisconnected(port);
            }
            USBHUB_RelatchPortSpeed(HubDevice);
            return;
        }
        if (mask & node->PortConnectedBitmap) {
            node->PortConnectedBitmap &= ~mask;
            HubDevice->DeviceDisconnected(port);
        }
        node->PortStatus.StatusChange &= ~USB_PORT_CONNECTED;
        feature = USBHUB_FEATURE_C_PORT_CONNECTION;
    } else if (change & USB_PORT_ENABLED) {
        node->PortStatus.StatusChange &= ~USB_PORT_ENABLED;
        feature = USBHUB_FEATURE_C_PORT_ENABLE;
    } else if (change & USB_PORT_SUSPENDED) {
        node->PortStatus.StatusChange &= ~USB_PORT_SUSPENDED;
        feature = USBHUB_FEATURE_C_PORT_SUSPEND;
    } else if (change & USB_PORT_OVER_CURRENT) {
        node->PortStatus.StatusChange &= ~USB_PORT_OVER_CURRENT;
        feature = USBHUB_FEATURE_C_PORT_OVER_CURRENT;
    } else {
        node->PortStatus.StatusChange = 0;
        USBHUB_ClearPortFeatureComplete(&node->Urb, HubDevice);
        return;
    }
    USB_BUILD_CONTROL_TRANSFER(&node->Urb.ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)USBHUB_ClearPortFeatureComplete, HubDevice, FALSE,
                               USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_OTHER, USB_REQUEST_CLEAR_FEATURE, feature, node->PortProcessIndex, 0);
    HubDevice->SubmitRequest(&node->Urb);
}

/* The hub has cleared a note: on to the next change of the same socket, or to the next bit. Whether the request went well is not looked at */
void __stdcall USBHUB_ClearPortFeatureComplete(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    if (node->RemovePending) {
        USBHUB_RemoveHubStage1(HubDevice);
    } else if (node->PortStatus.StatusChange != 0) {
        USBHUB_PortProcessChange(HubDevice);
    } else {
        USBHUB_PortStatusChange1(HubDevice);
    }
}

/* The hub is gone, and with it the devices in its sockets. The hub's own request is still under way and will fail, and the function that gets it sees
   RemovePending and closes the hub. Only if none is under way any more (NotResponding) must it be done here */
extern "C" void __stdcall USBHUB_RemoveDevice(IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();
    ULONG mask;
    UCHAR portIndex;

    node->RemovePending = TRUE;
    mask = 1;
    portIndex = 1;
    do {
        if (node->PortConnectedBitmap & mask) {
            HubDevice->DeviceDisconnected(portIndex);
            node->PortConnectedBitmap &= ~mask;
        }
        mask <<= 1;
        portIndex++;
    } while (portIndex <= node->PortCount);
    if (node->NotResponding) {
        USBHUB_RemoveHubStage1(HubDevice);
    }
}

/* Closes the endpoint for the reports, then USBHUB_RemoveHubStage2 closes endpoint 0. The same way is gone when a hub cannot be got to know */
void __stdcall USBHUB_RemoveHubStage1(IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    node->Urb.Header.Length = sizeof(URB_CLOSE_ENDPOINT);
    node->Urb.Header.Function = URB_FUNCTION_CLOSE_ENDPOINT;
    node->Urb.Header.CompleteProc = (PURB_COMPLETE_PROC)USBHUB_RemoveHubStage2;
    node->Urb.Header.CompleteContext = HubDevice;
    node->Urb.CloseEndpoint.EndpointHandle = node->InterruptEndpointHandle;
    HubDevice->SubmitRequest(&node->Urb);
}

void __stdcall USBHUB_RemoveHubStage2(URB *Urb, IUsbDevice *HubDevice)
{
    Urb->Header.Length = sizeof(URB_CLOSE_ENDPOINT);
    Urb->Header.Function = URB_FUNCTION_CLOSE_DEFAULT_ENDPOINT;
    Urb->Header.CompleteProc = (PURB_COMPLETE_PROC)USBHUB_RemoveHubComplete;
    Urb->Header.CompleteContext = HubDevice;
    HubDevice->SubmitRequest(Urb);
}

/* Both are closed. The answer goes to whoever waits for it: RemoveComplete for a hub that is gone, AddComplete with an error for one that could not be got
   to know */
void __stdcall USBHUB_RemoveHubComplete(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();

    HubDevice->SetExtension(NULL);
    node->InUse = FALSE;
    GLOBAL_HubInfo.NodesInUse--;
    if (node->RemovePending) {
        USBHUB_SetBusy(node, FALSE);
        if (node == GLOBAL_HubEnum.PoweringNode) {
            KeCancelTimer(&GLOBAL_HubEnum.WatchdogTimer);
            GLOBAL_HubEnum.PoweringNode = NULL;
        }
        HubDevice->RemoveComplete();
    } else {
        HubDevice->AddComplete(USBD_STATUS_NO_MEMORY);
    }
}

/* For the enumeration: resets a socket (Disable 0), or takes away its "enable", so that it passes no more data (Disable 1). Context is the device in it. The
   answer goes to IUsbDevice::ResetComplete or DisableComplete.
   That a reset is over the hub reports as a change of the socket, so USBHUB_PortProcessChange gives that answer, and the end of the request itself
   (USBHUB_ResetComplete) says only that the hub has understood */
void __stdcall USBHUB_DisableResetPort(IUsbDevice *HubDevice, UCHAR PortNumber, PVOID Context, UCHAR Disable)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();
    UCHAR request = USB_REQUEST_SET_FEATURE;
    USHORT feature = USBHUB_FEATURE_PORT_RESET;
    ULONG reason = USBHUB_WATCHDOG_RESET;
    void (__stdcall *proc)(URB *, IUsbDevice *) = USBHUB_ResetComplete;

    if (node == NULL || node->PortCount < PortNumber) {
        HubDevice->ResetComplete(USBD_STATUS_INVALID_PARAMETER, Context);
        return;
    }
    GLOBAL_HubEnum.ResetContext = Context;
    if (Disable) {
        feature = request = 1;                          /* USB_REQUEST_CLEAR_FEATURE and USBHUB_FEATURE_PORT_ENABLE */
        proc = USBHUB_DisableComplete;
        reason = USBHUB_WATCHDOG_DISABLE;
    }
    USB_BUILD_CONTROL_TRANSFER(&GLOBAL_HubEnum.ResetUrb.ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)proc, HubDevice, FALSE,
                               USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_OTHER, request, feature, PortNumber, 0);
    USBHUB_SetEnumWatchdog(reason);
    HubDevice->SubmitRequest(&GLOBAL_HubEnum.ResetUrb);
}

void __stdcall USBHUB_ResetComplete(URB *Urb, IUsbDevice *HubDevice)
{
    if (USBD_ERROR(Urb->Header.Status)) {
        KeCancelTimer(&GLOBAL_HubEnum.WatchdogTimer);
        HubDevice->ResetComplete(Urb->Header.Status, GLOBAL_HubEnum.ResetContext);
    }
}

void __stdcall USBHUB_DisableComplete(URB *Urb, IUsbDevice *HubDevice)
{
    KeCancelTimer(&GLOBAL_HubEnum.WatchdogTimer);
    HubDevice->DisableComplete(Urb->Header.Status, GLOBAL_HubEnum.ResetContext);
}

/* A new device is in the socket: before it is reported, the socket's "enable" is taken away. What for, the function's name says: so that the hub finds out
   the device's speed again; the next reset switches it on */
void __stdcall USBHUB_RelatchPortSpeed(IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();
    USHORT port = node->PortProcessIndex;

    USB_BUILD_CONTROL_TRANSFER(&node->Urb.ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)USBHUB_RelatchPortSpeedComplete, HubDevice, FALSE,
                               USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_OTHER, USB_REQUEST_CLEAR_FEATURE, USBHUB_FEATURE_PORT_ENABLE, port, 0);
    HubDevice->SubmitRequest(&node->Urb);
}

// The socket no longer passes data (its "enable" is taken away): now the device in it is reported to the driver above, and the hub is told that its report of a new device was seen.
void __stdcall USBHUB_RelatchPortSpeedComplete(URB *Urb, IUsbDevice *HubDevice)
{
    USBHUB_DEVICE_NODE *node = (USBHUB_DEVICE_NODE *)HubDevice->GetExtension();
    ULONG port;
    UCHAR mask;

    node->PortStatus.StatusChange &= ~USB_PORT_CONNECTED;
    port = node->PortProcessIndex;
    mask = 1 << (node->PortProcessIndex - 1);
    HubDevice->DeviceConnected(port, USBD_ENUM_RETRIES);
    node->PortConnectedBitmap |= mask;
    USB_BUILD_CONTROL_TRANSFER(&node->Urb.ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)USBHUB_ClearPortFeatureComplete, HubDevice, FALSE,
                               USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_OTHER, USB_REQUEST_CLEAR_FEATURE, USBHUB_FEATURE_C_PORT_CONNECTION, node->PortProcessIndex, 0);
    HubDevice->SubmitRequest(&node->Urb);
}

