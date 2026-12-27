#include "world.h"

#include <math.h>
#include <string.h>

// ---------------------------------------------------------------- blocks

BlockLook world_blocks[256] = {
    [ISO_AIR]             = { .see_through = true, .passable = true },
    [ISO_GRASS]          = {  1, {128, 128, 128} },
    [ISO_DIRT]           = { 10, {128, 128, 128} },
    [ISO_STONE]          = {  5, {128, 128, 128} },
    [ISO_SAND]           = {  5, {222, 204, 150} },
    [ISO_SNOW]           = {  5, {232, 246, 245} },
    [ISO_WATER]          = { 11, {128, 128, 128}, .liquid = true, .passable = true },
    [ISO_ICE]            = {  5, {165, 215, 240} },
    [ISO_LOG]            = {  4, {128, 128, 128} },
    [ISO_LEAVES]         = {  6, { 90, 112, 100}, .see_through = true, .passable = true },
    [ISO_LEAVES_AUTUMN]  = {  6, {200, 100,  70}, .see_through = true, .passable = true },
    [ISO_PINE]           = {  6, { 55,  88, 120}, .see_through = true, .passable = true },
    [ISO_PINE_SNOW]      = {  6, {150, 135, 250}, .see_through = true, .passable = true },
    [ISO_CACTUS]         = {  5, { 95, 180,  85} },
    [ISO_TUFT]           = { 17, { 50,  95, 100}, .see_through = true, .passable = true },
    [ISO_FLOWER]         = { 18, {128,  60, 250}, .see_through = true, .passable = true },
    [ISO_DEADBUSH]       = { 19, { 80,  60,  90}, .see_through = true, .passable = true },
    [ISO_FARMLAND]       = {  9, {128, 128, 128} },
    [ISO_FARMLAND_WET]   = { 10, {128, 128, 128} },
    [ISO_ORANGE]         = { 16, {128, 128, 128} },
    [ISO_STRIPED]        = { 12, {128, 128, 128} },
    [ISO_WHEAT]          = { 20, {128, 128, 128}, .see_through = true, .passable = true },
    [ISO_FRAME]          = {  8, {128, 128, 128}, .see_through = true, .passable = true },
};

// ---------------------------------------------------------------- noise

static inline uint32_t hash2(uint32_t seed, int32_t x, int32_t y)
{
    uint32_t h = seed ^ (uint32_t)x * 0x9E3779B1u ^ (uint32_t)y * 0x85EBCA77u;
    h = (h ^ h >> 15) * 0x2C1B3C6Du;
    h = (h ^ h >> 12) * 0x297A2D39u;
    return h ^ h >> 15;
}

static inline float hash01(uint32_t seed, int x, int y)
{
    return (float)(hash2(seed, x, y) >> 8) * (1.0f / 16777216.0f);
}

static inline float grad(uint32_t h, float x, float y)
{
    static const float g[16][2] = {
        { 1.000f, 0.000f}, { 0.924f, 0.383f}, { 0.707f, 0.707f}, { 0.383f, 0.924f},
        { 0.000f, 1.000f}, {-0.383f, 0.924f}, {-0.707f, 0.707f}, {-0.924f, 0.383f},
        {-1.000f, 0.000f}, {-0.924f,-0.383f}, {-0.707f,-0.707f}, {-0.383f,-0.924f},
        { 0.000f,-1.000f}, { 0.383f,-0.924f}, { 0.707f,-0.707f}, { 0.924f,-0.383f},
    };
    return g[h >> 28][0] * x + g[h >> 28][1] * y;
}

// Gradient noise, roughly -1..1.
float world_noise(uint32_t seed, double x, double y)
{
    double fx = floor(x), fy = floor(y);
    int ix = (int)fx, iy = (int)fy;
    float dx = (float)(x - fx), dy = (float)(y - fy);
    float u = dx * dx * dx * (dx * (dx * 6 - 15) + 10);
    float v = dy * dy * dy * (dy * (dy * 6 - 15) + 10);
    float a = grad(hash2(seed, ix, iy), dx, dy);
    float b = grad(hash2(seed, ix + 1, iy), dx - 1, dy);
    float c = grad(hash2(seed, ix, iy + 1), dx, dy - 1);
    float d = grad(hash2(seed, ix + 1, iy + 1), dx - 1, dy - 1);
    float ab = a + (b - a) * u, cd = c + (d - c) * u;
    return (ab + (cd - ab) * v) * 1.5f;
}

static float fbm(uint32_t seed, double x, double y, int octaves)
{
    float sum = 0, amp = 0.5f;
    for (int i = 0; i < octaves; i++) {
        sum += amp * world_noise(seed + (uint32_t)i * 1013u, x, y);
        x = x * 2.03 + 17.3;
        y = y * 2.03 - 9.1;
        amp *= 0.5f;
    }
    return sum;
}

static float ridged(uint32_t seed, double x, double y, int octaves)
{
    float sum = 0, amp = 0.55f;
    for (int i = 0; i < octaves; i++) {
        float n = 1 - fabsf(world_noise(seed + (uint32_t)i * 7919u, x, y));
        sum += amp * n * n;
        x = x * 2.07 + 5.7;
        y = y * 2.07 + 3.3;
        amp *= 0.45f;
    }
    return sum;
}

static inline float smooth(float lo, float hi, float x)
{
    float t = (x - lo) / (hi - lo);
    t = t < 0 ? 0 : t > 1 ? 1 : t;
    return t * t * (3 - 2 * t);
}

static inline float clampf(float x, float lo, float hi)
{
    return x < lo ? lo : x > hi ? hi : x;
}

// -------------------------------------------------------------- terrain

int world_height(uint32_t seed, int xi, int yi)
{
    double x = xi, y = yi;

    // Warp the coordinates so coastlines and ridges meander.
    double wx = x + 22 * world_noise(seed + 1, x / 130, y / 130);
    double wy = y + 22 * world_noise(seed + 2, x / 130, y / 130);

    float land = fbm(seed + 10, wx / 420, wy / 420, 4) + 0.10f;
    float h = ISO_SEA + 2 + 34 * land;
    if (land > 0)   // flatten lowlands so there is room for plains
        h = ISO_SEA + 2 + 34 * land * smooth(-0.1f, 0.45f, land);

    float inland = smooth(0.02f, 0.25f, land);
    h += 5.5f * inland * (fbm(seed + 20, x / 70, y / 70, 3) + 0.25f);

    float range = smooth(0.0f, 0.35f, world_noise(seed + 30, wx / 380, wy / 380));
    if (range > 0 && inland > 0) {
        float r = ridged(seed + 40, wx / 150, wy / 150, 4);
        h += 46 * range * inland * smooth(0.45f, 1.0f, r);
    }

    // Rivers follow the zero line of a noise field and fade out in mountains.
    float river = fabsf(world_noise(seed + 50, wx / 260, wy / 260));
    float carve = 1 - smooth(0.015f, 0.10f, river);
    if (carve > 0 && h > ISO_SEA - 3)
        h += (ISO_SEA - 3 - h) * carve * (1 - smooth(ISO_SEA + 14, ISO_SEA + 28, h));

    return (int)clampf(h, 2, ISO_HEIGHT - 12);
}

// Trees can reach REACH blocks sideways, and picking a surface looks at the
// direct neighbours, so columns are sampled a bit beyond the padded chunk.
enum { REACH = 2, COLS = PAD + 2 * REACH + 2, COL0 = -(1 + REACH + 1) };

static bool in_pad(int x, int y) { return x >= -1 && x <= CHUNK && y >= -1 && y <= CHUNK; }

static void put(ChunkBlocks *c, int x, int y, int z, IsoBlock b)
{
    if (!in_pad(x, y) || z < 0 || z >= ISO_HEIGHT)
        return;
    uint8_t *cell = &c->block[x + 1][y + 1][z];
    if (*cell != ISO_AIR && b != ISO_LOG)
        return;
    *cell = b;
    if (z > c->top[x + 1][y + 1])
        c->top[x + 1][y + 1] = (uint8_t)z;
}

static void leaf_disc(ChunkBlocks *c, int x, int y, int z, int r, bool corners, IsoBlock b)
{
    for (int dx = -r; dx <= r; dx++)
        for (int dy = -r; dy <= r; dy++)
            if (corners || dx * dx + dy * dy < 2 * r * r)
                put(c, x + dx, y + dy, z, b);
}

static void broadleaf(ChunkBlocks *c, int x, int y, int z, uint32_t h, IsoBlock leaves)
{
    int trunk = 3 + (int)(h % 3);
    for (int i = 0; i < trunk; i++)
        put(c, x, y, z + i, ISO_LOG);
    z += trunk;
    leaf_disc(c, x, y, z - 1, h >> 8 & 1 ? 2 : 1, false, leaves);
    leaf_disc(c, x, y, z, 1, true, leaves);
    leaf_disc(c, x, y, z + 1, 1, false, leaves);
}

static void pine(ChunkBlocks *c, int x, int y, int z, uint32_t h, IsoBlock leaves)
{
    int trunk = 5 + (int)(h % 3);
    for (int i = 0; i < trunk; i++)
        put(c, x, y, z + i, ISO_LOG);
    for (int i = 2; i < trunk; i++)
        leaf_disc(c, x, y, z + i, (trunk - i) % 2 ? 1 : (i < 4 ? 2 : 1), false, leaves);
    put(c, x, y, z + trunk, leaves);
    put(c, x, y, z + trunk + 1, leaves);
}

static void generate_natural(uint32_t seed, int cx, int cy, ChunkBlocks *c)
{
    int ox = cx * CHUNK + COL0, oy = cy * CHUNK + COL0;
    uint8_t hmap[COLS][COLS];
    struct { float temp, wet; uint8_t top, below; } surf[COLS][COLS];

    memset(c, 0, sizeof *c);
    for (int i = 0; i < COLS; i++)
        for (int j = 0; j < COLS; j++)
            hmap[i][j] = (uint8_t)world_height(seed, ox + i, oy + j);

    for (int i = 1; i < COLS - 1; i++)
        for (int j = 1; j < COLS - 1; j++) {
            int wx = ox + i, wy = oy + j;     // world position
            int x = COL0 + i, y = COL0 + j;   // chunk position
            int h = hmap[i][j];
            float r = hash01(seed + 60, wx, wy);
            float edge = (r - 0.5f) * 0.05f;  // dithers biome borders
            float temp = fbm(seed + 70, wx / 500.0, wy / 500.0, 2) + edge
                       - 0.012f * (float)(h > ISO_SEA + 6 ? h - ISO_SEA - 6 : 0);
            float wet = fbm(seed + 80, wx / 300.0, wy / 300.0, 3) + edge;

            int lo = h, hi = h;
            const int nb[4] = { hmap[i-1][j], hmap[i+1][j], hmap[i][j-1], hmap[i][j+1] };
            for (int k = 0; k < 4; k++) {
                if (nb[k] < lo) lo = nb[k];
                if (nb[k] > hi) hi = nb[k];
            }
            bool steep = hi - lo > 3;

            IsoBlock top = ISO_GRASS, below = ISO_DIRT;
            if (h <= ISO_SEA + (r < 0.4f))              top = below = ISO_SAND;
            else if (steep && h > ISO_SEA + 7)          top = below = ISO_STONE;
            else if (temp < -0.27f)                 top = ISO_SNOW;
            else if (h > ISO_SEA + 25 + (int)(r * 3))   top = below = ISO_STONE;
            else if (temp > 0.10f && wet < -0.04f)  top = below = ISO_SAND;

            if (in_pad(x, y)) {
                uint8_t *col = c->block[x + 1][y + 1];
                int soil = h > 3 ? h - 3 : 0;
                memset(col, ISO_STONE, (size_t)soil);
                memset(col + soil, below, (size_t)(h - soil));
                col[h] = top;
                if (h < ISO_SEA) {
                    memset(col + h + 1, ISO_WATER, (size_t)(ISO_SEA - h));
                    if (temp < -0.27f)
                        col[ISO_SEA] = ISO_ICE;
                }
                c->top[x + 1][y + 1] = (uint8_t)(h < ISO_SEA ? ISO_SEA : h);

                // Lush and dark when wet, yellowish when warm and dry.
                uint8_t *t = c->grass_tint[x + 1][y + 1];
                float dry = clampf(0.5f + 1.3f * temp - 1.3f * wet, 0, 1);
                t[0] = (uint8_t)(128 * (0.62f + 0.55f * dry));
                t[1] = (uint8_t)(128 * (0.82f + 0.12f * dry));
                t[2] = (uint8_t)(128 * (0.90f - 0.10f * dry));
            }
            surf[i][j].temp = temp;
            surf[i][j].wet = wet;
            surf[i][j].top = (uint8_t)top;
            surf[i][j].below = (uint8_t)below;
        }

    // Second pass, once all ground is in place: trees span several columns.
    for (int i = 1; i < COLS - 1; i++)
        for (int j = 1; j < COLS - 1; j++) {
            int h = hmap[i][j];
            if (h <= ISO_SEA)
                continue;
            int wx = ox + i, wy = oy + j, x = COL0 + i, y = COL0 + j;
            float r = hash01(seed + 60, wx, wy);
            float temp = surf[i][j].temp, wet = surf[i][j].wet;
            uint8_t top = surf[i][j].top, below = surf[i][j].below;

            // Vegetation. A tree must beat all neighbouring candidates, which
            // spaces the trunks without looking at already placed ones.
            uint32_t th = hash2(seed + 90, wx, wy);
            float forest = smooth(-0.12f, 0.35f, wet + 0.4f * world_noise(seed + 95, wx / 45.0, wy / 45.0));
            float density = top == ISO_GRASS ? 0.004f + 0.13f * forest
                          : top == ISO_SNOW && h < ISO_SEA + 26 ? 0.003f + 0.07f * forest
                          : top == ISO_SAND && below == ISO_SAND && h > ISO_SEA + 2 ? 0.006f : 0;
            bool tree = (float)th < density * 4294967296.0f;
            for (int k = 0; tree && k < 9; k++)
                if (k != 4 && hash2(seed + 90, wx + k / 3 - 1, wy + k % 3 - 1) < th)
                    tree = false;

            uint32_t kind = hash2(seed + 91, wx, wy);
            if (tree) {
                if (top == ISO_SAND)
                    for (int k = 1; k <= 2 + (int)(kind % 2); k++)
                        put(c, x, y, h + k, ISO_CACTUS);
                else if (top == ISO_SNOW)
                    pine(c, x, y, h + 1, kind, ISO_PINE_SNOW);
                else if (temp + 0.1f * hash01(seed + 92, wx, wy) < -0.05f)
                    pine(c, x, y, h + 1, kind, ISO_PINE);
                else
                    broadleaf(c, x, y, h + 1, kind, kind >> 16 & 7 ? ISO_LEAVES : ISO_LEAVES_AUTUMN);
            } else if (top == ISO_GRASS) {
                if (r < 0.10f)      put(c, x, y, h + 1, ISO_TUFT);
                else if (r < 0.115f) put(c, x, y, h + 1, ISO_FLOWER);
            } else if (top == ISO_SAND && h > ISO_SEA + 2 && r < 0.012f) {
                put(c, x, y, h + 1, ISO_DEADBUSH);
            }
        }
}

void world_refresh_column(ChunkBlocks *c, int i, int j)
{
    const uint8_t *col = c->block[i][j];
    int top = ISO_HEIGHT - 1, depth = 0;
    while (top > 0 && col[top] == ISO_AIR)
        top--;
    int surface = top;                    // below leaves hanging over the water
    while (surface > 0 && world_blocks[col[surface]].passable && !world_blocks[col[surface]].liquid)
        surface--;
    while (depth <= surface && world_blocks[col[surface - depth]].liquid)
        depth++;
    c->top[i][j] = (uint8_t)top;
    c->depth[i][j] = (uint8_t)depth;
}

void world_generate(const WorldDesc *w, int cx, int cy, ChunkBlocks *c)
{
    if (w->kind == WORLD_NATURAL) {
        generate_natural(w->seed, cx, cy, c);
    } else {
        memset(c, 0, sizeof *c);
        memset(c->grass_tint, 108, sizeof c->grass_tint);
        for (int i = 0; i < PAD; i++)
            for (int j = 0; j < PAD; j++) {
                if (w->kind == WORLD_FLAT)
                    memset(c->block[i][j], w->flat_block, (size_t)w->flat_height);
                else if (w->kind == WORLD_CUSTOM)
                    w->fn(cx * CHUNK + i - 1, cy * CHUNK + j - 1, c->block[i][j], w->user);
            }
    }
    for (int i = 0; i < PAD; i++)
        for (int j = 0; j < PAD; j++)
            world_refresh_column(c, i, j);
}

// -------------------------------------------------------------- meshing

// Highest z up to which the column is opaque without gaps, -1 if none.
static int ground(const uint8_t *col)
{
    int z = 0;
    while (z < ISO_HEIGHT && block_opaque(col[z]))
        z++;
    return z - 1;
}

int world_mesh(const WorldDesc *w, int cx, int cy, const ChunkBlocks *c, Instance *out)
{
    Instance *o = out;

    // Ascending x, y, z is a valid painter's order: a block can only be
    // covered by blocks whose coordinates are all greater or equal.
    for (int x = 0; x < CHUNK; x++)
        for (int y = 0; y < CHUNK; y++) {
            const uint8_t *col   = c->block[x + 1][y + 1];
            const uint8_t *right = c->block[x + 2][y + 1];
            const uint8_t *left  = c->block[x + 1][y + 2];
            const uint8_t *front = c->block[x + 2][y + 2];
            const uint8_t *backx = c->block[x][y + 1];
            const uint8_t *backy = c->block[x + 1][y];
            uint32_t h = hash2(w->seed + 99, cx * CHUNK + x, cy * CHUNK + y);

            // Nothing shows below the lowest gap in this column and the two in front.
            int top = c->top[x + 1][y + 1];
            int z = ground(col), zr = ground(right), zl = ground(left);
            z = z < zr ? z : zr;
            z = z < zl ? z : zl;
            for (z = z < 0 ? 0 : z; z <= top; z++) {
                uint8_t b = col[z];
                if (b == ISO_AIR)
                    continue;
                if (z + 1 < ISO_HEIGHT) {
                    // Hidden behind the block that sits on the same pixels, or
                    // with all three visible faces covered.
                    if (block_opaque(front[z + 1]) ||
                        (block_opaque(col[z + 1]) && block_opaque(right[z]) && block_opaque(left[z])))
                        continue;
                }

                // Height and contact shading make flat coloured steps readable.
                int light = 236 + (z - ISO_SEA) * 3 / 4;
                if (z + 1 < ISO_HEIGHT)
                    light -= 20 * block_opaque(backx[z + 1]) + 20 * block_opaque(backy[z + 1]);
                light += (int)(h >> 4 & 7) - 4;

                const uint8_t *tint = world_blocks[b].tint;
                int tile = world_blocks[b].tile;
                int rgb[3] = { tint[0], tint[1], tint[2] };
                if (b == ISO_GRASS) {
                    tile += (int)(h % 3);
                    for (int k = 0; k < 3; k++)
                        rgb[k] = c->grass_tint[x + 1][y + 1][k];
                } else if (b == ISO_WATER) {
                    int d = c->depth[x + 1][y + 1];
                    d = d > 10 ? 10 : d;
                    rgb[0] = 132 - 7 * d;
                    rgb[1] = 162 - 7 * d;
                    rgb[2] = 130 - 4 * d;
                    light = 250;
                }

                o->x = (uint8_t)x;
                o->y = (uint8_t)y;
                o->z = (uint8_t)z;
                o->tile = (uint8_t)tile;
                for (int k = 0; k < 3; k++) {
                    int v = rgb[k] * light / 256;
                    o->tint[k] = (uint8_t)(v > 255 ? 255 : v);
                }
                o->tint[3] = 255;
                o++;
            }
        }
    return (int)(o - out);
}
