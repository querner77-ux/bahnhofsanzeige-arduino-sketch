# Bahnhofsanzeige (Arduino-Sketch)

Bahnhofsanzeige für die Modellbahn auf einem **Arduino Mega**:

- **5 Anzeigetafeln** mit je einem 1,3"-OLED (128 × 64, SH1106 oder SSD1306)
- **Ansagen** über einen gemeinsamen **DFPlayer Mini** (Gong + Satzteile von der SD-Karte)
- **Statusanzeige** auf einem LCD 16×2 (parallel oder mit I2C-Adapter)
- **Zugdaten von My-Train** per UDP über ein Ethernet-Shield

## Inhalt

| Pfad | Inhalt |
|---|---|
| `bahnhofsanzeige/bahnhofsanzeige.ino` | der Sketch |
| `bahnhofsanzeige/ansagen_ids.h` | Dateinummern und Längen der Ansage-Satzteile (erzeugt von `ansagen_erzeugen.py`) |
| `bahnhofsanzeige/font.h` | eigene Pixelschrift (nur für `SCHRIFT_FEIN 0`) |
| `bahnhofsanzeige/typen.h` | Datentypen `Gl`, `Anz`, `Tafel` |
| `docs/anzeige-varianten.html` | Vorschau der Anzeige in allen Zuständen (im Browser öffnen) |

## Hochladen

1. Im Bibliotheksverwalter der Arduino-IDE **U8g2** (oliver) installieren, für ein LCD mit I2C-Adapter zusätzlich **LiquidCrystal I2C** (Frank de Brabander).
2. `bahnhofsanzeige/bahnhofsanzeige.ino` öffnen (der Ordner muss `bahnhofsanzeige` heißen).
3. Board **Arduino Mega or Mega 2560** wählen und hochladen.

Anschlüsse, das Datenformat von My-Train und alle Einstellungen stehen oben im Sketch.

## Anzeige

Variante B „Gleis-Spalte rechts“: Abfahrt groß links mit Verspätungskasten, Zugnummer und Ziel darunter,
Gleisnummer in einer Spalte rechts, Hinweisbalken unten. Schalter im Sketch:

```cpp
#define OLED_HELL     1   // 1 = heller Hintergrund, dunkle Schrift
#define SCHRIFT_FEIN  1   // 1 = feine U8g2-Schrift (Helvetica), 0 = eigene Schrift aus font.h
```

Bei hellem Hintergrund brauchen die OLEDs mehr Strom: fünf Tafeln besser über ein 5-V-Netzteil versorgen.
