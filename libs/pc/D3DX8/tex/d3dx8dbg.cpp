/* d3dx8dbg.cpp: tells Direct3D to be quiet while D3DX tries things that may fail. Microsoft's own part of D3DX; written anew from the library's code. */
#include <windows.h>

/* Switches the messages of Direct3D for the debugger off (TRUE) and on. Its DLL may have a function for that, DebugSetMute; d3d8d.dll is the version for developers. Only DLLs that the program has loaded already are
 * asked. LoadLibrary raises their reference count, and nobody takes that back, so the pointers stay good. As long as neither DLL has the function, each call looks for it again. */
void D3DXDebugMute(BOOL bMute)
{
    typedef void (__cdecl *DEBUGSETMUTE)(BOOL);

    static DEBUGSETMUTE pDSM_D3D8 = NULL;
    static DEBUGSETMUTE pDSM_D3D8D = NULL;

    if (!pDSM_D3D8 && !pDSM_D3D8D) {
        HMODULE hModule;

        if (GetModuleHandleA("d3d8.dll")) {
            hModule = LoadLibraryA("d3d8.dll");
            if (hModule)
                pDSM_D3D8 = (DEBUGSETMUTE) GetProcAddress(hModule, "DebugSetMute");
        }
        if (GetModuleHandleA("d3d8d.dll")) {
            hModule = LoadLibraryA("d3d8d.dll");
            if (hModule)
                pDSM_D3D8D = (DEBUGSETMUTE) GetProcAddress(hModule, "DebugSetMute");
        }
    }

    if (pDSM_D3D8)
        pDSM_D3D8(bMute);
    if (pDSM_D3D8D)
        pDSM_D3D8D(bMute);
}
