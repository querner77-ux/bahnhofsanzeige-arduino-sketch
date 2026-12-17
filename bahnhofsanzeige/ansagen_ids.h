// Automatisch erzeugt von ansagen_erzeugen.py. Nicht von Hand ändern.
#pragma once

#define ANZ_GLEISE 2
#define ANZ_ZUGARTEN 3
#define ANZ_NUMMERN 1
#define ANZ_BAHNHOEFE 3
#define MAX_VERSPAETUNG 60

// Dateinummern der Satzteile (Ordner mp3 auf der SD-Karte)
#define ID_DURCHFAHRT 1
#define ID_GONG 206
// Einfahrt: Teil 1 (Gleis g = 1.., Zugart a, Nummer n), Teil 2 (Ziel z)
#define ID_EIN_P(g,a,n)   (2 + ((g) - 1) * ANZ_ZUGARTEN * ANZ_NUMMERN + (a) * ANZ_NUMMERN + (n))
#define ID_EIN_Q(z)       (14 + (z))
// Information (Zugausfall, Verspätung): Teil 1 (Zugart a, Nummer n)
#define ID_INFO_P(a,n)    (8 + (a) * ANZ_NUMMERN + (n))
#define ID_AUS_Q(z)       (17 + (z))
#define ID_VERSP_Q(z,m)   (26 + (z) * MAX_VERSPAETUNG + (m) - 1)
// Gleiswechsel: Teil 1 (Zugart a, Nummer n), Teil 2 (Ziel z, neues Gleis g)
#define ID_WECHSEL_P(a,n) (11 + (a) * ANZ_NUMMERN + (n))
#define ID_WECHSEL_Q(z,g) (20 + (z) * ANZ_GLEISE + (g) - 1)

// Texte für das Display und die Zuordnung, gleiche Reihenfolge wie oben
const char* const ZUGART_KURZ[ANZ_ZUGARTEN] = { "RE", "RB", "SZ" };
const int ZUGNUMMER[ANZ_NUMMERN] = { 4711 };
const char* const BAHNHOF_NAME[ANZ_BAHNHOEFE] = { "Mamavill", "Lucy Mountain", "Papa City" };

// Länge der Satzteile in Millisekunden (0 = unbekannt). Der Sketch startet damit Teil 2 früh.
#define CLIP_ANZAHL 206
const uint16_t CLIP_MS[CLIP_ANZAHL] PROGMEM = {
  3500, 1800, 1800, 1800, 1800, 1800, 1800, 1800, 1800, 1800, 1800, 1800, 1800, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000,
  3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 3000, 2300,
};
