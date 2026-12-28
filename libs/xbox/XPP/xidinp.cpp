/* What the game calls for its controllers: open, close, what it can do, its state, its motors. This is the part that a port replaces.
   The usual course: XInitDevices once; XGetDevices and later XGetDeviceChanges say which sockets have a controller (xpp.cpp); XInputOpen gives a handle;
   XInputGetState reads the state in each frame of the game without waiting, because the driver collects the reports by itself; XInputSetState sends the
   strength of the motors and does not wait either; XInputClose must be called also after the controller was pulled out.
   (The reference: Usb/xidinp.cpp.) */
#include "xid.h"

#define ERROR_ACCESS_DENIED 5
#define ERROR_INVALID_PARAMETER 87
#define XDEVICE_BOTTOM_SLOT 1

extern "C" {
__declspec(dllimport) KIRQL __stdcall KeRaiseIrqlToDpcLevel(void);
__declspec(dllimport) void __fastcall KfLowerIrql(KIRQL NewIrql);
void *__cdecl memset(void *, int, unsigned int);
void *__cdecl memcpy(void *, const void *, unsigned int);
}
#pragma intrinsic(memset, memcpy)
void __stdcall XID_SyncComplete(URB *Urb, KEVENT *SyncEvent);
void __fastcall XID_WaitForRequest(IUsbDevice *Device, URB *Urb, KEVENT *SyncEvent);     /* our name */
DWORD __fastcall XID_fOpenDevice(XID_TYPE_INFORMATION *TypeInformation, ULONG Port, PXID_OPEN_DEVICE *OpenDevice, PXINPUT_POLLING_PARAMETERS PollingParameters);
ULONG __fastcall XID_fSendDeviceReport(XID_OPEN_DEVICE *OpenDevice, XINPUT_FEEDBACK_INTERNAL *OutputReport);
void __fastcall XID_fCloseDevice(XID_OPEN_DEVICE *OpenDevice);

extern "C" void __stdcall SetLastError(ULONG dwError);

/* Opens the device of this kind in the socket dwPort (0 to 3), or in a slot of the controller there. pPollingParameters NULL: as the kind has it
   (xidtypes.cpp). Returns NULL if it cannot, and the reason is in GetLastError: ERROR_INVALID_PARAMETER for an unknown kind, ERROR_DEVICE_NOT_CONNECTED,
   ERROR_SHARING_VIOLATION if it is open already, ERROR_OUTOFMEMORY if as many are open as were ordered with XInitDevices. Waits for the first state, about
   50 milliseconds at most */
extern "C" void *__stdcall XInputOpen(XPP_DEVICE_TYPE *XppDeviceType, ULONG dwPort, ULONG dwSlot, XINPUT_POLLING_PARAMETERS *pPollingParameters)
{
    XID_OPEN_DEVICE *openDevice = NULL;
    XID_TYPE_INFORMATION *typeInformation = GetTypeInformation(XppDeviceType);
    LONG errorCode;
    ULONG port;

    if (typeInformation == NULL) {
        SetLastError(ERROR_INVALID_PARAMETER);
        return NULL;
    }
    if (pPollingParameters == NULL) {
        pPollingParameters = typeInformation->DefaultPollingParameters;
    }
    port = dwPort;
    if (dwSlot == XDEVICE_BOTTOM_SLOT) {
        port += UDN_BOTTOM_SLOT;
    }
    errorCode = XID_fOpenDevice(typeInformation, port, &openDevice, pPollingParameters);
    if (openDevice == NULL) {
        SetLastError(errorCode);
    }
    return openDevice;
}

extern "C" void __stdcall XInputClose(void *hDevice)
{
    XID_OPEN_DEVICE *openDevice = (XID_OPEN_DEVICE *)hDevice;
    XID_fCloseDevice(openDevice);
    return;
}

/* Asks the device what it can do: which buttons and sticks it has (In) and which motors (Out), as reports. Returns 0 or an error of Windows. Waits for both
   answers.
   Each answer comes with a header of two bytes, which has no room in the structure. So each is written two bytes in front of its place, and the order
   matters: first Out, whose header falls into the end of In, then In, which puts that right again; its own header falls into Reserved, which is cleared at
   the end */
extern "C" ULONG __stdcall XInputGetCapabilities(void *hDevice, XINPUT_CAPABILITIES *pCapabilities)
{
    XID_OPEN_DEVICE *openDevice = (XID_OPEN_DEVICE *)hDevice;
    XID_DEVICE_NODE *xidNode;
    ULONG errorCode = ERROR_SUCCESS;
    KEVENT event;
    URB_CONTROL_TRANSFER urb;
    ULONG reportSize;
    KIRQL oldIrql;

    oldIrql = KeRaiseIrqlToDpcLevel();
    xidNode = openDevice->XidNode;
    if (xidNode == NULL || xidNode->PendingRemove) {
        errorCode = ERROR_DEVICE_NOT_CONNECTED;
        goto done;
    }
    memset(pCapabilities, 0, sizeof(XINPUT_CAPABILITIES));
    pCapabilities->SubType = xidNode->SubType;
    if (xidNode->TypeInformation->ulFlags & XID_TYPE_NO_CAPABILITIES) {
        errorCode = ERROR_ACCESS_DENIED;
        goto done;
    }
    reportSize = xidNode->TypeInformation->pOutputReportInfoList->bCurrentSize;
    /* the same as KeInitializeEvent(&event, NotificationEvent, FALSE), in another order */
    event.Header.WaitListHead.Blink = &event.Header.WaitListHead;
    event.Header.WaitListHead.Flink = &event.Header.WaitListHead;
    event.Header.Type = NotificationEvent;
    event.Header.Size = sizeof(KEVENT) / sizeof(LONG);
    event.Header.SignalState = 0;
    urb.Hdr.Length = sizeof(URB_CONTROL_TRANSFER);
    urb.Hdr.Function = URB_FUNCTION_CONTROL_TRANSFER;
    urb.Hdr.CompleteProc = (void (__stdcall *)(URB *, PVOID))XID_SyncComplete;
    urb.Hdr.CompleteContext = &event;
    urb.EndpointHandle = NULL;
    urb.TransferBuffer = (PUCHAR)&pCapabilities->Out - XID_REPORT_HEADER;
    urb.TransferBufferLength = reportSize + XID_REPORT_HEADER;
    urb.TransferDirection = USB_TRANSFER_DIRECTION_IN;
    urb.ShortTransferOK = TRUE;
    urb.InterruptDelay = USBD_DELAY_INTERRUPT_0_MS;
    urb.SetupPacket.bmRequestType = USB_DEVICE_TO_HOST | USB_VENDOR_COMMAND | USB_COMMAND_TO_INTERFACE;
    urb.SetupPacket.bRequest = XID_COMMAND_GET_REPORT;
    urb.SetupPacket.wValue = HID_REPORT_OUTPUT << 8;
    urb.SetupPacket.wIndex = xidNode->InterfaceNumber;
    urb.SetupPacket.wLength = (USHORT)(reportSize + XID_REPORT_HEADER);
    /* the device can be pulled out while this waits: look again afterwards */
    xidNode->Device->SubmitRequest((URB *)&urb);
    KfLowerIrql(oldIrql);
    XID_WaitForRequest(xidNode->Device, (URB *)&urb, &event);
    oldIrql = KeRaiseIrqlToDpcLevel();
    if (openDevice->XidNode == NULL || xidNode->PendingRemove) {
        errorCode = ERROR_DEVICE_NOT_CONNECTED;
        goto done;
    }
    if (USBD_ERROR(urb.Hdr.Status)) {
        errorCode = IUsbDevice::Win32FromUsbdStatus(urb.Hdr.Status);
        goto done;
    }
    reportSize = xidNode->TypeInformation->pInputReportInfoList->bCurrentSize;
    urb.Hdr.Length = sizeof(URB_CONTROL_TRANSFER);
    urb.Hdr.Function = URB_FUNCTION_CONTROL_TRANSFER;
    urb.Hdr.CompleteProc = (void (__stdcall *)(URB *, PVOID))XID_SyncComplete;
    urb.Hdr.CompleteContext = &event;
    urb.EndpointHandle = NULL;
    urb.TransferBuffer = (PUCHAR)&pCapabilities->In - XID_REPORT_HEADER;
    urb.TransferBufferLength = reportSize + XID_REPORT_HEADER;
    urb.TransferDirection = USB_TRANSFER_DIRECTION_IN;
    urb.ShortTransferOK = TRUE;
    urb.InterruptDelay = USBD_DELAY_INTERRUPT_0_MS;
    urb.SetupPacket.bmRequestType = USB_DEVICE_TO_HOST | USB_VENDOR_COMMAND | USB_COMMAND_TO_INTERFACE;
    urb.SetupPacket.bRequest = XID_COMMAND_GET_REPORT;
    urb.SetupPacket.wValue = HID_REPORT_INPUT << 8;
    urb.SetupPacket.wIndex = xidNode->InterfaceNumber;
    urb.SetupPacket.wLength = (USHORT)(reportSize + XID_REPORT_HEADER);
    event.Header.WaitListHead.Blink = &event.Header.WaitListHead;
    event.Header.WaitListHead.Flink = &event.Header.WaitListHead;
    event.Header.Type = NotificationEvent;
    event.Header.Size = sizeof(KEVENT) / sizeof(LONG);
    event.Header.SignalState = 0;
    xidNode->Device->SubmitRequest((URB *)&urb);
    KfLowerIrql(oldIrql);
    XID_WaitForRequest(xidNode->Device, (URB *)&urb, &event);
    oldIrql = KeRaiseIrqlToDpcLevel();
    if (openDevice->XidNode == NULL || xidNode->PendingRemove) {
        errorCode = ERROR_DEVICE_NOT_CONNECTED;
    } else if (USBD_ERROR(urb.Hdr.Status)) {
        errorCode = IUsbDevice::Win32FromUsbdStatus(urb.Hdr.Status);
    }
done:
    pCapabilities->Reserved = 0;
    KfLowerIrql(oldIrql);
    return errorCode;
}

/* The last state that the device has reported. Asks nothing of the device and does not wait. dwPacketNumber grows with each report, so the game can see
   whether a new one has come. If the device is gone, the last state is given all the same, and ERROR_DEVICE_NOT_CONNECTED is returned */
extern "C" ULONG __stdcall XInputGetState(void *hDevice, XINPUT_STATE *pState)
{
    XID_OPEN_DEVICE *openDevice = (XID_OPEN_DEVICE *)hDevice;
    ULONG errorCode = ERROR_SUCCESS;
    ULONG result;
    KIRQL oldIrql;

    oldIrql = KeRaiseIrqlToDpcLevel();
    if (openDevice->TypeInformation->ulFlags & XID_TYPE_NO_GET_STATE) {
        result = ERROR_INVALID_PARAMETER;
    } else {
        if (openDevice->XidNode == NULL || openDevice->XidNode->PendingRemove) {
            errorCode = ERROR_DEVICE_NOT_CONNECTED;
        }
        pState->dwPacketNumber = openDevice->PacketNumber;
        openDevice->NewData = 0;
        memcpy(&pState->Gamepad, openDevice->Report, openDevice->TypeInformation->pInputReportInfoList->bCurrentSize);
        result = errorCode;
    }
    KfLowerIrql(oldIrql);
    return result;
}

/* Sends the strength of the motors. Returns at once, mostly ERROR_IO_PENDING; Header.dwStatus of pFeedback gets the end. Until then the memory of pFeedback
   belongs to the driver, and nothing else may be sent with it */
extern "C" ULONG __stdcall XInputSetState(void *hDevice, XINPUT_FEEDBACK *pFeedback)
{
    XID_OPEN_DEVICE *openDevice = (XID_OPEN_DEVICE *)hDevice;
    XINPUT_FEEDBACK_INTERNAL *feedback = (XINPUT_FEEDBACK_INTERNAL *)pFeedback;

    if (openDevice->TypeInformation->ulFlags & XID_TYPE_NO_SET_STATE) {
        return ERROR_INVALID_PARAMETER;
    }
    feedback->Internal.bReportId = 0;
    feedback->Internal.bSize = (UCHAR)(openDevice->TypeInformation->pOutputReportInfoList->bCurrentSize + XID_REPORT_HEADER);
    return XID_fSendDeviceReport(openDevice, feedback);
}
