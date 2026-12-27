// OpenGL 3.3 renderer: instanced chunks, and triangles for everything else.
// Depth is x + y + z of a point: that grows towards the viewer.
#ifndef RENDER_H_
#define RENDER_H_

#include <SDL3/SDL_surface.h>
#include "world.h"

enum { ATLAS = 2048 };                        // size of the shared picture

typedef struct { unsigned vao, vbo; } Mesh;   // zero means "none"

typedef struct {
    float x, y, depth;                        // screen pixels
    float u, v;                               // atlas texels
    IsoColor color;
} Vertex;

typedef enum {
    PASS_SHADOWS,      // tested against depth, not written to it
    PASS_COVERED,      // only where hidden, faint
    PASS_SPRITES,
    PASS_UI,           // on top of everything, not affected by light
} Pass;

bool render_init(void);
void render_quit(void);

// Both take RGBA32 surfaces. Tiles: index of the first one or -1.
int  render_add_tiles(SDL_Surface *img);
bool render_add_image(SDL_Surface *img, int *x, int *y);

Mesh render_upload(const Instance *inst, int count);
void render_free(Mesh *m);

void render_begin(int width, int height, float zoom, IsoColor sky, IsoColor light);
// (x, y): position of the chunk origin on screen, in pixels.
void render_chunk(Mesh m, int count, float x, float y, float depth0);
void render_triangles(const Vertex *v, int count, Pass pass);

// Offscreen target for screenshots, tests and benchmarks.
bool render_offscreen(int width, int height);
void render_finish(void);
bool render_save_png(const char *path, int width, int height);

#endif
