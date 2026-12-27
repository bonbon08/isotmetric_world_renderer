// Keeps the chunks around the camera loaded. Worker threads generate them,
// the main thread owns the chunk table and everything that touches OpenGL.
#ifndef STREAM_H_
#define STREAM_H_

#include <stdbool.h>

// The world as seen by the camera: the area left..right, top..bottom in
// unzoomed pixels, where block (x, y, z) sits at (8(x - y), 4(x + y) - 8z).
typedef struct { double left, top, right, bottom; } View;

typedef struct {
    int loaded, drawn, instances;
    bool complete;            // every chunk in view is loaded
} StreamStats;

bool stream_init(void);
void stream_quit(void);
void stream_reset(void);              // the world was replaced
void stream_touch(int cx, int cy);    // blocks in or next to this chunk changed

// Whether a view of this size (unzoomed pixels) fits the chunk table.
bool stream_fits(double view_width, double view_height);

// Takes in finished chunks, rebuilds changed ones and requests missing ones.
void stream_update(const View *v);
// `depth0` is the x + y + z that ends up in the middle of the depth range.
StreamStats stream_draw(const View *v, float zoom, double depth0);

#endif
