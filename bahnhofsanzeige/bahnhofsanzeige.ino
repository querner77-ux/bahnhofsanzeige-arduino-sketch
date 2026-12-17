/*
  Bahnhofsanzeige für den Arduino Mega: 5 Anzeigetafeln (je 1,3" OLED) mit Ansagen über EINEN
  gemeinsamen DFPlayer + Statusanzeige (LCD 16x2) + Ethernet-Shield. Zugdaten kommen von My-Train per UDP.

  Bibliotheken (Bibliotheksverwalter): "U8g2" (oliver), "LiquidCrystal I2C" (Frank de Brabander).
  Ethernet und LiquidCrystal sind bei der Arduino-IDE dabei. Die feine Schrift (Helvetica) kommt aus U8g2.
  Dateien im selben Ordner: ansagen_ids.h, font.h (nur für SCHRIFT_FEIN 0) und typen.h.

  ANZEIGE: Variante B "Gleis-Spalte rechts", heller Hintergrund mit dunkler Schrift (OLED_HELL 1),
  feine Schrift (SCHRIFT_FEIN 1). Bei hellem Hintergrund brauchen die OLEDs mehr Strom:
  fünf Tafeln besser über ein 5-V-Netzteil versorgen, nicht nur über USB.

  ANSCHLUSS (Mega, Ethernet-Shield aufgesteckt, es belegt die Pins 4, 10, 50-53 und 0/1 bleibt für USB frei)
    LCD 1602A        ohne I2C-Adapter (LCD_I2C 0): RS 42, E 43, D4 44, D5 45, D6 46, D7 47
                     (RW an GND, VO an Poti 10 kOhm, BLA über 220 Ohm an 5V, BLK an GND)
                     mit I2C-Adapter (LCD_I2C 1): SDA = 20, SCL = 21, 5V, GND
    Tafel 1..5       OLED SDA/SCL  22/23, 24/25, 26/27, 28/29, 30/31   (Tafel 1: SDA 22, SCL 23, usw.)
                     5V und GND je Tafel
    DFPlayer (nur EINER, gemeinsam für alle Tafeln): RX 32 (über 1 kOhm), BUSY 33, ein Lautsprecher

  ---------------------------------------------------------------------------------------
  DATENZEILEN VON MY-TRAIN (UDP an Port 8888, mit Bindestrichen getrennt)
  Eine Zeile pro Paket; mehrere Zeilen in einem Paket (durch Zeilenumbruch getrennt) gehen auch.

    Anzeige-Uhrzeit-Abfahrt-Gleis-Zugnummer-Ziel-Verspätung-Hinweis

    Anzeige     1 bis 5 = Nummer der Tafel
    Uhrzeit     aktuelle Uhrzeit HH:MM (alle Tafeln laufen danach selbst weiter)
    Abfahrt     planmäßige Abfahrt HH:MM
    Gleis       Gleisnummer (bei Hinweis 1 das neue Gleis)
    Zugnummer   Zugart und Nummer, z. B. RE4711, RB4711, SZ4711; GZ = Güterzug (Zugdurchfahrt);
                0 = kein Zug (Tafel zeigt Gleis und Uhrzeit)
    Ziel        Name des Bahnhofs (wie in ansagen_ids.h), darf Leerzeichen und Bindestriche enthalten
    Verspätung  Minuten, 0 = pünktlich
    Hinweis     0 nichts, 1 Gleiswechsel, 2 Zugausfall, 3 Einfahrt

  Beispiele
    1-14:30-14:32-1-RE4711-Lucy Mountain-0-0      Tafel 1: Zug steht an, pünktlich
    1-14:34-14:32-1-RE4711-Lucy Mountain-5-0      5 Minuten Verspätung (wird angesagt)
    2-14:36-14:40-2-RB4711-Mamavill-0-3           Tafel 2: Einfahrt (wird angesagt)
    3-14:44-14:55-1-RE4711-Papa City-0-2          Tafel 3: Zugausfall (wird angesagt)
    4-14:48-14:52-1-GZ4711-Papa City-0-3          Tafel 4: Güterzug fährt durch (wird angesagt)
    5-15:00-00:00-1-0-0-0-0                       Tafel 5: kein Zug

  HERZSCHLAG: Alle 5 bis 10 Sekunden soll My-Train zusätzlich "H-14:30" (H, Strich, Uhrzeit) senden.
  Damit weiß der Mega, dass My-Train läuft ("Train OK" im LCD), und die Uhren bleiben genau.
  Jede gültige Datenzeile zählt ebenfalls als Lebenszeichen. Bis die erste Uhrzeit kommt, zeigen
  die Tafeln "--:--".

  Eine Ansage kommt nur, wenn sich der Hinweis oder die Verspätung ändert. My-Train darf dieselbe
  Zeile beliebig oft senden. Ansagen laufen nacheinander (eine zur Zeit), davor kommt der Gong.
  Bei Güterzügen (GZ) gibt es nur die Durchfahrt-Ansage.
*/
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Ethernet.h>
#include <EthernetUdp.h>
#include <U8g2lib.h>
#define LCD_I2C 0              // 0 = LCD 1602A direkt verdrahtet (parallel), 1 = mit I2C-Adapter
#if LCD_I2C
#include <LiquidCrystal_I2C.h>
#else
#include <LiquidCrystal.h>
#endif
#include "ansagen_ids.h"
#define SCHRIFT_FEIN 1         // 1 = feine Pixelschrift aus U8g2 (Helvetica normal), 0 = eigene fette Schrift aus font.h
#if !SCHRIFT_FEIN
#include "font.h"
#endif
#include "typen.h"   // Gl, Anz, Tafel (in eigener Datei, damit die Arduino-IDE die Funktions-Prototypen richtig erzeugt)

// ======================= EINSTELLUNGEN =======================
#define ANZAHL_TAFELN  5
#define OLED_SH1106    1       // 1 = Controller SH1106 (typisch bei 1,3"), 0 = SSD1306
#define OLED_HELL      1       // 1 = heller Hintergrund, dunkle Schrift; 0 = dunkler Hintergrund, helle Schrift
#define LAUTSTAERKE    22      // 0 bis 30
#define MIT_ETHERNET   1       // 0 = ohne Shield testen (Zugdaten dann über den Seriellen Monitor)
#define DEMO_MODUS     0       // 1 = spielt alle Fälle auf den Tafeln 1 bis 3 in Endlosschleife durch
#define DEMO_PAUSE_MS  6000
#define UDP_PORT       8888
#define WECHSEL_MS     3000    // so lange bleibt eine Hinweiszeile, wenn zwei abwechseln
#define VORLAUF_MS     150     // nächster Satzteil so viele ms vor dem Ende des vorigen starten
#define NACH_ANSAGE_MS 1500    // so lange bleibt das Bild nach einer Ansage stehen
#define TRAIN_TIMEOUT  20000UL // nach so vielen ms ohne Daten von My-Train: "Train --"
#define OLED_FEHLT_NACH 2      // so viele Prüfungen (je 3 s) ohne Antwort, bis ein Display als fehlend gilt
#define LCD_ADRESSE    0       // nur mit I2C-Adapter: 0 = automatisch (0x27 oder 0x3F suchen)
byte MAC_ADRESSE[] = { 0xDE, 0xAD, 0xBE, 0xEF, 0x00, 0x21 };   // eindeutig im Netz
IPAddress IP_ADRESSE(192, 168, 0, 210);                         // freie feste Adresse im Netz
#define I2C_KHZ 10                                               // I2C-Takt zu den Anzeigen in kHz (lange Kabel: 5..20, Standard 100)
#define START_WARTEN_MS    2000   // nach dem Einschalten so lange warten, bis Netzteil, Displays und Shield stabil sind
#define OLED_START_VERSUCHE 10    // so oft beim Start nach jedem Display fragen (lange Leitungen) ...
#define OLED_START_PAUSE_MS 300   // ... mit dieser Pause dazwischen (10 x 300 ms = 3 s je Display)
#define ETHERNET_VERSUCHE   3     // so oft das Ethernet-Shield starten, wenn es sich nicht meldet
#define OLED_AUFFRISCHEN_MS 20000UL // so oft jedes Display neu einstellen und neu zeichnen (0 = nie).
                                  // Gegen Displays, die nach Störungen auf langen Leitungen schwarz bleiben.
// =============================================================

#if OLED_SH1106
#define OLED_KLASSE U8G2_SH1106_128X64_NONAME_1_SW_I2C
#else
#define OLED_KLASSE U8G2_SSD1306_128X64_NONAME_1_SW_I2C
#endif
// (Rotation, SCL, SDA, Reset)
OLED_KLASSE oled0(U8G2_R0, 23, 22, U8X8_PIN_NONE);
OLED_KLASSE oled1(U8G2_R0, 25, 24, U8X8_PIN_NONE);
OLED_KLASSE oled2(U8G2_R0, 27, 26, U8X8_PIN_NONE);
OLED_KLASSE oled3(U8G2_R0, 29, 28, U8X8_PIN_NONE);
OLED_KLASSE oled4(U8G2_R0, 31, 30, U8X8_PIN_NONE);
U8G2* const OLEDS[ANZAHL_TAFELN] = { &oled0, &oled1, &oled2, &oled3, &oled4 };
#define I2C_US (500UL / I2C_KHZ)                                  // halbe Taktperiode in Mikrosekunden
static uint8_t langsamerI2C(u8x8_t* u, uint8_t msg, uint8_t arg, void* p) {
  if (msg == U8X8_MSG_DELAY_I2C) { delayMicroseconds(I2C_US); return 1; }   // I2C-Verzögerung wie eingestellt
  return u8x8_gpio_and_delay_arduino(u, msg, arg, p);
}
// Display starten und Farbschema setzen. Der Controller (SH1106/SSD1306) dreht mit Befehl 0xA7
// alle Pixel selbst um, daher bleibt der Zeichencode unverändert. begin() setzt wieder normal (0xA6).
static void oledStart(uint8_t i) {
  OLEDS[i]->begin();
  u8x8_t* u = OLEDS[i]->getU8x8();
  u8x8_cad_StartTransfer(u);
  u8x8_cad_SendCmd(u, OLED_HELL ? 0xA7 : 0xA6);
  u8x8_cad_EndTransfer(u);
}
// Display sanft auffrischen: dieselben Einstellungen wie begin(), aber OHNE "Display aus" und ohne Leeren.
// Das Bild bleibt also an (kein Blinken), und ein durch Störungen verstelltes Display ist danach wieder richtig.
static void oledSanft(uint8_t i) {
  u8x8_t* u = OLEDS[i]->getU8x8();
  static const uint8_t SEQ[] PROGMEM = {          // Befehl, Anzahl Werte, Werte ...
    0xD5, 1, 0x80,  0xA8, 1, 0x3F,  0xD3, 1, 0x00,  0x40, 0,  0x8D, 1, 0x14,  0x20, 1, 0x00,
    0xA1, 0,  0xC8, 0,  0xDA, 1, 0x12,  0x81, 1, 0xCF,  0xD9, 1, 0xF1,  0xDB, 1, 0x40,
    0x2E, 0,  0xA4, 0,  (OLED_HELL ? 0xA7 : 0xA6), 0,  0xAF, 0 };
  u8x8_cad_StartTransfer(u);
  for (uint8_t k = 0; k < sizeof(SEQ); ) {
    u8x8_cad_SendCmd(u, pgm_read_byte(&SEQ[k++]));
    uint8_t n = pgm_read_byte(&SEQ[k++]);
    while (n--) u8x8_cad_SendArg(u, pgm_read_byte(&SEQ[k++]));
  }
  u8x8_cad_EndTransfer(u);
}
const uint8_t PIN_SCL[ANZAHL_TAFELN] = { 23, 25, 27, 29, 31 };
const uint8_t PIN_SDA[ANZAHL_TAFELN] = { 22, 24, 26, 28, 30 };
#define PIN_DF   32            // EIN gemeinsamer DFPlayer: Mega sendet -> DFPlayer RX
#define PIN_BUSY 33            // DFPlayer BUSY (LOW = spielt)

static U8G2* G = nullptr;              // Display der Tafel, die gerade gezeichnet wird
EthernetUDP udp;
#if LCD_I2C
LiquidCrystal_I2C* lcd = nullptr;
#else
LiquidCrystal lcdObj(42, 43, 44, 45, 46, 47);                   // RS, E, D4, D5, D6, D7
LiquidCrystal* lcd = nullptr;
#endif

// ---------------------------------------------------------- Schrift
// Größen-Nummern: 0 = klein ... 4 = groß
#if SCHRIFT_FEIN
// Feine, für 128x64 gezeichnete Schriften aus U8g2 mit ä, ö, ü, ß (Endung _tf = alle Zeichen bis 255)
static const uint8_t* const SCHRIFTEN[5] = {
  u8g2_font_helvR08_tf,   // 0: Hinweisbalken, Zugnummer   (Großbuchstaben  8 px hoch)
  u8g2_font_helvR10_tf,   // 1: Verspätung, "Vorsicht"     (Großbuchstaben 10 px hoch)
  u8g2_font_helvR12_tf,   // 2: Abfahrt, Ziel              (Großbuchstaben 12 px hoch)
  u8g2_font_helvR14_tf,   // 3: (frei, Striche 2 Pixel dick) (Großbuchstaben 14 px hoch)
  u8g2_font_helvR18_tf    // 4: Gleisnummer, große Uhr     (Großbuchstaben 18 px hoch)
};
static U8G2* schriftDisplay() { return G ? G : OLEDS[0]; }   // Breiten messen geht mit jedem Display-Objekt
static int textWidth(uint8_t f, const char* s) {
  U8G2* d = schriftDisplay(); d->setFont(SCHRIFTEN[f]); return d->getUTF8Width(s);
}
static int capHeight(uint8_t f) { U8G2* d = schriftDisplay(); d->setFont(SCHRIFTEN[f]); return d->getAscent(); }
static int descent(uint8_t f) { U8G2* d = schriftDisplay(); d->setFont(SCHRIFTEN[f]); return -d->getDescent(); }

// Text zeichnen. align: 'l', 'c', 'r'. base = y der Grundlinie. color 1 = hell, 0 = dunkel
static void drawText(uint8_t f, const char* s, int x, int base, char align, uint8_t color) {
  int w = textWidth(f, s);
  if (align == 'c') x -= w / 2; else if (align == 'r') x -= w;
  G->setFont(SCHRIFTEN[f]);
  G->setFontMode(1);                              // durchsichtig: nur die Buchstaben selbst zeichnen
  G->setDrawColor(color);
  G->drawUTF8(x, base, s);
}
#else
static uint16_t nextCp(const char*& s) {          // UTF-8 -> Zeichencode (nur 1 und 2 Byte)
  uint8_t c = (uint8_t)*s++;
  if (c < 0x80) return c;
  if ((c & 0xE0) == 0xC0) {
    if (!*s) return '?';                          // abgeschnittenes Zeichen am Textende
    uint8_t d = (uint8_t)*s++; return ((c & 0x1F) << 6) | (d & 0x3F);
  }
  while (((uint8_t)*s & 0xC0) == 0x80) s++;       // längere Zeichen überspringen
  return '?';
}
static Gl glyph(uint8_t f, uint16_t cp) {
  uint8_t idx = 255, fragezeichen = 0;
  for (uint8_t i = 0; i < GLYPH_COUNT; i++) {
    uint16_t c = pgm_read_word(&GLYPH_CP[i]);
    if (c == cp) { idx = i; break; }
    if (c == '?') fragezeichen = i;
  }
  if (idx == 255) idx = fragezeichen;                 // unbekanntes Zeichen wird zum Fragezeichen
  const uint8_t* t = (const uint8_t*)pgm_read_ptr(&F_TAB[f]) + idx * 7;
  Gl g;
  g.adv = pgm_read_byte(t);
  g.xo = (int8_t)pgm_read_byte(t + 1);
  g.yo = (int8_t)pgm_read_byte(t + 2);
  g.w = pgm_read_byte(t + 3);
  g.h = pgm_read_byte(t + 4);
  g.bmp = (const uint8_t*)pgm_read_ptr(&F_BMP[f]) + (pgm_read_byte(t + 5) | (pgm_read_byte(t + 6) << 8));
  return g;
}
static int textWidth(uint8_t f, const char* s) {
  int w = 0;
  while (*s) w += glyph(f, nextCp(s)).adv;
  return w;
}
static int capHeight(uint8_t f) { return -glyph(f, 'H').yo; }               // Höhe der Großbuchstaben
static int descent(uint8_t f) { Gl g = glyph(f, 'p'); return g.yo + g.h; }  // Unterlänge unter der Grundlinie

// Text zeichnen. align: 'l', 'c', 'r'. base = y der Grundlinie. color 1 = hell, 0 = dunkel
static void drawText(uint8_t f, const char* s, int x, int base, char align, uint8_t color) {
  int w = textWidth(f, s);
  if (align == 'c') x -= w / 2; else if (align == 'r') x -= w;
  G->setDrawColor(color);
  int top = G->getBufferCurrTileRow() * 8, bottom = top + 7;   // nur die gerade berechnete Seite zeichnen
  while (*s) {
    Gl g = glyph(f, nextCp(s));
    uint8_t rb = (g.w + 7) >> 3;
    for (uint8_t r = 0; r < g.h; r++) {
      int Y = base + g.yo + r;
      if (Y < top || Y > bottom) continue;
      for (uint8_t c = 0; c < g.w; c++) {
        if (pgm_read_byte(g.bmp + r * rb + (c >> 3)) & (0x80 >> (c & 7))) G->drawPixel(x + g.xo + c, Y);
      }
    }
    x += g.adv;
  }
}

#endif

// Größte Schrift (von fMax bis fMin), in der der Text in maxW passt. Passt er auch in fMin nicht,
// wird er gekürzt und bekommt einen Punkt ("Mamavill Nord-O."), statt am Rand abgeschnitten zu werden.
static uint8_t passend(const char* s, int maxW, uint8_t fMax, uint8_t fMin, char* aus, uint8_t ausGroesse) {
  strncpy(aus, s, ausGroesse - 1); aus[ausGroesse - 1] = 0;
  uint8_t f = fMax;
  while (f > fMin && textWidth(f, aus) > maxW) f--;
  if (textWidth(f, aus) <= maxW) return f;
  uint8_t n = strlen(aus);
  while (n > 1) {
    n--;
    while (n > 1 && ((uint8_t)aus[n] & 0xC0) == 0x80) n--;      // UTF-8-Zeichen nicht zerteilen
    aus[n] = '.'; aus[n + 1] = 0;
    if (n > 1 && aus[n - 1] == ' ') { aus[n - 1] = '.'; aus[n] = 0; n--; }
    if (textWidth(f, aus) <= maxW) break;
  }
  return f;
}

// ---------------------------------------------------------- Zustand
static Tafel tafeln[ANZAHL_TAFELN];
static Tafel* T = nullptr;             // Tafel, die gerade gezeichnet wird
static uint8_t oledFehlt[ANZAHL_TAFELN];   // Prüfungen in Folge ohne Antwort
// Diagnose: warum ein Display nicht antwortet, und wie oft es schon weg war
#define I2C_OK        0
#define I2C_SDA_LOW   1        // SDA hängt auf LOW (Display klemmt oder Kurzschluss nach GND)
#define I2C_SCL_LOW   2        // SCL hängt auf LOW (Kurzschluss nach GND oder Leitung vertauscht)
#define I2C_KEIN_ACK  3        // Leitungen frei, aber keine Antwort (kein Strom, Leitung offen, SDA/SCL vertauscht)
static uint8_t oledGrund[ANZAHL_TAFELN];
static uint16_t oledVerloren[ANZAHL_TAFELN];
static const char* grundText(uint8_t g) {
  switch (g) { case I2C_SDA_LOW: return "SDA low"; case I2C_SCL_LOW: return "SCL low"; case I2C_KEIN_ACK: return "k.Antw"; }
  return "ok";
}

static uint16_t uhrBasis = 0;          // Minuten seit 0:00, gilt für alle Tafeln
static unsigned long uhrRef = 0;
static bool uhrGesetzt = false;        // erst nach der ersten Uhrzeit von My-Train gültig
static uint16_t uhrMinute() { return (uhrBasis + (millis() - uhrRef) / 60000UL) % 1440; }
static void setzeUhr(const char* hhmm) {
  if (strlen(hhmm) < 5 || !isdigit(hhmm[0]) || !isdigit(hhmm[1]) || hhmm[2] != ':' || !isdigit(hhmm[3]) || !isdigit(hhmm[4])) return;
  int h = atoi(hhmm), m = atoi(hhmm + 3);
  if (h > 23 || m > 59) return;
  uint16_t neu = h * 60 + m;
  if (!uhrGesetzt || neu != uhrMinute()) { uhrBasis = neu; uhrRef = millis(); }   // nur bei Abweichung neu stellen
  uhrGesetzt = true;
}
static void uhrText(char* buf, uint8_t n) {
  if (!uhrGesetzt) { snprintf(buf, n, "--:--"); return; }
  uint16_t u = uhrMinute(); snprintf(buf, n, "%02d:%02d", u / 60, u % 60);
}

// Hinweiszeile: bis zu zwei Meldungen, die abwechselnd erscheinen. inv = invertiert (heller Balken)
static uint8_t meldungen(char m[2][24], bool& inv) {
  Anz& a = T->a;
  uint8_t n = 0; inv = true;
  if (a.code == 2) { strcpy(m[n++], "Zug fällt aus"); return n; }
  if (a.code == 1) snprintf(m[n++], 24, "Heute Gleis %s", a.gleis);
  else if (a.code == 3) strcpy(m[n++], "Zug fährt ein");
  if (a.verspaetung > 0) snprintf(m[n++], 24, "ca. %d Min. später", a.verspaetung);
  if (n == 0) { char u[6]; uhrText(u, sizeof(u)); snprintf(m[0], 24, "%s Uhr", u); inv = false; n = 1; }
  return n;
}

static void balkenUnten(const char* tx, bool inv) {
  G->setDrawColor(1);
  if (inv) G->drawBox(0, 50, 128, 14); else G->drawBox(0, 49, 128, 1);
  drawText(0, tx, 64, 63 - descent(0), 'c', inv ? 0 : 1);
}

// ======== ANZEIGE: Variante B "Gleis-Spalte rechts" ========
//   links:  Abfahrt groß (Schrift 2), daneben Verspätung als heller Kasten, darunter Zugnummer und Ziel
//   rechts: helle Spalte mit "Gleis" und großer Gleisnummer (bei Gleiswechsel mit dunklem Rahmen)
//   unten:  Hinweisbalken (wechselt alle WECHSEL_MS), ohne Hinweis die Uhrzeit
#define SPALTE_X 97                                          // linke Kante der Gleis-Spalte
static void gleisSpalte(const char* gl, bool wechsel) {
  G->setDrawColor(1); G->drawBox(SPALTE_X, 0, 128 - SPALTE_X, 49);
  int mitte = SPALTE_X + (128 - SPALTE_X) / 2;
  drawText(0, "Gleis", mitte, 10, 'c', 0);
  char g[8]; uint8_t f = passend(gl, 128 - SPALTE_X - 2, 4, 2, g, sizeof(g));
  drawText(f, g, mitte, 30 + capHeight(f) / 2, 'c', 0);
  if (wechsel) { G->setDrawColor(0); G->drawFrame(SPALTE_X + 2, 13, 128 - SPALTE_X - 4, 34); }
}
static void durchstreichen(uint8_t f, const char* s, int x, int base) {
  G->setDrawColor(1);
  G->drawBox(x - 1, base - capHeight(f) / 2 - 1, textWidth(f, s) + 2, 2);
}
static void drawScreen() {
  Anz& a = T->a;
  char gl[8]; snprintf(gl, sizeof(gl), "%s", a.gleis[0] ? a.gleis : "-");
  const int LB = SPALTE_X - 2;                               // Breite links von der Spalte
  gleisSpalte(gl, a.zug && !a.gz && a.code == 1);
  if (!a.zug) {                                              // kein Zug: große Uhr
    char u[6]; uhrText(u, sizeof(u));
    drawText(4, u, LB / 2, 32, 'c', 1);
    G->setDrawColor(1); G->drawBox(0, 49, 128, 1);
    drawText(0, "Kein Zugverkehr", 64, 63 - descent(0), 'c', 1);
    return;
  }
  if (a.gz) {                                                // Zugdurchfahrt (Güterzug)
    drawText(1, "Vorsicht", LB / 2, 17, 'c', 1);
    char t[16]; uint8_t f = passend("Zugdurchfahrt", LB, 2, 0, t, sizeof(t));
    drawText(f, t, LB / 2, 39, 'c', 1);
    balkenUnten("Bitte zurücktreten", true);
    return;
  }
  drawText(2, a.abf, 1, 16, 'l', 1);                         // Abfahrt
  int aw = textWidth(2, a.abf);
  if (a.code == 2) durchstreichen(2, a.abf, 1, 16);
  else if (a.verspaetung > 0) {                              // Verspätung als heller Kasten neben der Zeit
    char v[8]; snprintf(v, sizeof(v), "+%d", a.verspaetung);
    uint8_t fv = 1;                                          // Schrift 1, bei sehr großer Verspätung Schrift 0
    if (aw + 4 + textWidth(1, v) + 5 > LB) fv = 0;
    int w = textWidth(fv, v) + 5;
    G->setDrawColor(1); G->drawBox(aw + 4, 2, w, 15);
    drawText(fv, v, aw + 6, 15, 'l', 0);
  }
  char zs[16]; snprintf(zs, sizeof(zs), "%s %d", a.art, a.nr);
  drawText(0, zs, 1, 29, 'l', 1);                            // Zugart und Nummer
  char ziel[sizeof(a.ziel) + 2];                             // Ziel in der größten passenden Schrift
  uint8_t fz = passend(a.ziel, LB, 2, 0, ziel, sizeof(ziel));   // höchstens 12 px: größere Schriften sind 2 Pixel dick
  int bz = 48 - descent(fz);
  drawText(fz, ziel, 1, bz, 'l', 1);
  if (a.code == 2) durchstreichen(fz, ziel, 1, bz);
  char m[2][24]; bool inv;
  uint8_t n = meldungen(m, inv);
  balkenUnten(m[T->phase % n], inv);
}
// =====================================================================================

static void zeichne(Tafel& t) {
  t.neu = false;
  if (!t.oledOk) return;
  T = &t; G = OLEDS[t.id];
  t.gezeigt = uhrMinute();
  G->firstPage();
  do { drawScreen(); } while (G->nextPage());
}

// ---------------------------------------------------------- Eingangs-Warteschlange
#define Q_ANZAHL 8
#define Q_LAENGE 64
static char queue[Q_ANZAHL][Q_LAENGE];
static uint8_t qAnz = 0;
static unsigned long lastRx = 0;                             // letztes Lebenszeichen von My-Train
static bool spricht = false;
static unsigned long ruhigBis = 0;
static void sammle();

// ---------------------------------------------------------- DFPlayer (nur senden, 9600 Baud, Pin-Bitbang)
static bool tonOk = false;                                   // EIN DFPlayer für alle Tafeln
static void setzeTon(bool ok) {
  tonOk = ok;
  for (uint8_t i = 0; i < ANZAHL_TAFELN; i++) tafeln[i].tonOk = ok;
}
static void txByte(uint8_t b) {
  volatile uint8_t* out = portOutputRegister(digitalPinToPort(PIN_DF));
  uint8_t m = digitalPinToBitMask(PIN_DF), sreg = SREG;
  cli();
  *out &= ~m; delayMicroseconds(104);                        // Startbit
  for (uint8_t i = 0; i < 8; i++) {
    if (b & 1) *out |= m; else *out &= ~m;
    b >>= 1; delayMicroseconds(104);
  }
  *out |= m;                                                 // Stopbit
  SREG = sreg;                                               // Interrupts während des Stopbits wieder an
  delayMicroseconds(104);
}
static void dfSend(uint8_t cmd, uint8_t hi, uint8_t lo) {
  uint8_t f[10] = { 0x7E, 0xFF, 0x06, cmd, 0x00, hi, lo, 0, 0, 0xEF };
  uint16_t sum = 0;
  for (uint8_t k = 1; k < 7; k++) sum += f[k];
  sum = 0 - sum;
  f[7] = sum >> 8; f[8] = sum & 0xFF;
  for (uint8_t k = 0; k < 10; k++) txByte(f[k]);
}
static bool laeuft() { return digitalRead(PIN_BUSY) == LOW; }

// Start-Test: Datei 1 bei Lautstärke 0 starten; läuft sie an, sind DFPlayer und SD-Karte in Ordnung.
static bool dfTest() {
  for (uint8_t versuch = 0; versuch < 2; versuch++) {
    dfSend(0x12, 0, 1);
    unsigned long t = millis();
    while (millis() - t < 800) if (laeuft()) {
      dfSend(0x16, 0, 0);                                    // Stopp
      t = millis(); while (millis() - t < 500 && laeuft()) {}
      return true;
    }
    delay(150);
  }
  return false;
}
// Reset, SD-Karte wählen, stumm testen, dann Lautstärke einstellen
static bool dfStart() {
  dfSend(0x0C, 0, 0); delay(1500);                           // Reset
  dfSend(0x09, 0, 2); delay(300);                            // microSD-Karte wählen
  dfSend(0x06, 0, 0); delay(100);                            // Lautstärke 0 für den Test
  bool ok = dfTest();
  dfSend(0x06, 0, LAUTSTAERKE); delay(60);
  return ok;
}

// ---------------------------------------------------------- Anzeigen erkennen (I2C-Antwort der OLEDs)
static inline void pinLo(uint8_t p) { pinMode(p, OUTPUT); digitalWrite(p, LOW); }
static inline void pinHi(uint8_t p) { pinMode(p, INPUT_PULLUP); }
static uint8_t i2cPruefen(uint8_t scl, uint8_t sda, uint8_t adr) {   // liefert I2C_OK oder den Grund
  pinHi(scl); pinHi(sda); delayMicroseconds(I2C_US);
  if (digitalRead(scl) == LOW) return I2C_SCL_LOW;           // Bus klemmt
  if (digitalRead(sda) == LOW) return I2C_SDA_LOW;
  pinLo(sda); delayMicroseconds(I2C_US); pinLo(scl); delayMicroseconds(I2C_US);   // Start
  uint8_t b = adr << 1;
  for (uint8_t i = 0; i < 8; i++) {
    if (b & 0x80) pinHi(sda); else pinLo(sda);
    b <<= 1; delayMicroseconds(I2C_US); pinHi(scl); delayMicroseconds(I2C_US); pinLo(scl);
  }
  pinHi(sda); delayMicroseconds(I2C_US); pinHi(scl); delayMicroseconds(I2C_US);
  bool ack = digitalRead(sda) == LOW;                        // Display zieht SDA nach unten
  pinLo(scl); pinLo(sda); delayMicroseconds(I2C_US); pinHi(scl); delayMicroseconds(I2C_US); pinHi(sda);   // Stopp
  return ack ? I2C_OK : I2C_KEIN_ACK;
}
static bool starteOled(uint8_t i) {                          // mehrere Versuche: lange Leitungen und Displays starten manchmal spät
  for (uint8_t k = 0; k < OLED_START_VERSUCHE; k++) {
    oledGrund[i] = i2cPruefen(PIN_SCL[i], PIN_SDA[i], 0x3C);
    if (oledGrund[i] == I2C_OK) { oledStart(i); return true; }
    delay(OLED_START_PAUSE_MS);
  }
  return false;
}

// Anzeige weiterschalten (Wechsel der Hinweise, Uhrzeit). Während einer Ansage bleibt das Bild stehen.
static void tick() {
  if (spricht) return;
  unsigned long jetzt = millis();
  for (uint8_t i = 0; i < ANZAHL_TAFELN; i++) {
    Tafel& t = tafeln[i];
    if (!t.oledOk) continue;
    bool neu = t.neu;
    T = &t;
    if (t.a.zug && !t.a.gz && jetzt - t.phaseSeit >= WECHSEL_MS) {
      t.phaseSeit = jetzt;
      char m[2][24]; bool inv;
      if (meldungen(m, inv) > 1) { t.phase++; neu = true; }
    }
    if (uhrMinute() != t.gezeigt) neu = true;
    if (neu) zeichne(t);
  }
}

// ---------------------------------------------------------- Ansage-Abspielen
static uint16_t clipMs(int id) {
#ifdef CLIP_ANZAHL
  if (id >= 1 && id <= CLIP_ANZAHL) return pgm_read_word(&CLIP_MS[id - 1]);
#endif
  return 0;
}
static bool starte(uint8_t tafel, int id, unsigned long& t0) {   // Satzteil starten (bis zu 3 Versuche)
  for (uint8_t versuch = 1; versuch <= 3; versuch++) {
    dfSend(0x12, id >> 8, id & 0xFF);                        // Datei /mp3/00NN.mp3
    unsigned long t = millis();
    while (millis() - t < 700) {
      if (laeuft()) { t0 = millis(); return true; }
      sammle();
    }
    Serial.print(F("Tafel ")); Serial.print(tafel + 1); Serial.print(F(": Datei ")); Serial.print(id);
    Serial.print(F(" startet nicht, Versuch ")); Serial.println(versuch);
    delay(150);
  }
  Serial.print(F("FEHLER Tafel ")); Serial.print(tafel + 1); Serial.print(F(": Datei ")); Serial.print(id);
  Serial.println(F(" fehlt auf der SD-Karte oder DFPlayer antwortet nicht"));
  return false;
}
static bool warteEnde(unsigned long t0, unsigned int bisMs) {
  unsigned long hochSeit = 0;
  while (millis() - t0 < 40000UL) {
    if (bisMs && millis() - t0 >= bisMs) return false;
    sammle();
    if (laeuft()) hochSeit = 0;
    else if (hochSeit == 0) hochSeit = millis();
    else if (millis() - hochSeit >= 40) return true;
  }
  return true;
}
// Alle erkannten Displays neu einstellen und neu zeichnen, ohne sie auszuschalten (kein Blinken).
// Repariert Displays, die durch Störungen (z. B. vom Verstärker während einer Ansage) falsch anzeigen.
static void auffrischen() {
  for (uint8_t i = 0; i < ANZAHL_TAFELN; i++)
    if (tafeln[i].oledOk) { oledSanft(i); zeichne(tafeln[i]); }
}
static void fertig(Tafel& t) {
  spricht = false;
  ruhigBis = millis() + NACH_ANSAGE_MS;                      // Endbild kurz stehen lassen
  t.phaseSeit = millis();
  auffrischen();                                             // nach jeder Ansage alle Displays reparieren
}
// Spielt bis zu 3 Teile nacheinander (Gong, Teil 1, Teil 2); jeder startet VORLAUF_MS vor dem Ende des vorigen.
static void ansageFolge(Tafel& t, const int* ids, uint8_t n) {
  if (!tonOk) {                                              // kein Ton: nicht 3 x 3 Sekunden warten
    Serial.println(F("Keine Ansage: DFPlayer fehlt (wird jede Minute neu geprüft)"));
    return;
  }
  spricht = true;
  unsigned long s;
  bool frueh = false;
  if (starte(t.id, ids[0], s)) {
    for (uint8_t i = 1; i <= n; i++) {
      uint16_t d = clipMs(ids[i - 1]);
      unsigned int bis = (i < n && d > VORLAUF_MS + 300) ? d - VORLAUF_MS : 0;
      if (bis && frueh) bis += VORLAUF_MS;
      bool ende = warteEnde(s, bis);
      if (ende && frueh && millis() - s < VORLAUF_MS + 500UL) {      // früh gestarteter Teil lief nicht an
        if (!starte(t.id, ids[i - 1], s)) break;
        ende = warteEnde(s, bis);
      }
      if (i == n) break;
      if (ende) { if (!starte(t.id, ids[i], s)) break; frueh = false; }
      else { dfSend(0x12, ids[i] >> 8, ids[i] & 0xFF); s = millis(); frueh = true; }
    }
    Serial.print(F("Tafel ")); Serial.print(t.id + 1); Serial.println(F(": Ansage fertig"));
  } else setzeTon(false);
  fertig(t);
}
static void ansage(Tafel& t, int teil1, int teil2) {
  int ids[3] = { ID_GONG, teil1, teil2 };
  ansageFolge(t, ids, 3);
}
static bool alleBekannt(Tafel& t) {
  if (t.artIdx >= 0 && t.nrIdx >= 0 && t.zielIdx >= 0) return true;
  Serial.print(F("Keine Ansage: "));
  if (t.artIdx < 0) { Serial.print(F("Zugart \"")); Serial.print(t.a.art); Serial.print(F("\" ")); }
  if (t.nrIdx < 0) { Serial.print(F("Nummer ")); Serial.print(t.a.nr); Serial.print(' '); }
  if (t.zielIdx < 0) { Serial.print(F("Ziel \"")); Serial.print(t.a.ziel); Serial.print(F("\" ")); }
  Serial.println(F("fehlt in ansagen_ids.h"));
  return false;
}
static bool gleisOk(Tafel& t, int g) {
  if (g >= 1 && g <= ANZ_GLEISE) return true;
  Serial.print(F("Keine Ansage: Gleis ")); Serial.print(t.a.gleis); Serial.println(F(" hat keine Ansage"));
  return false;
}
static void sageEinfahrt(Tafel& t) {
  int g = atoi(t.a.gleis);
  if (!alleBekannt(t) || !gleisOk(t, g)) return;
  ansage(t, ID_EIN_P(g, t.artIdx, t.nrIdx), ID_EIN_Q(t.zielIdx));
}
static void sageGleiswechsel(Tafel& t) {
  int g = atoi(t.a.gleis);
  if (!alleBekannt(t) || !gleisOk(t, g)) return;
  ansage(t, ID_WECHSEL_P(t.artIdx, t.nrIdx), ID_WECHSEL_Q(t.zielIdx, g));
}
static void sageAusfall(Tafel& t) {
  if (!alleBekannt(t)) return;
  ansage(t, ID_INFO_P(t.artIdx, t.nrIdx), ID_AUS_Q(t.zielIdx));
}
static void sageVerspaetung(Tafel& t) {
  if (!alleBekannt(t)) return;
  int m = t.a.verspaetung > MAX_VERSPAETUNG ? MAX_VERSPAETUNG : t.a.verspaetung;
  ansage(t, ID_INFO_P(t.artIdx, t.nrIdx), ID_VERSP_Q(t.zielIdx, m));
}
static void sageDurchfahrt(Tafel& t) {
  int ids[2] = { ID_GONG, ID_DURCHFAHRT };
  ansageFolge(t, ids, 2);
}

// ---------------------------------------------------------- Datenzeile verarbeiten
static int suche(const char* const* liste, int anzahl, const char* wert) {
  for (int i = 0; i < anzahl; i++) if (strcmp(liste[i], wert) == 0) return i;
  return -1;
}
static void zeilenFehler(const char* warum) {
  Serial.print(F("Fehler in der Datenzeile: ")); Serial.println(warum);
}
static void verarbeite(char* z) {
  int nr = atoi(z);
  if (nr < 1 || nr > ANZAHL_TAFELN) return;
  Tafel& t = tafeln[nr - 1];
  Anz& a = t.a;
  // Die ersten fünf Felder von links, Verspätung und Hinweis von rechts: so darf das Ziel Bindestriche enthalten
  char* f[5]; char* p = z;
  for (uint8_t i = 0; i < 5; i++) {
    f[i] = p; char* d = strchr(p, '-');
    if (!d) { zeilenFehler("zu wenige Felder"); return; }
    *d = 0; p = d + 1;
  }
  char* c = strrchr(p, '-'); if (!c) { zeilenFehler("Hinweis fehlt"); return; }
  *c = 0; int code = atoi(c + 1);
  char* v = strrchr(p, '-'); if (!v) { zeilenFehler("Verspätung fehlt"); return; }
  *v = 0; int versp = atoi(v + 1);                           // p = Ziel
  if (code < 0 || code > 3) { zeilenFehler("Hinweis muss 0 bis 3 sein"); code = 0; }
  while (*p == ' ') p++;                                     // Leerzeichen am Rand des Ziels entfernen
  for (char* e = p + strlen(p); e > p && e[-1] == ' '; ) *--e = 0;

  setzeUhr(f[1]);
  memset(&a, 0, sizeof(a));
  strncpy(a.abf, f[2], sizeof(a.abf) - 1);
  strncpy(a.gleis, f[3], sizeof(a.gleis) - 1);
  char* q = f[4]; uint8_t k = 0;                             // Zugart (Buchstaben) und Nummer trennen
  while (*q == ' ') q++;
  while (*q && !isdigit(*q) && *q != ' ' && k < sizeof(a.art) - 1) a.art[k++] = toupper(*q++);
  while (*q && !isdigit(*q)) q++;
  a.nr = atoi(q);
  strncpy(a.ziel, p, sizeof(a.ziel) - 1);
  a.verspaetung = versp < 0 ? 0 : versp;
  a.code = code;
  a.zug = a.nr > 0;
  a.gz = (strcmp(a.art, "GZ") == 0);

  if (!a.zug) {                                              // kein Zug
    t.zugKey = 0; t.prevCode = 0; t.prevVersp = 0; t.phase = 0;
    zeichne(t); return;
  }
  t.artIdx = suche(ZUGART_KURZ, ANZ_ZUGARTEN, a.art);
  t.zielIdx = suche(BAHNHOF_NAME, ANZ_BAHNHOEFE, a.ziel);
  t.nrIdx = -1;
  for (int i = 0; i < ANZ_NUMMERN; i++) if (ZUGNUMMER[i] == a.nr) t.nrIdx = i;

  unsigned int key = a.nr;                                   // neuer Zug? Dann zählt der Hinweis wieder als neu
  for (const char* s = a.ziel; *s; s++) key = key * 31 + (uint8_t)*s;
  for (const char* s = a.abf; *s; s++) key = key * 31 + (uint8_t)*s;
  for (const char* s = a.art; *s; s++) key = key * 31 + (uint8_t)*s;
  if (key == 0) key = 1;                                     // 0 heißt "kein Zug"
  if (key != t.zugKey) { t.zugKey = key; t.prevCode = 0; t.prevVersp = 0; t.phase = 0; }

  if (a.code != t.prevCode) t.phase = 0;
  t.phaseSeit = millis();
  zeichne(t);

  char was = 0;                                              // Ansage nur bei einer Änderung
  if (a.gz) {
    if (a.code == 3 && t.prevCode != 3) was = 'D';           // Güterzug: nur Durchfahrt
  } else if (a.code != t.prevCode) {
    if (a.code == 3) was = 'E';
    else if (a.code == 1) was = 'G';
    else if (a.code == 2) was = 'X';
  } else if (a.verspaetung != t.prevVersp && a.verspaetung > 0 && a.code != 2 && a.code != 3) {
    was = 'V';
  }
  t.prevCode = a.code; t.prevVersp = a.verspaetung;
  switch (was) {
    case 'E': sageEinfahrt(t); break;
    case 'G': sageGleiswechsel(t); break;
    case 'X': sageAusfall(t); break;
    case 'V': sageVerspaetung(t); break;
    case 'D': sageDurchfahrt(t); break;
  }
}

// ---------------------------------------------------------- Eingang: UDP, Serieller Monitor, Demo
static uint16_t hash16(const char* s) {
  uint16_t h = 0x811C;
  while (*s) { h ^= (uint8_t)*s++; h *= 0x0193; }
  return h;
}
static void einreihen(const char* z, bool echt) {
  while (*z == ' ') z++;
  if (z[0] == 'H' || z[0] == 'h') {                          // Herzschlag "H" oder "H-14:30"
    if (echt) lastRx = millis() | 1;
    if (z[1] == '-') setzeUhr(z + 2);
    return;
  }
  int n = atoi(z);
  if (n < 1 || n > ANZAHL_TAFELN) return;
  if (echt) lastRx = millis() | 1;
  Tafel& t = tafeln[n - 1];
  uint16_t h = hash16(z);
  if (t.hashGilt && t.hash == h) return;                     // gleiche Zeile wie zuletzt: nichts zu tun
  uint8_t i = qAnz;
  int8_t letzte = -1;                                        // letzte wartende Zeile dieser Tafel
  for (uint8_t k = 0; k < qAnz; k++) if (atoi(queue[k]) == n) letzte = k;
  if (letzte >= 0) {                                         // gleicher Hinweis? Dann durch die neueste ersetzen
    const char* a = strrchr(queue[letzte], '-'); const char* b = strrchr(z, '-');
    if (a && b && atoi(a + 1) == atoi(b + 1)) i = letzte;
  }
  if (i == qAnz) {
    if (qAnz < Q_ANZAHL) qAnz++;
    else {                                                   // voll: letzte Zeile durch die neueste ersetzen
      i = Q_ANZAHL - 1;
      int alt = atoi(queue[i]);
      if (alt >= 1 && alt <= ANZAHL_TAFELN) tafeln[alt - 1].hashGilt = false;
      Serial.println(F("Warteschlange voll, eine Zeile verworfen"));
    }
  }
  strncpy(queue[i], z, Q_LAENGE - 1); queue[i][Q_LAENGE - 1] = 0;
  t.hash = h; t.hashGilt = true;
}

static char serPuffer[Q_LAENGE];
static uint8_t serLaenge = 0;
static void leseSerial() {
  while (Serial.available()) {
    char c = Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      serPuffer[serLaenge] = 0; serLaenge = 0;
      if (serPuffer[0]) einreihen(serPuffer, true);
      continue;
    }
    if (serLaenge < sizeof(serPuffer) - 1) serPuffer[serLaenge++] = c;
  }
}
#if MIT_ETHERNET
static char udpPuffer[Q_LAENGE * 4];
#endif
static void leseUdp() {
#if MIT_ETHERNET
  for (uint8_t paket = 0; paket < 4; paket++) {              // bis zu 4 wartende Pakete pro Durchlauf
    int n = udp.parsePacket();
    if (n <= 0) return;
    n = udp.read(udpPuffer, sizeof(udpPuffer) - 1);
    if (n <= 0) return;
    udpPuffer[n] = 0;
    char* z = udpPuffer;                                     // mehrere Zeilen in einem Paket erlaubt
    while (z && *z) {
      char* ende = strpbrk(z, "\r\n");
      if (ende) *ende = 0;
      if (*z) einreihen(z, true);
      z = ende ? ende + 1 : nullptr;
    }
  }
#endif
}

// ---------------------------------------------------------- Statusanzeige (LCD) und Überwachung
static bool netzOk() {
#if MIT_ETHERNET
  // Hinweis: Shields mit W5100 kennen keinen Link-Status (Unknown), dann zählt nur "Hardware gefunden".
  return Ethernet.hardwareStatus() != EthernetNoHardware && Ethernet.linkStatus() != LinkOFF;
#else
  return false;
#endif
}
static bool trainOk() { return lastRx != 0 && millis() - lastRx < TRAIN_TIMEOUT; }

static char lcdAlt[2][17];
static void lcdZeile(uint8_t zeile, const char* s) {
  char buf[17]; snprintf(buf, sizeof(buf), "%-16s", s);
  if (strcmp(buf, lcdAlt[zeile]) == 0) return;               // nur bei Änderung schreiben (kein Flackern)
  strcpy(lcdAlt[zeile], buf);
  if (lcd) { lcd->setCursor(0, zeile); lcd->print(buf); }
}
static void lcdStatus() {
  if (!lcd) return;
  uint8_t disp = 0;
  for (uint8_t i = 0; i < ANZAHL_TAFELN; i++) disp += tafeln[i].oledOk;
  char z1[17], z2[17], fehler[ANZAHL_TAFELN + 3][17]; uint8_t nf = 0;
  static uint8_t lcdSchritt = 0; static unsigned long lcdSeit = 0;
  bool net = netzOk(), tr = trainOk();
  snprintf(z1, sizeof(z1), "Netz %s Train %s", net ? "OK" : "--", tr ? "OK" : "--");
  snprintf(z2, sizeof(z2), "Disp %d/%d Ton %s", disp, ANZAHL_TAFELN, tonOk ? "OK" : "--");
  if (!net) strcpy(fehler[nf++], "! Kein Netzwerk");
  if (!tr) strcpy(fehler[nf++], "! Kein My-Train");
  for (uint8_t i = 0; i < ANZAHL_TAFELN; i++) {                // fehlende Displays mit Grund, z. B. "! Disp4 k.Antw"
    if (!tafeln[i].oledOk) snprintf(fehler[nf++], 17, "! Disp%d %s", i + 1, grundText(oledGrund[i]));
    else if (oledVerloren[i]) snprintf(fehler[nf++], 17, "Disp%d %ux weg", i + 1, oledVerloren[i]);   // war zwischendurch weg
  }
  if (!tonOk) strcpy(fehler[nf++], "! Ton fehlt");
  lcdZeile(0, z1);
  if (nf == 0) { lcdZeile(1, z2); return; }
  if (millis() - lcdSeit >= 2000) { lcdSeit = millis(); lcdSchritt++; }   // Zusammenfassung und jede Meldung je 2 s,
  if (lcdSchritt > nf) lcdSchritt = 0;                       // immer der Reihe nach (auch wenn der Mega kurz beschäftigt war)
  lcdZeile(1, lcdSchritt == 0 ? z2 : fehler[lcdSchritt - 1]);
}

static unsigned long tProbe = 0, tLcd = 0, tTon = 0, tFrisch = 0;
static void wartung() {
  unsigned long n = millis();
  if (n - tProbe >= 3000) {                                  // sind alle Displays noch da?
    tProbe = n;
    for (uint8_t i = 0; i < ANZAHL_TAFELN; i++) {
      uint8_t grund = i2cPruefen(PIN_SCL[i], PIN_SDA[i], 0x3C);
      if (grund != oledGrund[i]) {                           // Diagnose: jede Änderung melden
        Serial.print(millis() / 1000); Serial.print(F(" s  Display ")); Serial.print(i + 1);
        Serial.print(F(": ")); Serial.print(grundText(oledGrund[i])); Serial.print(F(" -> ")); Serial.println(grundText(grund));
      }
      oledGrund[i] = grund;
      bool ok = grund == I2C_OK;
      if (ok) {
        oledFehlt[i] = 0;
        if (!tafeln[i].oledOk) {                             // wieder da: neu starten und zeichnen
          oledStart(i); tafeln[i].oledOk = true; tafeln[i].neu = true;
          Serial.print(F("Display ")); Serial.print(i + 1); Serial.println(F(" wieder da"));
        }
      } else if (tafeln[i].oledOk && ++oledFehlt[i] >= OLED_FEHLT_NACH) {   // eine Störung allein reicht nicht
        tafeln[i].oledOk = false; oledVerloren[i]++;
        Serial.print(F("Display ")); Serial.print(i + 1); Serial.print(F(" antwortet nicht (")); Serial.print(grundText(grund));
        Serial.print(F("), schon ")); Serial.print(oledVerloren[i]); Serial.println(F(" mal weg"));
      }
    }
  }
#if OLED_AUFFRISCHEN_MS > 0
  if (!spricht && n - tFrisch >= OLED_AUFFRISCHEN_MS) {      // Displays neu einstellen: falls eines nach einer Störung
    tFrisch = n;                                             // dunkel ist, obwohl es antwortet, ist es danach wieder an
    auffrischen();
  }
#endif
  if (n - tLcd >= 500) { tLcd = n; lcdStatus(); }
  if (!spricht && qAnz == 0 && n - tTon >= 60000UL) {        // fehlenden Ton gelegentlich neu testen
    tTon = n;
    if (!tonOk) { setzeTon(dfStart()); if (tonOk) Serial.println(F("DFPlayer wieder da")); }
  }
}
static void sammle() {
  leseSerial();
  leseUdp();
  wartung();
}

#if DEMO_MODUS
const char DEMO_Z0[] PROGMEM = "1-14:25-14:32-1-RE4711-Lucy Mountain-0-0";
const char DEMO_Z1[] PROGMEM = "1-14:27-14:32-1-RE4711-Lucy Mountain-5-0";
const char DEMO_Z2[] PROGMEM = "2-14:30-14:40-2-RB4711-Mamavill-0-0";
const char DEMO_Z3[] PROGMEM = "1-14:36-14:32-1-RE4711-Lucy Mountain-5-3";
const char DEMO_Z4[] PROGMEM = "2-14:38-14:40-2-RB4711-Mamavill-0-3";
const char DEMO_Z5[] PROGMEM = "3-14:44-14:55-1-RE4711-Papa City-0-2";
const char DEMO_Z6[] PROGMEM = "3-14:48-14:52-1-GZ4711-Papa City-0-3";
const char DEMO_Z7[] PROGMEM = "1-15:00-00:00-1-0-0-0-0";
const char* const DEMO[] PROGMEM = { DEMO_Z0, DEMO_Z1, DEMO_Z2, DEMO_Z3, DEMO_Z4, DEMO_Z5, DEMO_Z6, DEMO_Z7 };
#define DEMO_ANZAHL 8
static uint8_t demoNr = 0;
static unsigned long demoNaechste = 0;
static void demo() {
  if (qAnz > 0 || spricht || (long)(millis() - demoNaechste) < 0) return;
  char z[Q_LAENGE];
  strncpy_P(z, (const char*)pgm_read_ptr(&DEMO[demoNr]), sizeof(z) - 1); z[sizeof(z) - 1] = 0;
  demoNr = (demoNr + 1) % DEMO_ANZAHL;
  einreihen(z, false);
}
#endif

// ---------------------------------------------------------- Start
static void lcdStart() {
#if LCD_I2C
  uint8_t adr = LCD_ADRESSE;
  if (!adr) {
    Wire.begin();
    const uint8_t kand[2] = { 0x27, 0x3F };
    for (uint8_t k = 0; k < 2 && !adr; k++) { Wire.beginTransmission(kand[k]); if (Wire.endTransmission() == 0) adr = kand[k]; }
  }
  if (!adr) { Serial.println(F("LCD nicht gefunden (Adresse 0x27/0x3F)")); return; }
  lcd = new LiquidCrystal_I2C(adr, 16, 2);
  lcd->init(); lcd->backlight();
#else
  lcd = &lcdObj;
  lcd->begin(16, 2);
#endif
  lcd->clear();
  lcdZeile(0, "Bahnhofsanzeige"); lcdZeile(1, "startet ...");
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_DF, OUTPUT); digitalWrite(PIN_DF, HIGH);      // Ruhepegel der seriellen Leitung zum DFPlayer
  pinMode(PIN_BUSY, INPUT_PULLUP);
#if MIT_ETHERNET
  pinMode(4, OUTPUT); digitalWrite(4, HIGH);                 // microSD-Buchse des Shields gleich abschalten
  pinMode(10, OUTPUT); digitalWrite(10, HIGH);               // W5100/W5500 bis zum Start abwählen
  pinMode(53, OUTPUT);                                       // SPI-Master braucht Pin 53 als Ausgang
#endif
  lcdStart();
  for (uint8_t i = 0; i < ANZAHL_TAFELN; i++) {
    memset(&tafeln[i], 0, sizeof(Tafel));
    tafeln[i].id = i; tafeln[i].artIdx = tafeln[i].nrIdx = tafeln[i].zielIdx = -1;
  }
  uhrBasis = 0; uhrRef = millis();
  lcdZeile(1, "Warte auf Strom");
  while (millis() < START_WARTEN_MS) {}                      // Netzteil, Displays und Shield hochfahren lassen
  for (uint8_t i = 0; i < ANZAHL_TAFELN; i++) OLEDS[i]->getU8x8()->gpio_and_delay_cb = langsamerI2C;   // eigener I2C-Takt
  for (uint8_t i = 0; i < ANZAHL_TAFELN; i++) {              // Displays erkennen und starten
    char b[17]; snprintf(b, sizeof(b), "Suche Disp %d", i + 1); lcdZeile(1, b);
    if (starteOled(i)) tafeln[i].oledOk = true;
    else { Serial.print(F("Display ")); Serial.print(i + 1); Serial.print(F(" nicht gefunden: ")); Serial.println(grundText(oledGrund[i])); }
    zeichne(tafeln[i]);
  }
#if MIT_ETHERNET
  lcdZeile(1, "Starte Netz ...");                            // Netz zuerst, damit keine Pakete verloren gehen
  for (uint8_t k = 0; k < ETHERNET_VERSUCHE; k++) {        // Shield bekommt mehrere Versuche
    Ethernet.begin(MAC_ADRESSE, IP_ADRESSE);
    if (Ethernet.hardwareStatus() != EthernetNoHardware) break;
    Serial.print(F("Ethernet-Shield meldet sich nicht, Versuch ")); Serial.println(k + 1);
    delay(1000);
  }
  udp.begin(UDP_PORT);
  Serial.print(F("IP ")); Serial.println(Ethernet.localIP());
  if (Ethernet.hardwareStatus() == EthernetNoHardware) Serial.println(F("FEHLER: Ethernet-Shield nicht gefunden"));
#endif
  lcdZeile(1, "Teste Ton ...");
  delay(600);
  setzeTon(dfStart());
  if (!tonOk) Serial.println(F("FEHLER: DFPlayer oder SD-Karte antwortet nicht (Datei 0001.mp3 fehlt?)"));
  tTon = millis();
  lcdStatus();
  Serial.println(F("Bahnhofsanzeige bereit."));
}

void loop() {
  sammle();
  if (!spricht && qAnz > 0 && (long)(millis() - ruhigBis) >= 0) {   // nächste Zeile erst nach Ende der Ansage
    char z[Q_LAENGE];
    strcpy(z, queue[0]);
    for (uint8_t i = 1; i < qAnz; i++) strcpy(queue[i - 1], queue[i]);
    qAnz--;
    verarbeite(z);
#if DEMO_MODUS
    demoNaechste = millis() + DEMO_PAUSE_MS;                 // Pause zählt ab Ende der Ansage
#endif
  }
#if DEMO_MODUS
  demo();
#endif
  tick();
}
