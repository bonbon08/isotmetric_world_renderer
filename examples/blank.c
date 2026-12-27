// An empty world: place tiles with the mouse, nothing is generated.
#include "iso.h"

int main(void)
{
    if (!iso_open("Blank", 1280, 720))
        return 1;
    iso_world_empty();
    iso_sky(iso_rgb(40, 44, 58));
    for (int i = ISO_GRASS; i < ISO_BUILTIN_BLOCKS; i++)    // one tile of each kind
        iso_set((i - 1) % 5 * 2 - 4, (i - 1) / 5 * 2 - 4, 0, (IsoBlock)i);

    IsoBlock tile = ISO_GRASS;
    while (iso_frame()) {
        iso_mouse_camera(ISO_MOUSE_MIDDLE);

        // Build onto the tile under the mouse, or on layer 0 if there is none.
        IsoHit hit;
        bool on_tile = iso_pick(&hit);
        if (!on_tile) {
            iso_mouse_cell(0, &hit.nx, &hit.ny);
            hit.nz = 0;
        }
        iso_mark(hit.nx, hit.ny, hit.nz, ISO_WHITE);
        if (iso_pressed(ISO_MOUSE_LEFT))
            iso_set(hit.nx, hit.ny, hit.nz, tile);
        if (on_tile && iso_pressed(ISO_MOUSE_RIGHT))
            iso_set(hit.x, hit.y, hit.z, ISO_AIR);
        if (on_tile && iso_pressed('e'))
            tile = hit.block;

        iso_text(12, 12, 16, ISO_WHITE,
                 "Left: place   Right: remove   E: take the tile under the mouse\n"
                 "Middle button: move   Wheel: zoom");
    }
    iso_close();
    return 0;
}
