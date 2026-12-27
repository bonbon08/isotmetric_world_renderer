// Pictures, sprites in the world, and everything drawn on top of it.
#include <SDL3/SDL.h>
#include <math.h>
#include <stdarg.h>
#include <string.h>

#include "engine.h"
#include "render.h"

enum { MAX_PICTURES = 1024, SHADOW = 32 };

typedef struct { Vertex *v; int count, cap; } Batch;

static Picture pictures[MAX_PICTURES];
static int picture_count = 1;             // 0 is the invalid sprite
static Batch shadows, covered, sprites, ui;
static int font_x, font_y, shadow_x, shadow_y, white_x, white_y;

static double cam_left, cam_top, cam_depth;
static float cam_zoom = 1;

// ------------------------------------------------------------- pictures

const Picture *draw_picture(IsoSprite s)
{
    return s > 0 && s < picture_count ? &pictures[s] : NULL;
}

static IsoSprite add_picture(SDL_Surface *img, int fw, int fh, const char *name)
{
    if (fw < 1 || fh < 1 || fw > img->w || fh > img->h) {
        SDL_Log("iso: %s is %dx%d, too small for frames of %dx%d", name, img->w, img->h, fw, fh);
        return 0;
    }
    if (picture_count == MAX_PICTURES) {
        SDL_Log("iso: more than %d sprites", MAX_PICTURES - 1);
        return 0;
    }
    Picture p = { .w = fw, .h = fh, .cols = img->w / fw };
    p.frames = p.cols * (img->h / fh);
    if (!render_add_image(img, &p.x, &p.y)) {
        SDL_Log("iso: %s: %s", name, SDL_GetError());
        return 0;
    }
    pictures[picture_count] = p;
    return picture_count++;
}

// Loads a PNG from the working directory or from next to the program.
static SDL_Surface *load_png(const char *path)
{
    SDL_Surface *raw = SDL_LoadPNG(path);
    if (!raw && SDL_GetBasePath()) {
        char *full = NULL;
        if (SDL_asprintf(&full, "%s%s", SDL_GetBasePath(), path) > 0)
            raw = SDL_LoadPNG(full);
        SDL_free(full);
    }
    SDL_Surface *img = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : NULL;
    if (!img)
        SDL_Log("iso: cannot load %s: %s", path, SDL_GetError());
    SDL_DestroySurface(raw);
    return img;
}

IsoSprite iso_sprite_sheet(const char *path, int fw, int fh)
{
    SDL_Surface *img = load_png(path);
    if (!img)
        return 0;
    IsoSprite s = add_picture(img, fw ? fw : img->w, fh ? fh : img->h, path);
    SDL_DestroySurface(img);
    return s;
}

IsoSprite iso_sprite(const char *path) { return iso_sprite_sheet(path, 0, 0); }

IsoSprite iso_sprite_text(const char *palette, int frames, int rows, const char *const *pixels)
{
    IsoColor colors[256] = {0};
    for (const char *p = palette; *p;) {
        unsigned rgb;
        if (p[1] == '=' && SDL_sscanf(p + 2, "%6x", &rgb) == 1)
            colors[(unsigned char)*p] = iso_rgb((int)(rgb >> 16), (int)(rgb >> 8 & 255), (int)(rgb & 255));
        else
            SDL_Log("iso: bad palette entry at \"%s\"", p);
        while (*p && *p != ' ') p++;
        while (*p == ' ') p++;
    }
    int w = 0;
    for (int i = 0; i < frames * rows; i++)
        w = SDL_max(w, (int)strlen(pixels[i]));
    SDL_Surface *img = SDL_CreateSurface(w, frames * rows, SDL_PIXELFORMAT_RGBA32);
    if (!img) {
        SDL_Log("iso: %s", SDL_GetError());
        return 0;
    }
    for (int y = 0; y < frames * rows; y++) {
        IsoColor *row = (IsoColor *)((Uint8 *)img->pixels + y * img->pitch);
        int len = (int)strlen(pixels[y]);
        for (int x = 0; x < w; x++)
            row[x] = x < len ? colors[(unsigned char)pixels[y][x]] : (IsoColor){0};
    }
    IsoSprite s = add_picture(img, w, rows, "text sprite");
    SDL_DestroySurface(img);
    return s;
}

static SDL_Surface *builtin_tiles;        // all tiles in one column

static int add_tiles(SDL_Surface *img)
{
    int first = render_add_tiles(img), n = img->w / 16 * (img->h / 16);
    if (first < 0)
        return -1;
    for (int i = 0; i < n; i++)
        for (int y = 0; y < 16; y++)
            memcpy((Uint8 *)builtin_tiles->pixels + ((first + i) * 16 + y) * builtin_tiles->pitch,
                   (Uint8 *)img->pixels + (i / (img->w / 16) * 16 + y) * img->pitch + i % (img->w / 16) * 64, 64);
    return first;
}

int iso_tiles(const char *path)
{
    SDL_Surface *img = load_png(path);
    if (!img)
        return -1;
    int first = add_tiles(img);
    if (first < 0)
        SDL_Log("iso: %s: %s", path, SDL_GetError());
    SDL_DestroySurface(img);
    return first;
}

IsoSprite iso_sprite_block(IsoBlock b)
{
    const BlockLook *look = &world_blocks[b];
    SDL_Surface *img = SDL_CreateSurface(16, 16, SDL_PIXELFORMAT_RGBA32);
    if (!img)
        return 0;
    for (int y = 0; y < 16; y++) {
        const Uint8 *src = (Uint8 *)builtin_tiles->pixels + (look->tile * 16 + y) * builtin_tiles->pitch;
        Uint8 *dst = (Uint8 *)img->pixels + y * img->pitch;
        for (int x = 0; x < 64; x++)
            dst[x] = (Uint8)(x % 4 == 3 ? src[x] : SDL_min(src[x] * look->tint[x % 4] / 128, 255));
    }
    IsoSprite s = add_picture(img, 16, 16, "block sprite");
    SDL_DestroySurface(img);
    if (s)
        pictures[s].cube = true;
    return s;
}

// Draws the characters of SDL's built-in 8x8 font into a grid of 16 columns.
static bool make_font(void)
{
    SDL_Surface *img = SDL_CreateSurface(128, 128, SDL_PIXELFORMAT_RGBA32);
    SDL_Renderer *r = img ? SDL_CreateSoftwareRenderer(img) : NULL;
    if (!r)
        return false;
    SDL_SetRenderDrawColor(r, 0, 0, 0, 0);
    SDL_RenderClear(r);
    SDL_SetRenderDrawColor(r, 255, 255, 255, 255);
    for (int c = 33; c < 256; c++) {
        if (c >= 127 && c <= 160)
            continue;
        char utf8[3] = { (char)c };
        if (c > 127) {
            utf8[0] = (char)(0xC0 | c >> 6);
            utf8[1] = (char)(0x80 | (c & 63));
        }
        SDL_RenderDebugText(r, (float)(c % 16 * 8), (float)(c / 16 * 8), utf8);
    }
    SDL_RenderPresent(r);
    bool ok = render_add_image(img, &font_x, &font_y);
    SDL_DestroyRenderer(r);
    SDL_DestroySurface(img);
    return ok;
}

static bool make_shapes(void)
{
    SDL_Surface *img = SDL_CreateSurface(SHADOW, SHADOW / 2, SDL_PIXELFORMAT_RGBA32);
    if (!img)
        return false;
    for (int y = 0; y < SHADOW / 2; y++)
        for (int x = 0; x < SHADOW; x++) {
            float dx = ((float)x + 0.5f) * 2 / SHADOW - 1, dy = ((float)y + 0.5f) * 4 / SHADOW - 1;
            Uint8 *p = (Uint8 *)img->pixels + y * img->pitch + x * 4;
            p[0] = p[1] = p[2] = 0;
            p[3] = dx * dx + dy * dy < 1 ? 90 : 0;
        }
    bool ok = render_add_image(img, &shadow_x, &shadow_y);
    SDL_DestroySurface(img);
    if (!ok || !(img = SDL_CreateSurface(1, 1, SDL_PIXELFORMAT_RGBA32)))
        return false;
    memset(img->pixels, 255, 4);
    ok = render_add_image(img, &white_x, &white_y);
    SDL_DestroySurface(img);
    return ok;
}

bool draw_init(void)
{
#include "tiles_png.h"
    picture_count = 1;
    builtin_tiles = SDL_CreateSurface(16, 256 * 16, SDL_PIXELFORMAT_RGBA32);
    SDL_Surface *raw = SDL_LoadPNG_IO(SDL_IOFromConstMem(tiles_png, sizeof tiles_png), true);
    SDL_Surface *img = raw ? SDL_ConvertSurface(raw, SDL_PIXELFORMAT_RGBA32) : NULL;
    bool ok = builtin_tiles && img && add_tiles(img) == 0 && make_font() && make_shapes();
    SDL_DestroySurface(raw);
    SDL_DestroySurface(img);
    return ok;
}

void draw_quit(void)
{
    Batch *all[] = { &shadows, &covered, &sprites, &ui };
    for (int i = 0; i < 4; i++) {
        SDL_free(all[i]->v);
        *all[i] = (Batch){0};
    }
    SDL_DestroySurface(builtin_tiles);
    builtin_tiles = NULL;
}

// -------------------------------------------------------------- batches

static Vertex *reserve(Batch *b, int n)
{
    if (b->count + n > b->cap) {
        int cap = SDL_max(b->cap * 2, 1024);
        Vertex *v = SDL_realloc(b->v, (size_t)cap * sizeof *v);
        if (!v)
            return NULL;
        b->v = v;
        b->cap = cap;
    }
    Vertex *v = b->v + b->count;
    b->count += n;
    return v;
}

static void quad(Batch *b, float x, float y, float w, float h, float depth_top, float depth_bottom,
                 float u, float v, float uw, float vh, IsoColor c)
{
    Vertex *o = reserve(b, 6);
    if (!o)
        return;
    Vertex p[4] = {
        { x,     y,     depth_top,    u,      v,      c }, { x + w, y,     depth_top,    u + uw, v,      c },
        { x,     y + h, depth_bottom, u,      v + vh, c }, { x + w, y + h, depth_bottom, u + uw, v + vh, c },
    };
    static const int order[6] = { 0, 1, 2, 2, 1, 3 };
    for (int i = 0; i < 6; i++)
        o[i] = p[order[i]];
}

void draw_flush(void)
{
    render_triangles(shadows.v, shadows.count, PASS_SHADOWS);
    render_triangles(covered.v, covered.count, PASS_COVERED);
    render_triangles(sprites.v, sprites.count, PASS_SPRITES);
    render_triangles(ui.v, ui.count, PASS_UI);
    shadows.count = covered.count = sprites.count = ui.count = 0;
}

// ------------------------------------------------------- in the world

void draw_camera(double left, double top, float zoom, double depth0)
{
    cam_left = left;
    cam_top = top;
    cam_zoom = zoom;
    cam_depth = depth0;
}

void iso_project(float x, float y, float z, float *sx, float *sy)
{
    if (sx) *sx = (float)((8.0 * ((double)x - (double)y) - cam_left) * (double)cam_zoom);
    if (sy) *sy = (float)((4.0 * ((double)x + (double)y) - 8.0 * (double)z - cam_top) * (double)cam_zoom);
}

// Same scale as in the block shader: x + y + z with a small extra per unit.
static float depth_of(double x, double y, double z)
{
    return (float)((x + y - cam_depth) * 1.004 + z * 1.002);
}

static bool off_screen(float x, float y, float w, float h)
{
    return x + w < 0 || y + h < 0 || x > (float)iso_width() || y > (float)iso_height();
}

void draw_sprite(IsoSprite s, int frame, double x, double y, double z,
                 float scale, bool flip, IsoColor c, bool xray)
{
    const Picture *p = draw_picture(s);
    if (!p || !c.a)
        return;
    frame = SDL_clamp(frame, 0, p->frames - 1);
    float u = (float)(p->x + frame % p->cols * p->w), v = (float)(p->y + frame / p->cols * p->h);
    float uw = (float)p->w, vh = (float)p->h;
    if (flip && !p->cube) {
        u += uw;
        uw = -uw;
    }
    // Snap to whole pixels like the world itself.
    float k = scale * cam_zoom, w = (float)p->w * k, h = (float)p->h * k;
    float sx = SDL_roundf((float)((8 * (x - y) - cam_left) * (double)cam_zoom));
    float sy = SDL_roundf((float)((4 * (x + y) - 8 * z - cam_top) * (double)cam_zoom));

    for (int pass = xray ? 0 : 1; pass < 2; pass++) {
        Batch *b = pass ? &sprites : &covered;
        if (p->cube) {
            // The fan of the block shader; the feet are the middle of the base.
            static const float fan[9][3] = {
                { 8, 8, 3 }, { 0, 4, 2 }, { 0, 0, 1 }, { 16, 0, 1 }, { 16, 4, 2 },
                { 16, 16, 0.5f }, { 8, 16, 2 }, { 0, 16, 0.5f }, { 0, 4, 2 },
            };
            float left = sx - w / 2, top = sy - 12 * k;
            if (off_screen(left, top, w, h))
                return;
            float base = depth_of(x, y, z) - scale + 0.02f;
            Vertex *o = reserve(b, 24);
            for (int i = 0; o && i < 8; i++)
                for (int j = 0; j < 3; j++) {
                    const float *f = fan[j ? i + j : 0];
                    *o++ = (Vertex){ left + f[0] * k, top + f[1] * k, base + f[2] * scale, u + f[0], v + f[1], c };
                }
        } else {
            if (off_screen(sx - w / 2, sy - h, w, h))
                return;
            // An upright card at the feet, moved forward a bit so that its
            // sides do not cut into walls next to it.
            float bottom = depth_of(x, y, z) + 0.9f;
            quad(b, SDL_roundf(sx - w / 2), sy - h, w, h, bottom + (float)p->h * scale / 8, bottom, u, v, uw, vh, c);
        }
    }
}

void draw_shadow(double x, double y, double z, float radius)
{
    float w = radius * 2 * 14 * cam_zoom, h = w / 2, sx, sy;
    iso_project((float)x, (float)y, (float)z, &sx, &sy);
    if (off_screen(sx - w / 2, sy - h / 2, w, h))
        return;
    float d = depth_of(x, y, z) + 0.06f, slope = radius * 14 / 8;
    quad(&shadows, sx - w / 2, sy - h / 2, w, h, d - slope, d + slope,
         (float)shadow_x, (float)shadow_y, SHADOW, SHADOW / 2, ISO_WHITE);
}

void iso_mark(int x, int y, int z, IsoColor c)
{
    static IsoSprite frame;
    if (frame >= picture_count || !frame)
        frame = iso_sprite_block(ISO_FRAME);
    draw_sprite(frame, 0, x + 0.505, y + 0.505, z + 0.005, 1, false, c, false);
}

// ----------------------------------------------------------- on top

void iso_rect(float x, float y, float w, float h, IsoColor c)
{
    quad(&ui, x, y, w, h, 0, 0, (float)white_x + 0.5f, (float)white_y + 0.5f, 0, 0, c);
}

void iso_image(IsoSprite s, int frame, float x, float y, float scale)
{
    const Picture *p = draw_picture(s);
    if (!p)
        return;
    frame = SDL_clamp(frame, 0, p->frames - 1);
    quad(&ui, x, y, (float)p->w * scale, (float)p->h * scale, 0, 0,
         (float)(p->x + frame % p->cols * p->w), (float)(p->y + frame / p->cols * p->h),
         (float)p->w, (float)p->h, ISO_WHITE);
}

static void text(float x, float y, float size, IsoColor c, const char *s)
{
    float left = x, k = size / 8;
    for (Uint32 ch; (ch = SDL_StepUTF8(&s, NULL));) {
        if (ch == '\n') {
            x = left;
            y += size * 1.25f;
            continue;
        }
        if (ch > 255)
            ch = '?';
        if (ch > ' ')
            quad(&ui, x, y, 8 * k, 8 * k, 0, 0, (float)(font_x + (int)ch % 16 * 8),
                 (float)(font_y + (int)ch / 16 * 8), 8, 8, c);
        x += size;
    }
}

void iso_text(float x, float y, float size, IsoColor c, const char *fmt, ...)
{
    char buf[1024];
    va_list ap;
    va_start(ap, fmt);
    SDL_vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    float o = SDL_max(1, SDL_roundf(size / 8));
    text(x + o, y + o, size, iso_rgba(0, 0, 0, c.a * 3 / 4), buf);
    text(x, y, size, c, buf);
}

float iso_text_width(float size, const char *s)
{
    float widest = 0, w = 0;
    for (Uint32 ch; (ch = SDL_StepUTF8(&s, NULL));) {
        w = ch == '\n' ? 0 : w + size;
        widest = SDL_max(widest, w);
    }
    return widest;
}
