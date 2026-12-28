# iso: a small game engine for isometric block worlds in C

[Deutsch](README.md) | **English**

![The default: a generated landscape of tiles](docs/bilder/landschaft.png)

Out of the box the engine only shows isometric tiles: an endless generated landscape without characters.
This is all it takes:

```c
#include "iso.h"

int main(void)
{
    iso_open("My Game", 1280, 720);
    while (iso_frame())
        iso_mouse_camera(ISO_MOUSE_LEFT);        // drag and zoom
    iso_close();
}
```

You add everything else yourself:

| You want | Call |
|---|---|
| an empty environment instead of the landscape | `iso_world_empty()` |
| a different landscape | `iso_world_natural(seed)` |
| to place tiles | `iso_set(x, y, z, ISO_GRASS)` |
| mouse control | `iso_mouse_camera`, `iso_pick`, `iso_mouse_cell` |
| a character | `iso_spawn(sprite, x, y)` |

**What is included**

- Endless naturally generated worlds, empty or flat worlds, custom generators
- Placing and removing blocks, custom block types, saving and loading
- Optional characters with gravity, collision, jumping, swimming and animation
- Sprites from PNG files or written directly in the code as pixel text
- Keyboard, mouse, ready-made mouse camera, picking the block under the mouse
- Text, images and buttons, sound effects and music (WAV)

## Getting started

You need a C11 compiler, `make`, `pkg-config`, SDL3 3.4 or newer and OpenGL 3.3. The engine is tested on Linux.

```sh
make                        # build the engine and all examples
make run                    # just the landscape, move it with the mouse
make run GAME=blank         # empty environment, place tiles with the mouse
make run GAME=islands       # a finished game
```

For your own game, create `examples/mygame.c` and start it with `make run GAME=mygame`. Nothing else is needed.

## Examples

![The example game "Islands"](docs/bilder/islands.png)

| File | Shows |
|---|---|
| [hello.c](examples/hello.c) | the default: only tiles, moved with the mouse |
| [blank.c](examples/blank.c) | empty environment, placing tiles with the mouse |
| [figure.c](examples/figure.c) | adding and controlling your own character |
| [islands.c](examples/islands.c) | a finished game: coins, enemies, lives, restart |
| [builder.c](examples/builder.c) | building with blocks, a custom block type, saving and loading |
| [custom_world.c](examples/custom_world.c) | custom world generator, day and night |
| [viewer.c](examples/viewer.c) | flying freely over the world |

## Documentation

The detailed documents are in German:

- [Guide](docs/anleitung.md): step by step to your first game
- [Reference](docs/referenz.md): all functions
- [Development](docs/entwicklung.md): engine structure, tests, profiling
