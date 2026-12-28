// Direct3D, mpmode.cpp: what television is connected, by which cable, and in what mode it can be used. 0x18abdc to 0x18af18.
// SetVideoMode looks in g_DisplayModes for a mode that fits the television, the cable and what the game asks for. The mode is only noted down; the first swap
// switches it on (SwapFirstFlip in present.cpp).
// This game asks for 640 x 480 with D3DPRESENTFLAG_10X11PIXELASPECTRATIO (0x100) alone and names no refresh rate (d3dStart in xbox/src/pc/d3d_device.c).
// GetPresentFlagsFromAvInfo, GetDisplayCapabilities and GetTableForCurrentAvInfo were written with their text in the reference read before; SetVideoMode is
// written from the program.
// (The reference is the decompilation of Jet Set Radio Future: libs/README.md, "Where the text comes from".)
#include "miniport.h"
#pragma optimize("s", on)

// The answer of the kernel (g_AvInfo), and DISPLAYMODE::AvInfo; device.h has three more bits. In the answer a bit says what the television can do, in the table
// what the mode is.
#define AV_STANDARD_MASK 0x0000ff00         // the kind of television: NTSC, PAL ...
#define AV_FLAGS_WIDESCREEN 0x00010000
#define AV_FLAGS_10x11PAR 0x02000000        // the pixels are narrower than high, 10 to 11
#define AV_QUERY_AV_CAPABILITIES 6          // for AvSendTVEncoderOption

// What the game asks for (D3DPRESENT_PARAMETERS::Flags) and is told (D3DDISPLAYMODE::Flags)
#define D3DPRESENTFLAG_WIDESCREEN 0x00000010
#define D3DPRESENTFLAG_INTERLACED 0x00000020
#define D3DPRESENTFLAG_PROGRESSIVE 0x00000040
#define D3DPRESENTFLAG_FIELD 0x00000080     // the buffers hold one field each, half the lines
#define D3DPRESENTFLAG_10X11PIXELASPECTRATIO 0x00000100

namespace D3D {

struct DISPLAYMODE { DWORD AvInfo; WORD Width, Height; DWORD DisplayMode; };       // DisplayMode: the kernel's number; its highest two bits are DISPLAY_FIELD_ (miniport.h)
DWORD WINAPI GetColorBits(DWORD Format);

// Every mode that Direct3D can show: for which television and which cable, how many pixels and lines, and by what number the kernel knows it
// (AvSetDisplayMode).
// They are sorted by the kind of television, and for each by the cable: first those that need lines of their own, then PACK_ANY for all others.
// GetTableForCurrentAvInfo looks for the first that fits, SetVideoMode goes on from there.
#define NTSC_M 0x0100                       // the kinds of television: North America, Japan, Europe
#define NTSC_J 0x0200
#define PAL_I 0x0300
#define PACK_ANY 0x00                       // the cables. The program does not say which one has the number 3; ShutdownNotification (interrupt.cpp) treats it like that of a VGA monitor
#define PACK_3 0x03
#define PACK_HDTV 0x04
#define PACK_VGA 0x05
#define R60 AV_FLAGS_60HZ                   // frames or fields in a second
#define R50 0x00800000
#define INTERLACED AV_FLAGS_INTERLACED      // all lines are drawn, but shown in two fields
#define FIELD AV_FLAGS_FIELD                // only half the lines are drawn each time
#define P480 0x00080000                     // the modes of a high-definition television
#define P720 0x00020000
#define I1080 0x00040000
#define WIDE AV_FLAGS_WIDESCREEN
#define NARROW AV_FLAGS_10x11PAR            // the pixels are narrower than high
extern const DISPLAYMODE g_DisplayModes[185] = {
    { NTSC_M | PACK_VGA | R60, 640, 480, 0xc0060601 },
    { NTSC_M | PACK_VGA | R60 | INTERLACED, 640, 480, 0xc0050502 },
    { NTSC_M | PACK_VGA | R60, 800, 600, 0xc0030303 },
    { NTSC_M | PACK_VGA | R60, 1024, 768, 0xc0040404 },
    { NTSC_M | PACK_HDTV | R60 | P480, 640, 480, 0x88070701 },
    { NTSC_M | PACK_HDTV | R60 | P480 | WIDE, 640, 480, 0x88070701 },
    { NTSC_M | PACK_HDTV | R60 | P480, 720, 480, 0x88080801 },
    { NTSC_M | PACK_HDTV | R60 | P480 | WIDE, 720, 480, 0x88080801 },
    { NTSC_M | PACK_HDTV | R60 | P480 | NARROW, 640, 480, 0x88110f01 },
    { NTSC_M | PACK_HDTV | R60 | P480 | WIDE | NARROW, 640, 480, 0x88110f01 },
    { NTSC_M | PACK_HDTV | R60 | P720 | WIDE, 1280, 720, 0x880b0a02 },
    { NTSC_M | PACK_HDTV | R60 | INTERLACED, 640, 480, 0x0801010d },
    { NTSC_M | PACK_HDTV | R60 | INTERLACED | WIDE, 640, 480, 0x1801010d },
    { NTSC_M | PACK_HDTV | R60 | INTERLACED, 720, 480, 0x0802020e },
    { NTSC_M | PACK_HDTV | R60 | INTERLACED | WIDE, 720, 480, 0x1802020e },
    { NTSC_M | PACK_HDTV | R60 | FIELD, 640, 240, 0x0801010d },
    { NTSC_M | PACK_HDTV | R60 | FIELD | WIDE, 640, 240, 0x1801010d },
    { NTSC_M | PACK_HDTV | R60 | FIELD, 720, 240, 0x0802020e },
    { NTSC_M | PACK_HDTV | R60 | FIELD | WIDE, 720, 240, 0x1802020e },
    { NTSC_M | PACK_HDTV | R60 | INTERLACED | NARROW, 640, 480, 0x080f0d12 },
    { NTSC_M | PACK_HDTV | R60 | INTERLACED | WIDE | NARROW, 640, 480, 0x180f0d12 },
    { NTSC_M | PACK_HDTV | R60 | FIELD | NARROW, 640, 240, 0x080f0d12 },
    { NTSC_M | PACK_HDTV | R60 | FIELD | WIDE | NARROW, 640, 240, 0x180f0d12 },
    { NTSC_M | PACK_HDTV | R60 | INTERLACED | I1080 | WIDE, 1920, 1080, 0x880e0c03 },
    { NTSC_M | PACK_HDTV | R60 | FIELD | I1080 | WIDE, 1920, 540, 0x880e0c03 },
    { NTSC_M | PACK_3 | R60 | INTERLACED, 640, 480, 0x20010101 },
    { NTSC_M | PACK_3 | R60 | INTERLACED | WIDE, 640, 480, 0x30010101 },
    { NTSC_M | PACK_3 | R60 | INTERLACED, 720, 480, 0x20020202 },
    { NTSC_M | PACK_3 | R60 | INTERLACED | WIDE, 720, 480, 0x30020202 },
    { NTSC_M | PACK_3 | R60 | FIELD, 640, 240, 0x20010101 },
    { NTSC_M | PACK_3 | R60 | FIELD | WIDE, 640, 240, 0x30010101 },
    { NTSC_M | PACK_3 | R60 | FIELD, 720, 240, 0x20020202 },
    { NTSC_M | PACK_3 | R60 | FIELD | WIDE, 720, 240, 0x30020202 },
    { NTSC_M | PACK_3 | R60 | INTERLACED | NARROW, 640, 480, 0x200f0d0f },
    { NTSC_M | PACK_3 | R60 | INTERLACED | WIDE | NARROW, 640, 480, 0x300f0d0f },
    { NTSC_M | PACK_3 | R60 | FIELD | NARROW, 640, 240, 0x200f0d0f },
    { NTSC_M | PACK_3 | R60 | FIELD | WIDE | NARROW, 640, 240, 0x300f0d0f },
    { NTSC_M | PACK_ANY | R60 | INTERLACED, 640, 480, 0x04010101 },
    { NTSC_M | PACK_ANY | R60 | INTERLACED | WIDE, 640, 480, 0x14010101 },
    { NTSC_M | PACK_ANY | R60 | INTERLACED, 720, 480, 0x04020202 },
    { NTSC_M | PACK_ANY | R60 | INTERLACED | WIDE, 720, 480, 0x14020202 },
    { NTSC_M | PACK_ANY | R60 | FIELD, 640, 240, 0x04010101 },
    { NTSC_M | PACK_ANY | R60 | FIELD | WIDE, 640, 240, 0x14010101 },
    { NTSC_M | PACK_ANY | R60 | FIELD, 720, 240, 0x04020202 },
    { NTSC_M | PACK_ANY | R60 | FIELD | WIDE, 720, 240, 0x14020202 },
    { NTSC_M | PACK_ANY | R60 | INTERLACED | NARROW, 640, 480, 0x040f0d0f },
    { NTSC_M | PACK_ANY | R60 | INTERLACED | WIDE | NARROW, 640, 480, 0x140f0d0f },
    { NTSC_M | PACK_ANY | R60 | FIELD | NARROW, 640, 240, 0x040f0d0f },
    { NTSC_M | PACK_ANY | R60 | FIELD | WIDE | NARROW, 640, 240, 0x140f0d0f },
    { NTSC_J | PACK_HDTV | R60 | P480, 640, 480, 0x88070701 },
    { NTSC_J | PACK_HDTV | R60 | P480 | WIDE, 640, 480, 0x88070701 },
    { NTSC_J | PACK_HDTV | R60 | P480, 720, 480, 0x88080801 },
    { NTSC_J | PACK_HDTV | R60 | P480 | WIDE, 720, 480, 0x88080801 },
    { NTSC_J | PACK_HDTV | R60 | P480 | NARROW, 640, 480, 0x88110f01 },
    { NTSC_J | PACK_HDTV | R60 | P480 | WIDE | NARROW, 640, 480, 0x88110f01 },
    { NTSC_J | PACK_HDTV | R60 | P720 | WIDE, 1280, 720, 0x880b0a02 },
    { NTSC_J | PACK_HDTV | R60 | INTERLACED, 640, 480, 0x0801010d },
    { NTSC_J | PACK_HDTV | R60 | INTERLACED | WIDE, 640, 480, 0x1801010d },
    { NTSC_J | PACK_HDTV | R60 | INTERLACED, 720, 480, 0x0802020e },
    { NTSC_J | PACK_HDTV | R60 | INTERLACED | WIDE, 720, 480, 0x1802020e },
    { NTSC_J | PACK_HDTV | R60 | FIELD, 640, 240, 0x0801010d },
    { NTSC_J | PACK_HDTV | R60 | FIELD | WIDE, 640, 240, 0x1801010d },
    { NTSC_J | PACK_HDTV | R60 | FIELD, 720, 240, 0x0802020e },
    { NTSC_J | PACK_HDTV | R60 | FIELD | WIDE, 720, 240, 0x1802020e },
    { NTSC_J | PACK_HDTV | R60 | INTERLACED | NARROW, 640, 480, 0x080f0d12 },
    { NTSC_J | PACK_HDTV | R60 | INTERLACED | WIDE | NARROW, 640, 480, 0x180f0d12 },
    { NTSC_J | PACK_HDTV | R60 | FIELD | NARROW, 640, 240, 0x080f0d12 },
    { NTSC_J | PACK_HDTV | R60 | FIELD | WIDE | NARROW, 640, 240, 0x180f0d12 },
    { NTSC_J | PACK_HDTV | R60 | INTERLACED | I1080 | WIDE, 1920, 1080, 0x880e0c03 },
    { NTSC_J | PACK_HDTV | R60 | FIELD | I1080 | WIDE, 1920, 540, 0x880e0c03 },
    { NTSC_J | PACK_3 | R60 | INTERLACED, 640, 480, 0x20010103 },
    { NTSC_J | PACK_3 | R60 | INTERLACED | WIDE, 640, 480, 0x30010103 },
    { NTSC_J | PACK_3 | R60 | INTERLACED, 720, 480, 0x20020204 },
    { NTSC_J | PACK_3 | R60 | INTERLACED | WIDE, 720, 480, 0x30020204 },
    { NTSC_J | PACK_3 | R60 | FIELD, 640, 240, 0x20010103 },
    { NTSC_J | PACK_3 | R60 | FIELD | WIDE, 640, 240, 0x30010103 },
    { NTSC_J | PACK_3 | R60 | FIELD, 720, 240, 0x20020204 },
    { NTSC_J | PACK_3 | R60 | FIELD | WIDE, 720, 240, 0x30020204 },
    { NTSC_J | PACK_3 | R60 | INTERLACED | NARROW, 640, 480, 0x200f0d10 },
    { NTSC_J | PACK_3 | R60 | INTERLACED | WIDE | NARROW, 640, 480, 0x300f0d10 },
    { NTSC_J | PACK_3 | R60 | FIELD | NARROW, 640, 240, 0x200f0d10 },
    { NTSC_J | PACK_3 | R60 | FIELD | WIDE | NARROW, 640, 240, 0x300f0d10 },
    { NTSC_J | PACK_ANY | R60 | INTERLACED, 640, 480, 0x04010103 },
    { NTSC_J | PACK_ANY | R60 | INTERLACED | WIDE, 640, 480, 0x14010103 },
    { NTSC_J | PACK_ANY | R60 | INTERLACED, 720, 480, 0x04020204 },
    { NTSC_J | PACK_ANY | R60 | INTERLACED | WIDE, 720, 480, 0x14020204 },
    { NTSC_J | PACK_ANY | R60 | FIELD, 640, 240, 0x04010103 },
    { NTSC_J | PACK_ANY | R60 | FIELD | WIDE, 640, 240, 0x14010103 },
    { NTSC_J | PACK_ANY | R60 | FIELD, 720, 240, 0x04020204 },
    { NTSC_J | PACK_ANY | R60 | FIELD | WIDE, 720, 240, 0x14020204 },
    { NTSC_J | PACK_ANY | R60 | INTERLACED | NARROW, 640, 480, 0x040f0d10 },
    { NTSC_J | PACK_ANY | R60 | INTERLACED | WIDE | NARROW, 640, 480, 0x140f0d10 },
    { NTSC_J | PACK_ANY | R60 | FIELD | NARROW, 640, 240, 0x040f0d10 },
    { NTSC_J | PACK_ANY | R60 | FIELD | WIDE | NARROW, 640, 240, 0x140f0d10 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED, 640, 480, 0x48030314 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED | WIDE, 640, 480, 0x58030314 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED, 720, 480, 0x48040415 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED | WIDE, 720, 480, 0x58040415 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED, 640, 576, 0x48050516 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED | WIDE, 640, 576, 0x58050516 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED, 720, 576, 0x48060617 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED | WIDE, 720, 576, 0x58060617 },
    { PAL_I | PACK_HDTV | R50 | FIELD, 640, 288, 0x48050516 },
    { PAL_I | PACK_HDTV | R50 | FIELD | WIDE, 640, 288, 0x58050516 },
    { PAL_I | PACK_HDTV | R50 | FIELD, 720, 288, 0x48060617 },
    { PAL_I | PACK_HDTV | R50 | FIELD | WIDE, 720, 288, 0x58060617 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED | NARROW, 640, 480, 0x48100e18 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED | WIDE | NARROW, 640, 480, 0x58100e18 },
    { PAL_I | PACK_HDTV | R50 | INTERLACED | NARROW, 640, 576, 0x4812101d },
    { PAL_I | PACK_HDTV | R50 | INTERLACED | WIDE | NARROW, 640, 576, 0x5812101d },
    { PAL_I | PACK_HDTV | R50 | FIELD | NARROW, 640, 288, 0x4812101d },
    { PAL_I | PACK_HDTV | R50 | FIELD | WIDE | NARROW, 640, 288, 0x5812101d },
    { PAL_I | PACK_HDTV | R60 | INTERLACED, 640, 480, 0x08010119 },
    { PAL_I | PACK_HDTV | R60 | INTERLACED | WIDE, 640, 480, 0x18010119 },
    { PAL_I | PACK_HDTV | R60 | INTERLACED, 720, 480, 0x0802021a },
    { PAL_I | PACK_HDTV | R60 | INTERLACED | WIDE, 720, 480, 0x1802021a },
    { PAL_I | PACK_HDTV | R60 | FIELD, 640, 240, 0x08010119 },
    { PAL_I | PACK_HDTV | R60 | FIELD | WIDE, 640, 240, 0x18010119 },
    { PAL_I | PACK_HDTV | R60 | FIELD, 720, 240, 0x0802021a },
    { PAL_I | PACK_HDTV | R60 | FIELD | WIDE, 720, 240, 0x1802021a },
    { PAL_I | PACK_HDTV | R60 | INTERLACED | NARROW, 640, 480, 0x080f0d1b },
    { PAL_I | PACK_HDTV | R60 | INTERLACED | WIDE | NARROW, 640, 480, 0x180f0d1b },
    { PAL_I | PACK_HDTV | R60 | FIELD | NARROW, 640, 240, 0x080f0d1b },
    { PAL_I | PACK_HDTV | R60 | FIELD | WIDE | NARROW, 640, 240, 0x180f0d1b },
    { PAL_I | PACK_3 | R50 | INTERLACED, 640, 480, 0x60030307 },
    { PAL_I | PACK_3 | R50 | INTERLACED | WIDE, 640, 480, 0x70030307 },
    { PAL_I | PACK_3 | R50 | INTERLACED, 720, 480, 0x60040408 },
    { PAL_I | PACK_3 | R50 | INTERLACED | WIDE, 720, 480, 0x70040408 },
    { PAL_I | PACK_3 | R50 | INTERLACED, 640, 576, 0x60050509 },
    { PAL_I | PACK_3 | R50 | INTERLACED | WIDE, 640, 576, 0x70050509 },
    { PAL_I | PACK_3 | R50 | INTERLACED, 720, 576, 0x6006060a },
    { PAL_I | PACK_3 | R50 | INTERLACED | WIDE, 720, 576, 0x7006060a },
    { PAL_I | PACK_3 | R50 | FIELD, 640, 288, 0x60050509 },
    { PAL_I | PACK_3 | R50 | FIELD | WIDE, 640, 288, 0x70050509 },
    { PAL_I | PACK_3 | R50 | FIELD, 720, 288, 0x6006060a },
    { PAL_I | PACK_3 | R50 | FIELD | WIDE, 720, 288, 0x7006060a },
    { PAL_I | PACK_3 | R50 | INTERLACED | NARROW, 640, 480, 0x60100e13 },
    { PAL_I | PACK_3 | R50 | INTERLACED | WIDE | NARROW, 640, 480, 0x70100e13 },
    { PAL_I | PACK_3 | R50 | INTERLACED | NARROW, 640, 576, 0x6012101c },
    { PAL_I | PACK_3 | R50 | INTERLACED | WIDE | NARROW, 640, 576, 0x7012101c },
    { PAL_I | PACK_3 | R50 | FIELD | NARROW, 640, 288, 0x6012101c },
    { PAL_I | PACK_3 | R50 | FIELD | WIDE | NARROW, 640, 288, 0x7012101c },
    { PAL_I | PACK_3 | R60 | INTERLACED, 640, 480, 0x2001010b },
    { PAL_I | PACK_3 | R60 | INTERLACED | WIDE, 640, 480, 0x3001010b },
    { PAL_I | PACK_3 | R60 | INTERLACED, 720, 480, 0x2002020c },
    { PAL_I | PACK_3 | R60 | INTERLACED | WIDE, 720, 480, 0x3002020c },
    { PAL_I | PACK_3 | R60 | FIELD, 640, 240, 0x2001010b },
    { PAL_I | PACK_3 | R60 | FIELD | WIDE, 640, 240, 0x3001010b },
    { PAL_I | PACK_3 | R60 | FIELD, 720, 240, 0x2002020c },
    { PAL_I | PACK_3 | R60 | FIELD | WIDE, 720, 240, 0x3002020c },
    { PAL_I | PACK_3 | R60 | INTERLACED | NARROW, 640, 480, 0x200f0d11 },
    { PAL_I | PACK_3 | R60 | INTERLACED | WIDE | NARROW, 640, 480, 0x300f0d11 },
    { PAL_I | PACK_3 | R60 | FIELD | NARROW, 640, 240, 0x200f0d11 },
    { PAL_I | PACK_3 | R60 | FIELD | WIDE | NARROW, 640, 240, 0x300f0d11 },
    { PAL_I | PACK_ANY | R50 | INTERLACED, 640, 480, 0x44030307 },
    { PAL_I | PACK_ANY | R50 | INTERLACED | WIDE, 640, 480, 0x54030307 },
    { PAL_I | PACK_ANY | R50 | INTERLACED, 720, 480, 0x44040408 },
    { PAL_I | PACK_ANY | R50 | INTERLACED | WIDE, 720, 480, 0x54040408 },
    { PAL_I | PACK_ANY | R50 | INTERLACED, 640, 576, 0x44050509 },
    { PAL_I | PACK_ANY | R50 | INTERLACED | WIDE, 640, 576, 0x54050509 },
    { PAL_I | PACK_ANY | R50 | INTERLACED, 720, 576, 0x4406060a },
    { PAL_I | PACK_ANY | R50 | INTERLACED | WIDE, 720, 576, 0x5406060a },
    { PAL_I | PACK_ANY | R50 | FIELD, 640, 288, 0x44050509 },
    { PAL_I | PACK_ANY | R50 | FIELD | WIDE, 640, 288, 0x54050509 },
    { PAL_I | PACK_ANY | R50 | FIELD, 720, 288, 0x4406060a },
    { PAL_I | PACK_ANY | R50 | FIELD | WIDE, 720, 288, 0x5406060a },
    { PAL_I | PACK_ANY | R50 | INTERLACED | NARROW, 640, 480, 0x44100e13 },
    { PAL_I | PACK_ANY | R50 | INTERLACED | WIDE | NARROW, 640, 480, 0x54100e13 },
    { PAL_I | PACK_ANY | R50 | INTERLACED | NARROW, 640, 576, 0x4412101c },
    { PAL_I | PACK_ANY | R50 | INTERLACED | WIDE | NARROW, 640, 576, 0x5412101c },
    { PAL_I | PACK_ANY | R50 | FIELD | NARROW, 640, 288, 0x4412101c },
    { PAL_I | PACK_ANY | R50 | FIELD | WIDE | NARROW, 640, 288, 0x5412101c },
    { PAL_I | PACK_ANY | R60 | INTERLACED, 640, 480, 0x0401010b },
    { PAL_I | PACK_ANY | R60 | INTERLACED | WIDE, 640, 480, 0x1401010b },
    { PAL_I | PACK_ANY | R60 | INTERLACED, 720, 480, 0x0402020c },
    { PAL_I | PACK_ANY | R60 | INTERLACED | WIDE, 720, 480, 0x1402020c },
    { PAL_I | PACK_ANY | R60 | FIELD, 640, 240, 0x0401010b },
    { PAL_I | PACK_ANY | R60 | FIELD | WIDE, 640, 240, 0x1401010b },
    { PAL_I | PACK_ANY | R60 | FIELD, 720, 240, 0x0402020c },
    { PAL_I | PACK_ANY | R60 | FIELD | WIDE, 720, 240, 0x1402020c },
    { PAL_I | PACK_ANY | R60 | INTERLACED | NARROW, 640, 480, 0x040f0d11 },
    { PAL_I | PACK_ANY | R60 | INTERLACED | WIDE | NARROW, 640, 480, 0x140f0d11 },
    { PAL_I | PACK_ANY | R60 | FIELD | NARROW, 640, 240, 0x040f0d11 },
    { PAL_I | PACK_ANY | R60 | FIELD | WIDE | NARROW, 640, 240, 0x140f0d11 },
    { 0xffffffff, 0, 0, 0x00000000 }       // the end
};
#undef PACK_3
#undef PACK_ANY
extern DWORD g_AvInfo;                      // 0x18fd18, ours: the answer of the kernel, asked for once

// Turns the bits of a mode (AV_FLAGS_) into those that the game knows (D3DPRESENTFLAG_).
DWORD WINAPI CMiniport::GetPresentFlagsFromAvInfo(DWORD AvInfo)
{
    DWORD Flags = 0;

    if (AvInfo & AV_FLAGS_WIDESCREEN)
        Flags |= D3DPRESENTFLAG_WIDESCREEN;
    if (AvInfo & AV_FLAGS_INTERLACED)
        Flags |= D3DPRESENTFLAG_INTERLACED;
    else if (AvInfo & AV_FLAGS_FIELD)
        Flags |= D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_FIELD;
    else
        Flags |= D3DPRESENTFLAG_PROGRESSIVE;
    if (AvInfo & AV_FLAGS_10x11PAR)
        Flags |= D3DPRESENTFLAG_10X11PIXELASPECTRATIO;
    return Flags;
}

// The cable, the kind of television and what it can do. The kernel is asked only until it has answered once, so a cable that is changed later is not noticed here.
DWORD WINAPI CMiniport::GetDisplayCapabilities()
{
    if (!g_AvInfo)
        AvSendTVEncoderOption(NULL, AV_QUERY_AV_CAPABILITIES, 0, &g_AvInfo);
    return g_AvInfo;
}

// Finds the first mode in the table that fits this television and this cable. If none fits, the result is the last line, the end mark.
const DISPLAYMODE *WINAPI GetTableForCurrentAvInfo()
{
    DWORD SystemAvInfo = CMiniport::GetDisplayCapabilities();
    ULONG AvRegion = SystemAvInfo & AV_STANDARD_MASK;
    ULONG AvPack = SystemAvInfo & AV_PACK_MASK;
    const DISPLAYMODE *pMode;
    DWORD i, c = ARRAYSIZE(g_DisplayModes);

    for (i = 0; i < c; i++) {
        pMode = &g_DisplayModes[i];
        if ((pMode->AvInfo & AV_STANDARD_MASK) == AvRegion)
            break;
    }
    for (; i < c; i++) {
        pMode = &g_DisplayModes[i];

        DWORD ModeAvPack = pMode->AvInfo & AV_PACK_MASK;
        if (!ModeAvPack || ModeAvPack == AvPack)
            break;
    }
    return pMode;
}

#define AV_PACK_HDTV 4
#define AV_FLAGS_HDTV_MASK 0xe0000          // P480, P720 and I1080 of the table
#define AV_FLAGS_HDTV_720p_1080i 0x60000
#define AV_FLAGS_50HZ 0x800000
#define AV_FLAGS_REFRESH_MASK 0xc00000
#define D3DPRESENTFLAG_EMULATE_REFRESH_RATE 0x00000200
#define E_FAIL 0x80004005

// Looks for a mode in the table that this television, this cable and the game's wishes agree on, and notes it down in the members at the end. Returns E_FAIL if
// there is none.
// RefreshRate 0: any. PresentationInterval is not used here. Pitch is that of the buffer that will be shown.
HRESULT CMiniport::SetVideoMode(DWORD Width, DWORD Height, DWORD RefreshRate, DWORD Flags, D3DFORMAT Format, DWORD PresentationInterval, DWORD Pitch)
{
    const DISPLAYMODE *pMode;
    DWORD Bits, Capabilities, Mode, Hdtv, AvPack, TablePack, Scan, Rates;

    Format = MapToLinearD3DFORMAT(Format);
    Bits = GetColorBits(Format);            // not used afterwards, but the program calls it
    pMode = GetTableForCurrentAvInfo();
    Capabilities = GetDisplayCapabilities();
    TablePack = pMode->AvInfo & AV_PACK_MASK;
    Hdtv = 0;
    AvPack = Capabilities & AV_PACK_MASK;
    Rates = Capabilities & AV_FLAGS_REFRESH_MASK;
    Scan = Flags & (D3DPRESENTFLAG_INTERLACED | D3DPRESENTFLAG_PROGRESSIVE);
    if (Flags & D3DPRESENTFLAG_FIELD)
        Scan &= ~D3DPRESENTFLAG_INTERLACED;
    if (AvPack == AV_PACK_HDTV)
        Hdtv = Capabilities & AV_FLAGS_HDTV_MASK;

    // Rates becomes the rate that the mode must have. With D3DPRESENTFLAG_EMULATE_REFRESH_RATE a game can have 60 frames a second on a television with 50, and
    // the other way round: then the chip's timer makes the vertical blanks, every m_VBlankTime nanoseconds (ServiceTimerInterrupt), and those of the television
    // are not counted (ServiceDpc).
    switch (RefreshRate) {
    case 60:
        if ((Flags & D3DPRESENTFLAG_EMULATE_REFRESH_RATE) && (Rates & AV_FLAGS_50HZ)) {
            m_VBlankTime = VBLANK_TIME_60HZ;
            m_NextVBlankTime = GetTimer() + m_VBlankTime;
            SetTimerAlarm(m_NextVBlankTime, TRUE);
            Rates = AV_FLAGS_50HZ;
        } else
            Rates = AV_FLAGS_60HZ;
        break;
    case 50:
        if ((Flags & D3DPRESENTFLAG_EMULATE_REFRESH_RATE) && (Rates & AV_FLAGS_60HZ)) {
            m_VBlankTime = VBLANK_TIME_50HZ;
            m_NextVBlankTime = GetTimer() + m_VBlankTime;
            SetTimerAlarm(m_NextVBlankTime, TRUE);
            Rates = AV_FLAGS_60HZ;
        } else
            Rates = AV_FLAGS_50HZ;
        break;
    }

    Mode = 0;
    if (AvPack) {                           // without a cable nobody sees it, and any mode will do
        // The lines for this cable stand together, so another cable means that nothing has fitted.
        for (;; pMode++) {
            DWORD Info = pMode->AvInfo;

            if ((Info & AV_PACK_MASK) != TablePack)
                return E_FAIL;
            if (AvPack == AV_PACK_HDTV && !(Hdtv & Info) && (Info & AV_FLAGS_HDTV_MASK))
                continue;                   // a high-definition mode that this television does not have
            if (pMode->Width != Width || pMode->Height != Height)
                continue;
            if (!(Info & AV_FLAGS_WIDESCREEN) != !(Flags & D3DPRESENTFLAG_WIDESCREEN))
                continue;
            if (!(pMode->AvInfo & AV_FLAGS_FIELD) != !(Flags & D3DPRESENTFLAG_FIELD))
                continue;
            if (!(pMode->AvInfo & AV_FLAGS_10x11PAR) != !(Flags & D3DPRESENTFLAG_10X11PIXELASPECTRATIO))
                continue;
            if (!(pMode->AvInfo & Rates))
                continue;
            if (!Scan || ((Scan & D3DPRESENTFLAG_INTERLACED) && (pMode->AvInfo & AV_FLAGS_INTERLACED)) || ((Scan & D3DPRESENTFLAG_PROGRESSIVE) && !(pMode->AvInfo & AV_FLAGS_INTERLACED))) {
                Mode = pMode->DisplayMode;
                if (Mode) {
                    // It fits what the game asked for. But can the television do it? 720 and 1080 lines are always wide.
                    if (!(Capabilities & Rates))
                        Mode = 0;
                    if (!(AvPack == AV_PACK_HDTV && (pMode->AvInfo & AV_FLAGS_HDTV_720p_1080i)) && (Flags & D3DPRESENTFLAG_WIDESCREEN) && !(Capabilities & AV_FLAGS_WIDESCREEN))
                        Mode = 0;
                    if (Mode)
                        break;
                }
                return E_FAIL;
            }
        }
    }
    m_Format = Format;
    m_SurfacePitch = Pitch;
    m_DisplayMode = Mode;
    m_GammaRampChanged[m_GammaRampIndex] = TRUE;
    m_CurrentAvInfo = pMode->AvInfo;
    m_FirstFlip = TRUE;
    return S_OK;
}
}
