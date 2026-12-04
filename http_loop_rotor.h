// http_loop_rotor.h - client HTTP per Loop Magnetica e Rotore az/el, per Tab5.
//
// SOSTITUISCE espnow_loop_rotor.h come trasporto per questi due moduli sul Tab5: l'ESP-NOW
// (usato dal Cardputer) non e' disponibile su questo hardware (il WiFi passa dal coprocessore
// ESP32-C6 via esp-hosted, che non implementa esp_now_* per il target P4 - vedi la nota
// originale in espnow_loop_rotor.h, lasciato intatto/non incluso piu' da nessun pannello).
//
// Loop e Rotore girano SOLO come Access Point (WiFi.softAP, mai in STA: OLR_LoopRX_v2.0.ino e
// ESPNOW_Rotore_HTTP.ino), con una pagina web/API HTTP su http://192.168.4.1 pensata finora
// per il telefono. Il Tab5 ha WiFi "vero" (via C6) quindi puo' fare la stessa cosa: agganciarsi
// alla rete AP di Loop/Rotore con WiFi.begin(ssid, pass) e parlare con la stessa API REST
// (/api/move, /api/goto, /api/status, ... per la Loop; /api/goto, /api/park, /api/ping,
// /api/status per il Rotore - vedi i due .ino per l'elenco completo).
//
// Limite intrinseco (non risolvibile via software): il Tab5 ha UNA sola radio WiFi STA, quindi
// mentre e' agganciato alla rete di Loop o Rotore NON e' sulla rete di casa (Cluster/POTA/IC-705
// WiFi si fermano) - esattamente come gia' oggi quando l'utente usa il telefono per Loop/Rotore
// invece del Cardputer: "non usera' mai i due dispositivi contemporaneamente". isActive() sotto
// va quindi comunicato a WifiMgr (vedi OLR_Suite_Tab5_RTOS.ino) cosi' la riconnessione
// automatica alla rete di casa non combatte con l'aggancio a Loop/Rotore in corso.
//
// Stato non-bloccante: WiFi.begin() e poi solo polling di WiFi.status() (stesso schema di
// WifiMgr::poll(), IDLE/CONNECTING/CONNECTED) - niente while/delay che fermi loop(). Le singole
// chiamate HTTP (poll periodico + comandi da tocco) restano invece sincrone (HTTPClient::GET
// blocca finche' non risponde o scade il timeout), con timeout breve (1.2s) per limitare il
// fermo-immagine nel caso raro in cui l'AP non risponda: stesso ordine di grandezza dei delay()
// gia' tollerati altrove nel progetto (es. wifiBringUp() in espnow_loop_rotor.h).
#pragma once
#include "i18n.h"   // v2.20
#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include "OLR_LoopProto.h"
#include "activity.h"

namespace htrx_detail {
// Parser JSON "a mano", stesso identico schema di potasota::jsonGet() (potasota_core.h) -
// duplicato qui (non incluso da li') per non legare questo file, puramente di trasporto, al
// modulo Cluster/POTA. Estrae il valore (stringa o nudo, numero/bool) della chiave "key".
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
  return w > 0;
}
inline int32_t jsonInt(const String &o, const char *key, int32_t def = 0) {
  char b[16];
  if (!jsonGet(o, key, b, sizeof(b))) return def;
  return (int32_t) atol(b);
}
inline bool jsonBool(const String &o, const char *key, bool def = false) {
  char b[8];
  if (!jsonGet(o, key, b, sizeof(b))) return def;
  return strcmp(b, "true") == 0;
}
inline float jsonFloat(const String &o, const char *key, float def = 0) {
  char b[16];
  if (!jsonGet(o, key, b, sizeof(b))) return def;
  return atof(b);
}
// Percent-encoding minimale per i parametri di query (nomi memoria Loop: lettere/numeri/spazi
// per lo piu', ma lasciamo il percorso sicuro anche per qualche carattere strano digitato).
inline String urlEnc(const char *s) {
  String o;
  for (const char *p = s; *p; p++) {
    unsigned char c = (unsigned char) *p;
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') o += (char) c;
    else { char b[4]; snprintf(b, sizeof(b), "%%%02X", c); o += b; }
  }
  return o;
}

// Stato di connessione condiviso dallo stesso schema per Loop e Rotore (due istanze separate,
// mai attive insieme: una sola radio STA sul Tab5).
enum LinkState : uint8_t { LS_IDLE, LS_CONNECTING, LS_CONNECTED, LS_ERROR };

// 03/12/2026: istante in cui Loop o Rotore hanno lasciato il WiFi (disconnect()) -
// il .ino aspetta qualche secondo da qui prima di far riagganciare la rete di casa
// a WifiMgr, invece di scansione + WiFi.begin() nello stesso istante.
inline unsigned long &releasedMs() { static unsigned long v = 0; return v; }
} // namespace htrx_detail

// ===================== LOOP MAGNETICA (via HTTP) =====================
namespace loophttp {

inline htrx_detail::LinkState &state()      { static htrx_detail::LinkState v = htrx_detail::LS_IDLE; return v; }
inline unsigned long &connectStartMs()      { static unsigned long v = 0; return v; }
inline unsigned long &lastPollMs()          { static unsigned long v = 0; return v; }
inline unsigned long &lastOkMs()            { static unsigned long v = 0; return v; }
inline bool     &screenActive()             { static bool v = false; return v; }
inline String   &lastError()                { static String v; return v; }

inline int32_t  &remotePos()     { static int32_t v = 0; return v; }
inline int32_t  &remoteMin()     { static int32_t v = 0; return v; }
inline int32_t  &remoteMax()     { static int32_t v = 10000; return v; }
inline bool     &remoteMoving()  { static bool v = false; return v; }
inline bool     &remoteUncertain() { static bool v = false; return v; }

struct MemEntry { char name[LOOP_NAME_LEN]; int32_t position; };
inline MemEntry *memories() { static MemEntry v[LOOP_MEM_N] = {}; return v; }
inline bool     &memListFresh() { static bool v = false; return v; }

inline void setScreenActive(bool v) { screenActive() = v; }
inline bool isConnecting()  { return state() == htrx_detail::LS_CONNECTING; }
inline bool isConnected()   { return state() == htrx_detail::LS_CONNECTED; }
// "Collegata e risponde" - come isLinked() del vecchio modulo ESP-NOW: connessa all'AP E con
// un /api/status riuscito negli ultimi 3s (si stacca da sola se la loop sparisce dal WiFi).
inline bool isLinked()      { return state() == htrx_detail::LS_CONNECTED && (millis() - lastOkMs() < 3000); }
inline bool hadError()      { return state() == htrx_detail::LS_ERROR; }

// Da chiamare dal main loop (OLR_Suite_Tab5_RTOS.ino) per dire a WifiMgr di non litigare con
// la rete della Loop mentre e' agganciata/in aggancio.
inline bool isActive()      { return state() == htrx_detail::LS_CONNECTING || state() == htrx_detail::LS_CONNECTED; }

// Avvia l'aggancio alla rete AP della Loop (non bloccante: solo WiFi.begin(), il resto lo fa
// poll() ad ogni giro). ssid/pass vengono da OlrConfig (vedi config.h: loopApSsid/loopApPass).
inline void connect(const String &ssid, const String &pass) {
  if (state() == htrx_detail::LS_CONNECTING || state() == htrx_detail::LS_CONNECTED) return;
  WiFi.persistent(false);
  // 03/12/2026 (riavvii dopo Loop/Rotore): mai spegnere la radio WiFi
  // (wifioff=true) per poi riaccenderla subito - su Tab5 ogni spegni/
  // riaccendi passa per il coprocessore ESP32-C6 via SDIO (ESP-Hosted).
  // Si resta in STA e si stacca solo la rete corrente.
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, true);
  delay(20);
  WiFi.begin(ssid.c_str(), pass.c_str());
  state() = htrx_detail::LS_CONNECTING;
  connectStartMs() = millis();
  lastError() = "";
}
inline void disconnect() {
  if (state() == htrx_detail::LS_IDLE) return;
  WiFi.disconnect(false);   // 03/12/2026: STA resta acceso (vedi connect()) - WifiMgr riaggancia casa dopo una pausa
  state() = htrx_detail::LS_IDLE;
  htrx_detail::releasedMs() = millis();
}

inline bool httpGet(const String &path, String &outBody) {
  HTTPClient http;
  http.setConnectTimeout(800);
  http.setTimeout(1200);
  if (!http.begin("http://192.168.4.1" + path)) { lastError() = "begin() fallito"; return false; }
  int code = http.GET();
  bool ok = (code == 200);
  if (ok) outBody = http.getString();
  else lastError() = "HTTP " + String(code);
  http.end();
  netActivity::markEspNow();   // riusa la stessa iconina "scambio dati" della barra di stato
  return ok;
}

inline void parseStatus(const String &j) {
  using namespace htrx_detail;
  remotePos() = jsonInt(j, "pos", remotePos());
  remoteMin() = jsonInt(j, "min", remoteMin());
  remoteMax() = jsonInt(j, "max", remoteMax());
  remoteMoving() = jsonBool(j, "moving", false);
  remoteUncertain() = jsonBool(j, "unc", false);
  // memN/memP sono due array JSON paralleli ["a","b",...]/[1,2,...] - jsonGet "a mano" non sa
  // spacchettare array, quindi le memorie si aggiornano separatamente con requestMemList()
  // (che chiama /api/status comunque, ma le rilegge dal corpo intero - vedi sotto).
  int p = j.indexOf("\"memN\":[");
  int p2 = j.indexOf("\"memP\":[");
  if (p >= 0 && p2 >= 0) {
    p += 8; p2 += 8;
    for (int i = 0; i < LOOP_MEM_N; i++) {
      int e = j.indexOf(i == LOOP_MEM_N - 1 ? ']' : ',', p);
      if (e < 0) break;
      String tok = j.substring(p, e);
      tok.trim();
      if (tok.length() >= 2 && tok[0] == '"') tok = tok.substring(1, tok.length() - 1);
      tok.toCharArray(memories()[i].name, LOOP_NAME_LEN);
      p = e + 1;

      int e2 = j.indexOf(i == LOOP_MEM_N - 1 ? ']' : ',', p2);
      if (e2 < 0) break;
      memories()[i].position = (int32_t) j.substring(p2, e2).toInt();
      p2 = e2 + 1;
    }
    memListFresh() = true;
  }
}

// Avanzamento non bloccante: da chiamare ad ogni giro di loop() (LoopPanel::tick()).
inline void poll() {
  using namespace htrx_detail;
  if (state() == LS_CONNECTING) {
    if (WiFi.status() == WL_CONNECTED) { state() = LS_CONNECTED; lastOkMs() = millis(); lastPollMs() = 0; }
    else if (millis() - connectStartMs() > 9000) { state() = LS_ERROR; lastError() = T("rete non trovata/timeout", "network not found/timeout"); }
    return;
  }
  if (state() != LS_CONNECTED) return;
  if (WiFi.status() != WL_CONNECTED) { state() = LS_ERROR; lastError() = T("rete persa", "network lost"); return; }
  if (!screenActive()) return;
  unsigned long now = millis();
  if (now - lastPollMs() < 1000) return;
  lastPollMs() = now;
  String body;
  if (httpGet("/api/status", body)) { parseStatus(body); lastOkMs() = now; }
}

// ---- Comandi (equivalenti a loopnow::sendCmd/sendMemGo/sendMemSet del vecchio modulo) ----
inline void sendMove(int32_t steps) { String b; httpGet("/api/move?n=" + String(steps), b); }
inline void sendGoto(int32_t pos)   { String b; httpGet("/api/goto?p=" + String(pos), b); }
inline void sendStop()              { String b; httpGet("/api/stop", b); }
inline void sendZero()              { String b; httpGet("/api/zero", b); }
inline void memGo(int idx)          { String b; httpGet("/api/mem/go?i=" + String(idx), b); }
inline void memSet(int idx, const char *name) {
  using namespace htrx_detail;
  String url = "/api/mem/set?i=" + String(idx);
  if (name && name[0]) url += "&n=" + urlEnc(name);
  // niente "&p=": senza il parametro il ricevitore usa la posizione attuale (default server-side,
  // stesso comportamento di LOOP_POS_CURRENT nel protocollo ESP-NOW).
  String b; httpGet(url, b);
}
// Forza subito un /api/status fresco (es. appena collegati, per avere memorie e limiti prima
// possibile invece di aspettare il prossimo giro di poll()).
inline void refreshNow() {
  if (state() != htrx_detail::LS_CONNECTED) return;
  String body;
  if (httpGet("/api/status", body)) { parseStatus(body); lastOkMs() = millis(); lastPollMs() = millis(); }
}

// v2.32 (accordo automatico): come refreshNow() ma dice se la lettura e' riuscita -
// serve per sapere quando il motore ha DAVVERO finito di muoversi (prima si
// guardava il flag "moving" dell'ultimo poll, vecchio fino a 1s: subito dopo un
// comando risultava ancora "fermo" e l'accordo leggeva il ROS a motore in corsa).
inline bool refreshNowOk() {
  if (state() != htrx_detail::LS_CONNECTED) return false;
  String body;
  if (!httpGet("/api/status", body)) return false;
  parseStatus(body); lastOkMs() = millis(); lastPollMs() = millis();
  return true;
}

} // namespace loophttp

// ===================== ROTORE AZ/EL (via HTTP) =====================
namespace rotorhttp {

constexpr int16_t SERVO_CENTER = 1350;   // 135.0 gradi
constexpr unsigned long PING_INTERVAL_MS = 3000;   // < ROTOR_TIMEOUT_MS (10s) lato rotore, con margine

inline htrx_detail::LinkState &state()      { static htrx_detail::LinkState v = htrx_detail::LS_IDLE; return v; }
inline unsigned long &connectStartMs()      { static unsigned long v = 0; return v; }
inline unsigned long &lastPollMs()          { static unsigned long v = 0; return v; }
inline unsigned long &lastPingMs()          { static unsigned long v = 0; return v; }
inline unsigned long &lastOkMs()            { static unsigned long v = 0; return v; }
inline bool     &screenActive()             { static bool v = false; return v; }
inline String   &lastError()                { static String v; return v; }

inline int16_t  &remoteAz()      { static int16_t v = SERVO_CENTER; return v; }
inline int16_t  &remoteEl()      { static int16_t v = SERVO_CENTER; return v; }
inline bool     &remoteParked()  { static bool v = true; return v; }
inline bool     &passActive()    { static bool v = false; return v; }
inline float    &elMaxDeg()      { static float v = 90.0f; return v; }

// ---- Calibrazione meccanica (identica, PORTATA dal vecchio modulo ESP-NOW) ----
inline bool    &azReverse()      { static bool v = true; return v; }
inline int16_t &trimDeciDeg()    { static int16_t v = 0; return v; }
inline int16_t &elTrimDeciDeg()  { static int16_t v = 0; return v; }
inline bool    &calibrated()     { static bool v = false; return v; }
inline float   &calibCenterAz()  { static float v = 0; return v; }
inline int     &trackedSatId()   { static int v = -1; return v; }
inline bool    &cfgDirty()       { static bool v = false; return v; }   // trim/azReverse da salvare su SD

inline void setScreenActive(bool v) { screenActive() = v; }
inline bool isConnecting() { return state() == htrx_detail::LS_CONNECTING; }
inline bool isConnected()  { return state() == htrx_detail::LS_CONNECTED; }
inline bool isLinked()     { return state() == htrx_detail::LS_CONNECTED && (millis() - lastOkMs() < 3000); }
inline bool hadError()     { return state() == htrx_detail::LS_ERROR; }
inline bool isActive()     { return state() == htrx_detail::LS_CONNECTING || state() == htrx_detail::LS_CONNECTED; }

inline void connect(const String &ssid, const String &pass) {
  if (state() == htrx_detail::LS_CONNECTING || state() == htrx_detail::LS_CONNECTED) return;
  WiFi.persistent(false);
  // 03/12/2026 (riavvii dopo Loop/Rotore): mai spegnere la radio WiFi
  // (wifioff=true) per poi riaccenderla subito - su Tab5 ogni spegni/
  // riaccendi passa per il coprocessore ESP32-C6 via SDIO (ESP-Hosted).
  // Si resta in STA e si stacca solo la rete corrente.
  WiFi.mode(WIFI_STA);
  WiFi.disconnect(false, true);
  delay(20);
  WiFi.begin(ssid.c_str(), pass.c_str());
  state() = htrx_detail::LS_CONNECTING;
  connectStartMs() = millis();
  lastError() = "";
}
inline void disconnect() {
  if (state() == htrx_detail::LS_IDLE) return;
  WiFi.disconnect(false);   // 03/12/2026: STA resta acceso (vedi connect()) - WifiMgr riaggancia casa dopo una pausa
  state() = htrx_detail::LS_IDLE;
  htrx_detail::releasedMs() = millis();
}

inline bool httpGet(const String &path, String &outBody) {
  HTTPClient http;
  http.setConnectTimeout(800);
  http.setTimeout(1200);
  if (!http.begin("http://192.168.4.1" + path)) { lastError() = "begin() fallito"; return false; }
  int code = http.GET();
  bool ok = (code == 200);
  if (ok) outBody = http.getString();
  else lastError() = "HTTP " + String(code);
  http.end();
  netActivity::markEspNow();
  return ok;
}

inline void parseStatus(const String &j) {
  using namespace htrx_detail;
  remoteAz() = (int16_t) lround(jsonFloat(j, "az", remoteAz() / 10.0f) * 10);
  remoteEl() = (int16_t) lround(jsonFloat(j, "el", remoteEl() / 10.0f) * 10);
  remoteParked() = jsonBool(j, "parked", remoteParked());
  passActive() = jsonBool(j, "passActive", passActive());
  elMaxDeg() = jsonFloat(j, "elmax", elMaxDeg());
}

// Avanzamento non bloccante (RotorPanel::tick()): poll /api/status ogni 1s + /api/ping ogni
// PING_INTERVAL_MS per evitare il park di sicurezza del rotore (ROTOR_TIMEOUT_MS=10s lato
// firmware) quando non si sta muovendo nulla a mano - vedi commento sopra PING_INTERVAL_MS.
inline void poll() {
  using namespace htrx_detail;
  if (state() == LS_CONNECTING) {
    if (WiFi.status() == WL_CONNECTED) { state() = LS_CONNECTED; lastOkMs() = millis(); lastPollMs() = 0; lastPingMs() = millis(); }
    else if (millis() - connectStartMs() > 9000) { state() = LS_ERROR; lastError() = T("rete non trovata/timeout", "network not found/timeout"); }
    return;
  }
  if (state() != LS_CONNECTED) return;
  if (WiFi.status() != WL_CONNECTED) { state() = LS_ERROR; lastError() = T("rete persa", "network lost"); return; }
  if (!screenActive()) return;
  unsigned long now = millis();
  if (!passActive() && now - lastPingMs() >= PING_INTERVAL_MS) {
    lastPingMs() = now;
    String b; httpGet("/api/ping", b);
  }
  if (now - lastPollMs() < 1000) return;
  lastPollMs() = now;
  String body;
  if (httpGet("/api/status", body)) { parseStatus(body); lastOkMs() = now; }
}

// ---- Comandi (equivalenti a rotornow::goTo/park/stop del vecchio modulo) ----
// NOTA: qui non c'e' un vero STOP separato lato firmware rotore (solo /api/goto, /api/park,
// /api/passload) - "stop" manuale e' realizzato mandando subito un goTo() alla posizione
// corrente ricevuta per ultima, cosi' il servo smette di inseguire un target precedente.
inline void goTo(float azDeg, float elDeg) {
  String b; httpGet("/api/goto?az=" + String(azDeg, 1) + "&el=" + String(elDeg, 1), b);
}
inline void park() { String b; httpGet("/api/park", b); }
inline void stop() { goTo(remoteAz() / 10.0f, remoteEl() / 10.0f); }

// v2.22: carica un passaggio completo (POST /api/passload, formato in sat_core.h::rotorPassBody()).
// Da quel momento il rotore lo segue da solo col proprio orologio: nessun ping/keep-alive
// necessario (lato firmware il timeout di sicurezza non scatta con un passaggio caricato), quindi
// il Tab5 puo' staccarsi subito e restituire il WiFi alla radio. Risposta attesa "OK <punti>".
inline bool sendPass(const String &body, String &reply) {
  HTTPClient http;
  http.setConnectTimeout(2000);
  http.setTimeout(4000);
  if (!http.begin("http://192.168.4.1/api/passload")) { lastError() = "begin() fallito"; return false; }
  http.addHeader("Content-Type", "text/plain");
  int code = http.POST(body);
  reply = (code > 0) ? http.getString() : String("");
  http.end();
  netActivity::markEspNow();
  if (code != 200 || !reply.startsWith("OK")) {
    lastError() = "HTTP " + String(code) + (reply.length() ? (" " + reply) : String(""));
    return false;
  }
  passActive() = true;
  lastOkMs() = millis();
  return true;
}

} // namespace rotorhttp
