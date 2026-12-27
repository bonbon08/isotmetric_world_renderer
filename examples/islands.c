// A complete little game: collect all coins, avoid or stomp the slimes.
#include "iso.h"

#include <math.h>
#include <stdio.h>
#include <time.h>

enum { HERO = 1, COIN, SLIME, SPARK };
enum { COINS = 20, SLIMES = 14 };

static const char *const hero_px[] = {
    // standing
    "  hhhh  ", " hhhhhh ", " hsssss ", " sskssk ", " ssssss ", "  ssss  ", " bbbbbb ",
    "sbbbbbbs", "sbbbbbbs", " bbbbbb ", " pppppp ", " pp  pp ", " kk  kk ",
    // step left
    "  hhhh  ", " hhhhhh ", " hsssss ", " sskssk ", " ssssss ", "  ssss  ", " bbbbbb ",
    " bbbbbbs", "sbbbbbb ", " bbbbbb ", " pppppp ", " pp  kk ", " kk     ",
    // step right
    "  hhhh  ", " hhhhhh ", " hsssss ", " sskssk ", " ssssss ", "  ssss  ", " bbbbbb ",
    "sbbbbbb ", " bbbbbbs", " bbbbbb ", " pppppp ", " kk  pp ", "     kk ",
};

static const char *const coin_px[] = {
    " yyyy ", "yywwyy", "ywyyoy", "ywyyoy", "yyooyy", " yyyy ",
    "  yy  ", " ywyy ", " ywoy ", " ywoy ", " yyoy ", "  yy  ",
    "  yy  ", "  yy  ", "  yy  ", "  yy  ", "  yy  ", "  yy  ",
    "  yy  ", " yywy ", " yowy ", " yowy ", " yoyy ", "  yy  ",
};

static const char *const slime_px[] = {
    "   gggg   ", "  gGGggg  ", " gGggggdg ", " ggkggkdg ", "gggkggkddg", "gggggggddg", " dddddddd ",
    "          ", "  gggggg  ", " gGGgggdg ", "gGgkggkddg", "gggkggkddg", "ggggggdddg", "dddddddddd",
};

static const char *const spark_px[] = { "yy", "yy" };

static IsoSprite hero_s, coin_s, slime_s, spark_s;
static IsoSound jump_snd, coin_snd, hurt_snd, stomp_snd, win_snd;

// Spawns something on open land around the start.
static IsoEntity *scatter(IsoSprite s, int kind, float cx, float cy, float min, float max)
{
    float a = iso_random(0, 6.283f), r = iso_random(min, max);
    int x = (int)(cx + r * cosf(a)), y = (int)(cy + r * sinf(a));
    iso_find_land(&x, &y);
    IsoEntity *e = iso_spawn(s, (float)x + 0.5f, (float)y + 0.5f);
    e->kind = kind;
    return e;
}

static void sparks(const IsoEntity *at, IsoColor c)
{
    for (int i = 0; i < 12; i++) {
        IsoEntity *e = iso_spawn(spark_s, at->x, at->y);
        e->kind = SPARK;
        e->z = at->z + 0.5f;
        e->vx = iso_random(-4, 4);
        e->vy = iso_random(-4, 4);
        e->vz = iso_random(3, 8);
        e->bounce = 0.5f;
        e->color = c;
        e->timer = iso_random(0.4f, 0.9f);
        e->no_shadow = true;
    }
}

static IsoEntity *new_game(uint32_t seed)
{
    iso_remove_all();
    iso_world_natural(seed);
    int x = 0, y = 0;
    iso_find_land(&x, &y);
    IsoEntity *hero = iso_spawn(hero_s, (float)x + 0.5f, (float)y + 0.5f);
    hero->kind = HERO;
    hero->hp = 3;
    hero->xray = true;
    iso_follow(hero);
    for (int i = 0; i < COINS; i++)
        iso_animate(scatter(coin_s, COIN, hero->x, hero->y, 6, 45), 0, 4, 8);
    for (int i = 0; i < SLIMES; i++)
        scatter(slime_s, SLIME, hero->x, hero->y, 12, 45);
    return hero;
}

static void update_slime(IsoEntity *e, const IsoEntity *hero)
{
    e->frame = e->on_ground && e->timer < 0.15f ? 1 : 0;      // duck before jumping
    if (!e->on_ground)
        return;
    e->vx = e->vy = 0;
    if (e->timer > 0)
        return;
    e->timer = iso_random(0.6f, 1.4f);
    if (iso_distance(e, hero) < 9)
        iso_go_to(e, hero->x, hero->y, 3.5f);
    else
        iso_go_to(e, e->x + iso_random(-5, 5), e->y + iso_random(-5, 5), 2);
    iso_jump(e, 1.2f);
}

int main(void)
{
    if (!iso_open("Islands", 1280, 720))
        return 1;
    hero_s = iso_sprite_text("h=6b4226 s=f0c8a0 k=302030 b=3c78d8 p=3a3f5c", 3, 13, hero_px);
    coin_s = iso_sprite_text("y=ffd83c w=fff6b0 o=d89a20", 4, 6, coin_px);
    slime_s = iso_sprite_text("g=c050d8 G=eeb0ff d=8030a0 k=201028", 2, 7, slime_px);
    spark_s = iso_sprite_text("y=ffffff", 1, 2, spark_px);
    jump_snd = iso_tone(260, 520, 0.12f);
    coin_snd = iso_tone(900, 1500, 0.15f);
    hurt_snd = iso_tone(300, 80, 0.3f);
    stomp_snd = iso_tone(180, 60, 0.15f);
    win_snd = iso_tone(400, 1600, 0.6f);

    uint32_t seed = (uint32_t)time(NULL);
    IsoEntity *hero = new_game(seed);
    float start = 0, end = 0, hurt = 0;

    while (iso_frame()) {
        int left = iso_count(COIN);
        bool over = hero->hp <= 0 || left == 0;

        if (!over) {
            end = iso_time() - start;
            iso_walk(hero, iso_down(ISO_SHIFT) ? 7.5f : 5);
            if (hero->vx != 0 || hero->vy != 0)
                iso_animate(hero, 1, 2, 8);
            else
                iso_animate(hero, 0, 1, 0);
            if (iso_pressed(' ') && iso_jump(hero, 1.8f))
                iso_play(jump_snd, 0.4f);
        } else {
            hero->vx = hero->vy = 0;
        }

        IsoEntity *coin = iso_touch(hero, COIN);
        if (coin) {
            sparks(coin, ISO_YELLOW);
            iso_remove(coin);
            iso_play(left == 1 ? win_snd : coin_snd, 0.5f);
        }

        hurt -= iso_dt();
        IsoEntity *slime = iso_touch(hero, SLIME);
        if (slime && !over) {
            if (hero->vz < -1 && hero->z > slime->z + 0.2f) {
                sparks(slime, iso_rgb(200, 90, 220));
                iso_remove(slime);
                hero->vz = 8;
                iso_play(stomp_snd, 0.6f);
            } else if (hurt <= 0) {
                hero->hp--;
                hurt = 1.5f;
                iso_play(hurt_snd, 0.6f);
            }
        }
        hero->hidden = hurt > 0 && !over && (int)(hurt * 12) % 2;

        iso_each(e, SLIME)
            update_slime(e, hero);
        iso_each(e, SPARK)
            if (e->timer <= 0)
                iso_remove(e);

        // Point to the closest coin.
        IsoEntity *next = iso_nearest(hero, COIN, 1000);
        if (next && !over) {
            float hx, hy, cx, cy;
            iso_project(hero->x, hero->y, hero->z + 0.8f, &hx, &hy);
            iso_project(next->x, next->y, next->z + 0.4f, &cx, &cy);
            float dx = cx - hx, dy = cy - hy, len = sqrtf(dx * dx + dy * dy);
            if (len > 160)
                for (int i = 0; i < 3; i++) {
                    float d = 70 + 12 * (float)i, s = 9 - 2 * (float)i;
                    iso_rect(hx + dx / len * d - s / 2, hy + dy / len * d - s / 2, s, s, ISO_YELLOW);
                }
        }

        iso_zoom_step(iso_wheel());
        iso_image(coin_s, 0, 14, 12, 4);
        iso_text(46, 16, 16, ISO_WHITE, "%d / %d", COINS - left, COINS);
        for (int i = 0; i < 3; i++)
            iso_rect(14 + 22 * (float)i, 46, 16, 16, i < hero->hp ? ISO_RED : iso_rgba(0, 0, 0, 120));
        iso_text((float)iso_width() - 110, 16, 16, ISO_WHITE, "%5.1f", (double)end);

        if (over) {
            float mx = (float)iso_width() / 2, my = (float)iso_height() / 2;
            const char *msg = left ? "Game over" : "All coins found!";
            iso_rect(mx - 220, my - 90, 440, 180, iso_rgba(20, 25, 45, 220));
            iso_text(mx - iso_text_width(24, msg) / 2, my - 60, 24, left ? ISO_RED : ISO_YELLOW, "%s", msg);
            if (iso_button(mx - 100, my + 5, 200, 48, "Play again") || iso_pressed(ISO_ENTER)) {
                hero = new_game(++seed);
                start = iso_time();
                hurt = 0;
            }
        }
        if (iso_pressed(ISO_ESCAPE))
            iso_quit();
    }
    iso_close();
    return 0;
}
