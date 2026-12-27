// Runs the public API without a window. Argument: a directory for files.
#include "iso.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failed;

#define CHECK(cond) \
    do { if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failed++; } } while (0)

static bool near(float a, float b) { return fabsf(a - b) < 0.02f; }
static void frames(int n) { while (n-- && iso_frame()) {} }

static void stairs(int x, int y, IsoBlock *column, void *user)
{
    (void)y;
    int h = x < 0 ? 1 : x > 20 ? 21 : x + 1;
    memset(column, *(IsoBlock *)user, (size_t)h);
}

static void test_blocks(const char *file)
{
    iso_world_flat(5, ISO_STONE);
    CHECK(iso_get(0, 0, 4) == ISO_STONE && iso_get(0, 0, 5) == ISO_AIR);
    CHECK(iso_get(0, 0, -1) == ISO_AIR && iso_get(0, 0, ISO_HEIGHT) == ISO_AIR);
    CHECK(!iso_set(0, 0, ISO_HEIGHT, ISO_STONE) && !iso_set(0, 0, -1, ISO_STONE));
    CHECK(iso_ground(3, 3) == 5);
    // Around chunk borders, on both sides of zero, and far away.
    static const int at[] = { -17, -16, -1, 0, 15, 16, 100000 };
    for (int i = 0; i < 7; i++)
        for (int j = 0; j < 7; j++)
            CHECK(iso_set(at[i], at[j], 10 + i, ISO_SAND));
    iso_fill(2, 2, 2, 4, 4, 4, ISO_AIR);
    CHECK(iso_ground(3, 3) == 2);
    CHECK(iso_save(file));

    iso_world_natural(9);
    CHECK(iso_get(0, 0, 0) == ISO_STONE || iso_get(0, 0, 0) == ISO_DIRT || iso_get(0, 0, 0) == ISO_SAND);
    CHECK(iso_load(file));
    for (int i = 0; i < 7; i++)
        for (int j = 0; j < 7; j++)
            CHECK(iso_get(at[i], at[j], 10 + i) == ISO_SAND);
    CHECK(iso_get(3, 3, 3) == ISO_AIR && iso_get(5, 3, 3) == ISO_STONE);

    // A cut off file is refused and the world stays as it is.
    FILE *f = fopen(file, "rb"), *g;
    char buf[64], bad[600];
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    snprintf(bad, sizeof bad, "%s.bad", file);
    g = fopen(bad, "wb");
    fwrite(buf, 1, n, g);
    fclose(g);
    CHECK(!iso_load(bad));
    CHECK(iso_get(0, 0, 13) == ISO_SAND);
    remove(bad);
    remove(file);
}

static void test_movement(void)
{
    iso_world_flat(5, ISO_STONE);
    iso_fill(6, -20, 5, 6, 20, 5, ISO_STONE);      // one block high: walk up
    iso_fill(9, -20, 5, 9, 20, 9, ISO_STONE);      // a wall
    IsoEntity *e = iso_spawn(0, 0.5f, 0.5f);
    CHECK(near(e->z, 5));
    frames(5);
    CHECK(e->on_ground && near(e->z, 5));

    CHECK(iso_jump(e, 2));
    CHECK(!iso_jump(e, 2));
    float top = 0;
    for (int i = 0; i < 90 && iso_frame(); i++)
        top = fmaxf(top, e->z);
    CHECK(top > 6.7f && top < 7.05f);
    CHECK(e->on_ground && near(e->z, 5));

    float highest = 0;
    for (int i = 0; i < 180; i++) {
        e->vx = 5;
        frames(1);
        highest = fmaxf(highest, e->z);
    }
    CHECK(near(highest, 6));
    CHECK(near(e->x, 9 - e->radius) && e->hit_wall && near(e->z, 5));

    e->vx = -5;                                     // step 0 cannot climb
    e->step = 0;
    frames(120);
    CHECK(near(e->x, 7 + e->radius));

    e->x = 0;                                       // too fast to skip a wall
    e->z = 30;
    e->vz = -500;
    frames(10);
    CHECK(near(e->z, 5));

    IsoEntity *ball = iso_spawn(0, 0.5f, 8.5f);
    ball->z = 15;
    ball->bounce = 0.5f;
    frames(400);
    CHECK(ball->on_ground && near(ball->z, 5));

    iso_fill(-8, -8, 2, -2, -2, 4, ISO_WATER);
    IsoEntity *swimmer = iso_spawn(0, -5, -5);
    swimmer->z = 2;
    frames(200);
    CHECK(swimmer->z > 4 && swimmer->z < 5.1f);
    iso_remove_all();
    frames(1);
    CHECK(iso_count(ISO_ANY) == 0);
}

static void test_entities(void)
{
    enum { COIN = 1, ENEMY };
    iso_world_flat(5, ISO_STONE);
    IsoEntity *hero = iso_spawn(0, 0, 0);
    for (int i = 0; i < 100; i++)
        iso_spawn(0, (float)i, 0)->kind = i % 2 ? COIN : ENEMY;
    CHECK(iso_count(COIN) == 50 && iso_count(ISO_ANY) == 101);
    CHECK(iso_touch(hero, ENEMY) && !iso_touch(hero, COIN));
    IsoEntity *c = iso_nearest(hero, COIN, 10);
    CHECK(c && near(c->x, 1));
    iso_each(e, COIN)
        iso_remove(e);
    CHECK(iso_count(COIN) == 0);
    frames(1);
    CHECK(iso_count(ENEMY) == 50 && iso_next(0, ISO_ANY) == hero);

    iso_follow(hero);
    iso_remove(hero);
    frames(3);                                      // must not follow freed memory
    iso_remove_all();
    frames(1);
}

static void test_custom_world(void)
{
    static IsoBlock b;
    b = ISO_SNOW;
    CHECK(iso_block((IsoBlockDef){ .tile = 5 }) == ISO_AIR);   // too late now
    iso_world_custom(stairs, &b);
    CHECK(iso_ground(10, 3) == 11 && iso_get(10, 3, 10) == ISO_SNOW);
    IsoEntity *e = iso_spawn(0, 0.5f, 0.5f);
    for (int i = 0; i < 200; i++) {
        e->vx = 5;
        frames(1);
    }
    CHECK(near(e->z, iso_ground((int)e->x, 0)));
    iso_remove(e);
}

int main(int argc, char **argv)
{
    char file[512];
    snprintf(file, sizeof file, "%s/test_save.iso", argc > 1 ? argv[1] : ".");
    if (!getenv("ISO_FRAMES")) {
        puts("set ISO_FRAMES to run without a window");
        return 2;
    }
    // Without any setup: generated land in view and no entities.
    CHECK(iso_open("default", 320, 200));
    frames(2);
    CHECK(iso_count(ISO_ANY) == 0);
    int lx = 0, ly = 0;
    iso_find_land(&lx, &ly);
    CHECK(iso_get(lx, ly, 0) != ISO_AIR);
    float cx, cy;
    iso_project((float)lx, (float)ly, iso_ground(lx, ly), &cx, &cy);
    CHECK(fabsf(cx - 160) < 2 && fabsf(cy - 100) < 2);
    CHECK(iso_block((IsoBlockDef){ .tile = 5 }) == ISO_AIR);    // the world exists
    iso_close();

    CHECK(iso_open("test", 320, 200));
    iso_zoom(1);

    // Pictures from text, blocks and nowhere.
    static const char *const px[] = { "rr", "r ", " r", "rr" };
    CHECK(iso_sprite_text("r=ff0000", 2, 2, px) > 0);
    CHECK(iso_sprite("does-not-exist.png") == 0);
    CHECK(iso_block((IsoBlockDef){ .tile = 5, .tint = ISO_RED }) == ISO_BUILTIN_BLOCKS);
    CHECK(iso_sprite_block(ISO_STONE) > 0);
    CHECK(near(iso_text_width(8, "ab\nabc\xC3\xA4"), 32));

    test_blocks(file);
    test_movement();
    test_entities();
    test_custom_world();

    // The mouse is in the corner: whatever it points at must project there.
    iso_world_flat(5, ISO_STONE);
    iso_camera(40, 7, 5);
    IsoHit hit;
    CHECK(iso_pick(&hit) && hit.z == 4 && hit.nz == 5);
    float sx, sy;
    iso_project((float)hit.x + 0.5f, (float)hit.y + 0.5f, 5, &sx, &sy);
    CHECK(fabsf(sx) <= 8 && fabsf(sy) <= 4);
    int mx, my;                                     // agrees with iso_pick
    iso_mouse_cell(4, &mx, &my);
    CHECK(mx == hit.x && my == hit.y);
    iso_world_empty();
    CHECK(!iso_pick(&hit));
    iso_mouse_cell(-3, &mx, &my);
    iso_mouse_cell(0, &mx, &my);
    iso_project((float)mx + 0.5f, (float)my + 0.5f, 1, &sx, &sy);
    CHECK(fabsf(sx) <= 8 && fabsf(sy) <= 4);
    iso_set(mx, my, 0, ISO_STONE);                  // a tile placed there is hit
    CHECK(iso_pick(&hit) && hit.x == mx && hit.y == my && hit.z == 0);

    iso_quit();
    CHECK(!iso_frame());
    iso_close();
    puts(failed ? "test_engine: FAILED" : "test_engine: ok");
    return failed != 0;
}
