// potasota_core.h - spot POTA/SOTA via API pubbliche (api.pota.app, api2.sota.org.uk) -
// novita' v2.08-RTOSexp18.
//
// Richiesta dell'utente dopo aver notato che sulla Cardputer (OLR_Suite_v2.8.ino, blocco
// "POTA / SOTA", funzioni pFetch()/pHandleObject()/jsonGet()) gli spot POTA/SOTA arrivano
// da un'API dedicata (elenco completo e aggiornato, non solo quello che passa dal DX
// Cluster) invece di essere dedotti dal testo dei commenti del Cluster telnet, come fa
// finora panel_cluster.h (isPota/isSota settati solo se il commento contiene "POTA"/
// "SOTA"). Qui si riusa lo stesso schema HTTPClient/WiFiClientSecure gia' visto in
// contest_core.h/sat_core.h (fetch SINCRONO/bloccante per qualche secondo - stessa
// semplificazione gia' accettata per TLE/Contest, vedi piano progetto) e lo stesso
// parsing JSON "a mano" copiato quasi verbatim dalla Cardputer (jsonGet(): nessuna
// dipendenza nuova, stesso identico algoritmo).
//
// Namespace-only "inline" (vedi contest_core.h per la stessa scelta/motivazione):
// pensato per essere incluso solo da panel_cluster.h, che poi converte ApiSpot nel
// proprio ClusterSpot e lo aggiunge alla STESSA lista spots_ usata per gli spot del
// Cluster telnet - su richiesta esplicita dell'utente: "venisse scaricato sia il cluster
// dal telnet che dall'api e comparissero tutti insieme a meno che non seleziono solo
// POTA/SOTA" (il filtro "solo POTA/SOTA", potaSotaOnly_, esiste gia' dalla v2.1x e si
// applica automaticamente anche a questi spot, visto che finiscono nella stessa lista).
//
// *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO ***: il formato JSON delle due API non e'
// mai cambiato dalla Cardputer (stessi nomi di campo), ma non e' stato ritestato da
// questa sessione (nessun accesso di rete qui) - se un campo non si legge piu', questo
// e' il file da aggiustare (parseObject()).
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <vector>

namespace potasota {

inline const char *POTA_URL = "https://api.pota.app/spot/activator";
inline const char *SOTA_URL = "https://api2.sota.org.uk/api/spots/60/all";

// Struct "grezza" indipendente da ClusterSpot (come la Cardputer tiene PSpot separato da
// Spot) - chi include questo file decide come/se convertirla.
struct ApiSpot {
  String call;
  double freqKHz = 0;
  String mode;     // valore gia' normalizzato, vedi normalizeMode() - "CW"/"SSB"/"FT8"/"DATA"/"?"
  String ref;      // referenza POTA (es. "IT-1234") o SOTA (es. "I/LO-123")
  String name;     // nome parco/cima, se l'API lo fornisce
  String timeUtc;  // "hhmmZ", stesso formato usato dagli spot da telnet
  int src = 0;     // 0 = POTA, 1 = SOTA
};

// Stesso parser "a mano" della Cardputer (OLR_Suite_v2.8.ino::jsonGet): estrae il valore
// di "key" da un oggetto JSON piatto (stringa o numero), ignora escape/unicode - evita di
// aggiungere una libreria JSON solo per due campi a oggetto.
inline bool jsonGet(const String &o, const char *key, char *out, size_t n) {
  out[0] = 0;
  String k = String("\"") + key + "\":";
  int p = o.indexOf(k);
  if (p < 0) return false;
  p += k.length();
  int L = o.length();
  while (p < L && o[p] == ' ') p++;
  if (p >= L) return false;
  size_t w = 0;
  if (o[p] == '"') {
    p++;
    while (p < L && o[p] != '"') {
      char c = o[p];
      if (c == '\\' && p + 1 < L) {
        p++;
        c = o[p];
        if (c == 'u') { p += 4; c = '?'; }
        else if (c == 'n' || c == 't') c = ' ';
      }
      if ((unsigned char) c >= 32 && (unsigned char) c < 127 && w < n - 1) out[w++] = c;
      p++;
    }
  } else {
    while (p < L && o[p] != ',' && o[p] != '}' && w < n - 1) out[w++] = o[p++];
  }
  out[w] = 0;
  if (strcmp(out, "null") == 0 && o[p - 1] != '"') { out[0] = 0; return false; }
  return w > 0;
}

// Riduce il campo "mode" grezzo dell'API alle stesse categorie usate dal filtro Modo del
// Cluster (modeOptions_ in panel_cluster.h: "CW"/"SSB"/"FT8"/"DATA") invece di affidarsi
// al testo del commento come fa deduceMode() per gli spot da telnet - qui il modo lo dice
// gia' l'API, non va indovinato.
inline String normalizeMode(const char *mRaw) {
  String m(mRaw);
  m.toUpperCase();
  if (m.indexOf("FT8") >= 0) return "FT8";
  if (m.indexOf("FT4") >= 0 || m.indexOf("RTTY") >= 0 || m.indexOf("PSK") >= 0 ||
      m.indexOf("JS8") >= 0 || m.indexOf("DATA") >= 0 || m.indexOf("DIGITAL") >= 0) return "DATA";
  if (m.indexOf("CW") >= 0) return "CW";
  if (m.indexOf("SSB") >= 0 || m.indexOf("USB") >= 0 || m.indexOf("LSB") >= 0 ||
      m.indexOf("AM") >= 0 || m.indexOf("FM") >= 0) return "SSB";
  return m.length() ? m : "?";
}

// src: 0 = POTA, 1 = SOTA - stesso significato della Cardputer (pHandleObject()). Nomi
// campo copiati identici dall'originale:
//  POTA: activator, frequency (kHz), mode, reference, parkName/name/locationDesc, spotTime
//  SOTA: activatorCallsign, frequency (MHz!), mode, associationCode+summitCode, summitDetails, timeStamp
inline bool parseObject(const String &o, int src, ApiSpot &out) {
  char a[40], f[24], m[16], ref[40], nm[48], t[40], b[16];
  if (src == 0) {
    if (!jsonGet(o, "activator", a, sizeof(a))) return false;
    jsonGet(o, "frequency", f, sizeof(f));
    jsonGet(o, "mode", m, sizeof(m));
    jsonGet(o, "reference", ref, sizeof(ref));
    nm[0] = 0;
    jsonGet(o, "parkName", nm, sizeof(nm));
    if (nm[0] == 0) jsonGet(o, "name", nm, sizeof(nm));
    if (nm[0] == 0) jsonGet(o, "locationDesc", nm, sizeof(nm));
    jsonGet(o, "spotTime", t, sizeof(t));
  } else {
    if (!jsonGet(o, "activatorCallsign", a, sizeof(a))) return false;
    jsonGet(o, "frequency", f, sizeof(f));
    jsonGet(o, "mode", m, sizeof(m));
    ref[0] = 0; b[0] = 0;
    jsonGet(o, "associationCode", ref, sizeof(ref));
    jsonGet(o, "summitCode", b, sizeof(b));
    if (b[0]) { strncat(ref, "/", sizeof(ref) - strlen(ref) - 1); strncat(ref, b, sizeof(ref) - strlen(ref) - 1); }
    nm[0] = 0;
    jsonGet(o, "summitDetails", nm, sizeof(nm));
    jsonGet(o, "timeStamp", t, sizeof(t));
  }
  float khz = atof(f);
  if (src == 1) khz *= 1000.0f;                       // SOTA: la radio e' in MHz
  else if (khz > 0 && khz < 500) khz *= 1000.0f;       // stessa euristica Cardputer: a volte POTA manda MHz
  if (khz < 1000.0f || khz > 500000.0f) return false;
  for (char *c = a; *c; c++) *c = toupper((unsigned char) *c);

  out = ApiSpot();
  out.call = String(a);
  out.freqKHz = khz;
  out.mode = normalizeMode(m);
  out.ref = String(ref);
  out.name = String(nm);
  out.src = src;
  // "2026-10-15T12:34:56" -> solo ore:minuti, stesso formato "hhmmZ" degli spot da telnet
  if (strlen(t) >= 16 && t[10] == 'T') {
    char hhmm[6];
    snprintf(hhmm, sizeof(hhmm), "%.2s%.2sZ", t + 11, t + 14);
    out.timeUtc = String(hhmm);
  }
  return true;
}

// Scarica e analizza l'elenco un oggetto JSON alla volta (stream, niente buffer grossi -
// stesso approccio di contest_core.h::fetch()/sat_core.h::fetchLines). Aggiunge gli spot
// letti in coda a "out" (il chiamante decide come fonderli con gli spot gia' presenti).
// Ritorna il numero di oggetti letti (anche 0), -1 errore di connessione, altrimenti il
// codice HTTP negativo. Fetch SINCRONO: blocca per il tempo della richiesta (timeout 8s),
// da chiamare solo ogni tanto (vedi POTASOTA_REFRESH_MS in panel_cluster.h), non ad ogni
// draw().
inline int fetchSource(const char *url, int src, std::vector<ApiSpot> &out) {
  WiFiClientSecure cli;
  cli.setInsecure();   // solo dati pubblici, nessuna autenticazione: niente verifica del certificato
  HTTPClient http;
  http.setConnectTimeout(8000);
  http.setTimeout(8000);
  http.useHTTP10(true);
  http.setReuse(false);
  http.setUserAgent("OLR-Suite-Tab5-RTOS (POTA/SOTA spot, polling periodico)");
  if (!http.begin(cli, url)) return -1;
  int code = http.GET();
  if (code != 200) { http.end(); return code > 0 ? -code : -1; }
  WiFiClient *st = http.getStreamPtr();
  String obj;
  obj.reserve(1024);
  bool in = false, instr = false, esc = false;
  int count = 0;
  uint8_t buf[256];
  unsigned long last = millis();
  // Limite di sicurezza: l'elenco POTA puo' avere centinaia di spot vivi contemporanei -
  // il Tab5 ha RAM ampia (32MB PSRAM) ma non e' comunque il caso di crescere senza fine.
  const size_t MAX_FETCH = 400;
  while ((http.connected() || st->available()) && out.size() < MAX_FETCH) {
    int av = st->available();
    if (av <= 0) {
      if (millis() - last > 8000) break;
      delay(5);
      continue;
    }
    int n = st->readBytes(buf, av > (int) sizeof(buf) ? sizeof(buf) : av);
    last = millis();
    for (int i = 0; i < n && out.size() < MAX_FETCH; i++) {
      char c = (char) buf[i];
      if (!in) {
        if (c == '{') { in = true; obj = "{"; instr = false; esc = false; }
        continue;
      }
      obj += c;
      if (esc) { esc = false; continue; }
      if (instr) { if (c == '\\') esc = true; else if (c == '"') instr = false; }
      else if (c == '"') instr = true;
      else if (c == '}') {
        in = false;
        ApiSpot sp;
        if (parseObject(obj, src, sp)) out.push_back(sp);
        count++;
      }
      if (obj.length() > 1800) in = false;   // oggetto anomalo: si scarta (stesso limite Cardputer)
    }
  }
  http.end();
  return count;
}

inline int fetchPota(std::vector<ApiSpot> &out) { return fetchSource(POTA_URL, 0, out); }
inline int fetchSota(std::vector<ApiSpot> &out) { return fetchSource(SOTA_URL, 1, out); }

}  // namespace potasota
