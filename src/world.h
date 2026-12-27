// Terrain generation and chunk meshing. Pure functions of (world, position):
// no shared state, so any thread can build any chunk without its neighbours.
#ifndef WORLD_H_
#define WORLD_H_

#include "iso.h"

enum {
    CHUNK = 16,           // blocks per chunk side
    PAD = CHUNK + 2,      // chunk plus a one block border, needed for culling
    MAX_INSTANCES = CHUNK * CHUNK * ISO_HEIGHT,
};

typedef struct {
    uint8_t tile, tint[3];               // tint: 128 = 1.0
    bool passable, see_through, liquid;
} BlockLook;

// All block types. Only changed while no world exists.
extern BlockLook world_blocks[256];

static inline bool block_opaque(uint8_t b) { return !world_blocks[b].see_through; }

typedef enum { WORLD_EMPTY, WORLD_FLAT, WORLD_NATURAL, WORLD_CUSTOM } WorldKind;

typedef struct {
    WorldKind kind;
    uint32_t seed;
    int flat_height;
    IsoBlock flat_block;
    IsoColumnFn fn;
    void *user;
} WorldDesc;

// One visible block, laid out exactly as the GPU reads it.
typedef struct {
    uint8_t x, y, z;      // position inside the chunk
    uint8_t tile;         // index into the tile sheet
    uint8_t tint[4];      // colour multiplier, 128 = 1.0
} Instance;

typedef struct {
    // [x + 1][y + 1][z]; includes the one block border
    uint8_t block[PAD][PAD][ISO_HEIGHT];
    uint8_t top[PAD][PAD];        // z of the highest non-air block
    uint8_t depth[PAD][PAD];      // how deep the topmost liquid is, 0 if none
    uint8_t grass_tint[PAD][PAD][3];
} ChunkBlocks;

float world_noise(uint32_t seed, double x, double y);
int   world_height(uint32_t seed, int x, int y);
void  world_generate(const WorldDesc *w, int cx, int cy, ChunkBlocks *out);
// Recomputes top and depth of column block[i][j] after it was changed.
void  world_refresh_column(ChunkBlocks *c, int i, int j);

// Writes the visible blocks in back-to-front order and returns their count.
// `out` needs room for MAX_INSTANCES.
int   world_mesh(const WorldDesc *w, int cx, int cy, const ChunkBlocks *c, Instance *out);

#endif
