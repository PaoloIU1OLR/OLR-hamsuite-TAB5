// home_extra.h - v2.24: dati "nuovi" per la schermata principale (Home a riquadri), richiesta
// dell'utente (04/12/2026). Due parti indipendenti, entrambe solo calcolo locale (nessun accesso
// a rete o SD, nessun task):
//
//  1) sunTimes(): alba/tramonto al locatore, calcolati sul Tab5 senza internet
//     (algoritmo "Sunrise/Sunset" dell'Almanac for Computers, precisione ~1-2 minuti).
//  2) batt::   stima dell'autonomia residua dalla velocita' di scarica misurata (serve
//     almeno qualche minuto e 2% di calo per dare un numero).
// (La propagazione da hamqsl.com, prevista inizialmente, e' stata tolta su richiesta dell'utente.)
#pragma once
#include <Arduino.h>
#include <math.h>
#include <time.h>

// ----------------------------------------------------------------------------- 1) SOLE
// Ore UTC (decimali) di alba e tramonto per la data indicata. false se il sole non sorge o
// non tramonta (latitudini polari). Zenith 90.833 = alba/tramonto "ufficiali".
inline bool sunTimes(int year, int month, int day, double lat, double lon, double &riseH, double &setH) {
  const double D2R = M_PI / 180.0, R2D = 180.0 / M_PI, zenith = 90.833;
  int N1 = (int) floor(275 * month / 9.0), N2 = (int) floor((month + 9) / 12.0);
  int N3 = (int) (1 + floor((year - 4 * floor(year / 4.0) + 2) / 3.0));
  int N = N1 - (N2 * N3) + day - 30;
  double lngHour = lon / 15.0;
  for (int pass = 0; pass < 2; pass++) {
    bool rising = (pass == 0);
    double t = N + ((rising ? 6.0 : 18.0) - lngHour) / 24.0;
    double M = (0.9856 * t) - 3.289;
    double L = M + (1.916 * sin(M * D2R)) + (0.020 * sin(2 * M * D2R)) + 282.634;
    L = fmod(L + 360.0, 360.0);
    double RA = R2D * atan(0.91764 * tan(L * D2R));
    RA = fmod(RA + 360.0, 360.0);
    double Lq = floor(L / 90.0) * 90.0, RAq = floor(RA / 90.0) * 90.0;
    RA = (RA + (Lq - RAq)) / 15.0;
    double sinDec = 0.39782 * sin(L * D2R), cosDec = cos(asin(sinDec));
    double cosH = (cos(zenith * D2R) - (sinDec * sin(lat * D2R))) / (cosDec * cos(lat * D2R));
    if (cosH > 1 || cosH < -1) return false;
    double H = rising ? 360.0 - R2D * acos(cosH) : R2D * acos(cosH);
    H /= 15.0;
    double T = H + RA - (0.06571 * t) - 6.622;
    double UT = fmod(T - lngHour + 48.0, 24.0);
    if (rising) riseH = UT; else setH = UT;
  }
  return true;
}

inline String fmtHourMin(double h) {
  int m = (int) lround(h * 60.0) % (24 * 60);
  char b[8]; snprintf(b, sizeof(b), "%02d:%02d", m / 60, m % 60);
  return String(b);
}

// ----------------------------------------------------------------------------- 2) BATTERIA
namespace batt {
// Riferimento: livello e istante dall'ultima volta che si e' smesso di caricare (o dall'avvio).
inline int &refLevel() { static int v = -1; return v; }
inline unsigned long &refMs() { static unsigned long v = 0; return v; }

// Minuti di autonomia stimati, -1 se non ancora stimabile (in carica, dati insufficienti).
inline int minutesLeft(int level, bool charging) {
  unsigned long now = millis();
  if (charging || level < 0 || level > 100) { refLevel() = -1; return -1; }
  if (refLevel() < 0 || level > refLevel()) { refLevel() = level; refMs() = now; return -1; }
  int drop = refLevel() - level;
  unsigned long el = now - refMs();
  if (drop < 2 || el < 5UL * 60UL * 1000UL) return -1;
  double perMin = drop / (el / 60000.0);
  if (perMin <= 0) return -1;
  return (int) (level / perMin);
}
} // namespace batt
