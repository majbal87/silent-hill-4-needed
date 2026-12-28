/* The two kinds of devices this program can use: the controller and the remote control for films. Each has an XID_TYPE_INFORMATION, and the linker collects
   the pointers to them (section .XPP$TypeM) between the two marks of typeinfo.cpp. The game names a kind by the address of its XDEVICE_TYPE_..._TABLE, where
   xpp.cpp also keeps which sockets have one.
   The numbers of a kind, in the order of the structure: the kind as the device names it, how many may be open if the game gives XInitDevices no table. A
   controller is asked every 8 milliseconds, the remote control every 16.
   (The reference has them in Usb/typeinfo.cpp and Usb/xid.cpp, in an older form.) That both stand in
   one file here is our choice: each may have been a file of its own. */
#include "xid.h"

extern "C" {
void *__cdecl memcpy(void *, const void *, unsigned int);
void __stdcall XAutoPowerDownResetTimer(void);
}
#pragma intrinsic(memcpy)

#pragma data_seg(".XPP$Data")
extern "C" {
XPP_DEVICE_TYPE XDEVICE_TYPE_GAMEPAD_TABLE = { { 0, 0, 0 } };
}

void __fastcall XID_ProcessGamepadData(XID_OPEN_DEVICE *OpenDevice);
void __fastcall XID_ProcessIRRemoteData(XID_OPEN_DEVICE *OpenDevice);

XINPUT_GAMEPAD XID_DefaultGamepad = { 0 };
XID_REPORT_TYPE_INFO XID_GamepadInputReportInfo = { sizeof(XINPUT_GAMEPAD), &XID_DefaultGamepad };
XINPUT_RUMBLE XID_DefaultRumble = { 0, 0 };
XID_REPORT_TYPE_INFO XID_GamepadOutputReportInfo = { sizeof(XINPUT_RUMBLE), &XID_DefaultRumble };
XINPUT_POLLING_PARAMETERS XID_GamepadPolling = { 1, 0, 0, 8, 0, 0 };
XID_TYPE_INFORMATION XID_GamepadType = {                             /* our name */
    XID_TYPE_GAMEPAD, 4, &XDEVICE_TYPE_GAMEPAD_TABLE, &XID_GamepadInputReportInfo, &XID_GamepadOutputReportInfo, &XID_GamepadPolling, NULL, NULL, NULL, NULL, XID_ProcessGamepadData, 0
};

extern "C" {
XPP_DEVICE_TYPE XDEVICE_TYPE_IR_REMOTE_TABLE = { { 0, 0, 0 } };
}
ULONG XID_DefaultRemote = 0;
XID_REPORT_TYPE_INFO XID_RemoteInputReportInfo = { 4, &XID_DefaultRemote };
XINPUT_POLLING_PARAMETERS XID_RemotePolling = { 1, 0, 0, 0x10, 0, 0 };
XID_TYPE_INFORMATION XID_IRRemoteType = {                            /* our name */
    XID_TYPE_IRREMOTE, 1, &XDEVICE_TYPE_IR_REMOTE_TABLE, &XID_RemoteInputReportInfo, NULL, &XID_RemotePolling, NULL, NULL, NULL, NULL, XID_ProcessIRRemoteData, 0
};

#pragma data_seg(".XPP$TypeM")
extern "C" {
XID_TYPE_INFORMATION *XID_GamepadTypePointer = &XID_GamepadType;     /* ours, both */
XID_TYPE_INFORMATION *XID_IRRemoteTypePointer = &XID_IRRemoteType;
}
#pragma data_seg()

/* A new report: the game sees it with XInputGetState. The buttons that know how hard they are pressed are cut here: less than BUTTON_THRESHOLD counts as 0,
   for the game too. A press of one of them, of the cross, of START or of BACK puts off the time when the console switches itself off; the sticks do not,
   moved or pressed */
#define BUTTON_THRESHOLD 0x20
#define BUTTONS_CROSS_START_BACK 0x3F                   /* bits of wButtons, without the two pressed sticks (0x40, 0x80). The name is ours */
void __fastcall XID_ProcessGamepadData(XID_OPEN_DEVICE *OpenDevice)
{
    XINPUT_GAMEPAD *gamepad = (XINPUT_GAMEPAD *)OpenDevice->Report;
    ULONG length = OpenDevice->Urb.CommonTransfer.TransferBufferLength;
    BOOL pressed = FALSE;
    ULONG index;

    if (length < XID_REPORT_HEADER) {
        return;
    }
    memcpy(gamepad, OpenDevice->ReportForUrb + XID_REPORT_HEADER, length - XID_REPORT_HEADER);
    for (index = 0; index < 8; index++) {
        if (gamepad->bAnalogButtons[index] < BUTTON_THRESHOLD) {
            gamepad->bAnalogButtons[index] = 0;
        } else {
            pressed = TRUE;
        }
    }
    if (pressed || (gamepad->wButtons & BUTTONS_CROSS_START_BACK)) {
        XAutoPowerDownResetTimer();
    }
}

/* The same for the remote control; each report puts off the switching off */
void __fastcall XID_ProcessIRRemoteData(XID_OPEN_DEVICE *OpenDevice)
{
    memcpy(OpenDevice->Report, OpenDevice->ReportForUrb + XID_REPORT_HEADER, OpenDevice->Urb.CommonTransfer.TransferBufferLength - XID_REPORT_HEADER);
    XAutoPowerDownResetTimer();
}
