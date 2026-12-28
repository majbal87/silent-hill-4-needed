// Direct3D: the variables that its files share: the device itself, the states that the game's own code writes too (D3D__RenderState and its neighbors), the
// vertex buffers that are set, and the copy of the shader constants.
// In the program they lie side by side, 0x18f110 to 0x192967, in the order in which they stand here; so they were one file in the original, and one that gives
// each a value: without the "= 0" the compiler puts them into an order of its own (it goes by the names). The file's name is ours.
#include "device.h"
#include "state.h"

namespace D3D {
struct PrivateData;
}
using namespace D3D;

// Three of the names are public ones of the kit: the program's section .XTLID numbers the public names that were linked, in the order of the alphabet, and has
// g_Device (0x80001), g_NoChip (0x80002) and D3D__pDevice (0x80003), then D3DBaseTexture_GetLevelCount (0x8000c). So the true names of the first two stand in
// front of D3D__pDevice in the alphabet; which they are the program does not say.
// An open table of the kit's numbers (work/xbox/libnames.tsv, "xtlid") calls them D3D__Device and D3D__NullHardware, which fits.
// The four that the game's own code uses too, D3D__IndexData to D3D__RenderState, are not on that list. The game's header and this one must call them the same,
// or the linker does not bring the two together; the form with two underscores is that of D3D__pDevice. D3D__IndexData is our name.

// Three tables that nothing in the program reads (0x32ee70 to 0x32eecf). The names are ours, and what they were for is not known: the first two lie as the
// processor's vector instructions want it and could turn a color of 0.0 to 1.0 into one of 0 to 255. That they belong into this file is a guess from their
// place, between a variable of lazystate.cpp and those of capture.cpp.
__declspec(align(16)) float g_UnreadOnes[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
__declspec(align(16)) float g_UnreadColorScales[4] = { 255.0f, 255.0f, 255.0f, 255.0f };
DWORD g_UnreadNibbles[16] = {               // each half byte, eight times
    0x00000000, 0x11111111, 0x22222222, 0x33333333, 0x44444444, 0x55555555, 0x66666666, 0x77777777,
    0x88888888, 0x99999999, 0xaaaaaaaa, 0xbbbbbbbb, 0xcccccccc, 0xdddddddd, 0xeeeeeeee, 0xffffffff
};

// With a value of 0 they would go into the common .bss (segments.h). The program has them behind the tables of D3D, as memory without a value; so they are sent
// there by name.
#pragma data_seg("D3D_URW")

namespace D3D {
__declspec(align(16)) float g_VertexShaderConstants[192][4] = { 0 };       // ours: a copy of what the chip's constants hold
DWORD g_NoChannel[2] = { 0 };               // ours: stands in for the channel's registers Put and Get when there is no chip (KickOff in pusher.cpp)
DWORD g_AvInfo = 0;                         // the cable and the kind of television, as the kernel says it (AV_ in mpmode.cpp); 0: not asked yet
void *g_NvBase = NULL;                      // ours: the chip's registers, once more
BOOL g_NoChip = FALSE;                      // ours: for a test of the program without the chip. Nothing in this program sets it
}

extern "C" {
WORD *D3D__IndexData = NULL;                // ours: the indices of the index buffer that is set
DWORD D3D__DirtyFlags = 0;                  // what must be sent to the chip again before the next drawing: D3DDIRTYFLAG_
DWORD D3D__TextureState[4][32] = { 0 };     // the game's own code reads and writes these as well
DWORD D3D__RenderState[D3DRS_DONOTCULLUNCOMPRESSED + 1] = { 0 };
CDevice *D3D__pDevice = NULL;
}

namespace D3D {
CDevice g_Device = { 0 };                  // the only one; D3D__pDevice points to it
PrivateData *g_pPrivateData = NULL;         // what the game hung on its resources (resource.cpp): a list
Stream g_Stream[16] = { 0 };
VertexShader g_PassthroughShader = { 0 };   // ours: cleared by CDevice::Init, which sets its Flags; nothing else in this program uses it
VertexShader g_SelectedFixedFunctionShader = { 0 };         // ours: what stands in for a shader when the game sets a vertex format instead of one (D3DDevice_SetVertexShader)
}
