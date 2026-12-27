#include "map.h"

#include <SDL3/SDL.h>
#include <stdlib.h>
#include <string.h>

enum { CACHE = 32, SAME = 255 };          // SAME: cell not changed

typedef struct {
    int cx, cy;
    uint8_t block[CHUNK][CHUNK][ISO_HEIGHT];
} Edits;

// Hash table of changed chunks, open addressing, capacity is a power of two.
typedef struct { Edits **slot; int cap, count; } EditTable;

typedef struct { int cx, cy; bool valid; ChunkBlocks blocks; } Cached;

static SDL_RWLock *lock;                  // guards world and edits
static WorldDesc world;
static EditTable edits;
static Cached *cache[CACHE * CACHE];       // main thread only

static void *must(void *p)
{
    if (!p) {
        SDL_Log("iso: out of memory");
        abort();
    }
    return p;
}

static int find(const EditTable *t, int cx, int cy)
{
    uint32_t h = (uint32_t)cx * 0x9E3779B1u ^ (uint32_t)cy * 0x85EBCA77u;
    int i = (int)((h ^ h >> 15) & (uint32_t)(t->cap - 1));
    while (t->slot[i] && (t->slot[i]->cx != cx || t->slot[i]->cy != cy))
        i = (i + 1) & (t->cap - 1);
    return i;
}

static Edits *lookup(const EditTable *t, int cx, int cy)
{
    return t->count ? t->slot[find(t, cx, cy)] : NULL;
}

static Edits *obtain(EditTable *t, int cx, int cy)
{
    Edits *e = lookup(t, cx, cy);
    if (e)
        return e;
    if (t->count * 2 >= t->cap) {
        EditTable bigger = { .cap = t->cap ? t->cap * 2 : 64, .count = t->count };
        bigger.slot = must(SDL_calloc((size_t)bigger.cap, sizeof *bigger.slot));
        for (int i = 0; i < t->cap; i++)
            if (t->slot[i])
                bigger.slot[find(&bigger, t->slot[i]->cx, t->slot[i]->cy)] = t->slot[i];
        SDL_free(t->slot);
        *t = bigger;
    }
    e = must(SDL_malloc(sizeof *e));
    e->cx = cx;
    e->cy = cy;
    memset(e->block, SAME, sizeof e->block);
    t->slot[find(t, cx, cy)] = e;
    t->count++;
    return e;
}

static void clear(EditTable *t)
{
    for (int i = 0; i < t->cap; i++)
        SDL_free(t->slot[i]);
    SDL_free(t->slot);
    *t = (EditTable){0};
}

static void replace(const WorldDesc *w, EditTable t)
{
    SDL_LockRWLockForWriting(lock);
    world = *w;
    clear(&edits);
    edits = t;
    SDL_UnlockRWLock(lock);
    for (int i = 0; i < CACHE * CACHE; i++)
        if (cache[i])
            cache[i]->valid = false;
}

bool map_init(void) { return (lock = SDL_CreateRWLock()) != NULL; }

void map_quit(void)
{
    if (!lock)
        return;
    replace(&(WorldDesc){0}, (EditTable){0});
    for (int i = 0; i < CACHE * CACHE; i++) {
        SDL_free(cache[i]);
        cache[i] = NULL;
    }
    SDL_DestroyRWLock(lock);
    lock = NULL;
}

void map_reset(const WorldDesc *w) { replace(w, (EditTable){0}); }
const WorldDesc *map_world(void) { return &world; }

WorldDesc map_build(int cx, int cy, ChunkBlocks *out)
{
    SDL_LockRWLockForReading(lock);
    WorldDesc w = world;
    SDL_UnlockRWLock(lock);
    world_generate(&w, cx, cy, out);

    SDL_LockRWLockForReading(lock);
    for (int dx = -1; dx <= 1; dx++)
        for (int dy = -1; dy <= 1; dy++) {
            const Edits *e = lookup(&edits, cx + dx, cy + dy);
            if (!e)
                continue;
            // The part of that chunk which lies inside our padded area.
            int x0 = dx < 0 ? CHUNK - 1 : 0, x1 = dx > 0 ? 0 : CHUNK - 1;
            int y0 = dy < 0 ? CHUNK - 1 : 0, y1 = dy > 0 ? 0 : CHUNK - 1;
            for (int x = x0; x <= x1; x++)
                for (int y = y0; y <= y1; y++) {
                    int i = x + dx * CHUNK + 1, j = y + dy * CHUNK + 1;
                    for (int z = 0; z < ISO_HEIGHT; z++)
                        if (e->block[x][y][z] != SAME)
                            out->block[i][j][z] = e->block[x][y][z];
                    world_refresh_column(out, i, j);
                }
        }
    SDL_UnlockRWLock(lock);
    return w;
}

static Cached **cached(int cx, int cy) { return &cache[(cy & (CACHE - 1)) * CACHE + (cx & (CACHE - 1))]; }

const ChunkBlocks *map_chunk(int cx, int cy)
{
    Cached **c = cached(cx, cy);
    if (!*c)
        *c = must(SDL_calloc(1, sizeof **c));
    if (!(*c)->valid || (*c)->cx != cx || (*c)->cy != cy) {
        (*c)->cx = cx;
        (*c)->cy = cy;
        (*c)->valid = true;
        map_build(cx, cy, &(*c)->blocks);
    }
    return &(*c)->blocks;
}

IsoBlock map_get(int x, int y, int z)
{
    if (z < 0 || z >= ISO_HEIGHT)
        return ISO_AIR;
    return map_chunk(chunk_of(x), chunk_of(y))->block[(x & 15) + 1][(y & 15) + 1][z];
}

bool map_set(int x, int y, int z, IsoBlock b, void (*touched)(int cx, int cy))
{
    if (z < 0 || z >= ISO_HEIGHT || b == SAME)
        return false;
    if (map_get(x, y, z) == b)
        return true;
    int cx = chunk_of(x), cy = chunk_of(y), lx = x & 15, ly = y & 15;
    SDL_LockRWLockForWriting(lock);
    obtain(&edits, cx, cy)->block[lx][ly][z] = b;
    SDL_UnlockRWLock(lock);

    // Blocks at the edge also belong to the border of the chunks next to them.
    for (int dx = -(lx == 0); dx <= (lx == CHUNK - 1); dx++)
        for (int dy = -(ly == 0); dy <= (ly == CHUNK - 1); dy++) {
            Cached *c = *cached(cx + dx, cy + dy);
            if (c && c->valid && c->cx == cx + dx && c->cy == cy + dy) {
                int i = lx - dx * CHUNK + 1, j = ly - dy * CHUNK + 1;
                c->blocks.block[i][j][z] = b;
                world_refresh_column(&c->blocks, i, j);
            }
            if (touched)
                touched(cx + dx, cy + dy);
        }
    return true;
}

// ---------------------------------------------------------- save files
//
// Little endian: "ISO1", kind, flat block, flat height, 0, seed (u32),
// chunk count (u32); then per chunk cx, cy (s32), cell count (u32) and per
// cell its index x * 16 * 80 + y * 80 + z (u16) and the block (u8).

bool map_save(const char *path)
{
    // Write to a second file first so a crash cannot ruin the old save.
    char *tmp = NULL;
    SDL_asprintf(&tmp, "%s.tmp", path);
    SDL_IOStream *f = tmp ? SDL_IOFromFile(tmp, "wb") : NULL;
    if (!f) {
        SDL_free(tmp);
        return false;
    }
    bool ok = SDL_WriteIO(f, "ISO1", 4) == 4
        && SDL_WriteU8(f, (Uint8)world.kind) && SDL_WriteU8(f, world.flat_block)
        && SDL_WriteU8(f, (Uint8)world.flat_height) && SDL_WriteU8(f, 0)
        && SDL_WriteU32LE(f, world.seed) && SDL_WriteU32LE(f, (Uint32)edits.count);
    for (int i = 0; ok && i < edits.cap; i++) {
        const Edits *e = edits.slot[i];
        if (!e)
            continue;
        const uint8_t *b = &e->block[0][0][0];
        Uint32 n = 0;
        for (int k = 0; k < (int)sizeof e->block; k++)
            n += b[k] != SAME;
        ok = SDL_WriteS32LE(f, e->cx) && SDL_WriteS32LE(f, e->cy) && SDL_WriteU32LE(f, n);
        for (int k = 0; ok && k < (int)sizeof e->block; k++)
            if (b[k] != SAME)
                ok = SDL_WriteU16LE(f, (Uint16)k) && SDL_WriteU8(f, b[k]);
    }
    ok = SDL_CloseIO(f) && ok;
    ok = ok && SDL_RenamePath(tmp, path);
    if (!ok)
        SDL_RemovePath(tmp);
    SDL_free(tmp);
    return ok;
}

bool map_load(const char *path)
{
    SDL_IOStream *f = SDL_IOFromFile(path, "rb");
    if (!f)
        return false;
    char magic[4];
    Uint8 kind, block, height, zero;
    Uint32 seed, chunks;
    bool ok = SDL_ReadIO(f, magic, 4) == 4 && !memcmp(magic, "ISO1", 4)
        && SDL_ReadU8(f, &kind) && SDL_ReadU8(f, &block) && SDL_ReadU8(f, &height)
        && SDL_ReadU8(f, &zero) && SDL_ReadU32LE(f, &seed) && SDL_ReadU32LE(f, &chunks)
        && kind <= WORLD_CUSTOM && height <= ISO_HEIGHT;
    if (!ok)
        SDL_SetError("%s is not a saved world", path);
    if (ok && kind == WORLD_CUSTOM && world.kind != WORLD_CUSTOM)
        ok = SDL_SetError("call iso_world_custom() before loading %s", path);

    EditTable t = {0};
    for (Uint32 i = 0; ok && i < chunks; i++) {
        Sint32 cx, cy;
        Uint32 n;
        ok = SDL_ReadS32LE(f, &cx) && SDL_ReadS32LE(f, &cy) && SDL_ReadU32LE(f, &n)
            && n <= sizeof t.slot[0]->block;
        if (!ok)
            break;
        Edits *e = obtain(&t, cx, cy);
        for (Uint32 k = 0; ok && k < n; k++) {
            Uint16 at;
            Uint8 b;
            ok = SDL_ReadU16LE(f, &at) && SDL_ReadU8(f, &b) && at < sizeof e->block;
            if (ok)
                (&e->block[0][0][0])[at] = b;
        }
        if (!ok)
            SDL_SetError("%s is damaged", path);
    }
    SDL_CloseIO(f);
    if (!ok) {
        clear(&t);
        return false;
    }
    WorldDesc w = { .kind = (WorldKind)kind, .seed = seed, .flat_height = height, .flat_block = block };
    if (kind == WORLD_CUSTOM) {
        w.fn = world.fn;
        w.user = world.user;
    }
    replace(&w, t);
    return true;
}
