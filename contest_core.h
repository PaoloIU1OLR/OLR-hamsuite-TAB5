// contest_core.h - calendario contest WA7BNM: stato/logica per il Tab5
// (novità v0.95). Si appoggia a contestcal.h (PORTATO identico dalla
// Cardputer, puro C++/stdlib: parsing del feed RSS, calcolo delle date) e
// aggiunge qui tutta la parte che sulla Cardputer viveva nel .ino
// (download HTTP, cache SD, vista filtrata/ordinata, tabella statica di
// fallback) - ADATTATA al Tab5: stesso schema HTTPClient/WiFiClientSecure
// gia' usato per i TLE dei satelliti (sat_core.h::fetchLines), stesso
// schema WifiMgr (non bloccante) gia' usato da Cluster/Settaggi al posto
// del connetti/scollega auto-contenuto della Cardputer, e orologio letto
// con time()/gmtime() (come status_bar.h) invece del clockSet()/clockNow()
// della Cardputer.
//
// Namespace-only, "inline" (non "static"): pensato per essere incluso solo
// da panel_contest.h, a sua volta incluso solo dal .ino - ma "inline" e'
// comunque la scelta piu' sicura per un header di stato condiviso (stesso
// motivo spiegato in sat_core.h/radio_icom705.h).
#pragma once
#include "contestcal.h"
#include "config.h"
#include "theme.h"
#include "wifi_mgr.h"
#include <SD.h>
#include <time.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

namespace cstcore {

// Tabella "tipica" di fallback (senza rete/SD): stessa lista della
// Cardputer, scambio compreso (il feed RSS non lo da' - solo questa
// tabella hardcoded ce l'ha).
struct ContestEntry { const char *name, *mode, *bands, *exchange, *date, *url; };

inline const ContestEntry *staticTable(int &n) {
  static const ContestEntry kTab[] = {   // v2.20: era "T" (ora nome della funzione di traduzione, i18n.h)
    {"ARRL DX CW",        "CW",   "160-10m", "RST + State/Province",  "feb (3o wknd)",   "arrl.org/arrl-dx"},
    {"ARRL DX SSB",       "SSB",  "160-10m", "RS + State/Province",   "mar (1o wknd)",   "arrl.org/arrl-dx"},
    {"CQ WPX SSB",        "SSB",  "160-10m", "RS + Serial",           "mar (ult. wknd)", "cqwpx.com"},
    {"SP DX Contest",     "MIX",  "80-10m",  "RST + 2-let SP area",   "apr (1o wknd)",   "spdxcontest.pzk.org.pl"},
    {"ARI Intl DX",       "MIX",  "160-10m", "RST + prov. IT (ITA)",  "mag (1o wknd)",   "aridx.i2wij.com"},
    {"CQ WPX CW",         "CW",   "160-10m", "RST + Serial",          "mag (ult. wknd)", "cqwpx.com"},
    {"IARU HF World",     "MIX",  "160-10m", "RST + ITU Zone",        "lug (2o wknd)",   "iaru-hf.org"},
    {"RSGB IOTA",         "MIX",  "80-10m",  "RST + Serial + IOTA",   "lug (ult. wknd)", "rsgbcc.org/hf"},
    {"WAE DX CW",         "CW",   "80-10m",  "RST + Serial + QTC",    "ago (2o wknd)",   "darc.de/wae"},
    {"WAE DX SSB",        "SSB",  "80-10m",  "RS + Serial + QTC",     "set (2o wknd)",   "darc.de/wae"},
    {"CQ WW RTTY",        "RTTY", "80-10m",  "RST + CQZ + State",     "set (ult. wknd)", "cqwwrtty.com"},
    {"Scand. Activity CW","CW",   "80-10m",  "RST + Serial",          "ott (2o wknd)",   "sactest.net"},
    {"CQ WW DX SSB",      "SSB",  "160-10m", "RS + CQ Zone",          "ott (ult. wknd)", "cqww.com"},
    {"Russian WW CW",     "CW",   "160-10m", "RST + 2-let area RU",   "nov (2o wknd)",   "rdxc.org"},
    {"OK/OM DX CW",       "CW",   "80-10m",  "RST + 3-let distr.",    "nov (2o wknd)",   "okomdx.crk.cz"},
    {"CQ WW DX CW",       "CW",   "160-10m", "RST + CQ Zone",         "nov (ult. wknd)", "cqww.com"},
    {"ARRL 160m",         "CW",   "160m",    "RST + ARRL Section",    "dic (1o wknd)",   "arrl.org/160-meter"},
    {"Marconi Memorial",  "CW",   "VHF 2m",  "RST + Locator",         "dic (1o wknd)",   "arimilano.it"},
    {"ARRL 10m",          "MIX",  "10m",     "RST + State/Serial",    "dic (2o wknd)",   "arrl.org/10-meter"},
  };
  n = sizeof(kTab) / sizeof(kTab[0]);
  return kTab;
}

inline constexpr int MAX_CEV = 30;
inline ContestEv *cev() { static ContestEv v[MAX_CEV]; return v; }
inline int &cevN() { static int v = 0; return v; }
inline uint32_t &cevDownloaded() { static uint32_t v = 0; return v; }   // time(nullptr) all'ultimo scarico riuscito, 0 = non noto
inline int *cevView() { static int v[MAX_CEV]; return v; }
inline int &cevViewN() { static int v = 0; return v; }
inline int &sel() { static int v = 0; return v; }
inline int &top() { static int v = 0; return v; }
inline unsigned long &lastTry() { static unsigned long v = 0; return v; }
inline String &status() { static String v; return v; }
inline uint32_t &statusCol() { static uint32_t v = Theme::COL_TEXT_DIM; return v; }   // sovrascritto al primo showStatus()

inline const char *CST_DIR = "/OLR_TAB5/CONTEST";
inline const char *CST_FILE = "/OLR_TAB5/CONTEST/cache.txt";
inline const char *CST_TMP = "/OLR_TAB5/CONTEST/cache.tmp";
inline const char *CST_URL = "https://contestcalendar.com/calendar.rss";
inline constexpr long CST_HORIZON_MIN = 10L * 1440L;                 // si mostrano al massimo i prossimi 10 giorni
inline constexpr unsigned long CST_MIN_RETRY_MS = 60000UL;           // tra due tentativi manuali almeno un minuto

// minuti dal 1970 (UTC) adesso; -1 se l'orologio non e' ancora sincronizzato (NTP) - stessa
// soglia di sanita' usata da status_bar.h (NTP_SANE_EPOCH)
inline long nowMin() {
  time_t now = time(nullptr);
  if (now < 1700000000L) return -1;
  struct tm t;
  gmtime_r(&now, &t);
  return cstDays(t.tm_year + 1900, t.tm_mon + 1, t.tm_mday) * 1440L + t.tm_hour * 60 + t.tm_min;
}

inline void sortEv(ContestEv *a, int n) {
  for (int i = 1; i < n; i++) {
    ContestEv x = a[i];
    int j = i - 1;
    while (j >= 0 && a[j].start > x.start) { a[j + 1] = a[j]; j--; }
    a[j + 1] = x;
  }
}

inline void save() {
  if (cevN() == 0) return;
  SD.mkdir(CST_DIR);
  SD.remove(CST_TMP);
  File f = SD.open(CST_TMP, FILE_WRITE);
  if (!f) return;
  f.print("V1\n");
  f.printf("DL;%lu\n", (unsigned long) cevDownloaded());
  for (int i = 0; i < cevN(); i++) {
    const ContestEv &e = cev()[i];
    char nm[sizeof(e.name)], wh[sizeof(e.when)];
    strcpy(nm, e.name); strcpy(wh, e.when);
    for (char *c = nm; *c; c++) if (*c == ';') *c = ',';
    for (char *c = wh; *c; c++) if (*c == ';') *c = ',';
    f.printf("E;%lu;%lu;%d;%d;%s;%s;%s;%s\n", (unsigned long) e.start, (unsigned long) e.end,
              e.local, e.weekly, e.mode, e.ref, wh, nm);
  }
  f.close();
  SD.remove(CST_FILE);
  SD.rename(CST_TMP, CST_FILE);
}

inline void load() {
  cevN() = 0;
  cevDownloaded() = 0;
  if (!SD.exists(CST_FILE)) return;
  File f = SD.open(CST_FILE, FILE_READ);
  if (!f) return;
  while (f.available() && cevN() < MAX_CEV) {
    String ln = f.readStringUntil('\n');
    ln.trim();
    if (ln.startsWith("DL;")) { cevDownloaded() = (uint32_t) strtoul(ln.c_str() + 3, nullptr, 10); continue; }
    if (!ln.startsWith("E;")) continue;
    String fld[8];
    int n = 0, st = 2;
    for (int i = 2; i <= (int) ln.length() && n < 8; i++) {
      if (i == (int) ln.length() || (ln[i] == ';' && n < 7)) { fld[n++] = ln.substring(st, i); st = i + 1; }
    }
    if (n < 8) continue;
    ContestEv &e = cev()[cevN()];
    memset(&e, 0, sizeof(e));
    e.start = (uint32_t) strtoul(fld[0].c_str(), nullptr, 10);
    e.end = (uint32_t) strtoul(fld[1].c_str(), nullptr, 10);
    e.local = fld[2].toInt() != 0;
    e.weekly = fld[3].toInt() != 0;
    strncpy(e.mode, fld[4].c_str(), sizeof(e.mode) - 1);
    strncpy(e.ref, fld[5].c_str(), sizeof(e.ref) - 1);
    strncpy(e.when, fld[6].c_str(), sizeof(e.when) - 1);
    strncpy(e.name, fld[7].c_str(), sizeof(e.name) - 1);
    cevN()++;
  }
  f.close();
}

// elenco da mostrare: quelli non ancora finiti e entro l'orizzonte, in ordine di inizio
inline void buildView() {
  long now = nowMin();
  cevViewN() = 0;
  for (int i = 0; i < cevN(); i++) {
    const ContestEv &e = cev()[i];
    if (now >= 0 && e.start) {
      if ((long) e.end < now - 30 || (long) e.start > now + CST_HORIZON_MIN) continue;
    }
    cevView()[cevViewN()++] = i;
  }
  for (int i = 1; i < cevViewN(); i++) {
    int x = cevView()[i], j = i - 1;
    while (j >= 0 && cev()[cevView()[j]].start > cev()[x].start) { cevView()[j + 1] = cevView()[j]; j--; }
    cevView()[j + 1] = x;
  }
  if (sel() >= cevViewN()) sel() = cevViewN() > 0 ? cevViewN() - 1 : 0;
}

inline bool useStatic() { return cevN() == 0; }
inline int count() {
  if (!useStatic()) return cevViewN();
  int n; staticTable(n); return n;
}

inline void showStatus(const String &msg, uint32_t col) { status() = msg; statusCol() = col; }

// Scarica il feed RSS leggendolo a flusso (niente grossi buffer, stesso approccio di
// sat_core.h::fetchLines ma qui i byte vanno dati a CstRss, non spezzati per riga).
// Ritorna il numero di contest letti, -1 errore di rete, altrimenti il codice HTTP negativo.
// Sostituisce l'elenco solo a scarico riuscito.
inline int fetch() {
  ContestEv *tmp = (ContestEv *) malloc(sizeof(ContestEv) * MAX_CEV);
  if (!tmp) return -1;
  WiFiClientSecure cli;
  cli.setInsecure();   // solo dati pubblici
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  http.useHTTP10(true);
  http.setReuse(false);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  http.setUserAgent("OLR-Suite-Tab5/0.95 (WA7BNM contest calendar RSS, max 1 richiesta/min manuale)");
  if (!http.begin(cli, CST_URL)) { free(tmp); return -1; }
  int code = http.GET();
  if (code != 200) { http.end(); free(tmp); return code > 0 ? -code : -1; }
  WiFiClient *st = http.getStreamPtr();

  CstRss rss;
  int baseY = 0, baseM = 0;
  long nm = nowMin();
  if (nm >= 0) { time_t now = time(nullptr); struct tm t; gmtime_r(&now, &t); baseY = t.tm_year + 1900; baseM = t.tm_mon + 1; }
  rss.begin(tmp, MAX_CEV, baseY, baseM);
  uint8_t buf[256];
  unsigned long last = millis();
  while (http.connected() || st->available()) {
    int av = st->available();
    if (av <= 0) { if (millis() - last > 8000) break; delay(5); continue; }
    int n = st->readBytes(buf, av > (int) sizeof(buf) ? sizeof(buf) : av);
    last = millis();
    rss.feed(buf, n);
  }
  int tn = rss.count;
  http.end();
  if (tn > 0) {
    sortEv(tmp, tn);
    memcpy(cev(), tmp, sizeof(ContestEv) * tn);
    cevN() = tn;
    cevDownloaded() = (uint32_t) time(nullptr);
    save();
  }
  free(tmp);
  return tn;
}

inline void ageText(char *out, size_t n) {
  time_t now = time(nullptr);
  if (!cevDownloaded() || now < (time_t) cevDownloaded()) { snprintf(out, n, "%s", T("salvato", "saved")); return; }
  uint32_t s = (uint32_t) now - cevDownloaded();
  if (s < 3600) snprintf(out, n, "%s", T("agg. <1h fa", "upd. <1h ago"));
  else if (s < 86400) snprintf(out, n, T("agg. %luh fa", "upd. %luh ago"), (unsigned long) (s / 3600));
  else snprintf(out, n, T("agg. %lug fa", "upd. %lud ago"), (unsigned long) (s / 86400));
}

// Chiede l'aggiornamento: come i TLE dei satelliti (sat_core.h::updateTleNow), richiede il WiFi
// gia' connesso - niente connessione auto-contenuta come sulla Cardputer. Se non e' connesso,
// chiede a WifiMgr di riprovare in background (stesso schema non bloccante di Cluster/Settaggi) -
// radioBusy: true se la radio attiva usa il WiFi per conto proprio (AP del 705), nel qual caso
// WifiMgr non tocca nulla, come altrove. manual: messaggi anche a vuoto.
inline void refresh(const OlrConfig &cfg, bool radioBusy, bool manual) {
  if (manual && lastTry() != 0 && millis() - lastTry() < CST_MIN_RETRY_MS) return;
  lastTry() = millis() | 1;
  if (WiFi.status() != WL_CONNECTED) {
    WifiMgr::requestReconnect(cfg, radioBusy);
    if (manual) showStatus(T("WiFi non connesso - riprovo ad agganciarlo...", "WiFi not connected - retrying..."), Theme::COL_WARN);
    return;
  }
  showStatus(T("Scarico il calendario WA7BNM...", "Downloading the WA7BNM calendar..."), Theme::COL_WARN);
  int r = fetch();
  if (r > 0) {
    sel() = 0; top() = 0;
    buildView();
    char m[48];
    snprintf(m, sizeof(m), T("Aggiornato: %d contest", "Updated: %d contests"), r);
    showStatus(m, Theme::COL_OK);
  } else if (r == 0) {
    showStatus(T("Nessun contest nel feed", "No contests in the feed"), Theme::COL_WARN);
  } else {
    char m[48];
    snprintf(m, sizeof(m), T("Errore scarico (%d)", "Download error (%d)"), -r);
    showStatus(m, Theme::COL_ERR);
  }
}

}  // namespace cstcore
