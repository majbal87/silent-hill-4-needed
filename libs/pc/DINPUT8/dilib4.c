/* The data format c_dfDIJoystick2: a joystick or pad read into a DIJOYSTATE2: eight axes with their position, speed, acceleration and force, four eight-way hats, 128 buttons. */
#include "dataformat.h"

#define AXIS(guid, member, aspect) { &guid, FIELD_OFFSET(DIJOYSTATE2, member), OPTIONAL_OBJECT | ANY_AXIS, aspect }
#define HAT(n)       { &GUID_POV, FIELD_OFFSET(DIJOYSTATE2, rgdwPOV[n]), OPTIONAL_OBJECT | ANY_POV, 0 }
#define BUTTON(n)    { NULL, FIELD_OFFSET(DIJOYSTATE2, rgbButtons) + n, OPTIONAL_OBJECT | ANY_BUTTON, 0 }
#define BUTTONS_4(n)   BUTTON(n), BUTTON(n + 1), BUTTON(n + 2), BUTTON(n + 3)
#define BUTTONS_16(n)  BUTTONS_4(n), BUTTONS_4(n + 4), BUTTONS_4(n + 8), BUTTONS_4(n + 12)

/* The two sliders lead to rglSlider, the place of their POSITION, for speed, acceleration and force as well. DIJOYSTATE2 has rglVSlider, rglASlider and rglFSlider for these, and nothing ever fills them: a slip in
   Microsoft's library, kept here because the program has it */
#define SLIDERS(aspect)  AXIS(GUID_Slider, rglSlider[0], aspect), AXIS(GUID_Slider, rglSlider[1], aspect)

#pragma LIST_AMONG_THE_CODE
static DIOBJECTDATAFORMAT c_rgodfDIJoy2[] = {
    AXIS(GUID_XAxis,  lX,  DIDOI_ASPECTPOSITION),
    AXIS(GUID_YAxis,  lY,  DIDOI_ASPECTPOSITION),
    AXIS(GUID_ZAxis,  lZ,  DIDOI_ASPECTPOSITION),
    AXIS(GUID_RxAxis, lRx, DIDOI_ASPECTPOSITION),
    AXIS(GUID_RyAxis, lRy, DIDOI_ASPECTPOSITION),
    AXIS(GUID_RzAxis, lRz, DIDOI_ASPECTPOSITION),
    SLIDERS(DIDOI_ASPECTPOSITION),

    HAT(0), HAT(1), HAT(2), HAT(3),

    BUTTONS_16(0),  BUTTONS_16(16), BUTTONS_16(32), BUTTONS_16(48),
    BUTTONS_16(64), BUTTONS_16(80), BUTTONS_16(96), BUTTONS_16(112),

    AXIS(GUID_XAxis,  lVX,  DIDOI_ASPECTVELOCITY),
    AXIS(GUID_YAxis,  lVY,  DIDOI_ASPECTVELOCITY),
    AXIS(GUID_ZAxis,  lVZ,  DIDOI_ASPECTVELOCITY),
    AXIS(GUID_RxAxis, lVRx, DIDOI_ASPECTVELOCITY),
    AXIS(GUID_RyAxis, lVRy, DIDOI_ASPECTVELOCITY),
    AXIS(GUID_RzAxis, lVRz, DIDOI_ASPECTVELOCITY),
    SLIDERS(DIDOI_ASPECTVELOCITY),

    AXIS(GUID_XAxis,  lAX,  DIDOI_ASPECTACCEL),
    AXIS(GUID_YAxis,  lAY,  DIDOI_ASPECTACCEL),
    AXIS(GUID_ZAxis,  lAZ,  DIDOI_ASPECTACCEL),
    AXIS(GUID_RxAxis, lARx, DIDOI_ASPECTACCEL),
    AXIS(GUID_RyAxis, lARy, DIDOI_ASPECTACCEL),
    AXIS(GUID_RzAxis, lARz, DIDOI_ASPECTACCEL),
    SLIDERS(DIDOI_ASPECTACCEL),

    AXIS(GUID_XAxis,  lFX,  DIDOI_ASPECTFORCE),
    AXIS(GUID_YAxis,  lFY,  DIDOI_ASPECTFORCE),
    AXIS(GUID_ZAxis,  lFZ,  DIDOI_ASPECTFORCE),
    AXIS(GUID_RxAxis, lFRx, DIDOI_ASPECTFORCE),
    AXIS(GUID_RyAxis, lFRy, DIDOI_ASPECTFORCE),
    AXIS(GUID_RzAxis, lFRz, DIDOI_ASPECTFORCE),
    SLIDERS(DIDOI_ASPECTFORCE),
};
#pragma data_seg()

const DIDATAFORMAT c_dfDIJoystick2 = {
    sizeof(DIDATAFORMAT),
    sizeof(DIOBJECTDATAFORMAT),
    DIDF_ABSAXIS,
    sizeof(DIJOYSTATE2),
    COUNT(c_rgodfDIJoy2),
    c_rgodfDIJoy2,
};
