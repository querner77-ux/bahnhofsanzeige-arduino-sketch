#pragma once
#include <Arduino.h>
struct Gl { uint8_t adv; int8_t xo, yo; uint8_t w, h; const uint8_t* bmp; };
struct Anz {
  bool zug;             // false = kein Zug
  bool gz;              // Güterzug (Zugdurchfahrt)
  char gleis[4];
  char art[5];          // RE, RB, SZ, GZ ...
  int nr;
  char ziel[24];
  char abf[6];          // planmäßige Abfahrt HH:MM
  int verspaetung;      // Minuten
  uint8_t code;         // 0 nichts, 1 Gleiswechsel, 2 Zugausfall, 3 Einfahrt
};
struct Tafel {
  uint8_t id;                          // 0 bis 4
  Anz a;
  int artIdx, nrIdx, zielIdx;          // Nummern der Bausteine, -1 = unbekannt
  uint16_t gezeigt;                    // zuletzt gezeigte Minute
  unsigned int zugKey;
  uint8_t prevCode, phase;
  int prevVersp;
  unsigned long phaseSeit;
  bool oledOk, tonOk, neu;
  uint16_t hash; bool hashGilt;        // letzte eingereihte Zeile (gegen Doppelte)
};
