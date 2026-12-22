#include "input.h"

#include <nds.h>

void input_update(Input *input)
{
    scanKeys();
    input->held = keysHeld();
    input->pressed = keysDown();
    input->touching = (input->held & KEY_TOUCH) != 0;

    if (input->touching)
    {
        touchPosition touch;
        touchRead(&touch);
        input->touch_x = touch.px;
        input->touch_y = touch.py;
    }
}
