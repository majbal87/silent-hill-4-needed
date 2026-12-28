/* What a class driver can do with a device: send a request, share the control endpoint among the parts of a device, find its place in the tree and its
   socket at the front of the console.
   SubmitRequest is the way of the class drivers to a device. It adds what only the driver knows (the device's address and speed, endpoint 0) and hands the
   request to the chip's driver.
   (The reference: Usb/usbdev.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "usb.h"

typedef struct _XBOX_HARDWARE_INFO { ULONG Flags; UCHAR GpuRevision; UCHAR McpRevision; UCHAR reserved[2]; } XBOX_HARDWARE_INFO;

extern "C" {
__declspec(dllimport) XBOX_HARDWARE_INFO XboxHardwareInfo;
__declspec(dllimport) LONG __stdcall KeSetEvent(KEVENT *Event, LONG Increment, BOOLEAN Wait);
__declspec(dllimport) LONG __stdcall KeWaitForSingleObject(PVOID Object, int WaitReason, char WaitMode, BOOLEAN Alertable, LARGE_INTEGER *Timeout);
LONG __stdcall HCD_SubmitRequest(PVOID HcdExtension, URB *Urb);
LONG __stdcall HCD_CancelRequest(PVOID HcdExtension, URB *Urb);
VOID __stdcall USBD_CompleteRequest(URB *Urb);
}

/* The end of a request that SubmitRequest itself waits for */
void __stdcall USBD_SubmitSynchronousRequestComplete(URB *Urb, KEVENT *Event)
{
    KeSetEvent(Event, 0, FALSE);
}

/* Calls a request off; see HCD_CancelRequest. Its CompleteProc is called all the same */
LONG IUsbDevice::CancelRequest(URB *Urb)
{
    return HCD_CancelRequest(m_HostController->HcdExtension, Urb);
}

void *IUsbDevice::GetExtension() const
{
    return m_ClassDriverExtension;
}

/* Returns the old one */
void *IUsbDevice::SetExtension(void *Extension)
{
    void *old = m_ClassDriverExtension;

    m_ClassDriverExtension = Extension;
    return old;
}

UCHAR IUsbDevice::GetInterfaceNumber() const
{
    return m_bInterfaceNumber;
}

/* The class driver says which of its kinds the device is (an index into DeviceTypes). It must do so before AddComplete, or the game does not hear of the
   device */
void IUsbDevice::SetClassSpecificType(UCHAR ClassSpecificType)
{
    m_ClassSpecificType = ClassSpecificType;
}

// Errors as Windows numbers them (public names); the others are in usb.h.
#define ERROR_GEN_FAILURE 31L
#define ERROR_IO_PENDING 997L
#define ERROR_IO_DEVICE 1117L
#define ERROR_CANCELLED 1223L
#define ERROR_NO_SYSTEM_RESOURCES 1450L

// The driver's error numbers as those of Windows. The long row of cases can be told from the order in which the program asks: the compiler does that only for a `switch` which has them all.
ULONG __stdcall IUsbDevice::Win32FromUsbdStatus(LONG UsbdStatus)
{
    ULONG result;

    switch (UsbdStatus) {
    default:
        result = ERROR_GEN_FAILURE;
        break;
    case USBD_STATUS_CANCELED:
        result = ERROR_CANCELLED;
        break;
    case USBD_STATUS_ERROR:
    case USBD_STATUS_HALTED:
    case USBD_STATUS_CRC:
    case USBD_STATUS_BTSTUFF:
    case USBD_STATUS_DATA_TOGGLE_MISMATCH:
    case USBD_STATUS_STALL_PID:
    case USBD_STATUS_DEV_NOT_RESPONDING:
    case USBD_STATUS_PID_CHECK_FAILURE:
    case USBD_STATUS_UNEXPECTED_PID:
    case USBD_STATUS_DATA_OVERRUN:
    case USBD_STATUS_DATA_UNDERRUN:
    case USBD_STATUS_HALTED | 0xA:                             /* the chip has no error of this number, nor of the next */
    case USBD_STATUS_HALTED | 0xB:
    case USBD_STATUS_BUFFER_OVERRUN:
    case USBD_STATUS_BUFFER_UNDERRUN:
    case USBD_STATUS_NOT_ACCESSED:
    case USBD_STATUS_FIFO:
        result = ERROR_IO_DEVICE;
        break;
    case USBD_STATUS_NO_MEMORY:
        result = ERROR_OUTOFMEMORY;
        break;
    case USBD_STATUS_NO_BANDWIDTH:
        result = ERROR_NO_SYSTEM_RESOURCES;
        break;
    case USBD_STATUS_SUCCESS:
        result = ERROR_SUCCESS;
        break;
    case USBD_STATUS_PENDING:
        result = ERROR_IO_PENDING;
        break;
    }
    return result;
}

/* This and the next read the one buffer into which each new device is asked for its description: they are good only from the call of a class
   driver's AddDevice to its AddComplete, whichever device they are called for */
const USB_INTERFACE_DESCRIPTOR *IUsbDevice::GetInterfaceDescriptor() const
{
    return g_DeviceTree.m_InterfaceDescriptor;
}

/* The endpoint number Index (from 0 on) of this type and direction in the part of the device that is looked at, or NULL. Not for control endpoints */
const USB_ENDPOINT_DESCRIPTOR *IUsbDevice::GetEndpointDescriptor(UCHAR EndpointType, UCHAR InDirection, UCHAR Index) const
{
    const UCHAR *descriptor = (const UCHAR *)g_DeviceTree.m_InterfaceDescriptor;
    const UCHAR *end = g_DeviceTree.m_ConfigurationDescriptorBuffer + ((const USB_CONFIGURATION_DESCRIPTOR *)g_DeviceTree.m_ConfigurationDescriptorBuffer)->wTotalLength;
    const USB_ENDPOINT_DESCRIPTOR *found = NULL;
    UCHAR type;

    /* The bytes of each description: 0 its length, 1 its kind; of an endpoint 2 the address with the direction in the highest bit, 3 the type */
    do {
        if (descriptor[0] == 0) {
            break;
        }
        descriptor += descriptor[0];
        if (descriptor >= end) {
            break;
        }
        type = descriptor[1];
        if (type == USB_ENDPOINT_DESCRIPTOR_TYPE && (descriptor[3] & USB_ENDPOINT_TYPE_MASK) == EndpointType && EndpointType != USB_ENDPOINT_TYPE_CONTROL
            && ((~(descriptor[2] >> 7)) & 1) == (InDirection == 0)) {
            if (Index-- == 0) {
                found = (const USB_ENDPOINT_DESCRIPTOR *)descriptor;
                break;
            }
        }
    } while (descriptor[1] != USB_INTERFACE_DESCRIPTOR_TYPE);
    return found;
}

ULONG IUsbDevice::GetPort() const
{
    return m_ExternalPort;
}

/* Opens endpoint 0. The parts of one device share it: if another part has it open already, that one is used */
LONG IUsbDevice::OpenDefaultEndpoint(URB *Urb)
{
    IUsbDevice *parent = NULL;
    LONG status;

    if (m_Type == UDN_TYPE_INTERFACE) {
        parent = GetParent();
        if (parent->m_DefaultEndpoint) {
            m_DefaultEndpoint = parent->m_DefaultEndpoint;
            Urb->Header.Status = USBD_STATUS_SUCCESS;
            USBD_CompleteRequest(Urb);
            return USBD_STATUS_SUCCESS;
        }
    }
    Urb->OpenEndpoint.FunctionAddress = m_Address;
    Urb->OpenEndpoint.EndpointAddress = 0;
    Urb->OpenEndpoint.EndpointType = USB_ENDPOINT_TYPE_CONTROL;
    Urb->OpenEndpoint.MaxPacketSize = m_MaxPacket0;
    UCHAR lowSpeed = m_PortNumber >> 7;                 /* UDN_LOWSPEED_PORT as 0 or 1 */
    Urb->OpenEndpoint.DataToggleBits = NULL;
    Urb->OpenEndpoint.LowSpeed = lowSpeed;
    Urb->Header.Function = URB_FUNCTION_OPEN_ENDPOINT;
    status = HCD_SubmitRequest(m_HostController->HcdExtension, Urb);
    if (USBD_SUCCESS(status)) {
        m_DefaultEndpoint = Urb->OpenEndpoint.EndpointHandle;
        if (parent) {
            parent->m_DefaultEndpoint = Urb->OpenEndpoint.EndpointHandle;
        }
    }
    Urb->OpenEndpoint.EndpointHandle = NULL;
    return status;
}

/* Closes it, but really only when no other part of the device has it open any more */
LONG IUsbDevice::CloseDefaultEndpoint(URB *Urb)
{
    PVOID endpoint = m_DefaultEndpoint;

    m_DefaultEndpoint = NULL;
    if (m_Type == UDN_TYPE_INTERFACE) {
        IUsbDevice *sibling = GetParent()->GetFirstChild();
        while (sibling) {
            if (sibling->m_DefaultEndpoint == endpoint) {
                Urb->Header.Status = USBD_STATUS_SUCCESS;
                USBD_CompleteRequest(Urb);
                return USBD_STATUS_SUCCESS;
            }
            sibling = sibling->GetSibling();
        }
        GetParent()->m_DefaultEndpoint = NULL;
    }
    Urb->CloseEndpoint.DataToggleBits = NULL;
    Urb->Header.Function = URB_FUNCTION_CLOSE_ENDPOINT;
    Urb->CloseEndpoint.EndpointHandle = endpoint;
    return HCD_SubmitRequest(m_HostController->HcdExtension, Urb);
}

/* The device in this socket of the hub, or NULL */
IUsbDevice *IUsbDevice::FindChild(UCHAR PortNumber) const
{
    IUsbDevice *child = GetFirstChild();

    while (child) {
        if ((child->m_PortNumber & ~UDN_LOWSPEED_PORT) == (PortNumber & ~UDN_LOWSPEED_PORT)) {
            break;
        }
        child = child->GetSibling();
    }
    return child;
}

/* Puts it at the end of the children */
void IUsbDevice::InsertChild(IUsbDevice *child)
{
    UCHAR nodeIndex = (UCHAR)(child - g_DeviceTree.m_Devices);
    IUsbDevice *last;

    child->m_Sibling = UDN_INVALID_NODE_INDEX;
    child->m_Parent = (UCHAR)(this - g_DeviceTree.m_Devices);
    last = GetFirstChild();
    if (last == NULL) {
        m_FirstChild = nodeIndex;
    } else {
        while (last->m_Sibling != UDN_INVALID_NODE_INDEX) {
            last = last->GetSibling();
        }
        last->m_Sibling = nodeIndex;
    }
}

/* Returns whether children are left. The node itself stays in use; CDeviceTree::FreeDevice frees it */
UCHAR IUsbDevice::RemoveChild(IUsbDevice *child)
{
    IUsbDevice *previous = GetFirstChild();
    UCHAR moreChildren = TRUE;

    if (previous == child) {
        UCHAR next = child->m_Sibling;
        m_FirstChild = next;
        if (next == UDN_INVALID_NODE_INDEX) {
            moreChildren = FALSE;
        }
    } else {
        for (; previous != NULL; previous = previous->GetSibling()) {
            if (previous->GetSibling() == child) {
                break;
            }
        }
        if (previous) {
            previous->m_Sibling = child->m_Sibling;
        }
    }
    child->m_Sibling = UDN_INVALID_NODE_INDEX;
    child->m_Parent = UDN_INVALID_NODE_INDEX;
    return moreChildren;
}

/* For a console whose sockets hang on the chip itself. pParentArray is the way from the chip (0) to this device (DeviceIndex); so 1 is what is in the
   socket, a controller as a rule, which is a hub, and 2 what hangs on that.
   The chip's sockets 1, 2, 3, 4 are 2, 3, 0, 1 at the front. Of a controller's hub socket 3 is the lower slot; what is in another one (up to 4) counts as
   being in the socket itself. A hub that hangs on a controller has no place, unless USBD_fMoreHubs is set, and one further down never has */
void IUsbDevice::SetExternalPortWithoutHub(IUsbDevice **pParentArray, unsigned int DeviceIndex)
{
    LONG port = (pParentArray[1]->m_PortNumber & UDN_PORT_NUMBER) - 1;

    m_ExternalPort = port;
    if (port >= 4) {
        m_ExternalPort = UDN_NO_EXTERNAL_PORT;
        return;
    }
    m_ExternalPort = port ^ 2;
    if (pParentArray[DeviceIndex]->m_Type == UDN_TYPE_HUB) {
        if (DeviceIndex != 1 && !(USBD_fMoreHubs && DeviceIndex == 2)) {
            m_ExternalPort = UDN_NO_EXTERNAL_PORT;
        }
    } else if (DeviceIndex > 1) {
        unsigned int hubPort = (pParentArray[2]->m_PortNumber & UDN_PORT_NUMBER) - 1;
        if (hubPort > 3) {
            m_ExternalPort = UDN_NO_EXTERNAL_PORT;
        } else if (hubPort == 2) {
            m_ExternalPort = (port ^ 2) + UDN_BOTTOM_SLOT;
        }
    }
}

/* Sends a request to the device. Returns USBD_STATUS_PENDING if the answer comes later, through CompleteProc. A request that takes time and names no
   CompleteProc is waited for here, and the return value is then its end; that is only allowed where a thread may wait */
LONG IUsbDevice::SubmitRequest(URB *Urb)
{
    UCHAR block = FALSE;
    KEVENT SyncEvent;
    LONG status;

    if ((Urb->Header.Function & URB_FUNCTION_ASYNCHRONOUS) && Urb->Header.CompleteProc == NULL) {
        block = TRUE;
        KeInitializeEvent(&SyncEvent, NotificationEvent, FALSE);
        Urb->Header.CompleteProc = (void (__stdcall *)(URB *, PVOID))USBD_SubmitSynchronousRequestComplete;
        Urb->Header.CompleteContext = &SyncEvent;
    }
    switch (Urb->Header.Function) {
    case URB_FUNCTION_OPEN_ENDPOINT:
        Urb->OpenEndpoint.FunctionAddress = m_Address;
        Urb->OpenEndpoint.DataToggleBits = &m_DataToggleBits;
        Urb->OpenEndpoint.LowSpeed = m_PortNumber >> 7;
        break;
    case URB_FUNCTION_ISOCH_OPEN_ENDPOINT:
        Urb->IsochOpenEndpoint.FunctionAddress = m_Address;
        break;
    case URB_FUNCTION_CONTROL_TRANSFER:
        if (Urb->ControlTransfer.EndpointHandle == NULL) {
            Urb->ControlTransfer.EndpointHandle = m_DefaultEndpoint;
        }
        /* after this request the device begins at each endpoint with the first kind of packet again */
        if (Urb->ControlTransfer.SetupPacket.bRequest == USB_REQUEST_SET_CONFIGURATION) {
            m_DataToggleBits = 0;
        }
        break;
    case URB_FUNCTION_CLOSE_ENDPOINT:
        Urb->CloseEndpoint.DataToggleBits = &m_DataToggleBits;
        break;
    case URB_FUNCTION_OPEN_DEFAULT_ENDPOINT:
        status = OpenDefaultEndpoint(Urb);
        goto done;
    case URB_FUNCTION_CLOSE_DEFAULT_ENDPOINT:
        status = CloseDefaultEndpoint(Urb);
        goto done;
    }
    status = HCD_SubmitRequest(m_HostController->HcdExtension, Urb);
done:
    if (block) {
        if (USBD_PENDING(status)) {
            KeWaitForSingleObject(&SyncEvent, Executive, KernelMode, FALSE, NULL);
            status = Urb->Header.Status;
        }
        Urb->Header.CompleteProc = NULL;
        Urb->Header.CompleteContext = NULL;
    }
    return status;
}

// For a console whose sockets at the front hang on a hub of its own, at socket 1 of the chip: what does not hang there has no place at the front.
// `external` is for the compiler and our guess: it decides which of the two ways stands first in the code.
void IUsbDevice::SetExternalPortWithHub(IUsbDevice **pParentArray, unsigned int DeviceIndex)
{
    IUsbDevice **top = &pParentArray[1];

    BOOL external = !((*top)->m_Type == UDN_TYPE_HUB && ((*top)->m_PortNumber & UDN_PORT_NUMBER) == 1);
    if (external) {
        m_ExternalPort = UDN_NO_EXTERNAL_PORT;
    } else {
        if (DeviceIndex == 1) {
            m_ExternalPort = 0;
        } else {
            *top = pParentArray[0];
            SetExternalPortWithoutHub(top, DeviceIndex - 1);
        }
    }
}

// Finds out in which socket at the front of the console the device is: notes the row of hubs from it up to the chip (the device is the last of the six places) and asks the one of
// the two routines above that fits the console.
void IUsbDevice::SetExternalPort()
{
    IUsbDevice *pParentArrayBuffer[6];
    int i = 5;

    pParentArrayBuffer[5] = this;
    do {
        i--;
        pParentArrayBuffer[i] = pParentArrayBuffer[i + 1]->GetParent();
    } while (pParentArrayBuffer[i]->m_Type != UDN_TYPE_ROOT_HUB);
    {
        unsigned int deviceIndex = 5 - i;
        IUsbDevice **parents = &pParentArrayBuffer[i];

        if (XboxHardwareInfo.Flags & XBOX_FLAG_INTERNAL_HUB) {
            SetExternalPortWithHub(parents, deviceIndex);
        } else {
            SetExternalPortWithoutHub(parents, deviceIndex);
        }
    }
}

