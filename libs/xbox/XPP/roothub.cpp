/* The sockets of the USB chip itself, the "root hub" (OHCD_RootHubInitialize sets four): a device put in or pulled out, reset, switching off. What hub.cpp
   does with requests to a hub is done here with registers; both report to the same functions above (IUsbDevice::DeviceConnected and DeviceDisconnected).
   The register of a socket (HcRhPortStatus) is read as a state and written as an order; its upper half says what has changed, and a 1 written there clears
   the note. HCD_ResetRootHubPort and HCD_DisableRootHubPort set only the lower half: the upper one is written without ever being set, in the program as here.
   (The reference: Usb/roothub.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "ohcd.h"

extern "C" {
__declspec(dllimport) BOOLEAN __stdcall KeSetTimer(KTIMER *Timer, LARGE_INTEGER DueTime, KDPC *Dpc);
void __stdcall USBD_DeviceConnected(PVOID HcdExtension, UCHAR PortNumber);
void __stdcall USBD_DeviceDisconnected(PVOID HcdExtension, UCHAR PortNumber);
}

/* A bit for each socket, bit 0 for socket 1 */
typedef struct _OHCD_PORT_INFO { USHORT PortsConnectionChanged; USHORT PortsConnected; } OHCD_PORT_INFO;

// Tells the driver above which sockets got a device and which lost one. A device where one was already known is a new one, so the old one is reported gone first.
// The sockets are numbered from 1; that the loop counts from 0 is for the compiler and our guess.
extern "C" void __fastcall OHCD_RootHubProcessHotPlug(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_PORT_INFO *PortInfo)
{
    UCHAR mask = 1;
    UCHAR port;

    for (port = 0; port < DeviceExtension->RootHubObject.NumberOfPorts; port++, mask <<= 1) {
        if (PortInfo->PortsConnectionChanged & mask) {
            if (PortInfo->PortsConnected & mask) {
                if (DeviceExtension->RootHubObject.DeviceDetectedBitmap & mask) {
                    USBD_DeviceDisconnected(DeviceExtension, port + 1);
                } else {
                    DeviceExtension->RootHubObject.DeviceDetectedBitmap |= mask;
                }
                USBD_DeviceConnected(DeviceExtension, port + 1);
            } else if (DeviceExtension->RootHubObject.DeviceDetectedBitmap & mask) {
                DeviceExtension->RootHubObject.DeviceDetectedBitmap &= ~mask;
                USBD_DeviceDisconnected(DeviceExtension, port + 1);
            }
        }
    }
}

/* Begins to reset the device in a socket. ResetCompleteProc gets the answer when the chip says that the reset is over: USBD_STATUS_LOWSPEED for a slow
   device, else 0. If the chip says nothing for 100 milliseconds, the answer is USBD_STATUS_REQUEST_FAILED. Only one reset can be under way; the enumeration
   takes the devices one by one */
extern "C" void __stdcall HCD_ResetRootHubPort(PVOID HcdDeviceExtension, ULONG PortNumber, void (__stdcall *ResetCompleteProc)(LONG, PVOID), PVOID CompleteContext)
{
    OHCD_DEVICE_EXTENSION *deviceExtension = (OHCD_DEVICE_EXTENSION *)HcdDeviceExtension;
    HC_RH_PORT_STATUS rhPortStatus;
    LARGE_INTEGER due;

    deviceExtension->RootHubObject.ResetComplete = ResetCompleteProc;
    deviceExtension->RootHubObject.ResetContext = CompleteContext;
    rhPortStatus.PortStatus = OHCI_PORT_SET_RESET;
    deviceExtension->OperationalRegisters->HcRhPortStatus[PortNumber - 1].ul = rhPortStatus.ul;
    due.QuadPart = FROM_NOW_MS(100);
    KeSetTimer(&deviceExtension->RootHubObject.ResetTimeoutTimer, due, &deviceExtension->RootHubObject.ResetTimeoutDPC);
}

/* The socket passes no more data, until the next reset */
extern "C" void __stdcall HCD_DisableRootHubPort(PVOID HcdExtension, ULONG PortNumber)
{
    OHCD_DEVICE_EXTENSION *deviceExtension = (OHCD_DEVICE_EXTENSION *)HcdExtension;
    HC_RH_PORT_STATUS rhPortStatus;

    rhPortStatus.PortStatus = OHCI_PORT_CLEAR_ENABLE;
    deviceExtension->OperationalRegisters->HcRhPortStatus[PortNumber - 1].ul = rhPortStatus.ul;
}

/* The timer of HCD_ResetRootHubPort: the reset has not come to an end */
extern "C" void __stdcall OHCD_RootHubResetDpc(KDPC *Dpc, PVOID DeviceExtensionPtr, PVOID Bogus1, PVOID Bogus2)
{
    OHCD_DEVICE_EXTENSION *deviceExtension = (OHCD_DEVICE_EXTENSION *)DeviceExtensionPtr;
    void (__stdcall *proc)(LONG, PVOID) = deviceExtension->RootHubObject.ResetComplete;
    PVOID context = deviceExtension->RootHubObject.ResetContext;

    if (proc) {
        deviceExtension->RootHubObject.ResetComplete = NULL;
        deviceExtension->RootHubObject.ResetContext = NULL;
        proc(USBD_STATUS_REQUEST_FAILED, context);
    }
}

extern "C" void *__cdecl memset(void *, int, unsigned int);
#pragma intrinsic(memset)
extern "C" {
__declspec(dllimport) BOOLEAN __stdcall KeCancelTimer(KTIMER *Timer);
__declspec(dllimport) void __stdcall KeInitializeTimerEx(KTIMER *Timer, ULONG Type);
__declspec(dllimport) void __stdcall KeInitializeDpc(KDPC *Dpc, void (__stdcall *DeferredRoutine)(KDPC *, PVOID, PVOID, PVOID), PVOID DeferredContext);
void __stdcall OHCD_RootHubResetDpc(KDPC *Dpc, PVOID DeviceExtensionPtr, PVOID Bogus1, PVOID Bogus2);
void __fastcall OHCD_RootHubProcessHotPlug(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_PORT_INFO *PortInfo);
}

// Something changed at the sockets: a reset is over, or a device came or went. The change bits are written back, which clears them, and then the devices are dealt with.
// The first statement reads the register of socket 1 and does nothing with it. The program does that; `volatile` keeps the read in the code.
extern "C" void __fastcall OHCD_RootHubProcessInterrupt(OHCD_DEVICE_EXTENSION *DeviceExtension)
{
    OHCI_OPERATIONAL_REGISTERS *registers = DeviceExtension->OperationalRegisters;
    OHCD_PORT_INFO portInfo;
    ULONG mask;
    ULONG port;
    ULONG numberOfPorts = DeviceExtension->RootHubObject.NumberOfPorts;

    *(volatile ULONG *)&registers->HcRhPortStatus[0].ul;
    memset(&portInfo, 0, sizeof(portInfo));
    mask = 1;
    for (port = 0; port < numberOfPorts; port++, mask <<= 1) {
        HC_RH_PORT_STATUS rhPortStatus;

        rhPortStatus.ul = registers->HcRhPortStatus[port].ul;
        if (rhPortStatus.PortStatusChange & USB_PORT_RESET) {
            void (__stdcall *proc)(LONG, PVOID) = DeviceExtension->RootHubObject.ResetComplete;
            PVOID context = DeviceExtension->RootHubObject.ResetContext;

            if (proc != NULL) {
                KeCancelTimer(&DeviceExtension->RootHubObject.ResetTimeoutTimer);
                DeviceExtension->RootHubObject.ResetComplete = NULL;
                DeviceExtension->RootHubObject.ResetContext = NULL;
                /* moved up by 15 the bit is USBD_STATUS_LOWSPEED; without it the status is "done" */
                proc((rhPortStatus.ul & USB_PORT_LOW_SPEED) << 15, context);
            }
        }
        if (rhPortStatus.PortStatusChange & USB_PORT_CONNECTED) {
            portInfo.PortsConnectionChanged |= (USHORT)mask;
            if (rhPortStatus.PortStatus & USB_PORT_CONNECTED) {
                portInfo.PortsConnected |= (USHORT)mask;
            }
        }
        rhPortStatus.PortStatus = 0;
        registers->HcRhPortStatus[port].ul = rhPortStatus.ul;
    }
    OHCD_RootHubProcessHotPlug(DeviceExtension, &portInfo);
}

/* Clears all old notes of changes, lets the chip tell of new ones, and reports the devices that are in the sockets already */
extern "C" void __fastcall OHCD_RootHubInitialize(OHCD_DEVICE_EXTENSION *DeviceExtension)
{
    OHCI_OPERATIONAL_REGISTERS *registers = DeviceExtension->OperationalRegisters;
    OHCD_PORT_INFO portInfo;
    HC_RH_STATUS rhStatus;
    ULONG mask;
    ULONG port;
    KIRQL oldIrql;

    KeInitializeTimerEx(&DeviceExtension->RootHubObject.ResetTimeoutTimer, 0);
    KeInitializeDpc(&DeviceExtension->RootHubObject.ResetTimeoutDPC, OHCD_RootHubResetDpc, DeviceExtension);
    DeviceExtension->RootHubObject.NumberOfPorts = 4;
    rhStatus.ul = registers->HcRhStatus.ul;
    rhStatus.HubStatus = 0;
    registers->HcRhStatus.ul = rhStatus.ul;
    memset(&portInfo, 0, sizeof(portInfo));
    mask = 1;
    for (port = 0; port < DeviceExtension->RootHubObject.NumberOfPorts; port++, mask <<= 1) {
        HC_RH_PORT_STATUS rhPortStatus;

        rhPortStatus.ul = registers->HcRhPortStatus[port].ul;
        if (rhPortStatus.PortStatus & USB_PORT_CONNECTED) {
            portInfo.PortsConnected |= (USHORT)mask;
            portInfo.PortsConnectionChanged |= (USHORT)mask;
        }
        rhPortStatus.PortStatus = 0;
        registers->HcRhPortStatus[port].ul = rhPortStatus.ul;
    }
    registers->HcInterruptEnable = OHCI_INTERRUPT_ROOT_HUB;
    oldIrql = KeRaiseIrqlToDpcLevel();
    OHCD_RootHubProcessHotPlug(DeviceExtension, &portInfo);
    KfLowerIrql(oldIrql);
}
