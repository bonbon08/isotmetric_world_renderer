# Entwicklung

Für alle, die an der Engine selbst arbeiten oder sie woanders einbinden.

## Aufbau

| Datei | Aufgabe |
|---|---|
| [iso.h](../include/iso.h) | Die gesamte öffentliche Schnittstelle |
| [iso.c](../src/iso.c) | Fenster, Spielschleife, Kamera, Eingabe, Weltfunktionen |
| [entity.c](../src/entity.c) | Bewegung, Kollision, Suche |
| [draw.c](../src/draw.c) | Sprites, Schatten, Text, Oberfläche |
| [audio.c](../src/audio.c) | Töne und Musik |
| [map.c](../src/map.c) | Aktuelle Welt mit Änderungen, Spielstände |
| [world.c](../src/world.c) | Gelände erzeugen, sichtbare Blöcke auswählen |
| [stream.c](../src/stream.c) | Chunks auf Worker-Threads laden |
| [render.c](../src/render.c) | OpenGL |

`src/tiles_png.h` enthält `data/3Dblox.png` als C-Daten, damit Spiele die Datei
nicht mitliefern müssen. Änderst du das Bild, erzeuge die Daten mit
`xxd -i 3Dblox.png` neu und behalte den Namen `tiles_png` bei.

## Wichtige Ideen

**Chunks** sind 16×16 Spalten groß. Ein Worker erzeugt jeden Chunk mit einem
Rand von einem Block. So kennt er die Nachbarblöcke, ohne auf andere Chunks zu
warten. Das klappt nur, weil jeder Generator für dieselbe Stelle immer dasselbe
liefert.

**Änderungen** liegen getrennt vom erzeugten Gelände in `map.c`, und nur sie
werden gespeichert. Geänderte Chunks baut der Haupt-Thread sofort neu, damit
Änderungen ohne Verzögerung sichtbar sind.

**Sichtbarkeit:** Ein Block (x, y, z) wird bei (8(x − y), 4(x + y) − 8z)
gezeichnet. Weggelassen wird er, wenn der Block bei (x+1, y+1, z+1) ihn genau
verdeckt oder alle drei sichtbaren Seiten zugebaut sind.

**Tiefe** ist x + y + z. Der Shader berechnet sie für jedes Pixel der
Würfeloberfläche. Nur so werden Figuren richtig verdeckt, während sie zwischen
zwei Blöcken stehen. Die Blockbilder überlappen sich um eine Pixelreihe; diese
Reihe bekommt die Tiefe der Blockunterseite.

**Threads:** Die Worker benutzen nur `map_build`, `world_mesh` und ihre
Auftragsliste. OpenGL und die Chunk-Tabelle gehören dem Haupt-Thread.

## Tests

```sh
make check
```

- `test_world` prüft für mehrere Seeds, dass Chunks nahtlos aneinanderpassen und
  dass das Weglassen verdeckter Blöcke kein Pixel ändert.
- `test_engine` spielt die öffentlichen Funktionen durch: Blöcke, Speichern,
  Kollision, Entities, eigene Welten.

Mit Sanitizern in einem eigenen Ordner:

```sh
make check B=build/asan CFLAGS="-O1 -g -fsanitize=address,undefined"
```

Meldet der Leak-Test Funde in `libwayland-client`, `libdecor` oder Mesa, stammen
sie nicht aus der Engine. `ASAN_OPTIONS=detect_leaks=0` schaltet ihn ab.

## Ohne Fenster laufen lassen

Jedes Spiel versteht diese Umgebungsvariablen:

| Variable | Wirkung |
|---|---|
| `ISO_FRAMES=n` | Rechnet `n` Bilder ohne Fenster, fest mit 60 pro Sekunde, und endet |
| `ISO_SCREENSHOT=datei.png` | Speichert dabei das letzte Bild |
| `ISO_BENCH=1` | Misst dabei die Zeit pro Bild und wartet nicht auf fehlende Chunks |

```sh
ISO_FRAMES=60 ISO_SCREENSHOT=bild.png ./build/hello
ISO_FRAMES=500 ISO_BENCH=1 ./build/viewer 1 0 0 1     # Seed, x, y, Zoom
```

Eine Grafikumgebung mit OpenGL ist trotzdem nötig.

## In ein anderes Projekt einbinden

`make` erzeugt `build/libiso.a`. Kopiere sie zusammen mit `include/iso.h`:

```sh
cc spiel.c -Iinclude libiso.a $(pkg-config --cflags --libs sdl3 gl) -lm -o spiel
```

Gebaut wird normalerweise mit `-march=native`, also passend zu deinem
Prozessor. Zum Weitergeben an andere baue neu mit:

```sh
make clean && make CFLAGS=-O2
```
