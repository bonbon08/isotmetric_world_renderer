// The current world: generated terrain plus the changes made by the game.
#ifndef MAP_H_
#define MAP_H_

#include "world.h"

static inline int chunk_of(int v) { return v >> 4; }

bool map_init(void);
void map_quit(void);
void map_reset(const WorldDesc *w);       // forgets all changes
const WorldDesc *map_world(void);         // main thread only

// Terrain with all changes applied; returns the world it was built from.
// Safe to call from any thread.
WorldDesc map_build(int cx, int cy, ChunkBlocks *out);
// The same from a cache, main thread only. Valid until the next call.
const ChunkBlocks *map_chunk(int cx, int cy);

IsoBlock map_get(int x, int y, int z);
// Calls `touched` for every chunk whose picture may change.
bool map_set(int x, int y, int z, IsoBlock b, void (*touched)(int cx, int cy));

bool map_save(const char *path);
// Fails without changing anything if the file is damaged.
bool map_load(const char *path);

#endif
