/* What XInitDevices does: asks every class driver what it needs, adds it up, takes the memory and starts the chip. From then on devices that are plugged in
   are found by themselves, also those that were there from the start; the first of them are ready only some time after this returns.
   (The reference: Usb/xinit.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "usb.h"

extern "C" {
void __stdcall HCD_DriverEntry(HCD_RESOURCE_REQUIREMENTS *ResourceRequirements);
void __stdcall HCD_EnumHardware(void);
}

extern "C" USB_CLASS_DRIVER_DESCRIPTION *USBD_BeginClassDescriptionTable;
extern "C" USB_CLASS_DRIVER_DESCRIPTION *USBD_EndClassDescriptionTable;
extern UCHAR GLOBAL_HostControllerCount;

#pragma data_seg(".XPP$Data")
UCHAR USBD_fMoreHubs = 0;
#pragma data_seg()

/* The order matters: the chip's driver needs the sums, and the tree of devices must be there before the chip can report one */
extern "C" void __stdcall USBD_Init(ULONG dwPreallocTypeCount, XDEVICE_PREALLOC_TYPE *PreallocTypes)
{
    IUsbInit UsbInit(dwPreallocTypeCount, PreallocTypes);
    USB_CLASS_DRIVER_DESCRIPTION **driver;

    for (driver = &USBD_BeginClassDescriptionTable + 1; driver < &USBD_EndClassDescriptionTable; driver++) {
        if (*driver != NULL) {
            (*driver)->Init(&UsbInit);
        }
    }
    UsbInit.Process();
    HCD_DriverEntry(UsbInit.GetHcdResourcePtr());
    g_DeviceTree.Init(UsbInit.GetNodeCount(), UsbInit.GetMaxCompositeInterfaces());
    GLOBAL_HostControllerCount = 0;
    HCD_EnumHardware();
}
