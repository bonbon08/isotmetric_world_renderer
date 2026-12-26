// Instanced OpenGL 3.3 renderer for chunk meshes.
#ifndef RENDER_H_
#define RENDER_H_

#include <stdbool.h>
#include "world.h"

typedef struct { unsigned vao, vbo; } Mesh;   // zero means "none"

bool render_init(const char *tiles_png);
void render_quit(void);

Mesh render_upload(const Instance *inst, int count);
void render_free(Mesh *m);

void render_begin(int width, int height, float zoom);
// (x, y): position of the chunk origin on screen, in pixels.
void render_chunk(Mesh m, int count, float x, float y);

// Offscreen target for screenshots and benchmarks.
bool render_offscreen(int width, int height);
void render_finish(void);
bool render_save_png(const char *path, int width, int height);

#endif
