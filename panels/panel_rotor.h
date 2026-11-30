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
//
// v1.37: RIDISEGNATO a card (ui_widgets.h), su richiesta esplicita dell'utente (21/11/2026) -
// proprio a somiglianza grafica di quella stessa web app citata sopra (stessa palette scura,
// badge "pill" di stato, bottoni colorati per funzione). Stesso layout logico di prima (header
// stato+pairing, AZ/EL correnti, comando target, calibrazione), solo il disegno e' cambiato:
// nessuna logica ESP-NOW toccata. Tutto in un'unica schermata, nessuno scrolling.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../ui_widgets.h"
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
    layout(canvas.width(), canvas.height());
    canvas.fillScreen(Theme::COL_BG);

    bool linked = rotornow::isLinked();
    bool paired = rotornow::isPaired();
    bool searching = rotornow::pairing();

    // --- Header: titolo + pill di stato + pulsante pairing ---
    UI::card(canvas, hdr_);
    canvas.setTextColor(Theme::COL_ACCENT2); // v1.79: titolo in accento arancio (stile "Smart Desk Display")
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Rotore az/el", hdr_.x + 16, hdr_.y + 16);
    // v1.91: su Tab5 (ESP32-P4) ESP-NOW non e' disponibile (vedi nota in espnow_loop_rotor.h) -
    // segnalarlo subito invece di lasciar girare "Ricerca..." per 10s senza spiegazione.
    if (!espnow_shared::supported()) {
      UI::pill(canvas, hdr_.x + 280, hdr_.y + 16, "ESP-NOW non disp. su Tab5", UI::Pill::WARN);
      UI::button(canvas, pairBtn_, "Non disponibile", UI::Btn::SECONDARY);
    } else {
      UI::Pill st = linked ? UI::Pill::OK : (paired ? UI::Pill::WARN : UI::Pill::NEUTRAL);
      String stTxt = linked ? "Collegato" : (paired ? "Agganciato (link assente)" : "Non agganciato");
      UI::pill(canvas, hdr_.x + 280, hdr_.y + 16, stTxt, st);
      UI::button(canvas, pairBtn_,
                 searching ? "Ricerca..." : (paired ? "Scollega" : "Cerca ricevitore"),
                 searching ? UI::Btn::WARN : UI::Btn::PRIMARY);
    }

    // --- Card Stato (AZ/EL ricevuti dal rotore) ---
    int cy = UI::card(canvas, stCard_, "Stato attuale (angolo SERVO)");
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(2.0f);
    canvas.drawString("AZ " + String(rotornow::remoteAz() / 10.0, 1), stCard_.x + 16, cy);
    canvas.drawString("EL " + String(rotornow::remoteEl() / 10.0, 1), stCard_.x + 16, cy + 48);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    int py = cy + 100;
    if (rotornow::remoteParked()) {
      UI::pill(canvas, stCard_.x + 16, py, "AL CENTRO / PARK", UI::Pill::OK);
    } else if (rotornow::passActive()) {
      UI::pill(canvas, stCard_.x + 16, py, "PASSAGGIO AUTONOMO IN CORSO", UI::Pill::WARN);
    } else {
      canvas.drawString("stato ricevuto dal rotore", stCard_.x + 16, py + 8);
    }

    // --- Card Comando (target che si sta preparando + +/-5 + VAI/PARK/STOP) ---
    cy = UI::card(canvas, cmdCard_, "Comando manuale");
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString("AZ " + String(targetAzDeg_, 1) + "   EL " + String(targetElDeg_, 1),
                       cmdCard_.x + 16, cy + 6);
    UI::button(canvas, azMinus_, "AZ -5");
    UI::button(canvas, azPlus_,  "AZ +5");
    UI::button(canvas, elMinus_, "EL -5");
    UI::button(canvas, elPlus_,  "EL +5");
    UI::button(canvas, goBtn_,   "VAI", UI::Btn::PRIMARY);
    UI::button(canvas, parkBtn_, "PARK (135/135)", UI::Btn::SECONDARY);
    UI::button(canvas, stopBtn_, "STOP", UI::Btn::DANGER);

    // --- Card Calibrazione meccanica (v0.84, qui solo ridisegnata) ---
    cy = UI::card(canvas, calCard_, "Calibrazione meccanica");
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("trim AZ " + String(rotornow::trimDeciDeg() / 10.0, 1) +
                       "   trim EL " + String(rotornow::elTrimDeciDeg() / 10.0, 1),
                       calCard_.x + 16, cy);
    UI::button(canvas, trimAzMinus_, "AZ -1.0", UI::Btn::SECONDARY);
    UI::button(canvas, trimAzPlus_,  "AZ +1.0", UI::Btn::SECONDARY);
    UI::button(canvas, trimElMinus_, "EL -1.0", UI::Btn::SECONDARY);
    UI::button(canvas, trimElPlus_,  "EL +1.0", UI::Btn::SECONDARY);

    // --- Nota sull'app web del rotore per il tracciamento satellitare vero ---
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Per il tracciamento satellitare automatico (calcolo passaggio, Doppler, centro arco):",
                       noteCard_.x, noteCard_.y);
    canvas.drawString("usa l'app del rotore stesso, http://192.168.4.1/app dal telefono.",
                       noteCard_.x, noteCard_.y + 22);
  }

  void onTouch(int x, int y) override {
    layout(lastW_, lastH_);
    if (UI::hit(x, y, pairBtn_)) {
      if (!espnow_shared::supported()) return;   // v1.91: ESP-NOW non disponibile su Tab5
      if (rotornow::isPaired()) rotornow::unpair(); else rotornow::startPairing();
      return;
    }
    if (UI::hit(x, y, azMinus_)) { targetAzDeg_ = clampDeg(targetAzDeg_ - 5); return; }
    if (UI::hit(x, y, azPlus_))  { targetAzDeg_ = clampDeg(targetAzDeg_ + 5); return; }
    if (UI::hit(x, y, elMinus_)) { targetElDeg_ = clampDeg(targetElDeg_ - 5); return; }
    if (UI::hit(x, y, elPlus_))  { targetElDeg_ = clampDeg(targetElDeg_ + 5); return; }

    if (UI::hit(x, y, goBtn_)) {
      rotornow::goTo((int16_t)lround(targetAzDeg_ * 10), (int16_t)lround(targetElDeg_ * 10));
      return;
    }
    if (UI::hit(x, y, parkBtn_)) {
      rotornow::park();
      targetAzDeg_ = targetElDeg_ = 135.0;
      return;
    }
    if (UI::hit(x, y, stopBtn_)) { rotornow::stop(); return; }

    if (UI::hit(x, y, trimAzMinus_)) { rotornow::trimDeciDeg() -= 10; rotornow::cfgDirty() = true; return; }
    if (UI::hit(x, y, trimAzPlus_))  { rotornow::trimDeciDeg() += 10; rotornow::cfgDirty() = true; return; }
    if (UI::hit(x, y, trimElMinus_)) { rotornow::elTrimDeciDeg() -= 10; rotornow::cfgDirty() = true; return; }
    if (UI::hit(x, y, trimElPlus_))  { rotornow::elTrimDeciDeg() += 10; rotornow::cfgDirty() = true; return; }
  }

  // Richiamato dal main loop del .ino: tiene vivo il pairing/heartbeat.
  void tick() {
    rotornow::pairTick();
    rotornow::heartbeatTick();
  }

private:
  using Rect = UI::Rect;
  int lastW_ = 0, lastH_ = 0;
  double targetAzDeg_ = 135.0, targetElDeg_ = 135.0;

  Rect hdr_, pairBtn_, stCard_, cmdCard_, calCard_, noteCard_;
  Rect azMinus_, azPlus_, elMinus_, elPlus_, goBtn_, parkBtn_, stopBtn_;
  Rect trimAzMinus_, trimAzPlus_, trimElMinus_, trimElPlus_;

  static double clampDeg(double d) { return d < 0 ? 0 : (d > 270 ? 270 : d); }

  // Vedi commento gemello in panel_loop.h::layout() - stesso schema: un solo
  // punto che calcola i rettangoli, usato sia da draw() che da onTouch().
  // Sotto una certa larghezza (doppio pannello) le due card di riga 1 vanno
  // in colonna invece che affiancate.
  void layout(int w, int h) {
    if (w <= 0 || h <= 0) return;
    lastW_ = w; lastH_ = h;
    const int M = 16;

    hdr_ = {M, M, w - 2 * M, 64};
    pairBtn_ = {hdr_.x + hdr_.w - 216, hdr_.y + 12, 200, 40};

    int row1Y = hdr_.y + hdr_.h + M;
    bool sideBySide = (w - 2 * M) >= 760;
    int cardH = sideBySide ? 180 : 170;
    int row1TotalH;

    if (sideBySide) {
      int stW  = (w - 2 * M - M) * 40 / 100;
      int cmdW = (w - 2 * M - M) - stW;
      stCard_  = {M, row1Y, stW, cardH};
      cmdCard_ = {M + stW + M, row1Y, cmdW, cardH};
      row1TotalH = cardH;
    } else {
      stCard_  = {M, row1Y, w - 2 * M, cardH};
      cmdCard_ = {M, row1Y + cardH + M, w - 2 * M, cardH};
      row1TotalH = 2 * cardH + M;
    }

    // Bottoni dentro la card Comando: AZ-5/AZ+5/EL-5/EL+5 su una riga,
    // VAI/PARK/STOP sulla riga sotto.
    int bw1 = (cmdCard_.w - 2 * 16 - 3 * 12) / 4; if (bw1 < 80) bw1 = 80;
    int by1 = cmdCard_.y + 56;
    int bx = cmdCard_.x + 16;
    azMinus_ = {bx, by1, bw1, 56};
    azPlus_  = {bx + 1 * (bw1 + 12), by1, bw1, 56};
    elMinus_ = {bx + 2 * (bw1 + 12), by1, bw1, 56};
    elPlus_  = {bx + 3 * (bw1 + 12), by1, bw1, 56};

    int by2 = by1 + 56 + 12;
    int goW = 150, parkW = 190, stopW = 110;
    goBtn_   = {bx, by2, goW, 56};
    parkBtn_ = {bx + goW + 12, by2, parkW, 56};
    stopBtn_ = {bx + goW + 12 + parkW + 12, by2, stopW, 56};

    int row2Y = row1Y + row1TotalH + M;
    calCard_ = {M, row2Y, w - 2 * M, 150};

    int tby = calCard_.y + 56;
    int tbw = (calCard_.w - 2 * 16 - 3 * 12) / 4; if (tbw < 100) tbw = 100;
    int tbx = calCard_.x + 16;
    trimAzMinus_ = {tbx, tby, tbw, 56};
    trimAzPlus_  = {tbx + 1 * (tbw + 12), tby, tbw, 56};
    trimElMinus_ = {tbx + 2 * (tbw + 12), tby, tbw, 56};
    trimElPlus_  = {tbx + 3 * (tbw + 12), tby, tbw, 56};

    noteCard_ = {M, row2Y + 150 + M, w - 2 * M, h - (row2Y + 150 + M) - M};
  }
};
