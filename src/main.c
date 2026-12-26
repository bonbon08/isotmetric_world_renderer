#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "render.h"
#include "stream.h"
#include "world.h"

static const float zooms[] = { 0.5f, 1, 2, 3, 4, 5, 6, 8 };

typedef struct {
    double x, y;        // centre of the screen in unzoomed pixels
    int zoom;           // index into zooms
    int w, h;           // drawable size in pixels
} Camera;

typedef struct {
    uint32_t seed;
    bool have_seed, have_pos;
    int x, y, zoom, w, h, bench;
    const char *shot;
} Options;

static View camera_view(const Camera *c)
{
    // Snap to whole screen pixels to keep the pixel art crisp.
    double z = (double)zooms[c->zoom];
    double left = round(c->x * z - c->w / 2.0) / z, top = round(c->y * z - c->h / 2.0) / z;
    return (View){ left, top, left + c->w / z, top + c->h / z };
}

static void camera_goto(Camera *c, uint32_t seed, int x, int y)
{
    int h = world_height(seed, x, y);
    c->x = 8.0 * ((double)x - y);
    c->y = 4.0 * ((double)x + y) - 8.0 * SDL_max(h, SEA);
}

// Changes the zoom by `steps`, keeping the point under (px, py) in place.
static void camera_zoom(Camera *c, int steps, double px, double py)
{
    int next = SDL_clamp(c->zoom + steps, 0, (int)SDL_arraysize(zooms) - 1);
    while (!stream_fits(c->w / (double)zooms[next], c->h / (double)zooms[next])
           && next < (int)SDL_arraysize(zooms) - 1)
        next++;
    double k = 1 / (double)zooms[c->zoom] - 1 / (double)zooms[next];
    c->x += (px - c->w / 2.0) * k;
    c->y += (py - c->h / 2.0) * k;
    c->zoom = next;
}

static StreamStats draw(const Camera *cam, const View *v)
{
    render_begin(cam->w, cam->h, zooms[cam->zoom]);
    return stream_draw(v, zooms[cam->zoom]);
}

static StreamStats load_view(const Camera *cam)
{
    View v = camera_view(cam);
    for (;;) {
        stream_update(&v);
        StreamStats s = draw(cam, &v);
        if (s.complete)
            return s;
        SDL_Delay(1);
    }
}

static int SDLCALL by_value(const void *a, const void *b)
{
    double x = *(const double *)a, y = *(const double *)b;
    return (x > y) - (x < y);
}

// Renders offscreen: a screenshot, a benchmark flight, or both.
static int run_offscreen(const Options *o, Camera *cam)
{
    if (!render_offscreen(cam->w, cam->h)) {
        SDL_Log("%s", SDL_GetError());
        return 1;
    }
    Uint64 t0 = SDL_GetTicksNS();
    StreamStats s = load_view(cam);
    printf("first view: %.1f ms, %d chunks drawn, %d blocks drawn\n",
           (double)(SDL_GetTicksNS() - t0) / 1e6, s.drawn, s.instances);

    if (o->shot && !render_save_png(o->shot, cam->w, cam->h)) {
        SDL_Log("%s", SDL_GetError());
        return 1;
    }
    if (o->bench > 0) {
        double *ms = SDL_malloc((size_t)o->bench * sizeof *ms), sum = 0;
        if (!ms)
            return 1;
        int incomplete = 0;
        for (int i = 0; i < o->bench; i++) {
            Uint64 t = SDL_GetTicksNS();
            cam->x += 12 / (double)zooms[cam->zoom];
            cam->y += 6 / (double)zooms[cam->zoom];
            View v = camera_view(cam);
            stream_update(&v);
            incomplete += !draw(cam, &v).complete;
            render_finish();
            ms[i] = (double)(SDL_GetTicksNS() - t) / 1e6;
            sum += ms[i];
        }
        SDL_qsort(ms, (size_t)o->bench, sizeof *ms, by_value);
        printf("%d frames: mean %.2f ms, median %.2f ms, p99 %.2f ms, max %.2f ms, %d with missing chunks\n",
               o->bench, sum / o->bench, ms[o->bench / 2], ms[o->bench * 99 / 100], ms[o->bench - 1], incomplete);
        SDL_free(ms);
    }
    return 0;
}

static void run_window(SDL_Window *win, Camera *cam, uint32_t seed)
{
    bool running = true, dirty = true, dragging = false, moving = false;
    Uint64 last = SDL_GetTicksNS(), title_time = 0;
    int frames = 0;

    while (running) {
        // Sleep while there is nothing to do instead of redrawing the same image.
        SDL_Event ev;
        bool got = dirty || moving ? SDL_PollEvent(&ev) : SDL_WaitEvent(&ev);
        if (!dirty && !moving)
            last = SDL_GetTicksNS();
        for (; got; got = SDL_PollEvent(&ev)) {
            float density = SDL_GetWindowPixelDensity(win);
            double z = (double)zooms[cam->zoom];
            switch (ev.type) {
            case SDL_EVENT_QUIT:
                running = false;
                break;
            case SDL_EVENT_WINDOW_EXPOSED:
                dirty = true;
                break;
            case SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED:
                cam->w = SDL_max(ev.window.data1, 1);
                cam->h = SDL_max(ev.window.data2, 1);
                camera_zoom(cam, 0, cam->w / 2.0, cam->h / 2.0);
                dirty = true;
                break;
            case SDL_EVENT_MOUSE_BUTTON_DOWN:
            case SDL_EVENT_MOUSE_BUTTON_UP:
                if (ev.button.button == SDL_BUTTON_LEFT)
                    dragging = ev.button.down;
                break;
            case SDL_EVENT_MOUSE_MOTION:
                if (dragging) {
                    cam->x -= (double)(ev.motion.xrel * density) / z;
                    cam->y -= (double)(ev.motion.yrel * density) / z;
                    dirty = true;
                }
                break;
            case SDL_EVENT_MOUSE_WHEEL:
                if (ev.wheel.integer_y) {
                    camera_zoom(cam, SDL_clamp(ev.wheel.integer_y, -1, 1),
                                (double)(ev.wheel.mouse_x * density), (double)(ev.wheel.mouse_y * density));
                    dirty = true;
                }
                break;
            case SDL_EVENT_KEY_DOWN:
                if (ev.key.repeat)
                    break;
                if (ev.key.key == SDLK_ESCAPE) {
                    running = false;
                } else if (ev.key.key == SDLK_PLUS || ev.key.key == SDLK_KP_PLUS || ev.key.key == SDLK_EQUALS) {
                    camera_zoom(cam, 1, cam->w / 2.0, cam->h / 2.0);
                    dirty = true;
                } else if (ev.key.key == SDLK_MINUS || ev.key.key == SDLK_KP_MINUS) {
                    camera_zoom(cam, -1, cam->w / 2.0, cam->h / 2.0);
                    dirty = true;
                } else if (ev.key.key == SDLK_F11) {
                    SDL_SetWindowFullscreen(win, !(SDL_GetWindowFlags(win) & SDL_WINDOW_FULLSCREEN));
                } else if (ev.key.key == SDLK_R) {
                    int x, y;
                    seed = SDL_rand_bits();
                    stream_reseed(seed);
                    world_find_spawn(seed, &x, &y);
                    camera_goto(cam, seed, x, y);
                    printf("seed %u\n", seed);
                    dirty = true;
                }
                break;
            default:    // includes the wake event: stream_update below handles it
                break;
            }
        }

        const bool *key = SDL_GetKeyboardState(NULL);
        int dx = (key[SDL_SCANCODE_D] || key[SDL_SCANCODE_RIGHT]) - (key[SDL_SCANCODE_A] || key[SDL_SCANCODE_LEFT]);
        int dy = (key[SDL_SCANCODE_S] || key[SDL_SCANCODE_DOWN]) - (key[SDL_SCANCODE_W] || key[SDL_SCANCODE_UP]);
        Uint64 now = SDL_GetTicksNS();
        double dt = SDL_min((double)(now - last) / 1e9, 0.1);
        last = now;
        moving = dx || dy;
        if (moving) {
            double speed = (SDL_GetModState() & SDL_KMOD_SHIFT ? 2400 : 800) * dt / (double)zooms[cam->zoom];
            cam->x += dx * speed;
            cam->y += dy * speed;
            dirty = true;
        }

        View v = camera_view(cam);
        dirty |= stream_update(&v);
        if (!dirty)
            continue;
        StreamStats s = draw(cam, &v);
        SDL_GL_SwapWindow(win);
        dirty = false;

        frames++;
        if (now - title_time > 500000000u) {
            char title[160];
            SDL_snprintf(title, sizeof title, "Isometric Renderer - seed %u - %.0f fps - %d/%d chunks - %d blocks",
                         seed, frames * 1e9 / (double)(now - title_time), s.drawn, s.loaded, s.instances);
            SDL_SetWindowTitle(win, title);
            title_time = now;
            frames = 0;
        }
    }
}

static void usage(void)
{
    puts("usage: iso_world [--seed N] [--pos X Y] [--zoom 0.5|1|2|3|4|5|6|8] [--size W H]\n"
         "                 [--screenshot FILE.png] [--bench FRAMES]");
}

static bool parse(int argc, char **argv, Options *o)
{
    for (int i = 1; i < argc; i++) {
        const char *a = argv[i];
        int left = argc - i - 1;
        if (!strcmp(a, "--seed") && left >= 1) {
            o->seed = (uint32_t)strtoul(argv[++i], NULL, 10);
            o->have_seed = true;
        } else if (!strcmp(a, "--pos") && left >= 2) {
            o->x = atoi(argv[++i]);
            o->y = atoi(argv[++i]);
            o->have_pos = true;
        } else if (!strcmp(a, "--zoom") && left >= 1) {
            double z = atof(argv[++i]);
            o->zoom = -1;
            for (int k = 0; k < (int)SDL_arraysize(zooms); k++)
                if (fabs((double)zooms[k] - z) < 1e-6)
                    o->zoom = k;
            if (o->zoom < 0)
                return false;
        } else if (!strcmp(a, "--size") && left >= 2) {
            o->w = atoi(argv[++i]);
            o->h = atoi(argv[++i]);
            if (o->w < 1 || o->h < 1 || o->w > 16384 || o->h > 16384)
                return false;
        } else if (!strcmp(a, "--screenshot") && left >= 1) {
            o->shot = argv[++i];
        } else if (!strcmp(a, "--bench") && left >= 1) {
            if ((o->bench = atoi(argv[++i])) < 1)
                return false;
        } else {
            return false;
        }
    }
    return true;
}

int main(int argc, char **argv)
{
    Options o = { .zoom = 2, .w = 1280, .h = 720 };
    if (!parse(argc, argv, &o)) {
        usage();
        return 2;
    }
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        SDL_Log("SDL: %s", SDL_GetError());
        return 1;
    }
    if (!o.have_seed)
        o.seed = SDL_rand_bits();
    printf("seed %u\n", o.seed);

    bool offscreen = o.shot || o.bench;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_Window *win = SDL_CreateWindow("Isometric Renderer", offscreen ? 64 : o.w, offscreen ? 64 : o.h,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | (offscreen ? SDL_WINDOW_HIDDEN : 0));
    SDL_GLContext gl = win ? SDL_GL_CreateContext(win) : NULL;
    char tiles[4096];
    SDL_snprintf(tiles, sizeof tiles, "%sdata/3Dblox.png", SDL_GetBasePath());
    Uint32 wake = SDL_RegisterEvents(1);
    if (!gl || !render_init(tiles) || !stream_init(o.seed, wake)) {
        SDL_Log("startup failed: %s", SDL_GetError());
        return 1;
    }

    Camera cam = { .zoom = o.zoom, .w = o.w, .h = o.h };
    if (!offscreen)
        SDL_GetWindowSizeInPixels(win, &cam.w, &cam.h);
    camera_zoom(&cam, 0, cam.w / 2.0, cam.h / 2.0);
    if (!o.have_pos)
        world_find_spawn(o.seed, &o.x, &o.y);
    camera_goto(&cam, o.seed, o.x, o.y);

    int status = 0;
    if (offscreen) {
        status = run_offscreen(&o, &cam);
    } else {
        if (!SDL_GL_SetSwapInterval(-1))
            SDL_GL_SetSwapInterval(1);
        run_window(win, &cam, o.seed);
    }

    stream_quit();
    render_quit();
    SDL_GL_DestroyContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return status;
}
