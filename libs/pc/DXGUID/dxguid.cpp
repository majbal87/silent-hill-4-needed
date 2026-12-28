/* The identifiers of DirectX's interfaces, devices and effects. A program asks DirectX for an interface by such a number of 16 bytes; the numbers stand in the public headers, and this file gives them their
   place in the program: behind INITGUID, DEFINE_GUID is a definition and no longer only a declaration.
   Microsoft's dxguid.obj takes in some twenty headers, from DirectDraw to DirectMusic, 556 identifiers. The program has 21 of them, all from the three headers here, so the others are left out. The order of the
   headers is the library's, and the linker keeps it. */
#include <windows.h>
#define INITGUID
#include <guiddef.h>
#include <d3d8.h>
#include <dinput.h>
#include <dsound.h>
