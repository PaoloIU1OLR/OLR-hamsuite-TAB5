// panel_loop.h - Loop Magnetica (controllo manuale), PORTATO dalla OLR Suite Cardputer v2.8:
// protocollo e client ESP-NOW identici (vedi espnow_loop_rotor.h / OLR_LoopProto.h), qui solo
// l'interfaccia touch per il Tab5 al posto dei tasti/menu del Cardputer.
//
// *** Cosa fa questo pannello ***: pairing con l'ESP32 della Loop, muovi (passi relativi),
// vai a posizione assoluta, azzera (calibrazione), gestione delle 8 memorie (banda -> posizione),
// limiti min/max letti dalla Loop stessa. Tutta l'intelligenza (posizione, limiti, memorie,
// anti-gioco/backlash) resta sulla ESP32 della Loop, come sul Cardputer: questo pannello e'
// solo un telecomando.
//
// v1.37: RIDISEGNATO a card (ui_widgets.h), su richiesta esplicita dell'utente (21/11/2026) per
// somigliare alla web app del rotore (http://192.168.4.1/app) - card scure con bordo, badge
// "pill" di stato, bottoni colorati per funzione. Stesso layout logico di prima (header con
// stato+pairing, posizione, movimento, memorie), solo il disegno e' cambiato: nessuna logica
// ESP-NOW toccata. Tutto in un'unica schermata, nessuno scrolling - gia' cosi' nella versione
// precedente (il contenuto non arrivava a riempire i ~664px disponibili sotto la barra di
// stato), qui il margine e' stato usato per card piu' leggibili invece che per stringere.
// v2.04: passo di movimento manuale (stepIdx_) persistito su OlrConfig
// (LOOPSTEP), su richiesta dell'utente di ritrovare ogni impostazione al
// riavvio.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../ui_widgets.h"
#include "../espnow_loop_rotor.h"
#include <M5Unified.h>

class LoopPanel : public Panel {
public:
  // v2.04: + OlrConfig&, per ritrovare il passo di movimento al riavvio.
  explicit LoopPanel(OlrConfig &cfg) : cfg_(cfg) {}

  const char *name() const override { return "Loop Magnetica"; }

  // espnow_loop_rotor_init() e' idempotente: la prima volta (qui o nel pannello
  // Rotore/Satelliti) porta su WiFi STA+ESP-NOW e aggancia subito un pairing
  // gia' salvato su SD (novità v0.81) - senza aspettare "Cerca ricevitore".
  void onEnter() override {
    espnow_loop_rotor_init();
    loopnow::setScreenActive(true);
    if (!cfgLoaded_) { stepIdx_ = constrain(cfg_.loopStepIdx, 0, 4); cfgLoaded_ = true; }   // v2.04
  }
  void onExit() override { loopnow::setScreenActive(false); }

  void draw(M5Canvas &canvas) override {
    layout(canvas.width(), canvas.height());
    canvas.fillScreen(Theme::COL_BG);

    bool linked = loopnow::isLinked();
    bool paired = loopnow::isPaired();
    bool searching = loopnow::pairing();

    // --- Header: titolo + pill di stato + pulsante pairing ---
    UI::card(canvas, hdr_);
    canvas.setTextColor(Theme::COL_ACCENT2); // v1.79: titolo in accento arancio (stile "Smart Desk Display")
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Loop Magnetica", hdr_.x + 16, hdr_.y + 16);
    // v1.91: su Tab5 (ESP32-P4) ESP-NOW non e' disponibile (vedi nota in espnow_loop_rotor.h) -
    // segnalarlo subito invece di lasciar girare "Ricerca..." per 10s senza spiegazione.
    if (!espnow_shared::supported()) {
      UI::pill(canvas, hdr_.x + 300, hdr_.y + 16, "ESP-NOW non disp. su Tab5", UI::Pill::WARN);
      UI::button(canvas, pairBtn_, "Non disponibile", UI::Btn::SECONDARY);
    } else {
      UI::Pill st = linked ? UI::Pill::OK : (paired ? UI::Pill::WARN : UI::Pill::NEUTRAL);
      String stTxt = linked ? "Collegata" : (paired ? "Agganciata (link assente)" : "Non agganciata");
      UI::pill(canvas, hdr_.x + 300, hdr_.y + 16, stTxt, st);
      UI::button(canvas, pairBtn_,
                 searching ? "Ricerca..." : (paired ? "Scollega" : "Cerca ricevitore"),
                 searching ? UI::Btn::WARN : UI::Btn::PRIMARY);
    }

    // --- Card Posizione ---
    int cy = UI::card(canvas, posCard_, "Posizione");
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(2.4f);
    canvas.drawString(String(loopnow::remotePos()), posCard_.x + 16, cy);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("limiti " + String(loopnow::remoteMin()) + " .. " + String(loopnow::remoteMax()),
                       posCard_.x + 16, cy + 56);
    if (loopnow::remoteMoving()) {
      UI::pill(canvas, posCard_.x + 16, cy + 92, "IN MOVIMENTO", UI::Pill::WARN);
    }

    // --- Card Movimento manuale ---
    cy = UI::card(canvas, mvCard_, "Movimento manuale");
    const int steps[5] = {1, 10, 50, 200, 1000};
    int step = steps[stepIdx_];
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString("Passo: " + String(step), mvCard_.x + 16, cy + 8);
    UI::button(canvas, stepBtn_, "cambia", UI::Btn::SECONDARY);
    UI::button(canvas, mvMinus_, "- " + String(step));
    UI::button(canvas, mvPlus_,  "+ " + String(step));
    UI::button(canvas, zeroBtn_, "Azzera qui", UI::Btn::SECONDARY);
    UI::button(canvas, stopBtn_, "STOP", UI::Btn::DANGER);

    // --- Card Memorie ---
    cy = UI::card(canvas, memCard_, "Memorie (banda -> posizione)");
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Tocca il nome per andare, SALVA per registrare la posizione attuale", memCard_.x + 16, cy);
    for (int i = 0; i < LOOP_MEM_N; i++) {
      const char *nm = loopnow::memories()[i].name;
      String label = (nm[0] ? String(nm) : String("mem") + String(i)) +
                      " (" + String(loopnow::memories()[i].position) + ")";
      UI::button(canvas, memGo_[i], label);
      UI::button(canvas, memSave_[i], "SALVA", UI::Btn::WARN);
    }
  }

  void onTouch(int x, int y) override {
    layout(lastW_, lastH_);
    if (UI::hit(x, y, pairBtn_)) {
      if (!espnow_shared::supported()) return;   // v1.91: ESP-NOW non disponibile su Tab5
      if (loopnow::isPaired()) loopnow::unpair(); else loopnow::startPairing();
      return;
    }
    if (UI::hit(x, y, stepBtn_)) { stepIdx_ = (stepIdx_ + 1) % 5; cfg_.loopStepIdx = stepIdx_; configSave(cfg_); return; }   // v2.04
    const int steps[5] = {1, 10, 50, 200, 1000};
    int step = steps[stepIdx_];
    if (UI::hit(x, y, mvMinus_)) { loopnow::sendCmd(LCMD_MOVE, -step); return; }
    if (UI::hit(x, y, mvPlus_))  { loopnow::sendCmd(LCMD_MOVE, step);  return; }
    if (UI::hit(x, y, zeroBtn_)) { loopnow::sendCmd(LCMD_SET_ZERO, 0); return; }
    if (UI::hit(x, y, stopBtn_)) { loopnow::sendCmd(LCMD_STOP, 0);     return; }

    for (int i = 0; i < LOOP_MEM_N; i++) {
      if (UI::hit(x, y, memGo_[i]))   { loopnow::sendMemGo((uint8_t)i); return; }
      if (UI::hit(x, y, memSave_[i])) {
        loopnow::sendMemSet((uint8_t)i, loopnow::memories()[i].name, LOOP_POS_CURRENT);
        return;
      }
    }
  }

  // Richiamato dal main loop del .ino: tiene vivo il pairing/heartbeat e, se appena agganciata,
  // chiede subito la lista memorie (come fa il Cardputer dopo un pairing riuscito).
  void tick() {
    static bool wasPaired = false;
    loopnow::pairTick();
    loopnow::heartbeatTick();
    if (loopnow::isPaired() && !wasPaired) loopnow::requestMemList();
    wasPaired = loopnow::isPaired();
  }

private:
  OlrConfig &cfg_;             // v2.04
  bool cfgLoaded_ = false;     // v2.04
  using Rect = UI::Rect;
  int lastW_ = 0, lastH_ = 0;
  Rect hdr_, pairBtn_, posCard_, mvCard_, memCard_;
  Rect stepBtn_, mvMinus_, mvPlus_, zeroBtn_, stopBtn_;
  Rect memGo_[LOOP_MEM_N], memSave_[LOOP_MEM_N];
  int stepIdx_ = 2;  // default 50

  // Calcola tutti i rettangoli (card + bottoni) a partire dalla dimensione
  // reale del canvas - chiamato sia da draw() che da onTouch(), cosi' i due
  // restano sempre d'accordo (stesso schema di Dashboard::rowStep()/
  // hitTestSidebar()). Pensato per restare leggibile anche se il pannello e'
  // piu' stretto (modalita' doppio pannello): le card di riga 1 passano in
  // colonna se non c'e' spazio per affiancarle.
  void layout(int w, int h) {
    if (w <= 0 || h <= 0) return;
    lastW_ = w; lastH_ = h;
    const int M = 16;

    hdr_ = {M, M, w - 2 * M, 64};
    pairBtn_ = {hdr_.x + hdr_.w - 216, hdr_.y + 12, 200, 40};

    int row1Y = hdr_.y + hdr_.h + M;
    bool sideBySide = (w - 2 * M) >= 760;  // sotto questa larghezza le due card vanno in colonna
    int row1H = sideBySide ? 220 : 180;

    if (sideBySide) {
      int posW = (w - 2 * M - M) * 42 / 100;
      int mvW  = (w - 2 * M - M) - posW;
      posCard_ = {M, row1Y, posW, row1H};
      mvCard_  = {M + posW + M, row1Y, mvW, row1H};
    } else {
      posCard_ = {M, row1Y, w - 2 * M, row1H};
      mvCard_  = {M, row1Y + row1H + M, w - 2 * M, row1H};
      row1H = 2 * row1H + M;  // altezza totale occupata dalla riga 1 (ora due righe)
    }

    canvasRow1H_ = row1H;

    // Riga bottoni dentro la card Movimento: passo / -step / +step / azzera / stop
    int mvInnerY = mvCard_.y + 46;
    stepBtn_ = {mvCard_.x + mvCard_.w - 150, mvInnerY - 6, 134, 44};
    int by = mvInnerY + 54;
    int avail = mvCard_.w - 2 * 16 - 3 * 12;  // 4 bottoni, 3 spazi tra loro
    int bw = avail / 4; if (bw < 90) bw = 90;
    int bx = mvCard_.x + 16;
    mvMinus_ = {bx, by, bw, 56};
    mvPlus_  = {bx + 1 * (bw + 12), by, bw, 56};
    zeroBtn_ = {bx + 2 * (bw + 12), by, bw, 56};
    stopBtn_ = {bx + 3 * (bw + 12), by, bw, 56};

    int row2Y = row1Y + canvasRow1H_ + M;
    int row2H = h - row2Y - M;
    if (row2H < 100) row2H = 100;  // margine di sicurezza, non dovrebbe capitare a 1280x720
    memCard_ = {M, row2Y, w - 2 * M, row2H};

    int cols = (memCard_.w - 32) / 300; if (cols < 1) cols = 1; if (cols > 4) cols = 4;
    int cellW = (memCard_.w - 32 - (cols - 1) * 16) / cols;
    int goW = cellW * 2 / 3;
    int svW = cellW - goW - 8;
    int startY = memCard_.y + 60;
    for (int i = 0; i < LOOP_MEM_N; i++) {
      int col = i % cols, row = i / cols;
      int rx = memCard_.x + 16 + col * (cellW + 16);
      int ry = startY + row * 64;
      memGo_[i]   = {rx, ry, goW, 52};
      memSave_[i] = {rx + goW + 8, ry, svW, 52};
    }
  }

  int canvasRow1H_ = 220;
};
