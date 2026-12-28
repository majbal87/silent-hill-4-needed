/* _frnd: rounds to a whole number, the way the x87 is set at that moment; floor sets it to `down` first. Written from the program's instructions. */
double __cdecl _frnd(double x)
{
    double result;

    __asm {                     /* in assembly in the original too, our inference: C has no word for frndint */
        fld     x
        frndint
        fstp    result
    }
    return result;
}
