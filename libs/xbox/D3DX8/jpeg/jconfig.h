/* jconfig.h: libjpeg's settings for D3DX. This file is not in the public package (each user makes his own from jconfig.doc). Which settings Microsoft had was
 * read off the program: a `boolean` is one byte, a pointer has one size.
 */
#include "segments.h"		/* D3DX: the section for code and tables */

#define HAVE_PROTOTYPES
#define HAVE_UNSIGNED_CHAR
#define HAVE_UNSIGNED_SHORT
#undef CHAR_IS_UNSIGNED
#define HAVE_STDDEF_H
#define HAVE_STDLIB_H
#undef NEED_BSD_STRINGS
#undef NEED_SYS_TYPES_H
#undef NEED_FAR_POINTERS
#undef NEED_SHORT_EXTERNAL_NAMES
#undef INCOMPLETE_TYPES_BROKEN

typedef unsigned char boolean;		/* as in the headers of Windows */
#define HAVE_BOOLEAN

#ifdef JPEG_INTERNALS
#undef RIGHT_SHIFT_IS_UNSIGNED
#define NO_GETENV			/* no JPEGMEM from the environment */
#define SHORTxSHORT_32			/* multiplications in the inverse DCT are 16 by 16 bits */
#define MULTIPLIER short		/* the tables of the inverse DCT hold shorts, for the MMX versions */
#endif
