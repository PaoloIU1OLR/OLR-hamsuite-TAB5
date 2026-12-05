// audio_route.h - v2.39 (05/12/2026): con le cuffie inserite l'altoparlante si spegne.
//
// Sul Tab5 il codec ES8388 manda l'audio sia all'uscita cuffie sia all'amplificatore
// dell'altoparlante (NS4150B), e M5Unified accende sempre l'amplificatore: con le cuffie
// inserite si sentiva il suono anche dall'altoparlante (segnalato dall'utente).
//
// Hardware (documentazione M5Stack Tab5): espansore I2C PI4IOE5V6408 all'indirizzo 0x43,
//  - E1.P1 = SPK_EN (abilitazione amplificatore, uscita)
//  - E1.P7 = HP_DET (rilevamento cuffie, ingresso; alto = cuffie inserite)
// Registri PI4IOE5V6408: 0x03 direzione (1 = uscita), 0x05 stato uscite, 0x0F stato ingressi.
//
// Ogni ~200 ms dal loop(): se le cuffie sono inserite si tiene spento SPK_EN (anche dopo
// un M5.Speaker.begin(), che lo riaccende); quando si tolgono si riaccende, ma solo se
// l'altoparlante e' in uso (M5.Speaker.isEnabled()), come farebbe M5Unified.
#pragma once
#include <M5Unified.h>

namespace AudioRoute {

static constexpr uint8_t kIoExp = 0x43;
static constexpr uint8_t kRegDir = 0x03, kRegOut = 0x05, kRegIn = 0x0F;
static constexpr uint8_t kSpkEn = 0x02;   // P1
static constexpr uint8_t kHpDet = 0x80;   // P7
static constexpr uint32_t kFreq = 400000;

static bool s_hp = false;          // cuffie inserite (ultimo stato letto)
static bool s_inited = false;
static uint32_t s_lastMs = 0;
static uint8_t s_stable = 0;       // letture uguali consecutive (anti-rimbalzo del jack)
static bool s_pending = false;

inline bool headphones() { return s_hp; }

inline void poll() {
  uint32_t now = millis();
  if (now - s_lastMs < 200) return;
  s_lastMs = now;
  if (!s_inited) {
    // HP_DET deve essere un ingresso (lo e' gia' dal reset dell'espansore; per sicurezza)
    uint8_t dir = M5.In_I2C.readRegister8(kIoExp, kRegDir, kFreq);
    if (dir & kHpDet) M5.In_I2C.writeRegister8(kIoExp, kRegDir, dir & ~kHpDet, kFreq);
    s_inited = true;
  }
  bool hp = (M5.In_I2C.readRegister8(kIoExp, kRegIn, kFreq) & kHpDet) != 0;
  if (hp != s_pending) { s_pending = hp; s_stable = 0; return; }
  if (s_stable < 2) { s_stable++; if (s_stable < 2) return; }   // ~400 ms stabile
  bool changed = (hp != s_hp);
  s_hp = hp;
  uint8_t out = M5.In_I2C.readRegister8(kIoExp, kRegOut, kFreq);
  if (s_hp) {
    if (out & kSpkEn) M5.In_I2C.bitOff(kIoExp, kRegOut, kSpkEn, kFreq);
  } else if (changed && M5.Speaker.isEnabled() && !(out & kSpkEn)) {
    M5.In_I2C.bitOn(kIoExp, kRegOut, kSpkEn, kFreq);
  }
}

} // namespace AudioRoute
