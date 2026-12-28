/* cd3dxassembler.cpp: D3DX's shader assembler. Microsoft's own part of D3DX; written from the library's code. The game brings its shaders ready-made and never assembles one, so the linker threw all functions
   out of the program. But variables are never thrown out: the parser's tables and its stacks stayed, 4,996 bytes that nothing uses.
   The parser was made by a yacc of the Berkeley kind: the tables come out of the grammar in shadergrammar.txt, and the function round them (d3dxasm_parse) is the one that every such parser has, which anybody may
   use. It has d3dxasm_ in place of yy. The names of all functions and of the variables outside of them are the library's, the rest are ours. */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <ctype.h>
#include <locale.h>
#include "core/cd3dxbuffer.h"
#include "cd3dxassembler.h"
#include "shadertables.inc"

#define STACK_DEPTH 500                                 /* yacc's usual depth */
#define PARAMETER_TOKEN 0x80000000                      /* the highest bit of a register in a finished shader is always set (the name is ours) */

/* The order is the library's. `= 0` says nothing new; it is there only for the compiler, which keeps the order written for variables that have it and puts the others into an order that follows from their names.
   The original hardly had it: a yacc of this kind probably writes these lines without it, and the other way round, from d3dxasm_debug down to d3dxasm_vs */
int    d3dxasm_vs[STACK_DEPTH] = { 0 };                 /* the parser's two stacks: values */
short  d3dxasm_ss[STACK_DEPTH] = { 0 };                 /* and states */
int    d3dxasm_lval = 0;                                /* the value of the next token, and of what a rule makes. The assembler keeps its values on stacks of its own, so these stay 0 */
int    d3dxasm_val = 0;
int   *d3dxasm_vsp = 0;                                 /* the tops of the two stacks */
short *d3dxasm_ssp = 0;
int    d3dxasm_char = 0;                                /* the next token, -1 while it is not fetched yet */
int    d3dxasm_errflag = 0;                             /* behind a mistake in the text: how many tokens until the next one is told */
int    d3dxasm_nerrs = 0;                               /* mistakes so far */
int    d3dxasm_debug = 0;
CD3DXAssembler *CD3DXAssembler::s_pAsm = 0;

/* ---- The class */

/* The rest is set by Assemble. Because of s_pAsm there can be only one assembler at a time, for the whole program */
CD3DXAssembler::CD3DXAssembler()
{
    s_pAsm = this;
    m_bError = FALSE;
    m_cbConstants = 0;
    m_cbCode = 0;
    m_cErrors = 0;
}

CD3DXAssembler::~CD3DXAssembler()
{
}

/* Writes a message down as compilers do, with file and line. "syntax error" is what the parser says; what it means is worked out here */
void CD3DXAssembler::Error(char *pszFormat, ...)
{
    char szText[256];
    char szMessage[256];
    va_list Args;

    va_start(Args, pszFormat);
    _vsnprintf(szText, sizeof(szText), pszFormat, Args);
    szText[sizeof(szText) - 1] = 0;

    if (m_bKeyword && !strcmp(szText, "syntax error")) {
        if (!m_uStatementLine)
            _snprintf(szMessage, sizeof(szMessage), "%s(%d) : (Assembly Error) shader version expected", m_szFile, m_uLine);
        else if (m_cbCode && !strcmp(m_szToken, "def"))
            _snprintf(szMessage, sizeof(szMessage), "%s(%d) : (Assembly Error) constant definition in shader body", m_szFile, m_uLine);
        else
            _snprintf(szMessage, sizeof(szMessage), "%s(%d) : (Assembly Error) statement incomplete", m_szFile, m_uStatementLine);
    } else if (m_bUseNameLine) {
        _snprintf(szMessage, sizeof(szMessage), "%s(%d) : (Assembly Error) %s", m_szFile, m_uNameLine ? m_uNameLine : 1, szText);
    } else {
        _snprintf(szMessage, sizeof(szMessage), "%s(%d) : (Assembly Error) %s", m_szFile, m_uLine ? m_uLine : 1, szText);
    }
    szMessage[sizeof(szMessage) - 1] = 0;

    m_Errors.Push(szMessage);
    m_cErrors++;
    m_bError = TRUE;
}

/* ---- Words */

#define IS(szWord)              (!strcmp(sz, szWord))
#define OPCODE(szWord, n, t)    if (IS(szWord)) { dwOpcode = n; iToken = t; }

/* Is the last name (m_szToken) an instruction? With up to two additions behind a _: mul_x2_sat. Returns the token (by the number of operands), with m_dwOpcode and m_dwOpcodeModifier set, or NAME if it is none.
 * Which instructions there are depends on the kind of shader and, for pixel shaders, on the version: 1.4 has other ones for textures */
int CD3DXAssembler::DecodeOpcode()
{
    char sz[16];
    DWORD dwModifier = 0;
    char *p = m_szToken;
    char *pFirst = NULL, *pFirstEnd = NULL;
    char *pSecond = NULL, *pSecondEnd = NULL;
    char *pWord = p, *pWordEnd;
    DWORD dwOpcode;
    int iToken = NAME;
    UINT cch;

    while (*p && *p != '_')
        p++;
    pWordEnd = p;
    if (*p) {
        pFirst = ++p;
        while (*p && *p != '_')
            p++;
        pFirstEnd = p;
        if (*p) {
            pSecond = ++p;
            while (*p)
                p++;
            pSecondEnd = p;
        }
    }

    cch = pWordEnd - pWord;
    if (cch > sizeof(sz) - 1)
        return NAME;
    memcpy(sz, pWord, cch);
    sz[cch] = 0;

    OPCODE("nop", D3DSIO_NOP, OPCODE_0)
    else OPCODE("mov", D3DSIO_MOV, OPCODE_2)
    else OPCODE("add", D3DSIO_ADD, OPCODE_3)
    else OPCODE("sub", D3DSIO_SUB, OPCODE_3)
    else OPCODE("mad", D3DSIO_MAD, OPCODE_4)
    else OPCODE("mul", D3DSIO_MUL, OPCODE_3)
    else OPCODE("dp3", D3DSIO_DP3, OPCODE_3)
    else OPCODE("dp4", D3DSIO_DP4, OPCODE_3)
    else OPCODE("frc", D3DSIO_FRC, OPCODE_2)
    else {
        if (m_bPixelShader) {
            OPCODE("lrp", D3DSIO_LRP, OPCODE_4)
            else OPCODE("cnd", D3DSIO_CND, OPCODE_4)
            else OPCODE("cmp", D3DSIO_CMP, OPCODE_4)
            if (iToken == NAME) {
                if (m_dwVersion < D3DPS_VERSION(1, 4)) {
                    OPCODE("texcoord", D3DSIO_TEXCOORD, OPCODE_1)
                    else OPCODE("texkill", D3DSIO_TEXKILL, OPCODE_1)
                    else OPCODE("tex", D3DSIO_TEX, OPCODE_1)
                    else OPCODE("texbem", D3DSIO_TEXBEM, OPCODE_2)
                    else OPCODE("texbeml", D3DSIO_TEXBEML, OPCODE_2)
                    else OPCODE("texreg2ar", D3DSIO_TEXREG2AR, OPCODE_2)
                    else OPCODE("texreg2gb", D3DSIO_TEXREG2GB, OPCODE_2)
                    else OPCODE("texm3x2pad", D3DSIO_TEXM3x2PAD, OPCODE_2)
                    else OPCODE("texm3x2tex", D3DSIO_TEXM3x2TEX, OPCODE_2)
                    else OPCODE("texm3x3pad", D3DSIO_TEXM3x3PAD, OPCODE_2)
                    else OPCODE("texm3x3tex", D3DSIO_TEXM3x3TEX, OPCODE_2)
                    else OPCODE("texm3x3spec", D3DSIO_TEXM3x3SPEC, OPCODE_3)
                    else OPCODE("texm3x3vspec", D3DSIO_TEXM3x3VSPEC, OPCODE_2)
                    else OPCODE("texm3x2depth", D3DSIO_TEXM3x2DEPTH, OPCODE_2)
                    else OPCODE("texdp3", D3DSIO_TEXDP3, OPCODE_2)
                    else OPCODE("texreg2rgb", D3DSIO_TEXREG2RGB, OPCODE_2)
                    else OPCODE("texm3x3", D3DSIO_TEXM3x3, OPCODE_2)
                    else OPCODE("texdp3tex", D3DSIO_TEXDP3TEX, OPCODE_2)
                } else {
                    OPCODE("phase", D3DSIO_PHASE, OPCODE_0)
                    else OPCODE("texcrd", D3DSIO_TEXCOORD, OPCODE_2)
                    else OPCODE("texkill", D3DSIO_TEXKILL, OPCODE_1)
                    else OPCODE("texdepth", D3DSIO_TEXDEPTH, OPCODE_1)
                    else OPCODE("texld", D3DSIO_TEX, OPCODE_2)
                    else OPCODE("bem", D3DSIO_BEM, OPCODE_3)
                }
            }
        }
        if (iToken == NAME && !m_bPixelShader) {
            OPCODE("rcp", D3DSIO_RCP, OPCODE_2)
            else OPCODE("rsq", D3DSIO_RSQ, OPCODE_2)
            else OPCODE("min", D3DSIO_MIN, OPCODE_3)
            else OPCODE("max", D3DSIO_MAX, OPCODE_3)
            else OPCODE("slt", D3DSIO_SLT, OPCODE_3)
            else OPCODE("sge", D3DSIO_SGE, OPCODE_3)
            else OPCODE("exp", D3DSIO_EXP, OPCODE_2)
            else OPCODE("log", D3DSIO_LOG, OPCODE_2)
            else OPCODE("lit", D3DSIO_LIT, OPCODE_2)
            else OPCODE("dst", D3DSIO_DST, OPCODE_3)
            else OPCODE("m4x4", D3DSIO_M4x4, OPCODE_3)
            else OPCODE("m4x3", D3DSIO_M4x3, OPCODE_3)
            else OPCODE("m3x4", D3DSIO_M3x4, OPCODE_3)
            else OPCODE("m3x3", D3DSIO_M3x3, OPCODE_3)
            else OPCODE("m3x2", D3DSIO_M3x2, OPCODE_3)
            else OPCODE("expp", D3DSIO_EXPP, OPCODE_2)
            else OPCODE("logp", D3DSIO_LOGP, OPCODE_2)
        }
        if (iToken == NAME)
            return NAME;
    }
    /* The first addition is a factor; if it is none, it must be what may stand in second place */
    if (pFirst) {
        if (!m_bPixelShader)
            return NAME;
        cch = pFirstEnd - pFirst;
        if (cch > sizeof(sz) - 1)
            return NAME;
        memcpy(sz, pFirst, cch);
        sz[cch] = 0;

        if (IS("x8"))
            dwModifier = 3 << D3DSP_DSTSHIFT_SHIFT;
        else if (IS("x4"))
            dwModifier = 2 << D3DSP_DSTSHIFT_SHIFT;
        else if (IS("x2"))
            dwModifier = 1 << D3DSP_DSTSHIFT_SHIFT;
        else if (IS("d2"))
            dwModifier = 15 << D3DSP_DSTSHIFT_SHIFT;
        else if (IS("d4"))
            dwModifier = 14 << D3DSP_DSTSHIFT_SHIFT;
        else if (IS("d8"))
            dwModifier = 13 << D3DSP_DSTSHIFT_SHIFT;
        else {
            if (pSecond)
                return NAME;
            pSecond = pFirst;
            pSecondEnd = pFirstEnd;
        }
    }
    if (pSecond) {
        if (!m_bPixelShader)
            return NAME;
        cch = pSecondEnd - pSecond;
        if (cch > sizeof(sz) - 1)
            return NAME;
        memcpy(sz, pSecond, cch);
        sz[cch] = 0;

        if (!IS("sat"))
            return NAME;
        dwModifier |= D3DSPDM_SATURATE;
    }

    m_dwOpcode = dwOpcode;
    m_dwOpcodeModifier = dwModifier;
    return iToken;
}

/* The letters behind a target's point say which parts are written: xz, in this order only. Colours may be called rgba. Returns the bits of the shader's write mask; all of them if there are no letters, 0 after a
 * mistake */
DWORD CD3DXAssembler::DecodeMask(char *psz)
{
    DWORD dwMask = 0;
    UINT uLast, uPart;
    char *p;

    if (!psz || !*psz)
        return D3DSP_WRITEMASK_ALL;

    for (p = psz; *p; p++) {
        switch (*p) {
        case 'x': case 'r': uPart = 0; dwMask |= D3DSP_WRITEMASK_0; break;
        case 'y': case 'g': uPart = 1; dwMask |= D3DSP_WRITEMASK_1; break;
        case 'z': case 'b': uPart = 2; dwMask |= D3DSP_WRITEMASK_2; break;
        case 'w': case 'a': uPart = 3; dwMask |= D3DSP_WRITEMASK_3; break;
        default: goto Invalid;
        }
        if (p != psz && uPart <= uLast)
            goto Invalid;
        uLast = uPart;
    }
    return dwMask;

Invalid:
    Error("invalid mask '%s'", psz);
    m_bError = TRUE;
    return 0;
}

/* Those behind a source's point say which part goes where: four letters; the last one counts for those that are missing (.x means .xxxx). Returns the bits of the shader's swizzle, two for each part; 0 after a mistake */
DWORD CD3DXAssembler::DecodeSwizzle(char *psz)
{
    DWORD dwPart = 0;
    DWORD dwSwizzle = 0;
    char *p = psz;

    if (!psz || !*psz)
        return D3DSP_NOSWIZZLE;

    for (UINT uShift = D3DSP_SWIZZLE_SHIFT; uShift < D3DSP_SWIZZLE_SHIFT + 8; uShift += 2) {
        if (*p) {
            switch (*p) {
            case 'x': case 'r': dwPart = 0; break;
            case 'y': case 'g': dwPart = 1; break;
            case 'z': case 'b': dwPart = 2; break;
            case 'w': case 'a': dwPart = 3; break;
            default: goto Invalid;
            }
            p++;
        }
        dwSwizzle |= dwPart << uShift;
    }
    if (*p)
        goto Invalid;
    return dwSwizzle;

Invalid:
    Error("invalid swizzle '%s'", psz);
    m_bError = TRUE;
    return 0;
}

/* A register: letters, a number, and in pixel shaders an addition (r0_bias). Or, with bIndexed, c[dwIndex], where the bit D3DVS_ADDRMODE_RELATIVE in the index says that a0.x is added.
 * Returns it as in the finished shader, but without PARAMETER_TOKEN, mask and swizzle; 0 after a mistake. Whether a shader may use a register of that number is not asked here; Assemble gives the finished shader
 * to Direct3D to check */
DWORD CD3DXAssembler::DecodeRegister(char *psz, DWORD dwIndex, BOOL bIndexed)
{
    char *pNumber, *pEnd;

    for (pNumber = psz; *pNumber && isalpha(*pNumber); pNumber++)
        ;
    for (pEnd = pNumber; *pEnd && isdigit(*pEnd); pEnd++)
        ;

    BOOL bValid = TRUE;
    BOOL bNumber = *pNumber != 0;
    DWORD dwNumber = 0;
    DWORD dwModifier = 0;

    if (m_bPixelShader && *pEnd == '_') {
        if (!strcmp(pEnd, "_bias")) {
            dwModifier = D3DSPSM_BIAS;
            pEnd += 5;
        } else if (!strcmp(pEnd, "_bx2")) {
            dwModifier = D3DSPSM_SIGN;
            pEnd += 4;
        } else if (!strcmp(pEnd, "_x2")) {
            dwModifier = D3DSPSM_X2;
            pEnd += 3;
        } else if (!strcmp(pEnd, "_dz") || !strcmp(pEnd, "_db")) {
            dwModifier = D3DSPSM_DZ;
            pEnd += 3;
        } else if (!strcmp(pEnd, "_dw") || !strcmp(pEnd, "_da")) {
            dwModifier = D3DSPSM_DW;
            pEnd += 3;
        }
    }

    if (bNumber) {
        dwNumber = atoi(pNumber);
        if (dwNumber & ~D3DSP_REGNUM_MASK)
            bValid = FALSE;
    }

    if (!*pEnd && bValid) {
        if (!bIndexed) {
            char ch = *pNumber;

            *pNumber = 0;               /* only the letters now */
            if (m_bPixelShader) {
                if (!strcmp(psz, "v") && bNumber)
                    return D3DSPR_INPUT | dwModifier | dwNumber;
                if (!strcmp(psz, "r") && bNumber)
                    return D3DSPR_TEMP | dwModifier | dwNumber;
                if (!strcmp(psz, "c") && bNumber)
                    return D3DSPR_CONST | dwModifier | dwNumber;
                if (!strcmp(psz, "t") && bNumber)
                    return D3DSPR_TEXTURE | dwModifier | dwNumber;
            } else {
                if (!strcmp(psz, "oPos") && !bNumber)
                    return D3DSPR_RASTOUT | D3DSRO_POSITION;
                if (!strcmp(psz, "oPts") && !bNumber)
                    return D3DSPR_RASTOUT | D3DSRO_POINT_SIZE;
                if (!strcmp(psz, "oFog") && !bNumber)
                    return D3DSPR_RASTOUT | D3DSRO_FOG;
                if (!strcmp(psz, "v") && bNumber)
                    return D3DSPR_INPUT | dwNumber;
                if (!strcmp(psz, "r") && bNumber)
                    return D3DSPR_TEMP | dwNumber;
                if (!strcmp(psz, "c") && bNumber)
                    return D3DSPR_CONST | dwNumber;
                if (!strcmp(psz, "a") && bNumber)
                    return D3DSPR_ADDR | dwNumber;
                if (!strcmp(psz, "oD") && bNumber)
                    return D3DSPR_ATTROUT | dwNumber;
                if (!strcmp(psz, "oT") && bNumber)
                    return D3DSPR_TEXCRDOUT | dwNumber;
            }
            *pNumber = ch;
        } else {
            if (!strcmp(psz, "c") && !bNumber)
                return D3DSPR_CONST | dwModifier | dwIndex;
        }
    }

    if (!bIndexed)
        Error("invalid register '%s'", psz);
    else if (dwIndex & D3DVS_ADDRMODE_RELATIVE)
        Error("invalid register '%s[a0.x + %d]'", psz, dwIndex & D3DSP_REGNUM_MASK);
    else
        Error("invalid register '%s[%d]'", psz, dwIndex & D3DSP_REGNUM_MASK);
    m_bError = TRUE;
    return 0;
}

/* A `def` line. For a vertex shader it becomes a piece of the declaration that CreateVertexShader wants, for a pixel shader an instruction */
void CD3DXAssembler::SetConstant(DWORD dwRegister, D3DXVECTOR4 *pv)
{
    BOOL bValid = (dwRegister & D3DSP_REGTYPE_MASK) == D3DSPR_CONST && !(dwRegister & D3DVS_ADDRMODE_RELATIVE);

    if (!bValid) {
        Error("invalid constant");
        m_bError = TRUE;
    } else {
        if (m_bPixelShader) {
            m_cbConstants += 6 * sizeof(DWORD);
            m_Constants.Push(D3DSIO_DEF);
            m_Constants.Push(dwRegister | D3DSP_WRITEMASK_ALL);
        } else {
            m_cbConstants += 5 * sizeof(DWORD);
            m_Constants.Push(D3DVSD_CONST(dwRegister & D3DSP_REGNUM_MASK, 1));
        }
        m_Constants.Push(*(DWORD *) &pv->x);
        m_Constants.Push(*(DWORD *) &pv->y);
        m_Constants.Push(*(DWORD *) &pv->z);
        m_Constants.Push(*(DWORD *) &pv->w);
    }
}

/* ---- For debuggers (D3DXASM_DEBUG): comments in the finished shader. Each says its length, a word of four letters, and then what it has to say */

/* The first word of a comment with cb bytes: its length counts in DWORDs, and the four letters are among them */
#define COMMENT_FOR(cb)     D3DSHADER_COMMENT(((cb) + 3) / sizeof(DWORD) + 1)

/* The whole text of the shader. Assemble calls it only if it was given no file name */
void CD3DXAssembler::UpdateDebugText()
{
    if (m_bDebug) {
        DWORD *pdw = (DWORD *) m_pText;
        UINT cb = m_pEnd - m_pText;

        m_Code.Push(COMMENT_FOR(cb));
        m_Code.Push(MAKEFOURCC('T', 'E', 'X', 'T'));
        m_cbCode += 2 * sizeof(DWORD);
        while (cb >= sizeof(DWORD)) {
            m_Code.Push(*pdw);
            m_cbCode += sizeof(DWORD);
            pdw++;
            cb -= sizeof(DWORD);
        }
        if (cb) {
            DWORD dw = 0;

            memcpy(&dw, pdw, cb);
            m_Code.Push(dw);
            m_cbCode += sizeof(DWORD);
        }
        if (cb == sizeof(DWORD)) {      /* never so, because the loop above leaves less: a slip of the library. A 0 was to end the text, it seems */
            m_Code.Push(0);
            m_cbCode += sizeof(DWORD);
        }
    }
}

/* Called for each instruction: notes where the statement begins, for messages; and for debuggers writes the file and the line, if they are others than the last time */
void CD3DXAssembler::UpdateDebugFileLine()
{
    m_uStatementLine = m_uLine;
    if (!m_bDebug) {
        m_uDebugLine = m_uLine;
        return;
    }

    if (strcmp(m_szDebugFile, m_szFile)) {
        DWORD *pdw = (DWORD *) m_szFile;
        UINT cb = strlen(m_szFile) + 1;

        m_Code.Push(COMMENT_FOR(cb));
        m_Code.Push(MAKEFOURCC('F', 'I', 'L', 'E'));
        m_cbCode += 2 * sizeof(DWORD);
        while (cb >= sizeof(DWORD)) {
            m_Code.Push(*pdw);
            m_cbCode += sizeof(DWORD);
            pdw++;
            cb -= sizeof(DWORD);
        }
        if (cb) {
            DWORD dw = 0;

            memcpy(&dw, pdw, cb);
            m_Code.Push(dw);
            m_cbCode += sizeof(DWORD);
        }
        strcpy(m_szDebugFile, m_szFile);
    }

    if (m_uDebugLine != m_uLine) {
        m_Code.Push(D3DSHADER_COMMENT(2));
        m_Code.Push(MAKEFOURCC('L', 'I', 'N', 'E'));
        m_Code.Push(m_uLine);
        m_cbCode += 3 * sizeof(DWORD);
        m_uDebugLine = m_uLine;
    }
}

/* ---- The reader of the text: gives the next token, a sign that stands for itself, or -1 behind the end.
   NOT EQUAL to the library's code, so this text is not proven: 1,309 bytes against 1,304. All differs in the piece that reads a #line and its effects: while the name of the file is looked for, the library keeps the
   place in a register and stores it once at the end, ours stores it at every step; cchFile stays on the stack there, in ours it is in a register for a while; and so four variables lie at other places of the stack.
   Everything else is equal. By reading both do the same; ours was never run. The game does not have this function: the linker left it out. Tried: some 3,000 texts of that piece, put together by a program */
int CD3DXAssembler::Token()
{
    m_bKeyword = FALSE;

    while (m_pNext < m_pEnd) {
        char ch = *m_pNext;

        if (ch == '\n') {
            m_pNext++;
            m_uLine++;
            m_pLine = m_pNext;
            continue;
        }
        if (isspace(ch)) {
            m_pNext++;
            continue;
        }

        /* A line that a preprocessor left: #line 12 "file" */
        if (ch == '#' && m_pNext == m_pLine) {
            char *p = m_pNext;

            for (m_pNext++; m_pNext < m_pEnd && *m_pNext != '\n'; m_pNext++)
                ;
            if (m_pNext - p > 5 && !memcmp(p, "#line", 5)) {
                char *pNumber, *pNumberEnd, *pFile, *pFileEnd;
                char sz[256];

                for (; p < m_pNext && !isspace(*p); p++)
                    ;
                for (; p < m_pNext && isspace(*p); p++)
                    ;
                pNumber = p;
                for (; p < m_pNext && !isspace(*p); p++)
                    ;
                pNumberEnd = p;

                for (; p < m_pNext && *p != '"'; p++)
                    ;
                pFile = p;
                if (p < m_pNext)
                    p++;
                for (; p < m_pNext && *p != '"'; p++)
                    ;
                pFileEnd = p;

                UINT cchNumber = pNumberEnd - pNumber;
                UINT cchFile = pFileEnd - pFile;

                if (cchNumber >= sizeof(sz))
                    cchNumber = sizeof(sz) - 1;
                if (cchFile >= sizeof(m_szFile))
                    cchFile = sizeof(m_szFile) - 1;

                if (cchNumber) {
                    memcpy(sz, pNumber, cchNumber);
                    sz[cchNumber] = 0;
                    m_uLine = atoi(sz) - 1;
                }
                if (cchFile > 1) {
                    pFile++;                                                        /* the opening quote */

                    char *pTo = m_szFile;

                    while (pFile < pFileEnd) {
                        *pTo = *pFile++;
                        if (*pTo == '\\' && pFile < pFileEnd && *pFile == '\\')       /* written twice, as in C */
                            pFile++;
                        pTo++;
                    }
                    *pTo = 0;
                }
            } else {
                Error("preprocessor directives are not supported");
            }
            continue;
        }

        /* Comments: ; and // to the end of the line, and those of C */
        if (ch == ';' || (ch == '/' && m_pNext + 1 < m_pEnd && m_pNext[1] == '/')) {
            for (m_pNext++; m_pNext < m_pEnd && *m_pNext != '\n'; m_pNext++)
                ;
            continue;
        }
        if (ch == '/' && m_pNext + 1 < m_pEnd && m_pNext[1] == '*') {
            for (m_pNext += 2; ; m_pNext++) {
                if (m_pNext >= m_pEnd) {
                    Error("comment extends past end-of-file");
                    break;
                }
                if (*m_pNext == '*' && m_pNext + 1 < m_pEnd && m_pNext[1] == '/') {
                    m_pNext += 2;
                    break;
                }
                if (*m_pNext == '\n') {
                    m_uLine++;
                    m_pLine = m_pNext + 1;
                }
            }
            continue;
        }

        /* A name, or one of the words */
        if (isalpha(ch)) {
            char *p = m_pNext;
            UINT cch;
            int iToken;

            for (m_pNext++; m_pNext < m_pEnd && (isalnum(*m_pNext) || *m_pNext == '_'); m_pNext++)
                ;
            cch = m_pNext - p;
            if (cch >= sizeof(m_szToken))
                cch = sizeof(m_szToken) - 1;
            memcpy(m_szToken, p, cch);
            m_szToken[cch] = 0;

            m_bKeyword = TRUE;
            if (!strcmp(m_szToken, "vs"))
                return VS;
            if (!strcmp(m_szToken, "ps"))
                return PS;
            if (!strcmp(m_szToken, "def"))
                return DEF;
            iToken = DecodeOpcode();
            if (iToken == NAME)
                m_bKeyword = FALSE;
            return iToken;
        }

        /* A number. In the version (vs.1.1) the point is a sign of its own */
        if (isdigit(ch)) {
            char *p = m_pNext;
            UINT cch;
            int iToken = INTEGER;

            for (m_pNext++; m_pNext < m_pEnd; m_pNext++) {
                if (!isdigit(*m_pNext)) {
                    if ((m_dwVersion && (*m_pNext == '.' || *m_pNext == 'e')) || ((*m_pNext == '+' || *m_pNext == '-') && m_pNext[-1] == 'e'))
                        iToken = FLOAT;
                    else
                        break;
                }
            }
            cch = m_pNext - p;
            if (cch >= sizeof(m_szToken))
                cch = sizeof(m_szToken) - 1;
            memcpy(m_szToken, p, cch);
            m_szToken[cch] = 0;

            if (m_dwVersion && m_pNext < m_pEnd && *m_pNext == 'f') {
                iToken = FLOAT;
                m_pNext++;
            }
            return iToken;
        }

        if (*m_pNext == '+')
            m_bKeyword = TRUE;
        m_pNext++;
        return ch;
    }

    if (m_pNext == m_pEnd) {
        m_pNext++;
        m_bKeyword = TRUE;
        return END;
    }
    return -1;
}

/* ---- What each rule of the grammar means. The numbers are not those of the rules: 2 and 3 are missing here (d3dxasm_parse says which rule calls with which). A rule without a case here needs nothing to be done.
 * What stands last in the text comes off the stacks first */
void CD3DXAssembler::Production(UINT uRule)
{
    DWORD dwInteger;
    DWORD dwOpcode;
    DWORD dwSource;
    char *psz;
    float f;
    DWORD dwModifier;
    DWORD dwSource2;
    DWORD dwSource3;
    DWORD dw;
    D3DXVECTOR4 v;

    switch (uRule) {
    case 4:                                     /* version: vs.1.1 */
        m_Integers.Pop(&dwSource);
        m_Integers.Pop(&dw);
        if ((dw | dwSource) & 0xffffff00) {
            Error("invalid version");
        } else {
            m_bPixelShader = FALSE;
            m_dwVersion = D3DVS_VERSION(dw, dwSource);
            m_uStatementLine = m_uLine;
        }
        break;

    case 5:                                     /* ps.1.1 */
        m_Integers.Pop(&dwSource);
        m_Integers.Pop(&dw);
        if ((dw | dwSource) & 0xffffff00) {
            Error("invalid version");
        } else {
            m_bPixelShader = TRUE;
            m_dwVersion = D3DPS_VERSION(dw, dwSource);
            m_uStatementLine = m_uLine;
        }
        break;

    case 10:                                    /* constant */
        m_Registers.Pop(&dw);
        m_Floats.Pop((DWORD *) &v.w);
        m_Floats.Pop((DWORD *) &v.z);
        m_Floats.Pop((DWORD *) &v.y);
        m_Floats.Pop((DWORD *) &v.x);
        SetConstant(dw, &v);
        break;

    case 13:                                    /* instruction without operands */
        m_Opcodes.Pop(&dwModifier);
        m_Opcodes.Pop(&dwOpcode);
        m_Code.Push(dwOpcode);
        m_cbCode += sizeof(DWORD);
        break;

    case 14:                                    /* a target */
        m_Registers.Pop(&dw);
        m_Opcodes.Pop(&dwModifier);
        m_Opcodes.Pop(&dwOpcode);
        m_Code.Push(dwOpcode);
        m_Code.Push(dw | dwModifier);
        m_cbCode += 2 * sizeof(DWORD);
        break;

    case 15:                                    /* a target and a source */
        m_Registers.Pop(&dwSource);
        m_Registers.Pop(&dw);
        m_Opcodes.Pop(&dwModifier);
        m_Opcodes.Pop(&dwOpcode);
        m_Code.Push(dwOpcode);
        m_Code.Push(dw | dwModifier);
        m_Code.Push(dwSource);
        m_cbCode += 3 * sizeof(DWORD);
        break;

    case 16:                                    /* two sources. Vertex shaders have no `sub`: it becomes `add` with the second source negated */
        m_Registers.Pop(&dwSource2);
        m_Registers.Pop(&dwSource);
        m_Registers.Pop(&dw);
        m_Opcodes.Pop(&dwModifier);
        m_Opcodes.Pop(&dwOpcode);
        if (!m_bPixelShader && (dwOpcode & D3DSI_OPCODE_MASK) == D3DSIO_SUB) {
            dwOpcode = (dwOpcode & ~D3DSI_OPCODE_MASK) | D3DSIO_ADD;
            dwSource2 ^= D3DSPSM_NEG;
        }
        m_Code.Push(dwOpcode);
        m_Code.Push(dw | dwModifier);
        m_Code.Push(dwSource);
        m_Code.Push(dwSource2);
        m_cbCode += 4 * sizeof(DWORD);
        break;

    case 17:                                    /* three */
        m_Registers.Pop(&dwSource3);
        m_Registers.Pop(&dwSource2);
        m_Registers.Pop(&dwSource);
        m_Registers.Pop(&dw);
        m_Opcodes.Pop(&dwModifier);
        m_Opcodes.Pop(&dwOpcode);
        m_Code.Push(dwOpcode);
        m_Code.Push(dw | dwModifier);
        m_Code.Push(dwSource);
        m_Code.Push(dwSource2);
        m_Code.Push(dwSource3);
        m_cbCode += 5 * sizeof(DWORD);
        break;

    case 18:                                    /* target: all parts are written */
        m_Registers.Pop(&dw);
        dw |= D3DSP_WRITEMASK_ALL;
        m_Registers.Push(dw);
        break;

    case 19:                                    /* or only some */
        m_Names.Pop(&psz);
        m_NameLines.Pop((DWORD *) &m_uNameLine);
        m_bUseNameLine = TRUE;
        m_Registers.Pop(&dw);
        dw = (dw & ~D3DSP_WRITEMASK_ALL) | DecodeMask(psz);
        m_Registers.Push(dw);
        delete psz;
        m_bUseNameLine = FALSE;
        break;

#define IS_CONSTANT_IN_14(dw)   (m_dwVersion == D3DPS_VERSION(1, 4) && ((dw) & D3DSP_REGTYPE_MASK) == D3DSPR_CONST)

    case 20:                                    /* source */
        m_Registers.Pop(&dw);
        m_Registers.Push(dw);
        if (IS_CONSTANT_IN_14(dw) && (dw & D3DSP_SRCMOD_MASK))
            Error("constant modifiers not supported in ps.1.4");
        break;

    case 21:                                    /* negated */
        m_Registers.Pop(&dw);
        if (IS_CONSTANT_IN_14(dw)) {
            Error("constant modifiers not supported in ps.1.4");
        } else {
            switch (dw & D3DSP_SRCMOD_MASK) {
            case D3DSPSM_NONE: dw = (dw & ~D3DSP_SRCMOD_MASK) | D3DSPSM_NEG; break;
            case D3DSPSM_BIAS: dw = (dw & ~D3DSP_SRCMOD_MASK) | D3DSPSM_BIASNEG; break;
            case D3DSPSM_SIGN: dw = (dw & ~D3DSP_SRCMOD_MASK) | D3DSPSM_SIGNNEG; break;
            case D3DSPSM_X2:   dw = (dw & ~D3DSP_SRCMOD_MASK) | D3DSPSM_X2NEG; break;
            case D3DSPSM_DZ:
            case D3DSPSM_DW:   Error("negate and divide modifiers cannot be combined"); break;
            }
        }
        m_Registers.Push(dw);
        break;

    case 22:                                    /* 1-r0. That it is a 1 nobody checks */
        m_Integers.Pop(&dwInteger);
        m_Registers.Pop(&dw);
        if (!m_bPixelShader)
            Error("complement not supported in vertex shaders");
        else if (IS_CONSTANT_IN_14(dw))
            Error("constant modifiers not supported in ps.1.4");
        else if (dw & D3DSP_SRCMOD_MASK)
            Error("complement cannot be used with other modifiers");
        dw = (dw & ~D3DSP_SRCMOD_MASK) | D3DSPSM_COMP;
        m_Registers.Push(dw);
        break;

    case 23:                                    /* a register that is read: the parts in their order */
        m_Registers.Pop(&dw);
        m_Registers.Push((dw & ~D3DSP_SWIZZLE_MASK) | D3DSP_NOSWIZZLE);
        break;

    case 24:                                    /* or in another */
        m_Names.Pop(&psz);
        m_NameLines.Pop((DWORD *) &m_uNameLine);
        m_bUseNameLine = TRUE;
        m_Registers.Pop(&dw);
        m_Registers.Push((dw & ~D3DSP_SWIZZLE_MASK) | DecodeSwizzle(psz));
        delete psz;
        m_bUseNameLine = FALSE;
        break;

    case 25:                                    /* register */
        m_Names.Pop(&psz);
        m_NameLines.Pop((DWORD *) &m_uNameLine);
        m_bUseNameLine = TRUE;
        m_Registers.Push(PARAMETER_TOKEN | DecodeRegister(psz, 0, FALSE));
        delete psz;
        m_bUseNameLine = FALSE;
        break;

    case 26:                                    /* c[index] */
        m_Names.Pop(&psz);
        m_NameLines.Pop((DWORD *) &m_uNameLine);
        m_bUseNameLine = TRUE;
        m_Registers.Pop(&dwInteger);
        m_Registers.Push(PARAMETER_TOKEN | DecodeRegister(psz, dwInteger, TRUE));
        delete psz;
        m_bUseNameLine = FALSE;
        break;

#define A0_X    (PARAMETER_TOKEN | D3DSPR_ADDR)     /* the first address register, and its x four times */

    case 27:                                    /* index: a0.x */
        m_Registers.Pop(&dwInteger);
        if (m_bPixelShader)
            Error("syntax error");
        else if (dwInteger != A0_X)
            Error("illegal register in index expression");
        m_Registers.Push(D3DVS_ADDRMODE_RELATIVE);
        break;

    case 28:                                    /* a number */
        m_Integers.Pop(&dwInteger);
        if (dwInteger & ~D3DSP_REGNUM_MASK)
            Error("illegal register number");
        m_Registers.Push(dwInteger);
        break;

    case 29:                                    /* a0.x + ... */
        m_Registers.Pop(&dw);
        m_Registers.Pop(&dwInteger);
        if (m_bPixelShader)
            Error("syntax error");
        else if (dwInteger != A0_X)
            Error("illegal register in index expression");
        else if (dw & D3DVS_ADDRMODE_RELATIVE)
            Error("a0.x can only appear once in an index expression");
        m_Registers.Push(dw | D3DVS_ADDRMODE_RELATIVE);
        break;

    case 30:                                    /* a number + ... */
        m_Integers.Pop(&dwInteger);
        m_Registers.Pop(&dw);
        if (((dw & D3DSP_REGNUM_MASK) + dwInteger) & ~D3DSP_REGNUM_MASK)
            Error("illegal register number");
        m_Registers.Push((dw & ~D3DSP_REGNUM_MASK) | ((dw + dwInteger) & D3DSP_REGNUM_MASK));
        break;

    case 31:                                    /* def */
        m_uStatementLine = m_uLine;
        break;

    case 32:                                    /* the name of an instruction, by the number of its operands */
    case 34:
    case 36:
    case 38:
    case 40:
        m_Opcodes.Push(m_dwOpcode);
        m_Opcodes.Push(m_dwOpcodeModifier);
        UpdateDebugFileLine();
        break;

    case 33:                                    /* with a + in front */
    case 35:
    case 37:
    case 39:
    case 41:
        if (!m_bPixelShader)
            Error("coissue not supported in vertex shaders");
        m_Opcodes.Push(m_dwOpcode | D3DSI_COISSUE);
        m_Opcodes.Push(m_dwOpcodeModifier);
        UpdateDebugFileLine();
        break;

    case 42:                                    /* number: 1 */
    case 43:                                    /* +1 */
        m_Integers.Pop(&dwInteger);
        f = (float) dwInteger;
        m_Floats.Push(*(DWORD *) &f);
        break;

    case 44:                                    /* -1 */
        m_Integers.Pop(&dwInteger);
        f = -(float) dwInteger;
        m_Floats.Push(*(DWORD *) &f);
        break;

    case 47:                                    /* -1.5. (45 and 46, 1.5 and +1.5, lie on m_Floats already) */
        m_Floats.Pop((DWORD *) &f);
        f = -f;
        m_Floats.Push(*(DWORD *) &f);
        break;

    case 48:                                    /* name */
        m_Names.Push(m_szToken);
        m_NameLines.Push(m_uLine);
        break;

    case 49:                                    /* integer */
        m_Integers.Push(atoi(m_szToken));
        break;

    case 50:                                    /* float */
        sscanf(m_szToken, "%f", &f);
        m_Floats.Push(*(DWORD *) &f);
        break;
    }

    if (FAILED(m_Names.GetLastError()) || FAILED(m_NameLines.GetLastError()) || FAILED(m_Integers.GetLastError()) || FAILED(m_Registers.GetLastError()) || FAILED(m_Code.GetLastError()) || FAILED(m_Floats.GetLastError()))
        Error("Internal assembler error! %d", 955);             /* the line in Microsoft's source (__LINE__) */
}

/* ---- The parser. Everybody's, see the head of the file */

#define TOKEN()             CD3DXAssembler::s_pAsm->Token()
#define PARSE_ERROR(sz)     CD3DXAssembler::s_pAsm->Error(sz)
#define PRODUCTION(n)       CD3DXAssembler::s_pAsm->Production(n); break;

#define ERROR_TOKEN     256         /* the token `error`, which the grammar never uses */
#define FINAL_STATE     3

/* Is there an entry for this token (or rule) in the row? The rows lie over each other in one table; d3dxasm_check says to which row a place belongs */
#define LOOK(iRow, i)   ((n = (iRow)) && (n += (i)) >= 0 && n <= D3DXASM_TABLESIZE && d3dxasm_check[n] == (i))

/* Reads the whole text. Returns 0 if it fits the grammar, 1 if not (or if the stack is full). In short: the state on top of the stack and the next token choose one of two things: "shift" puts the token's state
 * on the stack; "reduce" has recognised rule n, calls Production, takes the states of the rule's m parts off, and goes to the state that follows such a rule. The grammar has no rule for mistakes, so the first
 * syntax error ends it; for mistakes that Production finds it does not stop */
int d3dxasm_parse()
{
    int m, n, iState;

    d3dxasm_nerrs = 0;
    d3dxasm_errflag = 0;
    d3dxasm_char = -1;

    d3dxasm_ssp = d3dxasm_ss;
    d3dxasm_vsp = d3dxasm_vs;
    *d3dxasm_ssp = iState = 0;

Loop:
    if (n = d3dxasm_defred[iState])
        goto Reduce;
    if (d3dxasm_char < 0) {
        if ((d3dxasm_char = TOKEN()) < 0)
            d3dxasm_char = 0;
    }
    if (LOOK(d3dxasm_sindex[iState], d3dxasm_char)) {
        if (d3dxasm_ssp >= d3dxasm_ss + STACK_DEPTH - 1)
            goto Overflow;
        *++d3dxasm_ssp = iState = d3dxasm_table[n];
        *++d3dxasm_vsp = d3dxasm_lval;
        d3dxasm_char = -1;
        if (d3dxasm_errflag > 0)
            --d3dxasm_errflag;
        goto Loop;
    }
    if (LOOK(d3dxasm_rindex[iState], d3dxasm_char)) {
        n = d3dxasm_table[n];
        goto Reduce;
    }

    if (!d3dxasm_errflag) {
        PARSE_ERROR("syntax error");
        ++d3dxasm_nerrs;
    }
    if (d3dxasm_errflag < 3) {
        d3dxasm_errflag = 3;
        for (;;) {
            if (LOOK(d3dxasm_sindex[*d3dxasm_ssp], ERROR_TOKEN)) {
                if (d3dxasm_ssp >= d3dxasm_ss + STACK_DEPTH - 1)
                    goto Overflow;
                *++d3dxasm_ssp = iState = d3dxasm_table[n];
                *++d3dxasm_vsp = d3dxasm_lval;
                goto Loop;
            } else {
                if (d3dxasm_ssp <= d3dxasm_ss)
                    goto Abort;
                --d3dxasm_ssp;
                --d3dxasm_vsp;
            }
        }
    } else {
        if (d3dxasm_char == 0)
            goto Abort;
        d3dxasm_char = -1;
        goto Loop;
    }

Reduce:
    m = d3dxasm_len[n];
    d3dxasm_val = d3dxasm_vsp[1 - m];
    switch (n) {
    case  1: PRODUCTION(0)
    case  2: PRODUCTION(1)
    case  3: PRODUCTION(4)
    case  4: PRODUCTION(5)
    case  5: PRODUCTION(6)
    case  6: PRODUCTION(7)
    case  7: PRODUCTION(8)
    case  8: PRODUCTION(9)
    case  9: PRODUCTION(10)
    case 10: PRODUCTION(11)
    case 11: PRODUCTION(12)
    case 12: PRODUCTION(13)
    case 13: PRODUCTION(14)
    case 14: PRODUCTION(15)
    case 15: PRODUCTION(16)
    case 16: PRODUCTION(17)
    case 17: PRODUCTION(18)
    case 18: PRODUCTION(19)
    case 19: PRODUCTION(20)
    case 20: PRODUCTION(21)
    case 21: PRODUCTION(22)
    case 22: PRODUCTION(23)
    case 23: PRODUCTION(24)
    case 24: PRODUCTION(25)
    case 25: PRODUCTION(26)
    case 26: PRODUCTION(27)
    case 27: PRODUCTION(28)
    case 28: PRODUCTION(29)
    case 29: PRODUCTION(30)
    case 30: PRODUCTION(31)
    case 31: PRODUCTION(32)
    case 32: PRODUCTION(33)
    case 33: PRODUCTION(34)
    case 34: PRODUCTION(35)
    case 35: PRODUCTION(36)
    case 36: PRODUCTION(37)
    case 37: PRODUCTION(38)
    case 38: PRODUCTION(39)
    case 39: PRODUCTION(40)
    case 40: PRODUCTION(41)
    case 41: PRODUCTION(42)
    case 42: PRODUCTION(43)
    case 43: PRODUCTION(44)
    case 44: PRODUCTION(45)
    case 45: PRODUCTION(46)
    case 46: PRODUCTION(47)
    case 47: PRODUCTION(48)
    case 48: PRODUCTION(49)
    case 49: PRODUCTION(50)
    }

    d3dxasm_ssp -= m;
    iState = *d3dxasm_ssp;
    d3dxasm_vsp -= m;
    m = d3dxasm_lhs[n];
    if (iState == 0 && m == 0) {
        iState = FINAL_STATE;
        *++d3dxasm_ssp = FINAL_STATE;
        *++d3dxasm_vsp = d3dxasm_val;
        if (d3dxasm_char < 0) {
            if ((d3dxasm_char = TOKEN()) < 0)
                d3dxasm_char = 0;
        }
        if (d3dxasm_char == 0)
            goto Accept;
        goto Loop;
    }
    if (LOOK(d3dxasm_gindex[m], iState))
        iState = d3dxasm_table[n];
    else
        iState = d3dxasm_dgoto[m];
    if (d3dxasm_ssp >= d3dxasm_ss + STACK_DEPTH - 1)
        goto Overflow;
    *++d3dxasm_ssp = iState;
    *++d3dxasm_vsp = d3dxasm_val;
    goto Loop;

Overflow:
    PARSE_ERROR("yacc stack overflow");
Abort:
    return 1;
Accept:
    return 0;
}

/* ---- The whole */

typedef HRESULT (WINAPI *VALIDATE_VERTEX_SHADER)(DWORD *pdwShader, DWORD *pdwDeclaration, D3DCAPS8 *pCaps, BOOL bErrors, char **ppszErrors);
typedef HRESULT (WINAPI *VALIDATE_PIXEL_SHADER)(DWORD *pdwShader, D3DCAPS8 *pCaps, BOOL bErrors, char **ppszErrors);

/* Assembles a shader. pSrcData is its text, SrcDataLen the length, pSrcFile (or NULL) the name for messages, uLine the number of its first line. Flags: D3DXASM_ of the SDK. The three buffers are for a vertex shader's
 * constants, as a piece of the declaration that CreateVertexShader wants, for the shader, and for the messages; each pointer may be NULL, but ppCompiledShader only together with D3DXASM_SKIPVALIDATION (see
 * pShader). Returns D3DXERR_INVALIDDATA if there was a mistake. A shader that only Direct3D's validation refuses is given out all the same.
 * `new` returns NULL when memory runs out, it does not throw */
HRESULT CD3DXAssembler::Assemble(LPCVOID pSrcData, UINT SrcDataLen, LPCSTR pSrcFile, UINT uLine, DWORD Flags, ID3DXBuffer **ppConstants, ID3DXBuffer **ppCompiledShader, ID3DXBuffer **ppCompilationErrors)
{
    HRESULT hr;
    CD3DXBuffer *pShader;       /* a slip of the library: without ppCompiledShader nothing sets it, and the validation below reads it all the same */

    if (ppConstants)
        *ppConstants = NULL;
    if (ppCompiledShader)
        *ppCompiledShader = NULL;
    if (ppCompilationErrors)
        *ppCompilationErrors = NULL;
    if (!pSrcData || !SrcDataLen)
        return D3DERR_INVALIDCALL;

    m_pText = (char *) pSrcData;
    m_pLine = (char *) pSrcData;
    m_pNext = (char *) pSrcData;
    m_pEnd = (char *) pSrcData + SrcDataLen;
    m_uLine = uLine ? uLine : 1;
    m_bDebug = Flags & D3DXASM_DEBUG;
    m_bKeyword = FALSE;
    m_uStatementLine = 0;
    m_bUseNameLine = FALSE;
    m_uNameLine = 0;
    m_bPixelShader = FALSE;
    m_dwVersion = 0;
    if (pSrcFile) {
        strcpy(m_szFile, pSrcFile);
    } else {
        m_szFile[0] = 0;
        UpdateDebugText();
    }
    m_szDebugFile[0] = 0;
    m_uDebugLine = 0;

    /* sscanf must know the point in 0.5, whatever country the program is set to */
    char *pszLocale = _strdup(setlocale(LC_NUMERIC, NULL));

    if (!pszLocale || strcmp(pszLocale, "C"))
        setlocale(LC_NUMERIC, "C");
    if (d3dxasm_parse())
        m_bError = TRUE;
    if (pszLocale) {
        if (strcmp(pszLocale, "C"))
            setlocale(LC_NUMERIC, pszLocale);
        free(pszLocale);
    }

    /* A vertex shader's constants by themselves, taken off their stack from the end */
    if (!m_bError && ppConstants && !m_bPixelShader) {
        CD3DXBuffer *pBuffer = new CD3DXBuffer;

        if (!pBuffer)
            return E_OUTOFMEMORY;
        if (FAILED(hr = pBuffer->Init(m_cbConstants))) {
            delete pBuffer;
            return E_OUTOFMEMORY;
        }

        BYTE *pb = (BYTE *) pBuffer->GetBufferPointer();

        while (m_cbConstants) {
            m_cbConstants -= sizeof(DWORD);
            m_Constants.Pop((DWORD *) (pb + m_cbConstants));
        }
        *ppConstants = pBuffer;
    }

    /* The shader: version, a comment with the assembler's name, a pixel shader's constants, the instructions, the end */
    if (!m_bError && ppCompiledShader) {
        char szAssembler[] = "D3DX8 Shader Assembler Version 0.91";
        UINT cbCode = m_cbCode;
        UINT cbShader = cbCode + sizeof(szAssembler) + 3 * sizeof(DWORD);

        if (m_bPixelShader)
            cbShader += m_cbConstants;

        CD3DXBuffer *pBuffer = new CD3DXBuffer;

        pShader = pBuffer;
        if (!pBuffer)
            return E_OUTOFMEMORY;
        if (FAILED(hr = pBuffer->Init(cbShader))) {
            delete pBuffer;
            return E_OUTOFMEMORY;
        }

        DWORD *pdwShader = (DWORD *) pBuffer->GetBufferPointer();
        DWORD *pdwEnd, *pdw;

        pdwShader[0] = m_dwVersion;
        pdwShader[1] = D3DSHADER_COMMENT(sizeof(szAssembler) / sizeof(DWORD));
        memset(&pdwShader[2], 0, sizeof(szAssembler));
        memcpy(&pdwShader[2], szAssembler, sizeof(szAssembler));

        pdwEnd = (DWORD *) ((BYTE *) pdwShader + cbShader);
        pdwEnd[-1] = D3DSIO_END;
        pdw = pdwEnd - 2;
        while (cbCode) {
            m_Code.Pop(pdw--);
            cbCode -= sizeof(DWORD);
        }
        if (m_bPixelShader) {
            while (m_cbConstants) {
                m_Constants.Pop(pdw--);
                m_cbConstants -= sizeof(DWORD);
            }
        }
        *ppCompiledShader = pBuffer;
    }

    /* Direct3D itself says whether the shader is a good one */
    if (!m_bError && !(Flags & D3DXASM_SKIPVALIDATION)) {
        if (m_cbCode) {
            HMODULE hD3D8 = NULL;
            BOOL bDebugRuntime = FALSE;
            HKEY hKey;

            if (RegOpenKeyA(HKEY_LOCAL_MACHINE, "SOFTWARE\\Microsoft\\Direct3D", &hKey) == ERROR_SUCCESS) {
                DWORD dwType, dwValue;
                DWORD cbValue = sizeof(dwValue);

                if (RegQueryValueExA(hKey, "LoadDebugRuntime", NULL, &dwType, (BYTE *) &dwValue, &cbValue) == ERROR_SUCCESS && dwType == REG_DWORD && cbValue == sizeof(dwValue))
                    bDebugRuntime = dwValue != 0;
                RegCloseKey(hKey);
                if (bDebugRuntime) {
                    if (!(hD3D8 = GetModuleHandleA("d3d8d.dll")))
                        hD3D8 = LoadLibraryA("d3d8d.dll");
                }
            }
            if (!hD3D8) {
                if (!(hD3D8 = GetModuleHandleA("d3d8.dll")))
                    hD3D8 = LoadLibraryA("d3d8.dll");
            }

            if (hD3D8) {
                char *pszErrors = NULL;
                char **ppszErrors = ppCompilationErrors ? &pszErrors : NULL;
                BOOL bErrors = ppCompilationErrors != NULL;

                if (m_bPixelShader) {
                    VALIDATE_PIXEL_SHADER pfnValidate = (VALIDATE_PIXEL_SHADER) GetProcAddress(hD3D8, "ValidatePixelShader");

                    if (pfnValidate)
                        hr = pfnValidate((DWORD *) pShader->GetBufferPointer(), NULL, bErrors, ppszErrors);
                } else {
                    VALIDATE_VERTEX_SHADER pfnValidate = (VALIDATE_VERTEX_SHADER) GetProcAddress(hD3D8, "ValidateVertexShader");

                    if (pfnValidate)
                        hr = pfnValidate((DWORD *) pShader->GetBufferPointer(), NULL, NULL, bErrors, ppszErrors);
                }
                if (FAILED(hr))
                    m_bError = TRUE;
                if (pszErrors) {
                    m_Errors.Push(pszErrors);
                    m_cErrors++;
                    HeapFree(GetProcessHeap(), 0, pszErrors);
                }
            }
        } else {
            Error("statement expected");
        }
    }

    if (m_cErrors && ppCompilationErrors) {
        if (FAILED(hr = m_Errors.GenerateStringBuffer(ppCompilationErrors)))
            return hr;
    }
    return m_bError ? D3DXERR_INVALIDDATA : S_OK;
}
