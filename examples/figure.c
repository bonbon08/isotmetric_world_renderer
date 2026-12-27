// Add a figure of your own and walk it through the world.
#include "iso.h"

int main(void)
{
    static const char *const pixels[] = {
        "  hhhh  ",
        " hhhhhh ",
        " hsssss ",
        " sskssk ",
        " ssssss ",
        "  ssss  ",
        " bbbbbb ",
        "sbbbbbbs",
        "sbbbbbbs",
        " bbbbbb ",
        " pppppp ",
        " pp  pp ",
        " kk  kk ",
    };
    if (!iso_open("Figure", 1280, 720))
        return 1;
    iso_world_natural(42);

    int x = 0, y = 0;
    iso_find_land(&x, &y);
    IsoSprite sprite = iso_sprite_text("h=6b4226 s=f0c8a0 k=302030 b=3c78d8 p=3a3f5c", 1, 13, pixels);
    IsoEntity *hero = iso_spawn(sprite, (float)x + 0.5f, (float)y + 0.5f);
    hero->xray = true;
    iso_follow(hero);

    while (iso_frame()) {
        iso_walk(hero, 5);
        if (iso_pressed(' '))
            iso_jump(hero, 1.6f);
        iso_zoom_step(iso_wheel());
        iso_text(12, 12, 16, ISO_WHITE, "WASD: walk   Space: jump   Wheel: zoom");
    }
    iso_close();
    return 0;
}
