// Checks the two properties the renderer relies on:
//  1. chunks generated independently agree on their shared border
//  2. culling hidden blocks never changes a single pixel
// Usage: test_world SEED...; seeds are independent, so they can run in parallel.
#include "world.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { W = 2 * CHUNK * 8 + 32, H = CHUNK * 8 + ISO_HEIGHT * 8 + 32 };
static int32_t full[H][W], culled[H][W];

static const char *mask[16] = {
    "......####......", "....########....", "..############..", "################",
    "################", "################", "################", "################",
    "################", "################", "################", "################",
    "################", "..############..", "....########....", "......####......",
};

static void draw(int32_t img[H][W], int x, int y, int z, bool opaque)
{
    int sx = W / 2 - 8 + 8 * (x - y), sy = 8 * ISO_HEIGHT + 4 * (x + y) - 8 * z;
    for (int j = 0; j < 16; j++)
        for (int i = 0; i < 16; i++)
            if (mask[j][i] == '#' && (opaque || (i ^ j) & 1))
                img[sy + j][sx + i] = 1 + x + PAD * (y + PAD * z);
}

int main(int argc, char **argv)
{
    static ChunkBlocks a, b;
    Instance *inst = malloc(MAX_INSTANCES * sizeof *inst);
    long total = 0, solid = 0;
    int chunks = 0;

    for (int s = 1; s < argc; s++) {
        uint32_t seed = (uint32_t)strtoul(argv[s], NULL, 10);
        WorldDesc w = { .kind = WORLD_NATURAL, .seed = seed };
        for (int cx = -12; cx < 12; cx++)
            for (int cy = -12; cy < 12; cy++) {
                world_generate(&w, cx, cy, &a);
                for (int axis = 0; axis < 2; axis++) {
                    world_generate(&w, cx + !axis, cy + axis, &b);
                    for (int i = 0; i < PAD; i++)
                        for (int k = 0; k < 2; k++) {
                            const uint8_t *p = axis ? a.block[i][CHUNK + k] : a.block[CHUNK + k][i];
                            const uint8_t *q = axis ? b.block[i][k] : b.block[k][i];
                            if (memcmp(p, q, ISO_HEIGHT)) {
                                printf("FAIL seam: seed %u chunk %d,%d axis %d\n", seed, cx, cy, axis);
                                return 1;
                            }
                        }
                }

                // Dig holes and float blocks, as games do.
                for (int k = 0; k < 400; k++) {
                    int i = rand() % PAD, j = rand() % PAD, z = rand() % 50;
                    a.block[i][j][z] = rand() % 4 ? ISO_AIR : ISO_STONE;
                    world_refresh_column(&a, i, j);
                }

                int n = world_mesh(&w, cx, cy, &a, inst);
                memset(full, 0, sizeof full);
                memset(culled, 0, sizeof culled);
                // The border in front may hide blocks, so both images get it.
                for (int x = 0; x <= CHUNK; x++)
                    for (int y = 0; y <= CHUNK; y++)
                        for (int z = 0; z < ISO_HEIGHT; z++) {
                            uint8_t t = a.block[x + 1][y + 1][z];
                            if (t == ISO_AIR)
                                continue;
                            draw(full, x, y, z, block_opaque(t));
                            solid += x < CHUNK && y < CHUNK;
                        }
                int k = 0;
                for (int x = 0; x <= CHUNK; x++)
                    for (int y = 0; y <= CHUNK; y++) {
                        if (x == CHUNK || y == CHUNK) {
                            for (int z = 0; z < ISO_HEIGHT; z++)
                                if (a.block[x + 1][y + 1][z])
                                    draw(culled, x, y, z, block_opaque(a.block[x + 1][y + 1][z]));
                            continue;
                        }
                        for (; k < n && inst[k].x == x && inst[k].y == y; k++)
                            draw(culled, x, y, inst[k].z, block_opaque(a.block[x + 1][y + 1][inst[k].z]));
                    }
                if (k != n || memcmp(full, culled, sizeof full)) {
                    printf("FAIL culling: seed %u chunk %d,%d\n", seed, cx, cy);
                    return 1;
                }
                total += n;
                chunks++;
            }
    }
    if (!chunks) {
        puts("usage: test_world SEED...");
        return 2;
    }
    printf("ok: %d chunks, %ld blocks, %ld drawn (%.1f%%), %ld per chunk\n",
           chunks, solid, total, 100.0 * (double)total / (double)solid, total / chunks);
    free(inst);
    return 0;
}
