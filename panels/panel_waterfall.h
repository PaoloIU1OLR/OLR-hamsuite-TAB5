// panel_waterfall.h - NUOVO (v1.99): voce unica "Waterfall" nel menu laterale, su
// richiesta esplicita dell'utente, al posto delle due voci separate "Spettro IC-705"
// e "Spettro QMX" (per accorciare il menu e lasciare spazio alle altre etichette).
// Non e' un pannello di spettro vero: e' solo una scelta - due card grandi, "IC-705" e
// "QMX" - che passano al pannello giusto (panel_spectrum.h / panel_spectrum_qmx.h,
// INVARIATI, restano loro a disegnare il vero waterfall) tramite PanelNav::requestSwitch(),
// stesso schema gia' usato da "Log QSO rapido"/"Radar" in panel_sat.h.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../ui_widgets.h"

class WaterfallPanel : public Panel {
public:
  // panelIdx705/panelIdxQmx: indici in panels[] dei due pannelli di spettro veri
  // (vedi PANEL_SPECTRUM705/PANEL_SPECTRUM_QMX nel .ino). -1 = card disabilitata.
  WaterfallPanel(int panelIdx705 = -1, int panelIdxQmx = -1)
      : panelIdx705_(panelIdx705), panelIdxQmx_(panelIdxQmx) {}

  const char *name() const override { return "Waterfall"; }

  void draw(M5Canvas &canvas) override {
    layout(canvas.width(), canvas.height());
    canvas.fillScreen(Theme::COL_BG);
    UI::header(canvas, {hdr_.x, hdr_.y, hdr_.w, hdr_.h}, "Waterfall",
               "Scegli la radio per lo spettro/waterfall");

    drawCard(canvas, card705_, "IC-705", "Scope CI-V via WiFi/USB, con overlay spot Cluster/POTA-SOTA.",
              panelIdx705_ >= 0);
    drawCard(canvas, cardQmx_, "QMX", "Panadapter I/Q via USB (RedCorner compatibile), FFT nostra.",
              panelIdxQmx_ >= 0);
  }

  void onTouch(int x, int y) override {
    if (panelIdx705_ >= 0 && UI::hit(x, y, card705_)) { PanelNav::requestSwitch(panelIdx705_); return; }
    if (panelIdxQmx_ >= 0 && UI::hit(x, y, cardQmx_)) { PanelNav::requestSwitch(panelIdxQmx_); return; }
  }

private:
  using Rect = UI::Rect;
  int panelIdx705_, panelIdxQmx_;
  Rect hdr_, card705_, cardQmx_;

  void layout(int w, int h) {
    const int M = 24;
    hdr_ = {M, M, w - 2 * M, 60};
    int top = hdr_.y + hdr_.h + 20;
    int areaH = h - top - M;
    bool sideBySide = (w - 2 * M) >= 600;
    if (sideBySide) {
      int cw = (w - 2 * M - M) / 2;
      card705_ = {M, top, cw, areaH};
      cardQmx_ = {M + cw + M, top, cw, areaH};
    } else {
      int ch = (areaH - M) / 2;
      card705_ = {M, top, w - 2 * M, ch};
      cardQmx_ = {M, top + ch + M, w - 2 * M, ch};
    }
  }

  void drawCard(M5Canvas &canvas, const Rect &r, const char *title, const char *desc, bool enabled) {
    int y = UI::card(canvas, r, title);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    Theme::drawFit(canvas, desc, r.x + 16, y + 4, r.w - 32);
    canvas.setTextColor(enabled ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(enabled ? "Tocca per aprire ->" : "(non disponibile)",
                       r.x + 16, r.y + r.h - 40);
  }
};
