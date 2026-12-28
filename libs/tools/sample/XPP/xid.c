/* The controllers: sends a report to one of them (the motors that make it shake). */
typedef unsigned long ULONG;
typedef unsigned char UCHAR;
#define ERROR_INVALID_PARAMETER 87
#define NODE_NO_OUTPUT 0x20                 /* ours: the device takes no reports */

typedef struct {
    ULONG before[3];
    UCHAR *pOutputReportInfo;               /* +c, ours: its first byte is the length of a report */
    char between[0x18];
    UCHAR Flags;                            /* +28 */
} XID_DEVICE_NODE;

#pragma pack(1)
typedef struct {
    char before[0xa3];
    XID_DEVICE_NODE *XidNode;               /* +a3 */
} XID_OPEN_DEVICE;
#pragma pack()

typedef struct {
    char Header[0x40];                      /* for the driver: status, event ... */
    UCHAR bReportId, bSize;                 /* +40 */
} XINPUT_FEEDBACK;

ULONG __fastcall XID_fSendDeviceReport(XID_OPEN_DEVICE *pOpenDevice, XINPUT_FEEDBACK *pFeedback);

ULONG __stdcall XInputSetState(XID_OPEN_DEVICE *hDevice, XINPUT_FEEDBACK *pFeedback)
{
    if (hDevice->XidNode->Flags & NODE_NO_OUTPUT)
        return ERROR_INVALID_PARAMETER;
    pFeedback->bReportId = 0;
    pFeedback->bSize = (UCHAR)(*hDevice->XidNode->pOutputReportInfo + 2);
    return XID_fSendDeviceReport(hDevice, pFeedback);
}
