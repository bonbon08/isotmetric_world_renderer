// Shared between the engine's own source files.
#ifndef ENGINE_H_
#define ENGINE_H_

#include "iso.h"

// iso.c
void camera_forget(const IsoEntity *e);         // e is about to be freed

// draw.c
typedef struct { int x, y, w, h, frames, cols; bool cube; } Picture;
bool draw_init(void);
void draw_quit(void);
const Picture *draw_picture(IsoSprite s);       // NULL if invalid
// (left, top): the screen corner in unzoomed pixels.
void draw_camera(double left, double top, float zoom, double depth0);
void draw_sprite(IsoSprite s, int frame, double x, double y, double z,
                 float scale, bool flip, IsoColor c, bool xray);
void draw_shadow(double x, double y, double z, float radius);
void draw_flush(void);

// entity.c
void entity_update(float dt);
void entity_draw(void);
void entity_quit(void);

// audio.c
void audio_update(void);
void audio_quit(void);

#endif
