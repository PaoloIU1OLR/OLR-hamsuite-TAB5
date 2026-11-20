// radio_icom705_link.h - adatta il motore icom705 (radio_icom705.h, portato
// dalla OLR Suite Cardputer) all'interfaccia comune RadioLink, cosi' i
// pannelli (Cluster, poi Log/Rotore) continuano a parlare solo con
// RadioLink senza sapere se sotto c'e' WiFi o USB.
//
// icom705:: e' un modulo "globale" (un solo collegamento alla volta, come
// sul Cardputer): questa classe e' pensata per essere istanziata una sola
// volta in OLR_Suite_Tab5.ino.
//
// L'indirizzo CI-V del 705 (0xA4 di default) e il nostro indirizzo
// controller (0xE0, "PC/software di terze parti") non fanno parte del
// trasporto icom705:: - li aggiungiamo qui per costruire/leggere i frame
// CI-V completi (FE FE <to> <from> <cmd> ... FD), esattamente come fa
// l'app Cardputer nel proprio .ino.
#pragma once
#include "radio_link.h"
#include "radio_icom705.h"

class Icom705Link : public RadioLink {
public:
  // cfg va già riempita con mode/ssid/wpass/ip/user/pass/audio prima di
  // chiamare begin() (vedi Config in radio_icom705.h).
  Icom705Link(uint8_t civAddr = 0xA4, uint8_t myAddr = 0xE0)
    : civAddr_(civAddr), myAddr_(myAddr) {}

  void setConfig(const icom705::Config &cfg) { cfg_ = cfg; }
  void setCivAddr(uint8_t a) { civAddr_ = a; }

  bool begin() override {
    if (icom705::busy()) return true; // già in corso/collegato
    return icom705::start(cfg_);
  }

  void disconnect() { icom705::stop(); }
  bool busy() const { return icom705::busy(); }
  int state() const { return icom705::g_state; }
  int lastError() const { return icom705::g_err; }
  const char *stateText() const { return icom705::stateText(icom705::g_state); }
  const char *errorText() const { return icom705::errText(icom705::g_err); }
  const char *transportName() const override {
    return cfg_.mode == icom705::MODE_USB ? "USB" : "WiFi";
  }

  void update() override {
    uint8_t f[icom705::CIV_MAX], len;
    while (icom705::recvCiv(f, len)) {
      // Frame completo: f[0]=FE f[1]=FE f[2]=to f[3]=from f[4]=cmd f[5..]=dati.
      // *** Bug trovato e corretto qui (v1.06): la versione precedente
      // controllava f[2] (l'indirizzo "to", sempre myAddr_=0xE0) invece di
      // f[4] (il comando vero) - frequencyHz() non si aggiornava mai da
      // una risposta/eco 0x03/0x05. Scoperto rileggendo questo file per
      // aggiungere i comandi scope qui sotto, corretto perche' a costo e
      // rischio zero (nessun'altra logica dipende dal valore vecchio). ***
      if (len >= 9 && (f[4] == 0x03 || f[4] == 0x05)) { // risposta/eco frequenza
        freqHz_ = bcdToHz(&f[5]);
        gotAnyFrame_ = true;
      } else if (len >= 3) {
        gotAnyFrame_ = true;
      }
    }
  }

  bool isConnected() const override { return icom705::ready(); }

  // true se la radio sta usando il WiFi per conto proprio (modo AP del
  // 705: la rete e' la radio stessa, non quella di casa) - usato da
  // WifiMgr (v0.82) per non interferire mentre questa connessione e'
  // attiva o in corso. Va chiamato dalla stessa unita' di compilazione
  // dove vive l'oggetto radioLink (es. OLR_Suite_Tab5.ino): vedi nota in
  // wifi_mgr.h sul perche' WifiMgr non puo' controllarlo da solo.
  bool usesOwnWifiNetwork() const override { return icom705::wifiActive() && icom705::mode() == icom705::MODE_AP; }
  bool recentActivity() const override { return icom705::recentActivity(); }
  double frequencyHz() const override { return freqHz_; }

  bool setFrequencyHz(double hz) override {
    if (!icom705::ready()) return false;
    uint8_t bcd[5];
    hzToBcd(hz, bcd);
    uint8_t frame[11] = {
      0xFE, 0xFE, civAddr_, myAddr_, 0x05,
      bcd[0], bcd[1], bcd[2], bcd[3], bcd[4], 0xFD
    };
    return icom705::sendCiv(frame, sizeof(frame));
  }

  // Richiede alla radio la frequenza attuale (comando CI-V 0x03); la
  // risposta arriva nel prossimo update() e aggiorna frequencyHz().
  bool requestFrequency() {
    if (!icom705::ready()) return false;
    uint8_t frame[6] = {0xFE, 0xFE, civAddr_, myAddr_, 0x03, 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }

  // ---- Comandi aggiunti in v0.70 per il tracking Doppler dei satelliti
  // (sat_doppler.h): split RX/TX su due VFO separati, scambio A/B (serve
  // solo per impostare i toni sul VFO non selezionato - il 705 non ha un
  // sotto-comando apposito per quello), toni subaudio. setFrequencyHz()
  // sopra resta per l'uso "semplice" (Cluster: "Vai in QRG", un solo VFO).

  // Scrive la frequenza sul VFO selezionato (selected=true, in ricezione)
  // o sull'altro (selected=false, in trasmissione se lo split e' acceso),
  // SENZA cambiare quale VFO e' "in ascolto" - comando CI-V 0x25.
  bool setFrequencyHzVfo(bool selected, double hz) {
    if (!icom705::ready()) return false;
    uint8_t bcd[5]; hzToBcd(hz, bcd);
    uint8_t frame[12] = {
      0xFE, 0xFE, civAddr_, myAddr_, 0x25, (uint8_t)(selected ? 0x00 : 0x01),
      bcd[0], bcd[1], bcd[2], bcd[3], bcd[4], 0xFD
    };
    return icom705::sendCiv(frame, sizeof(frame));
  }
  // mode/data/fil come nei comandi CI-V 0x01/0x26 del 705 (es. mode 0x05 =
  // FM, 0x03 = CW, 0x00 = LSB, 0x01 = USB; data=0 normale; fil=1..3).
  bool setModeVfo(bool selected, uint8_t mode, uint8_t data, uint8_t fil) {
    if (!icom705::ready()) return false;
    uint8_t frame[10] = {0xFE, 0xFE, civAddr_, myAddr_, 0x26,
                          (uint8_t)(selected ? 0x00 : 0x01), mode, data, fil, 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }
  // v: 0x00 simplex, 0x01 split acceso, 0x10 "niente DUP-/DUP+" (comando
  // CI-V 0x0F) - stessa sequenza della Cardputer per spegnere il
  // repeater-shift prima di impostare lo split per il satellite.
  bool setSplitMode(uint8_t v) {
    if (!icom705::ready()) return false;
    uint8_t frame[7] = {0xFE, 0xFE, civAddr_, myAddr_, 0x0F, v, 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }
  // Scambia VFO A/B (CI-V 0x07 0xB0).
  bool swapVfoAB() {
    if (!icom705::ready()) return false;
    uint8_t frame[7] = {0xFE, 0xFE, civAddr_, myAddr_, 0x07, 0xB0, 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }
  // Tono subaudio (repeater tone, tsql=false) o tone squelch (tsql=true)
  // acceso/spento - CI-V 0x16, sotto-comando 0x42/0x43.
  bool setToneOnOff(bool tsql, bool on) {
    if (!icom705::ready()) return false;
    uint8_t frame[8] = {0xFE, 0xFE, civAddr_, myAddr_, 0x16,
                         (uint8_t)(tsql ? 0x43 : 0x42), (uint8_t)(on ? 1 : 0), 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }
  // Frequenza del tono, in decimi di Hz (670 = 67.0 Hz) - CI-V 0x1B.
  bool setToneFreq(bool tsql, uint16_t toneDeciHz) {
    if (!icom705::ready()) return false;
    uint8_t bcd[2]; toneToBcd(toneDeciHz, bcd);
    uint8_t frame[9] = {0xFE, 0xFE, civAddr_, myAddr_, 0x1B,
                         (uint8_t)(tsql ? 0x01 : 0x00), bcd[0], bcd[1], 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }

  // ---- Scope/waterfall (CI-V 27 xx), novita' v1.06 - vedi radio_icom705.h
  // (blocco "SCOPE / WATERFALL" in handleScopeFrame()) per il parsing, le
  // fonti citate (CI-V Reference Guide IC-705) e i limiti/ipotesi non
  // confermati (*** DA VERIFICARE ***). setScopeOn() accende SIA lo scope
  // (27 10) SIA l'uscita dati (27 11): senza entrambi la radio non manda
  // "27 00" per niente, secondo il manuale.
  bool setScopeOn(bool on) {
    if (!icom705::ready()) return false;
    uint8_t f1[8] = {0xFE, 0xFE, civAddr_, myAddr_, 0x27, 0x10, (uint8_t)(on ? 1 : 0), 0xFD};
    bool ok1 = icom705::sendCiv(f1, sizeof(f1));
    uint8_t f2[8] = {0xFE, 0xFE, civAddr_, myAddr_, 0x27, 0x11, (uint8_t)(on ? 1 : 0), 0xFD};
    bool ok2 = icom705::sendCiv(f2, sizeof(f2));
    return ok1 && ok2;
  }
  // Numero di sequenza: cambia ad ogni sweep completo ricevuto, per capire
  // se c'e' qualcosa di nuovo da ridisegnare senza doverlo controllare byte
  // per byte.
  uint32_t scopeSeq() const { return icom705::scopeSeq(); }
  // Copia i byte della forma d'onda correnti in out (fino a maxLen); torna
  // quanti byte ha effettivamente copiato.
  int scopeData(uint8_t *out, int maxLen) const { return icom705::scopeData(out, maxLen); }
  uint8_t scopeMode() const { return icom705::scopeMode(); }           // 0 Center/1 Fixed/2 Scroll-C/3 Scroll-F
  double scopeCenterOrLoHz() const { return icom705::scopeF1Hz(); }   // Center: centro; altrimenti: bordo inf.
  double scopeSpanOrHiHz() const { return icom705::scopeF2Hz(); }     // Center: span;   altrimenti: bordo sup.
  bool scopeOutOfRange() const { return icom705::scopeOutOfRange(); }

private:
  icom705::Config cfg_ = {};
  uint8_t civAddr_, myAddr_;
  bool gotAnyFrame_ = false;
  double freqHz_ = 0;

  static void hzToBcd(double hz, uint8_t *bcd) {
    uint32_t v = (uint32_t) (hz + 0.5);
    for (int i = 0; i < 5; i++) {
      bcd[i] = (uint8_t) (((v % 100) / 10) << 4 | (v % 10));
      v /= 100;
    }
  }

  static double bcdToHz(const uint8_t *bcd) {
    uint32_t v = 0, mul = 1;
    for (int i = 0; i < 5; i++) {
      uint32_t d = (uint32_t) ((bcd[i] >> 4) * 10 + (bcd[i] & 0x0F));
      v += d * mul;
      mul *= 100;
    }
    return (double) v;
  }

  // 4 cifre BCD su 2 byte, cifra piu' significativa nel nibble alto del
  // primo byte (es. 670 decimi di Hz = 67.0 Hz -> 0x06, 0x70).
  static void toneToBcd(uint16_t deciHz, uint8_t *bcd) {
    uint32_t v = deciHz;
    bcd[0] = (uint8_t)(((v / 1000) % 10) << 4 | ((v / 100) % 10));
    bcd[1] = (uint8_t)(((v / 10) % 10) << 4 | (v % 10));
  }
};
