// Direct3D, vshader.cpp: vertex shaders. A shader says where the attributes of a vertex lie in the vertex buffers (the "streams") and may bring a program for
// the chip.
// D3DDevice_CreateVertexShader turns a declaration and a program into a VertexShader: its slots, and ready commands that load the program and the constants.
// D3DDevice_LoadVertexShader copies these commands into the push buffer, D3DDevice_SelectVertexShader makes the chip use the program; D3DDevice_SetVertexShader
// (setvshader.cpp) does both.
// The chip has room for 136 instructions of four words and 192 constants of four numbers. What the game loads is also kept in the device and in
// g_VertexShaderConstants, unless the device is "pure" (the two functions for one and for four constants do not ask that).
#include "state.h"

namespace D3D {

// Nothing in the program reads this number; it stands in front of the tables of this file.
extern const float g_Unread18df90 = -8.0f;

// The size in bytes of one number, by the lower four bits of a type (D3DVSDT_), and how many numbers there are, by the upper four.
extern const BYTE g_TypeSize[] = { 1, 2, 4, 0, 1, 2, 4, 0 };
extern const BYTE g_TypeCount[] = { 0, 1, 2, 3, 4, 0, 0, 3 };

extern const D3DMATRIX g_IdentityMatrix = {
    1.0f, 0.0f, 0.0f, 0.0f,
    0.0f, 1.0f, 0.0f, 0.0f,
    0.0f, 0.0f, 1.0f, 0.0f,
    0.0f, 0.0f, 0.0f, 1.0f
};

// Constants 60 to 62, which the chip's own transformation and lighting works with. HalGrInit3d (mphal.cpp) sets them for the first time,
// D3DDevice_SetShaderConstantMode puts them back.
extern const float g_FixedFunctionConstants[12] = {        // ours
    0.0f, 0.5f, 1.0f, 2.0f,
    -1.0f, 0.0f, 1.0f, 2.0f,
    0.0f, 0.0f, -1.0f, 0.0f
};

// Programs, in the chip's own code, for vertices that the game has already transformed (D3DFVF_XYZRHW). Each line is an instruction. All three do this (v:
// attributes of the vertex, by D3DVSDE_; c0, c1: constants that CommonSetPassthroughProgram sets):
//     r1 = v0;  r1.w = 1 / v0.w;  position = r1 * c0 + c1;  diffuse = v3;  specular = v4;  back diffuse = v7;  back specular = v8;
//     point size = v1.x;  texture coordinates 0 to 3 = v9 to v12
// They differ in what the fog is counted from: the first takes 1 / v0.w (that is w), the second v0.z, the third v4.w (the alpha of the specular color, if
// D3DRS_FOGTABLEMODE is off).
// The numbers are all that the game's program has of them. They were read with the layout of the chip's instructions as it is commonly described; with it they
// make sense throughout.
extern const DWORD g_PassthroughProgramFogW[] = {      // ours
    0x00000000, 0x0020001b, 0x0836106c, 0x2f100ff8,
    0x00000000, 0x0420061b, 0x083613fc, 0x5011f818,
    0x00000000, 0x0400001b, 0x083613fc, 0x2070f82c,
    0x00000000, 0x0240081b, 0x1436186c, 0x2f20f824,
    0x00000000, 0x0060201b, 0x2436106c, 0x3070f800,
    0x00000000, 0x00200200, 0x0836106c, 0x2070f830,
    0x00000000, 0x00200e1b, 0x0836106c, 0x2070f838,
    0x00000000, 0x0020101b, 0x0836106c, 0x2070f840,
    0x00000000, 0x0020121b, 0x0836106c, 0x2070f848,
    0x00000000, 0x0020141b, 0x0836106c, 0x2070f850,
    0x00000000, 0x0020161b, 0x0836106c, 0x2070f858,
    0x00000000, 0x0020181b, 0x0836106c, 0x2070f861,
};
extern const DWORD g_PassthroughProgramFogZ[] = {      // ours
    0x00000000, 0x022000aa, 0x0836086c, 0x201ff828,
    0x00000000, 0x0020081b, 0x0836106c, 0x2070f820,
    0x00000000, 0x0420061b, 0x083613fc, 0x5011f818,
    0x00000000, 0x00200e1b, 0x0836106c, 0x2070f838,
    0x00000000, 0x0240021b, 0x14361800, 0x2f20f834,
    0x00000000, 0x0060201b, 0x2436106c, 0x3070f800,
    0x00000000, 0x0020101b, 0x0836106c, 0x2070f840,
    0x00000000, 0x0020121b, 0x0836106c, 0x2070f848,
    0x00000000, 0x0020141b, 0x0836106c, 0x2070f850,
    0x00000000, 0x0020161b, 0x0836106c, 0x2070f858,
    0x00000000, 0x0020181b, 0x0836106c, 0x2070f861,
};
extern const DWORD g_PassthroughProgram[] = {          // ours
    0x00000000, 0x0020001b, 0x0836106c, 0x2f100ff8,
    0x00000000, 0x0420061b, 0x083613fc, 0x5011f818,
    0x00000000, 0x002008ff, 0x0836106c, 0x2070f828,
    0x00000000, 0x0240081b, 0x1436186c, 0x2f20f824,
    0x00000000, 0x0060201b, 0x2436106c, 0x3070f800,
    0x00000000, 0x00200200, 0x0836106c, 0x2070f830,
    0x00000000, 0x00200e1b, 0x0836106c, 0x2070f838,
    0x00000000, 0x0020101b, 0x0836106c, 0x2070f840,
    0x00000000, 0x0020121b, 0x0836106c, 0x2070f848,
    0x00000000, 0x0020141b, 0x0836106c, 0x2070f850,
    0x00000000, 0x0020161b, 0x0836106c, 0x2070f858,
    0x00000000, 0x0020181b, 0x0836106c, 0x2070f861,
};

// How many numbers a texture coordinate has, by the two bits that a vertex format gives it (D3DFVF_TEXCOORDSIZEn of the PC).
extern const DWORD g_TexCoordSize[4] = { 2, 3, 4, 1 };      // ours

inline VertexShader *VshdHandleToPtr(DWORD Handle) { return (VertexShader *)(Handle - 1); }      // a handle is a pointer with the lowest bit set

// A new shader has no attributes.
inline void ResetSlots(VertexShader *pVertexShader)
{
    for (DWORD i = 0; i < 16; i++)
        pVertexShader->Slot[i].SizeAndType = D3DVSDT_NONE;
}

// Sets a shader up for a vertex format (D3DFVF_). Such a vertex lies in stream 0, and its attributes follow each other in a fixed order: position, weights,
// normal, diffuse, specular, texture coordinates.
void WINAPI TranslateFvf(VertexShader *pVertexShader, DWORD FVF)
{
    pVertexShader->Flags = 0;
    pVertexShader->Dimensionality = 0;
    ResetSlots(pVertexShader);

    DWORD Position = FVF & D3DFVF_POSITION_MASK;
    DWORD Offset = 0;
    if (Position == D3DFVF_XYZRHW) {
        pVertexShader->Flags |= VERTEXSHADER_PASSTHROUGH;
        pVertexShader->Slot[D3DVSDE_POSITION].SizeAndType = D3DVSDT_FLOAT4;
        Offset = 4 * sizeof(float);
    } else if (Position != 0) {
        pVertexShader->Slot[D3DVSDE_POSITION].SizeAndType = D3DVSDT_FLOAT3;
        Offset = 3 * sizeof(float);
        if (Position >= D3DFVF_XYZB1) {
            DWORD Weights = (Position - D3DFVF_XYZB1) / 2 + 1;

            pVertexShader->Slot[D3DVSDE_BLENDWEIGHT].Offset = Offset;
            pVertexShader->Slot[D3DVSDE_BLENDWEIGHT].SizeAndType = D3DVSDT_FLOAT(Weights);
            Offset += Weights * sizeof(float);
        }
    }
    if (FVF & D3DFVF_NORMAL) {
        pVertexShader->Slot[D3DVSDE_NORMAL].Offset = Offset;
        pVertexShader->Slot[D3DVSDE_NORMAL].SizeAndType = D3DVSDT_FLOAT3;
        Offset += 3 * sizeof(float);
    }
    if (FVF & D3DFVF_DIFFUSE) {
        pVertexShader->Slot[D3DVSDE_DIFFUSE].Offset = Offset;
        pVertexShader->Slot[D3DVSDE_DIFFUSE].SizeAndType = D3DVSDT_D3DCOLOR;
        pVertexShader->Flags |= VERTEXSHADER_HASDIFFUSE;
        Offset += sizeof(DWORD);
    }
    if (FVF & D3DFVF_SPECULAR) {
        pVertexShader->Slot[D3DVSDE_SPECULAR].Offset = Offset;
        pVertexShader->Slot[D3DVSDE_SPECULAR].SizeAndType = D3DVSDT_D3DCOLOR;
        pVertexShader->Flags |= VERTEXSHADER_HASSPECULAR;
        Offset += sizeof(DWORD);
    }

    DWORD TextureCount = (FVF & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
    DWORD Sizes = FVF >> 16;
    for (DWORD i = 0; i < TextureCount; i++) {
        DWORD Size = g_TexCoordSize[Sizes & 3];

        pVertexShader->Slot[D3DVSDE_TEXCOORD0 + i].Offset = Offset;
        pVertexShader->Slot[D3DVSDE_TEXCOORD0 + i].SizeAndType = D3DVSDT_FLOAT(Size);
        pVertexShader->Dimensionality |= Size << (i * 8);
        Offset += Size * sizeof(float);
        Sizes >>= 2;
    }
}

// Notes down what a shader's commands will put into the chip, the program from instruction Address on. present.cpp needs it to put the game's program back
// after its own.
void WINAPI ShadowVertexShaderState(VertexShader *pVertexShader, DWORD Address)
{
    CONST DWORD *pCommand = pVertexShader->ProgramAndConstants;
    DWORD *pProgram = D3D__pDevice->m_VertexShaderProgramSlots[Address];
    float *pConstant;

    do {
        DWORD Command = *pCommand++;
        DWORD Count = Command >> 18;

        if (Count == 1) {                   // the number of the first constant that follows
            pConstant = g_VertexShaderConstants[*pCommand];
        } else if ((Command & 0xffff) == NV097_SET_TRANSFORM_PROGRAM) {
            memcpy(pProgram, pCommand, Count * sizeof(DWORD));
            pProgram += Count;
        } else {
            memcpy(pConstant, pCommand, Count * sizeof(DWORD));
            pConstant += Count;
        }
        pCommand += Count;
    } while (*pCommand != 0);
}

// Writes a program as commands. One command takes 32 words at most, that is 8 instructions. Returns the place behind them.
DWORD *WINAPI PushProgram(DWORD *pPush, CONST DWORD *pProgram, DWORD Dwords)
{
    DWORD *pNext = pPush;
    DWORD Count;

    do {
        Count = Dwords;
        if (Count >= 32)
            Count = 32;
        *pNext = PUSHER_METHOD(NV097_SET_TRANSFORM_PROGRAM, Count);
        memcpy(pNext + 1, pProgram, Count * sizeof(DWORD));
        pProgram += Count;
        pNext += Count + 1;
        Dwords -= Count;
    } while (Dwords != 0);
    return pNext;
}

/* A declaration is a list of words that say in turn what lies in a stream: which stream, then for each attribute its type and register, or a gap. Names of the
   PC's D3DVSD_ */
#define D3DVSD_TOKENTYPEMASK 0xe0000000
#define D3DVSD_TOKEN_NOP 0x00000000
#define D3DVSD_TOKEN_STREAM 0x20000000
#define D3DVSD_TOKEN_STREAMDATA 0x40000000
#define D3DVSD_TOKEN_TESSELLATOR 0x60000000
#define D3DVSD_TOKEN_CONSTMEM 0x80000000
#define D3DVSD_TOKEN_EXT 0xa0000000
#define D3DVSD_TOKEN_END 0xffffffff
#define D3DVSD_SKIP 0x10000000              // D3DVSD_TOKEN_STREAMDATA: a gap of so many words, or bytes if the next bit is set too
#define D3DVSD_SKIPBYTES 0x08000000

// Fills the slots of a shader from its declaration. IsFixedFunction: there is no program, so the chip must also know how many numbers each texture coordinate
// has and which colors the vertex brings.
void WINAPI SetSlotsFromDeclaration(VertexShader *pVertexShader, CONST DWORD *pDeclaration, BOOL IsFixedFunction)
{
    DWORD StreamNumber = 0;
    DWORD Offset = 0;

    for (;;) {
        DWORD Token = *pDeclaration++;

        switch (Token & D3DVSD_TOKENTYPEMASK) {
        case D3DVSD_TOKEN_NOP:
            continue;

        case D3DVSD_TOKEN_STREAM:
            StreamNumber = Token & 0xf;
            Offset = 0;
            break;

        case D3DVSD_TOKEN_STREAMDATA:
            if (Token & D3DVSD_SKIP) {
                DWORD Count = (Token >> 16) & 0xf;

                if (!(Token & D3DVSD_SKIPBYTES))
                    Count *= sizeof(DWORD);
                Offset += Count;
            } else {
                DWORD Type = (Token >> 16) & 0xff;
                DWORD Register = Token & 0x1f;

                pVertexShader->Slot[Register].Offset = Offset;
                pVertexShader->Slot[Register].StreamNumber = StreamNumber;
                pVertexShader->Slot[Register].SizeAndType = Type;
                pVertexShader->Slot[Register].TesselationType = 0;
                if (IsFixedFunction) {
                    if (Register >= D3DVSDE_TEXCOORD0 && Register <= D3DVSDE_TEXCOORD3) {
                        DWORD Size = (Type >> 4) & 0xf;

                        if (Size == (D3DVSDT_FLOAT2H >> 4))
                            Size = 4;
                        else if (Type == D3DVSDT_NORMPACKED3)
                            Size = 3;
                        pVertexShader->Dimensionality |= Size << ((Register - D3DVSDE_TEXCOORD0) * 8);
                    }
                    if (Register == D3DVSDE_DIFFUSE)
                        pVertexShader->Flags |= VERTEXSHADER_HASDIFFUSE;
                    else if (Register == D3DVSDE_SPECULAR)
                        pVertexShader->Flags |= VERTEXSHADER_HASSPECULAR;
                    else if (Register == D3DVSDE_BACKDIFFUSE)
                        pVertexShader->Flags |= VERTEXSHADER_HASBACKDIFFUSE;
                    else if (Register == D3DVSDE_BACKSPECULAR)
                        pVertexShader->Flags |= VERTEXSHADER_HASBACKSPECULAR;
                }
                Offset += g_TypeCount[(Type >> 4) & 0xf] * g_TypeSize[Type & 0xf];
            }
            break;

        case D3DVSD_TOKEN_TESSELLATOR: {    // an attribute that no stream has: it is to be made from another one
            DWORD Register = Token & 0x1f;

            pVertexShader->Slot[Register].Offset = 0;
            pVertexShader->Slot[Register].StreamNumber = 0;
            pVertexShader->Slot[Register].SizeAndType = D3DVSDT_NONE;
            pVertexShader->Slot[Register].TesselationSource = (BYTE)((Token >> 20) & 0xf);
            if (Token & D3DVSD_SKIP)
                pVertexShader->Slot[Register].TesselationType = 2;
            else
                pVertexShader->Slot[Register].TesselationType = 1;
            break;
        }

        case D3DVSD_TOKEN_CONSTMEM:         // the constants themselves are read by PushDeclarationConstants
            pDeclaration += ((Token >> 25) & 0xf) * 4;
            break;

        case D3DVSD_TOKEN_END & D3DVSD_TOKENTYPEMASK:
            return;

        default:
            NODEFAULT;
        }
    }
}

// Writes the constants that stand in a declaration as commands and returns how many words that takes. If pPush is NULL it only counts. One token of the
// declaration can bring several constants.
DWORD WINAPI PushDeclarationConstants(CONST DWORD *pDeclaration, DWORD *pPush)
{
    DWORD *pNext = pPush;
    DWORD LastAddress = 0xdeadbeef;         // none yet
    DWORD Dwords = 0;
    DWORD Token;

    for (Token = *pDeclaration++; Token != D3DVSD_TOKEN_END; Token = *pDeclaration++) {
        if ((Token & D3DVSD_TOKENTYPEMASK) == D3DVSD_TOKEN_CONSTMEM) {
            DWORD Count = (Token >> 25) & 0xf;
            DWORD Address = Token & 0xff;

            // Is it the constant behind the last one? Then the chip counts on by itself.
            // BUG (original): LastAddress is the first constant of the last token, not its last. After a token with several constants, one that begins at the
            // second of them would go behind them instead.
            if (Address != LastAddress + 1) {
                if (pNext) {
                    pNext[0] = PUSHER_METHOD(NV097_SET_TRANSFORM_CONSTANT_LOAD, 1);
                    pNext[1] = Address;
                    pNext += 2;
                }
                Dwords += 2;
            }
            LastAddress = Address;
            do {
                DWORD Constants = min(Count, 8);        // one command takes 32 words at most

                if (pNext) {
                    *pNext++ = PUSHER_METHOD(NV097_SET_TRANSFORM_CONSTANT, Constants * 4);
                    memcpy(pNext, pDeclaration, Constants * 4 * sizeof(DWORD));
                    pNext += Constants * 4;
                }
                pDeclaration += Constants * 4;
                Dwords += Constants * 4 + 1;
                Count -= Constants;
            } while (Count);
        }
    }
    return Dwords;
}

#define XVS_VERTEXSHADER 0x2078             // the first half of a program's first word: "x ", an ordinary one. The second half says how many instructions follow
#define XVSS_VERTEXSHADER 0x7378            // "xs", a state shader (VERTEXSHADER_STATE); any other is one that may write constants

// Makes a shader from a declaration, a program, or both (either may be NULL). *pHandle gets the pointer to it + 1, so that D3DDevice_SetVertexShader can tell
// it from a vertex format. Usage goes into the flags as it is.
extern "C" HRESULT WINAPI D3DDevice_CreateVertexShader(CONST DWORD *pDeclaration, CONST DWORD *pFunction, DWORD *pHandle, DWORD Usage)
{
    WORD *pHeader = (WORD *)pFunction;
    DWORD Version;
    DWORD ProgramSize;

    if (pHeader) {
        Version = pHeader[0];
        ProgramSize = pHeader[1];
    }

    DWORD ProgramBytes = 0;
    if (pHeader) {
        DWORD Bytes = ProgramSize * 16;
        ProgramBytes = Bytes + (Bytes + 127) / 128 * sizeof(DWORD);     // and the first word of a command for every 32 words
    }
    DWORD ConstantBytes = 0;
    if (pDeclaration)
        ConstantBytes = PushDeclarationConstants(pDeclaration, NULL) * sizeof(DWORD);

    DWORD Bytes = ConstantBytes + ProgramBytes;
    VertexShader *pVertexShader = (VertexShader *)XMemAlloc(sizeof(VertexShader) + Bytes, MEMORY_D3D_OBJECT);
    if (!pVertexShader)
        return E_OUTOFMEMORY;
    memset(pVertexShader, 0, sizeof(VertexShader));
    pVertexShader->Flags = Usage;
    pVertexShader->RefCount = 1;
    ResetSlots(pVertexShader);
    if (pDeclaration)
        SetSlotsFromDeclaration(pVertexShader, pDeclaration, pHeader == NULL);

    DWORD Dwords = 0;
    if (pHeader) {
        pVertexShader->Flags |= VERTEXSHADER_PROGRAM;
        if (Version != XVS_VERTEXSHADER)
            pVertexShader->Flags |= VERTEXSHADER_WRITE;
        if (Version == XVSS_VERTEXSHADER)
            pVertexShader->Flags |= VERTEXSHADER_STATE;
        pVertexShader->ProgramSize = ProgramSize;
        DWORD *pProgram = pVertexShader->ProgramAndConstants;
        Dwords = PushProgram(pProgram, (DWORD *)(pHeader + 2), ProgramSize * 4) - pProgram;
    }
    if (pDeclaration)
        PushDeclarationConstants(pDeclaration, pVertexShader->ProgramAndConstants + Dwords);
    Dwords = Bytes / sizeof(DWORD);
    pVertexShader->ProgramAndConstantsDwords = Dwords;
    pVertexShader->ProgramAndConstants[Dwords] = 0;         // the end, for ShadowVertexShaderState
    *pHandle = (DWORD)pVertexShader | 1;
    return S_OK;
}

// The next three were most likely hand-written in the original as well: MMX, and registers kept over a call in a way that the compiler does not have.
// They set constants of the vertex shaders from number Register on. The first sets one constant, the second four; both also write them into
// g_VertexShaderConstants. The arguments come in ecx and edx.
extern "C" __declspec(naked) void __fastcall D3DDevice_SetVertexShaderConstant1(INT Register, CONST void *pConstantData)
{
    __asm {
        push ebx
    Again:
        mov eax, [g_Device]CDevice.m_pPush
        add eax, 7 * 4
        cmp eax, [g_Device]CDevice.m_pPushLimit
        jae NoRoom
        mov [g_Device]CDevice.m_pPush, eax
        mov dword ptr [eax - 28], 0x41ea4           // NV097_SET_TRANSFORM_CONSTANT_LOAD, one value
        mov [eax - 24], ecx
        mov dword ptr [eax - 20], 0x100b80          // NV097_SET_TRANSFORM_CONSTANT, four values
        shl ecx, 4
        lea ecx, g_VertexShaderConstants[ecx]
        mov ebx, [edx]
        mov [eax - 16], ebx
        mov [ecx], ebx
        mov ebx, [edx + 4]
        mov [eax - 12], ebx
        mov [ecx + 4], ebx
        mov ebx, [edx + 8]
        mov [eax - 8], ebx
        mov [ecx + 8], ebx
        mov ebx, [edx + 12]
        mov [eax - 4], ebx
        mov [ecx + 12], ebx
        pop ebx
        ret
    NoRoom:
        push edx
        push ecx
        call D3DDevice_MakeSpace
        pop ecx
        pop edx
        jmp Again
    }
}

extern "C" __declspec(naked) void __fastcall D3DDevice_SetVertexShaderConstant4(INT Register, CONST void *pConstantData)
{
    __asm {
    Again:
        mov eax, [g_Device]CDevice.m_pPush
        add eax, 19 * 4
        cmp eax, [g_Device]CDevice.m_pPushLimit
        jae NoRoom
        mov [g_Device]CDevice.m_pPush, eax
        movq mm0, [edx]
        movq mm1, [edx + 8]
        movq mm2, [edx + 16]
        movq mm3, [edx + 24]
        movq mm4, [edx + 32]
        movq mm5, [edx + 40]
        movq mm6, [edx + 48]
        movq mm7, [edx + 56]
        mov dword ptr [eax - 76], 0x41ea4           // NV097_SET_TRANSFORM_CONSTANT_LOAD, one value
        mov [eax - 72], ecx
        shl ecx, 4
        lea ecx, g_VertexShaderConstants[ecx]
        mov dword ptr [eax - 68], 0x400b80          // NV097_SET_TRANSFORM_CONSTANT, sixteen values
        movq [eax - 64], mm0
        movq [ecx], mm0
        movq [eax - 56], mm1
        movq [ecx + 8], mm1
        movq [eax - 48], mm2
        movq [ecx + 16], mm2
        movq [eax - 40], mm3
        movq [ecx + 24], mm3
        movq [eax - 32], mm4
        movq [ecx + 32], mm4
        movq [eax - 24], mm5
        movq [ecx + 40], mm5
        movq [eax - 16], mm6
        movq [ecx + 48], mm6
        movq [eax - 8], mm7
        movq [ecx + 56], mm7
        emms
        ret
    NoRoom:
        push edx
        push ecx
        call D3DDevice_MakeSpace
        pop ecx
        pop edx
        jmp Again
    }
}

// Sets ConstantDwords / 4 constants. It leaves g_VertexShaderConstants alone; D3DDevice_SetVertexShaderConstantNotInline sees to that. 16 words at a time go
// through MMX, and before each such block there is a look whether the push buffer has room; after a break the chip goes on counting the constants by itself, so
// NV097_SET_TRANSFORM_CONSTANT_LOAD is sent only once.
extern "C" __declspec(naked) void __fastcall D3DDevice_SetVertexShaderConstantNotInlineFast(INT Register, CONST void *pConstantData, DWORD ConstantDwords)
{
    __asm {
        push esi
        push edi
        mov edi, [g_Device]CDevice.m_pPush
        mov esi, edx
        mov eax, [esp + 12]                         // ConstantDwords
        cmp edi, [g_Device]CDevice.m_pPushLimit
        jae NoRoomAtStart
    Start:
        mov dword ptr [edi], 0x41ea4                // NV097_SET_TRANSFORM_CONSTANT_LOAD, one value
        mov [edi + 4], ecx
        add edi, 8
        cmp eax, 16
        jae Sixteen
    Rest:
        add edi, 4
        mov ecx, eax
        shl eax, 18
        or eax, 0xb80                               // NV097_SET_TRANSFORM_CONSTANT
        mov [edi - 4], eax
        rep movsd
    Done:
        mov [g_Device]CDevice.m_pPush, edi
        emms
        pop edi
        pop esi
        ret 4
    Sixteen:
        prefetchnta [esi + 64]
        prefetchnta [esi + 96]
        movq mm0, [esi]
        movq mm1, [esi + 8]
        movq mm2, [esi + 16]
        movq mm3, [esi + 24]
        movq mm4, [esi + 32]
        movq mm5, [esi + 40]
        movq mm6, [esi + 48]
        movq mm7, [esi + 56]
        mov dword ptr [edi], 0x400b80               // NV097_SET_TRANSFORM_CONSTANT, sixteen values
        movq [edi + 4], mm0
        movq [edi + 12], mm1
        movq [edi + 20], mm2
        movq [edi + 28], mm3
        movq [edi + 36], mm4
        movq [edi + 44], mm5
        movq [edi + 52], mm6
        movq [edi + 60], mm7
        add edi, 17 * 4
        sub eax, 16
        je Done
        add esi, 64
        cmp eax, 16
        jb Rest
        cmp edi, [g_Device]CDevice.m_pPushLimit
        jb Sixteen
        push eax
        mov [g_Device]CDevice.m_pPush, edi
        call D3DDevice_MakeSpace
        mov edi, eax
        pop eax
        jmp Sixteen
    NoRoomAtStart:
        push eax
        push ecx
        call D3DDevice_MakeSpace
        mov edi, eax
        pop ecx
        pop eax
        jmp Start
        emms                                        // never reached; the program has it
    }
}

// The same, and keeps the copy up to date unless the device is "pure". The game sets its first two constants with it (shaderInitVertex).
extern "C" void __fastcall D3DDevice_SetVertexShaderConstantNotInline(INT Register, CONST void *pConstantData, DWORD ConstantDwords)
{
    if (!(g_Device.m_StateFlags & STATE_PUREDEVICE))
        memcpy(g_VertexShaderConstants[Register], pConstantData, ConstantDwords * sizeof(DWORD));
    D3DDevice_SetVertexShaderConstantNotInlineFast(Register, pConstantData, ConstantDwords);
}

// Sets the vertex buffer from which stream StreamNumber is read; Stride: the bytes from one vertex to the next.
extern "C" void WINAPI D3DDevice_SetStreamSource(UINT StreamNumber, D3DVertexBuffer *pStreamData, UINT Stride)
{
    CDevice *pDevice = D3D__pDevice;

    if (pStreamData)
        InternalAddRef(pStreamData);
    if (g_Stream[StreamNumber].pVertexBuffer) {
        g_Stream[StreamNumber].pVertexBuffer->Lock = pDevice->m_CpuTime;
        InternalRelease(g_Stream[StreamNumber].pVertexBuffer);
    }

    // The stride is sent with the format of the vertex: only another one means that the format must be sent again.
    if (Stride == g_Stream[StreamNumber].Stride)
        D3D__DirtyFlags |= D3DDIRTYFLAG_STREAM_OFFSETS;
    else
        D3D__DirtyFlags |= D3DDIRTYFLAG_STREAMS;
    g_Stream[StreamNumber].pVertexBuffer = pStreamData;
    g_Stream[StreamNumber].Stride = Stride;
}

// Loads the program and the constants of a shader into the chip, the program from instruction Address on. It is not used before D3DDevice_SelectVertexShader.
extern "C" void WINAPI D3DDevice_LoadVertexShader(DWORD Handle, DWORD Address)
{
    CDevice *pDevice = D3D__pDevice;
    VertexShader *pVertexShader = VshdHandleToPtr(Handle);

    if (!(pDevice->m_StateFlags & STATE_PUREDEVICE))
        ShadowVertexShaderState(pVertexShader, Address);

    DWORD dwordCount = pVertexShader->ProgramAndConstantsDwords;
    PPUSH pPush = D3DDevice_BeginStateBig(dwordCount + 2);
    Push1(pPush, NV097_SET_TRANSFORM_PROGRAM_LOAD, Address);
    memcpy((void *)(pPush + 2), pVertexShader->ProgramAndConstants, dwordCount * 4);
    pDevice->EndPush(pPush + dwordCount + 2);
}

// Makes the program that has been loaded to instruction Address the one that is used. Handle: the shader whose slots describe the vertices from now on; 0: as
// before.
extern "C" void WINAPI D3DDevice_SelectVertexShader(DWORD Handle, DWORD Address)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush;

    if (Handle) {
        DWORD OldFlags = pDevice->m_pVertexShader->Flags;
        VertexShader *pVertexShader = VshdHandleToPtr(Handle);

        pDevice->m_pVertexShader = pVertexShader;
        pDevice->m_VertexShaderHandle = Handle;
        D3D__DirtyFlags |= D3DDIRTYFLAG_STREAMS;
        if ((OldFlags ^ pVertexShader->Flags) & (VERTEXSHADER_PROGRAM | VERTEXSHADER_PASSTHROUGH | VERTEXSHADER_WRITE)) {
            D3D__DirtyFlags |= D3DDIRTYFLAG_LIGHTS;
            pPush = CommonSetViewport(pDevice, pDevice->StartPush());
            Push2(pPush, NV097_SET_TRANSFORM_EXECUTION_MODE, TRANSFORM_MODE_PROGRAM, pVertexShader->Flags & VERTEXSHADER_WRITE);
            pDevice->EndPush(pPush + 3);
        }
    }
    pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_TRANSFORM_PROGRAM_START, Address);
    pDevice->EndPush(pPush + 2);
    pDevice->m_VertexShaderStart = Address;
}

// Says which constants the game wants for its own programs: D3DSCM_ in state.h.
extern "C" void WINAPI D3DDevice_SetShaderConstantMode(DWORD Mode)
{
    CDevice *pDevice = D3D__pDevice;

    if (Mode & D3DSCM_NORESERVEDCONSTANTS)
        pDevice->m_StateFlags |= STATE_SHADERVIEWPORT;
    else
        pDevice->m_StateFlags &= ~STATE_SHADERVIEWPORT;
    Mode &= ~D3DSCM_NORESERVEDCONSTANTS;
    pDevice->m_ShaderConstantMode = Mode;
    if (Mode == 0) {
        // The first 96 constants belong to the chip's own transformation again. What it keeps there must be put back: the matrices and the material before the
        // next drawing, the rest here.
        D3D__DirtyFlags |= D3DDIRTYFLAG_TRANSFORM_STATE | D3DDIRTYFLAG_TEXGEN | D3DDIRTYFLAG_LIGHTS;

        PPUSH pPush = pDevice->StartPush();
        Push1(pPush, NV097_SET_TRANSFORM_CONSTANT_LOAD, 60);         // g_FixedFunctionConstants are number 60 to 62
        PushCount(pPush + 2, NV097_SET_TRANSFORM_CONSTANT, ARRAYSIZE(g_FixedFunctionConstants));
        memcpy((void *)(pPush + 3), g_FixedFunctionConstants, sizeof g_FixedFunctionConstants);
        pPush += 15;
        PushMatrix(pPush, PUSHER_METHOD(NV097_SET_TEXGEN_PLANE_S, 16), &g_IdentityMatrix);
        PushMatrix(pPush + 17, PUSHER_METHOD(NV097_SET_TEXGEN_PLANE_S + 1 * 64, 16), &g_IdentityMatrix);
        PushMatrix(pPush + 34, PUSHER_METHOD(NV097_SET_TEXGEN_PLANE_S + 2 * 64, 16), &g_IdentityMatrix);
        PushMatrix(pPush + 51, PUSHER_METHOD(NV097_SET_TEXGEN_PLANE_S + 3 * 64, 16), &g_IdentityMatrix);
        Push4f(pPush + 68, NV097_SET_FOG_PLANE, 0.0f, 0.0f, 1.0f, 0.0f);
        Push4f(pPush + 73, NV097_SET_EYE_POSITION, 0.0f, 0.0f, 0.0f, 1.0f);
        pDevice->EndPush(pPush + 78);
    }
}

// Loads a program to instruction 0 without noting it down. present.cpp uses it for its own small program and to put the game's back.
void WINAPI LoadVertexShaderProgram(CONST DWORD *pProgram, DWORD Dwords)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push1(pPush, NV097_SET_TRANSFORM_PROGRAM_LOAD, 0);
    pDevice->EndPush(PushProgram((DWORD *)pPush + 2, pProgram, Dwords));
}

// Loads the library's program for vertices that the game has already transformed, with its two constants; does nothing if the shader that is set is of another
// kind. Everything that changes the constants or the choice of the program calls it again: the projection, the offset, the sampling, the kind of depth, the
// fog.
void __fastcall CommonSetPassthroughProgram(CDevice *pDevice)
{
    if (!(pDevice->m_pVertexShader->Flags & VERTEXSHADER_PASSTHROUGH))
        return;

    CONST DWORD *pProgram;
    DWORD Dwords;

    if (D3D__RenderState[D3DRS_FOGTABLEMODE] == 0) {
        Dwords = ARRAYSIZE(g_PassthroughProgram);
        pProgram = g_PassthroughProgram;
    } else if (pDevice->m_StateFlags & STATE_FOGSOURCEZ) {
        Dwords = ARRAYSIZE(g_PassthroughProgramFogZ);
        pProgram = g_PassthroughProgramFogZ;
    } else {
        Dwords = ARRAYSIZE(g_PassthroughProgramFogW);
        pProgram = g_PassthroughProgramFogW;
    }

    PPUSH pPush = D3DDevice_BeginStateBig(Dwords + 30);
    Push1(pPush, NV097_SET_TRANSFORM_CONSTANT_LOAD, 0);
    PushCount(pPush + 2, NV097_SET_TRANSFORM_CONSTANT, 8);

    float ScaleW;
    if (D3D__RenderState[D3DRS_ZENABLE] == D3DZB_USEW)
        ScaleW = pDevice->m_ZScale * pDevice->m_InverseWFar;
    else
        ScaleW = 1.0f;
    float *pConstant = (float *)(pPush + 3);            // c0: from the game's pixels to those that the chip draws, and to the depth buffer's range
    pConstant[0] = pDevice->m_SuperSampleScaleX;
    pConstant[1] = pDevice->m_SuperSampleScaleY;
    pConstant[2] = pDevice->m_ZScale;
    pConstant[3] = ScaleW;

    float Bias = 0.0f;                                  // c1: what is added; half a pixel less if there are several samples for each
    if ((pDevice->m_StateFlags & STATE_MULTISAMPLE) && D3D__RenderState[D3DRS_MULTISAMPLEANTIALIAS])
        Bias = 0.5f;
    pConstant[4] = pDevice->m_ScreenSpaceOffsetX - Bias;
    pConstant[5] = pDevice->m_ScreenSpaceOffsetY - Bias;
    pConstant[6] = 0.0f;
    pConstant[7] = 0.0f;
    Push1(pPush + 11, NV097_SET_TRANSFORM_PROGRAM_LOAD, 0);
    pDevice->EndPush(PushProgram((DWORD *)pPush + 13, pProgram, Dwords));
}
}
