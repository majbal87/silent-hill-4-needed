/* cd3dxfont.cpp: a font as a COM object. Everything that draws is passed on to CD3DXText. Microsoft's own part of D3DX; written from the library's code. Nothing of it is in the game: only code that the linker
 * removed asks for it. */
#include "text/cd3dxtext.h"
#include "cd3dxfont.h"

CD3DXFont::CD3DXFont()
{
    m_cRef = 1;
    m_hFont = NULL;
    m_pText = NULL;
    m_pDevice = NULL;
}

CD3DXFont::~CD3DXFont()
{
    if (m_pText) {
        m_pText->OnDeleteFont();        /* takes the font out of the drawing context: Windows does not delete one that is in use */
        m_pText->Release();
    }
    if (m_hFont)
        DeleteObject(m_hFont);
    if (m_pDevice)
        m_pDevice->Release();
}

STDMETHODIMP CD3DXFont::QueryInterface(REFIID iid, LPVOID *ppv)
{
    if (IsEqualIID(iid, IID_ID3DXFont))
        *ppv = (ID3DXFont *) this;
    else if (IsEqualIID(iid, IID_IUnknown))
        *ppv = (IUnknown *) this;
    else
        return E_NOINTERFACE;

    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) CD3DXFont::AddRef()
{
    return ++m_cRef;
}

/* (The pragma is there only for our compiler: the library calls the function that the compiler makes for `delete` here, ours would write it out. README.md, "Three things to know") */
#pragma inline_depth(0)
STDMETHODIMP_(ULONG) CD3DXFont::Release()
{
    if (--m_cRef == 0) {
        delete this;
        return 0;
    }
    return m_cRef;
}
#pragma inline_depth()

/* The second step of making a font (D3DXCreateFontIndirect). If it fails the caller deletes the object, and the destructor clears away what was made */
HRESULT CD3DXFont::Initialize(IDirect3DDevice8 *pDevice, const LOGFONTA *pLogFont)
{
    HRESULT hr;

    if (!pDevice || !pLogFont)
        return D3DERR_INVALIDCALL;
    if (FAILED(hr = CD3DXText::Create(pDevice, &m_pText)))
        return hr;
    if (!(m_hFont = CreateFontIndirectA(pLogFont)))
        return E_OUTOFMEMORY;
    m_pDevice = pDevice;
    m_pDevice->AddRef();
    m_LogFont = *pLogFont;
    return S_OK;
}

STDMETHODIMP CD3DXFont::GetDevice(LPDIRECT3DDEVICE8 *ppDevice)
{
    if (!ppDevice)
        return D3DERR_INVALIDCALL;
    *ppDevice = m_pDevice;
    m_pDevice->AddRef();
    return S_OK;
}

STDMETHODIMP CD3DXFont::GetLogFont(LOGFONTA *pLogFont)
{
    if (!pLogFont)
        return D3DERR_INVALIDCALL;
    *pLogFont = m_LogFont;
    return S_OK;
}

/* Begin and End may be left out; with them, several texts are drawn without setting and restoring the device's states each time */
STDMETHODIMP CD3DXFont::Begin()
{
    return m_pText->Begin();
}

STDMETHODIMP CD3DXFont::End()
{
    return m_pText->End();
}

/* Both return what CD3DXText::DrawTextAW does: the height of the text. Format has the DT_ flags of Windows */
STDMETHODIMP_(INT) CD3DXFont::DrawTextA(LPCSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color)
{
    return m_pText->DrawTextAW(m_hFont, pString, Count, pRect, Format, Color, FALSE);
}

STDMETHODIMP_(INT) CD3DXFont::DrawTextW(LPCWSTR pString, INT Count, LPRECT pRect, DWORD Format, D3DCOLOR Color)
{
    return m_pText->DrawTextAW(m_hFont, pString, Count, pRect, Format, Color, TRUE);
}

STDMETHODIMP CD3DXFont::OnLostDevice()
{
    return m_pText->OnLostDevice();
}

STDMETHODIMP CD3DXFont::OnResetDevice()
{
    return m_pText->OnResetDevice();
}
