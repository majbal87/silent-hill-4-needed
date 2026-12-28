/* What all parts of the USB driver share: devices, requests, class drivers. XPP is the library that the game calls for its controllers. From the top down:
     what the game calls      xpp.cpp (XInitDevices, XGetDevices, XGetDeviceChanges) and xidinp.cpp (XInputOpen, XInputGetState, XInputSetState ...)
     class drivers            xid.cpp for controllers and the remote control, hub.cpp for hubs
     devices                  IUsbDevice and CDeviceTree below: usbdev.cpp, and devconnect.cpp and devenumstage.cpp for a device that comes or goes;
                              usbd.cpp, usbinit.cpp and xinit.cpp for the start
     the chip (OHCI)          the functions HCD_... and OHCD_...: ohcd.cpp, transfer.cpp, isr.cpp, schedule.cpp, isoch.cpp, roothub.cpp, pool.cpp,
                              devsys.cpp; its registers are in ohcd.h
   Whoever ports the game replaces the functions of the first line and needs nothing below them.
   Everything that is asked of a device is a request (URB): the caller fills one in, mostly with a macro USB_BUILD_..., and gives it to
   IUsbDevice::SubmitRequest (only the steps in devenumstage.cpp go to HCD_SubmitRequest themselves). The answer comes later, through the function that the
   request names. The memory of the request belongs to the driver until then. Most of this code runs at the kernel's level DISPATCH ("Dpc"), where nothing
   may wait.
   The macros of the USB_BUILD_ kind are the reference's too; those that nothing here uses were taken out. (The reference: Usb/usb.h, which says that its
   names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#ifndef USB_H
#define USB_H
#include "segments.h"

typedef unsigned long ULONG, DWORD, *PULONG;
typedef ULONG ULONG_PTR, *PULONG_PTR;
typedef unsigned short USHORT, WORD, *PUSHORT;
typedef unsigned char UCHAR, BOOLEAN, KIRQL, *PUCHAR;
typedef char CHAR, *PCHAR;
typedef long LONG, NTSTATUS;
typedef int BOOL;
typedef void VOID, *PVOID;
typedef __int64 LONGLONG;
typedef unsigned __int64 ULONGLONG;
#define NULL 0
#define TRUE 1
#define FALSE 0

typedef struct _LIST_ENTRY { struct _LIST_ENTRY *Flink; struct _LIST_ENTRY *Blink; } LIST_ENTRY;
typedef union _LARGE_INTEGER { struct { ULONG LowPart; LONG HighPart; }; LONGLONG QuadPart; } LARGE_INTEGER;
typedef union _ULARGE_INTEGER { struct { ULONG LowPart; ULONG HighPart; }; ULONGLONG QuadPart; } ULARGE_INTEGER;
typedef struct _DISPATCHER_HEADER { UCHAR Type; UCHAR Absolute; UCHAR Size; UCHAR Inserted; LONG SignalState; LIST_ENTRY WaitListHead; } DISPATCHER_HEADER;
typedef struct _KEVENT { DISPATCHER_HEADER Header; } KEVENT;

/* What the drivers use of the kernel's and the Win32 headers. */
#define CONTAINING_RECORD(address, type, field) ((type *)( \
                                                  (PCHAR)(address) - \
                                                  (ULONG_PTR)(&((type *)0)->field)))
#define InitializeListHead(ListHead) ((ListHead)->Flink = (ListHead)->Blink = (ListHead))
#define KeInitializeEvent(_Event, _Type, _State)            \
    (_Event)->Header.Type = (UCHAR)_Type;                   \
    (_Event)->Header.Size =  sizeof(KEVENT) / sizeof(LONG); \
    (_Event)->Header.SignalState = _State;                  \
    InitializeListHead(&(_Event)->Header.WaitListHead)
#define NotificationEvent 0
#define SynchronizationEvent 1
#define Executive 0
#define KernelMode 0
#define KeLowerIrql(a) KfLowerIrql(a)
#define RtlCopyMemory(Destination, Source, Length) memcpy((Destination), (Source), (Length))
#define RtlZeroMemory(Destination, Length) memset((Destination), 0, (Length))
#define PAGE_SIZE 0x1000
#define BYTE_OFFSET(Va) ((ULONG)((ULONG_PTR)(Va) & (PAGE_SIZE - 1)))
#define ERROR_SUCCESS 0L
#define ERROR_OUTOFMEMORY 14L
#define ERROR_SHARING_VIOLATION 32L
#define ERROR_DEVICE_NOT_CONNECTED 1167L
typedef struct _KDPC KDPC;
struct _KDPC {
    short Type; UCHAR Inserted; UCHAR Padding; LIST_ENTRY DpcListEntry;
    void (__stdcall *DeferredRoutine)(KDPC *, PVOID, PVOID, PVOID);
    PVOID DeferredContext; PVOID SystemArgument1; PVOID SystemArgument2;
};
typedef struct _KTIMER { DISPATCHER_HEADER Header; ULARGE_INTEGER DueTime; LIST_ENTRY TimerListEntry; KDPC *Dpc; LONG Period; } KTIMER;

/* The kernel counts time in units of 100 nanoseconds. A negative time given to KeSetTimer or KeWaitForSingleObject counts from now on: so many milliseconds.
   The name is ours */
#define FROM_NOW_MS(_Milliseconds_) (-10000 * (LONGLONG)(_Milliseconds_))
/* A bit of XboxHardwareInfo.Flags: the sockets at the front of the console hang on a hub of its own and not on the chip (IUsbDevice::SetExternalPort goes by
   it). The name is ours */
#define XBOX_FLAG_INTERNAL_HUB 1

/* What a device says about itself, laid out as the USB standard (chapter 9) has it. Each block begins with its own length and its kind, so a reader steps
   from one to the next.
   USB_DEVICE_DESCRIPTOR8 is only the first 8 bytes of the 18 that the standard has: enough for the class and for the size of a packet at endpoint 0 */
typedef struct _USB_DEVICE_DESCRIPTOR8 { UCHAR bLength; UCHAR bDescriptorType; USHORT bcdUSB; UCHAR bDeviceClass; UCHAR bDeviceSubClass; UCHAR bDeviceProtocol; UCHAR bMaxPacketSize0; } USB_DEVICE_DESCRIPTOR8;
typedef struct _USB_CONFIGURATION_DESCRIPTOR { UCHAR bLength; UCHAR bDescriptorType; USHORT wTotalLength; UCHAR bNumInterfaces; UCHAR bConfigurationValue; UCHAR iConfiguration; UCHAR bmAttributes; UCHAR MaxPower; } USB_CONFIGURATION_DESCRIPTOR;
typedef struct _USB_INTERFACE_DESCRIPTOR { UCHAR bLength; UCHAR bDescriptorType; UCHAR bInterfaceNumber; UCHAR bAlternateSetting; UCHAR bNumEndpoints; UCHAR bInterfaceClass; UCHAR bInterfaceSubClass; UCHAR bInterfaceProtocol; UCHAR iInterface; } USB_INTERFACE_DESCRIPTOR;
#pragma pack(push, 1)
typedef struct _USB_ENDPOINT_DESCRIPTOR { UCHAR bLength; UCHAR bDescriptorType; UCHAR bEndpointAddress; UCHAR bmAttributes; USHORT wMaxPacketSize; UCHAR bInterval; } USB_ENDPOINT_DESCRIPTOR;
/* The question that opens each control transfer; the values for the first two fields stand further down */
typedef struct _USB_CONTROL_SETUP_PACKET { UCHAR bmRequestType; UCHAR bRequest; USHORT wValue; USHORT wIndex; USHORT wLength; } USB_CONTROL_SETUP_PACKET;
#pragma pack(pop)

/* One kind of device, as the game names it (XDEVICE_TYPE_GAMEPAD). The three numbers say which sockets have one; xpp.cpp, which works with them, has names
   for them (XPP_DEVICE_TYPE_INTERNAL).
   XDEVICE_PREALLOC_TYPE is one line of the table that the game gives to XInitDevices: of this kind it will have so many open at most */
typedef struct _XPP_DEVICE_TYPE { ULONG Reserved[3]; } XPP_DEVICE_TYPE;
typedef struct _XDEVICE_PREALLOC_TYPE { XPP_DEVICE_TYPE *DeviceType; ULONG dwPreallocCount; } XDEVICE_PREALLOC_TYPE;

/* How a class driver is found (USBD_FindClassDriver, which compares only the first two bytes): where the device named its class, and the class */
typedef union _PNP_CLASS_ID {
    LONG AsLong;
    struct { UCHAR bClassSpecificType; UCHAR bClass; UCHAR bSubClass; UCHAR bProtocol; } USB;
} PNP_CLASS_ID;
/* bClassSpecificType: the class stood in the description of the device, or in that of one of its parts. The names are ours */
#define USBD_CLASS_OF_DEVICE 0x81
#define USBD_CLASS_OF_INTERFACE 0x82

/* Numbers of the USB standard (version 1.1, chapter 9): kinds of descriptors and of endpoints, requests that every device knows, and what a request can switch on or off */
#define USB_DEVICE_DESCRIPTOR_TYPE                0x01
#define USB_CONFIGURATION_DESCRIPTOR_TYPE         0x02
#define USB_STRING_DESCRIPTOR_TYPE                0x03
#define USB_INTERFACE_DESCRIPTOR_TYPE             0x04
#define USB_ENDPOINT_DESCRIPTOR_TYPE              0x05
#define USB_DEVICE_CLASS_HUB                      0x09
#define USB_ENDPOINT_TYPE_MASK                    0x03
#define USB_ENDPOINT_TYPE_CONTROL                 0x00
#define USB_ENDPOINT_TYPE_ISOCHRONOUS             0x01
#define USB_ENDPOINT_TYPE_BULK                    0x02
#define USB_ENDPOINT_TYPE_INTERRUPT               0x03
#define USB_ENDPOINT_DIRECTION_MASK               0x80
#define USB_ENDPOINT_DIRECTION_OUT(addr)          (!((addr) & USB_ENDPOINT_DIRECTION_MASK))
#define USB_ENDPOINT_DIRECTION_IN(addr)           ((addr) & USB_ENDPOINT_DIRECTION_MASK)
#define USB_REQUEST_GET_STATUS                    0x00
#define USB_REQUEST_CLEAR_FEATURE                 0x01
#define USB_REQUEST_SET_FEATURE                   0x03
#define USB_REQUEST_SET_ADDRESS                   0x05
#define USB_REQUEST_GET_DESCRIPTOR                0x06
#define USB_REQUEST_SET_DESCRIPTOR                0x07
#define USB_REQUEST_GET_CONFIGURATION             0x08
#define USB_REQUEST_SET_CONFIGURATION             0x09
#define USB_REQUEST_GET_INTERFACE                 0x0A
#define USB_REQUEST_SET_INTERFACE                 0x0B
#define USB_REQUEST_SYNC_FRAME                    0x0C
#define USB_FEATURE_ENDPOINT_STALL          0x0000
#define USB_FEATURE_REMOTE_WAKEUP           0x0001

/* The state of a socket. A hub answers with these bits (USB standard, chapter 11), and the chip has them in its registers HcRhPortStatus. The first five
   have the same places again in the half that says what has changed. The names are ours */
#define USB_PORT_CONNECTED                  0x0001
#define USB_PORT_ENABLED                    0x0002      /* it passes data */
#define USB_PORT_SUSPENDED                  0x0004
#define USB_PORT_OVER_CURRENT               0x0008
#define USB_PORT_RESET                      0x0010      /* being reset; as a change: the reset is over */
#define USB_PORT_LOW_SPEED                  0x0200      /* the device is a slow one (1.5 Mbit) */
typedef LONG USBD_STATUS;

/* How a request ended (URB_HEADER::Status). The two highest bits tell the kind: 0 done, 1 still under way, 2 the driver says no or gives up, 3 a transfer that the chip gave back
   with an error. 3 have also a request that was called off, and what isoch.cpp refuses */
#define USBD_SUCCESS(Status) ((USBD_STATUS)(Status) >= 0)

#define USBD_PENDING(Status) ((ULONG)(Status) >> 30 == 1)

#define USBD_ERROR(Status) ((USBD_STATUS)(Status) < 0)

#define USBD_HALTED(Status) ((ULONG)(Status) >> 30 == 3)

#define USBD_STATUS_SUCCESS                  ((USBD_STATUS)0x00000000L)
#define USBD_STATUS_PENDING                  ((USBD_STATUS)0x40000000L)
#define USBD_STATUS_HALTED                   ((USBD_STATUS)0xC0000000L)
#define USBD_STATUS_ERROR                    ((USBD_STATUS)0x80000000L)

/* A failed transfer. The lowest four bits are the "condition code" of the descriptor (OHCD_fProcessFailedTD). By the public OHCI standard the chip writes 1 to 9, 0xc and 0xd: wrong check sum, wrong bits,
   the wrong one of the two data packets, the device refuses, no answer, a wrong or unexpected mark at the front of a packet, too much or too little data, our memory too slow (0xc and 0xd).
   0xe and 0xf the driver writes: 0xe into each new descriptor (transfer.cpp), 0xf into one that is taken back (isr.cpp); so 0xf is USBD_STATUS_CANCELED below. No code of the chip: 0x10 and 0x30 */
#define USBD_STATUS_CRC                      ((USBD_STATUS)0xC0000001L)
#define USBD_STATUS_BTSTUFF                  ((USBD_STATUS)0xC0000002L)
#define USBD_STATUS_DATA_TOGGLE_MISMATCH     ((USBD_STATUS)0xC0000003L)
#define USBD_STATUS_STALL_PID                ((USBD_STATUS)0xC0000004L)
#define USBD_STATUS_DEV_NOT_RESPONDING       ((USBD_STATUS)0xC0000005L)
#define USBD_STATUS_PID_CHECK_FAILURE        ((USBD_STATUS)0xC0000006L)
#define USBD_STATUS_UNEXPECTED_PID           ((USBD_STATUS)0xC0000007L)
#define USBD_STATUS_DATA_OVERRUN             ((USBD_STATUS)0xC0000008L)
#define USBD_STATUS_DATA_UNDERRUN            ((USBD_STATUS)0xC0000009L)
#define USBD_STATUS_BUFFER_OVERRUN           ((USBD_STATUS)0xC000000CL)
#define USBD_STATUS_BUFFER_UNDERRUN          ((USBD_STATUS)0xC000000DL)
#define USBD_STATUS_NOT_ACCESSED             ((USBD_STATUS)0xC000000EL)
#define USBD_STATUS_FIFO                     ((USBD_STATUS)0xC0000010L)

#define USBD_STATUS_ENDPOINT_HALTED         ((USBD_STATUS)0xC0000030L)

/* What the driver itself says no to */
#define USBD_STATUS_NO_MEMORY                ((USBD_STATUS)0x80000100L)
#define USBD_STATUS_INVALID_URB_FUNCTION     ((USBD_STATUS)0x80000200L)
#define USBD_STATUS_INVALID_PARAMETER        ((USBD_STATUS)0x80000300L)
#define USBD_STATUS_UNSUPPORTED_DEVICE       ((USBD_STATUS)0x80000400L)
#define USBD_STATUS_TRANSFER_TOO_LONG        ((USBD_STATUS)0x80000500L)

#define USBD_STATUS_REQUEST_FAILED           ((USBD_STATUS)0x80000600L)

#define USBD_STATUS_NO_DEVICE                ((USBD_STATUS)0x80000700L)

/* what the endpoint would take of each frame is no longer free */
#define USBD_STATUS_NO_BANDWIDTH             ((USBD_STATUS)0x80000800L)
#define USBD_STATUS_INTERNAL_HC_ERROR        ((USBD_STATUS)0x80000900L)
#define USBD_STATUS_ERROR_SHORT_TRANSFER     ((USBD_STATUS)0x80000A00L)

/* For endpoints with a steady stream (isoch.cpp) */
#define USBD_STATUS_BAD_START_FRAME          ((USBD_STATUS)0xC0000B00L)
#define USBD_STATUS_ISOCH_REQUEST_FAILED     ((USBD_STATUS)0xC0000C00L)
#define USBD_STATUS_ISOCH_TOO_MANY_BUFFERS   ((USBD_STATUS)0xC0000D00L)
#define USBD_STATUS_ISOCH_ALREADY_STARTED    ((USBD_STATUS)0xC0000E00L)
#define USBD_STATUS_ISOCH_NOT_STARTED        ((USBD_STATUS)0xC0000F00L)
#define USBD_STATUS_ISOCH_ATTACH_MORE_BUFFERS ((USBD_STATUS)0xC0001000L)
#define USBD_STATUS_ISOCH_NOT_SUPPORTED      ((USBD_STATUS)0xC0002000L)
/* Called off: by HCD_CancelRequest, or because the endpoint is closed or all of its requests are taken back. The second: that is still being done */
#define USBD_STATUS_CANCELED                 ((USBD_STATUS)0xC000000FL)
#define USBD_STATUS_CANCELING                ((USBD_STATUS)0x40020000L)

/* No error: the device in the socket is a slow one (1.5 Mbit) */
#define USBD_STATUS_LOWSPEED                 ((USBD_STATUS)0x01000000L)

/* What a request asks for (URB_HEADER::Function). 0x80: not for the chip's driver as it stands. IUsbDevice::SubmitRequest gives the two for the default endpoint to functions of its own, which make
   a plain "open" or "close" of them. URB_FUNCTION_RESET_PORT has the bit too, but nothing here asks for it: neither SubmitRequest nor the chip's driver has a case for it.
   0x40: the answer may come later, and SubmitRequest waits for it if the caller gave no function to call */
#define URB_FUNCTION_USBD_PROCESSED                 0x80
#define URB_FUNCTION_ASYNCHRONOUS                   0x40
#define URB_FUNCTION_CONTROL_TRANSFER               (0x00 | URB_FUNCTION_ASYNCHRONOUS)
#define URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER     (0x01 | URB_FUNCTION_ASYNCHRONOUS)
#define URB_FUNCTION_OPEN_ENDPOINT                  0x02
#define URB_FUNCTION_CLOSE_ENDPOINT                 (0x03 | URB_FUNCTION_ASYNCHRONOUS)
#define URB_FUNCTION_GET_ENDPOINT_STATE             0x04
#define URB_FUNCTION_SET_ENDPOINT_STATE             0x05
#define URB_FUNCTION_ABORT_ENDPOINT                 (0x06 | URB_FUNCTION_ASYNCHRONOUS)
#define URB_FUNCTION_GET_FRAME_NUMBER               0x07
#define URB_FUNCTION_OPEN_DEFAULT_ENDPOINT          (URB_FUNCTION_USBD_PROCESSED | URB_FUNCTION_OPEN_ENDPOINT)
#define URB_FUNCTION_CLOSE_DEFAULT_ENDPOINT         (URB_FUNCTION_USBD_PROCESSED | URB_FUNCTION_CLOSE_ENDPOINT)
#define URB_FUNCTION_RESET_PORT                     (URB_FUNCTION_USBD_PROCESSED | 0x08)
#define URB_FUNCTION_ISOCH_OPEN_ENDPOINT            0x09
#define URB_FUNCTION_ISOCH_CLOSE_ENDPOINT           (0x0A | URB_FUNCTION_ASYNCHRONOUS)
#define URB_FUNCTION_ISOCH_ATTACH_BUFFER            0x0B
#define URB_FUNCTION_ISOCH_START_TRANSFER           0x0C
#define URB_FUNCTION_ISOCH_STOP_TRANSFER            0x0D

/* Which way the data go; the chip has the same numbers in its descriptors */
#define USB_TRANSFER_DIRECTION_OUT              0x01
#define USB_TRANSFER_DIRECTION_IN               0x02

/* The answer to URB_FUNCTION_GET_ENDPOINT_STATE (OHCD_fGetEndpointState) */
#define USB_ENDPOINT_STATE_HALTED                  0x01    /* the chip has stopped it after an error */
#define USB_ENDPOINT_STATE_TRANSFERS_QUEUED     0x02    /* it has requests that are not done yet */

/* What URB_FUNCTION_SET_ENDPOINT_STATE can be asked for (OHCD_fSetEndpointState). Bit 0 not set: a stopped endpoint goes on */
#define USB_ENDPOINT_STATE_CLEAR_HALT            0x00
#define USB_ENDPOINT_STATE_KEEP_HALT            0x01    /* it stays stopped */
#define USB_ENDPOINT_STATE_DATA_TOGGLE_RESET    0x04    /* the next packet is DATA0: the two kinds take turns, so that a lost one is noticed */
#define USB_ENDPOINT_STATE_DATA_TOGGLE_SET      0x08    /* the next packet is DATA1 */

/* How soon the chip tells the processor that a descriptor is done (InterruptDelay): at the end of the same frame, or up to so many frames later (1 to 6), or never */
#define USBD_DELAY_INTERRUPT_0_MS        0
#define USBD_DELAY_INTERRUPT_NONE        7

/* The most descriptors that the requests of one endpoint for reports may occupy at a time; a longer request is refused (transfer.cpp). The name is ours */
#define HCD_INTERRUPT_TD_QUOTA           3

typedef union _URB URB, *PURB;
typedef VOID (__stdcall *PURB_COMPLETE_PROC)(PURB Urb, PVOID Context);
/* How every request begins */
typedef struct _URB_HEADER {
    UCHAR Length;                               /* of the request; nothing here reads it */
    UCHAR Function;                             /* URB_FUNCTION_ */
    LONG Status;                                /* USBD_STATUS_ */
    void (__stdcall *CompleteProc)(URB *, PVOID);       /* called at the end, also after a failure. NULL: SubmitRequest waits for the end */
    PVOID CompleteContext;                      /* handed to CompleteProc */
} URB_HEADER;
/* What the chip's driver notes in a transfer */
typedef struct _URB_HCD_AREA {
    union { USHORT HcdTDCount; USHORT HcdOriginalLength; };     /* how many descriptors it takes; later, how many bytes were asked for */
    USHORT HcdUrbFlags;                         /* OHCD_URB_ */
    URB *HcdUrbLink;                            /* the next in the queue, or in the list of those that are being called off */
} URB_HCD_AREA;
/* A question to a device, with data in one of the two directions or without. EndpointHandle NULL: endpoint 0, the one for questions, which
   every device has */
typedef struct _URB_CONTROL_TRANSFER {
    URB_HEADER Hdr; PVOID EndpointHandle;
    ULONG TransferBufferLength;                 /* before: how many bytes; afterwards: how many of them were moved */
    PVOID TransferBuffer;
    UCHAR TransferDirection; UCHAR ShortTransferOK /* fewer bytes than asked for are no error */; UCHAR InterruptDelay; UCHAR Padding;
    URB_HCD_AREA Hca; USB_CONTROL_SETUP_PACKET SetupPacket;
} URB_CONTROL_TRANSFER, *PURB_CONTROL_TRANSFER;
/* The same without a question: data for an endpoint for bulk data, or for one for reports ("interrupt": the chip asks it at fixed times) */
typedef struct _URB_BULK_OR_INTERRUPT_TRANSFER {
    URB_HEADER Hdr; PVOID EndpointHandle; ULONG TransferBufferLength; PVOID TransferBuffer;
    UCHAR TransferDirection; UCHAR ShortTransferOK; UCHAR InterruptDelay; UCHAR Padding;
    URB_HCD_AREA Hca;
} URB_BULK_OR_INTERRUPT_TRANSFER, *PURB_BULK_OR_INTERRUPT_TRANSFER;
/* EndpointHandle is the answer. SubmitRequest fills in the device's address, its speed and DataToggleBits, where the device keeps for each of its endpoints
   which of the two kinds of packets comes next while the endpoint is closed (the upper 16 bits for those that send to us). Interval: the endpoint is asked
   at least once in so many frames */
typedef struct _URB_OPEN_ENDPOINT {
    URB_HEADER Hdr; PVOID EndpointHandle; UCHAR FunctionAddress; UCHAR EndpointAddress;
    UCHAR EndpointType; UCHAR Interval; ULONG *DataToggleBits; USHORT MaxPacketSize; UCHAR LowSpeed;
} URB_OPEN_ENDPOINT, *PURB_OPEN_ENDPOINT;
typedef struct _URB_CLOSE_ENDPOINT { URB_HEADER Hdr; PVOID EndpointHandle; URB *HcdNextClose; ULONG *DataToggleBits; } URB_CLOSE_ENDPOINT, *PURB_CLOSE_ENDPOINT;
typedef struct _URB_GET_SET_ENDPOINT_STATE { URB_HEADER Hdr; PVOID EndpointHandle; ULONG EndpointState; } URB_GET_SET_ENDPOINT_STATE, *PURB_GET_SET_ENDPOINT_STATE;
typedef struct _URB_ABORT_ENDPOINT { URB_HEADER Hdr; PVOID EndpointHandle; URB *HcdNextAbort; } URB_ABORT_ENDPOINT, *PURB_ABORT_ENDPOINT;
typedef struct _URB_RESET_PORT { URB_HEADER Hdr; UCHAR DeviceNode; UCHAR PortNumber; } URB_RESET_PORT, *PURB_RESET_PORT;
typedef struct _URB_GET_FRAME_NUMBER { URB_HEADER Hdr; UCHAR DeviceNode; ULONG FrameNumber; } URB_GET_FRAME_NUMBER, *PURB_GET_FRAME_NUMBER;
/* The requests for a steady stream of sound (isoch.cpp). FrameCount: a buffer lasts so many frames, eight at most; Pattern: how many bytes each of them
   gets. No source of this program makes such a request */
typedef struct _URB_ISOCH_OPEN_ENDPOINT { URB_HEADER Hdr; PVOID EndpointHandle; UCHAR FunctionAddress; UCHAR EndpointAddress; USHORT MaxPacketSize; USHORT Flags; USHORT Pad; } URB_ISOCH_OPEN_ENDPOINT, *PURB_ISOCH_OPEN_ENDPOINT;
typedef struct _URB_ISOCH_START_TRANSFER { URB_HEADER Hdr; PVOID EndpointHandle; ULONG FrameNumber; ULONG Flags; } URB_ISOCH_START_TRANSFER, *PURB_ISOCH_START_TRANSFER;
#define USBD_ISOCH_OPEN_LOOP        1       /* URB_ISOCH_OPEN_ENDPOINT::Flags: a finished buffer is queued again. Our name, as the next */
#define USBD_ISOCH_START_AT_ONCE    1       /* URB_ISOCH_START_TRANSFER::Flags: with the next frame; FrameNumber is not looked at */
typedef struct _URB_ISOCH_STOP_TRANSFER { URB_HEADER Hdr; PVOID EndpointHandle; } URB_ISOCH_STOP_TRANSFER, *PURB_ISOCH_STOP_TRANSFER;
typedef struct _USBD_ISOCH_PACKET_STATUS_WORD { USHORT BytesRead : 12; USHORT ConditionCode : 4; } USBD_ISOCH_PACKET_STATUS_WORD, *PUSBD_ISOCH_PACKET_STATUS_WORD;
typedef struct _USBD_ISOCH_TRANSFER_STATUS {
    USBD_STATUS Status; ULONG FrameCount; USBD_ISOCH_PACKET_STATUS_WORD PacketStatus[8];
} USBD_ISOCH_TRANSFER_STATUS, *PUSBD_ISOCH_TRANSFER_STATUS;
typedef VOID (__stdcall *PFNUSBD_ISOCH_TRANSFER_COMPLETE)(PUSBD_ISOCH_TRANSFER_STATUS Status, PVOID Context);
typedef struct _USBD_ISOCH_BUFFER_DESCRIPTOR { ULONG FrameCount; PVOID TransferBuffer; USHORT Pattern[8]; PFNUSBD_ISOCH_TRANSFER_COMPLETE TransferComplete; PVOID Context; } USBD_ISOCH_BUFFER_DESCRIPTOR, *PUSBD_ISOCH_BUFFER_DESCRIPTOR;
typedef struct _URB_ISOCH_ATTACH_BUFFER { URB_HEADER Hdr; PVOID EndpointHandle; UCHAR InterruptDelay; USBD_ISOCH_BUFFER_DESCRIPTOR *BufferDescriptor; } URB_ISOCH_ATTACH_BUFFER, *PURB_ISOCH_ATTACH_BUFFER;
union _URB {
    URB_HEADER Header;
    URB_CONTROL_TRANSFER ControlTransfer;
    URB_BULK_OR_INTERRUPT_TRANSFER BulkOrInterruptTransfer;
    URB_BULK_OR_INTERRUPT_TRANSFER CommonTransfer;
    URB_OPEN_ENDPOINT OpenEndpoint;
    URB_CLOSE_ENDPOINT CloseEndpoint;
    URB_GET_SET_ENDPOINT_STATE GetSetEndpointState;
    URB_ABORT_ENDPOINT AbortEndpoint;
    URB_RESET_PORT ResetPort;
    URB_GET_FRAME_NUMBER GetFrame;
    URB_ISOCH_ATTACH_BUFFER IsochAttachBuffer;
    URB_ISOCH_START_TRANSFER IsochStartTransfer;
    URB_ISOCH_STOP_TRANSFER IsochStopTransfer;
    URB_ISOCH_OPEN_ENDPOINT IsochOpenEndpoint;
    URB_CLOSE_ENDPOINT IsochCloseEndpoint;
};
typedef struct _URB_CLOSE_ENDPOINT URB_ISOCH_CLOSE_ENDPOINT, *PURB_ISOCH_CLOSE_ENDPOINT;

/* Each fills in one kind of request */
#define USB_BUILD_CONTROL_TRANSFER(\
                        _UrbControlTransfer_,\
                        _EndpointHandle_,\
                        _TransferBuffer_,\
                        _TransferBufferLength_,\
                        _TransferDirection_,\
                        _CompleteProc_,\
                        _CompleteContext_,\
                        _ShortTransferOK_,\
                        _bmRequestType_,\
                        _bRequest_,\
                        _wValue_,\
                        _wIndex_,\
                        _wLength_\
    )\
    {\
        (_UrbControlTransfer_)->Hdr.Length                  =   sizeof(URB_CONTROL_TRANSFER);\
        (_UrbControlTransfer_)->Hdr.Function                =   URB_FUNCTION_CONTROL_TRANSFER;\
        (_UrbControlTransfer_)->Hdr.CompleteProc            =   (_CompleteProc_);\
        (_UrbControlTransfer_)->Hdr.CompleteContext         =   (_CompleteContext_);\
        (_UrbControlTransfer_)->EndpointHandle              =   (_EndpointHandle_);\
        (_UrbControlTransfer_)->TransferBuffer              =   (_TransferBuffer_);\
        (_UrbControlTransfer_)->TransferBufferLength        =   (_TransferBufferLength_);\
        (_UrbControlTransfer_)->TransferDirection           =   (_TransferDirection_);\
        (_UrbControlTransfer_)->ShortTransferOK             =   (_ShortTransferOK_);\
        (_UrbControlTransfer_)->InterruptDelay              =   USBD_DELAY_INTERRUPT_0_MS;\
        (_UrbControlTransfer_)->SetupPacket.bmRequestType   =   (_bmRequestType_);\
        (_UrbControlTransfer_)->SetupPacket.bRequest        =   (_bRequest_);\
        (_UrbControlTransfer_)->SetupPacket.wValue          =   (_wValue_);\
        (_UrbControlTransfer_)->SetupPacket.wIndex          =   (_wIndex_);\
        (_UrbControlTransfer_)->SetupPacket.wLength         =   (_wLength_);\
    }

#define USB_BUILD_BULK_OR_INTERRUPT_TRANSFER(\
                        _UrbBulkOrInterruptTransfer_,\
                        _EndpointHandle_,\
                        _TransferBuffer_,\
                        _TransferBufferLength_,\
                        _TransferDirection_,\
                        _CompleteProc_,\
                        _CompleteContext_,\
                        _ShortTransferOK_\
    )\
    {\
        (_UrbBulkOrInterruptTransfer_)->Hdr.Length          =   sizeof(URB_BULK_OR_INTERRUPT_TRANSFER);\
        (_UrbBulkOrInterruptTransfer_)->Hdr.Function        =   URB_FUNCTION_BULK_OR_INTERRUPT_TRANSFER;\
        (_UrbBulkOrInterruptTransfer_)->Hdr.CompleteProc    =   (_CompleteProc_);\
        (_UrbBulkOrInterruptTransfer_)->Hdr.CompleteContext =   (_CompleteContext_);\
        (_UrbBulkOrInterruptTransfer_)->EndpointHandle      =   (_EndpointHandle_);\
        (_UrbBulkOrInterruptTransfer_)->TransferBuffer      =   (_TransferBuffer_);\
        (_UrbBulkOrInterruptTransfer_)->TransferBufferLength=   (_TransferBufferLength_);\
        (_UrbBulkOrInterruptTransfer_)->TransferDirection   =   (_TransferDirection_);\
        (_UrbBulkOrInterruptTransfer_)->ShortTransferOK     =   (_ShortTransferOK_);\
        (_UrbBulkOrInterruptTransfer_)->InterruptDelay      =   USBD_DELAY_INTERRUPT_0_MS;\
    }

#define USB_BUILD_OPEN_ENDPOINT(\
                        _UrbOpenEndpoint_,\
                        _EndpointAddress_,\
                        _EndpointType_,\
                        _MaxPacketSize_,\
                        _Interval_\
    )\
    {\
        (_UrbOpenEndpoint_)->Hdr.Length         =   sizeof(URB_OPEN_ENDPOINT);\
        (_UrbOpenEndpoint_)->Hdr.Function       =   URB_FUNCTION_OPEN_ENDPOINT;\
        (_UrbOpenEndpoint_)->Hdr.CompleteProc   =   NULL;\
        (_UrbOpenEndpoint_)->EndpointAddress    =   (_EndpointAddress_);\
        (_UrbOpenEndpoint_)->EndpointType       =   (_EndpointType_);\
        (_UrbOpenEndpoint_)->Interval           =   (_Interval_);\
        (_UrbOpenEndpoint_)->MaxPacketSize      =   (_MaxPacketSize_);\
    }

#define USB_BUILD_CLOSE_ENDPOINT(\
                        _UrbCloseEndpoint_,\
                        _EndpointHandle_,\
                        _CompleteProc_,\
                        _CompleteContext_\
    )\
    {\
        (_UrbCloseEndpoint_)->Hdr.Length        =   sizeof(URB_CLOSE_ENDPOINT);\
        (_UrbCloseEndpoint_)->Hdr.Function      =   URB_FUNCTION_CLOSE_ENDPOINT;\
        (_UrbCloseEndpoint_)->Hdr.CompleteProc  =   (_CompleteProc_);\
        (_UrbCloseEndpoint_)->Hdr.CompleteContext = (_CompleteContext_);\
        (_UrbCloseEndpoint_)->EndpointHandle    =   (_EndpointHandle_);\
    }

#define USB_BUILD_OPEN_DEFAULT_ENDPOINT(\
                            _UrbOpenEndpoint_\
    )\
    {\
        (_UrbOpenEndpoint_)->Hdr.Length         =   sizeof(URB_OPEN_ENDPOINT);\
        (_UrbOpenEndpoint_)->Hdr.Function       =   URB_FUNCTION_OPEN_DEFAULT_ENDPOINT;\
        (_UrbOpenEndpoint_)->Hdr.CompleteProc   =   NULL;\
    }

#define USB_BUILD_CLOSE_DEFAULT_ENDPOINT(_UrbCloseEndpoint_, _CompleteProc_, _CompleteContext_)\
    {\
        (_UrbCloseEndpoint_)->Hdr.Length        =   sizeof(URB_CLOSE_ENDPOINT);\
        (_UrbCloseEndpoint_)->Hdr.Function      =   URB_FUNCTION_CLOSE_DEFAULT_ENDPOINT;\
        (_UrbCloseEndpoint_)->Hdr.CompleteProc  =   (_CompleteProc_);\
        (_UrbCloseEndpoint_)->Hdr.CompleteContext = (_CompleteContext_);\
    }

#define USB_BUILD_SET_ENDPOINT_STATE(_UrbGetSetEndpointState_, _EndpointHandle_, _StateFlags_)\
{\
    (_UrbGetSetEndpointState_)->Hdr.Length          =   sizeof(URB_GET_SET_ENDPOINT_STATE);\
    (_UrbGetSetEndpointState_)->Hdr.Function        =   URB_FUNCTION_SET_ENDPOINT_STATE;\
    (_UrbGetSetEndpointState_)->Hdr.CompleteProc    =   NULL;\
    (_UrbGetSetEndpointState_)->EndpointHandle      =   (_EndpointHandle_);\
    (_UrbGetSetEndpointState_)->EndpointState       =   (_StateFlags_);\
}

/* And these a control transfer with one of the requests that every device knows */
#define USB_BUILD_CLEAR_FEATURE(\
                _UrbControlTransfer_,\
                _Recipient_,\
                _FeatureSelect_,\
                _Index_,\
                _CompleteProc_,\
                _CompleteContext_\
                )\
{\
    (_UrbControlTransfer_)->Hdr.Length                  = sizeof(URB_CONTROL_TRANSFER);\
    (_UrbControlTransfer_)->Hdr.Function                = URB_FUNCTION_CONTROL_TRANSFER;\
    (_UrbControlTransfer_)->Hdr.CompleteProc            = (_CompleteProc_);\
    (_UrbControlTransfer_)->Hdr.CompleteContext         = (_CompleteContext_);\
    (_UrbControlTransfer_)->EndpointHandle              = NULL;\
    (_UrbControlTransfer_)->TransferBuffer              = NULL;\
    (_UrbControlTransfer_)->TransferBufferLength        = 0;\
    (_UrbControlTransfer_)->TransferDirection           = 0;\
    (_UrbControlTransfer_)->ShortTransferOK             = 0;\
    (_UrbControlTransfer_)->InterruptDelay              = USBD_DELAY_INTERRUPT_0_MS;\
    (_UrbControlTransfer_)->SetupPacket.bmRequestType   = (_Recipient_);\
    (_UrbControlTransfer_)->SetupPacket.bRequest        = USB_REQUEST_CLEAR_FEATURE;\
    (_UrbControlTransfer_)->SetupPacket.wValue          = (_FeatureSelect_);\
    (_UrbControlTransfer_)->SetupPacket.wIndex          = (_Index_);\
    (_UrbControlTransfer_)->SetupPacket.wLength         = 0;\
}

#define USB_BUILD_SET_CONFIGURATION(\
                _UrbControlTransfer_,\
                _Configuration_,\
                _CompleteProc_,\
                _CompleteContext_\
                )\
{\
    (_UrbControlTransfer_)->Hdr.Length                  = sizeof(URB_CONTROL_TRANSFER);\
    (_UrbControlTransfer_)->Hdr.Function                = URB_FUNCTION_CONTROL_TRANSFER;\
    (_UrbControlTransfer_)->Hdr.CompleteProc            = (_CompleteProc_);\
    (_UrbControlTransfer_)->Hdr.CompleteContext         = (_CompleteContext_);\
    (_UrbControlTransfer_)->EndpointHandle              = NULL;\
    (_UrbControlTransfer_)->TransferBuffer              = 0;\
    (_UrbControlTransfer_)->TransferBufferLength        = 0;\
    (_UrbControlTransfer_)->TransferDirection           = 0;\
    (_UrbControlTransfer_)->ShortTransferOK             = 0;\
    (_UrbControlTransfer_)->InterruptDelay              = USBD_DELAY_INTERRUPT_0_MS;\
    (_UrbControlTransfer_)->SetupPacket.bmRequestType   = USB_HOST_TO_DEVICE;\
    (_UrbControlTransfer_)->SetupPacket.bRequest        = USB_REQUEST_SET_CONFIGURATION;\
    (_UrbControlTransfer_)->SetupPacket.wValue          = (_Configuration_);\
    (_UrbControlTransfer_)->SetupPacket.wIndex          = 0;\
    (_UrbControlTransfer_)->SetupPacket.wLength         = 0;\
}

/* The first byte of a control transfer (bmRequestType), put together from three parts. Which way the data go: */
#define USB_HOST_TO_DEVICE              0x00
#define USB_DEVICE_TO_HOST              0x80
/* who has laid down what the request means: the standard, the class of the device, its maker */
#define USB_STANDARD_COMMAND            0x00
#define USB_CLASS_COMMAND               0x20
#define USB_VENDOR_COMMAND              0x40
/* and for whom it is: the device, a part of it, an endpoint, or something else (a socket of a hub) */
#define USB_COMMAND_TO_DEVICE           0x00
#define USB_COMMAND_TO_INTERFACE        0x01
#define USB_COMMAND_TO_ENDPOINT         0x02
#define USB_COMMAND_TO_OTHER            0x03

/* What the devices of a class driver need at one kind of socket, all numbers for one device but MaxDevices. The driver hands it to
   IUsbInit::RegisterResources at the start; no memory is taken later on */
typedef struct _USB_RESOURCE_REQUIREMENTS {
    UCHAR ConnectorType; UCHAR MaxDevices; UCHAR MaxCompositeInterfaces; UCHAR MaxControlEndpoints;
    UCHAR MaxBulkEndpoints; UCHAR MaxInterruptEndpoints; UCHAR MaxControlTDperTransfer;
    UCHAR MaxBulkTDperTransfer; UCHAR MaxIsochEndpoints; UCHAR MaxIsochMaxBuffers;
} USB_RESOURCE_REQUIREMENTS;
/* ConnectorType: a socket of the console, or one of the two slots of a controller. The names are ours */
#define USB_CONNECTOR_DIRECT        0
#define USB_CONNECTOR_TOP_SLOT      1
#define USB_CONNECTOR_BOTTOM_SLOT   2
/* The sum of it for the chip's driver (IUsbInit makes it, OHCD_fPoolInit takes the memory and raises the quotas). A "quota" is how many descriptors all
   control or all bulk requests together may occupy at a time */
typedef struct _HCD_RESOURCE_REQUIREMENTS {
    ULONG EndpointCount; ULONG IsochEndpointCount; ULONG TDCount;
    UCHAR ControlTDQuota; UCHAR BulkTDQuota; UCHAR IsochMaxBuffers;
} HCD_RESOURCE_REQUIREMENTS;

class IUsbDevice;
class IUsbInit;
/* A class driver. USBD_Init calls Init once; AddDevice gets each new device of the class and must answer with IUsbDevice::AddComplete, now or later;
   RemoveDevice must answer with RemoveComplete in the same way.
   DeviceTypes: the kinds of devices that the game can ask for; IUsbDevice::m_ClassSpecificType is an index into it */
typedef struct _USB_CLASS_DRIVER_DESCRIPTION {
    PNP_CLASS_ID ClassId;
    void (__stdcall *Init)(IUsbInit *);
    void (__stdcall *AddDevice)(IUsbDevice *);
    void (__stdcall *RemoveDevice)(IUsbDevice *);
    ULONG DeviceTypeCount;
    XPP_DEVICE_TYPE **DeviceTypes;
} USB_CLASS_DRIVER_DESCRIPTION;
/* One USB chip. AddressList has a bit for each USB address (1 to 127), set while a device has it. HcdExtension is where the data of the chip's driver begin
   (OHCD_DEVICE_EXTENSION); that driver knows only this part */
typedef struct _USBD_HOST_CONTROLLER {
    ULONG ControllerNumber; IUsbDevice *RootHub; ULONG AddressList[4]; ULONG HcdExtension[1];
} USBD_HOST_CONTROLLER;
#define USBD_HostControllerFromHCDExtension(_HcdExtension_) \
    CONTAINING_RECORD(_HcdExtension_, USBD_HOST_CONTROLLER, HcdExtension)

/* IUsbDevice::m_Type */
#define UDN_TYPE_ROOT_HUB               0       /* the sockets of the chip itself */
#define UDN_TYPE_HUB                    1
#define UDN_TYPE_FUNCTION               2       /* a device that names its class for the whole */
#define UDN_TYPE_INTERFACE_FUNCTION     3       /* one that names it for its part, and has one part or is treated as if */
#define UDN_TYPE_COMPOSITE_FUNCTION     4       /* one of several parts; each part is a child of it, and it has no class driver itself */
#define UDN_TYPE_INTERFACE              5       /* such a part */
#define UDN_TYPE_ENUMERATING            0xFD    /* the driver is getting to know it */
#define UDN_TYPE_PENDING_ENUM           0xFE    /* it waits for its turn */
#define UDN_TYPE_UNUSED                 0xFF
/* m_Parent, m_FirstChild and m_Sibling index g_DeviceTree.m_Devices */
#define UDN_INVALID_NODE_INDEX          0x80
/* the top bit of m_PortNumber */
#define UDN_LOWSPEED_PORT               0x80
#define UDN_PORT_NUMBER                 0x7F    /* the rest of it, the number of the socket. The name is ours */
/* m_ExternalPort of a device behind no port of the console */
#define UDN_NO_EXTERNAL_PORT            0x20
#define UDN_BOTTOM_SLOT                 0x10    /* added to the socket's number (0 to 3) for the lower slot of a controller. Our name, as the next two */
#define UDN_NO_CLASS_SPECIFIC_TYPE      0xFF    /* m_ClassSpecificType: the class driver has not said which kind it is */
#define USBD_ENUM_RETRIES               5       /* a device that cannot be got to know is tried so many times more */

/* CDeviceTree::m_EnumStage: how far the enumeration of the current device got.
   The stages ahead of a timer wait have the top bit set. Nothing in this program reads m_EnumStage. */
#define USBD_ENUM_STAGE_0               0
#define USBD_ENUM_STAGE_1               1
#define USBD_ENUM_STAGE_2               2
#define USBD_ENUM_STAGE_3               3
#define USBD_ENUM_STAGE_4               4
#define USBD_ENUM_STAGE_5               5
#define USBD_ENUM_STAGE_6               6
#define USBD_ENUM_STAGE_ADD_COMPLETE    7
#define USBD_ENUM_STAGE_ABORT           8
#define USBD_ENUM_STAGE_DISABLE_COMPLETE 9
#define USBD_ENUM_STAGE_ABORT2          10
#define USBD_ENUM_STAGE_PRE0            0x80
#define USBD_ENUM_STAGE_PRE1            0x81
#define USBD_ENUM_STAGE_PRE4            0x84

/* CDeviceTree::m_TimerReason: what the enumeration timer does when it fires. */
#define USBD_TIMER_REASON_STAGE0            0
#define USBD_TIMER_REASON_WATCHDOG          1
#define USBD_TIMER_REASON_CONTINUE_STAGE1   2
#define USBD_TIMER_REASON_CONTINUE_STAGE4   3

/* If this is set, the driver makes room for eight hubs more. Nothing in this program sets it. This name and the next are ours */
extern UCHAR USBD_fMoreHubs;
#define USBD_MORE_HUBS 8

/* Memory for the driver, first out of a page that the kernel left over, then out of the kernel's pool. The names of the function and of the three tags are ours */
extern "C" PVOID __stdcall USBD_AllocatePool(ULONG NumberOfBytes, ULONG Tag);
#define USBD_TAG 'DBSU'
#define USBHUB_TAG 'HBSU'
#define XID_TAG '_DIX'

/* Lives only while USBD_Init runs, and collects what the class drivers need */
class IUsbInit {
public:
    ULONG GetMaxDeviceTypeCount(XPP_DEVICE_TYPE *XppDeviceType);
    void RegisterResources(USB_RESOURCE_REQUIREMENTS *pResourceRequirements);
    int UseDefaultCount();
    IUsbInit(ULONG NumDeviceTypes, XDEVICE_PREALLOC_TYPE *DeviceTypes);
    void Process();
    UCHAR GetNodeCount() { return m_NodeCount; }
    UCHAR GetMaxCompositeInterfaces() { return m_MaxCompositeInterfaces; }
    HCD_RESOURCE_REQUIREMENTS *GetHcdResourcePtr() { return &m_HcdResources; }
private:
    /* For each kind of socket the needs of the four devices that need most, the largest first; for each number on its own (RegisterResources). The fifth
       place only takes what falls out at the end */
    USB_RESOURCE_REQUIREMENTS m_Direct[5];
    USB_RESOURCE_REQUIREMENTS m_TopSlots[5];
    USB_RESOURCE_REQUIREMENTS m_BottomSlots[5];
    ULONG m_NumDeviceTypes;
    XDEVICE_PREALLOC_TYPE *m_pDeviceTypes;
    UCHAR m_NodeCount;
    UCHAR m_MaxCompositeInterfaces;
    HCD_RESOURCE_REQUIREMENTS m_HcdResources;
};

/* A device, or a part of one, as a node of the tree. A class driver gets a pointer to it and talks to the device through it */
class IUsbDevice {
public:
    LONG SubmitRequest(URB *Urb);
    LONG CancelRequest(URB *Urb);
    UCHAR IsHardwareConnected() const;
    void *GetExtension() const;
    void *SetExtension(void *Extension);
    UCHAR GetInterfaceNumber() const;
    void SetClassSpecificType(UCHAR ClassSpecificType);
    ULONG GetPort() const;
    void AddComplete(LONG status);
    void RemoveComplete();
    void DeviceNotResponding();
    const USB_DEVICE_DESCRIPTOR8 *GetDeviceDescriptor() const;
    const USB_CONFIGURATION_DESCRIPTOR *GetConfigurationDescriptor() const;
    const USB_INTERFACE_DESCRIPTOR *GetInterfaceDescriptor() const;
    const USB_ENDPOINT_DESCRIPTOR *GetEndpointDescriptor(UCHAR EndpointType, UCHAR InDirection, UCHAR Index) const;
    void DeviceConnected(UCHAR PortNumber, UCHAR RetryCount);
    void DeviceDisconnected(UCHAR PortNumber);
    void ResetComplete(LONG status, PVOID Context);
    void DisableComplete(LONG status, PVOID Context);
    static ULONG __stdcall Win32FromUsbdStatus(LONG UsbdStatus);
    static LONG __stdcall NtStatusFromUsbdStatus(LONG UsbdStatus);
    IUsbDevice();
    UCHAR GetIndex() const;
    UCHAR GetLowSpeed() const;
    UCHAR GetHubPort() const;
    IUsbDevice *GetParent() const;
    IUsbDevice *GetFirstChild() const;
    IUsbDevice *GetSibling() const;
    IUsbDevice *FindChild(UCHAR PortNumber) const;
    void InsertChild(IUsbDevice *child);
    UCHAR RemoveChild(IUsbDevice *child);
    UCHAR IsEnumTime() const;
    PNP_CLASS_ID GetClassId() const;
    void SetExternalPort();
    void SetExternalPortWithHub(IUsbDevice **pParentArray, unsigned int DeviceIndex);
    void SetExternalPortWithoutHub(IUsbDevice **pParentArray, unsigned int DeviceIndex);
    LONG OpenDefaultEndpoint(URB *Urb);
    LONG CloseDefaultEndpoint(URB *Urb);

    UCHAR m_Type;                                       /* UDN_TYPE_ */
    union { UCHAR m_Parent; UCHAR m_NextFree; };        /* m_NextFree while the node is unused */
    union { UCHAR m_FirstChild; UCHAR m_bInterfaceNumber; };    /* the number of the part for the types INTERFACE and INTERFACE_FUNCTION, which have no children */
    UCHAR m_Sibling;
    UCHAR m_PortNumber;                                 /* the parent's socket, from 1 on, with UDN_LOWSPEED_PORT; for a part of a device: which part */
    union { UCHAR m_Address; UCHAR m_RetryCount; };     /* its USB address, 0 before it has one; while it waits for its turn, how many more tries it has */
    UCHAR m_MaxPacket0;                                 /* the largest packet of endpoint 0 */
    UCHAR m_ClassSpecificType;                          /* index into the class driver's DeviceTypes */
    PVOID m_DefaultEndpoint;                            /* endpoint 0, while it is open; the parts of a device share it */
    USBD_HOST_CONTROLLER *m_HostController;
    union { USB_CLASS_DRIVER_DESCRIPTION *m_ClassDriver; IUsbDevice *m_NextPending; };
    LONG m_ExternalPort;                                /* the socket at the front, 0 to 3, with UDN_BOTTOM_SLOT for a lower slot; or UDN_NO_EXTERNAL_PORT */
    union {
        LARGE_INTEGER m_EarliestEnumTime;               /* while it waits for its turn: not before this time */
        struct { ULONG m_DataToggleBits; PVOID m_ClassDriverExtension; };       /* see URB_OPEN_ENDPOINT; what the class driver keeps for the device */
    };
};

/* All nodes, and the one device that the driver is getting to know. The devices take turns, because each new one listens to the same address (0) */
class CDeviceTree {
public:
    void Init(ULONG NodeCount, ULONG MaxCompositeInterfaces);
    IUsbDevice *AllocDevice();
    void FreeDevice(IUsbDevice *Device);

    UCHAR m_InProgress;                                 /* a device is being got to know (m_CurrentEnum) */
    UCHAR m_DeviceRemoved;                              /* it was pulled out meanwhile; the next step sees this and gives up */
    UCHAR m_RetryCount;                                 /* how many more tries it has */
    UCHAR m_EnumStage;
    URB m_EnumUrb;                                      /* the request for each step, one after the other */
    KDPC m_EnumDpc;
    KTIMER m_EnumTimer;                                 /* one timer for pauses between the steps and for answers that do not come (m_TimerReason) */
    UCHAR m_TimerReason;
    UCHAR m_FirstFree;
    UCHAR m_NodeCount;
    UCHAR m_MaxCompositeInterfaces;
    IUsbDevice *m_FirstPendingEnum;
    IUsbDevice *m_CurrentEnum;
    USB_DEVICE_DESCRIPTOR8 m_DeviceDescriptor;
    UCHAR m_ConfigurationDescriptorBuffer[80];          /* a device with a longer description is not taken */
    USB_INTERFACE_DESCRIPTOR *m_InterfaceDescriptor;    /* in the buffer: the part that is looked at */
    IUsbDevice *m_Devices;
    ULONG m_BusyHubCount;                               /* +e4, our name: how many hubs still have ports to look at. The driver for hubs keeps the count; nothing in this program reads it */
};
extern CDeviceTree g_DeviceTree;

/* In the header, so every file that calls them has a copy; in the program stand those of usbdev.cpp, in front of its other functions. */
inline IUsbDevice *IUsbDevice::GetParent() const { return m_Parent != UDN_INVALID_NODE_INDEX ? &g_DeviceTree.m_Devices[m_Parent] : NULL; }
inline IUsbDevice *IUsbDevice::GetFirstChild() const { return m_FirstChild != UDN_INVALID_NODE_INDEX ? &g_DeviceTree.m_Devices[m_FirstChild] : NULL; }
inline IUsbDevice *IUsbDevice::GetSibling() const { return m_Sibling != UDN_INVALID_NODE_INDEX ? &g_DeviceTree.m_Devices[m_Sibling] : NULL; }

#endif
