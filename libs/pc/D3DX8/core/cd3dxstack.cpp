/* cd3dxstack.cpp: two stacks for the shader assembler (asm/cd3dxassembler.cpp). Microsoft's own part of D3DX; written from the library's code. Nothing of it is in the game: only code that the linker removed
 * asks for it. */
#include <string.h>
#include "cd3dxbuffer.h"
#include "cd3dxstack.h"

#define ROOM_MORE 16                    /* when it is full, room for so many more */

CD3DXDwStack::CD3DXDwStack()
{
    m_pItems = NULL;
    m_cItems = 0;
    m_cRoom = 0;
    m_hrLast = S_OK;
}

CD3DXDwStack::~CD3DXDwStack()
{
    if (m_pItems)
        delete[] m_pItems;
}

HRESULT CD3DXDwStack::Push(DWORD dwItem)
{
    if (m_cItems == m_cRoom) {
        DWORD *pNew = new DWORD[m_cRoom + ROOM_MORE];

        if (!pNew)
            return m_hrLast = E_OUTOFMEMORY;
        if (m_pItems) {
            memcpy(pNew, m_pItems, m_cItems * sizeof(DWORD));
            delete[] m_pItems;
        }
        m_cRoom += ROOM_MORE;
        m_pItems = pNew;
    }
    m_pItems[m_cItems] = dwItem;
    m_cItems++;
    return S_OK;
}

/* Takes the last number off. pdwItem may be NULL: then the number is thrown away. On an empty stack it gives 0 and E_FAIL */
HRESULT CD3DXDwStack::Pop(DWORD *pdwItem)
{
    if (!m_cItems) {
        if (pdwItem)
            *pdwItem = 0;
        return m_hrLast = E_FAIL;
    }
    m_cItems--;
    if (pdwItem)
        *pdwItem = m_pItems[m_cItems];
    return S_OK;
}

/* Returns the last error of Push or Pop and forgets it */
HRESULT CD3DXDwStack::GetLastError()
{
    HRESULT hr = m_hrLast;

    m_hrLast = S_OK;
    return hr;
}

CD3DXSzStack::CD3DXSzStack()
{
    m_ppszItems = NULL;
    m_cItems = 0;
    m_cRoom = 0;
    m_hrLast = S_OK;
    m_cchItems = 0;
}

CD3DXSzStack::~CD3DXSzStack()
{
    if (m_ppszItems) {
        for (UINT i = 0; i < m_cItems; i++) {
            if (m_ppszItems[i])
                delete[] m_ppszItems[i];
        }
        delete[] m_ppszItems;
    }
}

/* Puts a copy of the text on the stack. NULL is allowed and comes back as NULL */
HRESULT CD3DXSzStack::Push(char *pszItem)
{
    if (m_cItems == m_cRoom) {
        char **ppszNew = new char *[m_cRoom + ROOM_MORE];

        if (!ppszNew)
            return m_hrLast = E_OUTOFMEMORY;
        if (m_ppszItems) {
            memcpy(ppszNew, m_ppszItems, m_cItems * sizeof(char *));
            delete[] m_ppszItems;
        }
        m_cRoom += ROOM_MORE;
        m_ppszItems = ppszNew;
    }
    if (pszItem) {
        UINT cch = strlen(pszItem);
        char *pszNew = new char[cch + 1];

        if (!pszNew)
            return m_hrLast = E_OUTOFMEMORY;
        memcpy(pszNew, pszItem, cch);
        pszNew[cch] = 0;
        m_cchItems += cch;
        m_ppszItems[m_cItems] = pszNew;
    } else {
        m_ppszItems[m_cItems] = NULL;
    }
    m_cItems++;
    return S_OK;
}

/* Takes the last text off; the caller must delete it. With ppszItem NULL nobody deletes it */
HRESULT CD3DXSzStack::Pop(char **ppszItem)
{
    if (!m_cItems) {
        if (ppszItem)
            *ppszItem = NULL;
        return m_hrLast = E_FAIL;
    }
    m_cItems--;
    if (ppszItem)
        *ppszItem = m_ppszItems[m_cItems];
    return S_OK;
}

HRESULT CD3DXSzStack::GetLastError()
{
    HRESULT hr = m_hrLast;

    m_hrLast = S_OK;
    return hr;
}

/* Joins all texts, the oldest first, each with a line feed behind it, into one buffer with a closing 0. If no letter was ever pushed, *ppBuffer becomes NULL and the result is S_OK. The stack stays as it is */
HRESULT CD3DXSzStack::GenerateStringBuffer(ID3DXBuffer **ppBuffer)
{
    HRESULT hr;

    *ppBuffer = NULL;
    if (!m_cchItems)
        return S_OK;

    CD3DXBuffer *pBuffer = new CD3DXBuffer();

    if (!pBuffer)
        return E_OUTOFMEMORY;
    if (FAILED(hr = pBuffer->Init(m_cchItems + m_cItems + 1))) {
        delete pBuffer;
        return hr;
    }

    char *psz = (char *) pBuffer->GetBufferPointer();

    for (UINT i = 0; i < m_cItems; i++) {
        char *pszItem = m_ppszItems[i];

        if (pszItem) {
            UINT cch = strlen(pszItem);

            memcpy(psz, pszItem, cch);
            psz += cch;
            *psz++ = '\n';
        }
    }
    *psz = 0;
    *ppBuffer = pBuffer;
    return S_OK;
}
