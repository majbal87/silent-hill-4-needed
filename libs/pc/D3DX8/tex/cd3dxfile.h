/* cd3dxfile.h: a file that is read as a piece of memory, or written. After Open, m_pData and m_cbData are the whole file (it is mapped, not copied) until Close or the destructor; after Create the caller writes to
 * m_hFile himself. The names of the class and its functions are those of d3dx8.lib (cd3dxfile.obj); that member is not in the game: only functions of cd3dximage.cpp, d3dx8tex.cpp and d3dx8core.cpp that the linker
 * removed ask for it. The names of the members are ours. */
#ifndef CD3DXFILE_H
#define CD3DXFILE_H

#include <windows.h>

class CD3DXFile {
public:
    HANDLE m_hFile;             /* +0: INVALID_HANDLE_VALUE: no file is open */
    HANDLE m_hMapping;          /* +4 */
    void  *m_pData;             /* +8: what is in the file, to be read only */
    DWORD  m_cbData;            /* +c: its size in bytes */

    CD3DXFile();
    ~CD3DXFile();

    HRESULT Open(LPCVOID pFileName, BOOL bUnicode);
    HRESULT Create(LPCVOID pFileName, BOOL bUnicode);
    HRESULT Close();
};

#endif
