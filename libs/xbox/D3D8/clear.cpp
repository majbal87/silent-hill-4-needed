// Direct3D, clear.cpp: fills the render target, the depth buffer and the stencil with one value each. The chip does it with a command of its own; here the
// values are brought into the format of the buffers.
// Text of the reference, changed where the program differs. (The reference is the decompilation of Jet Set Radio Future: libs/README.md, "Where the text comes
// from".)
#include "device.h"
#include "pusher.h"
#include "pixelcont.h"

#define D3DZ_MAX_D16 65535.0                // the largest depth each format can hold
#define D3DZ_MAX_D24S8 16777215.0
#define D3DZ_MAX_F16 511.9375
#define D3DZ_MAX_F24S8 1.0e30

namespace D3D {

// Flags: D3DCLEAR_, what is to be cleared. Color is A8R8G8B8, Z goes from 0.0 to 1.0. Only what lies in the rectangles and in the viewport is cleared; Count 0:
// the whole viewport.
// Depth and stencil share a word, so the chip gets one value for both; which of the two it writes, Flags say.
extern "C" void WINAPI D3DDevice_Clear(DWORD Count, CONST D3DRECT *pRects, DWORD Flags, DWORD Color, float Z, DWORD Stencil)
{
    CDevice *pDevice = D3D__pDevice;
    D3DRECT rect;
    PPUSH pPush;
    D3DSurface *pTarget = pDevice->m_pRenderTarget;
    D3DSurface *pZBuffer = pDevice->m_pZBuffer;
    DWORD FillDepth = 0;
    DWORD SavedFormat = 0;

    // A swizzled target is cleared as if it had ordinary lines; the format is put back at the end. That the chip could not do it otherwise is a guess.
    if (IsSwizzledD3DFORMAT(PixelJar::GetFormat(pTarget))) {
        SavedFormat = PixelJar::GetSurfaceFormat(pTarget, pZBuffer);

        DWORD NewFormat = SavedFormat & ~NV097_SET_SURFACE_FORMAT_TYPE_SWIZZLE;
        NewFormat |= NV097_SET_SURFACE_FORMAT_TYPE_PITCH;
        pPush = pDevice->StartPush();
        Push1(pPush, NV097_SET_SURFACE_FORMAT, NewFormat);
        pDevice->EndPush(pPush + 2);
    }

    if (Flags & D3DCLEAR_TARGET) {
        switch (PixelJar::GetFormat(pTarget)) {
        case D3DFMT_X8R8G8B8:
        case D3DFMT_A8R8G8B8:
        case D3DFMT_LIN_X8R8G8B8:
        case D3DFMT_LIN_A8R8G8B8:
            break;
        case D3DFMT_R5G6B5:                 // 16 bits: the upper bits of each channel
        case D3DFMT_LIN_R5G6B5:
            Color = ((Color & 0x00f80000) >> 8) | ((Color & 0x0000fc00) >> 5) | ((Color & 0x000000f8) >> 3);
            break;
        case D3DFMT_X1R5G5B5:
        case D3DFMT_LIN_X1R5G5B5:
            Color = ((Color & 0x00f80000) >> 9) | ((Color & 0x0000f800) >> 6) | ((Color & 0x000000f8) >> 3);
            break;
        }
    }

    // BUG (original): this way out leaves a swizzled target with the wrong format. It takes a call for depth or stencil alone while there is no depth buffer.
    if (!pZBuffer) {
        Flags &= ~(D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL);
        if (!Flags)
            return;
    }

    if (Flags & D3DCLEAR_ZBUFFER) {
        switch (PixelJar::GetFormat(pZBuffer)) {
        case D3DFMT_D16:
        case D3DFMT_LIN_D16: {
            long RawFillDepth = FloatToLong(Z * (float)D3DZ_MAX_D16);

            RawFillDepth = (RawFillDepth > 0xffff) ? 0xffff : RawFillDepth;
            RawFillDepth = (RawFillDepth < 0) ? 0 : RawFillDepth;
            FillDepth = (DWORD)RawFillDepth;
            break;
        }
        case D3DFMT_D24S8:
        case D3DFMT_LIN_D24S8: {
            long RawFillDepth = FloatToLong(Z * (float)D3DZ_MAX_D24S8);

            RawFillDepth = (RawFillDepth > 0xffffff) ? 0xffffff : RawFillDepth;
            RawFillDepth = (RawFillDepth < 0) ? 0 : RawFillDepth;
            FillDepth = (DWORD)RawFillDepth << 8;
            break;
        }
        // The two formats with a floating depth. The exponent and the first bits of the fraction are cut out of the upper half of a double, and what the
        // exponents of the two kinds of numbers differ by is taken away.
        case D3DFMT_F16:
        case D3DFMT_LIN_F16:
            if (Z == 0.0f) {
                FillDepth = 0;
            } else {
                double ZScaled = (double)Z * D3DZ_MAX_F16;
                DWORD ZBitsH = *((DWORD *)&ZScaled + 1);

                FillDepth = ((ZBitsH >> 8) - 0x3f8000) & 0xffff;
            }
            break;
        case D3DFMT_F24S8:
        case D3DFMT_LIN_F24S8:
            if (Z == 0.0f) {
                FillDepth = 0;
            } else {
                double ZScaled = (double)Z * D3DZ_MAX_F24S8;
                DWORD ZBitsH = *((DWORD *)&ZScaled + 1);

                FillDepth = ((ZBitsH - 0x38000000) << 4) & 0xffffff00;
            }
            break;
        default:
            NODEFAULT;
        }
    }

    INT x1Clip = pDevice->m_Viewport.X;
    INT y1Clip = pDevice->m_Viewport.Y;
    INT x2Clip = pDevice->m_Viewport.X + pDevice->m_Viewport.Width;
    INT y2Clip = pDevice->m_Viewport.Y + pDevice->m_Viewport.Height;

    if (!Count) {
        rect.x1 = x1Clip;
        rect.y1 = y1Clip;
        rect.x2 = x2Clip;
        rect.y2 = y2Clip;
        pRects = &rect;
        Count = 1;
    }

    do {
        INT x1 = max(pRects->x1, x1Clip);
        INT y1 = max(pRects->y1, y1Clip);
        INT x2 = min(pRects->x2, x2Clip);
        INT y2 = min(pRects->y2, y2Clip);

        if (x1 < x2 && y1 < y2) {
            // From the game's pixels to those of the buffer, which differ if a frame is drawn larger than it is shown.
            x1 = Round(x1 * pDevice->m_SuperSampleScaleX);
            x2 = Round(x2 * pDevice->m_SuperSampleScaleX);
            y1 = Round(y1 * pDevice->m_SuperSampleScaleY);
            y2 = Round(y2 * pDevice->m_SuperSampleScaleY);

            pPush = pDevice->StartPush();
            PushCount(pPush, NV097_SET_CLEAR_RECT_HORIZONTAL, 2);
            pPush[1] = x1 | ((x2 - 1) << 16);
            pPush[2] = y1 | ((y2 - 1) << 16);
            PushCount(pPush + 3, NV097_SET_ZSTENCIL_CLEAR_VALUE, 3);
            pPush[4] = FillDepth | Stencil;
            pPush[5] = Color;
            pPush[6] = Flags;
            pDevice->EndPush(pPush + 7);
        }
    } while (++pRects, --Count != 0);

    if (SavedFormat) {
        pPush = pDevice->StartPush();
        Push1(pPush, NV097_SET_SURFACE_FORMAT, SavedFormat);
        pDevice->EndPush(pPush + 2);
    }
}

}
