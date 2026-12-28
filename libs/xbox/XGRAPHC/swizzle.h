// The order in which the graphics chip keeps most images ("swizzled"): the place of a pixel is made of the bits of its column and of its row in turn,
// the column's lowest bit first. So pixels that are near each other in the image are also near each other in memory. An image of 8 by 8 begins: (0,0)
// (1,0) (0,1) (1,1) (2,0) (3,0) (2,1) (3,1). If one side is longer, its upper bits stand alone at the end. Here are the walk over such an image and
// what the functions of swizzle.cpp hand to each other.
// The names of the types, their fields and the helpers are ours: the program holds none, and the reference does not have this part.
#include "segments.h"

typedef unsigned long DWORD;
typedef unsigned int UINT;
typedef unsigned short WORD;
typedef unsigned char BYTE;

struct RECT { long left, top, right, bottom; };
struct POINT { long x, y; };

// In header.cpp: the place of the lowest bit that is set, for a power of two its logarithm.
DWORD __fastcall Log2(DWORD Value);

// Walks over the pixels of a swizzled image. A mask holds the bits of the place that belong to one direction.
// The functions stand in the class: XGSwizzleRect reads Height again after the constructor, though the constructor leaves edx alone. This
// compiler makes use of such knowledge for the ordinary functions of a file, but not for inline ones.
class Swizzler {
public:
    UINT m_Width, m_Height, m_Depth;        // the size of the image
    UINT m_MaskU, m_MaskV, m_MaskW;         // the bits that belong to column, row and layer
    UINT m_u, m_v, m_w;                     // where we are, already spread over the mask

    Swizzler()
    {
        m_Width = 0;
        m_Height = 0;
        m_Depth = 0;
        m_MaskU = 0;
        m_MaskV = 0;
        m_MaskW = 0;
        m_u = 0;
        m_v = 0;
        m_w = 0;
    }

    // Deals the bits of a place out in turns: column, row, layer, as long as each direction still needs one.
    void Init(UINT Width, UINT Height, UINT Depth)
    {
        m_Width = Width;
        m_Height = Height;
        m_Depth = Depth;
        m_MaskU = 0;
        m_MaskV = 0;
        m_MaskW = 0;
        m_u = 0;
        m_v = 0;
        m_w = 0;

        UINT Bit = 1;
        UINT Size = 1;
        UINT Used;

        do {
            Used = 0;
            if (Size < Width) {
                m_MaskU |= Bit;
                Used = Bit <<= 1;
            }
            if (Size < Height) {
                m_MaskV |= Bit;
                Used = Bit <<= 1;
            }
            if (Size < Depth) {
                m_MaskW |= Bit;
                Used = Bit <<= 1;
            }
            Size <<= 1;
        } while (Used);
    }

    // Spreads the bits of a column over the places of the mask.
    UINT SwizzleU(UINT num)
    {
        UINT r = 0;

        for (UINT i = 1; i <= m_MaskU; i <<= 1) {
            if (m_MaskU & i)
                r |= num & i;
            else
                num <<= 1;
        }
        return r;
    }

    // The same for a row.
    UINT SwizzleV(UINT num)
    {
        UINT r = 0;

        for (UINT i = 1; i <= m_MaskV; i <<= 1) {
            if (m_MaskV & i)
                r |= num & i;
            else
                num <<= 1;
        }
        return r;
    }

    // The place of the pixel where we are, for an image of one layer.
    UINT Place() { return m_u | m_v; }

    // One column or row further. Taking the mask away is the same as adding 1 where the carry runs through the bits of the other direction.
    UINT IncU() { return m_u = (m_u - m_MaskU) & m_MaskU; }
    UINT IncV() { return m_v = (m_v - m_MaskV) & m_MaskV; }
};

// One task: to copy a rectangle between an image in lines and a swizzled one. The X and Y of each side say where the rectangle begins,
// the Block fields which part of it to copy now.
struct SwizzleJob {
    SwizzleJob() {}             // written out for the compiler, and our guess: else it puts XGSwizzleRect behind XGUnswizzleRect in the file

    BYTE *pSource;              // 0x00
    DWORD Pitch;                // 0x04  bytes from line to line, in the image that is kept in lines
    DWORD SourceX, SourceY;     // 0x08
    DWORD Width, Height;        // 0x10  what is still to copy
    BYTE *pDest;                // 0x18
    DWORD TextureWidth, TextureHeight;  // 0x1c  the whole swizzled image
    DWORD DestY, DestX;         // 0x24
    DWORD BlockX, BlockY;       // 0x2c
    int BlockWidth;             // 0x34
    DWORD BlockHeight;          // 0x38
    DWORD BytesPerPixel;        // 0x3c
    Swizzler Swizzle;           // 0x40
    DWORD SavedMaskU, SavedMaskV;       // 0x64  the masks as they were: the copies by two pixels halve them for a while
};
