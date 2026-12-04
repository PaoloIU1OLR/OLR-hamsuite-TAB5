// sat_core.h - motore Satelliti (SGP4/TLE/ricerca passaggi/Doppler), PORTATO dalla OLR Suite
// Cardputer v2.8 (sezione "satelliti, passaggi, tracking" del .ino principale, righe
// ~4930-5920 + download TLE ~6490-6700). Namespace satcore::.
//
// Cosa contiene (motore, nessuna UI):
//  - Elenco satelliti/transponder (/705SAT/sats.txt sulla SD, STESSO percorso della Cardputer
//    cosi' la SD resta condivisibile) e modello orbitale SGP4 (sgp4lite.h, identico).
//  - Download TLE da Celestrak (fallback AMSAT), salvati su /705SAT/tle.txt (stesso percorso).
//  - Ricerca dei prossimi passaggi (in background, a piccoli passi, come l'originale) e
//    calcolo del passaggio immediato per il tracking (findNextPass).
//  - Satellite DEMO (passaggio simulato, nessun TLE necessario): utile per provare Doppler e
//    Rotore senza aspettare un satellite vero, IDENTICO all'originale.
//  - Glue col Rotore (vedi espnow_loop_rotor.h/panel_rotor.h): calcolo del centro-arco e invio
//    dell'intero passaggio con RCMD_PASS_LOAD (rotorSendPass), o inseguimento continuo GOTO al
//    secondo (rotorTick) come fallback se il rotore non e' ancora calibrato/caricato.
//
// Cosa NON e' (ancora) qui: il motore che aggancia Doppler/frequenza alla RADIO durante il
// tracking (dopplerStep/engState/ricerca nei transponder lineari/ripristino VFO della
// Cardputer) - e' un sottosistema CAT separato, multi-radio (IC-705/Xiegu/QMX/uSDX) sulla
// Cardputer: lasciato per un passo successivo. Qui trkDopK()/trkUpFor() calcolano il fattore
// e la frequenza, pronti per essere usati, ma non c'e' ancora chi li invia in automatico alla
// radio durante il tracking - va aggiunto nel pannello Satelliti insieme al calcolo Doppler.
//
// Semplificazioni rispetto all'originale (documentate, non "sparite silenziosamente"):
//  - Il download TLE qui e' una funzione sincrona e bloccante (updateTleNow()), senza la
//    logica Cardputer di condivisione WiFi con la radio in modo AP (il Tab5 gestisce la
//    connessione WiFi radio/Cluster/ESP-NOW a livello di pannelli, non ancora coordinata
//    automaticamente con questo download - va presa a mano: WiFi connesso prima di
//    aggiornare i TLE).
//  - Quota stazione (qthAltM): esposta in Settaggi da v0.84 (config.stationAltM, copiata qui
//    in qthAltM() all'ingresso nel pannello Satelliti) - prima era fissa a 0 m, come se non
//    fosse mai stata impostata sulla Cardputer (che la aggiorna solo da un eventuale GPS).
#pragma once
#include <Arduino.h>
#include <SD.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <ctype.h>
#include "sgp4lite.h"
#include "i18n.h"   // v2.20
#include "espnow_loop_rotor.h"   // riusa rotornow:: (gia' portato in v0.60) per mandare il passaggio

namespace satcore {

// ---------------- Elenco satelliti/transponder ----------------
enum { XP_FM = 0, XP_LIN = 1, XP_LINN = 2 };

struct Xpdr {
    char label[12];
    uint32_t norad;
    uint8_t type;
    uint32_t upLo, upHi, dnLo, dnHi;   // Hz
    uint16_t tone10;                   // CTCSS x10 (670 = 67.0 Hz), 0 = nessuno
    char note[40];
    uint8_t sat;                       // indice in sats[]
};

struct Sat {
    char name[10];
    uint32_t norad;
    bool hasTle;
    bool fav;
    sgp4lite::Model m;
};

struct Pass {
    uint8_t sat;
    uint32_t aos, tca, los;   // secondi dal 2000 (UTC)
    float maxEl, aosAz, losAz;
};

#define DIR_705   "/705SAT"
#define SATS_FILE "/705SAT/sats.txt"
#define TLE_FILE  "/705SAT/tle.txt"
#define TLE_TMP   "/705SAT/tle.new"
#define PASSES_CACHE_FILE "/705SAT/passes_cache.txt"   // v2.1x: ultimo elenco passaggi calcolato, vedi savePassesCache()

constexpr int MAX_XP = 40;
constexpr int MAX_SATS = 28;
constexpr int MAX_PASSES = 50;
constexpr int TRK_PTS = 48;
static_assert(TRK_PTS == ROTOR_PASS_MAX_PTS, "TRK_PTS deve combaciare col rotore");
#define DEMO_NORAD 99999u

inline Xpdr *xps() { static Xpdr v[MAX_XP] = {}; return v; }
inline int &nXp()   { static int v = 0; return v; }
inline Sat *sats()  { static Sat v[MAX_SATS] = {}; return v; }
inline int &nSats() { static int v = 0; return v; }
inline Pass *passes() { static Pass v[MAX_PASSES] = {}; return v; }
inline int &nPasses() { static int v = 0; return v; }
inline int &minElev() { static int v = 10; return v; }          // elevazione minima dei passaggi elencati
inline char *favList() { static char v[160] = ""; return v; }
inline bool &favDefault() { static bool v = true; return v; }

inline float &trkAz(int i) { static float v[TRK_PTS] = {}; return v[i]; }
inline float &trkEl(int i) { static float v[TRK_PTS] = {}; return v[i]; }
inline int &trkSat()  { static int v = 0; return v; }
inline int &trkXp()   { static int v = 0; return v; }
inline Pass &trkPass() { static Pass v = {}; return v; }
inline bool &trkPassOk() { static bool v = false; return v; }

static const uint32_t defaultFavs[] = {27607, 43017, 61781, 25544, 44909, 24278, 7530, 39444};
static const char *const defaultSats[] = {
    "# 705-Sat / OLR Suite Tab5 - elenco satelliti (una riga per transponder). Modificabile a mano.",
    "# NOME;NORAD;TIPO;UP_DA;UP_A;DN_DA;DN_A;TONO;NOTE",
    "# TIPO: FM, LIN (lineare invertente), LINN (lineare non invertente). Frequenze in MHz, tono in Hz (0 = nessuno).",
    "SO-50;27607;FM;145.850;145.850;436.795;436.795;67.0;Attivare con 74.4 Hz per 2 s",
    "AO-91;43017;FM;435.250;435.250;145.960;145.960;67.0;Solo al sole (batteria debole)",
    "AO-123;61781;FM;145.850;145.850;435.400;435.400;67.0;ASRTU-1",
    "ISS;25544;FM;145.990;145.990;437.800;437.800;67.0;Ripetitore FM, quando attivo",
    "PO-101;43678;FM;437.500;437.500;145.900;145.900;141.3;Su programma, in degrado",
    "CAS-3H;40908;FM;144.350;144.350;437.200;437.200;0;LilacSat-2, senza orari fissi",
    "RS95S;67291;FM;145.920;145.920;436.950;436.950;67.0;QMR-KWT-2, in test",
    "RS-44;44909;LIN;145.935;145.995;435.610;435.670;0;Beacon CW 435.605",
    "FO-29;24278;LIN;145.900;146.000;435.800;435.900;0;Acceso su programma",
    "AO-7 B;7530;LIN;432.125;432.175;145.925;145.975;0;Solo al sole",
    "AO-7 A;7530;LINN;145.850;145.950;29.400;29.500;0;Solo al sole, downlink 10 m",
    "AO-73;39444;LIN;435.130;435.150;145.950;145.970;0;Transponder in eclisse",
    "JO-97;43803;LIN;435.100;435.120;145.855;145.875;0;Telemetria guasta",
    "TO-108;44881;LIN;435.270;435.290;145.915;145.935;0;Intermittente",
};

inline uint32_t mhzToHz(const String &s) { return (uint32_t)(atof(s.c_str()) * 1000000.0 + 0.5); }

inline void addXpdrLine(const String &lineIn) {
    String line = lineIn; line.trim();
    if (line.length() == 0 || line[0] == '#' || nXp() >= MAX_XP) return;
    String f[9]; int n = 0, start = 0;
    for (int i = 0; i <= (int)line.length() && n < 9; i++) {
        if (i == (int)line.length() || line[i] == ';') { f[n] = line.substring(start, i); f[n].trim(); n++; start = i + 1; }
    }
    if (n < 8) return;
    Xpdr &x = xps()[nXp()];
    memset(&x, 0, sizeof(x));
    strncpy(x.label, f[0].c_str(), sizeof(x.label) - 1);
    x.norad = (uint32_t)strtoul(f[1].c_str(), nullptr, 10);
    String t = f[2]; t.toUpperCase();
    x.type = (t == "FM") ? XP_FM : (t == "LINN" ? XP_LINN : XP_LIN);
    x.upLo = mhzToHz(f[3]); x.upHi = mhzToHz(f[4]);
    x.dnLo = mhzToHz(f[5]); x.dnHi = mhzToHz(f[6]);
    if (x.upHi < x.upLo) { uint32_t s = x.upHi; x.upHi = x.upLo; x.upLo = s; }
    if (x.dnHi < x.dnLo) { uint32_t s = x.dnHi; x.dnHi = x.dnLo; x.dnLo = s; }
    x.tone10 = (uint16_t)(atof(f[7].c_str()) * 10.0 + 0.5);
    if (n > 8) strncpy(x.note, f[8].c_str(), sizeof(x.note) - 1);
    if (x.norad == 0 || x.dnLo == 0) return;

    int si = -1;
    for (int i = 0; i < nSats(); i++) if (sats()[i].norad == x.norad) { si = i; break; }
    if (si < 0) {
        if (nSats() >= MAX_SATS) return;
        si = nSats()++;
        Sat &s = sats()[si];
        memset(&s, 0, sizeof(s));
        s.norad = x.norad;
        int k = 0;
        while (x.label[k] && x.label[k] != ' ' && k < (int)sizeof(s.name) - 1) { s.name[k] = x.label[k]; k++; }
        s.name[k] = 0;
    }
    x.sat = si;
    nXp()++;
}

inline bool favContains(uint32_t norad) {
    if (favDefault()) {
        for (unsigned i = 0; i < sizeof(defaultFavs) / sizeof(defaultFavs[0]); i++) if (defaultFavs[i] == norad) return true;
        return false;
    }
    char b[12]; snprintf(b, sizeof(b), "%lu", (unsigned long)norad);
    const char *p = favList(); size_t bl = strlen(b);
    while (*p) {
        if (strncmp(p, b, bl) == 0 && (p[bl] == ',' || p[bl] == 0)) return true;
        p = strchr(p, ','); if (!p) break; p++;
    }
    return false;
}

inline void buildFavList() {
    favList()[0] = 0;
    for (int i = 0; i < nSats(); i++) {
        if (!sats()[i].fav) continue;
        char b[12]; snprintf(b, sizeof(b), "%s%lu", favList()[0] ? "," : "", (unsigned long)sats()[i].norad);
        strncat(favList(), b, sizeof(favList()) - strlen(favList()) - 1);
    }
    favDefault() = false;
}

// Carica /705SAT/sats.txt (la crea coi valori di default se manca) in xps()/sats().
inline void loadSats() {
    nXp() = 0; nSats() = 0;
    const int nDef = sizeof(defaultSats) / sizeof(defaultSats[0]);
    if (!SD.exists(DIR_705)) SD.mkdir(DIR_705);
    if (!SD.exists(SATS_FILE)) {
        File f = SD.open(SATS_FILE, FILE_WRITE);
        if (f) { for (int i = 0; i < nDef; i++) f.printf("%s\n", defaultSats[i]); f.close(); }
    }
    if (SD.exists(SATS_FILE)) {
        File f = SD.open(SATS_FILE, FILE_READ);
        if (f) { while (f.available()) addXpdrLine(f.readStringUntil('\n')); f.close(); }
    }
    if (nXp() == 0) for (int i = 0; i < nDef; i++) addXpdrLine(String(defaultSats[i]));
    addXpdrLine("DEMO;99999;FM;145.850;145.850;436.795;436.795;67.0;Prova: il passaggio parte dopo ~12 s");
    addXpdrLine("DEMO LIN;99999;LIN;145.935;145.995;435.610;435.670;0;Prova lineare (come RS-44)");
    for (int i = 0; i < nSats(); i++) sats()[i].fav = favContains(sats()[i].norad) && sats()[i].norad != DEMO_NORAD;
}

// Legge /705SAT/tle.txt (nome, riga1, riga2) e prepara il modello SGP4 di ogni satellite.
inline void loadTle() {
    for (int i = 0; i < nSats(); i++) sats()[i].hasTle = (sats()[i].norad == DEMO_NORAD);
    if (!SD.exists(TLE_FILE)) return;
    File f = SD.open(TLE_FILE, FILE_READ);
    if (!f) return;
    String prev = "";
    while (f.available()) {
        String line = f.readStringUntil('\n'); line.trim();
        if (line.startsWith("2 ") && prev.startsWith("1 ") && line.length() >= 69 && prev.length() >= 69) {
            sgp4lite::Elements e;
            if (sgp4lite::parseTLE(prev.c_str(), line.c_str(), e)) {
                for (int i = 0; i < nSats(); i++) {
                    if (sats()[i].norad != e.norad) continue;
                    sgp4lite::init(e, sats()[i].m);
                    sats()[i].hasTle = sats()[i].m.ok;
                }
            }
        }
        prev = line;
    }
    f.close();
}

// ---------------- Orologio / posizione osservatore ----------------
inline uint32_t &clockBaseEpoch() { static uint32_t v = 0; return v; }
inline unsigned long &clockRefMillis() { static unsigned long v = 0; return v; }
inline bool &clockSet() { static bool v = false; return v; }
inline uint32_t nowEpoch() { return clockBaseEpoch() + (millis() - clockRefMillis()) / 1000UL; }
inline double nowT() { return (double)clockBaseEpoch() + (double)(millis() - clockRefMillis()) / 1000.0; }
// Da chiamare quando si ha un'ora certa (NTP o manuale): now = secondi UNIX (1970).
inline void setClockFromUnix(time_t now) {
    clockBaseEpoch() = (uint32_t)(now - 946684800L);   // -> secondi dal 2000-01-01
    clockRefMillis() = millis();
    clockSet() = true;
}

inline double &qthLat() { static double v = 0; return v; }
inline double &qthLon() { static double v = 0; return v; }
inline int &qthAltM()   { static int v = 0; return v; }   // da v0.84 esposto in Settaggi (config.stationAltM)
inline bool &qthOk()    { static bool v = false; return v; }
inline sgp4lite::Observer &obs() { static sgp4lite::Observer v = {}; return v; }

inline bool locToLatLon(const char *loc, double &lat, double &lon) {
    int n = strlen(loc);
    if (n != 4 && n != 6) return false;
    char a = toupper(loc[0]), b = toupper(loc[1]);
    if (a < 'A' || a > 'R' || b < 'A' || b > 'R') return false;
    if (!isdigit(loc[2]) || !isdigit(loc[3])) return false;
    lon = (a - 'A') * 20.0 - 180.0 + (loc[2] - '0') * 2.0;
    lat = (b - 'A') * 10.0 - 90.0 + (loc[3] - '0') * 1.0;
    if (n == 6) {
        char c = toupper(loc[4]), d = toupper(loc[5]);
        if (c < 'A' || c > 'X' || d < 'A' || d > 'X') return false;
        lon += (c - 'A' + 0.5) * (2.0 / 24.0);
        lat += (d - 'A' + 0.5) * (1.0 / 24.0);
    } else { lon += 1.0; lat += 0.5; }
    return true;
}

// Da chiamare quando il locatore (stazione, in config.locator) o la quota cambiano.
inline void applyQth(const char *locator) {
    qthOk() = locToLatLon(locator, qthLat(), qthLon());
    if (qthOk()) sgp4lite::setObserver(obs(), qthLat(), qthLon(), (double)qthAltM());
}

// ---------------- Satellite DEMO (passaggio simulato, nessun TLE necessario) ----------------
static const double DEMO_LEAD = 12.0, DEMO_DUR = 480.0, DEMO_H = 550.0, DEMO_RE = 6371.0, DEMO_GAMMA = 0.06;
inline double &demoTca() { static double v = 0; return v; }

inline bool demoLook(double t, sgp4lite::Look &L) {
    if (demoTca() == 0) return false;
    const double Rs = DEMO_RE + DEMO_H;
    const double cg = cos(DEMO_GAMMA), sg = sin(DEMO_GAMMA);
    const double psiH = acos(DEMO_RE / (Rs * cg));
    const double w = 2.0 * psiH / DEMO_DUR;
    const double psi = w * (t - demoTca());
    const double cp = cos(psi), sp = sin(psi);
    const double sx = Rs * sp, sy = Rs * sg * cp, sz = Rs * cg * cp - DEMO_RE;
    const double rho = sqrt(sx * sx + sy * sy + sz * sz);
    L.range = rho;
    L.el = asin(sz / rho) / sgp4lite::DEG;
    double az = atan2(sx, sy) / sgp4lite::DEG; if (az < 0) az += 360.0;
    L.az = az;
    const double vx = Rs * w * cp, vy = -Rs * w * sg * sp, vz = -Rs * w * cg * sp;
    L.rangeRate = (sx * vx + sy * vy + sz * vz) / rho;
    L.alt = DEMO_H;
    L.centralAngle = acos(cg * cp);
    L.lat = qthLat() + asin(sg * cp) / sgp4lite::DEG;
    double cl = cos(qthLat() * sgp4lite::DEG);
    L.lon = qthLon() + (psi / sgp4lite::DEG) / (cl < 0.2 ? 0.2 : cl);
    return true;
}

inline bool lookAt(int si, double t, sgp4lite::Look &L) {
    if (sats()[si].norad == DEMO_NORAD) return demoLook(t, L);
    return sgp4lite::look(sats()[si].m, obs(), t, L);
}

// Presente sempre in passes[] (si rinfresca ad ogni richiamo se scaduta): utile per provare
// Doppler e Rotore con una "levata" a comando, senza aspettare un satellite vero.
inline void refreshDemoPassEntry() {
    if (!clockSet() || !qthOk()) return;
    int di = -1;
    for (int i = 0; i < nSats(); i++) if (sats()[i].norad == DEMO_NORAD) { di = i; break; }
    if (di < 0) return;
    int slot = -1;
    for (int i = 0; i < nPasses(); i++) if (passes()[i].sat == (uint8_t)di) { slot = i; break; }
    uint32_t now = nowEpoch();
    // v2.16 fix: la posizione del DEMO (demoLook()) si calcola solo con demoTca() impostato -
    // prima veniva impostato solo per un istante qui sotto e poi rimesso a 0, quindi "Dati
    // satellite", "Vista polare" e la traccia del passaggio restavano sempre vuoti per il DEMO
    // (segnalato dall'utente). Ora demoTca() segue sempre il passaggio DEMO in lista, anche
    // quello ricaricato dalla cache su SD dopo un riavvio.
    if (slot >= 0 && passes()[slot].los >= now) { demoTca() = (double) passes()[slot].tca; return; }
    if (slot < 0) {
        // v2.12 fix: con molti satelliti reali (l'utente ne ha 13, ciascuno
        // puo' avere piu' passaggi in 24h) passes()[] puo' riempirsi fino a
        // MAX_PASSES=50 - prima, in quel caso, il DEMO veniva scartato
        // SEMPRE e basta ("return" qui sotto, a differenza di addPass() che
        // sfratta invece l'ultimo/piu' lontano se il nuovo passaggio e' piu'
        // vicino), anche se il suo AOS (sempre ~15s da ora) e' quasi certamente
        // il piu' vicino di tutta la lista - causa segnalata dall'utente
        // ("il demo non lo vedo mai"). Ora, se l'array e' pieno, sfratta
        // l'ultimo (AOS piu' lontano) esattamente come fa addPass().
        if (nPasses() >= MAX_PASSES) {
            int last = 0;
            for (int i = 1; i < nPasses(); i++) if (passes()[i].aos > passes()[last].aos) last = i;
            slot = last;
        } else {
            slot = nPasses()++;
        }
    }
    double aos = nowT() + 15.0;
    demoTca() = aos + DEMO_DUR / 2.0;   // v2.16: resta impostato (vedi sopra)
    sgp4lite::Look La, Lm, Ll;
    demoLook(aos, La); demoLook(aos + DEMO_DUR / 2.0, Lm); demoLook(aos + DEMO_DUR, Ll);
    Pass &p = passes()[slot];
    memset(&p, 0, sizeof(p));
    p.sat = (uint8_t)di;
    p.aos = (uint32_t)lround(aos);
    p.tca = (uint32_t)lround(aos + DEMO_DUR / 2.0);
    p.los = (uint32_t)lround(aos + DEMO_DUR);
    p.maxEl = (float)Lm.el; p.aosAz = (float)La.az; p.losAz = (float)Ll.az;
}

// ---------------- Ricerca dei passaggi (24h, a piccoli passi) ----------------
static const double PRED_WINDOW = 24.0 * 3600.0;

inline double bisectHorizon(int si, double ta, double tb, bool rising) {
    sgp4lite::Look L;
    for (int i = 0; i < 12; i++) {
        double tm = 0.5 * (ta + tb);
        if (!lookAt(si, tm, L)) break;
        bool above = L.el > 0;
        if (above == rising) tb = tm; else ta = tm;
        if (tb - ta < 0.5) break;
    }
    return 0.5 * (ta + tb);
}
inline void refineMax(int si, double tc, Pass &p) {
    double a = tc - 20, b = tc + 20;
    sgp4lite::Look L1, L2;
    for (int i = 0; i < 14; i++) {
        double m1 = a + (b - a) / 3.0, m2 = b - (b - a) / 3.0;
        if (!lookAt(si, m1, L1) || !lookAt(si, m2, L2)) return;
        if (L1.el < L2.el) a = m1; else b = m2;
    }
    double tm = 0.5 * (a + b);
    if (lookAt(si, tm, L1) && L1.el > p.maxEl) { p.maxEl = L1.el; p.tca = (uint32_t)tm; }
}
inline void addPass(const Pass &p) {
    if (nPasses() < MAX_PASSES) { passes()[nPasses()++] = p; return; }
    int last = 0;
    for (int i = 1; i < nPasses(); i++) if (passes()[i].aos > passes()[last].aos) last = i;
    if (p.aos < passes()[last].aos) passes()[last] = p;
}

// Un passo della ricerca per il satellite si. Ritorna la durata del passo successivo (secondi).
inline double searchStep(int si, double &t, double &prevT, bool &inPass, bool &first, Pass &cur,
                          int minEl, Pass *out, bool &done) {
    sgp4lite::Look L;
    done = false;
    if (!lookAt(si, t, L)) { done = true; return 0; }
    if (first) {
        first = false;
        if (L.el > 0) {
            double tb = t; sgp4lite::Look B; int g = 0;
            while (g++ < 80 && lookAt(si, tb - 30, B) && B.el > 0) tb -= 30;
            cur.sat = si;
            cur.aos = (uint32_t)bisectHorizon(si, tb - 30, tb, true);
            lookAt(si, cur.aos, B);
            cur.aosAz = B.az; cur.maxEl = L.el; cur.tca = (uint32_t)t;
            if (B.el > cur.maxEl) { cur.maxEl = B.el; cur.tca = cur.aos; }
            inPass = true; prevT = t;
            return 15;
        }
    }
    double dt;
    if (!inPass) {
        if (L.el > 0) {
            cur.sat = si;
            cur.aos = (uint32_t)bisectHorizon(si, prevT, t, true);
            sgp4lite::Look A; lookAt(si, cur.aos, A);
            cur.aosAz = A.az; cur.maxEl = L.el; cur.tca = (uint32_t)t;
            inPass = true; dt = 15;
        } else {
            double lambda0 = acos(6378.0 / (6378.0 + (L.alt > 150 ? L.alt : 150)));
            double dist = (L.centralAngle - lambda0) / sgp4lite::DEG;
            dt = dist > 2.0 ? (dist - 1.5) / 5.0 * 60.0 : 20.0;
            if (dt < 20) dt = 20; if (dt > 1800) dt = 1800;
        }
    } else {
        if (L.el > cur.maxEl) { cur.maxEl = L.el; cur.tca = (uint32_t)t; }
        if (L.el <= 0) {
            cur.los = (uint32_t)bisectHorizon(si, prevT, t, false);
            sgp4lite::Look B; lookAt(si, cur.los, B);
            cur.losAz = B.az;
            refineMax(si, cur.tca, cur);
            inPass = false;
            if (cur.maxEl >= minEl) {
                if (out) { *out = cur; done = true; return 0; }
                addPass(cur);
            }
        }
        dt = 15;
    }
    prevT = t;
    return dt;
}

inline int passCmp(const void *a, const void *b) {
    uint32_t x = ((const Pass *)a)->aos, y = ((const Pass *)b)->aos;
    return x < y ? -1 : (x > y ? 1 : 0);
}

// Stato della ricerca in background (da richiamare spesso, poco a poco - vedi tick()).
inline bool &predRunning() { static bool v = false; return v; }
inline bool &predValid()   { static bool v = false; return v; }
inline int &predSat_()     { static int v = 0; return v; }
inline double &predT_()    { static double v = 0; return v; }
inline double &predTEnd_() { static double v = 0; return v; }
inline double &predPrevT_() { static double v = 0; return v; }
inline bool &predInPass_() { static bool v = false; return v; }
inline bool &predFirst_()  { static bool v = true; return v; }
inline Pass &predCur_()    { static Pass v = {}; return v; }
// v2.1x: istante (nowEpoch(), stessa base "secondi dal 2000" di Pass.aos) in
// cui l'elenco passes()/nPasses() attuale e' stato completato - 0 = nessuno
// (ne' da una ricerca in questa sessione ne' da una cache su SD). Usato solo
// per mostrare "da quanto" i dati a schermo (vedi updateHomeInfo() nel .ino),
// non per decidere quando rifare la ricerca (quello resta lastAutoPred_ in
// panel_sat.h, ogni 6 ore).
inline uint32_t &predCacheEpoch() { static uint32_t v = 0; return v; }

// v2.1x: cache su SD dell'ultimo elenco passaggi completato - PRIMA i
// risultati vivevano solo in RAM (passes()/nPasses()), quindi un riavvio li
// perdeva sempre e la ricerca automatica ripartiva da zero ogni volta
// ("ad ogni avvio ricomincia da capo", segnalato dall'utente). Si salva il
// NORAD di ogni passaggio (non l'indice in sats()[], che dipende dall'ordine
// di sats.txt e potrebbe cambiare) piu' l'istante del completamento
// (predCacheEpoch()). Scritta da predTick() ad ogni ricerca completata,
// letta una sola volta all'avvio da loadPassesCache() (panel_sat.h::tick()),
// prima che parta la prima ricerca automatica - cosi' la home/il Radar
// mostrano subito l'ultimo risultato noto (con la sua eta') invece di
// restare su "Ricerca passaggi..." per tutta la durata del ricalcolo.
inline void savePassesCache() {
    if (!SD.exists(DIR_705)) SD.mkdir(DIR_705);
    File f = SD.open(PASSES_CACHE_FILE, FILE_WRITE);
    if (!f) return;
    f.printf("%lu\n", (unsigned long) predCacheEpoch());
    for (int i = 0; i < nPasses(); i++) {
        const Pass &p = passes()[i];
        if (p.sat >= nSats()) continue;
        f.printf("%lu,%lu,%lu,%lu,%d,%d,%d\n",
                 (unsigned long) sats()[p.sat].norad, (unsigned long) p.aos, (unsigned long) p.tca,
                 (unsigned long) p.los, (int) (p.maxEl * 10.0f + 0.5f),
                 (int) (p.aosAz * 10.0f + 0.5f), (int) (p.losAz * 10.0f + 0.5f));
    }
    f.close();
}

// Da richiamare UNA SOLA VOLTA, al primo momento utile (sats()/TLE gia'
// caricati) prima che parta la prima ricerca automatica - vedi tick() in
// panel_sat.h. Rimappa ogni riga per NORAD su sats()[], scartando satelliti
// non piu' presenti in sats.txt; non tocca predRunning() (se la ricerca in
// background parte comunque, sara' lei ad aggiornare tutto quando finisce,
// vedi predTick()).
inline bool loadPassesCache() {
    if (!SD.exists(PASSES_CACHE_FILE)) return false;
    File f = SD.open(PASSES_CACHE_FILE, FILE_READ);
    if (!f) return false;
    String first = f.readStringUntil('\n'); first.trim();
    uint32_t epoch = (uint32_t) first.toInt();
    int n = 0;
    while (f.available() && n < MAX_PASSES) {
        String line = f.readStringUntil('\n'); line.trim();
        if (line.length() == 0) continue;
        int c1 = line.indexOf(','); if (c1 < 0) continue;
        int c2 = line.indexOf(',', c1 + 1); if (c2 < 0) continue;
        int c3 = line.indexOf(',', c2 + 1); if (c3 < 0) continue;
        int c4 = line.indexOf(',', c3 + 1); if (c4 < 0) continue;
        int c5 = line.indexOf(',', c4 + 1); if (c5 < 0) continue;
        int c6 = line.indexOf(',', c5 + 1); if (c6 < 0) continue;
        uint32_t norad = (uint32_t) line.substring(0, c1).toInt();
        int si = -1;
        for (int i = 0; i < nSats(); i++) if (sats()[i].norad == norad) { si = i; break; }
        if (si < 0) continue;   // satellite rimosso da sats.txt dopo il salvataggio della cache
        Pass &p = passes()[n];
        p.sat = (uint8_t) si;
        p.aos = (uint32_t) line.substring(c1 + 1, c2).toInt();
        p.tca = (uint32_t) line.substring(c2 + 1, c3).toInt();
        p.los = (uint32_t) line.substring(c3 + 1, c4).toInt();
        p.maxEl = line.substring(c4 + 1, c5).toInt() / 10.0f;
        p.aosAz = line.substring(c5 + 1, c6).toInt() / 10.0f;
        p.losAz = line.substring(c6 + 1).toInt() / 10.0f;
        n++;
    }
    f.close();
    nPasses() = n;
    predCacheEpoch() = epoch;
    predValid() = true;
    return true;
}

inline void predStart() {
    if (!clockSet() || !qthOk()) { predRunning() = false; return; }
    nPasses() = 0;
    predSat_() = 0;
    double start = nowEpoch();
    predT_() = start - 600.0;
    predTEnd_() = start + PRED_WINDOW;
    predPrevT_() = predT_();
    predInPass_() = false; predFirst_() = true;
    predRunning() = true;
}
// Da richiamare dal loop() - avanza la ricerca per qualche millisecondo e ritorna.
// v2.05: budget ridotto da 15 a 4 ms, su segnalazione dell'utente (hardware
// vero, 01/12/2026) che la ricerca automatica all'avvio (v1.90, qui sopra in
// predStart()/tick() del pannello Satelliti) rende l'interfaccia molto lenta
// per tutta la sua durata. Questa ricerca gira ad OGNI giro di loop() finche'
// non finisce, qualunque pannello sia aperto (anche la home) - 15 ms fissi in
// piu' per giro, sommati al ridisegno completo dello schermo 1280x720 ad ogni
// giro (gia' di per se' il costo maggiore), bastavano a far quasi raddoppiare
// il tempo di un fotogramma durante tutta la ricerca (qualche secondo ad ogni
// avvio e poi ogni 6 ore). Il lavoro totale e lo stesso, solo spalmato su piu'
// giri (la ricerca finisce in piu' tempo, ma senza rallentare cosi' tanto
// l'interfaccia nel frattempo - compreso il rischio di perdere tocchi brevi,
// vedi nota su handleTouch()/M5.Touch piu' sotto nel .ino).
//
// v2.12: budget ora parametrico (prima fisso a 4ms sempre) - segnalato
// dall'utente che la ricerca completa richiede ora "circa 5 minuti", troppo
// lenta. Da quando esiste il throttling dei pannelli pesanti (v2.06,
// isHeavyPanel()/kHeavyPanelIntervalMs nel .ino: Satelliti/Radar si
// ridisegnano ~8 volte al secondo anziche' ad ogni giro), il rischio di
// "quasi raddoppiare il tempo di un fotogramma" che aveva motivato i 4ms
// esiste solo mentre uno di quei due pannelli e' davvero a schermo - negli
// altri casi (Home compresa, dove la ricerca parte quasi sempre) il costo
// per giro e' gia' basso e un budget piu' alto non introduce lo stesso
// rischio. Il .ino passa un budget maggiore quando Satelliti/Radar non sono
// la vista attiva (vedi chiamata a satPanel.tick() in loop()).
inline void predTick(unsigned long budgetMs = 4) {
    if (!predRunning()) return;
    unsigned long t0 = millis();
    while (millis() - t0 < budgetMs) {
        if (predSat_() >= nSats()) {
            refreshDemoPassEntry();
            qsort(passes(), nPasses(), sizeof(Pass), passCmp);
            predRunning() = false; predValid() = true;
            predCacheEpoch() = nowEpoch();   // v2.1x
            savePassesCache();               // v2.1x: persiste su SD, vedi commento li'
            return;
        }
        if (!sats()[predSat_()].hasTle || sats()[predSat_()].norad == DEMO_NORAD ||
            (predT_() > predTEnd_() && !predInPass_())) {
            predSat_()++;
            double start = nowEpoch();
            predT_() = start - 600.0; predPrevT_() = predT_(); predInPass_() = false; predFirst_() = true;
            continue;
        }
        bool done;
        double dt = searchStep(predSat_(), predT_(), predPrevT_(), predInPass_(), predFirst_(),
                                predCur_(), minElev(), nullptr, done);
        if (done || predT_() > predTEnd_() + 3600) { predT_() = predTEnd_() + 1; predInPass_() = false; continue; }
        predT_() += dt;
    }
}
inline int predProgress() {
    if (!predRunning() || nSats() == 0) return 100;
    double f = (predSat_() + (predT_() - (nowEpoch() - 600.0)) / (PRED_WINDOW + 600.0)) / nSats();
    int p = (int)(f * 100);
    return p < 0 ? 0 : (p > 99 ? 99 : p);
}

// Lista dei passaggi da mostrare (futuri, ordinati per AOS, eventualmente solo i preferiti).
// idx (almeno MAX_PASSES posti) riceve gli indici in passes()[]; ritorna quanti.
inline int passBuildView(int *idx, bool favOnly) {
    refreshDemoPassEntry();
    if (nPasses() > 0) qsort(passes(), nPasses(), sizeof(Pass), passCmp);
    int n = 0;
    uint32_t now = clockSet() ? nowEpoch() : 0;
    for (int i = 0; i < nPasses(); i++) {
        if (passes()[i].los < now) continue;
        bool isDemo = sats()[passes()[i].sat].norad == DEMO_NORAD;
        if (favOnly && !sats()[passes()[i].sat].fav && !isDemo) continue;
        idx[n++] = i;
    }
    return n;
}

// Primo passaggio (anche basso) di un satellite da adesso: per il tracking.
inline bool findNextPass(int si, Pass &p) {
    if (!sats()[si].hasTle || !clockSet() || !qthOk()) return false;
    // v2.16: per il DEMO il passaggio e' quello sintetico gia' in lista (stesso AOS/LOS
    // mostrati nel selettore), non una ricerca nel tempo sul modello simulato.
    if (sats()[si].norad == DEMO_NORAD) {
        refreshDemoPassEntry();
        for (int i = 0; i < nPasses(); i++)
            if (passes()[i].sat == (uint8_t) si) { p = passes()[i]; return p.los > 0; }
        return false;
    }
    double t = nowEpoch() - 1.0, prevT = t;
    bool inPass = false, first = true, done = false;
    Pass cur; memset(&cur, 0, sizeof(cur)); memset(&p, 0, sizeof(p));
    double end = t + PRED_WINDOW;
    for (int i = 0; i < 6000 && t < end + 3600; i++) {
        double dt = searchStep(si, t, prevT, inPass, first, cur, 0, &p, done);
        if (done) return p.los > 0;
        if (!inPass && t > end) break;
        t += dt;
    }
    return false;
}

// ---------------- Tracking: punti del passaggio corrente, Doppler, glue Rotore ----------------
static const double C_KMS = 299792.458;

inline bool &rotorPassSent() { static bool v = false; return v; }

// Ricalcola il passaggio corrente di trkSat() e popola trkAz()/trkEl() (TRK_PTS punti).
inline void trkComputeTrack() {
    rotorPassSent() = false;
    trkPassOk() = findNextPass(trkSat(), trkPass());
    if (!trkPassOk()) return;
    double span = (double)trkPass().los - trkPass().aos;
    for (int i = 0; i < TRK_PTS; i++) {
        sgp4lite::Look L;
        double t = trkPass().aos + span * i / (TRK_PTS - 1);
        if (lookAt(trkSat(), t, L)) { trkAz(i) = L.az; trkEl(i) = L.el < 0 ? 0 : L.el; }
        else { trkAz(i) = 0; trkEl(i) = -1; }
    }
}

// Centro-arco (bearing bussola) e semi-ampiezza del passaggio in trkAz()/trkEl().
inline bool rotorPassCenterAz(float &centerAz, float &halfSpan) {
    float azs[TRK_PTS]; int n = 0;
    for (int i = 0; i < TRK_PTS; i++) if (trkEl(i) >= 0) azs[n++] = trkAz(i);
    if (n == 0) return false;
    for (int i = 1; i < n; i++) { float k = azs[i]; int j = i - 1; while (j >= 0 && azs[j] > k) { azs[j + 1] = azs[j]; j--; } azs[j + 1] = k; }
    float maxGap = -1; int gapIdx = 0;
    for (int i = 0; i < n; i++) {
        float a = azs[i], b = (i + 1 < n) ? azs[i + 1] : azs[0] + 360.0f;
        float gap = b - a;
        if (gap > maxGap) { maxGap = gap; gapIdx = i; }
    }
    float arcSpan = 360.0f - maxGap;
    float startArc = azs[(gapIdx + 1) % n];
    float center = startArc + arcSpan / 2.0f;
    while (center >= 360.0f) center -= 360.0f;
    while (center < 0.0f) center += 360.0f;
    centerAz = center; halfSpan = arcSpan / 2.0f;
    return true;
}

// Manda l'intero passaggio al rotore (RCMD_PASS_LOAD): da quel momento lo segue da solo.
// Usa la calibrazione corrente del rotore (rotornow::calibCenterAz()/azReverse()/trim...()),
// impostata dal pannello Rotore/Satelliti quando l'utente ha orientato la base - vedi
// rotorPassCenterAz() sopra per calcolare il centro-arco da proporre.
inline bool rotorSendPass() {
    if (!rotornow::isPaired() || !rotornow::calibrated() || !trkPassOk()) return false;
    double t0 = nowT();
    double startDelay = trkPass().aos - t0; if (startDelay < 0) startDelay = 0;
    double duration = trkPass().los - trkPass().aos;
    if (duration <= 0) return false;

    RotorPassCmd pc = {};
    pc.magic = ROTOR_MAGIC; pc.type = RCMD_PASS_LOAD; pc.proto = ROTOR_PROTO;
    pc.count = TRK_PTS;
    pc.seq = ++rotornow::seq();
    pc.startDelayMs = (uint32_t)lround(startDelay * 1000.0);
    pc.durationMs = (uint32_t)lround(duration * 1000.0);

    for (int i = 0; i < TRK_PTS; i++) {
        float az = trkAz(i), el = trkEl(i) < 0 ? 0 : trkEl(i);
        float diff = fmod(az - rotornow::calibCenterAz() + 540.0f, 360.0f) - 180.0f;
        if (rotornow::azReverse()) diff = -diff;
        diff = diff < -134.0f ? -134.0f : (diff > 134.0f ? 134.0f : diff);
        el = el < 0.0f ? 0.0f : (el > 90.0f ? 90.0f : el);
        int16_t azDeci = rotornow::SERVO_CENTER + (int16_t)roundf(diff * 10.0f) + rotornow::trimDeciDeg();
        int16_t elDeci = rotornow::SERVO_CENTER + (int16_t)roundf(el * 10.0f) + rotornow::elTrimDeciDeg();
        azDeci = azDeci < rotornow::SERVO_MIN ? rotornow::SERVO_MIN : (azDeci > rotornow::SERVO_MAX ? rotornow::SERVO_MAX : azDeci);
        elDeci = elDeci < rotornow::SERVO_MIN ? rotornow::SERVO_MIN : (elDeci > rotornow::SERVO_MAX ? rotornow::SERVO_MAX : elDeci);
        pc.pts[i].az = azDeci; pc.pts[i].el = elDeci;
    }
    uint8_t dst[6]; memcpy(dst, rotornow::mac(), 6);
    espnow_shared::now_send(dst, (uint8_t *)&pc, sizeof(pc));  // v1.91: vedi nota ESP-NOW/Tab5-P4 in espnow_loop_rotor.h
    rotorPassSent() = true;
    rotornow::trackedSatId() = trkSat();
    return true;
}

// v2.22: stesso passaggio di rotorSendPass(), ma come testo per l'endpoint HTTP /api/passload
// del firmware ESPNOW_Rotore_HTTP (il Tab5 non ha ESP-NOW): "<ritardoAOS_ms>,<durata_ms>,<N>;
// az1,el1;...;azN,elN" con az/el in GRADI SERVO (0..270.0), calibrazione gia' applicata -
// esattamente la stessa conversione di rotorSendPass() (centro-arco, inversione, trim). Il
// ritardo all'AOS e' calcolato ADESSO: va mandato subito dopo, il rotore lo conta dalla
// ricezione. false se manca il passaggio/la durata.
inline bool rotorPassBody(String &out, float centerAz, bool azRev, int16_t trimAz, int16_t trimEl) {
    if (!trkPassOk()) return false;
    double t0 = nowT();
    double startDelay = trkPass().aos - t0; if (startDelay < 0) startDelay = 0;
    double duration = trkPass().los - trkPass().aos;
    if (duration <= 0) return false;
    if (trkPass().los <= t0) return false;   // passaggio gia' finito
    out = String((unsigned long) lround(startDelay * 1000.0)) + "," + String((unsigned long) lround(duration * 1000.0)) + "," + String(TRK_PTS);
    for (int i = 0; i < TRK_PTS; i++) {
        float az = trkAz(i), el = trkEl(i) < 0 ? 0 : trkEl(i);
        float diff = fmod(az - centerAz + 540.0f, 360.0f) - 180.0f;
        if (azRev) diff = -diff;
        diff = diff < -134.0f ? -134.0f : (diff > 134.0f ? 134.0f : diff);
        el = el < 0.0f ? 0.0f : (el > 90.0f ? 90.0f : el);
        int azDeci = 1350 + (int) roundf(diff * 10.0f) + trimAz;
        int elDeci = 1350 + (int) roundf(el * 10.0f) + trimEl;
        azDeci = azDeci < 0 ? 0 : (azDeci > 2700 ? 2700 : azDeci);
        elDeci = elDeci < 0 ? 0 : (elDeci > 2700 ? 2700 : elDeci);
        out += ";" + String(azDeci / 10.0f, 1) + "," + String(elDeci / 10.0f, 1);
    }
    return true;
}

// Inseguimento continuo GOTO (1 volta al secondo), fallback se non si e' ancora mandato il
// passaggio intero: utile durante la finestra di calibrazione o se rotorSendPass() non e'
// stato chiamato. Da richiamare dal loop() quando si e' nel pannello Satelliti.
inline void rotorTrackTick() {
    if (!rotornow::isPaired() || !rotornow::calibrated() || rotorPassSent()) return;
    if (rotornow::trackedSatId() != trkSat() || !trkPassOk()) return;
    double t = nowT();
    if (t < trkPass().aos || t > trkPass().los) return;
    static unsigned long lastSendMs = 0;
    if (millis() - lastSendMs < 1000) return;
    lastSendMs = millis();
    sgp4lite::Look L;
    if (!lookAt(trkSat(), t, L)) return;
    float az = L.az, el = L.el < 0 ? 0 : L.el;
    float diff = fmod(az - rotornow::calibCenterAz() + 540.0f, 360.0f) - 180.0f;
    if (rotornow::azReverse()) diff = -diff;
    diff = diff < -134.0f ? -134.0f : (diff > 134.0f ? 134.0f : diff);
    el = el < 0.0f ? 0.0f : (el > 90.0f ? 90.0f : el);
    int16_t azDeci = rotornow::SERVO_CENTER + (int16_t)roundf(diff * 10.0f) + rotornow::trimDeciDeg();
    int16_t elDeci = rotornow::SERVO_CENTER + (int16_t)roundf(el * 10.0f) + rotornow::elTrimDeciDeg();
    azDeci = azDeci < rotornow::SERVO_MIN ? rotornow::SERVO_MIN : (azDeci > rotornow::SERVO_MAX ? rotornow::SERVO_MAX : azDeci);
    elDeci = elDeci < rotornow::SERVO_MIN ? rotornow::SERVO_MIN : (elDeci > rotornow::SERVO_MAX ? rotornow::SERVO_MAX : elDeci);
    rotornow::goTo(azDeci, elDeci);
}

// Eta' del TLE in giorni (v1.4x, per la schermata Satelliti arricchita sul Tab5):
// stesso calcolo della Cardputer (tleAgeDays), qui dall'epoca gia' nel Model (sgp4lite.h).
inline float tleAgeDays(int si) {
    if (si < 0 || si >= nSats() || !clockSet()) return 0.0f;
    return (float)((nowT() - sats()[si].m.epoch) / 86400.0);
}

inline int trkXpCount() { int c = 0; for (int i = 0; i < nXp(); i++) if (xps()[i].sat == trkSat()) c++; return c; }
inline int trkXpIndex(int k) { int c = 0; for (int i = 0; i < nXp(); i++) if (xps()[i].sat == trkSat()) { if (c == k) return i; c++; } return -1; }

inline double trkUpFor(const Xpdr &x, double dnSat) {
    if (x.type == XP_FM) return x.upLo;
    return (x.type == XP_LIN) ? (double)x.upLo + ((double)x.dnHi - dnSat) : (double)x.upLo + (dnSat - (double)x.dnLo);
}
// Fattore Doppler ADESSO per trkSat(): frequenza a terra = frequenza al satellite * k.
inline bool trkDopK(double &k) {
    sgp4lite::Look L;
    if (!(clockSet() && qthOk() && sats()[trkSat()].hasTle && lookAt(trkSat(), nowT(), L))) return false;
    k = 1.0 - L.rangeRate / C_KMS;
    return true;
}

// ---------------- Download TLE (Celestrak, fallback AMSAT) ----------------
struct TleRec { uint32_t norad = 0; char l1[70] = ""; char l2[70] = ""; bool found = false; };

inline int fetchLines(const char *url, void (*onLine)(const char *)) {
    WiFiClientSecure cli;
    cli.setInsecure();   // solo dati pubblici (TLE)
    HTTPClient http;
    http.setConnectTimeout(10000);
    http.setTimeout(10000);
    http.useHTTP10(true);
    http.setReuse(false);
    http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
    http.setUserAgent("OLR-Suite-Tab5/0.70");
    if (!http.begin(cli, url)) return -1;
    int code = http.GET();
    if (code != 200) { http.end(); return code > 0 ? -code : -1; }
    WiFiClient *st = http.getStreamPtr();
    char line[96]; int ll = 0, lines = 0;
    uint8_t buf[256];
    unsigned long last = millis();
    while (http.connected() || st->available()) {
        int av = st->available();
        if (av <= 0) { if (millis() - last > 10000) break; delay(5); continue; }
        int n = st->readBytes(buf, av > (int)sizeof(buf) ? sizeof(buf) : av);
        last = millis();
        for (int i = 0; i < n; i++) {
            char c = (char)buf[i];
            if (c == '\n') {
                while (ll > 0 && (line[ll - 1] == '\r' || line[ll - 1] == ' ')) ll--;
                line[ll] = 0; onLine(line); lines++; ll = 0;
            } else if (ll < (int)sizeof(line) - 1) line[ll++] = c;
        }
    }
    if (ll > 0) { line[ll] = 0; onLine(line); lines++; }
    http.end();
    return lines;
}

inline TleRec *&tleRecs() { static TleRec *v = nullptr; return v; }
inline int &tleRecN() { static int v = 0; return v; }
inline char *tlePrev() { static char v[96] = ""; return v; }

inline void tleOnLine(const char *line) {
    if (line[0] == '2' && line[1] == ' ' && tlePrev()[0] == '1' && tlePrev()[1] == ' ' &&
        strlen(line) >= 69 && strlen(tlePrev()) >= 69) {
        uint32_t n = (uint32_t)atol(tlePrev() + 2);
        for (int i = 0; i < tleRecN(); i++) {
            if (tleRecs()[i].norad != n || tleRecs()[i].found) continue;
            sgp4lite::Elements e;
            if (!sgp4lite::parseTLE(tlePrev(), line, e)) break;
            memcpy(tleRecs()[i].l1, tlePrev(), 69); tleRecs()[i].l1[69] = 0;
            memcpy(tleRecs()[i].l2, line, 69); tleRecs()[i].l2[69] = 0;
            tleRecs()[i].found = true;
        }
    }
    strncpy(tlePrev(), line, 95); tlePrev()[95] = 0;
}

// Scarica i TLE per tutti i satelliti con TLE mancante/vecchio e li salva su SD. Sincrona e
// bloccante (qualche secondo): richiede WiFi gia' connesso. Ritorna un messaggio leggibile.
inline String updateTleNow() {
    if (WiFi.status() != WL_CONNECTED) return T("WiFi non connesso", "WiFi not connected");
    tleRecN() = nSats();
    if (tleRecN() > 0 && sats()[tleRecN() - 1].norad == DEMO_NORAD) tleRecN()--;
    tleRecs() = (TleRec *)calloc(tleRecN() > 0 ? tleRecN() : 1, sizeof(TleRec));
    if (!tleRecs()) return T("Memoria insufficiente", "Not enough memory");
    for (int i = 0; i < tleRecN(); i++) tleRecs()[i].norad = sats()[i].norad;

    tlePrev()[0] = 0;
    int r = fetchLines("https://celestrak.org/NORAD/elements/gp.php?GROUP=amateur&FORMAT=tle", tleOnLine);
    int missing = 0;
    for (int i = 0; i < tleRecN(); i++) if (!tleRecs()[i].found) missing++;
    for (int i = 0; i < tleRecN() && missing > 0 && missing <= 6 && r >= 0; i++) {
        if (tleRecs()[i].found) continue;
        char url[96];
        snprintf(url, sizeof(url), "https://celestrak.org/NORAD/elements/gp.php?CATNR=%lu&FORMAT=tle",
                 (unsigned long)tleRecs()[i].norad);
        tlePrev()[0] = 0;
        fetchLines(url, tleOnLine);
    }
    missing = 0;
    for (int i = 0; i < tleRecN(); i++) if (!tleRecs()[i].found) missing++;
    if (missing > 0) {
        tlePrev()[0] = 0;
        fetchLines("https://www.amsat.org/tle/current/nasabare.txt", tleOnLine);
    }

    int found = 0;
    for (int i = 0; i < tleRecN(); i++) if (tleRecs()[i].found) found++;
    String msg;
    if (found == 0) {
        msg = T("Nessun TLE scaricato (rete?)", "No TLE downloaded (network?)");
    } else {
        if (!SD.exists(DIR_705)) SD.mkdir(DIR_705);
        File f = SD.open(TLE_TMP, FILE_WRITE);
        bool ok = (bool)f;
        if (ok) {
            for (int i = 0; i < tleRecN(); i++) {
                if (!tleRecs()[i].found) continue;
                f.printf("%s\n%s\n%s\n", sats()[i].name, tleRecs()[i].l1, tleRecs()[i].l2);
            }
            f.close();
            SD.remove(TLE_FILE);
            ok = SD.rename(TLE_TMP, TLE_FILE);
        }
        if (!ok) msg = T("Errore di scrittura su SD", "SD write error");
        else {
            loadTle();
            msg = (found == tleRecN()) ? String(String(T("TLE aggiornati: ", "TLE updated: ")) + String(found) + T(" satelliti", " satellites"))
                                        : String("TLE: " + String(found) + T(" su ", " of ") + String(tleRecN()) + T(" (alcuni non trovati)", " (some not found)"));
        }
    }
    free(tleRecs()); tleRecs() = nullptr; tleRecN() = 0;
    return msg;
}

} // namespace satcore
