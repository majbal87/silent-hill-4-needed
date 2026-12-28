// Direct3D, debug.cpp (name ours): messages for a debugger, and what is left of the recorded push buffers. 0x18d7e0 to 0x18d8b0, the end of the library's code.
// All names are ours.
#include "debug.h"
#include "pusher.h"

extern "C" ULONG __cdecl DbgPrint(const char *pFormat, ...);
extern "C" int __cdecl _vsnprintf(char *pBuffer, unsigned int Count, const char *pFormat, char *pArguments);

namespace D3D {

// Some commands with the name of the function that sends them, perhaps for a tool that reads a push buffer. No instruction of the program uses it.
// The numbers are those of NV097_ commands (the last two of NV062_, with the subchannel in front); where one stands for several stages or attributes, there is
// a line for each.
struct METHODNAME { DWORD Method; const char *pName; };
extern const METHODNAME g_MethodNames[30] = {
    { 0x0210, "SetRenderTarget" },
    { 0x0214, "SetRenderTarget" },
    { 0x1720, "SetVertexShaderInput" },
    { 0x1724, "SetVertexShaderInput" },
    { 0x1728, "SetVertexShaderInput" },
    { 0x172c, "SetVertexShaderInput" },
    { 0x1730, "SetVertexShaderInput" },
    { 0x1734, "SetVertexShaderInput" },
    { 0x1738, "SetVertexShaderInput" },
    { 0x173c, "SetVertexShaderInput" },
    { 0x1740, "SetVertexShaderInput" },
    { 0x1744, "SetVertexShaderInput" },
    { 0x1748, "SetVertexShaderInput" },
    { 0x174c, "SetVertexShaderInput" },
    { 0x1750, "SetVertexShaderInput" },
    { 0x1754, "SetVertexShaderInput" },
    { 0x1758, "SetVertexShaderInput" },
    { 0x175c, "SetVertexShaderInput" },
    { 0x1b00, "SetTexture" },
    { 0x1b40, "SetTexture" },
    { 0x1b80, "SetTexture" },
    { 0x1bc0, "SetTexture" },
    { 0x1b20, "SetPalette" },
    { 0x1b60, "SetPalette" },
    { 0x1ba0, "SetPalette" },
    { 0x1be0, "SetPalette" },
    { 0x1d6c, NULL },
    { 0x17d0, "EndVisibilityTest" },
    { 0x6308, "CopyRects" },
    { 0x630c, "CopyRects" },
};

// Prints like printf, by way of the kernel, 260 characters at most. The text is handed on as a format once more, so a % in it would do harm.
void __cdecl DebugPrint(const char *pFormat, ...)
{
    char Buffer[260];

    _vsnprintf(Buffer, sizeof(Buffer), pFormat, (char *)(&pFormat + 1));
    DbgPrint(Buffer);
}

// Called when the chip has come back from a recorded push buffer (PUSHRUN in device.h). Writes a jump to the address in pRun->Jump at the place pReturn, writes
// the pieces in pRepairs over the recording if that is wanted, and does the same for the runs that hang on this one (pNext).
void WINAPI FinishPushRuns(PUSHRUN *pRun)
{
    do {
        DWORD Jump = pRun->Jump;

        *pRun->pReturn = (Jump & PUSHRUN_ADDRESS_MASK) + PUSH_JUMP;
        if (Jump & PUSHRUN_REPAIR) {
            DWORD *pRepair = pRun->pRepairs;
            BYTE *pList = pRun->pList;
            DWORD Bytes;
            while ((Bytes = *pRepair) != 0xffffffff) {
                DWORD Offset = pRepair[1];
                pRepair += 2;
                memcpy((void *)(pList + Offset), pRepair, Bytes);
                pRepair = (DWORD *)((BYTE *)pRepair + Bytes);
            }
        }

        PUSHRUN *pNext = pRun->pNext;

        pRun->pNext = (PUSHRUN *)-1;
        if (Jump & PUSHRUN_KEEP)
            pRun->Jump = Jump & ~PUSHRUN_WAITING;
        pRun = pNext;
    } while ((DWORD)pRun + 1 > 1);          // neither 0 nor -1
}
}
