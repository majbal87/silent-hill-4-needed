/* debug.cpp: messages for a debugger, and what is to be done when the chip has come back from a recorded push buffer. The names are ours. */
#ifndef D3D8_DEBUG_H
#define D3D8_DEBUG_H
#include "device.h"
namespace D3D {
void WINAPI FinishPushRuns(PUSHRUN *pRun);  /* 0x18d820 */
void __cdecl DebugPrint(const char *pFormat, ...);          /* 0x18d7e0 */
}
#endif
