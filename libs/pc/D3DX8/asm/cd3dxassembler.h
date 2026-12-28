/* cd3dxassembler.h: D3DX's shader assembler, which turns the text of a shader ("mov oPos, v0") into the numbers that Direct3D wants. An object is made for one shader: Assemble does everything. How it works:
 *   Token        reads the text and gives the next word or sign to the parser (d3dxasm_parse, made by yacc)
 *   Production   is called by the parser whenever it has recognised a rule of the grammar (shadergrammar.txt). It takes what the parts of the rule left on the stacks below and puts the result there
 *   Assemble     begins it all, and at the end makes the buffers out of m_Constants, m_Code and m_Errors
 * After a mistake that Token or Production finds (a wrong register, say) the work goes on, so several messages can come at once; the first syntax error ends it. m_bError says that there was a mistake. The names
 * of the class, its functions and s_pAsm are those of d3dx8.lib (cd3dxassembler.obj), the names of the members are ours. */
#ifndef CD3DXASSEMBLER_H
#define CD3DXASSEMBLER_H

#include <windows.h>
#include <d3dx8.h>
#include "core/cd3dxstack.h"

class CD3DXAssembler {
    /* What the parser has read and not used yet. Its own stack of values holds only zeros */
    CD3DXSzStack m_Names;               /* +000 */
    CD3DXDwStack m_NameLines;           /* +014: in which line each name stood */
    CD3DXDwStack m_Integers;            /* +024 */
    CD3DXDwStack m_Floats;              /* +034 */
    CD3DXDwStack m_Registers;           /* +044: as in the finished shader */
    CD3DXDwStack m_Opcodes;             /* +054: for each instruction two: its number, and what stood behind it (_sat, _x2) */

    /* What comes out */
    CD3DXDwStack m_Constants;           /* +064: of the `def` lines */
    CD3DXDwStack m_Code;                /* +074: the instructions, and the comments for debuggers; without version and end */
    CD3DXSzStack m_Errors;              /* +084: the messages */
    BOOL         m_bError;              /* +098: there was a mistake: Assemble returns D3DXERR_INVALIDDATA */
    UINT         m_cbConstants;         /* +09c: bytes on m_Constants */
    UINT         m_cbCode;              /* +0a0: bytes on m_Code */
    UINT         m_cErrors;             /* +0a4 */
    DWORD        m_dwUnused;            /* +0a8 */

    BOOL         m_bPixelShader;        /* +0ac: ps; otherwise vs */
    BOOL         m_bDebug;              /* +0b0: the text and the lines go into the shader as comments */
    DWORD        m_dwVersion;           /* +0b4: 0 until it has been read */

    /* The text */
    char        *m_pText;               /* +0b8: the whole; it need not end with a 0 */
    char        *m_pLine;               /* +0bc: where the line begins */
    char        *m_pNext;               /* +0c0: the next character to be read */
    char        *m_pEnd;                /* +0c4: behind the last one */
    char         m_szToken[256];        /* +0c8: the last name or number */
    DWORD        m_dwOpcode;            /* +1c8: the last instruction, as for m_Opcodes */
    DWORD        m_dwOpcodeModifier;    /* +1cc */

    UINT         m_uLine;               /* +1d0: the line that is being read; a #line in the text can change these two */
    char         m_szFile[256];         /* +1d4 */
    UINT         m_uDebugLine;          /* +2d4: the last ones that went into the shader */
    char         m_szDebugFile[256];    /* +2d8 */

    /* For the messages */
    BOOL         m_bKeyword;            /* +3d8: the last token is a word that the assembler knows (or +, or the end), so it stands in the wrong place */
    UINT         m_uStatementLine;      /* +3dc: where the last statement began; 0: none yet, not even the version */
    BOOL         m_bUseNameLine;        /* +3e0: a name is being looked at that was read earlier: its line counts, not m_uLine */
    UINT         m_uNameLine;           /* +3e4 */

public:
    static CD3DXAssembler *s_pAsm;      /* the assembler at work, for which the parser fetches its tokens */

    CD3DXAssembler();
    ~CD3DXAssembler();

    HRESULT Assemble(LPCVOID pSrcData, UINT SrcDataLen, LPCSTR pSrcFile, UINT uLine, DWORD Flags, ID3DXBuffer **ppConstants, ID3DXBuffer **ppCompiledShader, ID3DXBuffer **ppCompilationErrors);

    int   Token();
    void  Production(UINT uRule);
    void  Error(char *pszFormat, ...);

    int   DecodeOpcode();
    DWORD DecodeMask(char *psz);
    DWORD DecodeSwizzle(char *psz);
    DWORD DecodeRegister(char *psz, DWORD dwIndex, BOOL bIndexed);
    void  SetConstant(DWORD dwRegister, D3DXVECTOR4 *pv);
    void  UpdateDebugText();
    void  UpdateDebugFileLine();
};

#endif
