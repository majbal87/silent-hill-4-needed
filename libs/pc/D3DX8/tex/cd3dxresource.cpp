/* cd3dxresource.cpp: finds a piece of data that was linked into the program. The game loads an image in this way: it calls D3DXLoadSurfaceFromResourceA (d3dx8tex.cpp). Microsoft's own part of D3DX; written anew
 * from the library's code. */
#include "cd3dxresource.h"
#include <d3dx8.h>

CD3DXResource::CD3DXResource()
{
    m_hGlobal = NULL;
    m_pData = NULL;
    m_cbData = 0;
}

CD3DXResource::~CD3DXResource()
{
    if (m_hGlobal)
        DeleteObject(m_hGlobal);
}

/* BUG (original): DeleteObject is meant for brushes and fonts, not for what LoadResource gives. Nothing is lost by it: Windows frees a resource with its program */
HRESULT CD3DXResource::Close()
{
    if (m_hGlobal)
        DeleteObject(m_hGlobal);

    m_hGlobal = NULL;
    m_pData = NULL;
    m_cbData = 0;
    return S_OK;
}

/* pResource: the name or the number, as a char * or, with bUnicode, a WCHAR *. With bBitmap it is looked for among the bitmaps first, then among the raw data (RCDATA); without, only among the raw data. A bitmap
 * lacks the first 14 bytes that a BMP file has: CD3DXImage calls that DIB */
HRESULT CD3DXResource::Open(HMODULE hModule, LPCVOID pResource, BOOL bBitmap, BOOL bUnicode)
{
    HRSRC hResource = NULL;

    if (m_hGlobal)
        Close();

    if (bUnicode) {
        if (bBitmap)
            hResource = FindResourceW(hModule, (LPCWSTR) pResource, (LPCWSTR) RT_BITMAP);
        if (!hResource)
            hResource = FindResourceW(hModule, (LPCWSTR) pResource, (LPCWSTR) RT_RCDATA);
    } else {
        if (bBitmap)
            hResource = FindResourceA(hModule, (LPCSTR) pResource, (LPCSTR) RT_BITMAP);
        if (!hResource)
            hResource = FindResourceA(hModule, (LPCSTR) pResource, (LPCSTR) RT_RCDATA);
    }

    /* Nobody looks at what GetLastError answers; perhaps a version for developers wrote it down */
    if (!hResource) {
        GetLastError();
        return D3DXERR_INVALIDDATA;
    }
    if (!(m_cbData = SizeofResource(hModule, hResource))) {
        GetLastError();
        return D3DXERR_INVALIDDATA;
    }
    if (!(m_hGlobal = LoadResource(hModule, hResource))) {
        GetLastError();
        return D3DXERR_INVALIDDATA;
    }
    if (!(m_pData = LockResource(m_hGlobal))) {
        GetLastError();
        return D3DXERR_INVALIDDATA;
    }
    return S_OK;
}
