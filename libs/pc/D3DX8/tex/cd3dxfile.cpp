/* cd3dxfile.cpp: a file read as a piece of memory, or written. Microsoft's own part of D3DX; written from the library's code. Nothing of it is in the game: code that the linker removed asks for it. */
#include <windows.h>
#include <malloc.h>
#include <d3dx8.h>
#include "cd3dxfile.h"

/* Windows 95 and its successors have no functions for names in Unicode: there the name is turned into the system's character set first. A macro because _alloca's memory lives as long as the function that
 * asks for it (our guess; the library has the same instructions in Open and Create) */
#define NAME_FOR_THIS_WINDOWS(pName, bUnicode)                                                                      \
    if (bUnicode) {                                                                                                 \
        OSVERSIONINFOA Version;                                                                                     \
                                                                                                                    \
        Version.dwOSVersionInfoSize = sizeof(Version);                                                              \
        GetVersionExA(&Version);                                                                                    \
        if (Version.dwPlatformId != VER_PLATFORM_WIN32_NT) {                                                        \
            int cbName = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR) pName, -1, NULL, 0, NULL, NULL);                  \
            char *pszName = (char *) _alloca(cbName);                                                               \
                                                                                                                    \
            WideCharToMultiByte(CP_ACP, 0, (LPCWSTR) pName, -1, pszName, cbName, NULL, NULL);                       \
            pName = pszName;                                                                                        \
            bUnicode = FALSE;                                                                                       \
        }                                                                                                           \
    }

CD3DXFile::CD3DXFile()
{
    m_hFile = INVALID_HANDLE_VALUE;
    m_hMapping = INVALID_HANDLE_VALUE;
    m_pData = NULL;
    m_cbData = 0;
}

CD3DXFile::~CD3DXFile()
{
    if (m_hFile != INVALID_HANDLE_VALUE)
        Close();
}

/* Opens a file to be read. pFileName is a char * or, with bUnicode, a WCHAR *. After an error the destructor clears away what was opened */
HRESULT CD3DXFile::Open(LPCVOID pFileName, BOOL bUnicode)
{
    if (!pFileName)
        return D3DERR_INVALIDCALL;

    NAME_FOR_THIS_WINDOWS(pFileName, bUnicode)

    if (bUnicode)
        m_hFile = CreateFileW((LPCWSTR) pFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, NULL);
    else
        m_hFile = CreateFileA((LPCSTR) pFileName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_RANDOM_ACCESS, NULL);

    /* Nobody looks at what GetLastError answers (as in cd3dxresource.cpp).
     * BUG (original): CreateFileMapping returns NULL when it fails, not INVALID_HANDLE_VALUE. It goes well all the same, because MapViewOfFile then fails with the NULL */
    if (m_hFile == INVALID_HANDLE_VALUE) {
        GetLastError();
        return D3DXERR_INVALIDDATA;
    }
    if ((m_hMapping = CreateFileMappingA(m_hFile, NULL, PAGE_READONLY, 0, 0, NULL)) == INVALID_HANDLE_VALUE) {
        GetLastError();
        return D3DXERR_INVALIDDATA;
    }
    if (!(m_pData = MapViewOfFile(m_hMapping, FILE_MAP_READ, 0, 0, 0))) {
        GetLastError();
        return D3DXERR_INVALIDDATA;
    }
    if ((m_cbData = GetFileSize(m_hFile, NULL)) == (DWORD) -1) {
        GetLastError();
        return D3DXERR_INVALIDDATA;
    }
    return S_OK;
}

/* Makes a new file to be written, or empties the one that is there */
HRESULT CD3DXFile::Create(LPCVOID pFileName, BOOL bUnicode)
{
    if (!pFileName)
        return D3DERR_INVALIDCALL;

    NAME_FOR_THIS_WINDOWS(pFileName, bUnicode)

    if (bUnicode)
        m_hFile = CreateFileW((LPCWSTR) pFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    else
        m_hFile = CreateFileA((LPCSTR) pFileName, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);

    if (m_hFile == INVALID_HANDLE_VALUE) {
        GetLastError();
        return D3DXERR_INVALIDDATA;
    }
    return S_OK;
}

HRESULT CD3DXFile::Close()
{
    if (m_pData) {
        UnmapViewOfFile(m_pData);
        m_pData = NULL;
        m_cbData = 0;
    }
    if (m_hMapping != INVALID_HANDLE_VALUE) {
        CloseHandle(m_hMapping);
        m_hMapping = INVALID_HANDLE_VALUE;
    }
    if (m_hFile != INVALID_HANDLE_VALUE) {
        CloseHandle(m_hFile);
        m_hFile = INVALID_HANDLE_VALUE;
    }
    return S_OK;
}
