/* cd3dximage.h: an image read from a file in memory (BMP, PNG, JPEG and so on), before D3DX puts it into a texture.
 * The name of the file and of the class and its functions are those of the PC kit's d3dx8.lib (cd3dximage.obj). The names of the members and
 * variables are ours; where each member lies was read off the program.
 * One CD3DXImage is one image. A file with several (.dds) becomes a chain of them: m_pNextMip leads to the next smaller size, m_pNextFace from the
 * first size of one face of a cube to that of the next. */
#ifndef CD3DXIMAGE_H
#define CD3DXIMAGE_H

#include "xmem.h"

typedef unsigned char  BYTE;
typedef unsigned short WORD;
typedef unsigned long  DWORD;
typedef unsigned int   UINT;
typedef int            BOOL;
typedef long           LONG;
typedef long           HRESULT;

#define TRUE  1
#define FALSE 0
#define NULL  0

#define S_OK            ((HRESULT) 0)
#define E_NOTIMPL       ((HRESULT) 0x80004001)
#define E_FAIL          ((HRESULT) 0x80004005)
#define E_OUTOFMEMORY   ((HRESULT) 0x8007000e)
#define D3DXERR_INVALIDDATA ((HRESULT) 0x88760b59)
#define SUCCEEDED(hr)   ((HRESULT)(hr) >= 0)
#define FAILED(hr)      ((HRESULT)(hr) < 0)

/* Formats of the Xbox's Direct3D, as far as D3DX uses them. From DXT1 on: the numbers were read off CD3DXCodec::Create, the names are those of the
 * PC's formats that are coded in the same way; LIN_ for the second number of the same format follows the game's xbox_d3d.h (D3DFMT_LIN_A8R8G8B8) */
enum D3DFORMAT {
    D3DFMT_UNKNOWN  = -1,
    D3DFMT_L8       = 0x00,
    D3DFMT_A1R5G5B5 = 0x02,
    D3DFMT_X1R5G5B5 = 0x03,
    D3DFMT_A4R4G4B4 = 0x04,
    D3DFMT_R5G6B5   = 0x05,
    D3DFMT_A8R8G8B8 = 0x06,
    D3DFMT_X8R8G8B8 = 0x07,
    D3DFMT_P8       = 0x0b,
    D3DFMT_A8L8     = 0x1a,
    D3DFMT_DXT1     = 0x0c,
    D3DFMT_DXT3     = 0x0e,
    D3DFMT_DXT5     = 0x0f,
    D3DFMT_A8       = 0x19,
    D3DFMT_YUY2     = 0x24,
    D3DFMT_UYVY     = 0x25,
    D3DFMT_L6V5U5   = 0x27,
    D3DFMT_V8U8     = 0x28,
    D3DFMT_V16U16   = 0x33,
    D3DFMT_Q8W8V8U8 = 0x3a,
    /* "linear": the pixels stand row by row, not in the order that the graphics chip likes best */
    D3DFMT_LIN_A1R5G5B5 = 0x10,
    D3DFMT_LIN_R5G6B5   = 0x11,
    D3DFMT_LIN_A8R8G8B8 = 0x12,
    D3DFMT_LIN_L8       = 0x13,
    D3DFMT_LIN_V8U8     = 0x17,
    D3DFMT_LIN_X1R5G5B5 = 0x1c,
    D3DFMT_LIN_A4R4G4B4 = 0x1d,
    D3DFMT_LIN_X8R8G8B8 = 0x1e,
    D3DFMT_LIN_A8       = 0x1f,
    D3DFMT_LIN_A8L8     = 0x20,
    D3DFMT_R8G8B8   = 0x999         /* not a format of the console: only D3DX uses it for itself. The name is ours */
};

/* In the PC kit's d3dx8tex.h; the last two members of the PC are missing here */
struct D3DXIMAGE_INFO {
    UINT      Width;
    UINT      Height;
    UINT      Depth;
    UINT      MipLevels;
    D3DFORMAT Format;
};

enum D3DXIMAGE_FILEFORMAT {         /* the PC kit has these as D3DXIFF_...; the order in which Load tries them */
    D3DXIFF_BMP, D3DXIFF_PPM, D3DXIFF_DDS, D3DXIFF_JPG, D3DXIFF_PNG, D3DXIFF_TGA, D3DXIFF_DIB, D3DXIFF_COUNT
};

struct PALETTEENTRY { BYTE peRed, peGreen, peBlue, peFlags; };
struct RECT { LONG left, top, right, bottom; };

/* D3DX takes its memory from XMemAlloc; no memory is NULL here, not an exception. `static`: each file has these for itself. Without it the compiler
 * writes out public copies too, and the linker refuses a second public `operator new` beside the runtime's (LIBCMT/new.cpp), the only one that the
 * program has. How the original kept them apart the program does not show. */
static __forceinline void *operator new(unsigned int size) { return XMemAlloc(size, PNG_MEMORY); }
static __forceinline void *operator new[](unsigned int size) { return XMemAlloc(size, PNG_MEMORY); }
static __forceinline void operator delete(void *p) { if (p) XMemFree(p, PNG_MEMORY); }
static __forceinline void operator delete[](void *p) { if (p) XMemFree(p, PNG_MEMORY); }

class CD3DXImage {
public:
    D3DFORMAT     m_Format;         /* +00 */
    void         *m_pData;          /* +04: the pixels, the upper row first; may point into the file */
    UINT          m_RowPitch;       /* +08: bytes from one row to the next */
    RECT          m_Rect;           /* +0c: left and top are 0, right and bottom the size */
    PALETTEENTRY *m_pPalette;       /* +1c: 256 colours; only with D3DFMT_P8, else NULL */
    BOOL          m_bFreeData;      /* +20: does m_pData belong to us? */
    BOOL          m_bFreePalette;   /* +24: the same for m_pPalette */
    CD3DXImage   *m_pNextMip;       /* +28: the next smaller size, or NULL. The destructor frees the whole chain */
    CD3DXImage   *m_pNextFace;      /* +2c: the next face of a cube, or NULL */

    CD3DXImage();
    ~CD3DXImage();

    HRESULT Load(const void *pData, DWORD cbData, D3DXIMAGE_INFO *pInfo);

private:
    HRESULT LoadBMP(const void *pData, DWORD cbData);
    HRESULT LoadDIB(const void *pData, DWORD cbData);
    HRESULT LoadJPG(const void *pData, DWORD cbData);
    HRESULT LoadTGA(const void *pData, DWORD cbData);
    HRESULT LoadPPM(const void *pData, DWORD cbData);
    HRESULT LoadPNG(const void *pData, DWORD cbData);
    HRESULT LoadDDS(const void *pData, DWORD cbData);
};

#endif
