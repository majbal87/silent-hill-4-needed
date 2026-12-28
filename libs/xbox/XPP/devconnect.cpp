/* A device was put in or has gone: nodes in the tree, addresses, and the first steps of getting to know a device.
   Both kinds of hub report through IUsbDevice::DeviceConnected (the chip's own sockets by way of USBD_DeviceConnected). The new node is dealt with at once
   or waits in the row g_DeviceTree.m_FirstPendingEnum, and then USBD_DeviceEnumStage0 begins; the later steps are in devenumstage.cpp. A device that goes
   ends in USBD_CompleteDeviceDisconnected here, which asks its class driver to let go of it; that answers with RemoveComplete, and the node is free.
   (The reference: Usb/devconnect.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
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

void __stdcall USBD_DeviceAbortEnum(URB *Urb, IUsbDevice *Device);

IUsbDevice::IUsbDevice()
{
    m_Type = UDN_TYPE_UNUSED;
    m_Parent = UDN_INVALID_NODE_INDEX;
    m_FirstChild = UDN_INVALID_NODE_INDEX;
    m_Sibling = UDN_INVALID_NODE_INDEX;
}

void CDeviceTree::FreeDevice(IUsbDevice *Device)
{
    UCHAR index = (UCHAR)(Device - m_Devices);

    m_Devices[index].m_Type = UDN_TYPE_UNUSED;
    m_Devices[index].m_NextFree = m_FirstFree;
    m_FirstFree = index;
}

/* This hub has a new device in the socket PortNumber. RetryCount: how often it may be tried again if it cannot be got to know. In any case 100 milliseconds
   pass before it is touched, so that plug and power settle (the standard asks for that time); one that has to wait for others anyway notes the time from
   which on it may be dealt with */
void IUsbDevice::DeviceConnected(UCHAR PortNumber, UCHAR RetryCount)
{
    IUsbDevice *device = g_DeviceTree.AllocDevice();

    if (device) {
        device->m_Type = UDN_TYPE_PENDING_ENUM;
        device->m_PortNumber = PortNumber;
        device->m_NextPending = NULL;
        device->m_HostController = m_HostController;
        InsertChild(device);
        if (g_DeviceTree.m_InProgress) {
            device->m_Address = RetryCount;
            KeQuerySystemTime(&device->m_EarliestEnumTime);
            device->m_EarliestEnumTime.QuadPart += 1000000;             /* 100 milliseconds, in units of 100 nanoseconds */
            device->m_NextPending = NULL;
            if (g_DeviceTree.m_FirstPendingEnum == NULL) {
                g_DeviceTree.m_FirstPendingEnum = device;
            } else {
                IUsbDevice *last = g_DeviceTree.m_FirstPendingEnum;
                while (last->m_NextPending != NULL) {
                    last = last->m_NextPending;
                }
                last->m_NextPending = device;
            }
        } else {
            LARGE_INTEGER due;
            device->m_Type = UDN_TYPE_ENUMERATING;
            g_DeviceTree.m_RetryCount = RetryCount;
            g_DeviceTree.m_InProgress = TRUE;
            g_DeviceTree.m_DeviceRemoved = FALSE;
            g_DeviceTree.m_CurrentEnum = device;
            g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_PRE0;
            device->m_Address = 0;
            g_DeviceTree.m_TimerReason = USBD_TIMER_REASON_STAGE0;
            due.QuadPart = FROM_NOW_MS(100);
            KeSetTimer(&g_DeviceTree.m_EnumTimer, due, &g_DeviceTree.m_EnumDpc);
        }
    }
}

/* Gives the device five seconds for its next answer; after that its request is called off and so ends as failed */
void __stdcall USBD_SetEnumWatchDog(void)
{
    LARGE_INTEGER due;

    g_DeviceTree.m_TimerReason = USBD_TIMER_REASON_WATCHDOG;
    due.QuadPart = FROM_NOW_MS(5000);
    KeSetTimer(&g_DeviceTree.m_EnumTimer, due, &g_DeviceTree.m_EnumDpc);
}

/* The reset of step 0 is over, or it failed (Context is the device). A device gets 10 milliseconds to recover, then step 1 follows. Whether it is a slow one
   shows only now */
void __stdcall USBD_DeviceEnumStagePre1(LONG Status, PVOID Context)
{
    LARGE_INTEGER due;

    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_PRE1;
    if (USBD_ERROR(Status)) {
        USBD_DeviceAbortEnum(NULL, (IUsbDevice *)Context);
    } else {
        if (Status == USBD_STATUS_LOWSPEED) {
            ((IUsbDevice *)Context)->m_PortNumber |= UDN_LOWSPEED_PORT;
        }
        g_DeviceTree.m_TimerReason = USBD_TIMER_REASON_CONTINUE_STAGE1;
        due.QuadPart = FROM_NOW_MS(10);
        KeSetTimer(&g_DeviceTree.m_EnumTimer, due, &g_DeviceTree.m_EnumDpc);
    }
}

/* The device has its new address: 2 milliseconds to get used to it, then step 4 */
void __stdcall USBD_DeviceEnumStagePre4(URB *Urb, IUsbDevice *Device)
{
    LARGE_INTEGER due;

    due.QuadPart = FROM_NOW_MS(2);
    g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_PRE4;
    g_DeviceTree.m_TimerReason = USBD_TIMER_REASON_CONTINUE_STAGE4;
    KeSetTimer(&g_DeviceTree.m_EnumTimer, due, &g_DeviceTree.m_EnumDpc);
}

/* Gives away the lowest free address, 1 to 127. Returns 0 if there is none; the caller does not look at that */
UCHAR __fastcall USBD_AllocateUsbAddress(USBD_HOST_CONTROLLER *HostController)
{
    UCHAR address;
    UCHAR index = 0;
    ULONG mask = 1;

    for (address = 1; address < 0x80; address++) {
        if (!(HostController->AddressList[index] & mask)) {
            HostController->AddressList[index] |= mask;
            break;
        }
        mask <<= 1;
        if (mask == 0) {
            index++;
            mask = 1;
        }
    }
    address &= 0x7F;
    return address;
}

void __fastcall USBD_FreeUsbAddress(USBD_HOST_CONTROLLER *HostController, UCHAR Address)
{
    UCHAR index = 0;

    Address--;
    while (Address > 0x1F) {
        index++;
        Address -= 0x20;
    }
    HostController->AddressList[index] &= ~(1 << Address);
}

/* The driver for hubs says when a hub has ports to look at, and when it has none any more. (Both names are ours) */
void __stdcall USBD_HubBusy(void)
{
    g_DeviceTree.m_BusyHubCount++;
}

void __stdcall USBD_HubIdle(void)
{
    g_DeviceTree.m_BusyHubCount--;
}

/* The chip's driver reports a new device in one of the chip's own sockets */
extern "C" void __stdcall USBD_DeviceConnected(PVOID HcdExtension, ULONG PortNumber)
{
    USBD_HOST_CONTROLLER *hostController = USBD_HostControllerFromHCDExtension(HcdExtension);

    hostController->RootHub->DeviceConnected((UCHAR)PortNumber, USBD_ENUM_RETRIES);
}

/* Step 0: resets the socket of the current device, after which the device listens to address 0. Either way it goes on with USBD_DeviceEnumStagePre1 */
void __stdcall USBD_DeviceEnumStage0(void)
{
    IUsbDevice *device = g_DeviceTree.m_CurrentEnum;
    PVOID hcd = device->m_HostController->HcdExtension;
    IUsbDevice *parent;

    if (g_DeviceTree.m_DeviceRemoved) {
        USBD_DeviceAbortEnum(NULL, device);
    } else {
        g_DeviceTree.m_EnumStage = USBD_ENUM_STAGE_0;
        parent = device->GetParent();
        if (parent->m_Type == UDN_TYPE_ROOT_HUB) {
            HCD_ResetRootHubPort(hcd, (UCHAR)(device->m_PortNumber & ~UDN_LOWSPEED_PORT), USBD_DeviceEnumStagePre1, device);
        } else {
            USBHUB_DisableResetPort(parent, device->m_PortNumber & ~UDN_LOWSPEED_PORT, device, FALSE);
        }
    }
}

// The driver for hubs says here that the reset of a socket is over.
void IUsbDevice::ResetComplete(LONG status, PVOID Context)
{
    USBD_DeviceEnumStagePre1(status, Context);
}

/* The class driver has let go of a device that is gone. Tells the game's list of devices, and frees address and node. A device of several parts goes with
   its last part */
void IUsbDevice::RemoveComplete()
{
    IUsbDevice *parent;

    if (m_ClassSpecificType != UDN_NO_CLASS_SPECIFIC_TYPE) {
        XPP_DEVICE_TYPE *type = m_ClassDriver->DeviceTypes[m_ClassSpecificType];
        if (type) {
            XdReportDeviceInsertionRemoval(type, m_ExternalPort, FALSE);
        }
    }
    if (m_Type == UDN_TYPE_INTERFACE) {
        parent = GetParent();
        if (!parent->RemoveChild(this)) {
            USBD_FreeUsbAddress(parent->m_HostController, parent->m_Address);
            g_DeviceTree.FreeDevice(parent);
        }
    } else if (m_Address) {
        USBD_FreeUsbAddress(m_HostController, m_Address);
    }
    g_DeviceTree.FreeDevice(this);
}

/* A device is gone: asks its class driver to let go of it, or each part's class driver if it has several parts. RemoveComplete follows, now or later */
void __stdcall USBD_CompleteDeviceDisconnected(IUsbDevice *Device)
{
    if (Device->m_Type == UDN_TYPE_COMPOSITE_FUNCTION) {
        IUsbDevice *child = Device->GetFirstChild();
        while (child) {
            IUsbDevice *next = child->GetSibling();
            if (child->m_ClassDriver) {
                child->m_ClassDriver->RemoveDevice(child);
            } else {
                child->RemoveComplete();
            }
            child = next;
        }
    } else if (Device->m_ClassDriver) {
        Device->m_ClassDriver->RemoveDevice(Device);
    } else {
        Device->RemoveComplete();
    }
}
