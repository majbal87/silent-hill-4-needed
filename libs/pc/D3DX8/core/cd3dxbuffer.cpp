/* cd3dxbuffer.cpp: pieces of memory that are handed out as COM objects (the header says which there are). Microsoft's own part of D3DX; written from the library's code. Nothing of it is in the game: only code
 * that the linker removed asks for it. */
#include <string.h>
#include "cd3dxbuffer.h"

CD3DXBuffer::CD3DXBuffer()
{
    m_cRef = 1;
    m_pBuffer = NULL;
    m_cbBuffer = 0;
}

CD3DXBuffer::~CD3DXBuffer()
{
    if (m_pBuffer)
        delete[] m_pBuffer;
}

/* Allocates the memory, without clearing it. To be called once, right after `new` */
HRESULT CD3DXBuffer::Init(DWORD cbBuffer)
{
    m_cbBuffer = cbBuffer;
    m_pBuffer = new BYTE[cbBuffer];
    return m_pBuffer ? S_OK : E_OUTOFMEMORY;
}

STDMETHODIMP CD3DXBuffer::QueryInterface(REFIID iid, LPVOID *ppv)
{
    *ppv = NULL;
    if (iid == IID_IUnknown)
        *ppv = (IUnknown *) this;
    else if (iid == IID_ID3DXBuffer)
        *ppv = (ID3DXBuffer *) this;
    else
        return E_NOINTERFACE;

    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) CD3DXBuffer::AddRef()
{
    return ++m_cRef;
}

/* Returns the count that is left; at 0 the object is gone */
STDMETHODIMP_(ULONG) CD3DXBuffer::Release()
{
    ULONG cRef = m_cRef--;

    if (cRef == 1)
        delete this;
    return cRef - 1;
}

STDMETHODIMP_(LPVOID) CD3DXBuffer::GetBufferPointer()
{
    return m_pBuffer;
}

STDMETHODIMP_(DWORD) CD3DXBuffer::GetBufferSize()
{
    return m_cbBuffer;
}

/* Makes the memory larger and keeps what stands in it. It moves, so pointers that GetBufferPointer gave before are dead. It never makes it smaller */
HRESULT CD3DXBuffer::Grow(DWORD cbBuffer)
{
    if (cbBuffer > m_cbBuffer) {
        BYTE *pNew = new BYTE[cbBuffer];

        if (!pNew)
            return E_OUTOFMEMORY;
        memcpy(pNew, m_pBuffer, m_cbBuffer);
        delete[] m_pBuffer;
        m_pBuffer = pNew;
        m_cbBuffer = cbBuffer;
    }
    return S_OK;
}

/* The byte in front of the aligned memory holds how far Init moved the pointer. Moved back here, so that the destructor of CD3DXBuffer frees the address that `new` gave */
CD3DXBufferA16::~CD3DXBufferA16()
{
    if (m_pBuffer)
        m_pBuffer -= m_pBuffer[-1];
}

/* Allocates 16 bytes more and moves the pointer up to the next multiple of 16: by 1 to 16 bytes, never by 0, so there is always room for the byte in front */
HRESULT CD3DXBufferA16::Init(DWORD cbBuffer)
{
    HRESULT hr;

    m_cbBuffer = cbBuffer;              /* lost at once: the class's own Init writes the size with the 16 bytes more */
    if (FAILED(hr = CD3DXBuffer::Init(cbBuffer + 16)))
        return hr;

    BYTE bMove = 16 - ((BYTE) (DWORD) m_pBuffer & 15);

    m_pBuffer += bMove;
    m_pBuffer[-1] = bMove;
    return hr;
}

/* Makes an aligned buffer. *ppBuffer is written only if all went well */
HRESULT D3DXCreateBufferA16(DWORD cbBuffer, ID3DXBuffer **ppBuffer)
{
    HRESULT hr;
    CD3DXBufferA16 *pBuffer = new CD3DXBufferA16();

    if (!pBuffer) {
        hr = E_OUTOFMEMORY;
        goto Done;
    }
    if (FAILED(hr = pBuffer->Init(cbBuffer)))
        goto Done;
    *ppBuffer = pBuffer;
    pBuffer = NULL;

Done:
    delete pBuffer;
    return hr;
}

CD3DXStringBuffer::CD3DXStringBuffer()
{
    m_ppszNext = NULL;
    m_pszFirst = NULL;
}

/* An empty buffer: the pointers will grow up from its start, the texts down from its end */
HRESULT CD3DXStringBuffer::Init(DWORD cbBuffer)
{
    HRESULT hr;

    if (FAILED(hr = CD3DXBuffer::Init(cbBuffer)))
        return hr;
    m_ppszNext = (char **) m_pBuffer;
    m_pszFirst = (char *) m_pBuffer + m_cbBuffer;
    return S_OK;
}

/* Copies a text into the buffer and appends its pointer to the table. When the two would meet, both move to a larger buffer, so pointers read out of the table before are dead.
 * BUG (original): the new size counts only the letters of the text, not its closing 0 and not its pointer. If fewer than 5 bytes were free and the text is longer than a fifth of the buffer, the text and the end
 * of the table overlap by up to 5 bytes and spoil each other. No source here calls this function */
HRESULT CD3DXStringBuffer::AddString(char *psz)
{
    DWORD cch = strlen(psz);

    if ((char *) (m_ppszNext + 1) > m_pszFirst - cch - 1) {
        /* a fifth more, or as many bytes more as the text has letters, whichever is greater */
        DWORD cbNew = max(m_cbBuffer + cch, (DWORD) (m_cbBuffer * 1.2f));

        DWORD *pNew = new DWORD[(cbNew + 3) >> 2];

        if (!pNew)
            return E_OUTOFMEMORY;

        /* the letters go to the back of the new memory, and the pointers are moved by as much */
        DWORD cbText = m_cbBuffer + (char *) m_pBuffer - m_pszFirst;
        char *pszNewFirst = (char *) pNew + cbNew - cbText;

        memcpy(pszNewFirst, m_pszFirst, cbText);

        char **ppszNew = (char **) pNew;
        char **ppsz = (char **) m_pBuffer;
        int iMove = pszNewFirst - m_pszFirst;

        while (ppsz < m_ppszNext)
            *ppszNew++ = *ppsz++ + iMove;

        delete[] m_pBuffer;
        m_pBuffer = (BYTE *) pNew;
        m_cbBuffer = cbNew;
        m_ppszNext = ppszNew;
        m_pszFirst = pszNewFirst;
    }

    m_pszFirst -= cch + 1;
    strcpy(m_pszFirst, psz);
    *m_ppszNext = m_pszFirst;
    m_ppszNext++;
    return S_OK;
}

/* Makes a buffer for texts. *ppBuffer is written only if all went well */
HRESULT D3DXCreateStringBuffer(DWORD cbBuffer, CD3DXStringBuffer **ppBuffer)
{
    HRESULT hr;
    CD3DXStringBuffer *pBuffer = new CD3DXStringBuffer();

    if (!pBuffer) {
        hr = E_OUTOFMEMORY;
        goto Done;
    }
    if (FAILED(hr = pBuffer->Init(cbBuffer)))
        goto Done;
    *ppBuffer = pBuffer;
    pBuffer = NULL;

Done:
    delete pBuffer;
    return hr;
}
