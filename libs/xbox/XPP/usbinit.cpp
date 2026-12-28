/* Adds up what the class drivers need, for each kind of socket (direct, upper slot, lower slot), and makes numbers for the chip's driver of it.
   The Init of a class driver calls RegisterResources (that of xid.cpp does, that of hub.cpp does not): "so many devices of this kind at such a socket, and
   each needs this". Only four devices of a kind of socket can be there at a time, so for each kind the four largest needs are kept and not the sum. Process
   adds the four up at the end.
   (The reference: Usb/usbinit.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "usb.h"

// How many devices of a kind the game may open: what it has said to XInitDevices, or 0 for a kind that it did not name.
ULONG IUsbInit::GetMaxDeviceTypeCount(XPP_DEVICE_TYPE *XppDeviceType)
{
    ULONG i;

    if (!m_pDeviceTypes) {
        return 0;
    }
    for (i = 0; i < m_NumDeviceTypes; i++) {
        if (m_pDeviceTypes[i].DeviceType == XppDeviceType) {
            return m_pDeviceTypes[i].dwPreallocCount;
        }
    }
    return 0;
}

static __forceinline void SetToMax(UCHAR &dest, UCHAR src)
{
    if (src > dest) {
        dest = src;
    }
}

/* The game gave XInitDevices no table: each kind keeps the number that its description has (XID_TYPE_INFORMATION::bRemainingHandles) */
int IUsbInit::UseDefaultCount()
{
    return m_pDeviceTypes == NULL;
}

/* Puts the needs of MaxDevices devices into the lists of their kind of socket. The four numbers of endpoints are sorted in each for itself, by the same
   lines four times over. There are only four lower slots: of more devices than that the rest is counted for the upper slots */
void IUsbInit::RegisterResources(USB_RESOURCE_REQUIREMENTS *pResourceRequirements)
{
    ULONG ulMaxDevices = pResourceRequirements->MaxDevices;
    ULONG ulDeviceCount;
    ULONG ulSlotIndex;
    ULONG i;
    USB_RESOURCE_REQUIREMENTS *pConnectorResourceList;

    switch (pResourceRequirements->ConnectorType) {
    case USB_CONNECTOR_DIRECT:
        pConnectorResourceList = m_Direct;
        break;
    case USB_CONNECTOR_TOP_SLOT:
        pConnectorResourceList = m_TopSlots;
        break;
    case USB_CONNECTOR_BOTTOM_SLOT:
        pConnectorResourceList = m_BottomSlots;
        SetToMax(m_TopSlots[0].MaxCompositeInterfaces, pResourceRequirements->MaxCompositeInterfaces);
        if (pResourceRequirements->MaxDevices > 4) {
            pResourceRequirements->MaxDevices -= 4;
            pResourceRequirements->ConnectorType = USB_CONNECTOR_TOP_SLOT;
            RegisterResources(pResourceRequirements);
            pResourceRequirements->MaxDevices += 4;
            ulMaxDevices -= 4;
            pResourceRequirements->ConnectorType = USB_CONNECTOR_BOTTOM_SLOT;
        }
        break;
    }

    SetToMax(pConnectorResourceList->MaxCompositeInterfaces, pResourceRequirements->MaxCompositeInterfaces);

    /* go past the larger ones, move the rest back by one place and put the new one in; once for each device */
    ulSlotIndex = 0;
    ulDeviceCount = ulMaxDevices;
    while (ulDeviceCount && ulSlotIndex < 4) {
        if (pConnectorResourceList[ulSlotIndex].MaxControlEndpoints > pResourceRequirements->MaxControlEndpoints) {
            ulSlotIndex++;
            continue;
        }
        for (i = 4; i > ulSlotIndex; i--) {
            pConnectorResourceList[i].MaxControlEndpoints = pConnectorResourceList[i - 1].MaxControlEndpoints;
        }
        pConnectorResourceList[ulSlotIndex].MaxControlEndpoints = pResourceRequirements->MaxControlEndpoints;
        ulSlotIndex++;
        ulDeviceCount--;
    }

    ulSlotIndex = 0;
    ulDeviceCount = ulMaxDevices;
    while (ulDeviceCount && ulSlotIndex < 4) {
        if (pConnectorResourceList[ulSlotIndex].MaxBulkEndpoints > pResourceRequirements->MaxBulkEndpoints) {
            ulSlotIndex++;
            continue;
        }
        for (i = 4; i > ulSlotIndex; i--) {
            pConnectorResourceList[i].MaxBulkEndpoints = pConnectorResourceList[i - 1].MaxBulkEndpoints;
        }
        pConnectorResourceList[ulSlotIndex].MaxBulkEndpoints = pResourceRequirements->MaxBulkEndpoints;
        ulSlotIndex++;
        ulDeviceCount--;
    }

    ulSlotIndex = 0;
    ulDeviceCount = ulMaxDevices;
    while (ulDeviceCount && ulSlotIndex < 4) {
        if (pConnectorResourceList[ulSlotIndex].MaxInterruptEndpoints > pResourceRequirements->MaxInterruptEndpoints) {
            ulSlotIndex++;
            continue;
        }
        for (i = 4; i > ulSlotIndex; i--) {
            pConnectorResourceList[i].MaxInterruptEndpoints = pConnectorResourceList[i - 1].MaxInterruptEndpoints;
        }
        pConnectorResourceList[ulSlotIndex].MaxInterruptEndpoints = pResourceRequirements->MaxInterruptEndpoints;
        ulSlotIndex++;
        ulDeviceCount--;
    }

    ulSlotIndex = 0;
    ulDeviceCount = ulMaxDevices;
    while (ulDeviceCount && ulSlotIndex < 4) {
        if (pConnectorResourceList[ulSlotIndex].MaxIsochEndpoints > pResourceRequirements->MaxIsochEndpoints) {
            ulSlotIndex++;
            continue;
        }
        for (i = 4; i > ulSlotIndex; i--) {
            pConnectorResourceList[i].MaxIsochEndpoints = pConnectorResourceList[i - 1].MaxIsochEndpoints;
        }
        pConnectorResourceList[ulSlotIndex].MaxIsochEndpoints = pResourceRequirements->MaxIsochEndpoints;
        ulSlotIndex++;
        ulDeviceCount--;
    }

    SetToMax(m_HcdResources.ControlTDQuota, pResourceRequirements->MaxControlTDperTransfer);
    SetToMax(m_HcdResources.BulkTDQuota, pResourceRequirements->MaxBulkTDperTransfer);
    SetToMax(m_HcdResources.IsochMaxBuffers, pResourceRequirements->MaxIsochMaxBuffers);
}

/* Makes the numbers of nodes, endpoints and descriptors. Some of the numbers here are for the driver itself; what the 16 nodes, the 5 control and the 5
   interrupt endpoints are counted from the code does not say */
void IUsbInit::Process()
{
    ULONG ulInterruptEndpoints = 0;
    ULONG ulControlEndpoints = 0;
    ULONG ulBulkEndpoints = 0;
    ULONG ulEndpoints;
    ULONG i;

    m_NodeCount = 16;
    if (USBD_fMoreHubs) {
        m_NodeCount += 4 * USBD_MORE_HUBS;
    }
    m_NodeCount += (m_Direct[0].MaxCompositeInterfaces + m_TopSlots[0].MaxCompositeInterfaces + m_BottomSlots[0].MaxCompositeInterfaces) * 4 + 3;
    SetToMax(m_MaxCompositeInterfaces, m_Direct[0].MaxCompositeInterfaces);
    SetToMax(m_MaxCompositeInterfaces, m_BottomSlots[0].MaxCompositeInterfaces);
    SetToMax(m_MaxCompositeInterfaces, m_TopSlots[0].MaxCompositeInterfaces);
    m_NodeCount += m_MaxCompositeInterfaces;
    for (i = 0; i < 4; i++) {
        ulInterruptEndpoints += m_Direct[i].MaxInterruptEndpoints + m_TopSlots[i].MaxInterruptEndpoints + m_BottomSlots[i].MaxInterruptEndpoints;
        ulControlEndpoints += m_Direct[i].MaxControlEndpoints + m_TopSlots[i].MaxControlEndpoints + m_BottomSlots[i].MaxControlEndpoints;
        ulBulkEndpoints += m_Direct[i].MaxBulkEndpoints + m_TopSlots[i].MaxBulkEndpoints + m_BottomSlots[i].MaxBulkEndpoints;
        m_HcdResources.IsochEndpointCount += m_Direct[i].MaxIsochEndpoints;
        m_HcdResources.IsochEndpointCount += m_BottomSlots[i].MaxIsochEndpoints;
        m_HcdResources.IsochEndpointCount += m_TopSlots[i].MaxIsochEndpoints;
    }
    if (USBD_fMoreHubs) {
        ulInterruptEndpoints += 5 + USBD_MORE_HUBS;
        ulControlEndpoints += 5 + USBD_MORE_HUBS;
    } else {
        ulInterruptEndpoints += 5;
        ulControlEndpoints += 5;
    }
    ulControlEndpoints++;
    /* 13 descriptors are what the driver's own longest question takes: the 80 bytes of m_ConfigurationDescriptorBuffer in packets of 8, and three more
       (OHCD_fGetTDsRequired). That this is the reason is our reading */
    if (m_HcdResources.ControlTDQuota < 13) {
        m_HcdResources.ControlTDQuota = 13;
    }
    ulEndpoints = ulControlEndpoints + ulBulkEndpoints;
    m_HcdResources.TDCount = ulEndpoints + ulInterruptEndpoints * HCD_INTERRUPT_TD_QUOTA + m_HcdResources.BulkTDQuota + m_HcdResources.ControlTDQuota;
    m_HcdResources.EndpointCount = ulEndpoints + ulInterruptEndpoints;
}
