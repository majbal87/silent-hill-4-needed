/* The driver of the controllers: getting to know a new device, opening and closing it for the game, its reports in and out.
   A new device (XID_AddDevice) is asked to describe itself as one for the Xbox. If it does, XID_EnumComplete notes its kind and it is ready; if not, it may
   be a keyboard or a mouse for a PC, and is asked on by XID_EnumOtherDevice. The game opens it with XInputOpen (xidinp.cpp), which comes to XID_fOpenDevice.
   From then on, with AutoPoll as both kinds here have it, one request is always under way: when a report has come, XID_InputReportComplete keeps it for
   XInputGetState and asks for the next. What the game sends (XID_fSendDeviceReport) lies in memory of the game, with a request of its own.
   Closing has two reasons, the game (XID_fCloseDevice) or a device that is gone (XID_RemoveDevice). Both begin XID_CloseEndpoints; the game can keep its
   handle when the device is gone, and still has to close it.
   What is changed while the driver runs is changed at the level DISPATCH, so the functions do not interrupt each other. Only the end of XID_fCloseDevice,
   where the block goes back to the free ones, runs outside it.
   (The start, XID_Init, was written after the reference's Usb/xid.cpp;
   everything from XID_SetEnumWatchdog on is written from the program.)
   Names of ours: all of the functions from XID_SetEnumWatchdog on, except XID_AddDevice, XID_RemoveDevice, XID_fOpenDevice, XID_fCloseDevice and XID_fSendDeviceReport. */
#include "xid.h"

extern "C" {
__declspec(dllimport) void __stdcall KeInitializeTimerEx(KTIMER *Timer, ULONG Type);
__declspec(dllimport) void __stdcall KeInitializeDpc(KDPC *Dpc, void (__stdcall *DeferredRoutine)(KDPC *, PVOID, PVOID, PVOID), PVOID DeferredContext);
__declspec(dllimport) BOOLEAN __stdcall KeSetTimer(KTIMER *Timer, LARGE_INTEGER DueTime, KDPC *Dpc);
__declspec(dllimport) BOOLEAN __stdcall KeCancelTimer(KTIMER *Timer);
__declspec(dllimport) LONG __stdcall KeSetEvent(KEVENT *Event, LONG Increment, BOOLEAN Wait);
__declspec(dllimport) NTSTATUS __stdcall KeWaitForSingleObject(PVOID Object, ULONG WaitReason, ULONG WaitMode, BOOLEAN Alertable, LARGE_INTEGER *Timeout);
__declspec(dllimport) KIRQL __stdcall KeRaiseIrqlToDpcLevel(void);
__declspec(dllimport) void __fastcall KfLowerIrql(KIRQL NewIrql);
typedef struct _OBJECT_TYPE OBJECT_TYPE;
__declspec(dllimport) extern OBJECT_TYPE ExEventObjectType;
__declspec(dllimport) NTSTATUS __stdcall ObReferenceObjectByHandle(PVOID Handle, OBJECT_TYPE *ObjectType, PVOID *Object);
__declspec(dllimport) void __fastcall ObfDereferenceObject(PVOID Object);
void *__cdecl memset(void *, int, unsigned int);
void *__cdecl memcpy(void *, const void *, unsigned int);
void __stdcall XID_Init(IUsbInit *UsbInit);
void __stdcall XID_AddDevice(IUsbDevice *Device);
void __stdcall XID_RemoveDevice(IUsbDevice *Device);

#pragma data_seg(".XPP$Data")
/* Two classes for the USB driver, by the number that a device gives as its class: 0x58, most likely that of the controllers made for the Xbox, and 3 (HID), that of keyboards, mice and the like.
   The kinds of devices are filled in at the start */
USB_CLASS_DRIVER_DESCRIPTION XID_1Description = { 0xFFFF5882, XID_Init, XID_AddDevice, XID_RemoveDevice, 1, NULL };
USB_CLASS_DRIVER_DESCRIPTION XID_Description = { 0xFFFF0382, XID_Init, XID_AddDevice, XID_RemoveDevice, 1, NULL };
}
#pragma intrinsic(memcpy, memset)

/* For each device one control endpoint, two for reports, and 10 descriptors at most for a question. XID_Init fills in the kind of socket and the number of
   devices */
USB_RESOURCE_REQUIREMENTS XID_gResourceRequirements = { 0, 0, 0, 1, 0, 2, 0xa, 0, 0, 0 };
int g_xidInitialized = 0;
#pragma data_seg()

XID_GLOBALS XID_Globals;

#define XID_MAX_TYPES 20                                /* our name */
#define XID_MAX_DEVICES_DIRECT 4                        /* ours: a console has four sockets ... */
#define XID_MAX_DEVICES_SLOTS 8                         /* ... and a controller two slots */

/* Counts what the game may open at most, takes the memory for it in one piece and puts the blocks for open devices on a list of free ones */
void __stdcall XID_Init(IUsbInit *UsbInit)
{
    XPP_DEVICE_TYPE *deviceTypes[XID_MAX_TYPES];
    ULONG typeCount = 0;
    ULONG directCount = 0;
    ULONG topCount = 0;
    ULONG bottomCount = 0;
    ULONG handleCount;
    BOOL useDefaultCount;
    XID_TYPE_INFORMATION **entry;
    XID_OPEN_DEVICE *handle;
    ULONG index;
    PUCHAR memory;
    ULONG size;

    if (g_xidInitialized) {
        return;
    }
    g_xidInitialized = 1;
    useDefaultCount = UsbInit->UseDefaultCount();
    for (entry = &g_DeviceTypeInfoTableBegin + 1; entry < &g_DeviceTypeInfoTableEnd; entry++) {
        if (*entry) {
            deviceTypes[typeCount++] = (*entry)->XppType;
            if (!useDefaultCount) {
                (*entry)->bRemainingHandles = (UCHAR)UsbInit->GetMaxDeviceTypeCount((*entry)->XppType);
            }
            if ((*entry)->pfnInit) {
                (*entry)->pfnInit();
            }
            if ((*entry)->ulFlags & XID_TYPE_TOP_SLOT) {
                topCount += (*entry)->bRemainingHandles;
            } else if ((*entry)->ulFlags & XID_TYPE_BOTTOM_SLOT) {
                bottomCount += (*entry)->bRemainingHandles;
            } else {
                directCount += (*entry)->bRemainingHandles;
            }
        }
    }

    /* places for all that can be plugged in, also for what the game does not open: four in the sockets, four more if the game uses upper slots only, and
       eight more if it uses lower ones */
    if (bottomCount) {
        XID_Globals.DeviceNodeCount = 12;
    } else if (topCount) {
        XID_Globals.DeviceNodeCount = 8;
    } else {
        XID_Globals.DeviceNodeCount = 4;
    }
    if (directCount > XID_MAX_DEVICES_DIRECT) {
        directCount = XID_MAX_DEVICES_DIRECT;
    }
    if (topCount > XID_MAX_DEVICES_DIRECT) {
        topCount = XID_MAX_DEVICES_DIRECT;
    }
    handleCount = topCount + bottomCount;
    if (handleCount > XID_MAX_DEVICES_SLOTS) {
        handleCount = XID_MAX_DEVICES_SLOTS;
    }
    handleCount += directCount;

    /* in this order: the list of the kinds, the blocks for open devices, the places */
    size = handleCount * sizeof(XID_OPEN_DEVICE) + XID_Globals.DeviceNodeCount * sizeof(XID_DEVICE_NODE) + typeCount * sizeof(deviceTypes[0]);
    memory = (PUCHAR)USBD_AllocatePool(size, XID_TAG);
    XID_Description.DeviceTypeCount = XID_1Description.DeviceTypeCount = typeCount;
    XID_Description.DeviceTypes = XID_1Description.DeviceTypes = (XPP_DEVICE_TYPE **)memory;
    memcpy(memory, deviceTypes, typeCount * sizeof(deviceTypes[0]));

    handle = (XID_OPEN_DEVICE *)(memory + typeCount * sizeof(deviceTypes[0]));
    XID_Globals.DeviceHandles = NULL;
    for (index = 0; index < handleCount; index++) {
        handle->NextOpenDevice = XID_Globals.DeviceHandles;
        XID_Globals.DeviceHandles = handle;
        handle++;
    }
    XID_Globals.DeviceNodes = (XID_DEVICE_NODE *)handle;
    XID_Globals.DeviceNodeInUseCount = 0;
    for (index = 0; index < XID_Globals.DeviceNodeCount; index++) {
        XID_Globals.DeviceNodes[index].InUse = 0;
    }

    if (directCount) {
        XID_gResourceRequirements.ConnectorType = USB_CONNECTOR_DIRECT;
        XID_gResourceRequirements.MaxDevices = (UCHAR)directCount;
        UsbInit->RegisterResources(&XID_gResourceRequirements);
    }
    if (bottomCount) {
        XID_gResourceRequirements.ConnectorType = USB_CONNECTOR_BOTTOM_SLOT;
        XID_gResourceRequirements.MaxDevices = (UCHAR)bottomCount;
        UsbInit->RegisterResources(&XID_gResourceRequirements);
    }
    if (topCount) {
        XID_gResourceRequirements.ConnectorType = USB_CONNECTOR_TOP_SLOT;
        XID_gResourceRequirements.MaxDevices = (UCHAR)topCount;
        UsbInit->RegisterResources(&XID_gResourceRequirements);
    }
    KeInitializeTimerEx(&XID_Globals.EnumWatchdogTimer, 0);
}

#define ERROR_NOT_SUPPORTED 50
#define STATUS_TIMEOUT 0x102
#define XID_MAX_ERRORS 4                                /* so many failed reports in a row, and the device counts as gone. Our name */

void __stdcall XID_EnumComplete(URB *Urb, XID_DEVICE_NODE *XidNode);
void __stdcall XID_CloseEndpoints(URB *Urb, XID_OPEN_DEVICE *OpenDevice);
void __stdcall XID_ClearInputStallComplete(URB *Urb, XID_OPEN_DEVICE *OpenDevice);
void __stdcall XID_SyncComplete(URB *Urb, KEVENT *SyncEvent);
void __fastcall XID_fCloseDevice(XID_OPEN_DEVICE *OpenDevice);

/* Gives the device five seconds for its next answer */
void __stdcall XID_SetEnumWatchdog(void)
{
    LARGE_INTEGER due;

    due.QuadPart = FROM_NOW_MS(5000);
    KeSetTimer(&XID_Globals.EnumWatchdogTimer, due, &XID_Globals.EnumWatchdogTimerDpc);
}

/* The five seconds are over: the request is called off, and the next step then gets it with an error in its Status */
void __stdcall XID_EnumWatchdogTimerProc(KDPC *Dpc, PVOID Device, PVOID Unused1, PVOID Unused2)
{
    ((IUsbDevice *)Device)->CancelRequest(&XID_Globals.EnumUrb);
}

/* The device has gone and nothing of ours uses it any more */
void __fastcall XID_FreeDeviceNode(XID_DEVICE_NODE *XidNode)
{
    XidNode->Device->SetExtension(NULL);
    XidNode->Device->RemoveComplete();
    XidNode->Device = NULL;
    XidNode->InUse = FALSE;
    XID_Globals.DeviceNodeInUseCount--;
}

/* The device of this kind in this socket, if it is ready to be opened */
XID_DEVICE_NODE *__fastcall XID_FindDevice(XID_TYPE_INFORMATION *TypeInformation, ULONG Port)
{
    XID_DEVICE_NODE *found = NULL;
    UCHAR index;

    for (index = 0; index < XID_Globals.DeviceNodeCount; index++) {
        if (XID_Globals.DeviceNodes[index].InUse
            && XID_Globals.DeviceNodes[index].Device->GetPort() == Port
            && XID_Globals.DeviceNodes[index].TypeInformation == TypeInformation
            && XID_Globals.DeviceNodes[index].Ready
            && !XID_Globals.DeviceNodes[index].PendingRemove) {
            found = &XID_Globals.DeviceNodes[index];
        }
    }
    return found;
}

/* The three ways to talk to a device: questions, its reports, and what is sent to it if the game wants that sent the fast way */
LONG __fastcall XID_OpenEndpoints(XID_OPEN_DEVICE *OpenDevice, XINPUT_POLLING_PARAMETERS *PollingParameters)
{
    XID_DEVICE_NODE *xidNode = OpenDevice->XidNode;
    LONG status;

    USB_BUILD_OPEN_DEFAULT_ENDPOINT(&OpenDevice->Urb.OpenEndpoint);
    status = xidNode->Device->SubmitRequest(&OpenDevice->Urb);
    if (USBD_SUCCESS(status)) {
        OpenDevice->ControlEndpointOpen = TRUE;
        USB_BUILD_OPEN_ENDPOINT(&OpenDevice->Urb.OpenEndpoint, xidNode->EndpointAddressIn, USB_ENDPOINT_TYPE_INTERRUPT, XID_MAX_REPORT_SIZE, PollingParameters->bInputInterval);
        status = xidNode->Device->SubmitRequest(&OpenDevice->Urb);
        if (USBD_SUCCESS(status)) {
            OpenDevice->InterruptInEndpointHandle = OpenDevice->Urb.OpenEndpoint.EndpointHandle;
            if (PollingParameters->fInterruptOut && xidNode->EndpointAddressOut) {
                USB_BUILD_OPEN_ENDPOINT(&OpenDevice->Urb.OpenEndpoint, xidNode->EndpointAddressOut, USB_ENDPOINT_TYPE_INTERRUPT, XID_MAX_REPORT_SIZE, PollingParameters->bOutputInterval);
                status = xidNode->Device->SubmitRequest(&OpenDevice->Urb);
                if (USBD_SUCCESS(status)) {
                    OpenDevice->InterruptOutEndpointHandle = OpenDevice->Urb.OpenEndpoint.EndpointHandle;
                }
            }
        }
    }
    return status;
}

/* Closes one way after the other; runs again when each is closed. After the last one the device is free, and who waits for it is told */
void __stdcall XID_CloseEndpoints(URB *Urb, XID_OPEN_DEVICE *OpenDevice)
{
    XID_DEVICE_NODE *xidNode = OpenDevice->XidNode;
    IUsbDevice *device = xidNode->Device;

    if (OpenDevice->ControlEndpointOpen) {
        USB_BUILD_CLOSE_DEFAULT_ENDPOINT(&Urb->CloseEndpoint, (PURB_COMPLETE_PROC)XID_CloseEndpoints, OpenDevice);
        OpenDevice->ControlEndpointOpen = FALSE;
    } else if (OpenDevice->InterruptInEndpointHandle) {
        USB_BUILD_CLOSE_ENDPOINT(&Urb->CloseEndpoint, OpenDevice->InterruptInEndpointHandle, (PURB_COMPLETE_PROC)XID_CloseEndpoints, OpenDevice);
        OpenDevice->InterruptInEndpointHandle = NULL;
    } else if (OpenDevice->InterruptOutEndpointHandle) {
        USB_BUILD_CLOSE_ENDPOINT(&Urb->CloseEndpoint, OpenDevice->InterruptOutEndpointHandle, (PURB_COMPLETE_PROC)XID_CloseEndpoints, OpenDevice);
        OpenDevice->InterruptOutEndpointHandle = NULL;
    } else {
        xidNode->OpenDevice = NULL;
        OpenDevice->XidNode = NULL;
        if (xidNode->PendingRemove) {
            XID_FreeDeviceNode(xidNode);
        }
        if (OpenDevice->ClosePending) {
            KeSetEvent(OpenDevice->CloseEvent, 0, FALSE);
        }
        return;
    }
    device->SubmitRequest(Urb);
}

/* A report has come, or it failed. The device is asked for the next one at once (if the game wants that: AutoPoll); after a failure its way for reports is set right first, and the fourth failure in a row counts as "gone" */
void __stdcall XID_InputReportComplete(URB *Urb, XID_OPEN_DEVICE *OpenDevice)
{
    XID_DEVICE_NODE *xidNode = OpenDevice->XidNode;

    if (!OpenDevice->ClosePending && !xidNode->PendingRemove) {
        if (USBD_SUCCESS(Urb->Header.Status)) {
            xidNode->ErrorCount = 0;
            xidNode->TypeInformation->pfnProcessNewData(OpenDevice);
            OpenDevice->NewData = TRUE;
            OpenDevice->PacketNumber++;
            OpenDevice->OutstandingPoll = 0;
            Urb->CommonTransfer.TransferBufferLength = xidNode->bMaxInputReportSize;
            if (OpenDevice->AutoPoll) {
                xidNode->Device->SubmitRequest(Urb);
            }
        } else {
            USB_BUILD_CLEAR_FEATURE(&Urb->ControlTransfer, USB_COMMAND_TO_ENDPOINT, USB_FEATURE_ENDPOINT_STALL, xidNode->EndpointAddressIn, (PURB_COMPLETE_PROC)XID_ClearInputStallComplete, OpenDevice);
            xidNode->ErrorCount++;
            if (xidNode->ErrorCount == XID_MAX_ERRORS) {
                xidNode->Device->DeviceNotResponding();
            } else {
                xidNode->Device->SubmitRequest(Urb);
            }
        }
    }
}

/* The device has set its endpoint for reports free after an error: does the same on our side, begins with the first kind of packet, and asks for a report
   again */
void __stdcall XID_ClearInputStallComplete(URB *Urb, XID_OPEN_DEVICE *OpenDevice)
{
    XID_DEVICE_NODE *xidNode = OpenDevice->XidNode;

    if (!xidNode->PendingRemove && !OpenDevice->ClosePending) {
        if (USBD_SUCCESS(Urb->Header.Status)) {
            USB_BUILD_SET_ENDPOINT_STATE(&Urb->GetSetEndpointState, OpenDevice->InterruptInEndpointHandle, USB_ENDPOINT_STATE_DATA_TOGGLE_RESET);
            xidNode->Device->SubmitRequest(Urb);
            USB_BUILD_BULK_OR_INTERRUPT_TRANSFER(&OpenDevice->Urb.BulkOrInterruptTransfer, OpenDevice->InterruptInEndpointHandle, OpenDevice->ReportForUrb, xidNode->bMaxInputReportSize,
                                                 USB_TRANSFER_DIRECTION_IN, (PURB_COMPLETE_PROC)XID_InputReportComplete, OpenDevice, TRUE);
            xidNode->Device->SubmitRequest(Urb);
        } else {
            xidNode->Device->DeviceNotResponding();
        }
    }
}

/* Tells the game that its report was sent, or what went wrong */
void __fastcall XID_CompleteFeedback(URB *Urb, XINPUT_FEEDBACK_INTERNAL *Feedback)
{
    KEVENT *event = Feedback->Internal.CompletionEvent;

    Feedback->dwStatus = IUsbDevice::Win32FromUsbdStatus(Urb->Header.Status);
    if (event) {
        KeSetEvent(event, 0, FALSE);
        ObfDereferenceObject(event);
    }
}

/* The same for the endpoint to which the game's reports go. The report that failed is not sent again: the game gets the error */
void __stdcall XID_ClearOutputStallComplete(URB *Urb, XINPUT_FEEDBACK_INTERNAL *Feedback)
{
    XID_OPEN_DEVICE *openDevice = Feedback->Internal.OpenDevice;
    XID_DEVICE_NODE *xidNode = openDevice->XidNode;

    if (!openDevice->ClosePending && !xidNode->PendingRemove) {
        if (USBD_SUCCESS(Urb->Header.Status)) {
            USB_BUILD_SET_ENDPOINT_STATE(&Urb->GetSetEndpointState, openDevice->InterruptOutEndpointHandle, USB_ENDPOINT_STATE_DATA_TOGGLE_RESET);
            xidNode->Device->SubmitRequest(Urb);
        }
        Urb->Header.Status = USBD_STATUS_STALL_PID;
    } else {
        Urb->Header.Status = USBD_STATUS_NO_DEVICE;
    }
    XID_CompleteFeedback(Urb, Feedback);
}

/* Waits for the answer to a request; after 50 ms it is called back, and that is waited for */
void __fastcall XID_WaitForRequest(IUsbDevice *Device, URB *Urb, KEVENT *SyncEvent)
{
    LARGE_INTEGER timeout;

    timeout.QuadPart = FROM_NOW_MS(50);
    if (KeWaitForSingleObject(SyncEvent, Executive, KernelMode, FALSE, &timeout) == STATUS_TIMEOUT) {
        Device->CancelRequest(Urb);
        KeWaitForSingleObject(SyncEvent, Executive, KernelMode, FALSE, NULL);
    }
}

/* A keyboard made for a PC has answered the last question: one per socket is taken */
void __stdcall XID_EnumKeyboardComplete(URB *Urb, XID_DEVICE_NODE *XidNode)
{
    XID_TYPE_INFORMATION *typeInformation;

    KeCancelTimer(&XID_Globals.EnumWatchdogTimer);
    typeInformation = GetTypeInformation(XID_TYPE_KEYBOARD, &XidNode->TypeIndex);
    if (typeInformation && !XID_FindDevice(typeInformation, XidNode->Device->GetPort())) {
        XidNode->SubType = 0;
        XidNode->TypeInformation = typeInformation;
        XidNode->bMaxInputReportSize = XID_KEYBOARD_INPUT_SIZE;
        XidNode->bMaxOutputReportSize = XID_KEYBOARD_OUTPUT_SIZE;
        XidNode->Device->SetClassSpecificType(XidNode->TypeIndex);
        XidNode->Device->AddComplete(USBD_STATUS_SUCCESS);
        XidNode->Ready = TRUE;
    } else {
        IUsbDevice *device = XidNode->Device;

        XidNode->Device = NULL;
        XidNode->InUse = FALSE;
        XID_Globals.DeviceNodeInUseCount--;
        device->SetExtension(NULL);
        device->AddComplete(USBD_STATUS_UNSUPPORTED_DEVICE);
    }
}

/* The same for a mouse */
void __stdcall XID_EnumMouseComplete(URB *Urb, XID_DEVICE_NODE *XidNode)
{
    XID_TYPE_INFORMATION *typeInformation;

    KeCancelTimer(&XID_Globals.EnumWatchdogTimer);
    typeInformation = GetTypeInformation(XID_TYPE_MOUSE, &XidNode->TypeIndex);
    if (typeInformation && !XID_FindDevice(typeInformation, XidNode->Device->GetPort())) {
        UCHAR reportSize;
        UCHAR packetSize;

        XidNode->TypeInformation = typeInformation;
        XidNode->SubType = 0;
        reportSize = typeInformation->pInputReportInfoList->bCurrentSize;
        packetSize = XidNode->MaxPacketIn;
        if (packetSize < reportSize) {
            XidNode->bMaxInputReportSize = packetSize;
        } else {
            XidNode->bMaxInputReportSize = reportSize;
        }
        XidNode->bMaxOutputReportSize = 0;
        XidNode->Device->SetClassSpecificType(XidNode->TypeIndex);
        XidNode->Device->AddComplete(USBD_STATUS_SUCCESS);
        XidNode->Ready = TRUE;
    } else {
        IUsbDevice *device = XidNode->Device;

        XidNode->Device = NULL;
        XidNode->InUse = FALSE;
        XID_Globals.DeviceNodeInUseCount--;
        device->SetExtension(NULL);
        device->AddComplete(USBD_STATUS_UNSUPPORTED_DEVICE);
    }
}

/* Begins the closing, unless it has begun already for the other reason */
void __fastcall XID_StartClose(XID_OPEN_DEVICE *OpenDevice)
{
    if (!OpenDevice->EndpointsPendingClose) {
        OpenDevice->EndpointsPendingClose = TRUE;
        XID_CloseEndpoints((URB *)&OpenDevice->CloseUrb, OpenDevice);
    }
}

/* What the game sent to the device has arrived, or not. If the device refused it, its endpoint must be set free first (XID_ClearOutputStallComplete) */
void __stdcall XID_OutputReportComplete(URB *Urb, XINPUT_FEEDBACK_INTERNAL *Feedback)
{
    XID_OPEN_DEVICE *openDevice = Feedback->Internal.OpenDevice;
    XID_DEVICE_NODE *xidNode = openDevice->XidNode;

    if (openDevice->ClosePending || xidNode->PendingRemove) {
        Urb->Header.Status = USBD_STATUS_NO_DEVICE;
    }
    if (Urb->Header.Status == USBD_STATUS_STALL_PID && Urb->Header.Function == URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER) {
        USB_BUILD_CLEAR_FEATURE(&Urb->ControlTransfer, USB_COMMAND_TO_ENDPOINT, USB_FEATURE_ENDPOINT_STALL, xidNode->EndpointAddressOut, (PURB_COMPLETE_PROC)XID_ClearOutputStallComplete, Feedback);
        xidNode->Device->SubmitRequest(Urb);
    } else {
        XID_CompleteFeedback(Urb, Feedback);
    }
}

/* The keyboard speaks its simple form now; next it is told to report only when something changes */
void __stdcall XID_EnumKeyboardSetIdle(URB *Urb, XID_DEVICE_NODE *XidNode)
{
    KeCancelTimer(&XID_Globals.EnumWatchdogTimer);
    USB_BUILD_CONTROL_TRANSFER(&XID_Globals.EnumUrb.ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)XID_EnumKeyboardComplete, XidNode, TRUE,
                               USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_INTERFACE, HID_REQUEST_SET_IDLE, 0, XidNode->InterfaceNumber, 0);
    XID_SetEnumWatchdog();
    XidNode->Device->SubmitRequest(&XID_Globals.EnumUrb);
}

void __stdcall XID_EnumMouseSetIdle(URB *Urb, XID_DEVICE_NODE *XidNode)
{
    KeCancelTimer(&XID_Globals.EnumWatchdogTimer);
    USB_BUILD_CONTROL_TRANSFER(&XID_Globals.EnumUrb.ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)XID_EnumMouseComplete, XidNode, TRUE,
                               USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_INTERFACE, HID_REQUEST_SET_IDLE, 0, XidNode->InterfaceNumber, 0);
    XID_SetEnumWatchdog();
    XidNode->Device->SubmitRequest(&XID_Globals.EnumUrb);
}

/* The device was pulled out. If the game has it open, its endpoints are closed first; XID_CloseEndpoints then lets go of the device */
void __stdcall XID_RemoveDevice(IUsbDevice *Device)
{
    XID_DEVICE_NODE *xidNode = (XID_DEVICE_NODE *)Device->GetExtension();

    xidNode->PendingRemove = TRUE;
    if (xidNode->OpenDevice) {
        if (xidNode->OpenDevice->TypeInformation->pfnRemove) {
            xidNode->OpenDevice->TypeInformation->pfnRemove(xidNode->OpenDevice);
        }
        XID_StartClose(xidNode->OpenDevice);
    } else {
        XID_FreeDeviceNode(xidNode);
    }
}

/* The game closes a device: waits until all is closed, then the block is free for the next XInputOpen. If the device is gone and closed already (XidNode is
   NULL), there is nothing to wait for */
void __fastcall XID_fCloseDevice(XID_OPEN_DEVICE *OpenDevice)
{
    KIRQL oldIrql;
    KEVENT closeEvent;

    oldIrql = KeRaiseIrqlToDpcLevel();
    if (OpenDevice->TypeInformation->pfnClose) {
        OpenDevice->TypeInformation->pfnClose(OpenDevice);
    }
    if (OpenDevice->XidNode) {
        OpenDevice->ClosePending = TRUE;
        KeInitializeEvent(&closeEvent, NotificationEvent, FALSE);
        OpenDevice->CloseEvent = &closeEvent;
        XID_StartClose(OpenDevice);
        KfLowerIrql(oldIrql);
        KeWaitForSingleObject(&closeEvent, Executive, KernelMode, FALSE, NULL);
    } else {
        KfLowerIrql(oldIrql);
    }
    OpenDevice->TypeInformation->bRemainingHandles++;
    XID_FreeHandle(OpenDevice);
}

/* Sends a report to the device (the strength of its motors). The answer goes to XID_OutputReportComplete; until then the status is "pending" */
ULONG __fastcall XID_fSendDeviceReport(XID_OPEN_DEVICE *OpenDevice, XINPUT_FEEDBACK_INTERNAL *Feedback)
{
    XID_DEVICE_NODE *xidNode = OpenDevice->XidNode;
    KIRQL oldIrql;

    oldIrql = KeRaiseIrqlToDpcLevel();
    if (xidNode == NULL || xidNode->PendingRemove) {
        Feedback->dwStatus = ERROR_DEVICE_NOT_CONNECTED;
    } else if (xidNode->bMaxOutputReportSize == 0) {
        Feedback->dwStatus = ERROR_NOT_SUPPORTED;
    } else {
        PUCHAR report;
        UCHAR reportId;

        if (Feedback->hEvent) {
            if (ObReferenceObjectByHandle(Feedback->hEvent, &ExEventObjectType, (PVOID *)&Feedback->Internal.CompletionEvent) < 0) {
                Feedback->hEvent = NULL;
                Feedback->Internal.CompletionEvent = NULL;
            }
        } else {
            Feedback->Internal.CompletionEvent = NULL;
        }
        report = &Feedback->Internal.bReportId;
        reportId = *report;
        /* a report that is longer than the device takes is cut, and its header with it (bSize is the second byte of the header) */
        if (reportId == 0 && xidNode->bMaxOutputReportSize < Feedback->Internal.bSize) {
            Feedback->Internal.bSize = xidNode->bMaxOutputReportSize;
        }
        if (xidNode->TypeInformation->ulFlags & XID_TYPE_RAW_OUTPUT) {
            report = &Feedback->Internal.bReportId + XID_REPORT_HEADER;
        }
        /* the fast way, if it was opened; else through endpoint 0 */
        if (OpenDevice->InterruptOutEndpointHandle) {
            USB_BUILD_BULK_OR_INTERRUPT_TRANSFER(&Feedback->Internal.Urb.BulkOrInterruptTransfer, OpenDevice->InterruptOutEndpointHandle, report, Feedback->Internal.bSize,
                                                 USB_TRANSFER_DIRECTION_OUT, (PURB_COMPLETE_PROC)XID_OutputReportComplete, Feedback, FALSE);
        } else {
            USB_BUILD_CONTROL_TRANSFER(&Feedback->Internal.Urb.ControlTransfer, NULL, report, Feedback->Internal.bSize,
                                       USB_TRANSFER_DIRECTION_OUT, (PURB_COMPLETE_PROC)XID_OutputReportComplete, Feedback, FALSE,
                                       USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_INTERFACE, HID_REQUEST_SET_REPORT, (HID_REPORT_OUTPUT << 8) | reportId,
                                       xidNode->InterfaceNumber, Feedback->Internal.bSize);
        }
        Feedback->Internal.OpenDevice = OpenDevice;
        Feedback->dwStatus = IUsbDevice::Win32FromUsbdStatus(xidNode->Device->SubmitRequest(&Feedback->Internal.Urb));
    }
    KfLowerIrql(oldIrql);
    return Feedback->dwStatus;
}

/* A device that does not describe itself as one for the Xbox: a keyboard or a mouse for a PC is asked to speak its simple form, anything else is not for us */
void __stdcall XID_EnumOtherDevice(URB *Urb, XID_DEVICE_NODE *XidNode)
{
    const USB_INTERFACE_DESCRIPTOR *descriptor = XidNode->Device->GetInterfaceDescriptor();

    if (descriptor->bInterfaceClass == HID_INTERFACE_CLASS && descriptor->bInterfaceProtocol == HID_PROTOCOL_KEYBOARD) {
        USB_BUILD_CONTROL_TRANSFER(&XID_Globals.EnumUrb.ControlTransfer, NULL, NULL, 0, 0, (PURB_COMPLETE_PROC)XID_EnumKeyboardSetIdle, XidNode, TRUE,
                                   USB_HOST_TO_DEVICE | USB_CLASS_COMMAND | USB_COMMAND_TO_INTERFACE, HID_REQUEST_SET_PROTOCOL, 0, XidNode->InterfaceNumber, 0);
        XID_SetEnumWatchdog();
        XidNode->Device->SubmitRequest(&XID_Globals.EnumUrb);
    } else if (descriptor->bInterfaceClass == HID_INTERFACE_CLASS && descriptor->bInterfaceProtocol == HID_PROTOCOL_MOUSE) {
        XID_SetEnumWatchdog();
        XID_EnumMouseSetIdle(Urb, XidNode);
    } else {
        IUsbDevice *device = XidNode->Device;

        XidNode->Device = NULL;
        XidNode->InUse = FALSE;
        XID_Globals.DeviceNodeInUseCount--;
        device->SetExtension(NULL);
        device->AddComplete(USBD_STATUS_UNSUPPORTED_DEVICE);
    }
}

/* The device has described itself: its kind, and how long its reports are */
void __stdcall XID_EnumComplete(URB *Urb, XID_DEVICE_NODE *XidNode)
{
    KeCancelTimer(&XID_Globals.EnumWatchdogTimer);
    if (USBD_SUCCESS(Urb->Header.Status)
        && Urb->ControlTransfer.TransferBufferLength >= 8
        && XID_Globals.EnumXidDescriptor.bLength >= 8
        && XID_Globals.EnumXidDescriptor.bDescriptorType == XID_DESCRIPTOR_TYPE
        && XID_Globals.EnumXidDescriptor.bcdXid != 0) {
        XidNode->TypeInformation = GetTypeInformation(XID_Globals.EnumXidDescriptor.bType, &XidNode->TypeIndex);
        XidNode->SubType = XID_Globals.EnumXidDescriptor.bSubType;
        XidNode->bMaxInputReportSize = XID_Globals.EnumXidDescriptor.bMaxInputReportSize;
        XidNode->bMaxOutputReportSize = XID_Globals.EnumXidDescriptor.bMaxOutputReportSize;
        if (XidNode->TypeInformation
            && XID_Globals.EnumXidDescriptor.bMaxInputReportSize >= XID_REPORT_HEADER
            && XID_Globals.EnumXidDescriptor.bMaxInputReportSize <= XID_MAX_REPORT_SIZE
            && XidNode->bMaxInputReportSize <= XidNode->MaxPacketIn
            && (XidNode->EndpointAddressOut == 0 || XidNode->bMaxOutputReportSize <= XidNode->MaxPacketOut)) {
            XidNode->Device->SetClassSpecificType(XidNode->TypeIndex);
            XidNode->Device->AddComplete(USBD_STATUS_SUCCESS);
            XidNode->Ready = TRUE;
        } else {
            IUsbDevice *device = XidNode->Device;

            XidNode->Device = NULL;
            XidNode->InUse = FALSE;
            XID_Globals.DeviceNodeInUseCount--;
            device->SetExtension(NULL);
            device->AddComplete(USBD_STATUS_UNSUPPORTED_DEVICE);
        }
    } else {
        XID_EnumOtherDevice(Urb, XidNode);
    }
}

/* Opens a device for the game: takes one of the prepared blocks, opens the ways to the device, asks once for its state, and starts the reports */
DWORD __fastcall XID_fOpenDevice(XID_TYPE_INFORMATION *TypeInformation, ULONG Port, XID_OPEN_DEVICE **OpenDevice, XINPUT_POLLING_PARAMETERS *PollingParameters)
{
    XID_DEVICE_NODE *xidNode;
    XID_OPEN_DEVICE *openDevice;
    DWORD errorCode = ERROR_SUCCESS;
    BOOL closeDevice = FALSE;
    LONG status;
    KIRQL oldIrql;

    *OpenDevice = NULL;
    oldIrql = KeRaiseIrqlToDpcLevel();
    xidNode = XID_FindDevice(TypeInformation, Port);
    if (xidNode == NULL) {
        errorCode = ERROR_DEVICE_NOT_CONNECTED;
        goto done;
    }
    if (xidNode->OpenDevice) {
        errorCode = ERROR_SHARING_VIOLATION;
        goto done;
    }
    if (TypeInformation->bRemainingHandles == 0) {
        errorCode = ERROR_OUTOFMEMORY;
        goto done;
    }
    TypeInformation->bRemainingHandles--;
    openDevice = XID_AllocateHandle();
    memset(openDevice, 0, sizeof(XID_OPEN_DEVICE));
    openDevice->XidNode = xidNode;
    openDevice->TypeInformation = TypeInformation;
    openDevice->AutoPoll = PollingParameters->fAutoPoll;
    openDevice->NewData = FALSE;
    xidNode->OpenDevice = openDevice;
    closeDevice = TRUE;
    /* from here on a failure must close again what is open already (closeDevice) */
    status = XID_OpenEndpoints(openDevice, PollingParameters);
    if (USBD_SUCCESS(status)) {
        if (TypeInformation->pfnOpen) {
            status = TypeInformation->pfnOpen(openDevice) ? USBD_STATUS_SUCCESS : USBD_STATUS_NO_MEMORY;
        }
    }
    if (USBD_SUCCESS(status)) {
        /* The game can ask for the state as soon as this returns: so it begins with the values at rest, and then the device is asked for its state and
           waited for, about 50 milliseconds at most */
        memcpy(openDevice->ReportForUrb + XID_REPORT_HEADER, TypeInformation->pInputReportInfoList->pDefaultValues, TypeInformation->pInputReportInfoList->bCurrentSize);
        memcpy(openDevice->Report, openDevice->ReportForUrb + XID_REPORT_HEADER, sizeof(openDevice->Report));
        if (!(TypeInformation->ulFlags & XID_TYPE_NO_FIRST_REPORT)) {
            KEVENT event;
            ULONG size;

            KeInitializeEvent(&event, SynchronizationEvent, FALSE);
            size = xidNode->bMaxInputReportSize;
            USB_BUILD_CONTROL_TRANSFER(&openDevice->Urb.ControlTransfer, NULL, openDevice->ReportForUrb, size, USB_TRANSFER_DIRECTION_IN,
                                       (PURB_COMPLETE_PROC)XID_SyncComplete, &event, TRUE,
                                       USB_DEVICE_TO_HOST | USB_CLASS_COMMAND | USB_COMMAND_TO_INTERFACE, HID_REQUEST_GET_REPORT, HID_REPORT_INPUT << 8,
                                       xidNode->InterfaceNumber, (USHORT)size);
            xidNode->Device->SubmitRequest(&openDevice->Urb);
            KfLowerIrql(oldIrql);
            XID_WaitForRequest(xidNode->Device, &openDevice->Urb, &event);
            oldIrql = KeRaiseIrqlToDpcLevel();
            if (openDevice->XidNode == NULL || xidNode->PendingRemove) {
                errorCode = ERROR_DEVICE_NOT_CONNECTED;
                goto done;
            }
            if (USBD_SUCCESS(openDevice->Urb.Header.Status)) {
                TypeInformation->pfnProcessNewData(openDevice);
            }
        }
        USB_BUILD_BULK_OR_INTERRUPT_TRANSFER(&openDevice->Urb.BulkOrInterruptTransfer, openDevice->InterruptInEndpointHandle, openDevice->ReportForUrb, xidNode->bMaxInputReportSize,
                                             USB_TRANSFER_DIRECTION_IN, (PURB_COMPLETE_PROC)XID_InputReportComplete, openDevice, TRUE);
        xidNode->ErrorCount = 0;
        if (openDevice->AutoPoll) {
            xidNode->Device->SubmitRequest(&openDevice->Urb);
        }
        *OpenDevice = openDevice;
        closeDevice = FALSE;
    } else {
        errorCode = IUsbDevice::Win32FromUsbdStatus(status);
    }
done:
    KfLowerIrql(oldIrql);
    if (closeDevice) {
        XID_fCloseDevice(openDevice);
    }
    return errorCode;
}

/* A new device of our classes: finds a free place for it, notes how to talk to it and asks it to describe itself */
void __stdcall XID_AddDevice(IUsbDevice *Device)
{
    XID_DEVICE_NODE *xidNode;
    const USB_ENDPOINT_DESCRIPTOR *endpoint;
    UCHAR index = 0;

    if (XID_Globals.DeviceNodeInUseCount < XID_Globals.DeviceNodeCount) {
        while (XID_Globals.DeviceNodes[index].InUse) {
            index++;
        }
        XID_Globals.DeviceNodeInUseCount++;
        XID_Globals.EnumNode = index;
        xidNode = &XID_Globals.DeviceNodes[index];
        Device->SetExtension(xidNode);
        xidNode->Device = Device;
        xidNode->InUse = TRUE;
        xidNode->PendingRemove = FALSE;
        xidNode->Opened = FALSE;
        xidNode->Ready = FALSE;
        xidNode->InterfaceNumber = Device->GetInterfaceNumber();
        xidNode->OpenDevice = NULL;
        /* A slip of the original: a device of the class that has no endpoint for reports is not caught, and the NULL is read */
        endpoint = Device->GetEndpointDescriptor(USB_ENDPOINT_TYPE_INTERRUPT, TRUE, 0);
        xidNode->EndpointAddressIn = endpoint->bEndpointAddress;
        xidNode->MaxPacketIn = (UCHAR)endpoint->wMaxPacketSize;
        endpoint = Device->GetEndpointDescriptor(USB_ENDPOINT_TYPE_INTERRUPT, FALSE, 0);
        if (endpoint) {
            xidNode->EndpointAddressOut = endpoint->bEndpointAddress;
            xidNode->MaxPacketOut = (UCHAR)endpoint->wMaxPacketSize;
        } else {
            xidNode->EndpointAddressOut = 0;
            xidNode->MaxPacketOut = 0;
        }
        USB_BUILD_CONTROL_TRANSFER(&XID_Globals.EnumUrb.ControlTransfer, NULL, &XID_Globals.EnumXidDescriptor, sizeof(XID_DESCRIPTOR), USB_TRANSFER_DIRECTION_IN,
                                   (PURB_COMPLETE_PROC)XID_EnumComplete, xidNode, TRUE,
                                   USB_DEVICE_TO_HOST | USB_VENDOR_COMMAND | USB_COMMAND_TO_INTERFACE, USB_REQUEST_GET_DESCRIPTOR, XID_DESCRIPTOR_TYPE << 8,
                                   xidNode->InterfaceNumber, sizeof(XID_DESCRIPTOR));
        KeInitializeDpc(&XID_Globals.EnumWatchdogTimerDpc, XID_EnumWatchdogTimerProc, Device);
        XID_SetEnumWatchdog();
        Device->SubmitRequest(&XID_Globals.EnumUrb);
    } else {
        Device->AddComplete(USBD_STATUS_NO_MEMORY);
    }
}

/* The end of a request that XID_WaitForRequest waits for */
void __stdcall XID_SyncComplete(URB *Urb, KEVENT *SyncEvent)
{
    KeSetEvent(SyncEvent, 0, FALSE);
}

#pragma data_seg(".XPP$ClassXID")
extern "C" {
USB_CLASS_DRIVER_DESCRIPTION *XID_1DescriptionPointer = &XID_1Description;
USB_CLASS_DRIVER_DESCRIPTION *XID_DescriptionPointer = &XID_Description;
}
#pragma data_seg()
