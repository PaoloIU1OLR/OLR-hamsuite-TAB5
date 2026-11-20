// panel_rotor.h - Rotore az/el (controllo manuale), PORTATO dalla OLR Suite Cardputer v2.8:
// protocollo e client ESP-NOW identici (vedi espnow_loop_rotor.h / RotorProto.h), qui solo
// l'interfaccia touch per il Tab5.
//
// *** Cosa fa questo pannello ***: pairing col rotore, invio di angoli SERVO (0-270 gradi,
// non azimut compass: il rotore e' "muto", vedi RotorProto.h) tramite pulsanti +/- e un VAI,
// PARK (centro 135/135) e STOP.
//
// *** Cosa NON fa (deliberatamente) ***: il calcolo automatico del passaggio satellitare
// (SGP4, TLE, centro-arco, "flip", invio con RCMD_PASS_LOAD) - cioe' il modulo "Satelliti" vero
// e proprio, che sul Cardputer e' ~2000 righe di astronomia/calibrazione. L'utente ha gia' un
// percorso alternativo e completo per quello, indipendente dal Tab5: l'app web satellitare che
// il rotore stesso serve su http://192.168.4.1/app (TLE, calcolo del passaggio, invio diretto
// a /api/passload - vedi ESPNOW_Rotore_HTTP.ino), utilizzabile da telefono mentre ci si collega
// al WiFi del rotore. Se in futuro si vuole anche dal Tab5, si puo' portare separatamente.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../espnow_loop_rotor.h"
#include <M5Unified.h>
#include <math.h>

class RotorPanel : public Panel {
public:
  const char *name() const override { return "Rotore az/el"; }

  // Vedi commento in panel_loop.h: idempotente, aggancia anche un pairing
  // gia' salvato su SD (v0.81) appena si apre questo pannello.
  void onEnter() override { espnow_loop_rotor_init(); rotornow::setScreenActive(true); }
  void onExit() override { rotornow::setScreenActive(false); }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Rotore az/el", 20, 20);

    bool linked = rotornow::isLinked();
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(linked ? Theme::COL_OK : (rotornow::isPaired() ? Theme::COL_WARN : Theme::COL_TEXT_DIM));
    canvas.drawString(linked ? "Collegato" : (rotornow::isPaired() ? "Agganciato (link assente)" : "Non agganciato"),
                       260, 24);

    cButtonX_ = canvas.width() - 220;
    canvas.fillRoundRect(cButtonX_, 16, 200, 44, 8, rotornow::pairing() ? Theme::COL_WARN : Theme::COL_ACCENT_DIM);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString(rotornow::pairing() ? "Ricerca..." : (rotornow::isPaired() ? "Scollega" : "Cerca ricevitore"),
                       cButtonX_ + 14, 28);

    // AZ / EL correnti (angolo SERVO 0-270, non azimut compass) + target che sto preparando
    int y = 100;
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("AZ servo " + String(rotornow::remoteAz() / 10.0, 1) + "\xB0", 20, y);
    canvas.drawString("EL servo " + String(rotornow::remoteEl() / 10.0, 1) + "\xB0", 400, y);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("stato attuale ricevuto dal rotore" +
                       String(rotornow::remoteParked() ? "   *** al centro/park ***" : "") +
                       String(rotornow::passActive() ? "   *** passaggio autonomo in corso (caricato da altra fonte) ***" : ""),
                       20, y + 40);

    // Target az/el che l'utente sta preparando (non ancora inviato finche' non tocca VAI)
    int y2 = y + 90;
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.drawString("Comando: AZ " + String(targetAzDeg_, 1) + "\xB0" + "   EL " + String(targetElDeg_, 1) + "\xB0", 20, y2);

    int rowY = y2 + 56;
    drawBtn(canvas, azMinusX_, rowY, 90, 56, "AZ -5");
    drawBtn(canvas, azPlusX_, rowY, 90, 56, "AZ +5");
    drawBtn(canvas, elMinusX_, rowY, 90, 56, "EL -5");
    drawBtn(canvas, elPlusX_, rowY, 90, 56, "EL +5");

    int rowY2 = rowY + 72;
    drawBtn(canvas, goX_, rowY2, 150, 56, "VAI");
    drawBtn(canvas, parkX_, rowY2, 150, 56, "PARK (135/135)");
    drawBtn(canvas, stopX_, rowY2, 110, 56, "STOP");

    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("Per il tracciamento satellitare automatico (calcolo passaggio, Doppler,",
                       20, rowY2 + 80);
    canvas.drawString("centro arco): usa l'app del rotore stesso, http://192.168.4.1/app dal telefono.",
                       20, rowY2 + 102);

    // --- Calibrazione meccanica (novità v0.84): trim fisso bussola/zero
    // elevazione, persistito su SD (rotornow::trimDeciDeg()/elTrimDeciDeg(),
    // portati dalla Cardputer in v0.60/v0.70) - prima modificabile solo da
    // codice, qui ora un'UI diretta con tasti +/- (passo 1.0°, stesso passo
    // che la Cardputer usa per elTrimDeciDeg con i tasti ','/'/'). ADATTATO,
    // non portato pari pari: sulla Cardputer il trim AZ si aggiusta invece
    // con un meccanismo di "nudge" durante la calibrazione di un passaggio
    // (si accumula e si conferma solo a fine calibrazione) - qui, non
    // essendoci ancora un flusso di calibrazione touch dedicato sul Tab5,
    // si è scelto un tasto diretto e persistito subito, come già per
    // l'elevazione sulla Cardputer. L'inversione azimut ha già un tasto suo
    // nel pannello Satelliti.
    int ty = rowY2 + 136;
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.drawString("Calibrazione: trim AZ " + String(rotornow::trimDeciDeg() / 10.0, 1) + "\xB0" +
                       "   trim EL " + String(rotornow::elTrimDeciDeg() / 10.0, 1) + "\xB0", 20, ty);

    int trimRowY = ty + 44;
    drawBtn(canvas, trimAzMinusX_, trimRowY, 110, 56, "Trim AZ -1.0");
    drawBtn(canvas, trimAzPlusX_, trimRowY, 110, 56, "Trim AZ +1.0");
    drawBtn(canvas, trimElMinusX_, trimRowY, 110, 56, "Trim EL -1.0");
    drawBtn(canvas, trimElPlusX_, trimRowY, 110, 56, "Trim EL +1.0");
  }

  void onTouch(int x, int y) override {
    if (hit(x, y, cButtonX_, 16, 200, 44)) {
      if (rotornow::isPaired()) rotornow::unpair(); else rotornow::startPairing();
      return;
    }
    int rowY = 100 + 90 + 56;
    if (hit(x, y, azMinusX_, rowY, 90, 56)) { targetAzDeg_ = clampDeg(targetAzDeg_ - 5); return; }
    if (hit(x, y, azPlusX_, rowY, 90, 56))  { targetAzDeg_ = clampDeg(targetAzDeg_ + 5); return; }
    if (hit(x, y, elMinusX_, rowY, 90, 56)) { targetElDeg_ = clampDeg(targetElDeg_ - 5); return; }
    if (hit(x, y, elPlusX_, rowY, 90, 56))  { targetElDeg_ = clampDeg(targetElDeg_ + 5); return; }

    int rowY2 = rowY + 72;
    if (hit(x, y, goX_, rowY2, 150, 56)) {
      rotornow::goTo((int16_t)lround(targetAzDeg_ * 10), (int16_t)lround(targetElDeg_ * 10));
      return;
    }
    if (hit(x, y, parkX_, rowY2, 150, 56)) {
      rotornow::park();
      targetAzDeg_ = targetElDeg_ = 135.0;
      return;
    }
    if (hit(x, y, stopX_, rowY2, 110, 56)) { rotornow::stop(); return; }

    int trimRowY = rowY2 + 136 + 44;
    if (hit(x, y, trimAzMinusX_, trimRowY, 110, 56)) { rotornow::trimDeciDeg() -= 10; rotornow::cfgDirty() = true; return; }
    if (hit(x, y, trimAzPlusX_, trimRowY, 110, 56))  { rotornow::trimDeciDeg() += 10; rotornow::cfgDirty() = true; return; }
    if (hit(x, y, trimElMinusX_, trimRowY, 110, 56)) { rotornow::elTrimDeciDeg() -= 10; rotornow::cfgDirty() = true; return; }
    if (hit(x, y, trimElPlusX_, trimRowY, 110, 56))  { rotornow::elTrimDeciDeg() += 10; rotornow::cfgDirty() = true; return; }
  }

  // Richiamato dal main loop del .ino: tiene vivo il pairing/heartbeat.
  void tick() {
    rotornow::pairTick();
    rotornow::heartbeatTick();
  }

private:
  int cButtonX_ = 0;
  double targetAzDeg_ = 135.0, targetElDeg_ = 135.0;
  int azMinusX_ = 20, azPlusX_ = 120, elMinusX_ = 230, elPlusX_ = 330;
  int goX_ = 20, parkX_ = 190, stopX_ = 360;
  int trimAzMinusX_ = 20, trimAzPlusX_ = 140, trimElMinusX_ = 260, trimElPlusX_ = 380;

  static double clampDeg(double d) { return d < 0 ? 0 : (d > 270 ? 270 : d); }

  void drawBtn(M5Canvas &canvas, int x, int y, int w, int h, const String &label) {
    canvas.fillRoundRect(x, y, w, h, 8, Theme::COL_ACCENT_DIM);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(label, x + 10, y + 16);
  }
  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x <= bx + bw && y >= by && y <= by + bh;
  }
};
