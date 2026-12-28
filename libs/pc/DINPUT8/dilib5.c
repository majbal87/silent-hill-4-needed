/* The data format c_dfDIMouse2: a mouse with eight buttons, read into a DIMOUSESTATE2. */
#include "dataformat.h"

#define AXIS(guid, member, need) { &guid, FIELD_OFFSET(DIMOUSESTATE2, member), need | ANY_AXIS, 0 }
#define BUTTON(n, need)          { NULL, FIELD_OFFSET(DIMOUSESTATE2, rgbButtons) + n, need | ANY_BUTTON, 0 }

#pragma LIST_AMONG_THE_CODE
static DIOBJECTDATAFORMAT c_rgodfDIMouse2[] = {
    AXIS(GUID_XAxis, lX, 0),
    AXIS(GUID_YAxis, lY, 0),
    AXIS(GUID_ZAxis, lZ, OPTIONAL_OBJECT),              /* the wheel */
    BUTTON(0, 0),
    BUTTON(1, 0),
    BUTTON(2, OPTIONAL_OBJECT),
    BUTTON(3, OPTIONAL_OBJECT),
    BUTTON(4, OPTIONAL_OBJECT),
    BUTTON(5, OPTIONAL_OBJECT),
    BUTTON(6, OPTIONAL_OBJECT),
    BUTTON(7, OPTIONAL_OBJECT),
};
#pragma data_seg()

const DIDATAFORMAT c_dfDIMouse2 = {
    sizeof(DIDATAFORMAT),
    sizeof(DIOBJECTDATAFORMAT),
    DIDF_RELAXIS,                                       /* a mouse says how far it moved, not where it is */
    sizeof(DIMOUSESTATE2),
    COUNT(c_rgodfDIMouse2),
    c_rgodfDIMouse2,
};
