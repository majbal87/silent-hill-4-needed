/* The two ends of the list of the kinds of devices that the driver knows, and the search in it. (The reference: Usb/typeinfo.cpp has one table for all; here the kinds stand apart, for us in xidtypes.cpp,
   and the linker puts pointers to them side by side.) */
#include "xid.h"

#pragma data_seg(".XPP$TypeA")
XID_TYPE_INFORMATION *g_DeviceTypeInfoTableBegin = NULL;
#pragma data_seg(".XPP$TypeZ")
XID_TYPE_INFORMATION *g_DeviceTypeInfoTableEnd = NULL;
#pragma data_seg()

/* XidType: the kind, as the device names it. TypeIndex gets its place in the list, 0 if it is not there */
XID_TYPE_INFORMATION *__fastcall GetTypeInformation(UCHAR XidType, UCHAR *TypeIndex)
{
    XID_TYPE_INFORMATION **entry;
    UCHAR index;

    *TypeIndex = 0;
    index = 0;
    for (entry = &g_DeviceTypeInfoTableBegin + 1; entry < &g_DeviceTypeInfoTableEnd; entry++) {
        if (*entry) {
            if ((*entry)->XidType == XidType) {
                *TypeIndex = index;
                return *entry;
            }
            index++;
        }
    }
    return NULL;
}

/* The same for the name by which the game knows the kind */
XID_TYPE_INFORMATION *__fastcall GetTypeInformation(XPP_DEVICE_TYPE *XppType)
{
    XID_TYPE_INFORMATION **entry;

    for (entry = &g_DeviceTypeInfoTableBegin + 1; entry < &g_DeviceTypeInfoTableEnd; entry++) {
        if (*entry && (*entry)->XppType == XppType) {
            return *entry;
        }
    }
    return NULL;
}
