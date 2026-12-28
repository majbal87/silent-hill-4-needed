/* The start of the device tree: memory for the nodes, the list of free ones, the timer. (The reference: Usb/tree.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "usb.h"

extern "C" {
__declspec(dllimport) BOOLEAN __stdcall KeCancelTimer(KTIMER *Timer);
__declspec(dllimport) BOOLEAN __stdcall KeSetTimer(KTIMER *Timer, LARGE_INTEGER DueTime, KDPC *Dpc);
__declspec(dllimport) ULONGLONG __stdcall KeQueryInterruptTime(void);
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

inline void *__cdecl operator new[](unsigned int, void *Memory) { return Memory; }
void __stdcall USBD_DeviceEnumTimerProc(KDPC *Dpc, PVOID Context, PVOID Arg1, PVOID Arg2);

void __stdcall USBD_DeviceEnumStagePre1(LONG Status, PVOID Context);
void __stdcall USBD_DeviceEnumNextPending(URB *Urb, IUsbDevice *Device);
void __stdcall USBD_DeviceAbortEnum(URB *Urb, IUsbDevice *Device);
void __stdcall USBD_CompleteDeviceDisconnected(IUsbDevice *Device);
void __stdcall USBD_DeviceEnumStage0(void);
void __stdcall USBD_DeviceEnumStagePre4(URB *Urb, IUsbDevice *Device);
void __stdcall USBD_DeviceEnumStage2(URB *Urb, IUsbDevice *Device);
void __stdcall USBD_DeviceEnumStage3(URB *Urb, IUsbDevice *Device);
void __stdcall USBD_DeviceEnumStage5(URB *Urb, IUsbDevice *Device);
void __stdcall USBD_DeviceEnumStage6(URB *Urb, IUsbDevice *Device);
UCHAR __fastcall USBD_AllocateUsbAddress(USBD_HOST_CONTROLLER *HostController);
void __fastcall USBD_FreeUsbAddress(USBD_HOST_CONTROLLER *HostController, UCHAR Address);
void __fastcall USBD_LoadClassDriver(IUsbDevice *Device, PNP_CLASS_ID ClassId);
void __fastcall USBD_fDeviceAbortEnum2(IUsbDevice *Device);
void __fastcall USBD_fDeviceEnumStage1(IUsbDevice *Device);
void __fastcall USBD_fDeviceEnumStage4(URB *Urb, IUsbDevice *Device);
void __stdcall USBD_SetEnumWatchDog(void);

// For the `new` of all nodes at once the compiler writes a small routine that calls the constructor for each. This file's object has a copy, but the program does not have it: there the
// function calls the copy that came with the game's own code (0x162f0). The linker keeps one of several.

void CDeviceTree::Init(ULONG NodeCount, ULONG MaxCompositeInterfaces)
{
    signed char index;

    m_NodeCount = (UCHAR)NodeCount;
    m_InProgress = 0;
    m_FirstFree = 0;
    m_FirstPendingEnum = NULL;
    m_CurrentEnum = NULL;
    m_Devices = new (USBD_AllocatePool(m_NodeCount * sizeof(IUsbDevice), USBD_TAG)) IUsbDevice[m_NodeCount];
    m_MaxCompositeInterfaces = (UCHAR)MaxCompositeInterfaces;
    for (index = 0; index < m_NodeCount - 1; index++) {
        m_Devices[index].m_NextFree = index + 1;
    }                                                   /* the last one keeps UDN_INVALID_NODE_INDEX from its constructor: m_NextFree and m_Parent are the same byte */
    KeInitializeDpc(&m_EnumDpc, USBD_DeviceEnumTimerProc, NULL);
    KeInitializeTimerEx(&m_EnumTimer, 0);
}

