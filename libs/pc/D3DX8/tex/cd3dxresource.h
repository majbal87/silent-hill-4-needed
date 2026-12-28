/* cd3dxresource.h: a piece of data that was linked into the program (a resource). After Open, m_pData and m_cbData are the data until Close or the destructor. The names of the class and its functions are those of
 * d3dx8.lib (cd3dxresource.obj), the names of the members are ours. */
#ifndef CD3DXRESOURCE_H
#define CD3DXRESOURCE_H

#include <windows.h>

class CD3DXResource {
public:
    HGLOBAL m_hGlobal;          /* +0: from LoadResource; NULL: nothing is open */
    void   *m_pData;            /* +4 */
    DWORD   m_cbData;           /* +8: size in bytes */

    CD3DXResource();
    ~CD3DXResource();

    HRESULT Open(HMODULE hModule, LPCVOID pResource, BOOL bBitmap, BOOL bUnicode);
    HRESULT Close();
};

#endif
