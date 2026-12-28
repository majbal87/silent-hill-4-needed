// XGraphics, header.cpp: two functions so far. Which file the second one belongs to is not known.
typedef unsigned long DWORD;
typedef unsigned int UINT;

struct IDirect3DResource8 { DWORD Common, Data, Lock; };        // the head of every resource of the graphics chip

extern "C" void __stdcall XGSetVertexBufferHeader(UINT Length, DWORD Usage, DWORD FVF, DWORD Pool, IDirect3DResource8 *pBuffer, UINT Data)
{
    pBuffer->Common = 1;        // one user, kind 0: a vertex buffer
    pBuffer->Data = Data;
    pBuffer->Lock = 0;
}

// The picture formats of the graphics chip (D3DFORMAT). LIN: line after line, the others with mixed bits of column and row.
enum {
    D3DFMT_L8 = 0x00, D3DFMT_AL8 = 0x01, D3DFMT_A1R5G5B5 = 0x02, D3DFMT_X1R5G5B5 = 0x03, D3DFMT_A4R4G4B4 = 0x04, D3DFMT_R5G6B5 = 0x05,
    D3DFMT_A8R8G8B8 = 0x06, D3DFMT_X8R8G8B8 = 0x07, D3DFMT_P8 = 0x0b, D3DFMT_DXT2 = 0x0e, D3DFMT_DXT4 = 0x0f, D3DFMT_LIN_A1R5G5B5 = 0x10,
    D3DFMT_LIN_R5G6B5 = 0x11, D3DFMT_LIN_A8R8G8B8 = 0x12, D3DFMT_LIN_L8 = 0x13, D3DFMT_LIN_R8B8 = 0x16, D3DFMT_LIN_G8B8 = 0x17, D3DFMT_A8 = 0x19,
    D3DFMT_A8L8 = 0x1a, D3DFMT_LIN_AL8 = 0x1b, D3DFMT_LIN_X1R5G5B5 = 0x1c, D3DFMT_LIN_A4R4G4B4 = 0x1d, D3DFMT_LIN_X8R8G8B8 = 0x1e,
    D3DFMT_LIN_A8 = 0x1f, D3DFMT_LIN_A8L8 = 0x20, D3DFMT_YUY2 = 0x24, D3DFMT_UYVY = 0x25, D3DFMT_R6G5B5 = 0x27, D3DFMT_G8B8 = 0x28,
    D3DFMT_R8B8 = 0x29, D3DFMT_D24S8 = 0x2a, D3DFMT_F24S8 = 0x2b, D3DFMT_D16 = 0x2c, D3DFMT_F16 = 0x2d, D3DFMT_LIN_D24S8 = 0x2e,
    D3DFMT_LIN_F24S8 = 0x2f, D3DFMT_LIN_D16 = 0x30, D3DFMT_LIN_F16 = 0x31, D3DFMT_L16 = 0x32, D3DFMT_V16U16 = 0x33, D3DFMT_LIN_L16 = 0x35,
    D3DFMT_LIN_R6G5B5 = 0x37, D3DFMT_R5G5B5A1 = 0x38, D3DFMT_R4G4B4A4 = 0x39, D3DFMT_A8B8G8R8 = 0x3a, D3DFMT_B8G8R8A8 = 0x3b,
    D3DFMT_R8G8B8A8 = 0x3c, D3DFMT_LIN_R5G5B5A1 = 0x3d, D3DFMT_LIN_R4G4B4A4 = 0x3e, D3DFMT_LIN_A8B8G8R8 = 0x3f, D3DFMT_LIN_B8G8R8A8 = 0x40,
    D3DFMT_LIN_R8G8B8A8 = 0x41
};

// How many bytes one point takes. YUY2 and UYVY keep two points in four bytes; the original counts four for them. 0: not known.
extern "C" DWORD __stdcall XGBytesPerPixelFromFormat(DWORD Format)
{
    switch (Format) {
    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_A8B8G8R8: case D3DFMT_B8G8R8A8: case D3DFMT_R8G8B8A8:
    case D3DFMT_LIN_A8R8G8B8: case D3DFMT_LIN_X8R8G8B8: case D3DFMT_LIN_A8B8G8R8: case D3DFMT_LIN_B8G8R8A8: case D3DFMT_LIN_R8G8B8A8:
    case D3DFMT_D24S8: case D3DFMT_F24S8: case D3DFMT_LIN_D24S8: case D3DFMT_LIN_F24S8:
    case D3DFMT_V16U16: case D3DFMT_YUY2: case D3DFMT_UYVY:
        return 4;
    case D3DFMT_R5G6B5: case D3DFMT_R6G5B5: case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_R4G4B4A4: case D3DFMT_R5G5B5A1:
    case D3DFMT_LIN_R5G6B5: case D3DFMT_LIN_R6G5B5: case D3DFMT_LIN_X1R5G5B5: case D3DFMT_LIN_A1R5G5B5: case D3DFMT_LIN_A4R4G4B4: case D3DFMT_LIN_R4G4B4A4: case D3DFMT_LIN_R5G5B5A1:
    case D3DFMT_R8B8: case D3DFMT_G8B8: case D3DFMT_A8L8: case D3DFMT_L16: case D3DFMT_LIN_R8B8: case D3DFMT_LIN_G8B8: case D3DFMT_LIN_A8L8: case D3DFMT_LIN_L16:
    case D3DFMT_D16: case D3DFMT_F16: case D3DFMT_LIN_D16: case D3DFMT_LIN_F16:
        return 2;
    case D3DFMT_L8: case D3DFMT_AL8: case D3DFMT_A8: case D3DFMT_P8: case D3DFMT_LIN_L8: case D3DFMT_LIN_AL8: case D3DFMT_LIN_A8:
    case D3DFMT_DXT2: case D3DFMT_DXT4:
        return 1;
    }
    return 0;
}
