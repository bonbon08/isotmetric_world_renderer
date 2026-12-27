# Anleitung: dein erstes Spiel

Am Ende hast du ein kleines Spiel, in dem eine Figur Münzen sammelt. Du
brauchst nur Grundkenntnisse in C. Lege die Datei `examples/meinspiel.c` an
und starte sie nach jedem Schritt mit:

```sh
make run GAME=meinspiel
```

## 1. Fenster und Welt

```c
#include "iso.h"

int main(void)
{
    if (!iso_open("Mein Spiel", 1280, 720))
        return 1;
    iso_world_natural(42);

    while (iso_frame()) {
        // Hier steht, was in jedem Bild passiert.
    }
    iso_close();
    return 0;
}
```

`iso_frame()` zeigt das fertige Bild an und beginnt das nächste. Die Funktion
gibt `false` zurück, sobald das Fenster geschlossen wird. Die Zahl 42 ist der
**Seed**: Derselbe Seed ergibt immer dieselbe Welt.

## 2. Eine Figur

Bilder kannst du als PNG laden (`iso_sprite("held.png")`) oder direkt im Code
malen. Beim Malen ist jedes Zeichen ein Pixel, und die Palette ordnet den
Zeichen Farben zu. Alle übrigen Zeichen, hier das Leerzeichen, sind
durchsichtig.

```c
#include "iso.h"

static const char *const held_bild[] = {
    "  hhhh  ",
    " hhhhhh ",
    " hsssss ",
    " sskssk ",
    " ssssss ",
    " bbbbbb ",
    "sbbbbbbs",
    " bbbbbb ",
    " pp  pp ",
    " kk  kk ",
};

int main(void)
{
    if (!iso_open("Mein Spiel", 1280, 720))
        return 1;
    iso_world_natural(42);

    int x = 0, y = 0;
    iso_find_land(&x, &y);                // freie Stelle an Land suchen

    // 1 Einzelbild mit 10 Zeilen
    IsoSprite bild = iso_sprite_text(
        "h=6b4226 s=f0c8a0 k=302030 b=3c78d8 p=3a3f5c", 1, 10, held_bild);
    IsoEntity *held = iso_spawn(bild, x + 0.5f, y + 0.5f);
    held->xray = true;                    // hinter Bäumen durchscheinen
    iso_follow(held);                     // Kamera folgt der Figur

    while (iso_frame()) {
        iso_walk(held, 5);                // 5 Blöcke pro Sekunde
        if (iso_pressed(' '))
            iso_jump(held, 1.6f);         // 1,6 Blöcke hoch
        iso_zoom_step(iso_wheel());
    }
    iso_close();
    return 0;
}
```

Eine Figur ist eine **Entity**. Schwerkraft, Kollision und Zeichnen übernimmt
die Engine. Ihre Felder kannst du jederzeit lesen und ändern, zum Beispiel
`held->z = 60` oder `held->gravity = 5`.

## 3. Münzen sammeln

Mit `kind` gibst du Entities eine selbst gewählte Sorte. Danach kannst du nach
dieser Sorte suchen, sie zählen oder in einer Schleife durchgehen.

```c
#include "iso.h"

enum { MUENZE = 1 };

static const char *const muenze_bild[] = {
    " yyyy ",
    "yywwyy",
    "ywyyoy",
    "ywyyoy",
    "yyooyy",
    " yyyy ",
};

int main(void)
{
    if (!iso_open("Mein Spiel", 1280, 720))
        return 1;
    iso_world_natural(42);
    int x = 0, y = 0;
    iso_find_land(&x, &y);
    IsoEntity *held = iso_spawn(iso_sprite_block(ISO_ORANGE), x + 0.5f, y + 0.5f);
    iso_follow(held);

    IsoSprite muenze = iso_sprite_text("y=ffd83c w=fff6b0 o=d89a20", 1, 6, muenze_bild);
    IsoSound pling = iso_tone(900, 1500, 0.15f);      // Ton von 900 bis 1500 Hz
    for (int i = 0; i < 10; i++) {
        int mx = x + (int)iso_random(-20, 20), my = y + (int)iso_random(-20, 20);
        iso_find_land(&mx, &my);
        IsoEntity *m = iso_spawn(muenze, mx + 0.5f, my + 0.5f);
        m->kind = MUENZE;
    }

    while (iso_frame()) {
        iso_walk(held, 5);
        if (iso_pressed(' '))
            iso_jump(held, 1.6f);

        IsoEntity *m = iso_touch(held, MUENZE);       // berührte Münze oder NULL
        if (m) {
            iso_remove(m);
            iso_play(pling, 0.5f);
        }

        iso_each(e, MUENZE)                           // alle Münzen hüpfen
            iso_jump(e, 0.3f);

        int rest = iso_count(MUENZE);
        if (rest)
            iso_text(16, 16, 24, ISO_WHITE, "Noch %d Münzen", rest);
        else
            iso_text(16, 16, 24, ISO_YELLOW, "Geschafft!");
    }
    iso_close();
    return 0;
}
```

Text, Rechtecke und Knöpfe gelten immer nur für das aktuelle Bild. Rufe sie
deshalb in jedem Durchlauf der Schleife neu auf.

## 4. Die Welt verändern

`iso_pick` sagt dir, auf welchen Block die Maus zeigt. Setze das in die
Schleife ein, um zu bauen:

```c
IsoHit ziel;
if (iso_pick(&ziel)) {
    iso_mark(ziel.x, ziel.y, ziel.z, ISO_WHITE);              // Rahmen zeigen
    if (iso_pressed(ISO_MOUSE_LEFT))
        iso_set(ziel.nx, ziel.ny, ziel.nz, ISO_STONE);        // davor setzen
    if (iso_pressed(ISO_MOUSE_RIGHT))
        iso_set(ziel.x, ziel.y, ziel.z, ISO_AIR);             // abbauen
}
if (iso_pressed(ISO_F5))
    iso_save("welt.iso");
if (iso_pressed(ISO_F9))
    iso_load("welt.iso");
```

## 5. Gegner

Gegner sind Entities, denen du selbst eine Bewegung gibst. Dieser hier läuft
auf die Figur zu, sobald sie näher als 8 Blöcke ist:

```c
iso_each(e, GEGNER) {
    if (iso_distance(e, held) < 8)
        iso_go_to(e, held->x, held->y, 3);
    else
        e->vx = e->vy = 0;
    if (e->hit_wall)
        iso_jump(e, 1.5f);
}
```

`iso_go_to` läuft geradeaus und sucht keinen Weg um Hindernisse herum.

## Wie geht es weiter?

- [islands.c](../examples/islands.c) ist ein vollständiges Spiel mit
  Animation, Gegnern, Leben und Neustart. Es eignet sich gut als Vorlage.
- In [custom_world.c](../examples/custom_world.c) siehst du, wie du eigene
  Welten erzeugst.
- Alle Funktionen findest du in der [Referenz](referenz.md).
