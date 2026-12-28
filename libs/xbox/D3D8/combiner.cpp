// Direct3D, combiner.cpp: if the game uses no pixel shader, its texture stages (D3DTSS_COLOROP and the states behind it) are turned into the chip's "combiners"
// here. Two functions.
// The chip has eight combiner steps, for color and alpha apart; each computes A * B + C * D out of registers and writes the sum into a register. A texture
// stage needs one step. What goes in is one word, the ICW ("input control word"), a byte for each of A, B, C, D: the register in the lower four bits, above it
// whether its alpha is meant, and how the number is changed before. Where the sum goes, and what it is multiplied with, is another word, the OCW ("output
// control word").
// Register R0 holds the color so far (D3DTA_CURRENT); the final combiner takes it from there (LazySetFog in lazystate.cpp). SetState calls UpdateCombiners when
// D3DDIRTYFLAG_COMBINERS is set.
#include "device.h"
#include "pusher.h"
#include "state.h"

// CombinerInput: Input. Which of the four is meant: its place in the word, times 0x2000; and three bits. The names are ours.
#define INPUT_A 0x30000
#define INPUT_B 0x20000
#define INPUT_C 0x10000
#define INPUT_D 0x00000
#define INPUT_INVERT 0x10                   // 1 - x, the same bit as D3DTA_COMPLEMENT
#define INPUT_ALPHA 0x20                    // the alpha of the color, the same bit as D3DTA_ALPHAREPLICATE
#define INPUT_SIGNED 0x40                   // 2 * x - 1

#define ONE(input) (0x20 << (((input) >> 13) & 0x78))    // the byte for the number 1: register 0, which is always 0, inverted

// The chip's registers. Textures and vertex colors are there from the start
#define REG_FACTOR 0x1                      // a constant, D3DRS_TEXTUREFACTOR
#define REG_DIFFUSE 0x4
#define REG_SPECULAR 0x5
#define REG_TEXTURE0 0x8
#define REG_R0 0xc                          // D3DTA_CURRENT
#define REG_R1 0xd                          // D3DTA_TEMP
#define REG_NONE 0xffffffff                 // there is no texture

// What UpdateCombiners carries in one word (Flags), and CombinerInput gets as Stage: the number of the stage and
#define STAGE_MASK 0x03
#define STAGE_FIRST 0x10                    // the first stage: "the color so far" is the diffuse color
#define STAGE_ALPHA 0x20                    // now for the alpha, not for the color
#define STAGE_TO_ALPHA 0x48                 // the distance in bytes of the words for the alpha from those for the color (COMBINERS)
#define STAGE_LAST 0x80                     // nothing more to do for this stage

// The OCW: into which register the sum goes, and the bits for what is done with it before: minus 1/2, times 2, times 4
#define OCW_SUM_TO_R0 0xc00
#define OCW_SUM_TO_R1 0xd00
#define OCW_BIAS 0x08000
#define OCW_SCALE_2 0x10000
#define OCW_SCALE_4 0x20000
#define OCW_DOTPRODUCT 0x820000             // before it is moved down by four: then A * B goes to the register, not the sum, as a dot product, and into the alpha too

namespace D3D {

// Makes the byte for one input and puts it at its place in the ICW. Input: INPUT_, Stage: STAGE_, Arg: a D3DTA_ with its two bits. Notes down if the specular
// color is used, for then the chip must work it out.
// REG_NONE fills the word from the input's place up with ones: UpdateCombiners sees by that that there is no texture.
static DWORD CombinerInput(DWORD Input, DWORD Stage, DWORD Arg)
{
    DWORD Register;

    switch (Arg & D3DTA_SELECTMASK) {
    case D3DTA_TEXTURE:
        if (g_Device.m_Textures[Stage & STAGE_MASK] == NULL)
            Register = REG_NONE;
        else
            Register = REG_TEXTURE0 + (Stage & STAGE_MASK);
        break;
    case D3DTA_TFACTOR:
        Register = REG_FACTOR;
        break;
    case D3DTA_SPECULAR:
        Register = REG_SPECULAR;
        g_Device.m_StateFlags |= STATE_STAGESUSESPECULAR;
        break;
    case D3DTA_TEMP:
        Register = REG_R1;
        break;
    case D3DTA_CURRENT:
        if (!(Stage & STAGE_FIRST)) {
            Register = REG_R0;
            break;
        }
        /* fall through */
    case D3DTA_DIFFUSE:
        Register = REG_DIFFUSE;
        break;
    default:
        NODEFAULT;
    }
    // The bits of the byte: 0x10 the alpha, 0x20 inverted, 0x40 signed. For the alpha part of a stage all inputs are alphas.
    return (Register | (((Input | Stage | Arg) & 0x20) >> 1) | (((Input ^ Arg) & D3DTA_COMPLEMENT) << 1) | (Input & INPUT_SIGNED)) << ((Input >> 13) & 0x78);
}

struct COMBINERS {                          // four commands with eight values each, as they are sent
    DWORD ColorICWCommand, ColorICW[8];     // what goes in
    DWORD ColorOCWCommand, ColorOCW[8];     // where the result goes
    DWORD AlphaICWCommand, AlphaICW[8];
    DWORD AlphaOCWCommand, AlphaOCW[8];
};
// With p at the ICW for the color of a step: the four words of the step
#define ICW(p) ((p)[0])
#define OCW(p) ((p)[9])
#define ALPHA_ICW(p) ((p)[18])
#define ALPHA_OCW(p) ((p)[27])

// Turns the texture stages into combiner steps and sends them; does nothing if there is a pixel shader. Returns DirtyFlags, with more bits set if a stage
// holds a bump map now or one did the last time: then the lookups must be sent again too.
// It goes through the stages up to the first with D3DTOP_DISABLE. For each it goes twice round the inner loop, first for the color, then for the alpha.
DWORD WINAPI UpdateCombiners(CDevice *pDevice, DWORD DirtyFlags)        // ours: 0x18d220
{
    COMBINERS Combiners;
    DWORD OldStateFlags;                    // `Part`, which gathers what goes into Input: for the compiler and our guess; put together in one line, or in Input itself, the bytes are others
    DWORD FirstStage, Stage, Flags, Op, Arg0, Arg1, Arg2, Input, Output, OutputBase, Count, i;
    DWORD *pTextureState;
    DWORD *p;

    if (pDevice->m_pPixelShader)
        return DirtyFlags;

    OldStateFlags = pDevice->m_StateFlags;
    pDevice->m_StateFlags &= ~(STATE_BUMPENVMAP | STATE_STAGESUSESPECULAR);

    FirstStage = 0;
    if (D3D__RenderState[D3DRS_POINTSPRITEENABLE])
        FirstStage = 3;                     // point sprites have their texture in the last stage
    p = Combiners.ColorICW;
    Stage = FirstStage;
    Flags = Stage | STAGE_FIRST;
    pTextureState = D3D__TextureState[Stage];
    Op = pTextureState[D3DTSS_COLOROP];

    do {
        Arg0 = pTextureState[D3DTSS_COLORARG0];
        Arg1 = pTextureState[D3DTSS_COLORARG1];
        Arg2 = pTextureState[D3DTSS_COLORARG2];
        OutputBase = pTextureState[D3DTSS_RESULTARG] == D3DTA_TEMP ? OCW_SUM_TO_R1 : OCW_SUM_TO_R0;

        for (;;) {
            Output = OutputBase;
            switch (Op) {
            case D3DTOP_DISABLE:            // the diffuse color as it is, if it is the first stage; else (only for the alpha) nothing is written, so what was there stays
                if (Flags & STAGE_FIRST) {
                    Input = ((REG_DIFFUSE << 24) | ONE(INPUT_B)) | ((Flags & STAGE_ALPHA) << 23);
                    if (!(Flags & STAGE_ALPHA)) {
                        ICW(p) = Input;
                        OCW(p) = Output;
                        ALPHA_ICW(p) = Input | 0x10000000;      // input A: the alpha
                        ALPHA_OCW(p) = Output;
                        p++;
                        Stage++;
                        goto Done;
                    }
                } else {
                    Input = 0;
                    Output = 0;
                }
                break;
            case D3DTOP_SELECTARG1: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                Input = Part | ONE(INPUT_B);
                break;
            }
            case D3DTOP_SELECTARG2: {
                DWORD Part = ONE(INPUT_C);
                Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                break;
            }
            case D3DTOP_MODULATE4X:
                Output |= OCW_SCALE_4;
                goto Modulate;
            case D3DTOP_MODULATE2X:
                Output |= OCW_SCALE_2;
                /* fall through */
            case D3DTOP_MODULATE:
            Modulate: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                Input = Part | CombinerInput(INPUT_B, Flags, Arg2);
                break;
            }
            case D3DTOP_ADDSIGNED2X:
                Output |= OCW_SCALE_2 | OCW_BIAS;
                /* fall through */
            case D3DTOP_ADDSIGNED:
                Output |= OCW_BIAS;
                /* fall through */
            case D3DTOP_ADD: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                Part |= ONE(INPUT_B);
                Part |= ONE(INPUT_C);
                Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                break;
            }
            case D3DTOP_SUBTRACT: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                Part |= ONE(INPUT_B);
                Part |= (ONE(INPUT_C) << 1);        // 0x40, 2 * 0 - 1: the number -1
                Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                break;
            }
            case D3DTOP_ADDSMOOTH: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                Part |= ONE(INPUT_B);
                Part |= CombinerInput(INPUT_C | INPUT_INVERT, Flags, Arg1);
                Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                break;
            }
            case D3DTOP_BLENDDIFFUSEALPHA:
            case D3DTOP_BLENDCURRENTALPHA:
            case D3DTOP_BLENDTEXTUREALPHA:
            case D3DTOP_BLENDFACTORALPHA:
                Arg0 = Op - D3DTOP_BLENDDIFFUSEALPHA;       // the four have the order of D3DTA_DIFFUSE, CURRENT, TEXTURE and TFACTOR
                {
                    DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                    Part |= CombinerInput(INPUT_B | INPUT_ALPHA, Flags, Arg0);
                    Part |= CombinerInput(INPUT_C | INPUT_ALPHA | INPUT_INVERT, Flags, Arg0);
                    Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                }
                break;
            case D3DTOP_BLENDTEXTUREALPHAPM: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                Part |= ONE(INPUT_B);
                Part |= CombinerInput(INPUT_C | INPUT_ALPHA | INPUT_INVERT, Flags, D3DTA_TEXTURE);
                Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                break;
            }
            case D3DTOP_PREMODULATE: {
                DWORD Part;
                if (Flags & STAGE_FIRST)
                    Part = CombinerInput(INPUT_A, Flags, Arg1) | CombinerInput(INPUT_B, Flags, D3DTA_TEXTURE);
                else
                    Part = CombinerInput(INPUT_A, Flags, Arg1) | ONE(INPUT_B);
                Input = Part;
                break;
            }
            case D3DTOP_MODULATEALPHA_ADDCOLOR: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                Part |= ONE(INPUT_B);
                Part |= CombinerInput(INPUT_C | INPUT_ALPHA, Flags, Arg1);
                Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                break;
            }
            case D3DTOP_MODULATECOLOR_ADDALPHA: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                Part |= CombinerInput(INPUT_B, Flags, Arg2);
                Part |= CombinerInput(INPUT_C | INPUT_ALPHA, Flags, Arg1);
                Input = Part | ONE(INPUT_D);
                break;
            }
            case D3DTOP_MODULATEINVALPHA_ADDCOLOR: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg1);
                Part |= ONE(INPUT_B);
                Part |= CombinerInput(INPUT_C | INPUT_ALPHA | INPUT_INVERT, Flags, Arg1);
                Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                break;
            }
            case D3DTOP_MODULATEINVCOLOR_ADDALPHA: {
                DWORD Part = CombinerInput(INPUT_A | INPUT_INVERT, Flags, Arg1);
                Part |= CombinerInput(INPUT_B, Flags, Arg2);
                Part |= CombinerInput(INPUT_C | INPUT_ALPHA, Flags, Arg1);
                Input = Part | ONE(INPUT_D);
                break;
            }
            case D3DTOP_BUMPENVMAP:
            case D3DTOP_BUMPENVMAPLUMINANCE: {      // the texture is no color but shifts the next lookup, so the color so far stays
                DWORD Part = CombinerInput(INPUT_A, Flags, D3DTA_CURRENT);
                Input = Part | ONE(INPUT_B);
                pDevice->m_StateFlags |= STATE_BUMPENVMAP;
                break;
            }
            case D3DTOP_DOTPRODUCT3: {
                DWORD Part = CombinerInput(INPUT_A | INPUT_SIGNED, Flags, Arg1);
                Input = Part | CombinerInput(INPUT_B | INPUT_SIGNED, Flags, Arg2);
                Output = (OutputBase | OCW_DOTPRODUCT) >> 4;
                ALPHA_ICW(p) = 0;           // the result goes into the alpha too
                ALPHA_OCW(p) = 0;
                Flags |= STAGE_LAST;
                break;
            }
            case D3DTOP_MULTIPLYADD: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg0);
                Part |= ONE(INPUT_B);
                Part |= CombinerInput(INPUT_C, Flags, Arg1);
                Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                break;
            }
            case D3DTOP_LERP: {
                DWORD Part = CombinerInput(INPUT_A, Flags, Arg0);
                Part |= CombinerInput(INPUT_B, Flags, Arg1);
                Part |= CombinerInput(INPUT_C | INPUT_INVERT, Flags, Arg0);
                Input = Part | CombinerInput(INPUT_D, Flags, Arg2);
                break;
            }
            default:
                NODEFAULT;
            }

            // One of the inputs is a texture that is not there: the color so far goes through unchanged.
            if ((Input & 0xff000000) == 0xff000000) {       // REG_NONE
                if (Flags & STAGE_FIRST)
                    Input = (REG_DIFFUSE << 24) | ONE(INPUT_B);
                else
                    Input = (REG_R0 << 24) | ONE(INPUT_B);
                Input |= (Flags & STAGE_ALPHA) << 23;
            }

            {
                DWORD Offset = Flags & STAGE_TO_ALPHA;
                *(DWORD *)((BYTE *)p + Offset) = Input;
                *(DWORD *)((BYTE *)p + Offset + 0x24) = Output;         // from the ICW to the OCW, as in OCW(p)
            }
            if (Flags & STAGE_LAST)
                break;

            // Once more for the alpha.
            Flags |= STAGE_LAST | STAGE_TO_ALPHA | STAGE_ALPHA;
            Arg0 = pTextureState[D3DTSS_ALPHAARG0];
            Arg1 = pTextureState[D3DTSS_ALPHAARG1];
            Arg2 = pTextureState[D3DTSS_ALPHAARG2];
            Op = pTextureState[D3DTSS_ALPHAOP];
        }

        p++;
        Stage++;
        if (Stage == 4)
            break;
        pTextureState = D3D__TextureState[Stage];
        Op = pTextureState[D3DTSS_COLOROP];
        Flags = Stage;
    } while (Op != D3DTOP_DISABLE);

Done:
    // The steps that are not used do nothing.
    Count = Stage - FirstStage;
    i = 8 - Count;
    do {
        ICW(p) = 0;
        OCW(p) = 0;
        ALPHA_ICW(p) = 0;
        ALPHA_OCW(p) = 0;
        p++;
    } while (--i);

    Combiners.ColorICWCommand = PUSHER_METHOD(NV097_SET_COMBINER_COLOR_ICW, 8);
    Combiners.ColorOCWCommand = PUSHER_METHOD(NV097_SET_COMBINER_COLOR_OCW, 8);
    Combiners.AlphaICWCommand = PUSHER_METHOD(NV097_SET_COMBINER_ALPHA_ICW, 8);
    Combiners.AlphaOCWCommand = PUSHER_METHOD(NV097_SET_COMBINER_ALPHA_OCW, 8);

    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_COMBINER_CONTROL, Count);
    memcpy((void *)(pPush + 2), &Combiners, sizeof(Combiners));
    pPush += 2 + sizeof(Combiners) / sizeof(DWORD);

    if (((pDevice->m_StateFlags ^ OldStateFlags) & STATE_STAGESUSESPECULAR) && !D3D__RenderState[D3DRS_SPECULARENABLE]) {
        Push1(pPush, NV097_SET_SPECULAR_ENABLE, (pDevice->m_StateFlags & STATE_STAGESUSESPECULAR) != 0);
        pPush += 2;
    }
    pDevice->EndPush(pPush);

    if ((pDevice->m_StateFlags | OldStateFlags) & STATE_BUMPENVMAP)
        DirtyFlags |= D3DDIRTYFLAG_SHADER_STAGE_PROGRAM | D3DDIRTYFLAG_TEXTURE_STAGES;
    return DirtyFlags;
}

}
