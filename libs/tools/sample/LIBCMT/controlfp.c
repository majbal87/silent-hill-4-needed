/* The settings of the x87 unit, without the one for very small numbers. */
#define _EM_DENORMAL 0x00080000

unsigned int __cdecl _control87(unsigned int newctrl, unsigned int mask);

unsigned int __cdecl _controlfp(unsigned int newctrl, unsigned int mask)
{
    return _control87(newctrl, mask & ~_EM_DENORMAL);
}
