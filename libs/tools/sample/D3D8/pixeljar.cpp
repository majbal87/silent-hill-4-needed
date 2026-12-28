// Direct3D, pixeljar.cpp: one function so far, and the table it reads.
typedef unsigned long DWORD;
typedef unsigned char BYTE;
#define FMT_BITSPERPIXEL 0x3c               // in g_TextureFormat: the bits for one point
#define ARRAYSIZE(x) (sizeof(x) / sizeof((x)[0]))

namespace D3D {
extern const BYTE g_TextureFormat[];        // one entry for each D3DFORMAT

// The lengths of a line that the chip can keep in tiles.
extern const DWORD g_TilePitches[26] = {
    0x200, 0x300, 0x400, 0x500, 0x600, 0x700, 0x800, 0xa00, 0xc00, 0xe00, 0x1000, 0x1400, 0x1800,
    0x1c00, 0x2000, 0x2800, 0x3000, 0x3800, 0x4000, 0x5000, 0x6000, 0x7000, 0x8000, 0xa000, 0xc000, 0xe000
};

// The next larger length that fits; the plain length if none does.
DWORD __stdcall CalcTilePitch(DWORD Width, DWORD D3DFormat)
{
    DWORD Pitch = (Width * (g_TextureFormat[D3DFormat] & FMT_BITSPERPIXEL) / 8 + 63) & ~63;
    DWORD i;

    for (i = 0; i < ARRAYSIZE(g_TilePitches); i++)
        if (Pitch <= g_TilePitches[i])
            return g_TilePitches[i];
    return Pitch;
}
}
