/* Compares two texts of 16-bit letters: -1, 0 or 1. */
typedef unsigned short wchar_t;

int __cdecl wcscmp(const wchar_t *src, const wchar_t *dst)
{
    int ret = 0;

    while (!(ret = (int)(*src - *dst)) && *dst)
        ++src, ++dst;
    if (ret < 0)
        ret = -1;
    else if (ret > 0)
        ret = 1;
    return ret;
}
