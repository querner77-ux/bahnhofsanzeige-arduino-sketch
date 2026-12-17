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

Bei hellem Hintergrund brauchen die OLEDs mehr Strom, siehe „Stromversorgung“.

## Stromversorgung

Mega, Ethernet-Shield, OLEDs, LCD, DFPlayer und Verstärker brauchen zusammen deutlich mehr Strom,
als der Spannungsregler auf dem Mega liefern kann. Über die runde Buchse (auch mit 9,5 V) fiel die
Spannung am 5-V-Pin auf **4,3 V**: Die Displays blieben nach dem Einschalten schwarz oder zeigten wirre
Pixel. Über USB lief alles, weil die 5 V dann direkt vom PC kommen.

**Lösung: 5 V über einen DC-DC-Wandler (Step-Down) direkt einspeisen, am Regler des Mega vorbei.**

```
Netzteil (z. B. 9,5 V) + ──► Wandler IN+        Wandler OUT+ (5,0 V) ──► Mega Pin "5V"
Netzteil               − ──► Wandler IN−        Wandler OUT−         ──► Mega Pin "GND"
```

- Den Wandler **zuerst ohne Mega** auf **5,0–5,1 V** einstellen und messen. **Nie über 5,5 V**:
  Der 5-V-Pin hat keinen Schutz.
- Die runde Buchse am Mega bleibt frei.
- **Nicht gleichzeitig USB und Wandler anschließen.** Zum Hochladen den Wandler abziehen.
- Der Wandler sollte für die ganze Anlage **mindestens 2–3 A** liefern, das Netzteil bei 9,5 V **mindestens 1,5 A**.
- Alle Teile haben **eine gemeinsame Masse (GND)**.
- Prüfen: Am 5-V-Pin des Mega müssen im Betrieb **4,9–5,1 V** anliegen.

## Leitungen zu den Displays

Erprobt mit 2,5 m Kabel je Display:

- **1,8-kΩ-Widerstände** von SDA nach 5 V und von SCL nach 5 V, für jedes Display.
- **SDA mit einer eigenen GND-Ader verdrillt, SCL mit einer eigenen GND-Ader verdrillt.**
  SDA und SCL nicht miteinander verdrillen, sonst springen die Taktflanken auf die Datenleitung über.
  Gut geeignet: Netzwerkkabel (4 verdrillte Paare: SDA/GND, SCL/GND, 5V/GND).
- Display-Kabel nicht parallel zu Lautsprecher-, Gleis- oder Weichenleitungen verlegen.

Im Sketch passende Einstellungen:

```cpp
#define I2C_KHZ             10        // I2C-Takt; bei Störpunkten auf 5 stellen
#define START_WARTEN_MS     2000      // Wartezeit nach dem Einschalten
#define OLED_AUFFRISCHEN_MS 20000UL   // Displays alle 20 s neu einstellen (0 = nie)
```

Der Sketch stellt alle Displays alle 20 s und nach jeder Ansage neu ein und zeichnet sie neu, ohne sie
auszuschalten. Ein Display, das durch eine Störung schwarz geworden ist, geht so von selbst wieder an.

## Verstärker (DY-AP3C01 / AP3016D)

Der Verstärker ist ein Class-D-Verstärker. Er zieht bei lauten Stellen kräftige Stromstöße und seine
Lautsprecherkabel strahlen Störungen ab. Ohne die folgenden Maßnahmen störte jede Ansage die Displays.

```
DFPlayer DAC_R       ──► IN+
DFPlayer GND         ──► IN−  und  AGND
Wandler +            ──► VCC
Wandler −            ──► GND
Lautsprecher         ──► SP+ / SP−   (beide NICHT an GND!)
SD                   frei lassen
```

- **GND und AGND unbedingt anschließen.**
- Den Verstärker mit einer **eigenen Leitung direkt vom Wandler** (oder, falls die Platine es laut
  Verkäufer erlaubt, direkt vom Netzteil) versorgen, nicht über den 5-V-Pin des Mega.
- **Elko 1000 µF** (16 V oder mehr) direkt an VCC/GND des Verstärkers, Plus an VCC.
- **Klappferrit** auf das Lautsprecherkabel nah am Verstärker, das Kabel **3× durchwickeln**.
- Lautsprecherkabel kurz halten, verdrillen und mit Abstand zum Display-Kabel verlegen.

## Fehlersuche

| Beobachtung | Ursache | Abhilfe |
|---|---|---|
| Display über USB in Ordnung, mit Netzteil schwarz oder wirr | zu wenig Spannung am 5-V-Pin | DC-DC-Wandler, siehe „Stromversorgung“ |
| Verstreute Störpunkte, zerrissene Schrift | Störungen auf der I2C-Leitung | Verdrillung prüfen, Widerstände, `I2C_KHZ 5` |
| Display gestört, sobald eine Ansage läuft | Verstärker | GND, Elko, Ferrit, siehe „Verstärker“ |
| LCD zeigt „! Disp*n* k.Antw“ | Display antwortet nicht | Kabel und Stecker prüfen, Adresse 0x3C |
| LCD zeigt „Disp*n* *x*x weg“ | Display war zwischendurch weg | Wackelkontakt oder Spannungseinbruch |

Weitere Meldungen stehen im Seriellen Monitor (115200 Baud).
