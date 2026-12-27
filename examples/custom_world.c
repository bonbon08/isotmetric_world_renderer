// A world generator of our own: floating islands, with day and night.
#include "iso.h"

#include <math.h>
#include <string.h>

// Fills one column. Runs on several threads: it only uses its arguments.
static void sky_islands(int x, int y, IsoBlock column[ISO_HEIGHT], void *user)
{
    uint32_t seed = *(const uint32_t *)user;
    float fx = (float)x, fy = (float)y;
    float land = iso_noise(seed, fx / 28, fy / 28) + 0.35f * iso_noise(seed + 1, fx / 9, fy / 9);
    float edge = land - 0.12f;
    if (edge <= 0)
        return;
    int top = 40 + (int)(5 * iso_noise(seed + 2, fx / 40, fy / 40));
    int bottom = top - 1 - (int)(26 * edge);
    if (bottom < 1)
        bottom = 1;
    memset(column + bottom, ISO_STONE, (size_t)(top - bottom));
    if (top - 1 > bottom)
        column[top - 1] = ISO_DIRT;
    column[top] = ISO_GRASS;
    if (iso_noise(seed + 3, fx * 0.71f, fy * 0.71f) > 0.55f)
        column[top + 1] = ISO_FLOWER;
}

int main(void)
{
    static uint32_t seed = 7;
    if (!iso_open("Sky islands", 1280, 720))
        return 1;
    iso_world_custom(sky_islands, &seed);
    int x = 0, y = 0;
    iso_find_land(&x, &y);
    iso_camera((float)x, (float)y, 40);
    iso_zoom(2);

    while (iso_frame()) {
        float sun = 0.5f + 0.5f * cosf(iso_time() * 0.3f);       // 1 day, 0 night
        iso_sky(iso_rgb(140, 190, 235));
        iso_light(iso_rgb((int)(70 + 185 * sun), (int)(85 + 170 * sun), (int)(150 + 105 * sun)));

        float s = 800 * iso_dt();
        iso_camera_move((float)(iso_down('d') - iso_down('a')) * s, (float)(iso_down('s') - iso_down('w')) * s);
        if (iso_down(ISO_MOUSE_LEFT))
            iso_camera_move(-iso_mouse_dx(), -iso_mouse_dy());
        iso_zoom_step(iso_wheel());
        iso_text(12, 12, 16, ISO_WHITE, "WASD or mouse: move   Wheel: zoom");
    }
    iso_close();
    return 0;
}
