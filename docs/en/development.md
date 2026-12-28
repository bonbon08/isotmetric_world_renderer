# Development

[Deutsch](../entwicklung.md) | **English**

For everyone who works on the engine itself or includes it elsewhere.

## Structure

| File | Task |
|---|---|
| [iso.h](../../include/iso.h) | the entire public interface |
| [iso.c](../../src/iso.c) | window, game loop, camera, input, world functions |
| [entity.c](../../src/entity.c) | movement, collision, search |
| [draw.c](../../src/draw.c) | sprites, shadows, text, interface |
| [audio.c](../../src/audio.c) | sounds and music |
| [map.c](../../src/map.c) | current world with changes, save files |
| [world.c](../../src/world.c) | generate terrain, select visible blocks |
| [stream.c](../../src/stream.c) | load chunks on worker threads |
| [render.c](../../src/render.c) | OpenGL |

`src/tiles_png.h` contains `data/3Dblox.png` as C data so that games do not have to ship the file. If you change the image, generate the data again with
`xxd -i 3Dblox.png` and keep the name `tiles_png`.

## Important ideas

**Chunks** are 16×16 columns in size. A worker generates each chunk with a border of one block. It thus knows the neighbouring blocks without waiting for other chunks.
This only works because every generator always returns the same result for the same place.

**Changes** are kept in `map.c`, separate from the generated terrain, and only they are saved. The main thread rebuilds changed chunks immediately so that changes are
visible without delay.

**Visibility:** a block (x, y, z) is drawn at (8(x − y), 4(x + y) − 8z). It is left out if the block at (x+1, y+1, z+1) covers it exactly or if all three visible sides
are built over.

**Depth** is x + y + z. The shader computes it for every pixel of the cube surface. Only this hides characters correctly while they are standing between two blocks. The
block images overlap by one row of pixels; this row gets the depth of the underside of the block.

**Threads:** the workers only use `map_build`, `world_mesh` and their job list. OpenGL and the chunk table belong to the main thread.

## Tests

```sh
make check
```

- `test_world` checks for several seeds that chunks fit together seamlessly and that leaving out hidden blocks does not change a single pixel.
- `test_engine` runs through the public functions: blocks, saving, collision, entities, custom worlds.

With sanitizers in a separate folder:

```sh
make check B=build/asan CFLAGS="-O1 -g -fsanitize=address,undefined"
```

If the leak test reports findings in `libwayland-client`, `libdecor` or Mesa, they do not come from the engine. `ASAN_OPTIONS=detect_leaks=0` turns it off.

## Running without a window

Every game understands these environment variables:

| Variable | Effect |
|---|---|
| `ISO_FRAMES=n` | computes `n` frames without a window, at a fixed 60 per second, and exits |
| `ISO_SCREENSHOT=file.png` | saves the last frame while doing so |
| `ISO_BENCH=1` | measures the time per frame while doing so and does not wait for missing chunks |

```sh
ISO_FRAMES=60 ISO_SCREENSHOT=image.png ./build/hello
ISO_FRAMES=500 ISO_BENCH=1 ./build/viewer 1 0 0 1     # seed, x, y, zoom
```

A graphics environment with OpenGL is still required.

## Including it in another project

`make` creates `build/libiso.a`. Copy it together with `include/iso.h`:

```sh
cc game.c -Iinclude libiso.a $(pkg-config --cflags --libs sdl3 gl) -lm -o game
```

It is normally built with `-march=native`, i.e. tuned to your processor. To pass it on to others, rebuild with:

```sh
make clean && make CFLAGS=-O2
```
