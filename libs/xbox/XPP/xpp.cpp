/* Which sockets have a device in them: XInitDevices, XGetDevices, XGetDeviceChanges. The driver reports each device that comes or goes
   (XdReportDeviceInsertionRemoval), and the game asks when it likes.
   In all these numbers bit n is the socket n of the console (0 to 3), and for things in the lower slot of a controller bit 16 + n.
   (The reference: Xpp/xpp.cpp.) */
#include "segments.h"

typedef unsigned long ULONG, DWORD, *PDWORD;
typedef int BOOL;
typedef unsigned char BOOLEAN, UCHAR, KIRQL;
#define VOID void
#define FALSE 0
#define TRUE 1

typedef struct _XPP_DEVICE_TYPE XPP_DEVICE_TYPE, *PXPP_DEVICE_TYPE;
typedef struct _XPP_DEVICE_TYPE_INTERNAL {
    ULONG CurrentConnected;                     /* now */
    ULONG ChangeConnected;                      /* where something has changed since the game asked last */
    ULONG PreviousConnected;                    /* when the game asked last */
} XPP_DEVICE_TYPE_INTERNAL, *PXPP_DEVICE_TYPE_INTERNAL;

extern "C" {
__declspec(dllimport) KIRQL __stdcall KeRaiseIrqlToDpcLevel(void);
__declspec(dllimport) VOID __fastcall KfLowerIrql(KIRQL NewIrql);
}
#define KeLowerIrql(x) KfLowerIrql(x)

/* From the driver: a device of this kind is ready (AddComplete), or gone (RemoveComplete). PortBit is IUsbDevice::m_ExternalPort */
extern "C" VOID __stdcall XdReportDeviceInsertionRemoval(PXPP_DEVICE_TYPE XppDeviceType, ULONG PortBit, BOOLEAN fInserted)
{
    DWORD dwPortMask = 1 << PortBit;
    PXPP_DEVICE_TYPE_INTERNAL pXppTypeInternal = (PXPP_DEVICE_TYPE_INTERNAL)XppDeviceType;

    pXppTypeInternal->ChangeConnected |= dwPortMask;
    if (fInserted) {
        pXppTypeInternal->CurrentConnected |= dwPortMask;
    } else {
        pXppTypeInternal->CurrentConnected &= ~dwPortMask;
    }
}

struct _XDEVICE_PREALLOC_TYPE;
extern "C" VOID __stdcall USBD_Init(ULONG dwPreallocTypeCount, struct _XDEVICE_PREALLOC_TYPE *PreallocTypes);

/* Must be called once, before all else here. DeviceTypes: how many devices of each kind the game will have open at most */
extern "C" VOID __stdcall XInitDevices(ULONG NumDeviceTypes, struct _XDEVICE_PREALLOC_TYPE *DeviceTypes)
{
    USBD_Init(NumDeviceTypes, DeviceTypes);
}

/* Which sockets have a device of this kind now. XGetDeviceChanges then counts from here */
extern "C" DWORD __stdcall XGetDevices(PXPP_DEVICE_TYPE DeviceType)
{
    KIRQL oldIrql;
    DWORD dwRetVal;
    PXPP_DEVICE_TYPE_INTERNAL pXppTypeInternal = (PXPP_DEVICE_TYPE_INTERNAL)DeviceType;

    oldIrql = KeRaiseIrqlToDpcLevel();
    dwRetVal = pXppTypeInternal->CurrentConnected;
    pXppTypeInternal->ChangeConnected = 0;
    pXppTypeInternal->PreviousConnected = pXppTypeInternal->CurrentConnected;
    KeLowerIrql(oldIrql);
    return dwRetVal;
}

/* What has changed since the last call of this or of XGetDevices. Returns whether there was anything. A device that was pulled out and put in again in the
   meantime stands in both numbers: the game has to deal with the removals first */
extern "C" BOOL __stdcall XGetDeviceChanges(PXPP_DEVICE_TYPE DeviceType, PDWORD pInsertions, PDWORD pRemovals)
{
    KIRQL oldIrql;
    PXPP_DEVICE_TYPE_INTERNAL pXppTypeInternal = (PXPP_DEVICE_TYPE_INTERNAL)DeviceType;

    if (!pXppTypeInternal->ChangeConnected) {
        *pInsertions = 0;
        *pRemovals = 0;
        return FALSE;
    } else {
        ULONG RemoveInsert;             /* it was there, is there, and yet something has changed */

        oldIrql = KeRaiseIrqlToDpcLevel();
        *pInsertions = (pXppTypeInternal->CurrentConnected & ~pXppTypeInternal->PreviousConnected);
        *pRemovals = (pXppTypeInternal->PreviousConnected & ~pXppTypeInternal->CurrentConnected);
        RemoveInsert = pXppTypeInternal->ChangeConnected & pXppTypeInternal->CurrentConnected & pXppTypeInternal->PreviousConnected;
        *pRemovals |= RemoveInsert;
        *pInsertions |= RemoveInsert;
        pXppTypeInternal->ChangeConnected = 0;
        pXppTypeInternal->PreviousConnected = pXppTypeInternal->CurrentConnected;
        KeLowerIrql(oldIrql);
        return (*pInsertions | *pRemovals) ? TRUE : FALSE;
    }
}

