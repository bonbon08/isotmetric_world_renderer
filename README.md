# iso – kleine Spiel-Engine für isometrische Blockwelten in C

**Deutsch** | [English](README.en.md)

![Der Standard: eine erzeugte Landschaft aus Tiles](docs/bilder/landschaft.png)

Von Haus aus zeigt die Engine nur isometrische Tiles: eine endlose, erzeugte
Landschaft ohne Figuren. Mehr als das braucht es dafür nicht:

```c
#include "iso.h"

int main(void)
{
    iso_open("Mein Spiel", 1280, 720);
    while (iso_frame())
        iso_mouse_camera(ISO_MOUSE_LEFT);        // ziehen und zoomen
    iso_close();
}
```

Alles Weitere fügst du selbst hinzu:

| Du willst | Dafür rufst du auf |
|---|---|
| eine leere Umgebung statt der Landschaft | `iso_world_empty()` |
| eine andere Landschaft | `iso_world_natural(seed)` |
| Tiles setzen | `iso_set(x, y, z, ISO_GRASS)` |
| eine Maussteuerung | `iso_mouse_camera`, `iso_pick`, `iso_mouse_cell` |
| eine Figur | `iso_spawn(sprite, x, y)` |

**Das ist drin**

- Endlose, natürlich erzeugte Welten, leere oder flache Welten, eigener Generator
- Blöcke setzen und abbauen, eigene Blockarten, Speichern und Laden
- Auf Wunsch Figuren mit Schwerkraft, Kollision, Springen, Schwimmen und Animation
- Sprites aus PNG-Dateien oder direkt als Pixel-Text im Code
- Tastatur, Maus, fertige Mauskamera, Auswahl des Blocks unter der Maus
- Text, Bilder und Knöpfe, Soundeffekte und Musik (WAV)

## Loslegen

Du brauchst einen C11-Compiler, `make`, `pkg-config`, SDL3 ab Version 3.4 und
OpenGL 3.3. Getestet ist die Engine unter Linux.

```sh
make                        # Engine und alle Beispiele bauen
make run                    # nur die Landschaft, mit der Maus bewegen
make run GAME=blank         # leere Umgebung, Tiles mit der Maus setzen
make run GAME=islands       # ein fertiges Spiel
```

Für ein eigenes Spiel legst du `examples/meinspiel.c` an und startest es mit
`make run GAME=meinspiel`. Mehr ist nicht nötig.

## Beispiele

![Das Beispielspiel „Islands“](docs/bilder/islands.png)

| Datei | Zeigt |
|---|---|
| [hello.c](examples/hello.c) | der Standard: nur Tiles, mit der Maus bewegt |
| [blank.c](examples/blank.c) | leere Umgebung, Tiles mit der Maus setzen |
| [figure.c](examples/figure.c) | eine eigene Figur einfügen und steuern |
| [islands.c](examples/islands.c) | ein fertiges Spiel: Münzen, Gegner, Leben, Neustart |
| [builder.c](examples/builder.c) | Blöcke bauen, eigene Blockart, Speichern und Laden |
| [custom_world.c](examples/custom_world.c) | eigener Weltgenerator, Tag und Nacht |
| [viewer.c](examples/viewer.c) | frei über die Welt fliegen |

## Doku

- [Anleitung](docs/anleitung.md): Schritt für Schritt zum ersten Spiel
- [Referenz](docs/referenz.md): alle Funktionen
- [Entwicklung](docs/entwicklung.md): Aufbau der Engine, Tests, Messen
