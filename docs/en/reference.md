# Reference

[Deutsch](../referenz.md) | **English**

Everything is in one file: [iso.h](../../include/iso.h).

**Contents:** [Basics](#basics) · [Game loop](#game-loop) · [Blocks](#blocks) · [World](#world) · [Sprites](#sprites) · [Entities](#entities) ·
[Camera and light](#camera-and-light) · [Input](#input) · [Text and interface](#text-and-interface) · [Sound](#sound) · [Limits](#limits)

## Basics

**World coordinates** count in blocks. On the screen, `x` runs to the lower right, `y` to the lower left and `z` upwards. The block (3, 4, 5) extends from 3 to 4, 4 to 5
and 5 to 6; its centre is therefore at (3.5, 4.5, 5.5).

**Screen coordinates** count in pixels from the top left corner.

**Colours:** `iso_rgb(r, g, b)` or `iso_rgba(r, g, b, a)` with values from 0 to 255. Predefined are `ISO_WHITE`, `ISO_BLACK`, `ISO_RED`, `ISO_GREEN`, `ISO_BLUE` and
`ISO_YELLOW`.

**Errors** are reported as text in the terminal, starting with `iso:`. If an image or sound is missing, for example, the game continues without it.

**Files** are searched first in the current folder, then next to the program. Save files are always relative to the current folder.

**Threads:** call all functions only from `main`. The exception is `iso_noise`.

## Game loop

| Function | Meaning |
|---|---|
| `bool iso_open(title, width, height)` | Opens the window. `false` if this fails. |
| `bool iso_frame()` | Shows the frame, reads input, moves entities. `false` = end the game. |
| `void iso_quit()` | The next `iso_frame()` returns `false`. |
| `void iso_close()` | Cleans up. Call it last. |
| `float iso_dt()` | Seconds since the last frame, at most 0.1 |
| `float iso_time()` | Seconds since the start of the game |
| `float iso_fps()` | Frames per second, smoothed |
| `int iso_width()`, `int iso_height()` | Size of the window in pixels |
| `void iso_fullscreen(on)` | Fullscreen on or off |
| `void iso_screenshot(path)` | Saves the current frame as PNG once it is finished |
| `float iso_random(from, to)` | Random number, `to` excluded |

Multiply your own movements and timers by `iso_dt()` so that the game runs at the same speed on every computer. For `vx`, `vy` and `vz` of entities, the engine does this
itself.

## Blocks

| Group | Names |
|---|---|
| Ground | `ISO_GRASS` `ISO_DIRT` `ISO_STONE` `ISO_SAND` `ISO_SNOW` `ISO_ICE` `ISO_FARMLAND` `ISO_FARMLAND_WET` |
| Water | `ISO_WATER` |
| Trees | `ISO_LOG` `ISO_LEAVES` `ISO_LEAVES_AUTUMN` `ISO_PINE` `ISO_PINE_SNOW` `ISO_CACTUS` |
| Plants | `ISO_TUFT` `ISO_FLOWER` `ISO_DEADBUSH` `ISO_WHEAT` |
| Other | `ISO_ORANGE` `ISO_STRIPED` `ISO_FRAME` (outline only) `ISO_AIR` (nothing) |

Entities can walk through plants, leaves and `ISO_FRAME`; in water they swim.

### Your own block types

`IsoBlock iso_block(IsoBlockDef def)` creates a new block type. This only works **before** you create the world. Fields you do not mention keep their default value.

```c
int images = iso_tiles("blocks.png");
IsoBlock ruby   = iso_block((IsoBlockDef){ .tile = images });
IsoBlock lava   = iso_block((IsoBlockDef){ .tile = images + 1, .liquid = true });
IsoBlock marble = iso_block((IsoBlockDef){ .tile = 5, .brightness = 1.7f });
```

| Field | Meaning |
|---|---|
| `tile` | number of the image |
| `tint` | colour the image is multiplied by |
| `brightness` | brightness up to 2, default 1 |
| `passable` | entities walk through it |
| `see_through` | the image has holes or is not a full cube |
| `liquid` | entities swim in it |

Set `see_through` whenever one can see past the block. Otherwise the engine leaves out the blocks behind it, which creates gaps.

`int iso_tiles(path)` loads block images from a PNG and returns the number of the first one, or -1 on errors. Each image is 16×16 pixels and shows a cube as in
[3Dblox.png](../../data/3Dblox.png). The built-in images have the numbers 0 to 23, counted from left to right and top to bottom.

## World

If you do not create a world, the engine uses `iso_world_natural(42)`. This happens at the latest on the first `iso_frame()`, or on the first access to the world, for
example with `iso_set` or `iso_spawn`.

A new world replaces the old one. Entities are kept; remove them with `iso_remove_all()`.

| Function | Meaning |
|---|---|
| `void iso_world_natural(seed)` | Endless landscape with islands, rivers, mountains and forests |
| `void iso_world_flat(height, block)` | Endless plain; its surface is at `z = height` |
| `void iso_world_empty()` | Empty environment without a landscape. You only see the colour of `iso_sky` and the blocks you place. |
| `void iso_world_custom(function, data)` | Your own generator, see below |
| `IsoBlock iso_get(x, y, z)` | Block at this place; `ISO_AIR` outside the world |
| `bool iso_set(x, y, z, block)` | Places a block. `false` if `z` is outside. |
| `void iso_fill(x0, y0, z0, x1, y1, z1, block)` | Fills a cuboid, both corners included |
| `bool iso_solid(x, y, z)` | Does this block stop entities? |
| `float iso_ground(x, y)` | Height at which one stands in this column. For trees this is the top of the trunk, for water the surface. |
| `void iso_find_land(&x, &y)` | Changes `x, y` to the nearest free, clearly visible place on land. Without a match they stay the same. |
| `bool iso_save(path)` | Saves the world with all changes, but without entities |
| `bool iso_load(path)` | Loads it again. If the file is damaged, the current world is kept. |
| `float iso_noise(seed, x, y)` | Smooth noise, about -1 to 1 |

The world is `ISO_HEIGHT` = 80 blocks high. In natural worlds, the top layer of water is at `z = ISO_SEA` = 18.

The engine loads and unloads chunks near the visible area by itself. `iso_get`, `iso_set` and collision nevertheless work everywhere, so you never have to worry about
loading.

### Your own generator

The function fills one column of the world. `column[0]` is at the very bottom, and everything is air initially:

```c
static void hills(int x, int y, IsoBlock column[ISO_HEIGHT], void *user)
{
    int height = 20 + (int)(8 * iso_noise(1, x / 40.0f, y / 40.0f));
    for (int z = 0; z < height; z++)
        column[z] = ISO_DIRT;
    column[height] = ISO_GRASS;
}
```

Then start the world with `iso_world_custom(hills, NULL)`.

The engine calls the function on several threads at the same time, and also several times for the same column. Therefore:

- The same `x, y` must always give the same result. Use `iso_noise`, not `rand` or `iso_random`.
- Do not change global variables.
- The data behind `user` must stay valid and unchanged as long as the game runs.
- Before `iso_load`, first call `iso_world_custom` with the same function.

## Sprites

| Function | Meaning |
|---|---|
| `IsoSprite iso_sprite(path)` | A PNG as a single frame |
| `IsoSprite iso_sprite_sheet(path, width, height)` | PNG with several frames of equal size |
| `IsoSprite iso_sprite_text(palette, frames, rows, pixels)` | Pixel art from text |
| `IsoSprite iso_sprite_block(block)` | Cube that looks like a block |

On errors, 0 is returned; this sprite is invisible. Load sprites once before the game loop, not in every frame.

A block is 16 pixels wide and 8 pixels high. A character 12 pixels high is therefore one and a half blocks tall.

For `iso_sprite_text`, the palette has the form `"r=ff0000 w=ffffff"`. Write several frames one below the other in the same array.

## Entities

No entities appear by themselves; you add all of them.

`IsoEntity *iso_spawn(sprite, x, y)` places an entity on the ground. The pointer stays valid until you remove the entity with `iso_remove`. Then set it to `NULL` or do
not use it any more.

### Fields

| Field | Default | Meaning |
|---|---|---|
| `x, y, z` | | centre of the feet |
| `vx, vy, vz` | 0 | speed in blocks per second |
| `radius`, `height` | from the sprite | size for collisions; `radius` is half the width |
| `kind` | 0 | your type, for example `ENEMY` |
| `hp`, `data` | 0 | free for you to use |
| `timer` | 0 | free for you to use, counts down to 0 by itself |
| `sprite`, `frame` | | image and frame |
| `scale`, `color`, `flip` | 1, white, off | size, tint, mirrored |
| `hidden`, `no_shadow` | off | invisible, without a shadow |
| `xray` | off | shows through when something is in front of it |
| `gravity` | 25 | gravity, 0 for flying |
| `bounce` | 0 | bounciness from 0 to 1 |
| `step` | 1 | height in blocks of steps it climbs without jumping |
| `ghost` | off | flies through blocks. Usually also set `gravity = 0`. |
| `on_ground` | | is standing or swimming (read only) |
| `hit_wall` | | ran into a wall in this frame (read only) |
| `in_liquid` | | is in water (read only) |

`vx` and `vy` persist until you change them. There is no friction. The field `priv` belongs to the engine.

`scale` only changes the image. Adjust `radius` and `height` yourself if necessary.

Entities collide with blocks but not with each other. Use `iso_touch` to find out whether they touch.

### Functions

| Function | Meaning |
|---|---|
| `void iso_remove(e)` | Removes an entity, even in the middle of `iso_each`. `NULL` is allowed. |
| `void iso_remove_all()` | Removes all |
| `int iso_count(kind)` | Number of a type |
| `iso_each(e, kind) { … }` | Loop over a type. `ISO_ANY` stands for all. |
| `IsoEntity *iso_next(after, kind)` | Basis of `iso_each`; `NULL` starts from the beginning |
| `void iso_walk(e, speed)` | Controls with WASD or the arrow keys |
| `bool iso_jump(e, height)` | Jumps this many blocks high. `false` in the air. |
| `void iso_go_to(e, x, y, speed)` | Walks straight to the target. Call it in every frame. |
| `void iso_animate(e, first, count, fps)` | Plays frames in a loop |
| `float iso_distance(a, b)` | Distance in blocks |
| `bool iso_overlap(a, b)` | Do the two touch? |
| `IsoEntity *iso_touch(e, kind)` | A touched entity of this type, or `NULL` |
| `IsoEntity *iso_nearest(e, kind, range)` | The nearest one within the range, or `NULL` |

You may call `iso_animate` in every frame with the same values; the animation then simply continues.

## Camera and light

As long as you do not move the camera yourself, it looks at land near (0, 0), and in worlds other than natural ones exactly at (0, 0).

| Function | Meaning |
|---|---|
| `void iso_follow(e)` | Smoothly follows an entity. `NULL` stops. |
| `void iso_camera(x, y, z)` | Looks at a point in the world |
| `void iso_camera_move(dx, dy)` | Moves by screen pixels |
| `void iso_zoom(zoom)` | 0.5, 1, 2, 3, 4, 5, 6 or 8; default 3 |
| `void iso_zoom_step(steps)` | Closer (+) or further away (-), works well with `iso_wheel()` |
| `float iso_get_zoom()` | Current zoom |
| `void iso_mouse_camera(button)` | Ready-made mouse control: dragging with this button moves, the mouse wheel zooms towards the pointer. Call it in every frame. During `iso_follow` it only zooms. |
| `void iso_light(color)` | Tints the world, for example dark blue for night |
| `void iso_sky(color)` | Background |

With very large windows, the engine limits how far you can zoom out.

## Input

| Function | Meaning |
|---|---|
| `bool iso_down(key)` | Is held |
| `bool iso_pressed(key)` | Was pressed in this frame |
| `bool iso_released(key)` | Was released in this frame |
| `float iso_mouse_x()`, `float iso_mouse_y()` | Mouse position |
| `float iso_mouse_dx()`, `float iso_mouse_dy()` | Mouse movement since the last frame |
| `int iso_wheel()` | Mouse wheel steps, positive upwards |
| `bool iso_pick(&hit)` | Block under the mouse. `false` if there is only sky. |
| `void iso_mouse_cell(z, &x, &y)` | Cell of level `z` whose top is under the mouse. Also works where there is no block yet. |

Keys are simple characters such as `'a'`, `'1'` or `' '`. In addition there are `ISO_LEFT` `ISO_RIGHT` `ISO_UP` `ISO_DOWN` `ISO_ENTER` `ISO_ESCAPE` `ISO_TAB`
`ISO_BACKSPACE` `ISO_SHIFT` `ISO_CTRL` `ISO_ALT`, `ISO_F1` to `ISO_F12`, and `ISO_MOUSE_LEFT`, `ISO_MOUSE_MIDDLE` and `ISO_MOUSE_RIGHT`.

`IsoHit` contains the block (`x, y, z, block`) and the free cell in front of the side that was hit (`nx, ny, nz`). This is where you place a new block.

## Text and interface

These functions apply to one frame. Call them in every pass. Whatever is drawn later is on top.

| Function | Meaning |
|---|---|
| `void iso_text(x, y, size, color, format, …)` | Text as with `printf`, also with umlauts and `\n` |
| `float iso_text_width(size, text)` | Width in pixels, for example for centring |
| `void iso_rect(x, y, width, height, color)` | Filled rectangle |
| `void iso_image(sprite, frame, x, y, size)` | Sprite on the screen |
| `bool iso_button(x, y, width, height, text)` | Button. `true` in the frame in which it is clicked. |
| `void iso_project(x, y, z, &sx, &sy)` | Screen position of a point in the world, for example for name tags |
| `void iso_mark(x, y, z, color)` | Frame around a block |

Text is sharpest at sizes 8, 16, 24 and so on.

Query buttons before the mouse clicks in the game. A click on a button then no longer triggers `iso_pressed(ISO_MOUSE_LEFT)`.

## Sound

| Function | Meaning |
|---|---|
| `IsoSound iso_sound(path)` | Loads a WAV file |
| `IsoSound iso_tone(from_hz, to_hz, seconds)` | Creates a retro sound |
| `void iso_play(sound, volume)` | Plays once, volume 0 to 1 |
| `void iso_music(sound, volume)` | Plays in an endless loop. `iso_music(0, 0)` stops. |

Like sprites, load sounds once before the game loop.

## Limits

| What | At most |
|---|---|
| Height of the world | 80 blocks |
| Block types | 254, including built-in ones |
| Block images | 256, 24 of them built in |
| Sprites | 1023, together on an area of 2048×2048 pixels |
| Sounds | 255, 16 of them at the same time |
| Text per call | 1023 bytes |

Entities compute with `float`. Further than about 100,000 blocks from the origin, their movements become imprecise.

Not included: pathfinding, networking, gamepads and saving entities.
