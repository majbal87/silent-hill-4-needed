/* cd3dxbuffer.h: a piece of memory that is handed out as a COM object (ID3DXBuffer of the SDK's d3dx8core.h). Three classes:
 *   CD3DXBuffer        plain memory. The shader assembler gives out its shaders and its messages in one
 *   CD3DXBufferA16     the same, aligned to 16 bytes
 *   CD3DXStringBuffer  a table of pointers with the texts behind it
 * All are made in two steps, because a constructor cannot say that memory ran out: `new`, then Init. A new object has a reference count of 1, which belongs to whoever made it.
 * The names of the classes and functions are those of d3dx8.lib (cd3dxbuffer.obj), the names of the members are ours. */
#ifndef CD3DXBUFFER_H
#define CD3DXBUFFER_H

#include <windows.h>
#include <d3dx8.h>

class CD3DXBuffer : public ID3DXBuffer {
protected:
    ULONG m_cRef;               /* +04: reference count */
    DWORD m_cbBuffer;           /* +08: size in bytes */
    BYTE *m_pBuffer;            /* +0c: the memory; NULL until Init */

    HRESULT Grow(DWORD cbBuffer);

public:
    CD3DXBuffer();

    STDMETHOD(QueryInterface)(REFIID iid, LPVOID *ppv);
    STDMETHOD_(ULONG, AddRef)();
    STDMETHOD_(ULONG, Release)();
    STDMETHOD_(LPVOID, GetBufferPointer)();
    STDMETHOD_(DWORD, GetBufferSize)();

    virtual ~CD3DXBuffer();
    virtual HRESULT Init(DWORD cbBuffer);
};

/* The memory begins at an address that can be divided by 16, as SSE's aligned loads and stores want it. GetBufferSize gives 16 bytes more than were asked for (Init) */
class CD3DXBufferA16 : public CD3DXBuffer {
public:
    virtual ~CD3DXBufferA16();
    virtual HRESULT Init(DWORD cbBuffer);
};

/* Texts: from the front a table of pointers grows, from the back the letters */
class CD3DXStringBuffer : public CD3DXBuffer {
    char **m_ppszNext;          /* +10: here the next pointer goes */
    char  *m_pszFirst;          /* +14: the last text that came in, which stands in front of all others */

public:
    CD3DXStringBuffer();
    virtual HRESULT Init(DWORD cbBuffer);
    HRESULT AddString(char *psz);
};

HRESULT D3DXCreateStringBuffer(DWORD cbBuffer, CD3DXStringBuffer **ppBuffer);
HRESULT D3DXCreateBufferA16(DWORD cbBuffer, ID3DXBuffer **ppBuffer);

#endif
