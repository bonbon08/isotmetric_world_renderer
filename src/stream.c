#include "stream.h"

#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "map.h"
#include "render.h"

// Chunks live in a table that wraps around in both directions, so a lookup is
// one array access. It works as long as the loaded area spans < TABLE chunks.
enum {
    TABLE = 128,
    PREFETCH = 3,             // diagonals of chunks loaded beyond the view
    KEEP = 8,                 // diagonals kept beyond the view
    MAX_WORKERS = 8,
    UPLOADS_PER_FRAME = 96,
};

typedef enum { EMPTY, REQUESTED, READY } State;

typedef struct {
    int cx, cy;
    State state;
    bool changed;             // edited since it was requested or built
    int count;
    uint8_t zmin, zmax;
    Mesh mesh;
} Chunk;

typedef struct { int cx, cy; float distance; } Job;

typedef struct Result {
    struct Result *next;
    int cx, cy, count;
    uint32_t epoch;
    Instance inst[];
} Result;

// Chunks by screen diagonal: d = cx + cy runs down, e = cx - cy to the right.
typedef struct { int d0, d1, e0, e1; } Range;

static Chunk table[TABLE][TABLE];
static Range requested;
static bool have_requested;
static int loaded;

static SDL_Thread *workers[MAX_WORKERS];
static int worker_count;

static SDL_Mutex *lock;       // guards everything below
static SDL_Condition *has_jobs;
static Job jobs[TABLE * TABLE];   // sorted far to near, workers take the last
static int job_count;
static Result *results, **results_tail = &results;
static uint32_t epoch;
static bool quitting;

static int changed_count;     // READY chunks with `changed` set
static Instance *scratch;     // for rebuilding on the main thread

static inline Chunk *slot(int cx, int cy) { return &table[cy & (TABLE - 1)][cx & (TABLE - 1)]; }

static int SDLCALL worker(void *unused)
{
    (void)unused;
    SDL_SetCurrentThreadPriority(SDL_THREAD_PRIORITY_LOW);
    ChunkBlocks *blocks = SDL_malloc(sizeof *blocks);
    Instance *inst = SDL_malloc(MAX_INSTANCES * sizeof *inst);
    if (!blocks || !inst)
        abort();

    SDL_LockMutex(lock);
    for (;;) {
        while (!job_count && !quitting)
            SDL_WaitCondition(has_jobs, lock);
        if (quitting)
            break;
        Job job = jobs[--job_count];
        uint32_t ep = epoch;
        SDL_UnlockMutex(lock);

        WorldDesc w = map_build(job.cx, job.cy, blocks);
        int n = world_mesh(&w, job.cx, job.cy, blocks, inst);
        Result *r = SDL_malloc(sizeof *r + (size_t)n * sizeof *inst);
        if (!r)
            abort();
        *r = (Result){ .cx = job.cx, .cy = job.cy, .count = n, .epoch = ep };
        memcpy(r->inst, inst, (size_t)n * sizeof *inst);

        SDL_LockMutex(lock);
        *results_tail = r;
        results_tail = &r->next;
    }
    SDL_UnlockMutex(lock);
    SDL_free(blocks);
    SDL_free(inst);
    return 0;
}

bool stream_init(void)
{
    quitting = false;
    scratch = SDL_malloc(MAX_INSTANCES * sizeof *scratch);
    lock = SDL_CreateMutex();
    has_jobs = SDL_CreateCondition();
    if (!lock || !has_jobs || !scratch)
        return false;
    int n = SDL_clamp(SDL_GetNumLogicalCPUCores() - 1, 1, MAX_WORKERS);
    for (int i = 0; i < n; i++) {
        if (!(workers[worker_count] = SDL_CreateThread(worker, "chunks", NULL)))
            break;
        worker_count++;
    }
    return worker_count > 0;
}

static void unload(Chunk *c)
{
    if (c->state == READY) {
        loaded--;
        changed_count -= c->changed;
    }
    c->changed = false;
    render_free(&c->mesh);
    c->state = EMPTY;
}

static void free_results(Result *r)
{
    while (r) {
        Result *next = r->next;
        SDL_free(r);
        r = next;
    }
}

static void unload_all(void)
{
    for (int i = 0; i < TABLE * TABLE; i++)
        unload(&table[0][0] + i);
}

void stream_quit(void)
{
    if (!lock)
        return;
    SDL_LockMutex(lock);
    quitting = true;
    SDL_BroadcastCondition(has_jobs);
    SDL_UnlockMutex(lock);
    for (int i = 0; i < worker_count; i++)
        SDL_WaitThread(workers[i], NULL);
    worker_count = job_count = 0;
    free_results(results);
    results = NULL;
    results_tail = &results;
    unload_all();
    have_requested = false;
    SDL_free(scratch);
    scratch = NULL;
    SDL_DestroyCondition(has_jobs);
    SDL_DestroyMutex(lock);
    lock = NULL;
}

void stream_reset(void)
{
    SDL_LockMutex(lock);
    epoch++;                  // chunks still being generated become stale
    job_count = 0;
    SDL_UnlockMutex(lock);
    unload_all();
    have_requested = false;
}

// A chunk covers 128 * e +- 128 horizontally and, over all possible heights,
// 64 * d - 8 * ISO_HEIGHT .. 64 * d + 128 vertically.
static Range visible_range(const View *v)
{
    return (Range){
        .d0 = (int)floor(v->top / 64) - 1,
        .d1 = (int)ceil((v->bottom + 8 * ISO_HEIGHT) / 64),
        .e0 = (int)floor(v->left / 128),
        .e1 = (int)ceil(v->right / 128),
    };
}

static Range grow(Range r, int n)
{
    return (Range){ r.d0 - n, r.d1 + n, r.e0 - n, r.e1 + n };
}

static bool inside(Range r, int cx, int cy)
{
    int d = cx + cy, e = cx - cy;
    return d >= r.d0 && d <= r.d1 && e >= r.e0 && e <= r.e1;
}

bool stream_fits(double w, double h)
{
    double diagonals = h / 64 + ISO_HEIGHT / 8.0 + 3 + w / 128 + 2;
    return diagonals / 2 + 2 * KEEP < TABLE;
}

static int SDLCALL far_first(const void *a, const void *b)
{
    float x = ((const Job *)a)->distance, y = ((const Job *)b)->distance;
    return (x < y) - (x > y);
}

static void request_missing(Range view)
{
    Range want = grow(view, PREFETCH), keep = grow(view, KEEP);

    for (int i = 0; i < TABLE * TABLE; i++) {
        Chunk *c = &table[0][0] + i;
        if (c->state == READY && !inside(keep, c->cx, c->cy))
            unload(c);
    }

    SDL_LockMutex(lock);
    // Drop jobs nobody started yet; the ones still needed are added again.
    for (int i = 0; i < job_count; i++) {
        Chunk *c = slot(jobs[i].cx, jobs[i].cy);
        if (c->state == REQUESTED && c->cx == jobs[i].cx && c->cy == jobs[i].cy)
            c->state = EMPTY;
    }
    job_count = 0;

    float dm = (float)(view.d0 + view.d1) / 2, em = (float)(view.e0 + view.e1) / 2;
    for (int d = want.d0; d <= want.d1; d++)
        for (int e = want.e0 + ((d ^ want.e0) & 1); e <= want.e1; e += 2) {
            int cx = (d + e) / 2, cy = (d - e) / 2;
            Chunk *c = slot(cx, cy);
            if (c->state != EMPTY && c->cx == cx && c->cy == cy)
                continue;
            unload(c);
            c->cx = cx;
            c->cy = cy;
            c->state = REQUESTED;
            float dy = ((float)d - dm) * 64, dx = ((float)e - em) * 128;
            float far = inside(view, cx, cy) ? 0 : 1e12f;   // visible ones first
            jobs[job_count++] = (Job){ cx, cy, dx * dx + dy * dy + far };
        }
    SDL_qsort(jobs, (size_t)job_count, sizeof *jobs, far_first);
    SDL_BroadcastCondition(has_jobs);
    SDL_UnlockMutex(lock);
}

static void set_mesh(Chunk *c, const Instance *inst, int count)
{
    c->zmin = 255;
    c->zmax = 0;
    for (int i = 0; i < count; i++) {
        c->zmin = SDL_min(c->zmin, inst[i].z);
        c->zmax = SDL_max(c->zmax, inst[i].z);
    }
    render_free(&c->mesh);
    c->count = count;
    if (count)
        c->mesh = render_upload(inst, count);
}

static void take_results(void)
{
    // Detach a bounded batch so a burst of chunks cannot stall a frame.
    SDL_LockMutex(lock);
    Result *batch = results, **end = &batch;
    for (int i = 0; i < UPLOADS_PER_FRAME && *end; i++)
        end = &(*end)->next;
    results = *end;
    *end = NULL;
    if (!results)
        results_tail = &results;
    uint32_t ep = epoch;
    SDL_UnlockMutex(lock);

    for (Result *r = batch; r; r = r->next) {
        Chunk *c = slot(r->cx, r->cy);
        if (r->epoch != ep || c->state != REQUESTED || c->cx != r->cx || c->cy != r->cy)
            continue;
        set_mesh(c, r->inst, r->count);
        c->state = READY;
        loaded++;
        changed_count += c->changed;
    }
    free_results(batch);
}

void stream_touch(int cx, int cy)
{
    Chunk *c = slot(cx, cy);
    if (c->state == EMPTY || c->changed || c->cx != cx || c->cy != cy)
        return;
    c->changed = true;
    changed_count += c->state == READY;
}

// Done right away rather than by a worker, so edits show without a delay.
static void rebuild_changed(void)
{
    for (int i = 0; changed_count && i < TABLE * TABLE; i++) {
        Chunk *c = &table[0][0] + i;
        if (c->state != READY || !c->changed)
            continue;
        int n = world_mesh(map_world(), c->cx, c->cy, map_chunk(c->cx, c->cy), scratch);
        set_mesh(c, scratch, n);
        c->changed = false;
        changed_count--;
    }
}

void stream_update(const View *v)
{
    Range r = visible_range(v);
    if (!have_requested || memcmp(&r, &requested, sizeof r)) {
        requested = r;
        have_requested = true;
        request_missing(r);
    }
    take_results();
    rebuild_changed();
}

StreamStats stream_draw(const View *v, float zoom, double depth0)
{
    StreamStats s = { .loaded = loaded, .complete = true };
    Range r = visible_range(v);

    // Walking the diagonals downwards is back to front. Chunks on the same
    // diagonal never overlap, so no sorting is needed.
    for (int d = r.d0; d <= r.d1; d++)
        for (int e = r.e0 + ((d ^ r.e0) & 1); e <= r.e1; e += 2) {
            int cx = (d + e) / 2, cy = (d - e) / 2;
            const Chunk *c = slot(cx, cy);
            if (c->state != READY || c->cx != cx || c->cy != cy) {
                s.complete = false;
                continue;
            }
            double x = 128.0 * e, y = 64.0 * d;
            if (!c->count || y + 128 - 8 * c->zmin <= v->top || y - 8 - 8 * c->zmax >= v->bottom)
                continue;
            render_chunk(c->mesh, c->count,
                         (float)((x - v->left) * (double)zoom), (float)((y - v->top) * (double)zoom),
                         (float)(CHUNK * (double)d - depth0));
            s.drawn++;
            s.instances += c->count;
        }
    return s;
}
