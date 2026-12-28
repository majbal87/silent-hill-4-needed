/* The parts of libpng 1.0.5 that the files here need, taken from its png.h. In place of the many members in between stand blocks of bytes, sized so that the
   offsets are those of the program. To be replaced by the real png.h when libpng is written as a whole. */
#ifndef PNGSEED_H
#define PNGSEED_H
typedef unsigned char *png_bytep;
typedef void *png_voidp;
typedef unsigned long png_uint_32;
typedef unsigned int png_size_t;
typedef struct png_struct_def png_struct;
typedef png_struct *png_structp;
typedef void (*png_rw_ptr)(png_structp, png_bytep, png_size_t);
#define NULL 0

struct png_struct_def {
    char jmpbuf_to_error_ptr[0x4c];
    png_rw_ptr write_data_fn;           /* +4c */
    png_rw_ptr read_data_fn;            /* +50 */
    png_voidp io_ptr;                   /* +54 */
    char mode_and_flags[8];
    png_uint_32 transformations;        /* +60: what is to be done with the picture */
    char zstream_to_pass[0xbc];
    void *output_flush_fn;              /* +120 */
    char from_flush_dist[0xc];
    float gamma;                        /* +130 */
    float screen_gamma;                 /* +134 */
};

void png_error(png_structp png_ptr, const char *message);
void png_warning(png_structp png_ptr, const char *message);
#endif
