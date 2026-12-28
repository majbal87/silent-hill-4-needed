/* cd3dxfont.h: a font of Windows as a COM object (ID3DXFont of the SDK's d3dx8core.h). It only holds the font; the text is drawn by CD3DXText (text/cd3dxtext.h), one object that all fonts of a device share.
 * The names of the class and its functions are those of d3dx8.lib (cd3dxfont.obj), the names of the members are ours. */
#ifndef CD3DXFONT_H
#define CD3DXFONT_H

#include <windows.h>
#include <d3dx8.h>

class CD3DXText;

class CD3DXFont : public ID3DXFont {
    ULONG             m_cRef;           /* +04: reference count */
    HFONT             m_hFont;          /* +08: our own, made from m_LogFont */
    LOGFONTA          m_LogFont;        /* +0c: how it was asked for */
    CD3DXText        *m_pText;          /* +48 */
    IDirect3DDevice8 *m_pDevice;        /* +4c */

public:
    CD3DXFont();
    ~CD3DXFont();
    HRESULT Initialize(IDirect3DDevice8 *pDevice, const LOGFONTA *pLogFont);

    STDMETHOD(QueryInterface)(REFIID iid, LPVOID *ppv);
    STDMETHOD_(ULONG, AddRef)();
    STDMETHOD_(ULONG, Release)();
    STDMETHOD(GetDevice)(LPDIRECT3DDEVICE8 *ppDevice);
    STDMETHOD(GetLogFont)(LOGFONTA *pLogFont);
    STDMETHOD(Begin)();
    STDMETHOD_(INT, DrawTextA)(LPCSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color);
    STDMETHOD_(INT, DrawTextW)(LPCWSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color);
    STDMETHOD(End)();
    STDMETHOD(OnLostDevice)();
    STDMETHOD(OnResetDevice)();
};

#endif
