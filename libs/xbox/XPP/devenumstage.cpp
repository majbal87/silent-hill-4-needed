/* Getting to know a new device, one at a time: reset the socket (0), ask for the first 8 bytes of its description (1), give it an address (2), close the way to its old address (3).
   A device that names its class there, as a hub does, goes to its class driver now (4). Any other is asked for its configuration (4), told to use it (5), and its parts go to their class drivers (6).
   Every step runs when the request before it is done, or from a timer. All of them share one request (EnumUrb) and one timer.
   A step that fails, or finds that the device was pulled out (m_DeviceRemoved), leads to USBD_DeviceAbortEnum: the socket is switched off, the node freed,
   and the device tried again while m_RetryCount lasts.
   A step sets m_RetryCount to 0 where trying again would not help. Success or not, USBD_DeviceEnumNextPending then takes the next device that waits.
   (The reference: Usb/devenumstage.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "usb.h"

extern "C" {
__declspec(dllimport) BOOLEAN __stdcall KeCancelTimer(KTIMER *Timer);
__declspec(dllimport) BOOLEAN __stdcall KeSetTimer(KTIMER *Timer, LARGE_INTEGER DueTime, KDPC *Dpc);
__declspec(dllimport) void __stdcall KeQuerySystemTime(LARGE_INTEGER *CurrentTime);
__declspec(dllimport) PVOID __stdcall ExAllocatePool(ULONG NumberOfBytes);
__declspec(dllimport) void __stdcall KeInitializeDpc(KDPC *Dpc, void (__stdcall *DeferredRoutine)(KDPC *, PVOID, PVOID, PVOID), PVOID DeferredContext);
__declspec(dllimport) void __stdcall KeInitializeTimerEx(KTIMER *Timer, ULONG Type);
VOID __stdcall XdReportDeviceInsertionRemoval(XPP_DEVICE_TYPE *XppDeviceType, ULONG PortBit, BOOLEAN fInserted);
LONG __stdcall HCD_SubmitRequest(PVOID HcdExtension, URB *Urb);
LONG __stdcall HCD_CancelRequest(PVOID HcdExtension, URB *Urb);
void __stdcall HCD_ResetRootHubPort(PVOID HcdExtension, ULONG PortNumber, void (__stdcall *ResetCompleteProc)(LONG, PVOID), PVOID CompleteContext);
void __stdcall HCD_DisableRootHubPort(PVOID HcdExtension, ULONG PortNumber);
}
void __stdcall USBHUB_DisableResetPort(IUsbDevice *HubDevice, UCHAR PortNumber, PVOID Context, UCHAR Disable);
USB_CLASS_DRIVER_DESCRIPTION *__stdcall USBD_FindClassDriver(PNP_CLASS_ID ClassId);

#define EnumUrb (g_DeviceTree.m_EnumUrb)

void __stdcall USBD_CompleteDeviceDisconnected(IUsbDevice *Device);
void __stdcall USBD_DeviceEnumStage0(void);
void __stdcall USBD_DeviceEnumStagePre4(URB *Urb, IUsbDevice *Device);
UCHAR __fastcall USBD_AllocateUsbAddress(USBD_HOST_CONTROLLER *HostController);
void __fastcall USBD_FreeUsbAddress(USBD_HOST_CONTROLLER *HostController, UCHAR Address);
void __fastcall USBD_LoadClassDriver(IUsbDevice *Device, PNP_CLASS_ID ClassId);
void __stdcall USBD_SetEnumWatchDog(void);

/* The driver is through with one device: begins with the next that waits, or waits itself until that one's time has come. If the device was pulled out in
   the meantime, it is given back first */
void __stdcall USBD_DeviceEnumNextPending(URB *Urb, IUsbDevice *Device)
{
    IUsbDevice *next;

    if (g_DeviceTree.m_DeviceRemoved) {
        USBD_CompleteDeviceDisconnected(Device);
    }
    next = g_DeviceTree.m_FirstPendingEnum;
    g_DeviceTree.m_DeviceRemoved = FALSE;
    if (next == NULL) {
        g_DeviceTree.m_CurrentEnum = NULL;
        g_DeviceTree.m_InProgress = FALSE;
    } else {
        g_DeviceTree.m_CurrentEnum = next;
        g_DeviceTree.m_FirstPendingEnum = next->m_NextPending;
        g_DeviceTree.m_RetryCount = next->m_Address;                    /* as long as it waits, this is the number of tries (m_RetryCount) */
        g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_PRE0;
        next->m_Type = UDN_TYPE_ENUMERATING;
        g_DeviceTree.m_CurrentEnum->m_NextPending = NULL;
        g_DeviceTree.m_CurrentEnum->m_Address = 0;
        LARGE_INTEGER now;
        KeQuerySystemTime(&now);
        if (now.QuadPart > g_DeviceTree.m_CurrentEnum->m_EarliestEnumTime.QuadPart) {
            USBD_DeviceEnumStage0();
        } else {
            g_DeviceTree.m_TimerReason = USBD_TIMER_REASON_STAGE0;
            KeSetTimer(&g_DeviceTree.m_EnumTimer, g_DeviceTree.m_CurrentEnum->m_EarliestEnumTime, &g_DeviceTree.m_EnumDpc);
        }
    }
}

/* The device in this socket of the hub is gone. One that only waited for its turn is taken out of the row. The one that is being got to know is only marked:
   a request to it or the timer is under way, and the next step sees the mark */
void IUsbDevice::DeviceDisconnected(UCHAR PortNumber)
{
    IUsbDevice *child = FindChild(PortNumber);

    if (child) {
        RemoveChild(child);
        if (child->m_Type == UDN_TYPE_PENDING_ENUM) {
            IUsbDevice *p = g_DeviceTree.m_FirstPendingEnum;
            if (p == child) {
                g_DeviceTree.m_FirstPendingEnum = child->m_NextPending;
            } else {
                while (child != p->m_NextPending) {
                    p = p->m_NextPending;
                }
                p->m_NextPending = child->m_NextPending;
            }
            child->m_NextPending = NULL;
            g_DeviceTree.FreeDevice(child);
        } else if (g_DeviceTree.m_InProgress && g_DeviceTree.m_CurrentEnum == child) {
            g_DeviceTree.m_DeviceRemoved = TRUE;
        } else {
            USBD_CompleteDeviceDisconnected(child);
        }
    }
}

/* A class driver gives up on a device: it is treated as if it had been pulled out and put in again */
void IUsbDevice::DeviceNotResponding()
{
    IUsbDevice *device;
    IUsbDevice *parent;
    UCHAR port;

    if (m_Type == UDN_TYPE_INTERFACE) {
        device = GetParent();
    } else {
        device = this;
    }
    parent = device->GetParent();
    if (parent) {
        port = device->m_PortNumber & ~UDN_LOWSPEED_PORT;
        parent->DeviceDisconnected(port);
        parent->DeviceConnected(port, USBD_ENUM_RETRIES);
    }
}

/* The end of a failed try: frees address and node, puts the device in again if it may be tried once more, and goes on with the next that waits. The device
   that is tried again goes to the end of the row */
void __fastcall USBD_fDeviceAbortEnum2(IUsbDevice *Device)
{
    UCHAR retry = 0;
    UCHAR port = 0;
    IUsbDevice *parent = NULL;

    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_ABORT2;
    if (!g_DeviceTree.m_DeviceRemoved) {
        parent = Device->GetParent();
        parent->RemoveChild(Device);
        if (g_DeviceTree.m_RetryCount) {
            retry = g_DeviceTree.m_RetryCount;
            port = Device->m_PortNumber & ~UDN_LOWSPEED_PORT;
        }
    }
    if (Device->m_Address) {
        USBD_FreeUsbAddress(Device->m_HostController, Device->m_Address);
    }
    g_DeviceTree.FreeDevice(Device);
    if (retry) {
        retry--;
        parent->DeviceConnected(port, retry);
    }
    g_DeviceTree.m_DeviceRemoved = FALSE;
    USBD_DeviceEnumNextPending(NULL, Device);
}

/* The chip's driver reports that a device has left one of the chip's own sockets */
extern "C" void __stdcall USBD_DeviceDisconnected(PVOID HcdExtension, ULONG PortNumber)
{
    USBD_HOST_CONTROLLER *hostController = USBD_HostControllerFromHCDExtension(HcdExtension);

    hostController->RootHub->DeviceDisconnected((UCHAR)PortNumber);
}

/* The socket of a device that could not be got to know is switched off. If that failed, the device may still listen to its address: with m_Address 0 that
   address is not freed, and so never given to another device */
void IUsbDevice::DisableComplete(LONG status, PVOID Context)
{
    IUsbDevice *device = (IUsbDevice *)Context;

    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_DISABLE_COMPLETE;
    if (USBD_ERROR(status)) {
        if (!g_DeviceTree.m_DeviceRemoved) {
            device->m_Address = 0;
        }
    }
    if (g_DeviceTree.m_DeviceRemoved) {
        g_DeviceTree.m_RetryCount = 0;
    }
    USBD_fDeviceAbortEnum2(device);
}

/* Gives up this try: switches the socket off, if the device is still in it, and then goes on with USBD_fDeviceAbortEnum2 */
void __stdcall USBD_DeviceAbortEnum(URB *Urb, IUsbDevice *Device)
{
    IUsbDevice *parent;

    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_ABORT;
    if (!g_DeviceTree.m_DeviceRemoved) {
        parent = Device->GetParent();
        if (parent->m_Type == UDN_TYPE_ROOT_HUB) {
            HCD_DisableRootHubPort(Device->m_HostController->HcdExtension, (UCHAR)(Device->m_PortNumber & ~UDN_LOWSPEED_PORT));
            Device->DisableComplete(USBD_STATUS_SUCCESS, Device);
        } else {
            USBHUB_DisableResetPort(parent, Device->m_PortNumber & ~UDN_LOWSPEED_PORT, Device, TRUE);
        }
    } else {
        g_DeviceTree.m_RetryCount = 0;
        USBD_fDeviceAbortEnum2(Device);
    }
}

/* Step 3: the device has taken its address, or step 2, 5 or 6 failed and came here. Either way endpoint 0 as it was opened is closed, and after that it goes
   on with step 4 or gives up. The handle of the endpoint still stands in EnumUrb from the last request */
void __stdcall USBD_DeviceEnumStage3(URB *Urb, IUsbDevice *Device)
{
    KeCancelTimer(&g_DeviceTree.m_EnumTimer);
    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_3;
    if (USBD_ERROR(Urb->Header.Status) || g_DeviceTree.m_DeviceRemoved) {
        EnumUrb.Header.CompleteProc = (PURB_COMPLETE_PROC)USBD_DeviceAbortEnum;
    } else {
        EnumUrb.Header.CompleteProc = (PURB_COMPLETE_PROC)USBD_DeviceEnumStagePre4;
    }
    EnumUrb.Header.Length = sizeof(URB_CLOSE_ENDPOINT);
    EnumUrb.Header.Function = URB_FUNCTION_CLOSE_ENDPOINT;
    HCD_SubmitRequest(Device->m_HostController->HcdExtension, &EnumUrb);
    Device->m_DefaultEndpoint = NULL;
}

/* A class driver has taken the device, or it did not want it. A part of a device that has several is followed by the next part; the last one closes the way for questions */
void IUsbDevice::AddComplete(LONG Status)
{
    BOOL retry = TRUE;

    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_ADD_COMPLETE;
    if (USBD_ERROR(Status)) {
        if (Status == USBD_STATUS_UNSUPPORTED_DEVICE) {
            retry = FALSE;
        }
        m_ClassDriver = NULL;
    } else if (m_ClassSpecificType != UDN_NO_CLASS_SPECIFIC_TYPE) {
        XPP_DEVICE_TYPE *type = m_ClassDriver->DeviceTypes[m_ClassSpecificType];
        if (type) {
            XdReportDeviceInsertionRemoval(type, m_ExternalPort, TRUE);
        }
    }
    if (m_Type == UDN_TYPE_FUNCTION || m_Type == UDN_TYPE_HUB) {
        if (USBD_ERROR(Status)) {
            if (!retry) {
                g_DeviceTree.m_RetryCount = 0;
            }
            USBD_DeviceAbortEnum(NULL, this);
        } else {
            USBD_DeviceEnumNextPending(NULL, this);
        }
    } else {
        PVOID endpointHandle;
        IUsbDevice *device;
        void (__stdcall *completeProc)(URB *, IUsbDevice *);

        device = this;
        endpointHandle = m_DefaultEndpoint;
        m_DefaultEndpoint = NULL;
        completeProc = USBD_DeviceEnumNextPending;
        if (m_Type == UDN_TYPE_INTERFACE) {
            IUsbDevice *sibling = GetSibling();

            device = GetParent();
            if (!g_DeviceTree.m_DeviceRemoved) {
                if (!m_ClassDriver) {
                    device->RemoveChild(this);
                    g_DeviceTree.FreeDevice(this);
                    if (!device->GetFirstChild()) {
                        g_DeviceTree.m_RetryCount = 0;
                        USBD_DeviceAbortEnum(NULL, device);
                        return;
                    }
                }
                /* The next part: its description is the next one of that kind in the buffer */
                if (sibling) {
                    UCHAR *currentParseLocation = (UCHAR *)g_DeviceTree.m_InterfaceDescriptor;
                    PNP_CLASS_ID classId;

                    do {
                        currentParseLocation += currentParseLocation[0];
                    } while (((USB_INTERFACE_DESCRIPTOR *)currentParseLocation)->bDescriptorType != USB_INTERFACE_DESCRIPTOR_TYPE);
                    g_DeviceTree.m_InterfaceDescriptor = (USB_INTERFACE_DESCRIPTOR *)currentParseLocation;
                    sibling->m_bInterfaceNumber = g_DeviceTree.m_InterfaceDescriptor->bInterfaceNumber;
                    classId.USB.bClass = g_DeviceTree.m_InterfaceDescriptor->bInterfaceClass;
                    classId.USB.bSubClass = g_DeviceTree.m_InterfaceDescriptor->bInterfaceSubClass;
                    classId.USB.bProtocol = g_DeviceTree.m_InterfaceDescriptor->bInterfaceProtocol;
                    classId.USB.bClassSpecificType = USBD_CLASS_OF_INTERFACE;
                    USBD_LoadClassDriver(sibling, classId);
                    return;
                }
            }
        } else if (USBD_ERROR(Status)) {
            if (!retry) {
                g_DeviceTree.m_RetryCount = 0;
            }
            completeProc = USBD_DeviceAbortEnum;
        }
        USB_BUILD_CLOSE_ENDPOINT(&EnumUrb.CloseEndpoint, endpointHandle, (PURB_COMPLETE_PROC)completeProc, device);
        HCD_SubmitRequest(device->m_HostController->HcdExtension, &EnumUrb);
    }
}

/* Gives the device to the driver of its class, which answers with AddComplete. Without a driver, or in a place that is no socket at the front, it is refused
   here */
void __fastcall USBD_LoadClassDriver(IUsbDevice *Device, PNP_CLASS_ID ClassId)
{
    Device->SetExternalPort();
    if (Device->m_ExternalPort != UDN_NO_EXTERNAL_PORT) {
        Device->m_ClassDriver = USBD_FindClassDriver(ClassId);
        if (Device->m_ClassDriver) {
            Device->m_ClassDriver->AddDevice(Device);
        } else {
            Device->AddComplete(USBD_STATUS_UNSUPPORTED_DEVICE);
        }
    } else {
        Device->AddComplete(USBD_STATUS_UNSUPPORTED_DEVICE);
    }
}

/* Step 2: the first 8 bytes of the device's description have come. If they make sense (the standard's description has 18 bytes, a packet 64 at most), the
   device is given an address. The next requests go to that; this one still goes to address 0 */
void __stdcall USBD_DeviceEnumStage2(URB *Urb, IUsbDevice *Device)
{
    KeCancelTimer(&g_DeviceTree.m_EnumTimer);
    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_2;
    if (USBD_SUCCESS(Urb->Header.Status) && !g_DeviceTree.m_DeviceRemoved) {
        if (Urb->ControlTransfer.TransferBufferLength >= sizeof(USB_DEVICE_DESCRIPTOR8)
            && g_DeviceTree.m_DeviceDescriptor.bMaxPacketSize0 <= 64
            && g_DeviceTree.m_DeviceDescriptor.bDescriptorType == USB_DEVICE_DESCRIPTOR_TYPE
            && (g_DeviceTree.m_DeviceDescriptor.bLength == sizeof(USB_DEVICE_DESCRIPTOR8) || g_DeviceTree.m_DeviceDescriptor.bLength == 18)) {
            Device->m_MaxPacket0 = g_DeviceTree.m_DeviceDescriptor.bMaxPacketSize0;
            Device->m_Address = USBD_AllocateUsbAddress(Device->m_HostController);
            EnumUrb.Header.CompleteProc = (PURB_COMPLETE_PROC)USBD_DeviceEnumStage3;
            EnumUrb.ControlTransfer.TransferBuffer = NULL;
            EnumUrb.ControlTransfer.TransferBufferLength = 0;
            EnumUrb.ControlTransfer.SetupPacket.bmRequestType = USB_HOST_TO_DEVICE;
            EnumUrb.ControlTransfer.SetupPacket.bRequest = USB_REQUEST_SET_ADDRESS;
            EnumUrb.ControlTransfer.SetupPacket.wValue = Device->m_Address;
            EnumUrb.ControlTransfer.SetupPacket.wIndex = 0;
            EnumUrb.ControlTransfer.SetupPacket.wLength = 0;
            USBD_SetEnumWatchDog();
            HCD_SubmitRequest(Device->m_HostController->HcdExtension, &EnumUrb);
            return;
        }
        Urb->Header.Status = USBD_STATUS_REQUEST_FAILED;
    }
    USBD_DeviceEnumStage3(Urb, Device);
}

// Step 6: the device is configured. Looks in its description for the first part ("interface"). A device of several parts gets a node for each, up to the number that
// the class drivers asked for (m_MaxCompositeInterfaces), and the first of them is given to its class driver; any other device is given to one as a whole.
void __stdcall USBD_DeviceEnumStage6(URB *Urb, IUsbDevice *Device)
{
    KeCancelTimer(&g_DeviceTree.m_EnumTimer);
    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_6;
    if (USBD_SUCCESS(Urb->Header.Status) && !g_DeviceTree.m_DeviceRemoved) {
        USB_CONFIGURATION_DESCRIPTOR *configurationDescriptor = (USB_CONFIGURATION_DESCRIPTOR *)g_DeviceTree.m_ConfigurationDescriptorBuffer;
        UCHAR *currentParseLocation;
        PNP_CLASS_ID classId;
        ULONG i;

        Device->m_DataToggleBits = 0;
        currentParseLocation = g_DeviceTree.m_ConfigurationDescriptorBuffer;
        do {
            currentParseLocation += ((USB_INTERFACE_DESCRIPTOR *)currentParseLocation)->bLength;
            if (currentParseLocation >= g_DeviceTree.m_ConfigurationDescriptorBuffer + sizeof(g_DeviceTree.m_ConfigurationDescriptorBuffer)
                || ((USB_INTERFACE_DESCRIPTOR *)currentParseLocation)->bLength == 0) {
                g_DeviceTree.m_RetryCount = 0;          /* no part described within the buffer */
                Urb->Header.Status = USBD_STATUS_UNSUPPORTED_DEVICE;
                USBD_DeviceEnumStage3(Urb, Device);
                return;
            }
        } while (((USB_INTERFACE_DESCRIPTOR *)currentParseLocation)->bDescriptorType != USB_INTERFACE_DESCRIPTOR_TYPE);
        g_DeviceTree.m_InterfaceDescriptor = (USB_INTERFACE_DESCRIPTOR *)currentParseLocation;
        if (configurationDescriptor->bNumInterfaces != 1 && g_DeviceTree.m_MaxCompositeInterfaces != 0) {
            Device->m_Type = UDN_TYPE_COMPOSITE_FUNCTION;
            Device->m_FirstChild = UDN_INVALID_NODE_INDEX;
            for (i = 0; i < configurationDescriptor->bNumInterfaces; i++) {
                IUsbDevice *child;

                if (g_DeviceTree.m_MaxCompositeInterfaces <= i) {
                    break;
                }
                child = g_DeviceTree.AllocDevice();
                if (!child) {
                    break;
                }
                child->m_Type = UDN_TYPE_INTERFACE;
                child->m_PortNumber = (Device->m_PortNumber & UDN_LOWSPEED_PORT) | (UCHAR)(i + 1);
                child->m_Address = Device->m_Address;
                child->m_DefaultEndpoint = Device->m_DefaultEndpoint;
                child->m_HostController = Device->m_HostController;
                child->m_MaxPacket0 = Device->m_MaxPacket0;
                child->m_DataToggleBits = Device->m_DataToggleBits;
                Device->InsertChild(child);
            }
            Device->m_DefaultEndpoint = NULL;           /* each part has a copy now */
            Device = Device->GetFirstChild();
        } else {
            Device->m_Type = UDN_TYPE_INTERFACE_FUNCTION;
        }
        Device->m_bInterfaceNumber = g_DeviceTree.m_InterfaceDescriptor->bInterfaceNumber;
        classId.USB.bClassSpecificType = USBD_CLASS_OF_INTERFACE;
        classId.USB.bClass = g_DeviceTree.m_InterfaceDescriptor->bInterfaceClass;
        classId.USB.bSubClass = g_DeviceTree.m_InterfaceDescriptor->bInterfaceSubClass;
        classId.USB.bProtocol = g_DeviceTree.m_InterfaceDescriptor->bInterfaceProtocol;
        USBD_LoadClassDriver(Device, classId);
    } else {
        USBD_DeviceEnumStage3(Urb, Device);
    }
}

/* Step 1: the device has been reset and listens to address 0. Opens endpoint 0 there and asks for the first 8 bytes of the device's description; packets of
   8 bytes are what every device can do */
void __fastcall USBD_fDeviceEnumStage1(IUsbDevice *Device)
{
    PVOID hcd = Device->m_HostController->HcdExtension;

    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_1;
    if (g_DeviceTree.m_DeviceRemoved) {
        USBD_DeviceAbortEnum(NULL, Device);
        return;
    }
    Device->m_DataToggleBits = 0;
    USB_BUILD_OPEN_ENDPOINT(&EnumUrb.OpenEndpoint, 0, USB_ENDPOINT_TYPE_CONTROL, 8, 0);
    EnumUrb.OpenEndpoint.LowSpeed = Device->m_PortNumber >> 7;          /* UDN_LOWSPEED_PORT as 0 or 1 */
    EnumUrb.OpenEndpoint.FunctionAddress = 0;
    HCD_SubmitRequest(hcd, &EnumUrb);
    Device->m_DefaultEndpoint = EnumUrb.OpenEndpoint.EndpointHandle;
    EnumUrb.Header.Length = sizeof(URB_CONTROL_TRANSFER);
    EnumUrb.Header.Function = URB_FUNCTION_CONTROL_TRANSFER;
    EnumUrb.Header.CompleteProc = (PURB_COMPLETE_PROC)USBD_DeviceEnumStage2;
    EnumUrb.Header.CompleteContext = Device;
    EnumUrb.ControlTransfer.EndpointHandle = Device->m_DefaultEndpoint;
    EnumUrb.ControlTransfer.TransferBuffer = &g_DeviceTree.m_DeviceDescriptor;
    EnumUrb.ControlTransfer.TransferBufferLength = sizeof(USB_DEVICE_DESCRIPTOR8);
    EnumUrb.ControlTransfer.TransferDirection = USB_TRANSFER_DIRECTION_IN;
    EnumUrb.ControlTransfer.ShortTransferOK = FALSE;
    EnumUrb.ControlTransfer.InterruptDelay = USBD_DELAY_INTERRUPT_0_MS;
    EnumUrb.ControlTransfer.SetupPacket.bmRequestType = USB_DEVICE_TO_HOST;
    EnumUrb.ControlTransfer.SetupPacket.bRequest = USB_REQUEST_GET_DESCRIPTOR;
    EnumUrb.ControlTransfer.SetupPacket.wValue = USB_DEVICE_DESCRIPTOR_TYPE << 8;
    EnumUrb.ControlTransfer.SetupPacket.wIndex = 0;
    EnumUrb.ControlTransfer.SetupPacket.wLength = sizeof(USB_DEVICE_DESCRIPTOR8);
    USBD_SetEnumWatchDog();
    HCD_SubmitRequest(hcd, &EnumUrb);
}

// Step 5: the description of the configuration has come. If it is as long as it says and fits our memory, the device is told to use its configuration; if not, USBD_DeviceEnumStage3 sees to the error.
// That each error has a call and a return of its own is for the compiler and our guess: it makes one call of them, but gives the function another frame.
void __stdcall USBD_DeviceEnumStage5(URB *Urb, IUsbDevice *Device)
{
    KeCancelTimer(&g_DeviceTree.m_EnumTimer);
    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_5;
    if (USBD_SUCCESS(Urb->Header.Status) && !g_DeviceTree.m_DeviceRemoved) {
        USB_CONFIGURATION_DESCRIPTOR *configurationDescriptor = (USB_CONFIGURATION_DESCRIPTOR *)g_DeviceTree.m_ConfigurationDescriptorBuffer;

        if (configurationDescriptor->wTotalLength > sizeof(g_DeviceTree.m_ConfigurationDescriptorBuffer)) {
            g_DeviceTree.m_RetryCount = 0;
            Urb->Header.Status = USBD_STATUS_UNSUPPORTED_DEVICE;
            USBD_DeviceEnumStage3(Urb, Device);
            return;
        } else if (configurationDescriptor->wTotalLength != Urb->ControlTransfer.TransferBufferLength) {
            Urb->Header.Status = USBD_STATUS_ERROR;
            USBD_DeviceEnumStage3(Urb, Device);
            return;
        } else {
            EnumUrb.Header.CompleteProc = (PURB_COMPLETE_PROC)USBD_DeviceEnumStage6;
            EnumUrb.ControlTransfer.TransferBuffer = NULL;
            EnumUrb.ControlTransfer.TransferBufferLength = 0;
            EnumUrb.ControlTransfer.SetupPacket.bmRequestType = USB_HOST_TO_DEVICE;
            EnumUrb.ControlTransfer.SetupPacket.bRequest = USB_REQUEST_SET_CONFIGURATION;
            EnumUrb.ControlTransfer.SetupPacket.wValue = configurationDescriptor->bConfigurationValue;

            EnumUrb.ControlTransfer.SetupPacket.wIndex = 0;
            EnumUrb.ControlTransfer.SetupPacket.wLength = 0;
            USBD_SetEnumWatchDog();
            HCD_SubmitRequest(Device->m_HostController->HcdExtension, &EnumUrb);
            return;
        }
    }
    USBD_DeviceEnumStage3(Urb, Device);
}

/* Step 4: the device listens to its own address. If it named a class for the whole, as a hub does, it goes to that driver now. If not (class 0), its parts
   name theirs: opens endpoint 0 at the new address and asks for the configuration, in which they are described */
void __fastcall USBD_fDeviceEnumStage4(URB *Urb, IUsbDevice *Device)
{
    PNP_CLASS_ID classId;
    PVOID hcd;

    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_4;
    if (g_DeviceTree.m_DeviceRemoved) {
        USBD_DeviceAbortEnum(NULL, Device);
        return;
    }
    if (g_DeviceTree.m_DeviceDescriptor.bDeviceClass != 0) {
        Device->m_Type = (g_DeviceTree.m_DeviceDescriptor.bDeviceClass == USB_DEVICE_CLASS_HUB) ? UDN_TYPE_HUB : UDN_TYPE_FUNCTION;
        classId.USB.bClassSpecificType = USBD_CLASS_OF_DEVICE;
        classId.USB.bClass = g_DeviceTree.m_DeviceDescriptor.bDeviceClass;
        classId.USB.bSubClass = g_DeviceTree.m_DeviceDescriptor.bDeviceSubClass;
        classId.USB.bProtocol = g_DeviceTree.m_DeviceDescriptor.bDeviceProtocol;
        USBD_LoadClassDriver(Device, classId);
        return;
    }
    USB_BUILD_OPEN_ENDPOINT(&EnumUrb.OpenEndpoint, 0, USB_ENDPOINT_TYPE_CONTROL, g_DeviceTree.m_DeviceDescriptor.bMaxPacketSize0, 0);
    EnumUrb.OpenEndpoint.LowSpeed = Device->m_PortNumber >> 7;
    EnumUrb.OpenEndpoint.FunctionAddress = Device->m_Address;
    hcd = Device->m_HostController->HcdExtension;
    HCD_SubmitRequest(hcd, &EnumUrb);
    Device->m_DefaultEndpoint = EnumUrb.OpenEndpoint.EndpointHandle;
    EnumUrb.Header.Length = sizeof(URB_CONTROL_TRANSFER);
    EnumUrb.Header.Function = URB_FUNCTION_CONTROL_TRANSFER;
    EnumUrb.Header.CompleteProc = (PURB_COMPLETE_PROC)USBD_DeviceEnumStage5;
    EnumUrb.Header.CompleteContext = Device;
    EnumUrb.ControlTransfer.EndpointHandle = Device->m_DefaultEndpoint;
    EnumUrb.ControlTransfer.TransferBuffer = g_DeviceTree.m_ConfigurationDescriptorBuffer;
    EnumUrb.ControlTransfer.TransferBufferLength = sizeof(g_DeviceTree.m_ConfigurationDescriptorBuffer);
    EnumUrb.ControlTransfer.TransferDirection = USB_TRANSFER_DIRECTION_IN;
    EnumUrb.ControlTransfer.ShortTransferOK = TRUE;
    EnumUrb.ControlTransfer.InterruptDelay = USBD_DELAY_INTERRUPT_0_MS;
    EnumUrb.ControlTransfer.SetupPacket.bmRequestType = USB_DEVICE_TO_HOST;
    EnumUrb.ControlTransfer.SetupPacket.bRequest = USB_REQUEST_GET_DESCRIPTOR;
    EnumUrb.ControlTransfer.SetupPacket.wValue = USB_CONFIGURATION_DESCRIPTOR_TYPE << 8;
    EnumUrb.ControlTransfer.SetupPacket.wIndex = 0;
    EnumUrb.ControlTransfer.SetupPacket.wLength = sizeof(g_DeviceTree.m_ConfigurationDescriptorBuffer);
    USBD_SetEnumWatchDog();
    HCD_SubmitRequest(Device->m_HostController->HcdExtension, &EnumUrb);
}

/* The one timer of the enumeration: a pause is over, or a device has not answered in time */
void __stdcall USBD_DeviceEnumTimerProc(KDPC *Dpc, PVOID Context, PVOID Arg1, PVOID Arg2)
{
    switch (g_DeviceTree.m_TimerReason) {
    case USBD_TIMER_REASON_STAGE0:
        USBD_DeviceEnumStage0();
        break;
    case USBD_TIMER_REASON_WATCHDOG:
        HCD_CancelRequest(g_DeviceTree.m_CurrentEnum->m_HostController->HcdExtension, &EnumUrb);
        break;
    case USBD_TIMER_REASON_CONTINUE_STAGE1:
        USBD_fDeviceEnumStage1(g_DeviceTree.m_CurrentEnum);
        break;
    case USBD_TIMER_REASON_CONTINUE_STAGE4:
        USBD_fDeviceEnumStage4(&EnumUrb, g_DeviceTree.m_CurrentEnum);
        break;
    }
}

CDeviceTree g_DeviceTree;
