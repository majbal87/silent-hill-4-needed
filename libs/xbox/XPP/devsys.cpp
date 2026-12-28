/* Takes the USB chip over: if other code has it (InterruptRouting; by the OHCI standard that is the code of the machine), the chip is asked for and waited
   for, without a limit; if not, and it sleeps, it is woken.
   HCD_NewHostController calls this before it resets the chip.
   (The reference: Usb/devsys.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "ohcd.h"

extern "C" {
__declspec(dllimport) LONG __stdcall KeDelayExecutionThread(char WaitMode, BOOLEAN Alertable, LARGE_INTEGER *Interval);
}

// Which version of the standard the chip follows. HCD_NewHostController calls this and does nothing with the answer.
extern "C" ULONG __stdcall OHCD_DevSysCheckHardware(OHCD_DEVICE_EXTENSION *DeviceExtension)
{
    return DeviceExtension->OperationalRegisters->HcRevision;
}

extern "C" void __stdcall OHCD_DevSysTakeControl(OHCD_DEVICE_EXTENSION *DeviceExtension)
{
    volatile OHCI_OPERATIONAL_REGISTERS *registers = DeviceExtension->OperationalRegisters;
    HC_CONTROL_REGISTER control;
    HC_COMMAND_STATUS commandStatus;
    LARGE_INTEGER interval;

    control.ul = registers->HcControl.ul;
    if (control.InterruptRouting) {
        commandStatus.ul = registers->HcCommandStatus.ul;
        commandStatus.OwnershipChangeRequest = 1;
        registers->HcCommandStatus.ul = commandStatus.ul;
        registers = DeviceExtension->OperationalRegisters;      /* the same address once more; the program reads it anew here */
        while (registers->HcControl.InterruptRouting) {
        }
    } else {
        if (control.HostControllerFunctionalState != HC_OPSTATE_USB_RESET
            && control.HostControllerFunctionalState != HC_OPSTATE_USB_OPERATIONAL) {
            control.HostControllerFunctionalState = HC_OPSTATE_USB_RESUME;
            registers->HcControl.ul = control.ul;
            interval.QuadPart = FROM_NOW_MS(20);
            KeDelayExecutionThread(0, FALSE, &interval);
        }
    }
}

