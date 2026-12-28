/* The data format c_dfDIKeyboard: 256 keys, one byte each. A key's number (DIK_ESCAPE and the others in dinput.h) is at once its place in the program's array and its number on the device, so every line follows
   the same rule, whether the number has a key or not. */
#include "dataformat.h"

#define KEY(n)      { &GUID_Key, n, OPTIONAL_OBJECT | DIDFT_BUTTON | DIDFT_MAKEINSTANCE(n), 0 }
#define KEYS_4(n)   KEY(n), KEY(n + 1), KEY(n + 2), KEY(n + 3)
#define KEYS_16(n)  KEYS_4(n), KEYS_4(n + 4), KEYS_4(n + 8), KEYS_4(n + 12)
#define KEYS_64(n)  KEYS_16(n), KEYS_16(n + 16), KEYS_16(n + 32), KEYS_16(n + 48)

#pragma LIST_AMONG_THE_CODE
static DIOBJECTDATAFORMAT c_rgodfDIKeyboard[] = {
    KEYS_64(0),
    KEYS_64(64),
    KEYS_64(128),
    KEYS_64(192),
};
#pragma data_seg()

const DIDATAFORMAT c_dfDIKeyboard = {
    sizeof(DIDATAFORMAT),
    sizeof(DIOBJECTDATAFORMAT),
    DIDF_RELAXIS,                                       /* means nothing here: a keyboard has no axes */
    COUNT(c_rgodfDIKeyboard),                           /* one byte for each key */
    COUNT(c_rgodfDIKeyboard),
    c_rgodfDIKeyboard,
};
