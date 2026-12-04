// panel_rotor.h - Rotore az/el (controllo manuale), per il Tab5.
//
// *** Cosa fa questo pannello ***: si aggancia alla rete WiFi AP del rotore e invia angoli
// SERVO (0-270 gradi, non azimut compass: il rotore e' "muto", vedi RotorProto.h) tramite
// pulsanti +/- e un VAI, PARK (centro 135/135) e STOP, parlando con la stessa API HTTP che il
// rotore gia' serve al telefono (vedi http_loop_rotor.h / ESPNOW_Rotore_HTTP.ino).
//
// *** Cosa NON fa (deliberatamente) ***: il calcolo automatico del passaggio satellitare
// (SGP4, TLE, centro-arco, "flip", invio con /api/passload) - cioe' il modulo "Satelliti" vero
// e proprio, che sul Cardputer e' ~2000 righe di astronomia/calibrazione. L'utente ha gia' un
// percorso alternativo e completo per quello, indipendente dal Tab5: l'app web satellitare che
// il rotore stesso serve su http://192.168.4.1/app (TLE, calcolo del passaggio, invio diretto
// a /api/passload), utilizzabile da telefono mentre ci si collega al WiFi del rotore. Se in
// futuro si vuole anche dal Tab5, si puo' portare separatamente (riuserebbe lo stesso aggancio
// WiFi di questo pannello, solo con sat_core.h/sgp4lite.h al posto dei pulsanti manuali).
//
// v2.09: trasporto passato da ESP-NOW (muto su questo hardware, vedi espnow_loop_rotor.h) a
// HTTP su WiFi STA: il Tab5 si aggancia alla rete AP "OLR_Rotor" del rotore invece che restare
// sulla rete di casa - come gia' fa il telefono. Mentre e' agganciato, Cluster/POTA/IC-705-WiFi
// restano fermi (un solo WiFi alla volta sul Tab5): la stessa limitazione che l'utente ha gia'
// accettato usando il telefono al posto del Cardputer per questi due moduli. Il rotore fa park
// di sicurezza se non riceve comandi per 10s (ROTOR_TIMEOUT_MS lato firmware): rotorhttp::poll()
// manda un /api/ping periodico mentre il pannello resta a schermo per evitarlo.
//
// v1.37: RIDISEGNATO a card (ui_widgets.h), su richiesta esplicita dell'utente (21/11/2026) -
// proprio a somiglianza grafica di quella stessa web app citata sopra (stessa palette scura,
// badge "pill" di stato, bottoni colorati per funzione). Stesso layout logico di prima (header
// stato+pairing, AZ/EL correnti, comando target, calibrazione), solo il disegno e' cambiato:
// nessuna logica ESP-NOW toccata. Tutto in un'unica schermata, nessuno scrolling.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../ui_widgets.h"
#include "../http_loop_rotor.h"
#include <M5Unified.h>
#include <math.h>

class RotorPanel : public Panel {
public:
  const char *name() const override { return T("Rotore az/el", "Az/El Rotator"); }

  explicit RotorPanel(OlrConfig &cfg) : cfg_(cfg) {}

  void onEnter() override { rotorhttp::setScreenActive(true); }
  // Disconnette anche dalla rete AP del rotore: appena si esce dal pannello il WiFi torna
  // libero per Cluster/POTA/IC-705 (vedi radioUsesOwnWifi in OLR_Suite_Tab5_RTOS.ino). Il
  // rotore stesso fa comunque park di sicurezza entro 10s dall'ultimo comando se non lo si
  // mette in PARK prima di uscire (vedi ROTOR_TIMEOUT_MS lato firmware).
  void onExit() override { rotorhttp::setScreenActive(false); rotorhttp::disconnect(); }

  void draw(M5Canvas &canvas) override {
    layout(canvas.width(), canvas.height());
    canvas.fillScreen(Theme::COL_BG);

    bool linked = rotorhttp::isLinked();
    bool connected = rotorhttp::isConnected();
    bool connecting = rotorhttp::isConnecting();
    bool error = rotorhttp::hadError();

    // --- Header: titolo + pill di stato + pulsante connetti/disconnetti ---
    UI::card(canvas, hdr_);
    canvas.setTextColor(Theme::COL_ACCENT2); // v1.79: titolo in accento arancio (stile "Smart Desk Display")
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString(T("Rotore az/el", "Az/El Rotator"), hdr_.x + 16, hdr_.y + 16);
    UI::Pill st = linked ? UI::Pill::OK : (connected ? UI::Pill::WARN : (error ? UI::Pill::WARN : UI::Pill::NEUTRAL));
    String stTxt = linked ? T("Collegato", "Linked") : (connecting ? T("Aggancio rete...", "Joining network...") :
                   (connected ? T("Agganciato (risposta assente)", "Joined (no reply)") : (error ? T("Errore: ", "Error: ") + rotorhttp::lastError() : T("Non agganciato", "Not joined"))));
    UI::pill(canvas, hdrTwoRows_ ? hdr_.x + 16 : hdr_.x + 280, hdr_.y + (hdrTwoRows_ ? 64 : 16), stTxt, st);
    UI::button(canvas, pairBtn_,
               connecting ? T("Aggancio...", "Joining...") : ((connected || error) ? T("Disconnetti", "Disconnect") : T("Connetti al rotore", "Connect to rotator")),
               connecting ? UI::Btn::WARN : UI::Btn::PRIMARY);

    // --- Card Stato (AZ/EL ricevuti dal rotore) ---
    int cy = UI::card(canvas, stCard_, T("Stato attuale (angolo SERVO)", "Current state (SERVO angle)"));
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(2.0f);
    canvas.drawString("AZ " + String(rotorhttp::remoteAz() / 10.0, 1), stCard_.x + 16, cy);
    canvas.drawString("EL " + String(rotorhttp::remoteEl() / 10.0, 1), stCard_.x + 16, cy + 48);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    int py = cy + 100;
    if (rotorhttp::remoteParked()) {
      UI::pill(canvas, stCard_.x + 16, py, T("AL CENTRO / PARK", "CENTERED / PARK"), UI::Pill::OK);
    } else if (rotorhttp::passActive()) {
      UI::pill(canvas, stCard_.x + 16, py, T("PASSAGGIO AUTONOMO IN CORSO", "AUTONOMOUS PASS IN PROGRESS"), UI::Pill::WARN);
    } else {
      canvas.drawString(T("stato ricevuto dal rotore", "state received from the rotator"), stCard_.x + 16, py + 8);
    }

    // --- Card Comando (target che si sta preparando + +/-5 + VAI/PARK/STOP) ---
    // v2.12 fix: il target AZ/EL era disegnato su una riga propria (cy+6),
    // alla STESSA y dei tasti AZ-5/AZ+5/EL-5/EL+5 sotto (by1 = cmdCard_.y+56,
    // identico a cy+6) - testo e tasti si sovrapponevano ("scritta sotto al
    // tasto AZ+.."). Spostato nel titolo della card stessa: nessuna riga in
    // piu' da far stare nello spazio verticale gia' stretto della card.
    cy = UI::card(canvas, cmdCard_,
                  (T("Comando manuale (AZ ", "Manual command (AZ ") + String(targetAzDeg_, 1) + " EL " + String(targetElDeg_, 1) + ")").c_str());
    (void) cy;
    UI::button(canvas, azMinus_, "AZ -5");
    UI::button(canvas, azPlus_,  "AZ +5");
    UI::button(canvas, elMinus_, "EL -5");
    UI::button(canvas, elPlus_,  "EL +5");
    UI::button(canvas, goBtn_,   T("VAI", "GO"), UI::Btn::PRIMARY);
    UI::button(canvas, parkBtn_, "PARK (135/135)", UI::Btn::SECONDARY);
    UI::button(canvas, stopBtn_, "STOP", UI::Btn::DANGER);

    // --- Card Calibrazione meccanica (v0.84, qui solo ridisegnata) ---
    // v2.12 fix: stesso problema della card Comando sopra - "trim AZ/EL"
    // era su una riga a cy (= calCard_.y+50), quasi identica a tby
    // (calCard_.y+56) dei tasti AZ-1.0/+1.0/EL-1.0/+1.0 sotto ("riga con
    // dei valori dietro ai tasti"). Spostato nel titolo della card.
    cy = UI::card(canvas, calCard_,
                  (T("Calibrazione (trim AZ ", "Calibration (trim AZ ") + String(rotorhttp::trimDeciDeg() / 10.0, 1) +
                   " EL " + String(rotorhttp::elTrimDeciDeg() / 10.0, 1) + ")").c_str());
    (void) cy;
    UI::button(canvas, trimAzMinus_, "AZ -1.0", UI::Btn::SECONDARY);
    UI::button(canvas, trimAzPlus_,  "AZ +1.0", UI::Btn::SECONDARY);
    UI::button(canvas, trimElMinus_, "EL -1.0", UI::Btn::SECONDARY);
    UI::button(canvas, trimElPlus_,  "EL +1.0", UI::Btn::SECONDARY);

    // --- Nota sull'app web del rotore per il tracciamento satellitare vero ---
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    // v2.29: a capo invece di uscire a destra (doppio pannello)
    int ny = Theme::drawWrap(canvas, T("Tracking satellitare automatico: pannello Satelliti -> card Rotore -> Invia passaggio (via WiFi).", "Automatic satellite tracking: Satellites panel -> Rotator card -> Send pass (via WiFi)."),
                             noteCard_.x, noteCard_.y, noteCard_.w, 22);
    Theme::drawWrap(canvas, T("In alternativa: app del rotore, http://192.168.4.1/app dal telefono.", "Alternatively: the rotator's app, http://192.168.4.1/app from your phone."),
                    noteCard_.x, ny, noteCard_.w, 22);
  }

  void onTouch(int x, int y) override {
    layout(lastW_, lastH_);
    if (UI::hit(x, y, pairBtn_)) {
      if (rotorhttp::isConnecting()) return;
      if (rotorhttp::isConnected() || rotorhttp::hadError()) rotorhttp::disconnect();
      else rotorhttp::connect(cfg_.rotorApSsid, cfg_.rotorApPass);
      return;
    }
    if (UI::hit(x, y, azMinus_)) { targetAzDeg_ = clampDeg(targetAzDeg_ - 5); return; }
    if (UI::hit(x, y, azPlus_))  { targetAzDeg_ = clampDeg(targetAzDeg_ + 5); return; }
    if (UI::hit(x, y, elMinus_)) { targetElDeg_ = clampDeg(targetElDeg_ - 5); return; }
    if (UI::hit(x, y, elPlus_))  { targetElDeg_ = clampDeg(targetElDeg_ + 5); return; }

    if (!rotorhttp::isConnected()) return;   // i comandi sotto richiedono la connessione all'AP del rotore
    if (UI::hit(x, y, goBtn_)) {
      rotorhttp::goTo(targetAzDeg_, targetElDeg_);
      return;
    }
    if (UI::hit(x, y, parkBtn_)) {
      rotorhttp::park();
      targetAzDeg_ = targetElDeg_ = 135.0;
      return;
    }
    if (UI::hit(x, y, stopBtn_)) { rotorhttp::stop(); return; }

    if (UI::hit(x, y, trimAzMinus_)) { rotorhttp::trimDeciDeg() -= 10; rotorhttp::cfgDirty() = true; return; }
    if (UI::hit(x, y, trimAzPlus_))  { rotorhttp::trimDeciDeg() += 10; rotorhttp::cfgDirty() = true; return; }
    if (UI::hit(x, y, trimElMinus_)) { rotorhttp::elTrimDeciDeg() -= 10; rotorhttp::cfgDirty() = true; return; }
    if (UI::hit(x, y, trimElPlus_))  { rotorhttp::elTrimDeciDeg() += 10; rotorhttp::cfgDirty() = true; return; }
  }

  // Richiamato dal main loop del .ino: avanza l'aggancio WiFi/il polling HTTP (status + ping
  // di sicurezza) - vedi commento sopra rotorhttp::poll().
  void tick() {
    rotorhttp::poll();
  }

private:
  OlrConfig &cfg_;
  using Rect = UI::Rect;
  int lastW_ = 0, lastH_ = 0;
  bool hdrTwoRows_ = false;   // v2.29

  // v2.29: in colonna (doppio pannello) le card non stanno nei ~664 px: si scorre.
  int contentHeight(int w, int h) override {
    const int M = 16;
    if ((w - 2 * M) >= 760) return h;
    int hdrH = ((w - 2 * M) < 700) ? 112 : 64;
    int need = M + hdrH + M + (2 * 200 + M) + M + 150 + M + 4 * 22 + M;
    return need > h ? need : h;
  }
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

    // v2.29: intestazione su due righe sotto i 700 px (il tasto "Connetti al rotore" copriva
    // lo stato in doppio pannello - foto dell'utente del 04/12/2026).
    hdrTwoRows_ = (w - 2 * M) < 700;
    hdr_ = {M, M, w - 2 * M, hdrTwoRows_ ? 112 : 64};
    pairBtn_ = {hdr_.x + hdr_.w - 216, hdr_.y + (hdrTwoRows_ ? 60 : 12), 200, 40};

    int row1Y = hdr_.y + hdr_.h + M;
    bool sideBySide = (w - 2 * M) >= 760;
    int cardH = 200;   // v2.29: era 180/170 - la riga VAI/PARK/STOP (fino a y+192) usciva dal bordo della card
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
