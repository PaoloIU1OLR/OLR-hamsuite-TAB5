// espnow_loop_rotor.h - client ESP-NOW per Loop Magnetica e Rotore az/el, per Tab5
// PORTATO dalla OLR Suite Cardputer v2.8 (sezioni "ESP-NOW per Loop" e "ESP-NOW per Rotore
// az/el" nel .ino principale, righe ~565-1050): la logica (protocollo, pairing, heartbeat,
// dispatcher unico) e' pura Arduino-ESP32 (WiFi.h/esp_now.h/esp_wifi.h), nessuna dipendenza
// da M5Stack/Cardputer, quindi portata senza modifiche concettuali - solo riorganizzata in un
// unico header con due namespace (loopnow::/rotornow::) invece di stare sparsa nel .ino, e con
// due differenze pratiche rispetto all'originale:
//   1) "onScreen()" (che decideva se mandare l'heartbeat solo quando il pannello Loop/Rotore
//      era a schermo) diventa setScreenActive(bool), che i pannelli Tab5 chiamano da
//      onEnter()/onExit() - stesso scopo, ma senza dipendere dall'enum AppState del Cardputer.
//   2) "loopCfgDirty"/salvataggio su SD: qui si limita a esporre un flag configDirty() che il
//      .ino controlla per richiamare config.save() (stesso schema usato altrove nel progetto
//      Tab5), invece di chiamare saveConfigToSD()/loadConfigFromSD() del Cardputer.
//
// NOTA IMPORTANTE: questo file copre SOLO il controllo manuale (muovi/vai a/pair/park/stop) di
// Loop e Rotore. Il calcolo satellitare automatico del passaggio (SGP4, TLE, calibrazione del
// centro-arco, invio di un intero passaggio al rotore con RCMD_PASS_LOAD) e' un sottosistema
// molto piu' grande della Cardputer (gps.h/sgp4lite.h + ~2000 righe di logica satelliti nel
// .ino), lasciato deliberatamente FUORI da questo porting: per quello, l'utente ha gia' un
// percorso alternativo e indipendente dal Tab5, l'app web del rotore stesso
// (http://192.168.4.1/app, invia direttamente a /api/passload - vedi ESPNOW_Rotore_HTTP.ino).
#pragma once
#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include <string.h>
#include "OLR_LoopProto.h"
#include "RotorProto.h"
#include "activity.h"

namespace espnow_shared {

constexpr int CHANNEL = 1;   // canale WiFi comune a Loop e Rotore (deve combaciare con AP_CHANNEL dei loro firmware)

// NOTA IMPORTANTE (v1.91): il Tab5 (ESP32-P4) non ha radio WiFi nativo - il WiFi passa dal
// coprocessore ESP32-C6 via SDIO, tramite il meccanismo "esp-hosted"/esp_wifi_remote che
// inoltra le chiamate esp_wifi_* al C6. Ad oggi (fine 2026, confermato su forum Espressif)
// quel livello "hosted" NON implementa ESP-NOW: gli header <esp_now.h> compilano (i prototipi
// esp_now_* esistono), ma nessun .a li definisce per il target P4 - da cui "undefined
// reference" SOLO in fase di link, non di compilazione. Non e' un bug nostro e non dipende da
// scheda/schema di partizione: e' un limite dell'attuale core Arduino-ESP32 per questo chip.
// Tutte le chiamate esp_now_* del file passano quindi da qui (now_init/now_register_recv_cb/
// now_add_peer/now_send): su P4 sono no-op che falliscono "puliti", sulle altre schede restano
// le vere funzioni ESP-NOW, IDENTICHE a prima. Nessuna firma pubblica (loopnow::/rotornow::)
// e' cambiata: Loop/Rotore restano "muti" su Tab5 ma il resto della suite compila e funziona.
#if defined(CONFIG_IDF_TARGET_ESP32P4)
  #define OLR_ESPNOW_SUPPORTED 0
#else
  #define OLR_ESPNOW_SUPPORTED 1
#endif

inline bool supported() { return OLR_ESPNOW_SUPPORTED; }

inline bool &initedFlag() { static bool v = false; return v; }
inline int  &initErr()    { static int v = 0; return v; }

// Dichiarazioni anticipate: il dispatcher unico deve poter chiamare i due onRecv namespaced
void dispatchRecv(const esp_now_recv_info *info, const uint8_t *data, int len);

#if OLR_ESPNOW_SUPPORTED
inline esp_err_t now_init() { return esp_now_init(); }
inline void now_register_recv_cb(esp_now_recv_cb_t cb) { esp_now_register_recv_cb(cb); }
inline void now_send(const uint8_t *dst, const uint8_t *data, size_t len) { esp_now_send(dst, data, len); }
inline void now_add_peer(const uint8_t *mac) {
    esp_now_peer_info_t p = {};
    memcpy(p.peer_addr, mac, 6);
    p.channel = CHANNEL; p.encrypt = false;
    esp_now_del_peer(mac);
    esp_now_add_peer(&p);
}
#else
inline esp_err_t now_init() { return ESP_FAIL; }
inline void now_register_recv_cb(esp_now_recv_cb_t) {}
inline void now_send(const uint8_t *, const uint8_t *, size_t) {}
inline void now_add_peer(const uint8_t *) {}
#endif

inline void addPeer(const uint8_t *mac) { now_add_peer(mac); }

// Porta esplicitamente il driver WiFi in modalita' STA, senza connettersi - IDENTICO a
// loopWifiBringUp() del Cardputer la PRIMA volta che serve davvero (WiFi non ancora in STA).
//
// v2.09+v2.10 (01/12/2026, portati qui dal fork stabile OLR_Suite_Tab5, mai applicati prima su
// questo fork RTOS - vedi claude/olr-suite-tab5-v2.09-fix-sdio-mempool.md e
// claude/olr-suite-tab5-v2.10-fix-sdio-leak.md per la diagnosi completa): questa funzione faceva
// SEMPRE l'intero ciclo disconnect->mode(STA)->esp_wifi_start() ad ogni chiamata, anche quando il
// WiFi era gia' in STA - e veniva chiamata da espnow_loop_rotor_init() ad OGNI onEnter() dei tre
// pannelli Loop/Rotore/Satelliti. Sul Tab5 (ESP32-P4) non c'e' radio WiFi nativa: ogni singola
// chiamata esp_wifi_*/WiFi.* attraversa il link SDIO verso il coprocessore ESP32-C6 (ESP-Hosted),
// e ripetere il ciclo pesante ad ogni visita ai tre pannelli accumulava qualcosa lato driver SDIO
// finche' il pool di memoria non si esauriva ("HS_MP: mempool create failed"/
// "assert failed: sdio_mempool_create") - confermato sul fork stabile con lo stesso bug. v2.09:
// se il WiFi e' gia' in STA, si salta il ciclo pesante e si riafferma solo il canale. v2.10 (causa
// PIU' a monte, vedi espnow_loop_rotor_init() sotto): su Tab5 l'ESP-NOW e' comunque un no-op
// dichiarato, quindi la riaffermazione canale qui sotto non serve mai su questa scheda - il guard
// vero e' in espnow_loop_rotor_init()/startPairing()/pairTick(), che ora non chiamano nemmeno
// questa funzione quando l'ESP-NOW non e' supportato.
inline bool wifiBringUp() {
    wifi_mode_t mode = WIFI_MODE_NULL;
    esp_wifi_get_mode(&mode);
    if (mode == WIFI_MODE_STA || mode == WIFI_MODE_APSTA) {
        esp_wifi_set_channel(CHANNEL, WIFI_SECOND_CHAN_NONE);
        return true;
    }
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);   // 04/12/2026: niente disconnect(wifioff=true) - vedi http_loop_rotor.h
    WiFi.disconnect(false, true);
    delay(50);
    delay(50);
    esp_wifi_start();
    delay(50);
    esp_wifi_get_mode(&mode);
    esp_wifi_set_channel(CHANNEL, WIFI_SECOND_CHAN_NONE);
    return (mode == WIFI_MODE_STA || mode == WIFI_MODE_APSTA);
}

} // namespace espnow_shared

// Forward declaration: definita in fondo al file (usa loopnow::/rotornow::), ma serve gia'
// dentro startPairing() di entrambi i namespace qui sotto.
inline bool espnow_loop_rotor_init();

// ===================== LOOP MAGNETICA =====================
namespace loopnow {

inline uint8_t  *mac()             { static uint8_t v[6] = {0,0,0,0,0,0}; return v; }
inline bool     &paired()         { static bool v = false; return v; }
inline bool     &pairing()        { static bool v = false; return v; }
inline unsigned long &lastRecv()  { static unsigned long v = 0; return v; }
inline unsigned long &pairStart() { static unsigned long v = 0; return v; }
inline unsigned long &pairLast()  { static unsigned long v = 0; return v; }
inline uint32_t &seq()            { static uint32_t v = 0; return v; }
inline bool     &cfgDirty()       { static bool v = false; return v; }
inline bool     &screenActive()   { static bool v = false; return v; }
inline int32_t  &remotePos()      { static int32_t v = 0; return v; }
inline int32_t  &remoteMin()      { static int32_t v = 0; return v; }
inline int32_t  &remoteMax()      { static int32_t v = 10000; return v; }
inline bool     &remoteMoving()   { static bool v = false; return v; }
inline unsigned long &heartbeatMs() { static unsigned long v = 0; return v; }

struct MemEntry { char name[LOOP_NAME_LEN]; int32_t position; };
inline MemEntry *memories() { static MemEntry v[LOOP_MEM_N] = {}; return v; }

inline void addPeer(const uint8_t *m) { espnow_shared::addPeer(m); }

inline void setScreenActive(bool v) { screenActive() = v; }
inline bool isPaired() { return paired(); }
inline bool isLinked() { return paired() && (millis() - lastRecv() < 3000); }

inline void onRecv(const esp_now_recv_info *info, const uint8_t *data, int len) {
    if (len < 4) return;
    if (data[0] != LOOP_MAGIC) return;
    uint8_t type = data[1];
    const uint8_t *m = info->src_addr;
    if (pairing() && (type == LRSP_STATUS || type == LRSP_MEMLIST)) {
        memcpy(mac(), m, 6);
        paired() = true;
        pairing() = false;
        addPeer(mac());
        cfgDirty() = true;
    }
    if (type == LRSP_MEMLIST) {
        if (len != (int)sizeof(LoopMemList)) return;
        if (!paired() || memcmp(m, mac(), 6) != 0) return;
        const LoopMemList *ml = (const LoopMemList *)data;
        int n = ml->count; if (n > LOOP_MEM_N) n = LOOP_MEM_N;
        for (int i = 0; i < n; i++) {
            strncpy(memories()[i].name, ml->mem[i].name, LOOP_NAME_LEN - 1);
            memories()[i].name[LOOP_NAME_LEN - 1] = '\0';
            memories()[i].position = ml->mem[i].position;
        }
        lastRecv() = millis();
        cfgDirty() = true;
        return;
    }
    if (type != LRSP_STATUS) return;
    if (len != (int)sizeof(LoopStatus)) return;
    if (!paired() || memcmp(m, mac(), 6) != 0) return;
    const LoopStatus *st = (const LoopStatus *)data;
    bool changed = (remoteMin() != st->minLimit) || (remoteMax() != st->maxLimit);
    remotePos() = st->position;
    remoteMin() = st->minLimit;
    remoteMax() = st->maxLimit;
    remoteMoving() = (st->flags & LFLAG_MOVING) != 0;
    lastRecv() = millis();
    if (changed) cfgDirty() = true;
}

inline void sendCmd(uint8_t type, int32_t value) {
    if (!espnow_shared::initedFlag()) return;   // init la fa il modulo condiviso (vedi espnow_loop_rotor_init())
    if (!paired() && type != LCMD_PAIR) return;
    LoopCmd p = {};
    p.magic = LOOP_MAGIC; p.type = type; p.proto = LOOP_PROTO; p.idx = 0;
    p.value = value; p.seq = ++seq();
    uint8_t bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
    const uint8_t *dst = paired() ? mac() : bcast;
    espnow_shared::now_send(dst, (uint8_t *)&p, sizeof(p));
    netActivity::markEspNow();
}
inline void sendMemGo(uint8_t idx) {
    if (!paired()) return;
    LoopCmd p = {};
    p.magic = LOOP_MAGIC; p.type = LCMD_MEM_GO; p.proto = LOOP_PROTO; p.idx = idx;
    p.value = 0; p.seq = ++seq();
    espnow_shared::now_send(mac(), (uint8_t *)&p, sizeof(p));
}
inline void sendMemSet(uint8_t idx, const char *name, int32_t value) {
    if (!paired()) return;
    LoopCmd p = {};
    p.magic = LOOP_MAGIC; p.type = LCMD_MEM_SET; p.proto = LOOP_PROTO; p.idx = idx;
    p.value = value; p.seq = ++seq();
    if (name) { strncpy(p.name, name, LOOP_NAME_LEN - 1); p.name[LOOP_NAME_LEN - 1] = 0; }
    espnow_shared::now_send(mac(), (uint8_t *)&p, sizeof(p));
}
inline void requestMemList() { sendCmd(LCMD_MEM_LIST, 0); }

inline void startPairing() {
    // v2.10: wifiBringUp() solo se l'ESP-NOW e' supportato (vedi nota in espnow_loop_rotor_init())
    if (espnow_shared::supported()) espnow_shared::wifiBringUp();
    espnow_loop_rotor_init();   // idempotente: se non era ancora inizializzato, lo fa ora
    uint8_t bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
    addPeer(bcast);
    pairing() = true;
    pairStart() = millis();
    pairLast() = 0;
}
inline void unpair() {
    paired() = false;
    memset(mac(), 0, 6);
    cfgDirty() = true;
}
inline void pairTick() {
    if (!pairing()) return;
    unsigned long now = millis();
    if (now - pairStart() > 10000) { pairing() = false; return; }
    if (now - pairLast() >= 500) {
        pairLast() = now;
        if (espnow_shared::supported()) esp_wifi_set_channel(espnow_shared::CHANNEL, WIFI_SECOND_CHAN_NONE);   // v2.10: idem, a vuoto su Tab5
        uint8_t bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
        addPeer(bcast);
        LoopCmd p = {};
        p.magic = LOOP_MAGIC; p.type = LCMD_PAIR; p.proto = LOOP_PROTO; p.idx = 0;
        p.value = 0; p.seq = ++seq();
        espnow_shared::now_send(bcast, (uint8_t *)&p, sizeof(p));
    }
}
// Heartbeat: la Loop manda stato spontaneo ogni 1s solo se vede attivita' recente dal master.
inline void heartbeatTick() {
    if (!paired() || !screenActive()) return;
    unsigned long now = millis();
    if (now - heartbeatMs() >= 8000) {
        heartbeatMs() = now;
        sendCmd(LCMD_GET, 0);
    }
}

} // namespace loopnow

// ===================== ROTORE AZ/EL =====================
namespace rotornow {

constexpr int16_t SERVO_CENTER = 1350;   // 135.0 gradi
constexpr int16_t SERVO_MIN    = 0;
constexpr int16_t SERVO_MAX    = 2700;

inline uint8_t  *mac()             { static uint8_t v[6] = {0,0,0,0,0,0}; return v; }
inline bool     &paired()         { static bool v = false; return v; }
inline bool     &pairing()        { static bool v = false; return v; }
inline unsigned long &lastRecv()  { static unsigned long v = 0; return v; }
inline unsigned long &pairStart() { static unsigned long v = 0; return v; }
inline unsigned long &pairLast()  { static unsigned long v = 0; return v; }
inline uint32_t &seq()            { static uint32_t v = 0; return v; }
inline bool     &cfgDirty()       { static bool v = false; return v; }
inline bool     &screenActive()   { static bool v = false; return v; }
inline int16_t  &remoteAz()       { static int16_t v = SERVO_CENTER; return v; }
inline int16_t  &remoteEl()       { static int16_t v = SERVO_CENTER; return v; }
inline bool     &remoteParked()   { static bool v = true; return v; }
inline bool     &passActive()     { static bool v = false; return v; }   // RFLAG_PASS nell'ultimo stato ricevuto
inline unsigned long &heartbeatMs() { static unsigned long v = 0; return v; }

// ---- Calibrazione meccanica (introdotta in v0.70 per il tracking satellitare) ----
// Impostazioni fisiche del montaggio, PORTATE dalla Cardputer: non cambiano da un passaggio
// all'altro. calibCenterAz()/calibrated()/trackedSatId() invece si riferiscono al passaggio
// CORRENTE (quale direzione e' orientata la base adesso, e per quale satellite).
inline bool    &azReverse()       { static bool v = true; return v; }     // confermato invertito sul rotore dell'utente (Cardputer)
inline int16_t &trimDeciDeg()     { static int16_t v = 0; return v; }     // correzione fissa bussola/montaggio
inline int16_t &elTrimDeciDeg()   { static int16_t v = 0; return v; }     // correzione fissa zero elevazione
inline bool    &calibrated()      { static bool v = false; return v; }    // true se orientato per il passaggio CORRENTE
inline float   &calibCenterAz()   { static float v = 0; return v; }       // bearing bussola a cui e' orientata la base
inline int     &trackedSatId()    { static int v = -1; return v; }        // id opaco (indice satellite) per cui vale calibrated()

inline void addPeer(const uint8_t *m) { espnow_shared::addPeer(m); }

inline void setScreenActive(bool v) { screenActive() = v; }
inline bool isPaired() { return paired(); }
inline bool isLinked() { return paired() && (millis() - lastRecv() < 3000); }

inline void onRecv(const esp_now_recv_info *info, const uint8_t *data, int len) {
    if (len < 4) return;
    if (data[0] != ROTOR_MAGIC) return;
    uint8_t type = data[1];
    const uint8_t *m = info->src_addr;
    if (pairing() && type == RRSP_STATUS) {
        memcpy(mac(), m, 6);
        paired() = true;
        pairing() = false;
        addPeer(mac());
        cfgDirty() = true;
    }
    if (type != RRSP_STATUS) return;
    if (len != (int)sizeof(RotorStatus)) return;
    if (!paired() || memcmp(m, mac(), 6) != 0) return;
    const RotorStatus *st = (const RotorStatus *)data;
    remoteAz() = st->az;
    remoteEl() = st->el;
    remoteParked() = (st->flags & RFLAG_PARKED) != 0;
    passActive() = (st->flags & RFLAG_PASS) != 0;
    lastRecv() = millis();
}

inline void sendRaw(uint8_t type, int16_t azDeci, int16_t elDeci) {
    if (!paired() && type != RCMD_PAIR) return;
    RotorCmd p = {};
    p.magic = ROTOR_MAGIC; p.type = type; p.proto = ROTOR_PROTO;
    p.az = azDeci; p.el = elDeci; p.seq = ++seq();
    uint8_t bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
    const uint8_t *dst = paired() ? mac() : bcast;
    espnow_shared::now_send(dst, (uint8_t *)&p, sizeof(p));
    netActivity::markEspNow();
}
inline void goTo(int16_t azDeci, int16_t elDeci) { sendRaw(RCMD_GOTO, azDeci, elDeci); }
inline void park()  { sendRaw(RCMD_PARK, 0, 0); }
inline void stop()  { sendRaw(RCMD_STOP, 0, 0); }

inline void startPairing() {
    // v2.10: wifiBringUp() solo se l'ESP-NOW e' supportato (vedi nota in espnow_loop_rotor_init())
    if (espnow_shared::supported()) espnow_shared::wifiBringUp();
    espnow_loop_rotor_init();   // idempotente: se non era ancora inizializzato, lo fa ora
    uint8_t bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
    addPeer(bcast);
    pairing() = true;
    pairStart() = millis();
    pairLast() = 0;
}
inline void unpair() {
    paired() = false;
    memset(mac(), 0, 6);
    cfgDirty() = true;
}
inline void pairTick() {
    if (!pairing()) return;
    unsigned long now = millis();
    if (now - pairStart() > 10000) { pairing() = false; return; }
    if (now - pairLast() >= 500) {
        pairLast() = now;
        if (espnow_shared::supported()) esp_wifi_set_channel(espnow_shared::CHANNEL, WIFI_SECOND_CHAN_NONE);   // v2.10: idem, a vuoto su Tab5
        uint8_t bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
        addPeer(bcast);
        RotorCmd p = {};
        p.magic = ROTOR_MAGIC; p.type = RCMD_PAIR; p.proto = ROTOR_PROTO;
        p.seq = ++seq();
        espnow_shared::now_send(bcast, (uint8_t *)&p, sizeof(p));
    }
}
// Heartbeat: il rotore risponde SOLO quando riceve un comando (niente di spontaneo), quindi
// senza polling il link sembrerebbe "perso" dopo 3s anche se tutto va bene. Non manda nulla
// mentre un passaggio autonomo e' in corso (passActive), per lasciare il canale libero.
inline void heartbeatTick() {
    if (!paired() || passActive() || !screenActive()) return;
    unsigned long now = millis();
    if (now - heartbeatMs() >= 1500) {
        heartbeatMs() = now;
        sendRaw(RCMD_GET, 0, 0);
    }
}

} // namespace rotornow

namespace espnow_shared {
// Dispatcher unico per il callback ESP-NOW (un solo callback registrabile complessivamente):
// smista in base al primo byte (0xBC = Loop, 0xBD = Rotore) - IDENTICO a espNowDispatchRecv()
// del Cardputer.
inline void dispatchRecv(const esp_now_recv_info *info, const uint8_t *data, int len) {
    if (len < 1) return;
    netActivity::markEspNow();   // v0.83: per l'iconina "scambio dati" della barra di stato
    if (data[0] == LOOP_MAGIC)  { loopnow::onRecv(info, data, len);  return; }
    if (data[0] == ROTOR_MAGIC) { rotornow::onRecv(info, data, len); return; }
}
} // namespace espnow_shared

// Da chiamare ogni volta che si apre un pannello Loop/Rotore/Satelliti (oltre che una volta
// in setup(), se mai servisse): inizializza WiFi STA + ESP-NOW e registra il dispatcher LA
// PRIMA volta, poi (novità v0.82) riafferma comunque canale/modo WiFi ad ogni chiamata anche
// se gia' inizializzato - perche' tra una visita al pannello e la successiva il WiFi puo'
// essersi spostato su un'altra rete/canale (riconnessione di casa in background, vedi
// wifi_mgr.h) e altrimenti il collegamento ESP-NOW resterebbe silenziosamente rotto.
// Equivalente a loopEspNowInit() del Cardputer, con questa riaffermazione del canale in piu'.
inline bool espnow_loop_rotor_init() {
    // v2.10 (portato qui dal fork stabile - vedi claude/olr-suite-tab5-v2.10-fix-sdio-leak.md):
    // su Tab5 (ESP32-P4, OLR_ESPNOW_SUPPORTED==0) now_init() ritorna sempre ESP_FAIL, quindi
    // initedFlag() non diventa MAI true - il che significa che questa funzione, chiamata da
    // onEnter() di Loop/Rotore/Satelliti, prendeva SEMPRE il ramo "non ancora inizializzato" e
    // richiamava wifiBringUp() (una vera esp_wifi_set_channel() via SDIO verso il coprocessore
    // C6) ad OGNI ingresso pannello, per sempre - a vuoto, dato che l'ESP-NOW su P4 non
    // funzionera' comunque. Ripetuto abbastanza in fretta (questo fork e' piu' reattivo del fork
    // stabile proprio per il touch su task separato), esauriva il pool di memoria SDIO
    // ("HS_MP: mempool create failed"/"assert failed: sdio_mempool_create"). Ora: se l'ESP-NOW
    // non e' supportato, questa funzione non tocca proprio WiFi/SDIO. Sulle altre schede nessun
    // cambio di comportamento.
    if (!espnow_shared::supported()) return false;
    if (espnow_shared::initedFlag()) { espnow_shared::wifiBringUp(); return true; }
    espnow_shared::wifiBringUp();
    esp_err_t r = espnow_shared::now_init();
    espnow_shared::initErr() = (int)r;
    if (r != ESP_OK) return false;
    espnow_shared::now_register_recv_cb(espnow_shared::dispatchRecv);
    uint8_t bcast[6] = {0xFF,0xFF,0xFF,0xFF,0xFF,0xFF};
    espnow_shared::addPeer(bcast);
    if (loopnow::paired())  loopnow::addPeer(loopnow::mac());
    if (rotornow::paired()) rotornow::addPeer(rotornow::mac());
    espnow_shared::initedFlag() = true;
    return true;
}
