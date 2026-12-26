// Procedural terrain and chunk meshing. Pure functions of (seed, position):
// no shared state, so any thread can build any chunk without its neighbours.
#ifndef WORLD_H_
#define WORLD_H_

#include <stdbool.h>
#include <stdint.h>

enum {
    CHUNK = 16,           // blocks per chunk side
    PAD = CHUNK + 2,      // chunk plus a one block border, needed for culling
    WORLD_H = 80,         // blocks per column
    SEA = 18,             // z of the water surface
    MAX_INSTANCES = CHUNK * CHUNK * WORLD_H,
};

typedef enum {
    B_AIR, B_GRASS, B_DIRT, B_STONE, B_SAND, B_SNOW, B_WATER, B_ICE,
    B_LOG, B_LEAVES, B_LEAVES_AUTUMN, B_PINE, B_PINE_SNOW, B_CACTUS,
    B_TUFT, B_FLOWER, B_DEADBUSH,
    B_COUNT
} Block;

// One visible block, laid out exactly as the GPU reads it.
typedef struct {
    uint8_t x, y, z;      // position inside the chunk
    uint8_t tile;         // index into the tile sheet
    uint8_t tint[4];      // colour multiplier, 128 = 1.0
} Instance;

typedef struct {
    // [x + 1][y + 1][z]; includes the one block border
    uint8_t block[PAD][PAD][WORLD_H];
    uint8_t top[PAD][PAD];        // z of the highest non-air block
    uint8_t depth[PAD][PAD];      // water depth, 0 on land
    uint8_t grass_tint[PAD][PAD][3];
} ChunkBlocks;

bool block_opaque(uint8_t b);
int  world_height(uint32_t seed, int x, int y);
void world_find_spawn(uint32_t seed, int *x, int *y);
void world_generate(uint32_t seed, int cx, int cy, ChunkBlocks *out);

// Writes the visible blocks in back-to-front order and returns their count.
// `out` needs room for MAX_INSTANCES.
int  world_mesh(uint32_t seed, int cx, int cy, const ChunkBlocks *c, Instance *out);

#endif
