// iso - a small isometric block game engine for C.
//
//     #include "iso.h"
//
//     int main(void)
//     {
//         iso_open("My game", 1280, 720);
//         while (iso_frame())
//             iso_mouse_camera(ISO_MOUSE_LEFT);
//         iso_close();
//     }
//
// This shows a generated landscape of tiles and nothing else. Call
// iso_world_empty() for a blank one; entities appear only if you iso_spawn()
// them.
//
// World units are blocks: x runs to the lower right of the screen, y to the
// lower left, z up. Screen units are pixels from the top left corner.
// Unless noted otherwise, call everything from the main thread.
#ifndef ISO_H_
#define ISO_H_

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#if defined(__GNUC__)
#define ISO_PRINTF(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define ISO_PRINTF(fmt, args)
#endif

// ----------------------------------------------------------------- colours

typedef struct { uint8_t r, g, b, a; } IsoColor;

static inline IsoColor iso_rgb(int r, int g, int b)
{
    IsoColor c = { (uint8_t)r, (uint8_t)g, (uint8_t)b, 255 };
    return c;
}

static inline IsoColor iso_rgba(int r, int g, int b, int a)
{
    IsoColor c = { (uint8_t)r, (uint8_t)g, (uint8_t)b, (uint8_t)a };
    return c;
}

#define ISO_WHITE  iso_rgb(255, 255, 255)
#define ISO_BLACK  iso_rgb(0, 0, 0)
#define ISO_RED    iso_rgb(230, 60, 60)
#define ISO_GREEN  iso_rgb(90, 200, 90)
#define ISO_BLUE   iso_rgb(80, 140, 240)
#define ISO_YELLOW iso_rgb(250, 210, 70)

// --------------------------------------------------------------- game loop

// Opens the window. Returns false and logs the reason on failure.
bool  iso_open(const char *title, int width, int height);
// Shows the finished frame and starts the next one: `while (iso_frame())`.
// Returns false once the window was closed or iso_quit() was called.
bool  iso_frame(void);
void  iso_quit(void);
void  iso_close(void);

float iso_dt(void);          // seconds since the last frame, at most 0.1
float iso_time(void);        // seconds since the first frame
float iso_fps(void);
int   iso_width(void);       // window size in pixels
int   iso_height(void);
void  iso_fullscreen(bool on);
void  iso_screenshot(const char *png_path);   // saves this frame once it is finished

float iso_random(float lo, float hi);         // lo <= result < hi

// ------------------------------------------------------------------ blocks

enum { ISO_HEIGHT = 80, ISO_SEA = 18 };       // world height; sea level z

typedef uint8_t IsoBlock;

enum {
    ISO_AIR, ISO_GRASS, ISO_DIRT, ISO_STONE, ISO_SAND, ISO_SNOW, ISO_WATER,
    ISO_ICE, ISO_LOG, ISO_LEAVES, ISO_LEAVES_AUTUMN, ISO_PINE, ISO_PINE_SNOW,
    ISO_CACTUS, ISO_TUFT, ISO_FLOWER, ISO_DEADBUSH, ISO_FARMLAND,
    ISO_FARMLAND_WET, ISO_ORANGE, ISO_STRIPED, ISO_WHEAT, ISO_FRAME,
    ISO_BUILTIN_BLOCKS
};

typedef struct {
    int tile;                // index of the 16x16 picture, see iso_tiles()
    IsoColor tint;           // multiplies the picture; {0} means unchanged
    float brightness;        // extra factor up to 2; 0 means 1
    bool passable;           // entities can walk through it
    bool see_through;        // the picture has holes or is not a full cube
    bool liquid;             // entities float in it (implies passable)
} IsoBlockDef;

// Adds the tiles of a PNG whose size is a multiple of 16 and returns the
// index of the first one, or -1. Tiles count left to right, top to bottom.
int      iso_tiles(const char *png_path);
// Creates a new block type. Must be called before the world is created.
// Returns ISO_AIR on failure.
IsoBlock iso_block(IsoBlockDef def);

// ------------------------------------------------------------------- world

// Creating a world replaces the current one and forgets all changes to it.
// If you create none, you get iso_world_natural(42).
void iso_world_natural(uint32_t seed);
void iso_world_flat(int height, IsoBlock block);   // top surface at z = height
void iso_world_empty(void);                        // blank, just the sky colour

// Your own generator. It fills one column, column[0] is the bottom; all
// blocks start as air. It is called from several threads at once and must
// give the same result every time for the same x, y.
typedef void (*IsoColumnFn)(int x, int y, IsoBlock column[ISO_HEIGHT], void *user);
void iso_world_custom(IsoColumnFn fn, void *user);
// Smooth noise in about -1..1 for generators; safe to call from any thread.
float iso_noise(uint32_t seed, float x, float y);

IsoBlock iso_get(int x, int y, int z);
bool     iso_set(int x, int y, int z, IsoBlock block);   // false if outside
void     iso_fill(int x0, int y0, int z0, int x1, int y1, int z1, IsoBlock block);
bool     iso_solid(int x, int y, int z);
float    iso_ground(int x, int y);        // z to stand on in this column
void     iso_find_land(int *x, int *y);   // closest open, visible ground

// Saves the kind of world, its seed and all changed blocks, not entities.
// Custom worlds must be created again with the same function before loading.
bool iso_save(const char *path);
bool iso_load(const char *path);

// ----------------------------------------------------------------- sprites

typedef int IsoSprite;       // 0 is invalid and draws nothing

IsoSprite iso_sprite(const char *png_path);
// A picture made of equally sized frames, left to right, top to bottom.
IsoSprite iso_sprite_sheet(const char *png_path, int frame_width, int frame_height);
// Pixel art from text: one string per row, one character per pixel. The
// palette lists characters and colours, e.g. "r=e04040 w=ffffff"; all other
// characters are transparent. Rows of all `frames` follow each other.
IsoSprite iso_sprite_text(const char *palette, int frames, int rows, const char *const *pixels);
IsoSprite iso_sprite_block(IsoBlock block);   // a cube that looks like a block

// ---------------------------------------------------------------- entities

typedef struct IsoEntity {
    float x, y, z;           // centre of the feet
    float vx, vy, vz;        // blocks per second
    float radius, height;    // collision box; default from the sprite
    int kind;                // free for you: ENEMY, COIN, ...
    void *data;              // free for you
    int hp;                  // free for you
    float timer;             // free for you; counts down to 0 by itself

    IsoSprite sprite;
    float frame;             // current frame of the sprite
    float scale;             // default 1
    IsoColor color;          // multiplies the sprite, default white
    bool flip;               // mirrored
    bool hidden;
    bool no_shadow;
    bool xray;               // shine through when covered by the world

    float gravity;           // default 25, 0 to fly
    float bounce;            // 0 stops at walls and floors, 1 bounces fully
    int step;                // height walked up without jumping, default 1
    bool ghost;              // moves through blocks
    bool on_ground, hit_wall, in_liquid;   // set by the engine

    struct {                 // engine internals
        int index, anim_first, anim_count;
        float anim_fps, draw_z;
        bool dead;
    } priv;
} IsoEntity;

// Creates an entity standing on the ground. The pointer stays valid until
// the end of the frame in which the entity is removed.
IsoEntity *iso_spawn(IsoSprite sprite, float x, float y);
void       iso_remove(IsoEntity *e);
void       iso_remove_all(void);
int        iso_count(int kind);

// Loops over entities: `iso_each(e, COIN) { e->hidden = true; }`
#define ISO_ANY (-1)
#define iso_each(e, kind) \
    for (IsoEntity *e = iso_next(0, kind); e; e = iso_next(e, kind))
IsoEntity *iso_next(const IsoEntity *after, int kind);

void iso_walk(IsoEntity *e, float speed);     // steer with WASD / arrow keys
bool iso_jump(IsoEntity *e, float height);    // false in mid-air
void iso_go_to(IsoEntity *e, float x, float y, float speed);   // straight line
void iso_animate(IsoEntity *e, int first, int count, float fps);

float      iso_distance(const IsoEntity *a, const IsoEntity *b);
bool       iso_overlap(const IsoEntity *a, const IsoEntity *b);
IsoEntity *iso_touch(const IsoEntity *e, int kind);   // some overlapping one
IsoEntity *iso_nearest(const IsoEntity *e, int kind, float max_distance);

// ------------------------------------------------------------------ camera

// Until you move the camera, it looks at land close to 0, 0.

void  iso_follow(const IsoEntity *e);         // NULL stops following
void  iso_camera(float x, float y, float z);  // look at a point
void  iso_camera_move(float dx, float dy);    // by screen pixels
void  iso_zoom(float zoom);                   // 0.5, 1, 2, 3, 4, 5, 6 or 8
void  iso_zoom_step(int steps);               // in (+) or out (-)
float iso_get_zoom(void);
// Ready-made mouse control, call it every frame: drag with this mouse
// button to move, turn the wheel to zoom. While following an entity it only zooms.
void  iso_mouse_camera(int button);
void  iso_light(IsoColor c);                  // tints the world, e.g. night
void  iso_sky(IsoColor c);                    // background

// ------------------------------------------------------------------- input

// Keys are lower case characters ('a', '1', ' ') or one of these.
enum {
    ISO_ENTER = 13, ISO_ESCAPE = 27, ISO_TAB = 9, ISO_BACKSPACE = 8,
    ISO_LEFT = 256, ISO_RIGHT, ISO_UP, ISO_DOWN, ISO_SHIFT, ISO_CTRL, ISO_ALT,
    ISO_F1, ISO_F2, ISO_F3, ISO_F4, ISO_F5, ISO_F6,
    ISO_F7, ISO_F8, ISO_F9, ISO_F10, ISO_F11, ISO_F12,
    ISO_MOUSE_LEFT, ISO_MOUSE_MIDDLE, ISO_MOUSE_RIGHT,
    ISO_KEY_COUNT
};

bool  iso_down(int key);         // held
bool  iso_pressed(int key);      // went down this frame
bool  iso_released(int key);     // went up this frame
float iso_mouse_x(void);
float iso_mouse_y(void);
float iso_mouse_dx(void);        // movement since the last frame
float iso_mouse_dy(void);
int   iso_wheel(void);           // wheel steps this frame, up is positive

typedef struct {
    int x, y, z;                 // the block under the mouse
    int nx, ny, nz;              // the free cell in front of the face hit
    IsoBlock block;
} IsoHit;

bool iso_pick(IsoHit *hit);      // false if the mouse points at the sky
// The cell of layer z whose top is under the mouse. Works without any blocks,
// so it can place the first tiles in an empty world.
void iso_mouse_cell(int z, int *x, int *y);

// ---------------------------------------------- drawing on top of the world

// These last for one frame, so call them every frame.
void  iso_text(float x, float y, float size, IsoColor c, const char *fmt, ...) ISO_PRINTF(5, 6);
float iso_text_width(float size, const char *text);
void  iso_rect(float x, float y, float w, float h, IsoColor c);
void  iso_image(IsoSprite s, int frame, float x, float y, float scale);
bool  iso_button(float x, float y, float w, float h, const char *label);   // true when clicked
// Screen position of a point in the world, e.g. for name tags.
void  iso_project(float x, float y, float z, float *sx, float *sy);
// Outline around a block cell.
void  iso_mark(int x, int y, int z, IsoColor c);

// ------------------------------------------------------------------- sound

typedef int IsoSound;            // 0 is invalid and plays nothing

IsoSound iso_sound(const char *wav_path);
IsoSound iso_tone(float from_hz, float to_hz, float seconds);   // retro beep
void     iso_play(IsoSound s, float volume);                    // 0..1
void     iso_music(IsoSound s, float volume);                   // loops; 0 stops

#ifdef __cplusplus
}
#endif

#endif
