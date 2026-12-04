// panel_stub.h - schermata segnaposto per i moduli non ancora portati.
// Ogni modulo reale (Log, Cluster/POTA-SOTA, CW Trainer/Assist, Loop,
// Satelliti/Rotore) partira' da qui: stessa struttura di Panel, stesso
// posto nel launcher, contenuto riempito modulo per modulo nelle prossime
// sessioni (vedi project doc per l'ordine di priorita').
#pragma once
#include "../panel_base.h"
#include "../theme.h"

class StubPanel : public Panel {
public:
  StubPanel(const char *name, const char *note) : name_(name), note_(note) {}

  const char *name() const override { return name_; }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString(name_, 40, 40);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(note_, 40, 100);
    canvas.drawString(T("Tocca la sidebar per tornare alla dashboard.", "Tap the sidebar to go back to the dashboard."), 40, 140);
  }

private:
  const char *name_;
  const char *note_;
};
