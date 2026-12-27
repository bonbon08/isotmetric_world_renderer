# iso – kleine Spiel-Engine für isometrische Blockwelten in C

![Das Beispielspiel „Islands“](docs/bilder/islands.png)

Ein ganzes Spiel mit endloser Welt, Figur, Kollision und Kamera:

```c
#include "iso.h"

int main(void)
{
    iso_open("Mein Spiel", 1280, 720);
    iso_world_natural(42);                       // 42 = Seed der Welt

    int x = 0, y = 0;
    iso_find_land(&x, &y);
    IsoEntity *held = iso_spawn(iso_sprite_block(ISO_ORANGE), x, y);
    iso_follow(held);

    while (iso_frame()) {
        iso_walk(held, 5);                       // WASD oder Pfeiltasten
        if (iso_pressed(' '))
            iso_jump(held, 1.5f);
    }
    iso_close();
}
```

**Das ist drin**

- Endlose, natürlich erzeugte Welten, flache Welten oder ein eigener Generator
- Blöcke setzen und abbauen, eigene Blockarten, Speichern und Laden
- Figuren mit Schwerkraft, Kollision, Springen, Schwimmen und Animation
- Sprites aus PNG-Dateien oder direkt als Pixel-Text im Code
- Tastatur, Maus, Auswahl des Blocks unter der Maus
- Text, Bilder und Knöpfe, Soundeffekte und Musik (WAV)

## Loslegen

Du brauchst einen C11-Compiler, `make`, `pkg-config`, SDL3 ab Version 3.4 und
OpenGL 3.3. Getestet ist die Engine unter Linux.

```sh
make                        # Engine und alle Beispiele bauen
make run                    # Beispielspiel „Islands“ starten
make run GAME=builder       # ein anderes Beispiel starten
```

Für ein eigenes Spiel legst du `examples/meinspiel.c` an und startest es mit
`make run GAME=meinspiel`. Mehr ist nicht nötig.

## Beispiele

| Datei | Zeigt |
|---|---|
| [hello.c](examples/hello.c) | das kleinste Spiel mit eigener Figur |
| [islands.c](examples/islands.c) | ein fertiges Spiel: Münzen, Gegner, Leben, Neustart |
| [builder.c](examples/builder.c) | Blöcke bauen, eigene Blockart, Speichern und Laden |
| [custom_world.c](examples/custom_world.c) | eigener Weltgenerator, Tag und Nacht |
| [viewer.c](examples/viewer.c) | frei über die Welt fliegen |

## Doku

- [Anleitung](docs/anleitung.md): Schritt für Schritt zum ersten Spiel
- [Referenz](docs/referenz.md): alle Funktionen
- [Entwicklung](docs/entwicklung.md): Aufbau der Engine, Tests, Messen
