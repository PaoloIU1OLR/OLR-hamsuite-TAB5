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
      if (len >= 8 && (f[2] == 0x03 || f[2] == 0x05)) { // risposta/eco frequenza
        freqHz_ = bcdToHz(&f[3]);
        gotAnyFrame_ = true;
      } else if (len >= 3) {
        gotAnyFrame_ = true;
      }
    }
  }

  bool isConnected() const override { return icom705::ready(); }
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
};
