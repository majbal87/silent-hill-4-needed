/* cd3dximage.h: an image read from a file in memory (BMP, PNG, JPEG and so on), before D3DX puts it into a surface or texture. A DDS file can hold several: then the object is the first of a list, with the smaller
 * sizes (m_pNextMip) and the other faces of a cube (m_pNextFace) behind it. Where the file has the pixels as Direct3D wants them, m_pData points into it: so the file must stay in memory as long as the object.
 * For the PC; after libs/xbox/D3DX8/tex/cd3dximage.h, which this
 * project wrote from the Xbox program. The names of the class and its functions are those of d3dx8.lib (cd3dximage.obj). The names of the members are ours; where they lie was read off the library's code. */
#ifndef CD3DXIMAGE_H
#define CD3DXIMAGE_H

#include "cd3dxcodec.h"

class CD3DXImage {
public:
    D3DFORMAT     m_Format;         /* +00 */
    void         *m_pData;          /* +04 */
    PALETTEENTRY *m_pPalette;       /* +08 */
    UINT          m_Width;          /* +0c */
    UINT          m_Height;         /* +10 */
    UINT          m_Depth;          /* +14 */
    D3DBOX        m_Box;            /* +18: the part of m_pData that is meant */
    UINT          m_RowPitch;       /* +30: bytes from one row to the next */
    UINT          m_SlicePitch;     /* +34: from one slice of a volume to the next */
    BOOL          m_bFreeData;      /* +38: does m_pData belong to us? */
    BOOL          m_bFreePalette;   /* +3c */
    BOOL          m_bLoadData;      /* +40: FALSE: only size and format are asked for */
    D3DRESOURCETYPE      m_ResourceType;    /* +44: what the file holds: a texture, a cube or a volume */
    D3DXIMAGE_FILEFORMAT m_FileFormat;      /* +48: which kind of file it was */
    CD3DXImage   *m_pNextMip;       /* +4c: the next smaller size; ours, deleted with this one */
    CD3DXImage   *m_pNextFace;      /* +50: the next face of the cube; ours too */

    CD3DXImage();
    ~CD3DXImage();

    HRESULT Initialize(D3DX_BLT *pBlt);
    HRESULT Load(const void *pData, DWORD cbData, D3DXIMAGE_INFO *pInfo, BOOL bLoadData);
    HRESULT Save(const void *pFileName, D3DXIMAGE_FILEFORMAT FileFormat, BOOL bUnicode);

private:
    HRESULT LoadBMP(const void *pData, DWORD cbData);
    HRESULT LoadDIB(const void *pData, DWORD cbData);
    HRESULT LoadJPG(const void *pData, DWORD cbData);
    HRESULT LoadTGA(const void *pData, DWORD cbData);
    HRESULT LoadPPM(const void *pData, DWORD cbData);
    HRESULT LoadPNG(const void *pData, DWORD cbData);
    HRESULT LoadDDS(const void *pData, DWORD cbData);

    HRESULT SaveDIB(HANDLE hFile, BOOL bFileHeader);
    HRESULT SaveDDS(HANDLE hFile);
};

#endif
