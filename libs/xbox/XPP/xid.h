/* The driver of the controllers and of the remote control. Two structures carry it: an XID_DEVICE_NODE for
   each device that is plugged in, and an XID_OPEN_DEVICE for each one that the game has opened; that is the handle which XInputOpen returns. What the kinds
   of devices have in particular stands in one XID_TYPE_INFORMATION each (xidtypes.cpp).
   (The reference: Usb/xid.h, with layouts from the records in Microsoft's debug library as it says; its version has a table of three kinds and an index
   where this one has a pointer to the kind.) */
#ifndef XID_H
#define XID_H
#include "usb.h"

/* How the game wants a device asked. fAutoPoll: always go on asking; bInputInterval: about every so many milliseconds. fInterruptOut: send to it through an
   endpoint of its own, if it has one, asked every bOutputInterval milliseconds */
typedef struct _XINPUT_POLLING_PARAMETERS {
    UCHAR fAutoPoll : 1; UCHAR fInterruptOut : 1; UCHAR ReservedMBZ1 : 6; UCHAR bInputInterval; UCHAR bOutputInterval; UCHAR ReservedMBZ2;
} XINPUT_POLLING_PARAMETERS, *PXINPUT_POLLING_PARAMETERS;
typedef struct _XINPUT_GAMEPAD {
    USHORT wButtons; UCHAR bAnalogButtons[8]; short sThumbLX; short sThumbLY; short sThumbRX; short sThumbRY;
} XINPUT_GAMEPAD;
typedef struct _XINPUT_RUMBLE { USHORT wLeftMotorSpeed; USHORT wRightMotorSpeed; } XINPUT_RUMBLE;
#pragma pack(push, 1)
/* In and Out as the device answers when it is asked what it can do. Reserved is only there so that In has room for the header in front of it
   (XInputGetCapabilities) */
typedef struct _XINPUT_CAPABILITIES {
    UCHAR SubType; USHORT Reserved; XINPUT_GAMEPAD In; XINPUT_RUMBLE Out;
} XINPUT_CAPABILITIES;
#pragma pack(pop)
typedef struct _XINPUT_STATE { ULONG dwPacketNumber; XINPUT_GAMEPAD Gamepad; } XINPUT_STATE;

#pragma pack(push, 1)
/* A kind of report: how many bytes it has without its header, and what the game sees before the first one has come */
typedef struct _XID_REPORT_TYPE_INFO { UCHAR bCurrentSize; PVOID pDefaultValues; } XID_REPORT_TYPE_INFO;
#pragma pack(pop)
typedef struct _XID_OPEN_DEVICE XID_OPEN_DEVICE, *PXID_OPEN_DEVICE;
typedef struct _XID_TYPE_INFORMATION {
    UCHAR XidType;                                      /* what the device itself says that it is: XID_TYPE_GAMEPAD and so on */
    UCHAR bRemainingHandles;                            /* how many more the game may open */
    XPP_DEVICE_TYPE *XppType;
    XID_REPORT_TYPE_INFO *pInputReportInfoList;
    XID_REPORT_TYPE_INFO *pOutputReportInfoList;
    XINPUT_POLLING_PARAMETERS *DefaultPollingParameters;
    void (*pfnInit)(void);                              /* +14 */
    BOOL (__fastcall *pfnOpen)(XID_OPEN_DEVICE *);      /* +18, both tables here have 0 in these three; the names are ours */
    void (__fastcall *pfnClose)(XID_OPEN_DEVICE *);
    void (__fastcall *pfnRemove)(XID_OPEN_DEVICE *);
    void (__fastcall *pfnProcessNewData)(XID_OPEN_DEVICE *);        /* a report lies in ReportForUrb: puts it into Report */
    ULONG ulFlags;                                      /* +28 */
} XID_TYPE_INFORMATION;

/* ulFlags. The names are ours */
#define XID_TYPE_NO_CAPABILITIES    0x01                /* XInputGetCapabilities refuses */
#define XID_TYPE_RAW_OUTPUT         0x02                /* what is sent to the device begins behind the two bytes of the header */
#define XID_TYPE_TOP_SLOT           0x04                /* it goes into a slot of a controller; without this and the next: into a socket of the console */
#define XID_TYPE_BOTTOM_SLOT        0x08
#define XID_TYPE_NO_GET_STATE       0x10                /* XInputGetState refuses */
#define XID_TYPE_NO_SET_STATE       0x20                /* XInputSetState refuses */
#define XID_TYPE_NO_FIRST_REPORT    0x40                /* a device that is opened is not asked for its state at once */

/* The kinds of devices, one pointer for each, collected by the linker between these two marks */
extern "C" XID_TYPE_INFORMATION *g_DeviceTypeInfoTableBegin;
extern "C" XID_TYPE_INFORMATION *g_DeviceTypeInfoTableEnd;
XID_TYPE_INFORMATION *__fastcall GetTypeInformation(XPP_DEVICE_TYPE *XppType);
XID_TYPE_INFORMATION *__fastcall GetTypeInformation(UCHAR XidType, UCHAR *TypeIndex);

#pragma pack(push, 1)
typedef struct _XID_DEVICE_NODE {
    IUsbDevice *Device;
    UCHAR InUse : 1;
    UCHAR PendingRemove : 1;                            /* it was pulled out */
    UCHAR Opened : 1;                                   /* set to 0 and never read */
    UCHAR Ready : 1;                                    /* its kind is known, and the game may open it */
    UCHAR ErrorCount : 4 /* ours */;                    /* reports in a row that failed */
    UCHAR InterfaceNumber; UCHAR MaxPacketIn; UCHAR MaxPacketOut; UCHAR EndpointAddressIn;
    UCHAR EndpointAddressOut;                           /* 0: it has none */
    UCHAR TypeIndex;                                    /* its kind as an index into DeviceTypes of the class description */
    UCHAR SubType; UCHAR bMaxInputReportSize;
    UCHAR bMaxOutputReportSize;                         /* 0: nothing can be sent to it. Both with the two bytes of the header */
    XID_TYPE_INFORMATION *TypeInformation;              /* +e */
    XID_OPEN_DEVICE *OpenDevice;                        /* NULL if the game has not opened it */
} XID_DEVICE_NODE, *PXID_DEVICE_NODE;
#pragma pack(pop)
#pragma pack(push, 1)
struct _XID_OPEN_DEVICE {
    XID_DEVICE_NODE *XidNode;                           /* NULL once the device is gone; the game may still hold the handle */
    LONG OutstandingPoll;                               /* only ever set to 0 */
    ULONG PacketNumber;                                 /* counts the reports */
    PVOID InterruptInEndpointHandle;
    PVOID InterruptOutEndpointHandle;
    UCHAR Report[30];                                   /* the last report without its header, as the game gets it */
    UCHAR ReportForUrb[32];                             /* where the device's next report is written, with the header */
    URB Urb;
    URB_CLOSE_ENDPOINT CloseUrb;                        /* apart from Urb, which can still be under way when the closing begins */
    KEVENT *CloseEvent;                                 /* XID_fCloseDevice waits for it */
    UCHAR ClosePending : 1;                             /* the game closes it */
    UCHAR ControlEndpointOpen : 1;
    UCHAR EndpointsPendingClose : 1;                    /* the closing has begun, for the game or because the device is gone */
    UCHAR AutoPoll : 1;
    UCHAR NewData : 1 /* ours */;                       /* a report has come since the last XInputGetState; nothing in this program asks for it */
    UCHAR Pad : 3;
    XID_TYPE_INFORMATION *TypeInformation;              /* +a3 */
    XID_OPEN_DEVICE *NextOpenDevice;                    /* in the list of the free ones */
};
#pragma pack(pop)

typedef struct _XID_KEYBOARD_SERVICES {
    void (__stdcall *pfnOpen)(PVOID); void (__stdcall *pfnClose)(PVOID); void (__stdcall *pfnRemove)(PVOID);
    void (__stdcall *pfnNewData)(PVOID, PVOID);
} XID_KEYBOARD_SERVICES;
extern XID_KEYBOARD_SERVICES *XID_pKeyboardServices;
/* What a device of the Xbox says of itself as a controller. The layout is read off XID_EnumComplete */
typedef struct _XID_DESCRIPTOR {
    UCHAR bLength; UCHAR bDescriptorType; USHORT bcdXid; UCHAR bType; UCHAR bSubType; UCHAR bMaxInputReportSize; UCHAR bMaxOutputReportSize; USHORT Reserved[4];
} XID_DESCRIPTOR;
typedef struct _XID_GLOBALS {
    USHORT DeviceNodeCount; USHORT DeviceNodeInUseCount; XID_DEVICE_NODE *DeviceNodes; XID_OPEN_DEVICE *DeviceHandles;
    union { XID_DESCRIPTOR EnumXidDescriptor; UCHAR EnumDeviceDescriptor[18]; };
    URB EnumUrb; UCHAR EnumNode; KTIMER EnumWatchdogTimer; KDPC EnumWatchdogTimerDpc;
} XID_GLOBALS;
extern XID_GLOBALS XID_Globals;

#define XID_DEVTYPE_GAMEPAD 0
#define XID_DEVTYPE_KEYBOARD 1
#define XID_DEVTYPE_IRREMOTE 2

/* XidType. 2 and 4 are given here to keyboards and mice that are made for a PC. This program has neither kind, so those are refused (the names are ours) */
#define XID_TYPE_GAMEPAD 1
#define XID_TYPE_KEYBOARD 2
#define XID_TYPE_IRREMOTE 3
#define XID_TYPE_MOUSE 4
#define XID_KEYBOARD_INPUT_SIZE 8
#define XID_KEYBOARD_OUTPUT_SIZE 1

/* Requests and numbers of the USB class for keyboards, mice and the like (HID) */
#define HID_INTERFACE_CLASS 3
#define HID_PROTOCOL_KEYBOARD 1
#define HID_PROTOCOL_MOUSE 2
#define HID_REQUEST_GET_REPORT 1
#define HID_REQUEST_SET_REPORT 9
#define HID_REQUEST_SET_IDLE 0xA
#define HID_REQUEST_SET_PROTOCOL 0xB
#define HID_REPORT_INPUT 1
#define HID_REPORT_OUTPUT 2
#define XID_DESCRIPTOR_TYPE 0x42
#define XID_MAX_REPORT_SIZE 0x20

#define XID_REPORT_HEADER 2                             /* every report begins with two bytes, its number (0 here) and its length */
#define XID_COMMAND_GET_REPORT 1                        /* asks what the device can do; the answer has the form of a report */

__inline
PXID_OPEN_DEVICE
XID_AllocateHandle()
{
    PXID_OPEN_DEVICE retVal = XID_Globals.DeviceHandles;
    XID_Globals.DeviceHandles = retVal->NextOpenDevice;
    return retVal;
}

__inline
VOID
XID_FreeHandle(PXID_OPEN_DEVICE DeviceHandle)
{
    DeviceHandle->NextOpenDevice = XID_Globals.DeviceHandles;
    XID_Globals.DeviceHandles = DeviceHandle;
}

/* What the game sends to a device. The game sees an XINPUT_FEEDBACK (below) and must keep it until dwStatus is no longer ERROR_IO_PENDING; the driver uses
   the 58 reserved bytes of the same memory for its request.
   hEvent, if there is one, is set at the end. bReportId and bSize are the header of the report, whose bytes (the strength of the motors) follow directly
   behind bSize */
typedef struct _XINPUT_FEEDBACK_HEADER_INTERNAL {
    XID_OPEN_DEVICE *OpenDevice; KEVENT *CompletionEvent; URB Urb; UCHAR bReportId; UCHAR bSize;
} XINPUT_FEEDBACK_HEADER_INTERNAL;
typedef struct _XINPUT_FEEDBACK_INTERNAL {
    ULONG dwStatus; PVOID hEvent; XINPUT_FEEDBACK_HEADER_INTERNAL Internal;
} XINPUT_FEEDBACK_INTERNAL;
typedef struct _XINPUT_FEEDBACK_HEADER { ULONG dwStatus; PVOID hEvent; UCHAR Reserved[58]; } XINPUT_FEEDBACK_HEADER;
typedef struct _XINPUT_FEEDBACK { XINPUT_FEEDBACK_HEADER Header; XINPUT_RUMBLE Rumble; } XINPUT_FEEDBACK;

#endif
