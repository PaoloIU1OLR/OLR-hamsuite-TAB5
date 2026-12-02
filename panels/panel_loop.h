// panel_loop.h - Loop Magnetica (controllo manuale), per il Tab5.
//
// *** Cosa fa questo pannello ***: si aggancia alla rete WiFi AP dell'ESP32 della Loop e parla
// con la sua API HTTP (vedi http_loop_rotor.h) per muovere (passi relativi), andare a posizione
// assoluta, azzerare (calibrazione), gestire le 8 memorie (banda -> posizione) e leggere i
// limiti min/max. Tutta l'intelligenza (posizione, limiti, memorie, anti-gioco/backlash) resta
// sulla ESP32 della Loop: questo pannello e' solo un telecomando, esattamente come la pagina
// web che la Loop gia' serve al telefono (http://192.168.4.1) - stessa API, stesso ruolo.
//
// v2.09: trasporto passato da ESP-NOW (muto su questo hardware, vedi espnow_loop_rotor.h) a
// HTTP su WiFi STA: il Tab5 si aggancia alla rete AP "OLR_Loop" della Loop invece che restare
// sulla rete di casa - come gia' fa il telefono. Mentre e' agganciato, Cluster/POTA/IC-705-WiFi
// restano fermi (un solo WiFi alla volta sul Tab5): la stessa limitazione che l'utente ha gia'
// accettato usando il telefono al posto del Cardputer per questi due moduli.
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
#include "../http_loop_rotor.h"
#include <M5Unified.h>

class LoopPanel : public Panel {
public:
  // v2.04: + OlrConfig&, per ritrovare il passo di movimento al riavvio.
  explicit LoopPanel(OlrConfig &cfg) : cfg_(cfg) {}

  const char *name() const override { return "Loop Magnetica"; }

  void onEnter() override {
    loophttp::setScreenActive(true);
    if (!cfgLoaded_) { stepIdx_ = constrain(cfg_.loopStepIdx, 0, 4); cfgLoaded_ = true; }   // v2.04
  }
  // Disconnette anche dalla rete AP della Loop: appena si esce dal pannello il WiFi torna
  // libero per Cluster/POTA/IC-705 (vedi radioUsesOwnWifi in OLR_Suite_Tab5_RTOS.ino) - niente
  // resta agganciato in sottofondo a una rete che l'utente non sta piu' guardando.
  void onExit() override { loophttp::setScreenActive(false); loophttp::disconnect(); }

  void draw(M5Canvas &canvas) override {
    layout(canvas.width(), canvas.height());
    canvas.fillScreen(Theme::COL_BG);

    bool linked = loophttp::isLinked();
    bool connected = loophttp::isConnected();
    bool connecting = loophttp::isConnecting();
    bool error = loophttp::hadError();

    // --- Header: titolo + pill di stato + pulsante connetti/disconnetti ---
    UI::card(canvas, hdr_);
    canvas.setTextColor(Theme::COL_ACCENT2); // v1.79: titolo in accento arancio (stile "Smart Desk Display")
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Loop Magnetica", hdr_.x + 16, hdr_.y + 16);
    UI::Pill st = linked ? UI::Pill::OK : (connected ? UI::Pill::WARN : (error ? UI::Pill::WARN : UI::Pill::NEUTRAL));
    String stTxt = linked ? "Collegata" : (connecting ? "Aggancio rete..." :
                   (connected ? "Agganciata (risposta assente)" : (error ? "Errore: " + loophttp::lastError() : "Non agganciata")));
    UI::pill(canvas, hdr_.x + 300, hdr_.y + 16, stTxt, st);
    UI::button(canvas, pairBtn_,
               connecting ? "Aggancio..." : ((connected || error) ? "Disconnetti" : "Connetti alla Loop"),
               connecting ? UI::Btn::WARN : UI::Btn::PRIMARY);

    // --- Card Posizione ---
    int cy = UI::card(canvas, posCard_, "Posizione");
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(2.4f);
    canvas.drawString(String(loophttp::remotePos()), posCard_.x + 16, cy);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("limiti " + String(loophttp::remoteMin()) + " .. " + String(loophttp::remoteMax()),
                       posCard_.x + 16, cy + 56);
    if (loophttp::remoteMoving()) {
      UI::pill(canvas, posCard_.x + 16, cy + 92, "IN MOVIMENTO", UI::Pill::WARN);
    } else if (loophttp::remoteUncertain()) {
      UI::pill(canvas, posCard_.x + 16, cy + 92, "DA RICALIBRARE", UI::Pill::WARN);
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
      const char *nm = loophttp::memories()[i].name;
      String label = (nm[0] ? String(nm) : String("mem") + String(i)) +
                      " (" + String(loophttp::memories()[i].position) + ")";
      UI::button(canvas, memGo_[i], label);
      UI::button(canvas, memSave_[i], "SALVA", UI::Btn::WARN);
    }
  }

  void onTouch(int x, int y) override {
    layout(lastW_, lastH_);
    if (UI::hit(x, y, pairBtn_)) {
      if (loophttp::isConnecting()) return;
      if (loophttp::isConnected() || loophttp::hadError()) loophttp::disconnect();
      else loophttp::connect(cfg_.loopApSsid, cfg_.loopApPass);
      return;
    }
    if (UI::hit(x, y, stepBtn_)) { stepIdx_ = (stepIdx_ + 1) % 5; cfg_.loopStepIdx = stepIdx_; configSave(cfg_); return; }   // v2.04
    const int steps[5] = {1, 10, 50, 200, 1000};
    int step = steps[stepIdx_];
    if (!loophttp::isConnected()) return;   // i comandi sotto richiedono la connessione all'AP della Loop
    if (UI::hit(x, y, mvMinus_)) { loophttp::sendMove(-step); return; }
    if (UI::hit(x, y, mvPlus_))  { loophttp::sendMove(step);  return; }
    if (UI::hit(x, y, zeroBtn_)) { loophttp::sendZero(); return; }
    if (UI::hit(x, y, stopBtn_)) { loophttp::sendStop(); return; }

    for (int i = 0; i < LOOP_MEM_N; i++) {
      if (UI::hit(x, y, memGo_[i]))   { loophttp::memGo(i); return; }
      if (UI::hit(x, y, memSave_[i])) { loophttp::memSet(i, loophttp::memories()[i].name); return; }
    }
  }

  // Richiamato dal main loop del .ino: avanza l'aggancio WiFi/il polling HTTP e, appena
  // collegata, forza subito un /api/status (memorie+limiti) invece di aspettare 1s.
  void tick() {
    static bool wasConnected = false;
    loophttp::poll();
    bool nowConnected = loophttp::isConnected();
    if (nowConnected && !wasConnected) loophttp::refreshNow();
    wasConnected = nowConnected;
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
