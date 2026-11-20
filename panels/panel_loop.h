// panel_loop.h - Loop Magnetica (controllo manuale), PORTATO dalla OLR Suite Cardputer v2.8:
// protocollo e client ESP-NOW identici (vedi espnow_loop_rotor.h / OLR_LoopProto.h), qui solo
// l'interfaccia touch per il Tab5 al posto dei tasti/menu del Cardputer.
//
// *** Cosa fa questo pannello ***: pairing con l'ESP32 della Loop, muovi (passi relativi),
// vai a posizione assoluta, azzera (calibrazione), gestione delle 8 memorie (banda -> posizione),
// limiti min/max letti dalla Loop stessa. Tutta l'intelligenza (posizione, limiti, memorie,
// anti-gioco/backlash) resta sulla ESP32 della Loop, come sul Cardputer: questo pannello e'
// solo un telecomando.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../espnow_loop_rotor.h"
#include <M5Unified.h>

class LoopPanel : public Panel {
public:
  const char *name() const override { return "Loop Magnetica"; }

  // espnow_loop_rotor_init() e' idempotente: la prima volta (qui o nel pannello
  // Rotore/Satelliti) porta su WiFi STA+ESP-NOW e aggancia subito un pairing
  // gia' salvato su SD (novità v0.81) - senza aspettare "Cerca ricevitore".
  void onEnter() override { espnow_loop_rotor_init(); loopnow::setScreenActive(true); }
  void onExit() override { loopnow::setScreenActive(false); }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Loop Magnetica", 20, 20);

    bool linked = loopnow::isLinked();
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(linked ? Theme::COL_OK : (loopnow::isPaired() ? Theme::COL_WARN : Theme::COL_TEXT_DIM));
    canvas.drawString(linked ? "Collegata" : (loopnow::isPaired() ? "Agganciata (link assente)" : "Non agganciata"),
                       260, 24);

    // Pulsante pair/scollega
    cButtonX_ = canvas.width() - 220;
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.fillRoundRect(cButtonX_, 16, 200, 44, 8, loopnow::pairing() ? Theme::COL_WARN : Theme::COL_ACCENT_DIM);
    canvas.drawString(loopnow::pairing() ? "Ricerca..." : (loopnow::isPaired() ? "Scollega" : "Cerca ricevitore"),
                       cButtonX_ + 14, 28);

    // Posizione attuale / limiti
    int y = 90;
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString(String(loopnow::remotePos()), 20, y);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("posizione   limiti " + String(loopnow::remoteMin()) + " .. " + String(loopnow::remoteMax()) +
                       (loopnow::remoteMoving() ? "   *** IN MOVIMENTO ***" : ""),
                       20, y + 42);

    // Step corrente + pulsanti muovi
    int rowY = y + 80;
    canvas.setTextSize(Theme::TXT_BODY);
    const int steps[5] = {1, 10, 50, 200, 1000};
    int step = steps[stepIdx_];
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("Passo: " + String(step), 20, rowY);
    canvas.fillRoundRect(stepBtnX_, rowY - 8, 90, 44, 8, Theme::COL_ACCENT_DIM);
    canvas.drawString("cambia", stepBtnX_ + 10, rowY + 4);

    int mvY = rowY + 56;
    drawBtn(canvas, mvMinusX_, mvY, 90, 56, "- " + String(step));
    drawBtn(canvas, mvPlusX_, mvY, 90, 56, "+ " + String(step));
    drawBtn(canvas, zeroX_, mvY, 150, 56, "Azzera qui");
    drawBtn(canvas, stopX_, mvY, 110, 56, "STOP");

    // Memorie (8 slot: banda -> posizione)
    int memY = mvY + 80;
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("Memorie (tocca il nome per andare, tocca SALVA per registrare la posizione attuale)", 20, memY);
    memY += 30;
    memRowY_ = memY;
    for (int i = 0; i < LOOP_MEM_N; i++) {
      int rx = 20 + (i % 4) * 300;
      int ry = memY + (i / 4) * 64;
      const char *nm = loopnow::memories()[i].name;
      String label = (nm[0] ? String(nm) : String("mem" ) + String(i));
      canvas.fillRoundRect(rx, ry, 190, 52, 8, Theme::COL_ACCENT_DIM);
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.drawString(label + " (" + String(loopnow::memories()[i].position) + ")", rx + 10, ry + 16);
      canvas.fillRoundRect(rx + 200, ry, 90, 52, 8, 0x3A2A1E);
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString("SALVA", rx + 212, ry + 16);
    }
  }

  void onTouch(int x, int y) override {
    if (hit(x, y, cButtonX_, 16, 200, 44)) {
      if (loopnow::isPaired()) loopnow::unpair(); else loopnow::startPairing();
      return;
    }
    int rowY = 90 + 80;
    if (hit(x, y, stepBtnX_, rowY - 8, 90, 44)) { stepIdx_ = (stepIdx_ + 1) % 5; return; }
    const int steps[5] = {1, 10, 50, 200, 1000};
    int step = steps[stepIdx_];
    int mvY = rowY + 56;
    if (hit(x, y, mvMinusX_, mvY, 90, 56)) { loopnow::sendCmd(LCMD_MOVE, -step); return; }
    if (hit(x, y, mvPlusX_, mvY, 90, 56))  { loopnow::sendCmd(LCMD_MOVE, step);  return; }
    if (hit(x, y, zeroX_, mvY, 150, 56))   { loopnow::sendCmd(LCMD_SET_ZERO, 0); return; }
    if (hit(x, y, stopX_, mvY, 110, 56))   { loopnow::sendCmd(LCMD_STOP, 0);     return; }

    for (int i = 0; i < LOOP_MEM_N; i++) {
      int rx = 20 + (i % 4) * 300;
      int ry = memRowY_ + (i / 4) * 64;
      if (hit(x, y, rx, ry, 190, 52)) { loopnow::sendMemGo((uint8_t)i); return; }
      if (hit(x, y, rx + 200, ry, 90, 52)) {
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
  int cButtonX_ = 0;
  int stepBtnX_ = 140;
  int mvMinusX_ = 20, mvPlusX_ = 120;
  int zeroX_ = 230, stopX_ = 400;
  int stepIdx_ = 2;  // default 50
  int memRowY_ = 0;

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
