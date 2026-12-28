# Tutorial: your first game

[Deutsch](../anleitung.md) | **English**

You start with plain tiles, control them with the mouse and then, if you like, add characters. You only need basic knowledge of C. Create the file
`examples/mygame.c` and start it after each step with:

```sh
make run GAME=mygame
```

## 1. Window and tiles

```c
#include "iso.h"

int main(void)
{
    if (!iso_open("My game", 1280, 720))
        return 1;

    while (iso_frame()) {
        // What happens in every frame goes here.
        iso_mouse_camera(ISO_MOUSE_LEFT);     // drag to move, mouse wheel to zoom
    }
    iso_close();
    return 0;
}
```

You see a generated landscape of tiles and nothing else. There are no characters until you add some yourself.

`iso_frame()` displays the finished frame and begins the next one. It returns `false` as soon as the window is closed.

## 2. Choosing the environment

Call one of these functions after `iso_open`:

```c
iso_world_natural(7);           // a different landscape
iso_world_empty();              // empty, only the background
iso_world_flat(1, ISO_GRASS);   // endless meadow
```

The number for `iso_world_natural` is the **seed**: the same seed always gives the same landscape. Without a call, the engine uses seed 42.

In the empty environment you place all tiles yourself. A checkerboard on a dark background:

```c
iso_world_empty();
iso_sky(iso_rgb(40, 44, 58));                 // background colour
for (int x = -4; x < 4; x++)
    for (int y = -4; y < 4; y++)
        iso_set(x, y, 0, (x + y) % 2 ? ISO_STONE : ISO_SNOW);
```

## 3. Controlling with the mouse

`iso_pick` tells you which tile the mouse is pointing at. If it points at nothing, `iso_mouse_cell` gives the matching place on a level of your choice, so you can
also build in an empty environment. This goes into the loop:

```c
iso_mouse_camera(ISO_MOUSE_MIDDLE);           // the left button is now for building

IsoHit target;
bool hit = iso_pick(&target);
if (!hit) {
    iso_mouse_cell(0, &target.nx, &target.ny);    // level z = 0
    target.nz = 0;
}
iso_mark(target.nx, target.ny, target.nz, ISO_WHITE);       // show a frame
if (iso_pressed(ISO_MOUSE_LEFT))
    iso_set(target.nx, target.ny, target.nz, ISO_STONE);    // place
if (hit && iso_pressed(ISO_MOUSE_RIGHT))
    iso_set(target.x, target.y, target.z, ISO_AIR);         // remove

if (iso_pressed(ISO_F5))
    iso_save("world.iso");
if (iso_pressed(ISO_F9))
    iso_load("world.iso");
```

The finished program is [blank.c](../../examples/blank.c). For a camera entirely of your own, use `iso_mouse_dx()`, `iso_mouse_dy()`, `iso_wheel()` and
`iso_camera_move()`.

If you do not want a game with characters, you are done here.

## 4. Adding a character

You can load images as PNG (`iso_sprite("hero.png")`) or paint them directly in the code. When painting, each character is a pixel, and the palette assigns colours to
the characters. All other characters, here the space, are transparent.

```c
#include "iso.h"

static const char *const hero_image[] = {
    "  hhhh  ",
    " hhhhhh ",
    " hsssss ",
    " sskssk ",
    " ssssss ",
    " bbbbbb ",
    "sbbbbbbs",
    " bbbbbb ",
    " pp  pp ",
    " kk  kk ",
};

int main(void)
{
    if (!iso_open("My game", 1280, 720))
        return 1;
    iso_world_natural(42);

    int x = 0, y = 0;
    iso_find_land(&x, &y);                // find a free place on land

    // 1 frame with 10 rows
    IsoSprite image = iso_sprite_text(
        "h=6b4226 s=f0c8a0 k=302030 b=3c78d8 p=3a3f5c", 1, 10, hero_image);
    IsoEntity *hero = iso_spawn(image, x + 0.5f, y + 0.5f);
    hero->xray = true;                    // show through trees
    iso_follow(hero);                     // the camera follows the character

    while (iso_frame()) {
        iso_walk(hero, 5);                // 5 blocks per second
        if (iso_pressed(' '))
            iso_jump(hero, 1.6f);         // 1.6 blocks high
        iso_zoom_step(iso_wheel());
    }
    iso_close();
    return 0;
}
```

A character is an **entity**. The engine takes care of gravity, collision and drawing. You can read and change its fields at any time, for example `hero->z = 60` or
`hero->gravity = 5`.

## 5. Collecting coins

With `kind` you give entities a type of your choice. You can then search for this type, count it or go through it in a loop.

```c
#include "iso.h"

enum { COIN = 1 };

static const char *const coin_image[] = {
    " yyyy ",
    "yywwyy",
    "ywyyoy",
    "ywyyoy",
    "yyooyy",
    " yyyy ",
};

int main(void)
{
    if (!iso_open("My game", 1280, 720))
        return 1;
    iso_world_natural(42);
    int x = 0, y = 0;
    iso_find_land(&x, &y);
    IsoEntity *hero = iso_spawn(iso_sprite_block(ISO_ORANGE), x + 0.5f, y + 0.5f);
    iso_follow(hero);

    IsoSprite coin = iso_sprite_text("y=ffd83c w=fff6b0 o=d89a20", 1, 6, coin_image);
    IsoSound pling = iso_tone(900, 1500, 0.15f);      // tone from 900 to 1500 Hz
    for (int i = 0; i < 10; i++) {
        int mx = x + (int)iso_random(-20, 20), my = y + (int)iso_random(-20, 20);
        iso_find_land(&mx, &my);
        IsoEntity *m = iso_spawn(coin, mx + 0.5f, my + 0.5f);
        m->kind = COIN;
    }

    while (iso_frame()) {
        iso_walk(hero, 5);
        if (iso_pressed(' '))
            iso_jump(hero, 1.6f);

        IsoEntity *m = iso_touch(hero, COIN);         // touched coin or NULL
        if (m) {
            iso_remove(m);
            iso_play(pling, 0.5f);
        }

        iso_each(e, COIN)                             // all coins hop
            iso_jump(e, 0.3f);

        int left = iso_count(COIN);
        if (left)
            iso_text(16, 16, 24, ISO_WHITE, "%d coins left", left);
        else
            iso_text(16, 16, 24, ISO_YELLOW, "Done!");
    }
    iso_close();
    return 0;
}
```

Text, rectangles and buttons only apply to the current frame. Call them again in every pass of the loop.

## 6. Controlling the character with the mouse

Instead of `iso_walk`, you can also make the character walk to where you click. Create the target before the loop:

```c
float target_x = hero->x, target_y = hero->y;
```

And in the loop, in place of `iso_walk`:

```c
IsoHit click;
if (iso_pressed(ISO_MOUSE_LEFT) && iso_pick(&click)) {
    target_x = click.x + 0.5f;
    target_y = click.y + 0.5f;
}
iso_go_to(hero, target_x, target_y, 5);
```

`iso_go_to` walks in a straight line and does not look for a way around obstacles.

## 7. Enemies

Enemies are entities that you give a movement of their own. This one walks towards the character as soon as it is closer than 8 blocks:

```c
iso_each(e, ENEMY) {
    if (iso_distance(e, hero) < 8)
        iso_go_to(e, hero->x, hero->y, 3);
    else
        e->vx = e->vy = 0;
    if (e->hit_wall)
        iso_jump(e, 1.5f);
}
```

## What next?

- [islands.c](../../examples/islands.c) is a complete game with animation, enemies, lives and restart. It makes a good template.
- [custom_world.c](../../examples/custom_world.c) shows how to generate your own worlds.
- All functions are in the [reference](reference.md).
