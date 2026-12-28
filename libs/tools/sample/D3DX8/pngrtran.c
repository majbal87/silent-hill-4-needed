/* libpng 1.0.5, pngrtran.c: one function so far. */
#include "pngseed.h"
#define PNG_GAMMA 0x2000
#define PNG_GAMMA_THRESHOLD 0.05
double fabs(double);

void png_set_gamma(png_structp png_ptr, double scrn_gamma, double file_gamma)
{
    if (fabs(scrn_gamma * file_gamma - 1.0) > PNG_GAMMA_THRESHOLD)
        png_ptr->transformations |= PNG_GAMMA;
    png_ptr->gamma = (float)file_gamma;
    png_ptr->screen_gamma = (float)scrn_gamma;
}
