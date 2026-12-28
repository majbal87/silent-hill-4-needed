/* cd3dxstack.h: two stacks for the shader assembler, one of numbers and one of texts. An error (no memory, or Pop on an empty stack) is returned and also kept until somebody asks with GetLastError; so the
 * assembler can push and pop many times and look only once, at the end of each rule of the grammar (Production). The names of the classes and functions are those of d3dx8.lib (cd3dxstack.obj), the names of the
 * members are ours. */
#ifndef CD3DXSTACK_H
#define CD3DXSTACK_H

#include <windows.h>
#include <d3dx8.h>

class CD3DXDwStack {
    DWORD  *m_pItems;           /* +00 */
    UINT    m_cItems;           /* +04 */
    UINT    m_cRoom;            /* +08: for how many there is memory */
    HRESULT m_hrLast;           /* +0c: the last error since GetLastError was called; S_OK: none */

public:
    CD3DXDwStack();
    ~CD3DXDwStack();

    HRESULT Push(DWORD dwItem);
    HRESULT Pop(DWORD *pdwItem);
    HRESULT GetLastError();
};

/* Push copies the text. Whoever takes one off with Pop owns it and must delete it */
class CD3DXSzStack {
    char  **m_ppszItems;        /* +00 */
    UINT    m_cItems;           /* +04 */
    UINT    m_cRoom;            /* +08 */
    HRESULT m_hrLast;           /* +0c */
    UINT    m_cchItems;         /* +10: the letters of all texts that were ever pushed; Pop does not take them off again */

public:
    CD3DXSzStack();
    ~CD3DXSzStack();

    HRESULT Push(char *pszItem);
    HRESULT Pop(char **ppszItem);
    HRESULT GetLastError();
    HRESULT GenerateStringBuffer(ID3DXBuffer **ppBuffer);
};

#endif
