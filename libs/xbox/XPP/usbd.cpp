/* The core of the USB driver: a node for a new chip and the call that starts it, the end of a request, the share of time a transfer needs, the search for a
   class driver, and memory for all of them.
   At the end stand the two marks between which the linker collects a pointer to each class driver (hub.cpp and xid.cpp have theirs in sections .XPP$Class...):
   so a program contains only the drivers that it is linked with, and nothing here names them.
   (The reference: Usb/usbd.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "usb.h"

extern "C" {
__declspec(dllimport) PVOID __stdcall ExAllocatePoolWithTag(ULONG NumberOfBytes, ULONG Tag);
__declspec(dllimport) KIRQL __stdcall KeRaiseIrqlToDpcLevel(void);
__declspec(dllimport) void __fastcall KfLowerIrql(KIRQL NewIrql);
void *__cdecl memset(void *, int, unsigned int);
void __stdcall HCD_NewHostController(PVOID HcdExtension, UCHAR ControllerNumber, PVOID PciDevice);
}
#pragma intrinsic(memset)

typedef struct _PCI_DEVICE_DESCRIPTOR PCI_DEVICE_DESCRIPTOR;

UCHAR GLOBAL_HostControllerCount;

// The drivers for each class of devices, a pointer for each. The linker puts them side by side between these two marks.
extern "C" USB_CLASS_DRIVER_DESCRIPTION *USBD_BeginClassDescriptionTable;
extern "C" USB_CLASS_DRIVER_DESCRIPTION *USBD_EndClassDescriptionTable;

/* HCD_EnumHardware has a chip to report: makes the block for it, with the chip's sockets as the root of the tree of devices, and lets the chip's driver
   start it */
extern "C" void __stdcall USBD_NewHostController(PCI_DEVICE_DESCRIPTOR *PciDevice, ULONG HcdDeviceExtensionSize)
{
    ULONG size = HcdDeviceExtensionSize + sizeof(USBD_HOST_CONTROLLER) - sizeof(ULONG);        /* HcdExtension[1] is only the beginning of the extension */
    USBD_HOST_CONTROLLER *hostController = (USBD_HOST_CONTROLLER *)USBD_AllocatePool(size, USBD_TAG);

    if (hostController) {
        memset(hostController, 0, size);
        GLOBAL_HostControllerCount++;
        hostController->ControllerNumber = GLOBAL_HostControllerCount;
        hostController->RootHub = g_DeviceTree.AllocDevice();
        hostController->RootHub->m_Type = UDN_TYPE_ROOT_HUB;
        hostController->RootHub->m_FirstChild = UDN_INVALID_NODE_INDEX;
        hostController->RootHub->m_Parent = UDN_INVALID_NODE_INDEX;
        hostController->RootHub->m_Sibling = UDN_INVALID_NODE_INDEX;
        hostController->RootHub->m_HostController = hostController;
        HCD_NewHostController(hostController->HcdExtension, hostController->ControllerNumber, PciDevice);
    }
}

IUsbInit::IUsbInit(ULONG NumDeviceTypes, XDEVICE_PREALLOC_TYPE *DeviceTypes)
{
    m_NodeCount = 0;
    m_MaxCompositeInterfaces = 0;
    m_NumDeviceTypes = NumDeviceTypes;
    m_pDeviceTypes = DeviceTypes;
    memset(m_Direct, 0, sizeof(m_Direct));
    memset(m_TopSlots, 0, sizeof(m_TopSlots));
    memset(m_BottomSlots, 0, sizeof(m_BottomSlots));
    memset(&m_HcdResources, 0, sizeof(m_HcdResources));
}

/* Takes a free node. A slip of the original: IUsbDevice::DeviceConnected and USBD_DeviceEnumStage6 ask whether they got one, but the answer is never NULL.
   When all are taken, m_FirstFree is UDN_INVALID_NODE_INDEX (0x80), and that is used as an index too, far behind the last node */
IUsbDevice *CDeviceTree::AllocDevice()
{
    UCHAR index = m_FirstFree;

    m_FirstFree = m_Devices[index].m_NextFree;
    m_Devices[index].m_Parent = UDN_INVALID_NODE_INDEX;
    m_Devices[index].m_FirstChild = UDN_INVALID_NODE_INDEX;
    m_Devices[index].m_Sibling = UDN_INVALID_NODE_INDEX;
    m_Devices[index].m_ClassDriverExtension = NULL;
    m_Devices[index].m_ClassSpecificType = UDN_NO_CLASS_SPECIFIC_TYPE;
    return &m_Devices[index];
}

/* The end of a request: tells its owner. Its Status must be set before */
extern "C" void __stdcall USBD_CompleteRequest(URB *Urb)
{
    if (Urb->Header.CompleteProc) {
        Urb->Header.CompleteProc(Urb, Urb->Header.CompleteContext);
    }
}

/* How many bits of a frame a packet takes, with all that goes with it. 0 for control and bulk endpoints: nothing is set aside for those */
extern "C" USHORT __stdcall USBD_CalculateUsbBandwidth(USHORT MaxPacketSize, UCHAR EndpointType, UCHAR LowSpeed)
{
    ULONG overhead[4] = { 0, 9, 0, 13 };        /* bytes around the data: control, steady stream, bulk, interrupt (USB_ENDPOINT_TYPE_) */
    ULONG bandwidth;

    /* 8 bits to a byte, and a sixth more: on the wire a bit is put in after six ones, at worst after every six */
    bandwidth = (MaxPacketSize + overhead[EndpointType]) * 56 / 6;
    if (overhead[EndpointType] == 0) {
        bandwidth = 0;
    }
    if (LowSpeed) {                             /* 1.5 Mbit in place of 12: each bit takes the time of eight */
        bandwidth <<= 3;
    }
    return (USHORT)bandwidth;
}

/* The driver for a class of devices, or NULL. Subclass and protocol are not looked at */
USB_CLASS_DRIVER_DESCRIPTION *__stdcall USBD_FindClassDriver(PNP_CLASS_ID ClassId)
{
    USB_CLASS_DRIVER_DESCRIPTION **entry;

    for (entry = &USBD_BeginClassDescriptionTable + 1; entry < &USBD_EndClassDescriptionTable; entry++) {
        if (*entry && ClassId.USB.bClass == (*entry)->ClassId.USB.bClass
            && ClassId.USB.bClassSpecificType == (*entry)->ClassId.USB.bClassSpecificType) {
            return *entry;
        }
    }
    return NULL;
}

/* The page at 0x80000000: the driver takes its last 0xfe0 bytes for itself. That the kernel left them over is our inference */
#define USBD_POOL_END ((PUCHAR)0x80001000)
#pragma data_seg(".XPP$Data")
ULONG USBD_PoolBytesLeft = 0xFE0;                       /* our name */
#pragma data_seg()

/* Memory that is never given back. What still fits comes from that page, the rest from the kernel. Only the memory from the page is filled, with 0xCC; the
   caller sets it to what it needs */
extern "C" PVOID __stdcall USBD_AllocatePool(ULONG NumberOfBytes, ULONG Tag)
{
    ULONG size = (NumberOfBytes + 3) & ~3;
    KIRQL oldIrql = KeRaiseIrqlToDpcLevel();
    PVOID memory;

    if (USBD_PoolBytesLeft >= size) {
        memory = USBD_POOL_END - USBD_PoolBytesLeft;
        USBD_PoolBytesLeft -= size;
        KfLowerIrql(oldIrql);
        memset(memory, 0xCC, size);
    } else {
        KfLowerIrql(oldIrql);
        memory = ExAllocatePoolWithTag(NumberOfBytes, Tag);
    }
    return memory;
}

#pragma data_seg(".XPP$ClassA")
USB_CLASS_DRIVER_DESCRIPTION *USBD_BeginClassDescriptionTable = NULL;
#pragma data_seg(".XPP$ClassZ")
USB_CLASS_DRIVER_DESCRIPTION *USBD_EndClassDescriptionTable = NULL;
#pragma data_seg()
