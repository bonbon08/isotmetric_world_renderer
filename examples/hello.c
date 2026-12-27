// The smallest program: a landscape of tiles, moved with the mouse.
#include "iso.h"

int main(void)
{
    if (!iso_open("Hello", 1280, 720))
        return 1;
    while (iso_frame())
        iso_mouse_camera(ISO_MOUSE_LEFT);    // drag to move, wheel to zoom
    iso_close();
    return 0;
}
