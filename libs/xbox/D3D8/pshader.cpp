// Direct3D, pshader.cpp (name ours): pixel shaders. Such a shader is no program but the settings of the chip's eight combiner steps (what the words mean:
// combiner.cpp) and what kind of lookup each texture stage does.
// The words of a D3DPIXELSHADERDEF are in the order of the first render states, and most go to the chip as they are. While no pixel shader is set,
// UpdateCombiners and LazySetShaderStageProgram make the same settings out of the texture stages.
#include "state.h"

namespace D3D {

struct PixelShaderWithDef : PixelShader { D3DPIXELSHADERDEF PSDef; };       // ours: a shader that keeps its settings itself

#define PS_GLOBALFLAGS_TEXMODE_ADJUST 0x00000100       // in PSFinalCombinerConstants: LazySetShaderStageProgram may fit the kind of lookup to the texture that is set

// Copies the settings, so the caller need not keep them. The handle is the pointer to the shader. Nothing in this program frees it.
extern "C" HRESULT WINAPI D3DDevice_CreatePixelShader(CONST D3DPIXELSHADERDEF *pPSDef, DWORD *pHandle)
{
    PixelShaderWithDef *pPixelShader = (PixelShaderWithDef *)XMemAlloc(sizeof(PixelShaderWithDef), MEMORY_D3D_OBJECT);

    if (!pPixelShader)
        return E_OUTOFMEMORY;
    pPixelShader->RefCount = 1;
    pPixelShader->Flags = 1;
    pPixelShader->pPSDef = &pPixelShader->PSDef;
    pPixelShader->PSDef = *pPSDef;
    *pHandle = (DWORD)pPixelShader;
    return S_OK;
}

// Sets a pixel shader at once; Handle 0: none, then the texture stages count again and are sent before the next drawing.
extern "C" void WINAPI D3DDevice_SetPixelShader(DWORD Handle)
{
    CDevice *pDevice = D3D__pDevice;
    PixelShader *pPixelShader = (PixelShader *)Handle;
    PixelShader *pOldPixelShader = pDevice->m_pPixelShader;

    pDevice->m_pPixelShader = pPixelShader;
    if (!pPixelShader) {
        D3D__DirtyFlags |= D3DDIRTYFLAG_COMBINERS | D3DDIRTYFLAG_SHADER_STAGE_PROGRAM;
        if (pDevice->m_PixelShaderFinalCombiner)
            D3D__DirtyFlags |= D3DDIRTYFLAG_FOG;
        D3DDevice_SetRenderState_TextureFactor(D3D__RenderState[D3DRS_TEXTUREFACTOR]);

        PPUSH pPush = CommonSetPassthroughCombiners(pDevice, pDevice->StartPush());
        Push1(pPush, NV097_SET_SHADER_OTHER_STAGE_INPUT, OTHER_STAGE_INPUT_PREVIOUS);
        pDevice->EndPush(pPush + 2);
    } else {
        DWORD FinalCombiner = pPixelShader->pPSDef->PSFinalCombinerInputsEFG | pPixelShader->pPSDef->PSFinalCombinerInputsABCD;

        // If the shader does not set the final combiner, LazySetFog does.
        if (FinalCombiner == 0 && pDevice->m_PixelShaderFinalCombiner)
            D3D__DirtyFlags |= D3DDIRTYFLAG_FOG;
        pDevice->m_PixelShaderFinalCombiner = FinalCombiner;
        pDevice->m_AdjustTextureModes = pPixelShader->pPSDef->PSFinalCombinerConstants & PS_GLOBALFLAGS_TEXMODE_ADJUST;

        CONST D3DPIXELSHADERDEF *pPSDef = pPixelShader->pPSDef;
        pDevice->m_PSTextureModes = pPSDef->PSTextureModes;
        D3D__DirtyFlags |= D3DDIRTYFLAG_SHADER_STAGE_PROGRAM;

        // The copy, as if the game had set each of these render states.
        PPUSH pPush = pDevice->StartPush();
        if (!(pDevice->m_StateFlags & STATE_PUREDEVICE)) {
            memcpy(D3D__RenderState, pPSDef, D3DRS_PS_MAX * sizeof(DWORD));
            D3D__RenderState[D3DRS_PSTEXTUREMODES] = pPSDef->PSTextureModes;
        }
        if (!pOldPixelShader)
            pPush = CommonSetPassthroughCombiners(pDevice, pPush);

        PushCount(pPush, NV097_SET_COMBINER_ALPHA_ICW, 8);
        memcpy((void *)(pPush + 1), pPSDef->PSAlphaInputs, 8 * sizeof(DWORD));
        PushCount(pPush + 9, NV097_SET_COMBINER_FACTOR0, 32);
        memcpy((void *)(pPush + 10), pPSDef->PSConstant0, 32 * sizeof(DWORD));
        Push1(pPush + 42, NV097_SET_SHADER_CLIP_PLANE_MODE, pPSDef->PSCompareMode);
        PushCount(pPush + 44, NV097_SET_SPECULAR_FOG_FACTOR, 2);
        pPush[45] = pPSDef->PSFinalCombinerConstant0;
        pPush[46] = pPSDef->PSFinalCombinerConstant1;
        PushCount(pPush + 47, NV097_SET_COMBINER_COLOR_OCW, 9);
        memcpy((void *)(pPush + 48), pPSDef->PSRGBOutputs, 9 * sizeof(DWORD));      // with PSCombinerCount behind them
        PushCount(pPush + 57, NV097_SET_DOT_RGBMAPPING, 2);
        pPush[58] = pPSDef->PSDotMapping;
        pPush[59] = pPSDef->PSInputTexture;
        if (pDevice->m_PixelShaderFinalCombiner) {
            PushCount(pPush + 60, NV097_SET_SPECULAR_FOG_CW0, 2);
            pPush[61] = pPSDef->PSFinalCombinerInputsABCD;
            pPush[62] = pPSDef->PSFinalCombinerInputsEFG;
            pPush += 63;
        } else {
            pPush += 60;
        }
        pDevice->EndPush(pPush);
    }
}
}
