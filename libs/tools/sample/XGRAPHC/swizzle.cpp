// The order in which the graphics chip keeps a picture: the bits of column and row are mixed. The names here are ours, the program and the reference have none.
struct Swizzler {
    unsigned int m_u, m_v, m_w;     // the place as it is now
    unsigned int m_MaskU;           // the bits that belong to the column
    unsigned int SwizzleU(unsigned int num);
};

// Spreads the bits of a column over the places of the mask.
unsigned int Swizzler::SwizzleU(unsigned int num)
{
    unsigned int r = 0;

    for (unsigned int i = 1; i <= m_MaskU; i <<= 1) {
        if (m_MaskU & i)
            r |= num & i;
        else
            num <<= 1;
    }
    return r;
}
