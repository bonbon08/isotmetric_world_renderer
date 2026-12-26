// Keeps the chunks around the camera loaded. Worker threads generate them,
// the main thread owns the chunk table and everything that touches OpenGL.
#ifndef STREAM_H_
#define STREAM_H_

#include <stdbool.h>
#include <stdint.h>

// The world as seen by the camera: the area left..right, top..bottom in
// unzoomed pixels, where block (x, y, z) sits at (8(x - y), 4(x + y) - 8z).
typedef struct { double left, top, right, bottom; } View;

typedef struct {
    int loaded, drawn, instances;
    bool complete;            // every chunk in view is loaded
} StreamStats;

// `wake_event` is an SDL event type pushed when finished chunks are waiting.
bool stream_init(uint32_t seed, uint32_t wake_event);
void stream_quit(void);
void stream_reseed(uint32_t seed);

// Whether a view of this size (unzoomed pixels) fits the chunk table.
bool stream_fits(double view_width, double view_height);

// Takes in finished chunks and requests missing ones. Returns true if there
// is something new to draw.
bool stream_update(const View *v);
StreamStats stream_draw(const View *v, float zoom);

#endif
