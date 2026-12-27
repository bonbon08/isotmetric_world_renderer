// Place and remove blocks with the mouse, save and load the result.
#include "iso.h"

#define FILE_NAME "builder.iso"

int main(void)
{
    if (!iso_open("Builder", 1280, 720))
        return 1;
    // A block of our own: a stone tile, tinted and brighter than normal.
    IsoBlock marble = iso_block((IsoBlockDef){ .tile = 5, .tint = iso_rgb(255, 235, 225), .brightness = 1.7f });
    const IsoBlock choice[] = { ISO_GRASS, ISO_STONE, marble, ISO_SAND, ISO_LOG, ISO_LEAVES, ISO_ORANGE, ISO_WATER };
    enum { CHOICES = sizeof choice / sizeof *choice };
    IsoSprite icon[CHOICES];
    for (int i = 0; i < CHOICES; i++)
        icon[i] = iso_sprite_block(choice[i]);

    iso_world_flat(6, ISO_GRASS);
    iso_camera(0, 0, 6);
    int current = 0;
    float message = 0;
    const char *text = "";

    while (iso_frame()) {
        // Buttons first, so that their clicks do not also place blocks.
        float w = (float)iso_width();
        if (iso_button(w - 220, 12, 100, 36, "Save")) {
            text = iso_save(FILE_NAME) ? "Saved" : "Could not save";
            message = 2;
        }
        if (iso_button(w - 112, 12, 100, 36, "Load")) {
            text = iso_load(FILE_NAME) ? "Loaded" : "Nothing to load";
            message = 2;
        }

        IsoHit hit;
        if (iso_pick(&hit)) {
            iso_mark(hit.x, hit.y, hit.z, ISO_WHITE);
            if (iso_pressed(ISO_MOUSE_LEFT))
                iso_set(hit.nx, hit.ny, hit.nz, choice[current]);
            if (iso_pressed(ISO_MOUSE_RIGHT))
                iso_set(hit.x, hit.y, hit.z, ISO_AIR);
        }
        if (iso_down(ISO_MOUSE_MIDDLE))
            iso_camera_move(-iso_mouse_dx(), -iso_mouse_dy());
        float s = 700 * iso_dt();
        iso_camera_move((float)(iso_down('d') - iso_down('a')) * s, (float)(iso_down('s') - iso_down('w')) * s);
        iso_zoom_step(iso_wheel());

        for (int i = 0; i < CHOICES; i++) {
            float x = 14 + 60 * (float)i, y = (float)iso_height() - 66;
            iso_rect(x, y, 52, 52, i == current ? iso_rgba(255, 220, 90, 220) : iso_rgba(20, 25, 40, 180));
            iso_image(icon[i], 0, x + 2, y + 2, 3);
            iso_text(x + 4, y + 4, 8, ISO_WHITE, "%d", i + 1);
            if (iso_pressed('1' + i))
                current = i;
        }
        iso_text(14, 14, 16, ISO_WHITE, "Left: place   Right: remove   1-8: block   WASD: move");
        if ((message -= iso_dt()) > 0)
            iso_text(14, 42, 16, ISO_YELLOW, "%s", text);
    }
    iso_close();
    return 0;
}
