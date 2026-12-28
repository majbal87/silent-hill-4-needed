/* d3dx8core.cpp: the public functions of the SDK's d3dx8core.h: those that make D3DX's objects (font, sprite, the two that draw into a surface or an environment map), that assemble a shader, and that give an
 * error's name. Those that make an object check their arguments and hand the work to its class. Microsoft's own part of D3DX; written from the library's code. Nothing of it is in the game: only code that the
 * linker removed asks for it. */
#include <stdio.h>
#include <string.h>
#include <malloc.h>
#include "tex/cd3dxfile.h"
#include "tex/cd3dxresource.h"
#include "core/cd3dxfont.h"
#include "core/cd3dxsprite.h"
#include "core/cd3dxrendertosurface.h"
#include "core/cd3dxrendertoenvmap.h"
#include "asm/cd3dxassembler.h"

/* ---- Objects. All in the same way: `new`, then the class's own second step, and `delete` if that fails. `new` of this runtime returns NULL when memory runs out, it does not throw */

HRESULT WINAPI D3DXCreateFont(LPDIRECT3DDEVICE8 pDevice, HFONT hFont, LPD3DXFONT *ppFont)
{
    LOGFONTA LogFont;

    if (!GetObjectA(hFont, sizeof(LogFont), &LogFont))
        return D3DERR_INVALIDCALL;
    return D3DXCreateFontIndirect(pDevice, &LogFont, ppFont);
}

/* (The pragma is there only for our compiler: the library calls the function that the compiler makes for `delete` here, ours would write it out. README.md, "Three things to know") */
#pragma inline_depth(0)
HRESULT WINAPI D3DXCreateFontIndirect(LPDIRECT3DDEVICE8 pDevice, CONST LOGFONT *pLogFont, LPD3DXFONT *ppFont)
{
    HRESULT hr;

    if (!pDevice || !pLogFont || !ppFont)
        return D3DERR_INVALIDCALL;

    CD3DXFont *pFont = new CD3DXFont;

    if (!pFont)
        return E_OUTOFMEMORY;
    if (FAILED(hr = pFont->Initialize(pDevice, pLogFont))) {
        delete pFont;
        return hr;
    }
    *ppFont = pFont;
    return S_OK;
}

HRESULT WINAPI D3DXCreateSprite(LPDIRECT3DDEVICE8 pDevice, LPD3DXSPRITE *ppSprite)
{
    HRESULT hr;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (!ppSprite)
        return D3DERR_INVALIDCALL;

    CD3DXSprite *pSprite = new CD3DXSprite;

    if (!pSprite)
        return E_OUTOFMEMORY;
    if (FAILED(hr = pSprite->Initialize(pDevice))) {
        delete pSprite;
        return hr;
    }
    *ppSprite = pSprite;
    return S_OK;
}

HRESULT WINAPI D3DXCreateRenderToSurface(LPDIRECT3DDEVICE8 pDevice, UINT Width, UINT Height, D3DFORMAT Format, BOOL DepthStencil, D3DFORMAT DepthStencilFormat, LPD3DXRENDERTOSURFACE *ppRenderToSurface)
{
    HRESULT hr;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (!ppRenderToSurface)
        return D3DERR_INVALIDCALL;

    CD3DXRenderToSurface *pRender = new CD3DXRenderToSurface;

    if (!pRender)
        return E_OUTOFMEMORY;
    if (FAILED(hr = pRender->Init(pDevice, Width, Height, Format, DepthStencil, DepthStencilFormat))) {
        delete pRender;
        return hr;
    }
    *ppRenderToSurface = pRender;
    return S_OK;
}

HRESULT WINAPI D3DXCreateRenderToEnvMap(LPDIRECT3DDEVICE8 pDevice, UINT Size, D3DFORMAT Format, BOOL DepthStencil, D3DFORMAT DepthStencilFormat, LPD3DXRenderToEnvMap *ppRenderToEnvMap)
{
    HRESULT hr;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (!ppRenderToEnvMap)
        return D3DERR_INVALIDCALL;

    CD3DXRenderToEnvMap *pRender = new CD3DXRenderToEnvMap;

    if (!pRender)
        return E_OUTOFMEMORY;
    if (FAILED(hr = pRender->Init(pDevice, Size, 1, Format, DepthStencil, DepthStencilFormat))) {
        delete pRender;
        return hr;
    }
    *ppRenderToEnvMap = pRender;
    return S_OK;
}
#pragma inline_depth()

/* ---- Shaders: from a file, from a resource or from memory. All give the same three buffers: a vertex shader's constants, the finished shader, and the error messages. Which of the three pointers may be NULL:
 * CD3DXAssembler::Assemble */

/* So that a caller who looks at a buffer after an error finds NULL */
#define CLEAR_RESULTS() \
    if (ppConstants) \
        *ppConstants = NULL; \
    if (ppCompiledShader) \
        *ppCompiledShader = NULL; \
    if (ppCompilationErrors) \
        *ppCompilationErrors = NULL;

HRESULT WINAPI D3DXAssembleShaderFromFileA(LPCSTR pSrcFile, DWORD Flags, LPD3DXBUFFER *ppConstants, LPD3DXBUFFER *ppCompiledShader, LPD3DXBUFFER *ppCompilationErrors)
{
    HRESULT hr;
    CD3DXFile File;
    CD3DXAssembler Assembler;

    CLEAR_RESULTS()

    if (FAILED(hr = File.Open(pSrcFile, FALSE)))
        return hr;
    if (FAILED(hr = Assembler.Assemble(File.m_pData, File.m_cbData, pSrcFile, 1, Flags, ppConstants, ppCompiledShader, ppCompilationErrors)))
        return hr;
    return S_OK;
}

HRESULT WINAPI D3DXAssembleShaderFromFileW(LPCWSTR pSrcFile, DWORD Flags, LPD3DXBUFFER *ppConstants, LPD3DXBUFFER *ppCompiledShader, LPD3DXBUFFER *ppCompilationErrors)
{
    HRESULT hr;
    CD3DXFile File;
    CD3DXAssembler Assembler;

    CLEAR_RESULTS()

    if (FAILED(hr = File.Open(pSrcFile, TRUE)))
        return hr;

    /* the messages begin with the file's name, and the assembler writes them in the system's character set */
    int cch = WideCharToMultiByte(CP_ACP, 0, pSrcFile, -1, NULL, 0, NULL, NULL);
    LPSTR pszFile = (LPSTR) _alloca(cch);

    WideCharToMultiByte(CP_ACP, 0, pSrcFile, -1, pszFile, cch, NULL, NULL);
    if (FAILED(hr = Assembler.Assemble(File.m_pData, File.m_cbData, pszFile, 1, Flags, ppConstants, ppCompiledShader, ppCompilationErrors)))
        return hr;
    return S_OK;
}

HRESULT WINAPI D3DXAssembleShaderFromResourceA(HMODULE hSrcModule, LPCSTR pSrcResource, DWORD Flags, LPD3DXBUFFER *ppConstants, LPD3DXBUFFER *ppCompiledShader, LPD3DXBUFFER *ppCompilationErrors)
{
    HRESULT hr;
    CD3DXResource Resource;
    CD3DXAssembler Assembler;

    CLEAR_RESULTS()

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, FALSE, FALSE)))
        return hr;
    if (FAILED(hr = Assembler.Assemble(Resource.m_pData, Resource.m_cbData, NULL, 1, Flags, ppConstants, ppCompiledShader, ppCompilationErrors)))
        return hr;
    return S_OK;
}

HRESULT WINAPI D3DXAssembleShaderFromResourceW(HMODULE hSrcModule, LPCWSTR pSrcResource, DWORD Flags, LPD3DXBUFFER *ppConstants, LPD3DXBUFFER *ppCompiledShader, LPD3DXBUFFER *ppCompilationErrors)
{
    HRESULT hr;
    CD3DXResource Resource;
    CD3DXAssembler Assembler;

    CLEAR_RESULTS()

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, FALSE, TRUE)))
        return hr;
    if (FAILED(hr = Assembler.Assemble(Resource.m_pData, Resource.m_cbData, NULL, 1, Flags, ppConstants, ppCompiledShader, ppCompilationErrors)))
        return hr;
    return S_OK;
}

HRESULT WINAPI D3DXAssembleShader(LPCVOID pSrcData, UINT SrcDataLen, DWORD Flags, LPD3DXBUFFER *ppConstants, LPD3DXBUFFER *ppCompiledShader, LPD3DXBUFFER *ppCompilationErrors)
{
    HRESULT hr;
    CD3DXAssembler Assembler;

    CLEAR_RESULTS()

    if (FAILED(hr = Assembler.Assemble(pSrcData, SrcDataLen, NULL, 1, Flags, ppConstants, ppCompiledShader, ppCompilationErrors)))
        return hr;
    return S_OK;
}

/* ---- Errors */

/* the text is the constant's own name */
#define NAME(hrError)   case hrError: psz = #hrError; break;

/* Writes the name of an error into the caller's buffer ("D3DERR_INVALIDCALL"), or its number if it is not in the list. A text that is too long is cut off. Returns S_OK always.
 * BUG (original): a text of exactly BufferLen letters gets no closing 0: _snprintf writes none then, and returns BufferLen, not a number below 0 */
HRESULT WINAPI D3DXGetErrorStringA(HRESULT hr, LPSTR pBuffer, UINT BufferLen)
{
    LPCSTR psz;
    int cch;

    if (!pBuffer || !BufferLen)
        return S_OK;

    switch (hr) {
    NAME(S_OK)
    NAME(E_NOTIMPL)
    NAME(E_FAIL)
    NAME(E_OUTOFMEMORY)

    NAME(D3DERR_WRONGTEXTUREFORMAT)
    NAME(D3DERR_UNSUPPORTEDCOLOROPERATION)
    NAME(D3DERR_UNSUPPORTEDCOLORARG)
    NAME(D3DERR_UNSUPPORTEDALPHAOPERATION)
    NAME(D3DERR_UNSUPPORTEDALPHAARG)
    NAME(D3DERR_TOOMANYOPERATIONS)
    NAME(D3DERR_CONFLICTINGTEXTUREFILTER)
    NAME(D3DERR_UNSUPPORTEDFACTORVALUE)
    NAME(D3DERR_CONFLICTINGRENDERSTATE)
    NAME(D3DERR_UNSUPPORTEDTEXTUREFILTER)
    NAME(D3DERR_CONFLICTINGTEXTUREPALETTE)
    NAME(D3DERR_DRIVERINTERNALERROR)
    NAME(D3DERR_NOTFOUND)
    NAME(D3DERR_MOREDATA)
    NAME(D3DERR_DEVICELOST)
    NAME(D3DERR_DEVICENOTRESET)
    NAME(D3DERR_NOTAVAILABLE)
    NAME(D3DERR_OUTOFVIDEOMEMORY)
    NAME(D3DERR_INVALIDDEVICE)
    NAME(D3DERR_INVALIDCALL)
    NAME(D3DERR_DRIVERINVALIDCALL)

    NAME(D3DXERR_CANNOTMODIFYINDEXBUFFER)
    NAME(D3DXERR_INVALIDMESH)
    NAME(D3DXERR_CANNOTATTRSORT)
    NAME(D3DXERR_SKINNINGNOTSUPPORTED)
    NAME(D3DXERR_TOOMANYINFLUENCES)
    NAME(D3DXERR_INVALIDDATA)
    NAME(D3DXERR_LOADEDMESHASNODATA)
    default:
        psz = NULL;
        break;
    }

    if (psz)
        cch = _snprintf(pBuffer, BufferLen, "%s", psz);
    else
        cch = _snprintf(pBuffer, BufferLen, "Unrecognized error: 0x%0.8x", hr);
    if (cch < 0 && BufferLen > 0)
        pBuffer[BufferLen - 1] = 0;
    return S_OK;
}

/* The same in Unicode, made out of the other.
 * BUG (original): strlen does not count the closing 0, so none is written. The caller sees a proper text only if the buffer held zeros before */
HRESULT WINAPI D3DXGetErrorStringW(HRESULT hr, LPWSTR pBuffer, UINT BufferLen)
{
    if (pBuffer && BufferLen) {
        LPSTR psz = (LPSTR) _alloca(BufferLen);

        if (FAILED(hr = D3DXGetErrorStringA(hr, psz, BufferLen)))
            return hr;

        /* (The library puts the number of letters away here, though nothing reads it. `volatile` is our guess, there only so that the compiler does the same) */
        volatile int cch = MultiByteToWideChar(CP_ACP, 0, psz, strlen(psz), pBuffer, BufferLen);
    }
    return S_OK;
}
