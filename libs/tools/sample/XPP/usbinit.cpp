// The start of the USB driver: how many devices of a kind the game wants at most.
typedef unsigned long ULONG;
struct XPP_DEVICE_TYPE;

struct XDEVICE_PREALLOC_TYPE { XPP_DEVICE_TYPE *DeviceType; ULONG dwPreallocCount; };

class IUsbInit {
    char m_before[0x98];
    ULONG m_NumDeviceTypes;                 // +98
    XDEVICE_PREALLOC_TYPE *m_pDeviceTypes;  // +9c
public:
    ULONG GetMaxDeviceTypeCount(XPP_DEVICE_TYPE *XppDeviceType);
};

ULONG IUsbInit::GetMaxDeviceTypeCount(XPP_DEVICE_TYPE *XppDeviceType)
{
    if (!m_pDeviceTypes)
        return 0;
    for (ULONG i = 0; i < m_NumDeviceTypes; i++)
        if (m_pDeviceTypes[i].DeviceType == XppDeviceType)
            return m_pDeviceTypes[i].dwPreallocCount;
    return 0;
}
