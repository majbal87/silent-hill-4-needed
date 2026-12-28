/* The length of a text of 16-bit letters. */
typedef unsigned short wchar_t;

unsigned int __cdecl wcslen(const wchar_t *wcs)
{
    const wchar_t *eos = wcs;

    while (*eos++)
        ;
    return (unsigned int)(eos - wcs - 1);
}
