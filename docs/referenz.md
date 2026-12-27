# Referenz

Alles steht in einer Datei: [iso.h](../include/iso.h).

**Inhalt:** [Grundlagen](#grundlagen) · [Spielschleife](#spielschleife) ·
[Blöcke](#blöcke) · [Welt](#welt) · [Sprites](#sprites) ·
[Entities](#entities) · [Kamera und Licht](#kamera-und-licht) ·
[Eingabe](#eingabe) · [Text und Oberfläche](#text-und-oberfläche) ·
[Ton](#ton) · [Grenzen](#grenzen)

## Grundlagen

**Weltkoordinaten** zählen in Blöcken. `x` läuft auf dem Bildschirm nach rechts
unten, `y` nach links unten und `z` nach oben. Der Block (3, 4, 5) reicht von 3
bis 4, 4 bis 5 und 5 bis 6; seine Mitte liegt also bei (3.5, 4.5, 5.5).

**Bildschirmkoordinaten** zählen in Pixeln ab der linken oberen Ecke.

**Farben:** `iso_rgb(r, g, b)` oder `iso_rgba(r, g, b, a)` mit Werten von 0 bis
255. Fertig vorhanden sind `ISO_WHITE`, `ISO_BLACK`, `ISO_RED`, `ISO_GREEN`,
`ISO_BLUE` und `ISO_YELLOW`.

**Fehler** meldet die Engine als Text im Terminal, beginnend mit `iso:`. Fehlt
zum Beispiel ein Bild oder ein Ton, läuft das Spiel ohne weiter.

**Dateien** sucht die Engine zuerst im aktuellen Ordner, dann neben dem
Programm. Spielstände liegen immer relativ zum aktuellen Ordner.

**Threads:** Rufe alle Funktionen nur aus `main` heraus auf. Ausnahme ist
`iso_noise`.

## Spielschleife

| Funktion | Bedeutung |
|---|---|
| `bool iso_open(titel, breite, höhe)` | Öffnet das Fenster. `false`, wenn das nicht klappt. |
| `bool iso_frame()` | Zeigt das Bild, liest Eingaben, bewegt Entities. `false` = Spiel beenden. |
| `void iso_quit()` | Das nächste `iso_frame()` gibt `false` zurück. |
| `void iso_close()` | Räumt auf. Als Letztes aufrufen. |
| `float iso_dt()` | Sekunden seit dem letzten Bild, höchstens 0,1 |
| `float iso_time()` | Sekunden seit Spielbeginn |
| `float iso_fps()` | Bilder pro Sekunde, geglättet |
| `int iso_width()`, `int iso_height()` | Größe des Fensters in Pixeln |
| `void iso_fullscreen(an)` | Vollbild ein oder aus |
| `void iso_screenshot(pfad)` | Speichert das aktuelle Bild als PNG, sobald es fertig ist |
| `float iso_random(von, bis)` | Zufallszahl, `bis` ausgeschlossen |

Multipliziere eigene Bewegungen und Zeitzähler mit `iso_dt()`, damit das Spiel
auf jedem Rechner gleich schnell läuft. Bei `vx`, `vy` und `vz` von Entities
macht das die Engine selbst.

## Blöcke

| Gruppe | Namen |
|---|---|
| Boden | `ISO_GRASS` `ISO_DIRT` `ISO_STONE` `ISO_SAND` `ISO_SNOW` `ISO_ICE` `ISO_FARMLAND` `ISO_FARMLAND_WET` |
| Wasser | `ISO_WATER` |
| Bäume | `ISO_LOG` `ISO_LEAVES` `ISO_LEAVES_AUTUMN` `ISO_PINE` `ISO_PINE_SNOW` `ISO_CACTUS` |
| Pflanzen | `ISO_TUFT` `ISO_FLOWER` `ISO_DEADBUSH` `ISO_WHEAT` |
| Sonstiges | `ISO_ORANGE` `ISO_STRIPED` `ISO_FRAME` (nur Umriss) `ISO_AIR` (nichts) |

Durch Pflanzen, Laub und `ISO_FRAME` können Entities hindurchlaufen, im Wasser
schwimmen sie.

### Eigene Blockarten

`IsoBlock iso_block(IsoBlockDef def)` legt eine neue Blockart an. Das geht nur,
**bevor** du die Welt erzeugst. Nicht genannte Felder bleiben auf dem
Standardwert.

```c
int bilder = iso_tiles("bloecke.png");
IsoBlock rubin  = iso_block((IsoBlockDef){ .tile = bilder });
IsoBlock lava   = iso_block((IsoBlockDef){ .tile = bilder + 1, .liquid = true });
IsoBlock marmor = iso_block((IsoBlockDef){ .tile = 5, .brightness = 1.7f });
```

| Feld | Bedeutung |
|---|---|
| `tile` | Nummer des Bildes |
| `tint` | Farbe, mit der das Bild multipliziert wird |
| `brightness` | Helligkeit bis 2, Standard 1 |
| `passable` | Entities laufen hindurch |
| `see_through` | Das Bild hat Löcher oder ist kein voller Würfel |
| `liquid` | Entities schwimmen darin |

Setze `see_through`, sobald man am Block vorbeischauen kann. Sonst lässt die
Engine die Blöcke dahinter weg, und es entstehen Lücken.

`int iso_tiles(pfad)` lädt Blockbilder aus einem PNG und gibt die Nummer des
ersten zurück, bei Fehlern -1. Jedes Bild ist 16×16 Pixel groß und zeigt einen
Würfel wie in [3Dblox.png](../data/3Dblox.png). Die eingebauten Bilder haben
die Nummern 0 bis 23, gezählt von links nach rechts und von oben nach unten.

## Welt

Erzeugst du keine Welt, nimmt die Engine `iso_world_natural(42)`. Das passiert
spätestens beim ersten `iso_frame()` oder schon beim ersten Zugriff auf die Welt,
etwa mit `iso_set` oder `iso_spawn`.

Eine neue Welt ersetzt die alte. Entities bleiben dabei bestehen; mit
`iso_remove_all()` entfernst du sie.

| Funktion | Bedeutung |
|---|---|
| `void iso_world_natural(seed)` | Endlose Landschaft mit Inseln, Flüssen, Bergen und Wäldern |
| `void iso_world_flat(höhe, block)` | Endlose Ebene, ihre Oberfläche liegt bei `z = höhe` |
| `void iso_world_empty()` | Leere Umgebung ohne Landschaft. Du siehst nur die Farbe von `iso_sky` und selbst gesetzte Blöcke. |
| `void iso_world_custom(funktion, daten)` | Eigener Generator, siehe unten |
| `IsoBlock iso_get(x, y, z)` | Block an dieser Stelle; außerhalb der Welt `ISO_AIR` |
| `bool iso_set(x, y, z, block)` | Setzt einen Block. `false`, wenn `z` außerhalb liegt. |
| `void iso_fill(x0, y0, z0, x1, y1, z1, block)` | Füllt einen Quader, beide Ecken eingeschlossen |
| `bool iso_solid(x, y, z)` | Hält dieser Block Entities auf? |
| `float iso_ground(x, y)` | Höhe, auf der man in dieser Spalte steht. Bei Bäumen ist das die Spitze des Stamms, bei Wasser die Oberfläche. |
| `void iso_find_land(&x, &y)` | Ändert `x, y` zur nächsten freien, gut sichtbaren Stelle an Land. Ohne Treffer bleiben sie gleich. |
| `bool iso_save(pfad)` | Speichert die Welt mit allen Änderungen, aber ohne Entities |
| `bool iso_load(pfad)` | Lädt sie wieder. Bei einer defekten Datei bleibt die aktuelle Welt erhalten. |
| `float iso_noise(seed, x, y)` | Weiches Rauschen, etwa -1 bis 1 |

Die Welt ist `ISO_HEIGHT` = 80 Blöcke hoch. In natürlichen Welten liegt die
oberste Wasserschicht bei `z = ISO_SEA` = 18.

Chunks in der Nähe des Bildausschnitts lädt und entlädt die Engine von selbst.
`iso_get`, `iso_set` und die Kollision funktionieren trotzdem überall. Du musst
dich um das Laden also nie kümmern.

### Eigener Generator

Die Funktion füllt eine Spalte der Welt. `column[0]` ist ganz unten, und
anfangs ist alles Luft:

```c
static void huegel(int x, int y, IsoBlock column[ISO_HEIGHT], void *user)
{
    int hoehe = 20 + (int)(8 * iso_noise(1, x / 40.0f, y / 40.0f));
    for (int z = 0; z < hoehe; z++)
        column[z] = ISO_DIRT;
    column[hoehe] = ISO_GRASS;
}
```

Danach startest du die Welt mit `iso_world_custom(huegel, NULL)`.

Die Engine ruft die Funktion auf mehreren Threads gleichzeitig auf, und für
dieselbe Spalte auch mehrmals. Deshalb gilt:

- Gleiche `x, y` müssen immer dasselbe Ergebnis liefern. Nimm `iso_noise`, nicht
  `rand` oder `iso_random`.
- Ändere keine globalen Variablen.
- Die Daten hinter `user` müssen gültig und unverändert bleiben, solange das
  Spiel läuft.
- Rufe vor `iso_load` zuerst `iso_world_custom` mit derselben Funktion auf.

## Sprites

| Funktion | Bedeutung |
|---|---|
| `IsoSprite iso_sprite(pfad)` | Ein PNG als Einzelbild |
| `IsoSprite iso_sprite_sheet(pfad, breite, höhe)` | PNG mit mehreren gleich großen Einzelbildern |
| `IsoSprite iso_sprite_text(palette, bilder, zeilen, pixel)` | Pixelkunst aus Text |
| `IsoSprite iso_sprite_block(block)` | Würfel, der wie ein Block aussieht |

Bei Fehlern kommt 0 zurück; dieser Sprite ist unsichtbar. Lade Sprites einmal
vor der Spielschleife, nicht in jedem Bild.

Ein Block ist 16 Pixel breit und 8 Pixel hoch. Eine Figur von 12 Pixeln Höhe
ist also anderthalb Blöcke groß.

Bei `iso_sprite_text` hat die Palette die Form `"r=ff0000 w=ffffff"`. Mehrere
Einzelbilder schreibst du untereinander in dasselbe Feld.

## Entities

Von selbst entstehen keine Entities, du fügst sie alle selbst ein.

`IsoEntity *iso_spawn(sprite, x, y)` stellt eine Entity auf den Boden. Der
Zeiger bleibt gültig, bis du sie mit `iso_remove` entfernst. Setze ihn danach
auf `NULL` oder benutze ihn nicht mehr.

### Felder

| Feld | Standard | Bedeutung |
|---|---|---|
| `x, y, z` | | Mitte der Füße |
| `vx, vy, vz` | 0 | Geschwindigkeit in Blöcken pro Sekunde |
| `radius`, `height` | aus dem Sprite | Größe für Kollisionen; `radius` ist die halbe Breite |
| `kind` | 0 | Deine Sorte, zum Beispiel `GEGNER` |
| `hp`, `data` | 0 | Frei für dich |
| `timer` | 0 | Frei für dich, zählt von selbst bis 0 herunter |
| `sprite`, `frame` | | Bild und Einzelbild |
| `scale`, `color`, `flip` | 1, weiß, aus | Größe, Färbung, gespiegelt |
| `hidden`, `no_shadow` | aus | Unsichtbar, ohne Schatten |
| `xray` | aus | Scheint durch, wenn etwas davor steht |
| `gravity` | 25 | Schwerkraft, 0 zum Fliegen |
| `bounce` | 0 | Abprallen von 0 bis 1 |
| `step` | 1 | So viele Blöcke hohe Stufen geht sie ohne Sprung hinauf |
| `ghost` | aus | Fliegt durch Blöcke. Setze meist auch `gravity = 0`. |
| `on_ground` | | Steht oder schwimmt (nur lesen) |
| `hit_wall` | | Ist in diesem Bild gegen eine Wand gelaufen (nur lesen) |
| `in_liquid` | | Ist im Wasser (nur lesen) |

`vx` und `vy` bleiben bestehen, bis du sie änderst. Es gibt keine Reibung. Das
Feld `priv` gehört der Engine.

`scale` ändert nur das Bild. Passe `radius` und `height` bei Bedarf selbst an.

Entities stoßen mit Blöcken zusammen, aber nicht miteinander. Ob sie sich
berühren, fragst du mit `iso_touch` ab.

### Funktionen

| Funktion | Bedeutung |
|---|---|
| `void iso_remove(e)` | Entfernt eine Entity, auch mitten in `iso_each`. `NULL` ist erlaubt. |
| `void iso_remove_all()` | Entfernt alle |
| `int iso_count(kind)` | Anzahl einer Sorte |
| `iso_each(e, kind) { … }` | Schleife über eine Sorte. `ISO_ANY` steht für alle. |
| `IsoEntity *iso_next(nach, kind)` | Grundlage von `iso_each`; `NULL` beginnt von vorn |
| `void iso_walk(e, tempo)` | Steuert mit WASD oder Pfeiltasten |
| `bool iso_jump(e, höhe)` | Springt so viele Blöcke hoch. `false` in der Luft. |
| `void iso_go_to(e, x, y, tempo)` | Läuft geradeaus zum Ziel. In jedem Bild aufrufen. |
| `void iso_animate(e, erstes, anzahl, fps)` | Spielt Einzelbilder in Schleife ab |
| `float iso_distance(a, b)` | Entfernung in Blöcken |
| `bool iso_overlap(a, b)` | Berühren sich die beiden? |
| `IsoEntity *iso_touch(e, kind)` | Eine berührte Entity dieser Sorte oder `NULL` |
| `IsoEntity *iso_nearest(e, kind, weite)` | Die nächste innerhalb der Weite oder `NULL` |

`iso_animate` darfst du in jedem Bild mit denselben Werten aufrufen, die
Animation läuft dann einfach weiter.

## Kamera und Licht

Solange du die Kamera nicht selbst bewegst, schaut sie auf Land nahe (0, 0), in
anderen als natürlichen Welten genau auf (0, 0).

| Funktion | Bedeutung |
|---|---|
| `void iso_follow(e)` | Folgt weich einer Entity. `NULL` hört auf. |
| `void iso_camera(x, y, z)` | Schaut auf einen Punkt der Welt |
| `void iso_camera_move(dx, dy)` | Verschiebt um Bildschirmpixel |
| `void iso_zoom(zoom)` | 0.5, 1, 2, 3, 4, 5, 6 oder 8; Standard 3 |
| `void iso_zoom_step(stufen)` | Näher (+) oder weiter weg (-), gut mit `iso_wheel()` |
| `float iso_get_zoom()` | Aktueller Zoom |
| `void iso_mouse_camera(maustaste)` | Fertige Maussteuerung: Ziehen mit dieser Taste bewegt, das Mausrad zoomt auf den Mauszeiger. In jedem Bild aufrufen. Während `iso_follow` zoomt sie nur. |
| `void iso_light(farbe)` | Färbt die Welt, zum Beispiel dunkelblau für Nacht |
| `void iso_sky(farbe)` | Hintergrund |

Bei sehr großen Fenstern begrenzt die Engine, wie weit man herauszoomen kann.

## Eingabe

| Funktion | Bedeutung |
|---|---|
| `bool iso_down(taste)` | Wird gehalten |
| `bool iso_pressed(taste)` | Wurde in diesem Bild gedrückt |
| `bool iso_released(taste)` | Wurde in diesem Bild losgelassen |
| `float iso_mouse_x()`, `float iso_mouse_y()` | Mausposition |
| `float iso_mouse_dx()`, `float iso_mouse_dy()` | Mausbewegung seit dem letzten Bild |
| `int iso_wheel()` | Schritte am Mausrad, nach oben positiv |
| `bool iso_pick(&hit)` | Block unter der Maus. `false`, wenn dort nur Himmel ist. |
| `void iso_mouse_cell(z, &x, &y)` | Zelle der Ebene `z`, deren Oberseite unter der Maus liegt. Geht auch, wo noch kein Block ist. |

Tasten sind einfache Zeichen wie `'a'`, `'1'` oder `' '`. Dazu kommen
`ISO_LEFT` `ISO_RIGHT` `ISO_UP` `ISO_DOWN` `ISO_ENTER` `ISO_ESCAPE` `ISO_TAB`
`ISO_BACKSPACE` `ISO_SHIFT` `ISO_CTRL` `ISO_ALT`, `ISO_F1` bis `ISO_F12` sowie
`ISO_MOUSE_LEFT`, `ISO_MOUSE_MIDDLE` und `ISO_MOUSE_RIGHT`.

`IsoHit` enthält den Block (`x, y, z, block`) und die freie Zelle vor der
getroffenen Seite (`nx, ny, nz`). Dorthin setzt du einen neuen Block.

## Text und Oberfläche

Diese Funktionen gelten für ein Bild. Rufe sie in jedem Durchlauf auf. Später
Gezeichnetes liegt oben.

| Funktion | Bedeutung |
|---|---|
| `void iso_text(x, y, größe, farbe, format, …)` | Text wie mit `printf`, auch mit Umlauten und `\n` |
| `float iso_text_width(größe, text)` | Breite in Pixeln, zum Beispiel zum Zentrieren |
| `void iso_rect(x, y, breite, höhe, farbe)` | Gefülltes Rechteck |
| `void iso_image(sprite, bild, x, y, größe)` | Sprite auf dem Bildschirm |
| `bool iso_button(x, y, breite, höhe, text)` | Knopf. `true` in dem Bild, in dem er geklickt wird. |
| `void iso_project(x, y, z, &sx, &sy)` | Bildschirmposition eines Punkts der Welt, zum Beispiel für Namensschilder |
| `void iso_mark(x, y, z, farbe)` | Rahmen um einen Block |

Am schärfsten wird Text in den Größen 8, 16, 24 und so weiter.

Frage Knöpfe vor den Mausklicks im Spiel ab. Ein Klick auf einen Knopf löst
danach kein `iso_pressed(ISO_MOUSE_LEFT)` mehr aus.

## Ton

| Funktion | Bedeutung |
|---|---|
| `IsoSound iso_sound(pfad)` | Lädt eine WAV-Datei |
| `IsoSound iso_tone(von_hz, bis_hz, sekunden)` | Erzeugt einen Retro-Ton |
| `void iso_play(ton, lautstärke)` | Spielt einmal ab, Lautstärke 0 bis 1 |
| `void iso_music(ton, lautstärke)` | Spielt in Endlosschleife. `iso_music(0, 0)` stoppt. |

Lade Töne wie Sprites einmal vor der Spielschleife.

## Grenzen

| Was | Höchstens |
|---|---|
| Höhe der Welt | 80 Blöcke |
| Blockarten | 254, eingebaute mitgezählt |
| Blockbilder | 256, davon 24 eingebaut |
| Sprites | 1023, zusammen auf einer Fläche von 2048×2048 Pixeln |
| Töne | 255, davon 16 gleichzeitig |
| Text pro Aufruf | 1023 Bytes |

Entities rechnen mit `float`. Mehr als etwa 100.000 Blöcke vom Ursprung
entfernt werden ihre Bewegungen ungenau.

Nicht enthalten sind Wegsuche, Netzwerk, Gamepads und das Speichern von
Entities.
