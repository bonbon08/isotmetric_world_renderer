// Entities: movement, collisions with blocks, and queries.
#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>

#include "engine.h"
#include "map.h"

static IsoEntity **list;
static int count, cap;

IsoEntity *iso_spawn(IsoSprite sprite, float x, float y)
{
    if (count == cap) {
        int n = cap ? cap * 2 : 64;
        IsoEntity **grown = SDL_realloc(list, (size_t)n * sizeof *list);
        if (!grown)
            abort();
        list = grown;
        cap = n;
    }
    IsoEntity *e = SDL_calloc(1, sizeof *e);
    if (!e)
        abort();
    const Picture *p = draw_picture(sprite);
    e->x = x;
    e->y = y;
    e->z = e->priv.draw_z = iso_ground((int)floorf(x), (int)floorf(y));
    e->radius = 0.3f;
    e->height = 1;
    if (p) {
        e->radius = p->cube ? 0.45f : SDL_clamp((float)p->w / 40, 0.15f, 0.45f);
        e->height = p->cube ? 0.95f : SDL_max((float)p->h / 8 - 0.1f, 0.3f);
    }
    e->sprite = sprite;
    e->scale = 1;
    e->color = ISO_WHITE;
    e->gravity = 25;
    e->step = 1;
    e->on_ground = true;
    e->priv.index = count;
    list[count++] = e;
    return e;
}

void iso_remove(IsoEntity *e)
{
    if (e)
        e->priv.dead = true;              // freed at the start of the next frame
}

void iso_remove_all(void)
{
    for (int i = 0; i < count; i++)
        list[i]->priv.dead = true;
}

IsoEntity *iso_next(const IsoEntity *after, int kind)
{
    for (int i = after ? after->priv.index + 1 : 0; i < count; i++)
        if (!list[i]->priv.dead && (kind == ISO_ANY || list[i]->kind == kind))
            return list[i];
    return NULL;
}

int iso_count(int kind)
{
    int n = 0;
    iso_each(e, kind)
        n++;
    return n;
}

// ------------------------------------------------------------- movement

static bool blocked(const IsoEntity *e, float x, float y, float z)
{
    // The small margin keeps a box from touching the block it rests against.
    const float m = 0.001f;
    int x0 = (int)floorf(x - e->radius + m), x1 = (int)floorf(x + e->radius - m);
    int y0 = (int)floorf(y - e->radius + m), y1 = (int)floorf(y + e->radius - m);
    int z0 = (int)floorf(z + m), z1 = (int)floorf(z + e->height - m);
    for (int i = x0; i <= x1; i++)
        for (int j = y0; j <= y1; j++)
            for (int k = z0; k <= z1; k++)
                if (iso_solid(i, j, k))
                    return true;
    return false;
}

static void bounce(const IsoEntity *e, float *v)
{
    *v = fabsf(*v) * e->bounce > 0.5f ? -*v * e->bounce : 0;
}

static void move_sideways(IsoEntity *e, float *pos, float *v, float d)
{
    float old = *pos;
    *pos += d;
    if (!blocked(e, e->x, e->y, e->z))
        return;
    if (e->on_ground)
        for (int s = 1; s <= e->step; s++) {
            float z = floorf(e->z + 0.001f) + (float)s;
            if (!blocked(e, e->x, e->y, z)) {
                e->z = z;
                return;
            }
        }
    // Slide up to the face of the block.
    float edge = d > 0 ? floorf(*pos + e->radius) - e->radius : floorf(*pos - e->radius) + 1 + e->radius;
    *pos = edge;
    if ((edge - old) * d < 0 || fabsf(edge - old) > fabsf(d) + 0.002f || blocked(e, e->x, e->y, e->z))
        *pos = old;
    e->hit_wall = true;
    bounce(e, v);
}

static void move_vertical(IsoEntity *e, float d)
{
    float old = e->z;
    e->z += d;
    if (!blocked(e, e->x, e->y, e->z)) {
        e->on_ground = false;
        return;
    }
    if (d <= 0) {
        e->z = floorf(e->z) + 1;
        // Rough landing: only stand once the bouncing has died down.
        bounce(e, &e->vz);
        e->on_ground = e->vz == 0;
    } else {
        e->z = floorf(e->z + e->height) - e->height;
        e->vz = 0;
    }
    if (fabsf(e->z - old) > fabsf(d) + 0.002f)
        e->z = old;                       // was already inside a block
}

static void step(IsoEntity *e, float dt)
{
    if (e->ghost) {
        e->vz -= e->gravity * dt;
        e->x += e->vx * dt;
        e->y += e->vy * dt;
        e->z += e->vz * dt;
        e->on_ground = e->hit_wall = e->in_liquid = false;
        return;
    }
    int bx = (int)floorf(e->x), by = (int)floorf(e->y);
    e->in_liquid = world_blocks[map_get(bx, by, (int)floorf(e->z + 0.4f))].liquid;
    if (e->in_liquid && e->gravity > 0) {
        // Float up until only the feet are under water.
        e->vz += (2.5f - e->vz) * SDL_min(1, 6 * dt);
    } else {
        e->vz -= e->gravity * dt;
    }

    // Short enough steps that nothing can pass through a block.
    float far = SDL_max(fabsf(e->vz), SDL_max(fabsf(e->vx), fabsf(e->vy))) * dt;
    int n = (int)SDL_clamp(ceilf(far / 0.4f), 1.0f, 100.0f);
    float t = dt / (float)n;
    e->hit_wall = false;
    for (int i = 0; i < n; i++) {
        if (e->vx != 0)
            move_sideways(e, &e->x, &e->vx, e->vx * t);
        if (e->vy != 0)
            move_sideways(e, &e->y, &e->vy, e->vy * t);
        move_vertical(e, e->vz * t);
    }
    // Swimmers can jump out of the water.
    bool shallow = world_blocks[map_get(bx, by, (int)floorf(e->z))].liquid;
    if (shallow && e->gravity > 0 && e->vz <= 2.5f)
        e->on_ground = true;
}

void entity_update(float dt)
{
    int n = 0;
    for (int i = 0; i < count; i++) {
        IsoEntity *e = list[i];
        if (e->priv.dead) {
            camera_forget(e);
            SDL_free(e);
            continue;
        }
        e->priv.index = n;
        list[n++] = e;

        step(e, dt);
        e->timer = SDL_max(0, e->timer - dt);
        if (e->priv.anim_fps > 0) {
            float end = (float)(e->priv.anim_first + e->priv.anim_count);
            e->frame += e->priv.anim_fps * dt;
            if (e->frame >= end || e->frame < (float)e->priv.anim_first)
                e->frame = (float)e->priv.anim_first + fmodf(SDL_max(0, e->frame - end), (float)e->priv.anim_count);
        }
        // Glide up and down single blocks instead of snapping.
        float gap = e->z - e->priv.draw_z;
        if (e->on_ground && fabsf(gap) < 1.6f)
            e->priv.draw_z += gap * SDL_min(1, 18 * dt);
        else
            e->priv.draw_z = e->z;
    }
    count = n;
}

void entity_draw(void)
{
    iso_each(e, ISO_ANY) {
        if (e->hidden)
            continue;
        double z = (double)(fabsf(e->z - e->priv.draw_z) < 1.6f ? e->priv.draw_z : e->z);
        draw_sprite(e->sprite, (int)e->frame, (double)e->x, (double)e->y, z, e->scale, e->flip, e->color, e->xray);
        if (e->no_shadow || e->color.a < 128)
            continue;
        int bx = (int)floorf(e->x), by = (int)floorf(e->y), k = (int)floorf(e->z + 0.01f) - 1;
        for (int i = 0; i < 16 && k >= 0; i++, k--)
            if (iso_solid(bx, by, k) || world_blocks[map_get(bx, by, k)].liquid) {
                draw_shadow((double)e->x, (double)e->y, k + 1, e->radius * e->scale);
                break;
            }
    }
}

void entity_quit(void)
{
    for (int i = 0; i < count; i++)
        SDL_free(list[i]);
    SDL_free(list);
    list = NULL;
    count = cap = 0;
}

// -------------------------------------------------------------- helpers

void iso_walk(IsoEntity *e, float speed)
{
    int right = (iso_down('d') || iso_down(ISO_RIGHT)) - (iso_down('a') || iso_down(ISO_LEFT));
    int down = (iso_down('s') || iso_down(ISO_DOWN)) - (iso_down('w') || iso_down(ISO_UP));
    float dx = (float)(right + down), dy = (float)(down - right), len = sqrtf(dx * dx + dy * dy);
    e->vx = len > 0 ? dx / len * speed : 0;
    e->vy = len > 0 ? dy / len * speed : 0;
    if (right)
        e->flip = right < 0;
}

bool iso_jump(IsoEntity *e, float height)
{
    if (!e->on_ground)
        return false;
    e->vz = sqrtf(2 * SDL_max(e->gravity, 0) * height);
    e->on_ground = false;
    return true;
}

void iso_go_to(IsoEntity *e, float x, float y, float speed)
{
    float dx = x - e->x, dy = y - e->y, len = sqrtf(dx * dx + dy * dy);
    if (len < 0.05f) {
        e->vx = e->vy = 0;
        return;
    }
    // Slow down in time to not run past the target.
    float dt = iso_dt();
    if (dt > 0)
        speed = SDL_min(speed, len / dt);
    e->vx = dx / len * speed;
    e->vy = dy / len * speed;
    if (fabsf(dx - dy) > 0.1f)
        e->flip = dx < dy;
}

void iso_animate(IsoEntity *e, int first, int n, float fps)
{
    if (e->priv.anim_first != first || e->priv.anim_count != n)
        e->frame = (float)first;
    e->priv.anim_first = first;
    e->priv.anim_count = SDL_max(n, 1);
    e->priv.anim_fps = fps;
}

float iso_distance(const IsoEntity *a, const IsoEntity *b)
{
    float dx = a->x - b->x, dy = a->y - b->y, dz = a->z - b->z;
    return sqrtf(dx * dx + dy * dy + dz * dz);
}

bool iso_overlap(const IsoEntity *a, const IsoEntity *b)
{
    float r = a->radius + b->radius;
    return fabsf(a->x - b->x) < r && fabsf(a->y - b->y) < r
        && a->z < b->z + b->height && b->z < a->z + a->height;
}

IsoEntity *iso_touch(const IsoEntity *e, int kind)
{
    iso_each(o, kind)
        if (o != e && iso_overlap(e, o))
            return o;
    return NULL;
}

IsoEntity *iso_nearest(const IsoEntity *e, int kind, float max)
{
    IsoEntity *best = NULL;
    iso_each(o, kind) {
        float d = iso_distance(e, o);
        if (o != e && d <= max) {
            max = d;
            best = o;
        }
    }
    return best;
}
