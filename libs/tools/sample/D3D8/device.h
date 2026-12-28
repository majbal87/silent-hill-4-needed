/* The device of Direct3D, as far as the files here need it. Offsets are the program's; the names come from the reference (D3D/device.h), but for those marked as ours. */
#ifndef D3D8_DEVICE_H
#define D3D8_DEVICE_H
typedef unsigned long DWORD;
typedef unsigned char BYTE;
typedef long LONG;

typedef volatile DWORD *PPUSH;              /* a place in the list of commands for the graphics chip */

struct CDevice {
    PPUSH m_pPush;                          /* +0: where the next command goes */
    PPUSH m_pPushLimit;                     /* +4: from here on there must be made room */
    DWORD m_StateFlags;                     /* +8 */
    BYTE pad0[0x958];
    float m_SuperSampleScale;               /* +964 */
    BYTE pad1[0x1ddc - 0x968];
    DWORD m_ModeFlags;                      /* +1ddc, ours */
    BYTE pad2[8];
    DWORD m_VBlankCount;                    /* +1de8, ours */
    BYTE pad3[12];
    DWORD m_OddField;                       /* +1df8, ours */
};

extern "C" {
extern CDevice *D3D__pDevice;
extern DWORD D3D__RenderState[];
PPUSH __stdcall D3DDevice_MakeSpace(void);
PPUSH __stdcall D3DDevice_BeginStateBig(DWORD Count);
}
#endif
