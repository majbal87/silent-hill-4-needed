// Direct3D, draw.cpp: drawing. Every drawing is a command that begins it (with the kind of shape), the vertices or their indices, and a command that ends it.
// Before it, SetStateVB, SetStateUP or SetState (lazystate.cpp) sends what has been set since the last one.
// - DrawIndexedVertices: the vertices lie in vertex buffers, which the chip reads itself; only the 16-bit indices are written into the push buffer. The game
//   draws its models with it.
// - DrawVerticesUP and DrawIndexedVerticesUP: the vertices lie anywhere in the processor's memory and are copied into the push buffer. Without indices in the
//   first case; in the second the processor looks each vertex up.
// - Begin, SetVertexData2f, End: vertex by vertex. Here only present.cpp uses them.
// The names of the functions that begin with D3DDevice_ come from an open set of byte patterns (libs/README.md, "Names"); CopyToPusher is ours.
#include "device.h"
#include "state.h"
#include "miniport.h"

#define NV097_SET_BEGIN_END 0x17fc          // begins a drawing with the kind of shape (D3DPT_ of xbox/include/xbox_d3d.h), ends it with 0
#define NV097_SET_BEGIN_END_OP_END 0
#define NV097_ARRAY_ELEMENT16 0x1800        // two indices in one word
#define NV097_ARRAY_ELEMENT32 0x1808        // one index
#define NV097_INLINE_ARRAY 0x1818           // whole vertices
#define NV097_SET_VERTEX_DATA2F_M 0x1880    // two numbers of an attribute; + 8 * D3DVSDE_. That for the position finishes the vertex
#define MAX_PUSHER_COUNT 2047               // no command can have more values
#define INDICES_PER_COMMAND 1022            // ours: 511 words; with the command itself 512, a multiple of the 64 bytes that are copied at a time

// PVIDEO, the overlay: an image of its own that is laid over the frame on its way to the television
#define NV_PVIDEO_BUFFER 0x8700             // not 0 while a buffer waits to be shown
#define NV_PVIDEO_STOP 0x8704
#define NV_PVIDEO_BASE 0x8900
#define NV_PVIDEO_LUMINANCE 0x8910
#define NV_PVIDEO_CHROMINANCE 0x8918
#define NV_PVIDEO_OFFSET 0x8920
#define NV_PVIDEO_SIZE_IN 0x8928
#define NV_PVIDEO_POINT_IN 0x8930

namespace D3D {

// Resets the overlay, whether it is to be switched on or off: Enable is not looked at. Waits until a buffer that still waits to be shown is gone. An overlay is
// seen only when a buffer is given to it, and the function for that is not in this program.
extern "C" void WINAPI D3DDevice_EnableOverlay(BOOL Enable)
{
    BYTE *RegisterBase = D3D__pDevice->m_NvBase;

    if (REG_RD32(RegisterBase, NV_PVIDEO_BUFFER))
        REG_WR32(RegisterBase, NV_PVIDEO_STOP, 1);
    while (REG_RD32(RegisterBase, NV_PVIDEO_BUFFER))
        ;
    REG_WR32(RegisterBase, NV_PVIDEO_INTR, 0x11);           // takes back the interrupts of both buffers
    REG_WR32(RegisterBase, NV_PVIDEO_OFFSET, 0);
    REG_WR32(RegisterBase, NV_PVIDEO_SIZE_IN, 0xffffffff);
    REG_WR32(RegisterBase, NV_PVIDEO_POINT_IN, 0);
    REG_WR32(RegisterBase, NV_PVIDEO_BASE, 0);
    REG_WR32(RegisterBase, NV_PVIDEO_LUMINANCE, 0x1000);
    REG_WR32(RegisterBase, NV_PVIDEO_CHROMINANCE, 0x1000);
}

// Copies words into the push buffer, 64 bytes at a time past the cache. Most likely assembly in the original as well: MMX, prefetchnta and movntq.
void WINAPI CopyToPusher(DWORD *pPush, CONST DWORD *pSource, DWORD Dwords)
{
    __asm {
        mov esi, pSource
        mov edi, pPush
        mov edx, Dwords

        mov ecx, edi                        // up to the next line of 32 bytes word by word
        neg ecx
        and ecx, 31
        shr ecx, 2
        cmp edx, ecx
        jg Aligned
        mov ecx, edx
        jmp Rest
    Aligned:
        sub edx, ecx
        rep movsd
        mov ecx, edx
        jmp Begin

        align 16
    Block:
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
        movntq [edi], mm0
        movntq [edi + 8], mm1
        movntq [edi + 16], mm2
        movntq [edi + 24], mm3
        movntq [edi + 32], mm4
        movntq [edi + 40], mm5
        movntq [edi + 48], mm6
        movntq [edi + 56], mm7
        nop
        nop
        add esi, 64
        add edi, 64
    Begin:
        sub ecx, 16
        jge Block
        add ecx, 16
    Rest:
        rep movsd
        emms
    }
}

// After the command that ends a drawing: catches up on the mark that D3D_MakeRequestedSpace could not set within the drawing.
__forceinline void DrawEnd(CDevice *pDevice)
{
    DWORD StateFlags = pDevice->m_StateFlags;

    pDevice->m_StateFlags &= ~(STATE_IN_BEGIN | STATE_KICKOFF_AFTER_END);
    if (StateFlags & STATE_KICKOFF_AFTER_END)
        SetFence(FENCE_FAR);
}

// Draws VertexCount vertices that lie one behind the other from pVertexStreamZeroData on, VertexStreamZeroStride bytes apart. The vertex shader that is set
// says what a vertex consists of; the number of an attribute's stream is not looked at.
extern "C" void WINAPI D3DDevice_DrawVerticesUP(DWORD PrimitiveType, UINT VertexCount, CONST void *pVertexStreamZeroData, UINT VertexStreamZeroStride)
{
    CDevice *pDevice = D3D__pDevice;

    pDevice->SetStateUP();

    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_BEGIN_END, PrimitiveType);
    pDevice->EndPush(pPush + 2);
    pDevice->m_StateFlags |= STATE_IN_BEGIN;

    VERTEXRUN *pRuns = pDevice->m_VertexRuns;
    CONST DWORD *pSource = (CONST DWORD *)((CONST BYTE *)pVertexStreamZeroData + pDevice->m_FirstRunOffset);
    DWORD RunCount = pDevice->m_VertexRunCount;
    DWORD LastSkip = VertexStreamZeroStride + pDevice->m_LastRunSkip;
    UINT Batch;

    pRuns[RunCount - 1].Skip = LastSkip;
    // Sixteen vertices always fit into one command, so the division is saved for few of them.
    if (VertexCount <= 16)
        Batch = 16;
    else
        Batch = MAX_PUSHER_COUNT / pDevice->m_VertexDwords;

    for (;;) {
        UINT Count = min(Batch, VertexCount);
        DWORD Dwords = Count * pDevice->m_VertexDwords;

        VertexCount -= Count;
        pPush = D3DDevice_BeginStateBig(Dwords + 3);        // with room for this command and the end of the drawing
        PushCount(pPush++, PUSHER_NOINC + NV097_INLINE_ARRAY, Dwords);
        if (Dwords >= 128 && RunCount == 1 && LastSkip == 0) {
            CopyToPusher((DWORD *)pPush, pSource, Dwords);
            pSource += Dwords;
            pPush += Dwords;
        } else {
            __asm {                         // most likely assembly in the original as well: three loops with everything in registers
                mov edx, Count
                mov esi, pSource
                mov edi, pPush
            Vertex:
                mov ebx, pRuns
                mov eax, RunCount
            Run:
                mov ecx, [ebx]VERTEXRUN.Dwords
                rep movsd
                add esi, [ebx]VERTEXRUN.Skip
                add ebx, 8
                dec eax
                jnz Run
                dec edx
                jnz Vertex
                mov pPush, edi
                mov pSource, esi
            }
        }
        if (VertexCount == 0)
            break;
        pDevice->EndPush(pPush);
    }

    Push1(pPush, NV097_SET_BEGIN_END, NV097_SET_BEGIN_END_OP_END);
    pDevice->EndPush(pPush + 2);
    DrawEnd(pDevice);
}

// The same with indices: the vertices are copied in the order in which pIndexData names them, each as often as it is named.
extern "C" void WINAPI D3DDevice_DrawIndexedVerticesUP(DWORD PrimitiveType, UINT VertexCount, CONST WORD *pIndexData, CONST void *pVertexStreamZeroData, UINT VertexStreamZeroStride)
{
    CDevice *pDevice = D3D__pDevice;

    pDevice->SetStateUP();

    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_BEGIN_END, PrimitiveType);
    pDevice->EndPush(pPush + 2);
    pDevice->m_StateFlags |= STATE_IN_BEGIN;

    VERTEXRUN *pRuns = pDevice->m_VertexRuns;
    CONST BYTE *pSource = (CONST BYTE *)pVertexStreamZeroData + pDevice->m_FirstRunOffset;
    DWORD RunCount = pDevice->m_VertexRunCount;
    UINT Batch;

    if (VertexCount <= 16)
        Batch = 16;
    else
        Batch = MAX_PUSHER_COUNT / pDevice->m_VertexDwords;

    for (;;) {
        UINT Count = min(Batch, VertexCount);
        DWORD Dwords = Count * pDevice->m_VertexDwords;

        VertexCount -= Count;
        pPush = D3DDevice_BeginStateBig(Dwords + 3);
        PushCount(pPush++, PUSHER_NOINC + NV097_INLINE_ARRAY, Dwords);
        __asm {                             // most likely assembly in the original as well, as above
            mov edx, pIndexData
            mov edi, pPush
        Vertex:
            movzx esi, word ptr [edx]
            add edx, 2
            mov eax, RunCount
            imul esi, VertexStreamZeroStride
            mov ebx, pRuns
            add esi, pSource
        Run:
            mov ecx, [ebx]VERTEXRUN.Dwords
            rep movsd
            add esi, [ebx]VERTEXRUN.Skip
            add ebx, 8
            dec eax
            jnz Run
            dec Count
            jnz Vertex
            mov pPush, edi
            mov pIndexData, edx
        }
        if (VertexCount == 0)
            break;
        pDevice->EndPush(pPush);
    }

    Push1(pPush, NV097_SET_BEGIN_END, NV097_SET_BEGIN_END_OP_END);
    pDevice->EndPush(pPush + 2);
    DrawEnd(pDevice);
}

// Draws the vertices of the streams that VertexCount indices name. m_IndexBase (D3DDevice_SetIndices) is added to each index: not here, but to the addresses of
// the streams (SetStateVB).
// The indices go two at a time, as they lie in memory. If there are at least 62, blocks of 64 bytes are written past the cache: first a short command up to a
// multiple of 32 bytes, then commands of a multiple of 64 bytes each, at last the rest and, if the count is odd, the last index alone.
extern "C" void WINAPI D3DDevice_DrawIndexedVertices(DWORD PrimitiveType, UINT VertexCount, CONST WORD *pIndexData)
{
    CDevice *pDevice = D3D__pDevice;

    pDevice->SetStateVB(pDevice->m_IndexBase);
    pDevice->m_StateFlags |= STATE_IN_BEGIN;

    PPUSH pPush = D3DDevice_BeginStateBig(521);             // the largest command with its indices, and what may stand before and behind it
    Push1(pPush, NV097_SET_BEGIN_END, PrimitiveType);
    pPush += 2;

    DWORD Head = ((DWORD)-(LONG)pPush >> 2) & 7;        // words up to the next line of 32 bytes; the indices behind it go past the cache
    if (VertexCount >= Head * 2 + 62) {
        if (Head) {
            Head--;                         // the command itself takes one

            PushCount(pPush, PUSHER_NOINC + NV097_ARRAY_ELEMENT16, Head);
            __asm {                         // assembly in the original too, our inference: as memcpy the bytes are others. The same behind the loop
                mov esi, pIndexData
                mov edi, pPush
                add edi, 4
                mov ecx, Head
                rep movsd
            }
            pPush += Head + 1;
            pIndexData += Head * 2;
            VertexCount -= Head * 2;
        }

        // The first long command takes what is left over from the full ones, cut down to blocks of 16 words (less the command itself), if that is at least two
        // blocks.
        DWORD Dwords = VertexCount - VertexCount / INDICES_PER_COMMAND * INDICES_PER_COMMAND;
        if (Dwords >= 62)
            Dwords = ((Dwords / 2 + 1) & ~15) - 1;
        else
            Dwords = INDICES_PER_COMMAND / 2;
        do {
            PushCount(pPush, PUSHER_NOINC + NV097_ARRAY_ELEMENT16, Dwords);
            __asm {                         // 64 bytes at a time past the cache; the first word of the first block is the command
                mov esi, pIndexData
                mov edi, pPush
                mov ecx, Dwords
                sub ecx, 15
                shr ecx, 4
                prefetchnta [esi + 60]
                prefetchnta [esi + 92]
                mov eax, [esi]
                movq mm1, [esi + 4]
                movq mm2, [esi + 12]
                movq mm3, [esi + 20]
                movq mm4, [esi + 28]
                movq mm5, [esi + 36]
                movq mm6, [esi + 44]
                movq mm7, [esi + 52]
                nop
                nop
                mov [edi + 4], eax
                movntq [edi + 8], mm1
                movntq [edi + 16], mm2
                movntq [edi + 24], mm3
                movntq [edi + 32], mm4
                movntq [edi + 40], mm5
                movntq [edi + 48], mm6
                movntq [edi + 56], mm7
                add esi, 60
                add edi, 64
                align 16
            Block:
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
                nop
                nop
                movntq [edi], mm0
                movntq [edi + 8], mm1
                movntq [edi + 16], mm2
                movntq [edi + 24], mm3
                movntq [edi + 32], mm4
                movntq [edi + 40], mm5
                movntq [edi + 48], mm6
                movntq [edi + 56], mm7
                add esi, 64
                add edi, 64
                dec ecx
                jnz Block
            }
            pIndexData += Dwords * 2;
            VertexCount -= Dwords * 2;
            pDevice->EndPush(pPush + Dwords + 1);
            pPush = D3DDevice_BeginStateBig(516);
            Dwords = INDICES_PER_COMMAND / 2;
        } while (VertexCount >= INDICES_PER_COMMAND);
        __asm emms
    }

    DWORD Rest = VertexCount / 2;
    PushCount(pPush, PUSHER_NOINC + NV097_ARRAY_ELEMENT16, Rest);
    __asm {
        mov esi, pIndexData
        mov edi, pPush
        add edi, 4
        mov ecx, Rest
        rep movsd
    }
    pIndexData += Rest * 2;
    pPush += Rest + 1;
    if (VertexCount & 1) {
        Push1(pPush, NV097_ARRAY_ELEMENT32, *pIndexData);
        pPush += 2;
    }
    Push1(pPush, NV097_SET_BEGIN_END, NV097_SET_BEGIN_END_OP_END);
    pDevice->EndPush(pPush + 2);
    DrawEnd(pDevice);
}

// Gives the vertex that is being put together two numbers for an attribute (D3DVSDE_). Setting D3DVSDE_POSITION finishes the vertex, so it must come last.
extern "C" void WINAPI D3DDevice_SetVertexData2f(INT Register, float a, float b)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push2f(pPush, NV097_SET_VERTEX_DATA2F_M + Register * 8, a, b);
    pDevice->EndPush(pPush + 3);
}

// Begins a drawing whose vertices are given one by one. Until D3DDevice_End nothing but vertex data may be sent.
extern "C" void WINAPI D3DDevice_Begin(DWORD PrimitiveType)
{
    CDevice *pDevice = D3D__pDevice;

    SetState();

    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_BEGIN_END, PrimitiveType);
    pDevice->EndPush(pPush + 2);
    pDevice->m_StateFlags |= STATE_IN_BEGIN;
}

extern "C" void WINAPI D3DDevice_End()
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push1(pPush, NV097_SET_BEGIN_END, NV097_SET_BEGIN_END_OP_END);
    pDevice->EndPush(pPush + 2);
    DrawEnd(pDevice);
}
}
