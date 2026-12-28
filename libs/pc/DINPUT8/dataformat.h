/* What the three files for DirectInput's data formats share. A data format tells DirectInput how the program wants a device's state: a list that names, for each axis or button, its place in the program's own
   structure. dinput.h declares the finished formats (c_dfDIKeyboard and the like); these files are what they stand for. The game hands them to SetDataFormat (src/pc/input.cpp). */
#include <windows.h>
#define DIRECTINPUT_VERSION 0x0800
#include <dinput.h>
#include "genreorder.h"

/* dinput.h does not have this one. The bit stands in every line that a device need not have; without it, as far as we know, SetDataFormat refuses a mouse that has no wheel. The name is ours */
#define OPTIONAL_OBJECT 0x80000000

/* Any axis, any button: which one does not matter, the first that is free is taken */
#define ANY_AXIS    (DIDFT_AXIS | DIDFT_ANYINSTANCE)
#define ANY_BUTTON  (DIDFT_BUTTON | DIDFT_ANYINSTANCE)
#define ANY_POV     (DIDFT_POV | DIDFT_ANYINSTANCE)

#define COUNT(list) (sizeof(list) / sizeof((list)[0]))

/* Microsoft's library keeps the lists among the code (section .text), where nothing can write into them, although they are not `const` to the compiler: with `const` and const_seg it wants them on a line of 8
   bytes, and the library has them on one of 16. (dinput.h's own type for the list, LPDIOBJECTDATAFORMAT, is without `const` too.) `#pragma data_seg()` behind the list goes back to the usual section */
#define LIST_AMONG_THE_CODE data_seg(".text")
