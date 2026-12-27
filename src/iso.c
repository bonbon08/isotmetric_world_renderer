// Window, game loop, camera, input and the world part of the API.
#include "iso.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"
#include "map.h"
#include "render.h"
#include "stream.h"

static const float zooms[] = { 0.5f, 1, 2, 3, 4, 5, 6, 8 };
enum { ZOOMS = SDL_arraysize(zooms) };

static SDL_Window *window;
static SDL_GLContext gl;
static int width, height;
static bool is_open, running, started;
static Uint64 last_ticks;
static double now_time;
static float dt, fps;
static char *screenshot;

// Set by environment variables, see docs/entwicklung.md.
static struct { int frames; bool on, bench; double *ms; int n; } headless;

static struct {
    double x, y;              // screen centre in unzoomed pixels
    int zoom;
    const IsoEntity *follow;
    bool placed;              // by the game; otherwise each world picks a view
} cam = { .zoom = 3 };
static View view;
static IsoColor sky = { 110, 170, 220, 255 }, light = { 255, 255, 255, 255 };

static bool down[ISO_KEY_COUNT], pressed[ISO_KEY_COUNT], released[ISO_KEY_COUNT];
static float mouse_x, mouse_y, mouse_dx, mouse_dy, wheel_rest;
static int wheel;
// Mouse movement of this frame while each button was held.
static struct { float x, y; } drag[3];

static int block_count = ISO_BUILTIN_BLOCKS;
static bool have_world, view_pending;

// --------------------------------------------------------------- camera

static void update_view(void)
{
    // Snap to whole screen pixels to keep the pixel art crisp.
    double z = (double)zooms[cam.zoom];
    double left = round(cam.x * z - width / 2.0) / z, top = round(cam.y * z - height / 2.0) / z;
    view = (View){ left, top, left + width / z, top + height / z };
    draw_camera(left, top, zooms[cam.zoom], floor(cam.y / 4));
}

static void set_zoom(int i)
{
    cam.zoom = SDL_clamp(i, 0, ZOOMS - 1);
    while (cam.zoom < ZOOMS - 1
           && !stream_fits(width / (double)zooms[cam.zoom], height / (double)zooms[cam.zoom]))
        cam.zoom++;
    update_view();
}

void iso_zoom(float z)
{
    int best = 0;
    for (int i = 1; i < ZOOMS; i++)
        if (fabsf(zooms[i] - z) < fabsf(zooms[best] - z))
            best = i;
    set_zoom(best);
}

void iso_zoom_step(int steps) { set_zoom(cam.zoom + SDL_clamp(steps, -ZOOMS, ZOOMS)); }
float iso_get_zoom(void) { return zooms[cam.zoom]; }

void iso_camera(float x, float y, float z)
{
    cam.x = 8.0 * ((double)x - (double)y);
    cam.y = 4.0 * ((double)x + (double)y) - 8.0 * (double)z;
    cam.placed = true;
    update_view();
}

void iso_camera_move(float dx, float dy)
{
    cam.x += (double)(dx / zooms[cam.zoom]);
    cam.y += (double)(dy / zooms[cam.zoom]);
    cam.placed = true;
    update_view();
}

void iso_mouse_camera(int button)
{
    int b = button - ISO_MOUSE_LEFT;
    if (!cam.follow && b >= 0 && b < 3 && (drag[b].x != 0 || drag[b].y != 0))
        iso_camera_move(-drag[b].x, -drag[b].y);
    if (!wheel)
        return;
    float mx = mouse_x - (float)width / 2, my = mouse_y - (float)height / 2;
    float before = zooms[cam.zoom];
    iso_zoom_step(wheel);
    float k = zooms[cam.zoom] / before - 1;
    if (!cam.follow && k != 0)            // keep the point under the mouse
        iso_camera_move(mx * k, my * k);
}

void iso_follow(const IsoEntity *e)
{
    cam.follow = e;
    if (e)
        iso_camera(e->x, e->y, e->z + e->height / 2);
}

void camera_forget(const IsoEntity *e)
{
    if (cam.follow == e)
        cam.follow = NULL;
}

static void update_camera(void)
{
    const IsoEntity *e = cam.follow;
    if (e) {
        double tx = 8.0 * ((double)e->x - (double)e->y);
        double ty = 4.0 * ((double)e->x + (double)e->y) - 8.0 * (double)(e->z + e->height / 2);
        double k = 1 - exp(-8.0 * (double)dt);
        cam.x += (tx - cam.x) * k;
        cam.y += (ty - cam.y) * k;
    }
    update_view();
}

void iso_light(IsoColor c) { light = c; }
void iso_sky(IsoColor c) { sky = c; }

// ---------------------------------------------------------------- input

static int key_index(SDL_Keycode k)
{
    if (k < 128)
        return (int)k;
    if (k >= SDLK_F1 && k <= SDLK_F12)
        return ISO_F1 + (int)(k - SDLK_F1);
    switch (k) {
    case SDLK_LEFT: return ISO_LEFT;
    case SDLK_RIGHT: return ISO_RIGHT;
    case SDLK_UP: return ISO_UP;
    case SDLK_DOWN: return ISO_DOWN;
    case SDLK_LSHIFT: case SDLK_RSHIFT: return ISO_SHIFT;
    case SDLK_LCTRL: case SDLK_RCTRL: return ISO_CTRL;
    case SDLK_LALT: case SDLK_RALT: return ISO_ALT;
    case SDLK_KP_ENTER: return ISO_ENTER;
    case SDLK_KP_PLUS: return '+';
    case SDLK_KP_MINUS: return '-';
    default: return k < 256 ? (int)k : -1;
    }
}

static void set_key(int i, bool is_down)
{
    if (i < 0 || down[i] == is_down)
        return;
    down[i] = is_down;
    (is_down ? pressed : released)[i] = true;
}

static void release_all(void)
{
    for (int i = 0; i < ISO_KEY_COUNT; i++)
        set_key(i, false);
}

static int fold(int key)
{
    if (key >= 'A' && key <= 'Z')
        key += 'a' - 'A';
    return key >= 0 && key < ISO_KEY_COUNT ? key : 0;
}

bool iso_down(int key) { return down[fold(key)]; }
bool iso_pressed(int key) { return pressed[fold(key)]; }
bool iso_released(int key) { return released[fold(key)]; }
float iso_mouse_x(void) { return mouse_x; }
float iso_mouse_y(void) { return mouse_y; }
float iso_mouse_dx(void) { return mouse_dx; }
float iso_mouse_dy(void) { return mouse_dy; }
int iso_wheel(void) { return wheel; }

static int mouse_key(Uint8 button)
{
    return button == SDL_BUTTON_LEFT ? ISO_MOUSE_LEFT : button == SDL_BUTTON_MIDDLE ? ISO_MOUSE_MIDDLE
         : button == SDL_BUTTON_RIGHT ? ISO_MOUSE_RIGHT : -1;
}

static void poll_input(void)
{
    memset(pressed, 0, sizeof pressed);
    memset(released, 0, sizeof released);
    memset(drag, 0, sizeof drag);
    mouse_dx = mouse_dy = 0;
    wheel = 0;
    float density = window ? SDL_GetWindowPixelDensity(window) : 1;
    for (SDL_Event ev; SDL_PollEvent(&ev);)
        switch (ev.type) {
        case SDL_EVENT_QUIT:
            running = false;
            break;
        case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
            if (!headless.on) {
                width = SDL_max(ev.window.data1, 1);
                height = SDL_max(ev.window.data2, 1);
                set_zoom(cam.zoom);
            }
            break;
        case SDL_EVENT_WINDOW_FOCUS_LOST:
            release_all();
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            set_key(key_index(ev.key.key), ev.key.down);
            break;
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            mouse_x = ev.button.x * density;
            mouse_y = ev.button.y * density;
            set_key(mouse_key(ev.button.button), ev.button.down);
            break;
        case SDL_EVENT_MOUSE_MOTION:
            mouse_x = ev.motion.x * density;
            mouse_y = ev.motion.y * density;
            mouse_dx += ev.motion.xrel * density;
            mouse_dy += ev.motion.yrel * density;
            for (int i = 0; i < 3; i++)
                if (down[ISO_MOUSE_LEFT + i]) {
                    drag[i].x += ev.motion.xrel * density;
                    drag[i].y += ev.motion.yrel * density;
                }
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            // Touchpads send fractions; collect them to whole steps.
            wheel_rest += ev.wheel.y;
            wheel += (int)wheel_rest;
            wheel_rest -= (float)(int)wheel_rest;
            break;
        default:
            break;
        }
}

bool iso_button(float x, float y, float w, float h, const char *label)
{
    bool over = mouse_x >= x && mouse_x < x + w && mouse_y >= y && mouse_y < y + h;
    bool clicked = over && pressed[ISO_MOUSE_LEFT];
    iso_rect(x, y, w, h, over ? iso_rgba(90, 110, 150, 235) : iso_rgba(40, 50, 75, 225));
    float size = floorf(SDL_min(h * 0.45f, w * 0.9f / (float)SDL_max(SDL_utf8strlen(label), 1)) / 8) * 8;
    size = SDL_max(size, 8);
    iso_text(x + (w - iso_text_width(size, label)) / 2, y + (h - size) / 2, size, ISO_WHITE, "%s", label);
    if (clicked)
        pressed[ISO_MOUSE_LEFT] = false;  // the game behind does not see it
    return clicked;
}

void iso_mouse_cell(int z, int *x, int *y)
{
    double diff = (view.left + (double)mouse_x / (double)zooms[cam.zoom]) / 8;
    double sum = (view.top + (double)mouse_y / (double)zooms[cam.zoom] + 8.0 * (z + 1)) / 4;
    *x = (int)ceil((sum + diff) / 2) - 1;
    *y = (int)ceil((sum - diff) / 2) - 1;
}

bool iso_pick(IsoHit *hit)
{
    // Follow the line of sight from the top of the world down through the
    // cells; along it x, y and z all fall at the same rate.
    double px = view.left + (double)mouse_x / (double)zooms[cam.zoom];
    double py = view.top + (double)mouse_y / (double)zooms[cam.zoom];
    double diff = px / 8, sum = (py + 8.0 * ISO_HEIGHT) / 4;
    double p[3] = { (sum + diff) / 2, (sum - diff) / 2, ISO_HEIGHT };
    int cell[3] = { (int)ceil(p[0]) - 1, (int)ceil(p[1]) - 1, ISO_HEIGHT - 1 }, axis = 2;
    while (cell[2] >= 0) {
        IsoBlock b = map_get(cell[0], cell[1], cell[2]);
        if (b != ISO_AIR) {
            if (hit)
                *hit = (IsoHit){ cell[0], cell[1], cell[2], cell[0] + (axis == 0),
                                 cell[1] + (axis == 1), cell[2] + (axis == 2), b };
            return true;
        }
        axis = 0;
        for (int i = 1; i < 3; i++)
            if (p[i] - cell[i] < p[axis] - cell[axis])
                axis = i;
        double t = p[axis] - cell[axis];
        for (int i = 0; i < 3; i++)
            p[i] -= t;
        p[axis] = cell[axis]--;
    }
    return false;
}

// ------------------------------------------------------------- the loop

static void read_environment(void)
{
    const char *frames = SDL_getenv("ISO_FRAMES");
    headless.frames = frames ? atoi(frames) : 0;
    headless.on = headless.frames > 0;
    headless.bench = headless.on && SDL_getenv("ISO_BENCH");
    headless.n = 0;
}

bool iso_open(const char *title, int w, int h)
{
    if (is_open) {
        SDL_Log("iso: iso_open was called twice");
        return true;
    }
    read_environment();
    if (!SDL_Init(SDL_INIT_VIDEO))
        goto fail;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
    width = SDL_clamp(w, 1, 16384);
    height = SDL_clamp(h, 1, 16384);
    window = SDL_CreateWindow(title, headless.on ? 64 : width, headless.on ? 64 : height,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY
        | (headless.on ? SDL_WINDOW_HIDDEN : 0));
    gl = window ? SDL_GL_CreateContext(window) : NULL;
    if (!gl || !render_init() || !draw_init() || !map_init() || !stream_init())
        goto fail;
    if (headless.on) {
        if (!render_offscreen(width, height))
            goto fail;
        headless.ms = SDL_calloc((size_t)headless.frames, sizeof *headless.ms);
    } else {
        SDL_GetWindowSizeInPixels(window, &width, &height);
        if (!SDL_GL_SetSwapInterval(-1))
            SDL_GL_SetSwapInterval(1);
    }
    memset(down, 0, sizeof down);
    memset(pressed, 0, sizeof pressed);
    cam.follow = NULL;
    cam.zoom = 3;
    is_open = running = true;
    started = false;
    now_time = 0;
    dt = fps = 0;
    iso_camera(0, 0, ISO_SEA);
    cam.placed = false;
    set_zoom(cam.zoom);
    return true;

fail:
    SDL_Log("iso: cannot start: %s", SDL_GetError());
    is_open = true;
    iso_close();
    return false;
}

static int SDLCALL by_value(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

static void finish_frame(void)
{
    update_view();
    double depth0 = floor(cam.y / 4);
    entity_draw();
    StreamStats s;
    for (;;) {
        stream_update(&view);
        render_begin(width, height, zooms[cam.zoom], sky, light);
        s = stream_draw(&view, zooms[cam.zoom], depth0);
        // Without a window, results must not depend on how fast chunks load.
        if (!headless.on || headless.bench || s.complete)
            break;
        SDL_Delay(1);
    }
    draw_flush();

    if (headless.on) {
        render_finish();
        if (headless.ms && headless.n < headless.frames)
            headless.ms[headless.n] = (double)(SDL_GetTicksNS() - last_ticks) / 1e6;
        if (++headless.n >= headless.frames) {
            running = false;
            if (!screenshot && SDL_getenv("ISO_SCREENSHOT"))
                screenshot = SDL_strdup(SDL_getenv("ISO_SCREENSHOT"));
            if (headless.bench && headless.ms && headless.n > 1) {
                // The first frame includes loading, so it is left out.
                int n = headless.n - 1;
                SDL_qsort(headless.ms + 1, (size_t)n, sizeof *headless.ms, by_value);
                printf("%d frames: median %.2f ms, p99 %.2f ms, max %.2f ms, %d blocks in %d chunks\n", n,
                       headless.ms[1 + n / 2], headless.ms[1 + n * 99 / 100], headless.ms[n], s.instances, s.drawn);
            }
        }
    }
    if (screenshot) {
        if (!render_save_png(screenshot, width, height))
            SDL_Log("iso: cannot save %s: %s", screenshot, SDL_GetError());
        SDL_free(screenshot);
        screenshot = NULL;
    }
    if (!headless.on)
        SDL_GL_SwapWindow(window);
}

// A game that creates no world gets the generated one.
static void ensure_world(void)
{
    if (is_open && !have_world)
        iso_world_natural(42);
}

// Shows something sensible until the game moves the camera itself.
static void place_camera(void)
{
    view_pending = false;
    if (cam.placed)
        return;
    int x = 0, y = 0;
    if (map_world()->kind == WORLD_NATURAL)
        iso_find_land(&x, &y);
    iso_camera((float)x, (float)y, iso_ground(x, y));
    cam.placed = false;
}

bool iso_frame(void)
{
    if (!is_open)
        return false;
    ensure_world();
    if (view_pending)
        place_camera();
    if (started)
        finish_frame();
    if (!running)
        return false;
    poll_input();
    if (!running)
        return false;

    Uint64 t = SDL_GetTicksNS();
    double real = started ? (double)(t - last_ticks) / 1e9 : 0;
    last_ticks = t;
    if (headless.on)
        real = started ? 1.0 / 60 : 0;
    started = true;
    dt = (float)SDL_min(real, 0.1);
    now_time += (double)dt;
    if (real > 0)
        fps = fps > 0 ? fps + ((float)(1 / real) - fps) * 0.05f : (float)(1 / real);

    entity_update(dt);
    update_camera();
    audio_update();
    return true;
}

void iso_quit(void) { running = false; }

void iso_close(void)
{
    if (!is_open)
        return;
    is_open = have_world = view_pending = false;
    block_count = ISO_BUILTIN_BLOCKS;
    entity_quit();
    audio_quit();
    if (gl) {
        stream_quit();
        draw_quit();
        render_quit();
        SDL_GL_DestroyContext(gl);
    }
    map_quit();
    SDL_free(headless.ms);
    headless.ms = NULL;
    SDL_free(screenshot);
    screenshot = NULL;
    SDL_DestroyWindow(window);
    window = NULL;
    gl = NULL;
    SDL_Quit();
}

float iso_dt(void) { return dt; }
float iso_time(void) { return (float)now_time; }
float iso_fps(void) { return fps; }
int iso_width(void) { return width; }
int iso_height(void) { return height; }

void iso_fullscreen(bool on)
{
    if (window && !headless.on)
        SDL_SetWindowFullscreen(window, on);
}

void iso_screenshot(const char *path)
{
    SDL_free(screenshot);
    screenshot = SDL_strdup(path);
}

float iso_random(float lo, float hi) { return lo + (hi - lo) * SDL_randf(); }

// ---------------------------------------------------------------- world

IsoBlock iso_block(IsoBlockDef d)
{
    if (have_world) {
        SDL_Log("iso: call iso_block() before creating the world");
        return ISO_AIR;
    }
    if (block_count >= 255 || d.tile < 0 || d.tile > 255) {
        SDL_Log("iso: %s", block_count >= 255 ? "too many block types" : "iso_block: bad tile index");
        return ISO_AIR;
    }
    if (!d.tint.r && !d.tint.g && !d.tint.b && !d.tint.a)
        d.tint = ISO_WHITE;
    float k = (d.brightness > 0 ? d.brightness : 1) * 128 / 255;
    world_blocks[block_count] = (BlockLook){
        .tile = (uint8_t)d.tile,
        .tint = { (uint8_t)SDL_min(255, (float)d.tint.r * k + 0.5f), (uint8_t)SDL_min(255, (float)d.tint.g * k + 0.5f),
                  (uint8_t)SDL_min(255, (float)d.tint.b * k + 0.5f) },
        .passable = d.passable || d.liquid,
        .see_through = d.see_through,
        .liquid = d.liquid,
    };
    return (IsoBlock)block_count++;
}

static void set_world(WorldDesc w)
{
    if (!is_open) {
        SDL_Log("iso: call iso_open() before creating a world");
        return;
    }
    have_world = view_pending = true;
    map_reset(&w);
    stream_reset();
}

void iso_world_natural(uint32_t seed) { set_world((WorldDesc){ .kind = WORLD_NATURAL, .seed = seed }); }
void iso_world_empty(void) { set_world((WorldDesc){ .kind = WORLD_EMPTY }); }

void iso_world_flat(int h, IsoBlock b)
{
    set_world((WorldDesc){ .kind = WORLD_FLAT, .flat_height = SDL_clamp(h, 0, ISO_HEIGHT), .flat_block = b });
}

void iso_world_custom(IsoColumnFn fn, void *user)
{
    if (fn)
        set_world((WorldDesc){ .kind = WORLD_CUSTOM, .fn = fn, .user = user });
}

float iso_noise(uint32_t seed, float x, float y) { return world_noise(seed, (double)x, (double)y); }

IsoBlock iso_get(int x, int y, int z)
{
    ensure_world();
    return is_open ? map_get(x, y, z) : ISO_AIR;
}

bool iso_set(int x, int y, int z, IsoBlock b)
{
    ensure_world();
    return is_open && map_set(x, y, z, b, stream_touch);
}

bool iso_solid(int x, int y, int z) { return !world_blocks[iso_get(x, y, z)].passable; }

void iso_fill(int x0, int y0, int z0, int x1, int y1, int z1, IsoBlock b)
{
    for (int x = SDL_min(x0, x1); x <= SDL_max(x0, x1); x++)
        for (int y = SDL_min(y0, y1); y <= SDL_max(y0, y1); y++)
            for (int z = SDL_min(z0, z1); z <= SDL_max(z0, z1); z++)
                iso_set(x, y, z, b);
}

float iso_ground(int x, int y)
{
    for (int z = ISO_HEIGHT - 1; z >= 0; z--) {
        const BlockLook *b = &world_blocks[iso_get(x, y, z)];
        if (!b->passable || b->liquid)
            return (float)(z + 1);
    }
    return 0;
}

static bool is_land(int x, int y)
{
    int z = (int)iso_ground(x, y);
    IsoBlock b = z > 0 ? iso_get(x, y, z - 1) : ISO_AIR;
    if (b == ISO_AIR || world_blocks[b].liquid || b == ISO_LOG || b == ISO_CACTUS)
        return false;
    for (int k = 0; k < 4; k++) {         // not below a tree, no cliff beside it
        IsoBlock over = iso_get(x, y, z + k);
        if (over != ISO_AIR && over != ISO_TUFT && over != ISO_FLOWER)
            return false;
        if (fabsf(iso_ground(x + (k == 0) - (k == 1), y + (k == 2) - (k == 3)) - (float)z) > 1)
            return false;
    }
    for (int k = 1; k < 12; k++)          // nothing between it and the viewer
        if (iso_get(x + k, y + k, z + k) != ISO_AIR || iso_get(x + k, y + k, z + k + 1) != ISO_AIR)
            return false;
    return true;
}

void iso_find_land(int *x, int *y)
{
    int x0 = *x, y0 = *y;
    for (int r = 0; r < 3000; r += 1 + r / 16)
        for (int i = 0; i < (r ? 12 : 1); i++) {
            float a = (float)(i + r) * 0.5235988f;
            int px = x0 + (int)((float)r * cosf(a)), py = y0 + (int)((float)r * sinf(a));
            if (is_land(px, py)) {
                *x = px;
                *y = py;
                return;
            }
        }
}

bool iso_save(const char *path)
{
    ensure_world();
    if (is_open && map_save(path))
        return true;
    SDL_Log("iso: cannot save %s: %s", path, SDL_GetError());
    return false;
}

bool iso_load(const char *path)
{
    if (is_open && map_load(path)) {
        have_world = view_pending = true;
        stream_reset();
        return true;
    }
    SDL_Log("iso: cannot load %s: %s", path, SDL_GetError());
    return false;
}
