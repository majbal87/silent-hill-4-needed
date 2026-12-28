/* d3dxcolor.h: D3DXCOLOR, as far as D3DX itself needs it here. After d3dx8math.h and d3dx8math.inl of the PC's DirectX 8.1. */
#ifndef D3DXCOLOR_H
#define D3DXCOLOR_H

struct D3DXCOLOR {
    float r, g, b, a;

    D3DXCOLOR() {}
    D3DXCOLOR(unsigned long dw);
    D3DXCOLOR(float fr, float fg, float fb, float fa);

    D3DXCOLOR operator - (const D3DXCOLOR &c) const;
    D3DXCOLOR operator + (const D3DXCOLOR &c) const;
    D3DXCOLOR operator * (float f) const;
    int operator == (const D3DXCOLOR &c) const;
};

inline D3DXCOLOR::D3DXCOLOR(unsigned long dw)
{
    const float f = 1.0f / 255.0f;
    r = f * (float) (unsigned char) (dw >> 16);
    g = f * (float) (unsigned char) (dw >>  8);
    b = f * (float) (unsigned char) (dw >>  0);
    a = f * (float) (unsigned char) (dw >> 24);
}

inline D3DXCOLOR::D3DXCOLOR(float fr, float fg, float fb, float fa)
{
    r = fr;
    g = fg;
    b = fb;
    a = fa;
}

inline D3DXCOLOR D3DXCOLOR::operator - (const D3DXCOLOR &c) const
{
    return D3DXCOLOR(r - c.r, g - c.g, b - c.b, a - c.a);
}

inline D3DXCOLOR D3DXCOLOR::operator + (const D3DXCOLOR &c) const
{
    return D3DXCOLOR(r + c.r, g + c.g, b + c.b, a + c.a);
}

inline D3DXCOLOR D3DXCOLOR::operator * (float f) const
{
    return D3DXCOLOR(r * f, g * f, b * f, a * f);
}

inline int D3DXCOLOR::operator == (const D3DXCOLOR &c) const
{
    return r == c.r && g == c.g && b == c.b && a == c.a;
}

#endif
