// panel_spectrum.h - Spettro + Waterfall per l'IC-705, con sovrapposti gli
// spot Cluster/POTA/SOTA alla loro frequenza (v1.06) - RISCRITTO in v2.14.
//
// v2.14 (04/12/2026), richieste dell'utente dopo la prova sul campo:
//  "l'aggiornamento a schermo mi sembra un po' lento, vorrei che fosse piu'
//   grafico, come quello del 705 o di JTDX/WSJT; sotto vorrei dati presi dalla
//   radio (frequenza, modo, filtro...) e la possibilita' di variarli dal Tab".
//
// Cosa cambia rispetto a prima:
//  1) VELOCITA'
//     - il waterfall non usa piu' uno sprite fatto scorrere con scroll() (che
//       spostava ~1 MB di PSRAM ad ogni sweep) + drawPixel() pixel per pixel:
//       ora e' un buffer circolare RGB565 (gia' nel formato nativo del canvas,
//       swap565) scritto UNA riga per sweep tramite una tabella colori a 256
//       voci, e copiato a schermo con due pushImage() (le due meta' del giro).
//     - all'accensione dello scope si chiede alla radio la velocita' di sweep
//       FAST (CI-V 27 1A 00 00) invece del MID di fabbrica.
//     - il waterfall avanza di 2 righe per sweep se la radio ne manda pochi al
//       secondo (tipico via WiFi), 1 riga se ne manda tanti - misurato da solo.
//     - il pannello si ridisegna solo quando serve (nuovo sweep, tocco, dati
//       radio cambiati, o al massimo ogni 200 ms) invece che ad ogni giro di
//       loop(): piu' CPU libera per touch/WiFi.
//  2) GRAFICA "stile 705/JTDX"
//     - palette nero->blu->ciano->verde->giallo->arancio->rosso;
//     - livello automatico (stima del rumore di fondo ad ogni sweep, come il
//       "ref" automatico del 705) attivabile/disattivabile, piu' guadagno +/-;
//     - spettro pieno (area riempita) con traccia mediata, griglia, scala
//       frequenze in MHz, marcatore VFO rosso e banda passante del filtro
//       evidenziata (sia sullo spettro sia sul waterfall);
//     - TOCCO PER SINTONIZZARE: toccando spettro o waterfall la radio va su
//       quella frequenza (come sullo schermo del 705).
//  3) BARRA RADIO in basso (letta via CI-V, modificabile dal Tab):
//     frequenza grande con < > e passo, S-meter a barra, e i tasti
//     Modo / Filtro / Span / AGC / Preamp-ATT / NB / NR / Potenza.
//     v2.15: + SPLIT on/off, VFO A/B, A=B e frequenza dell'altro VFO (in split
//     e' la frequenza di TX, segnata anche sullo spettro con una linea gialla).
//     I valori si rileggono dalla radio a rotazione (~4 letture/s), quindi
//     restano allineati anche se si cambiano a mano sul 705.
//
// *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO *** (nessun compilatore/hardware
// in questa sessione): comandi 27 1A (velocita' sweep), 27 15 (span), 16 12/
// 16 02/11/16 22/16 40 (AGC/preamp/ATT/NB/NR) e 15 02 (S-meter) sono quelli
// della CI-V Reference Guide della famiglia IC-7300/IC-705; il campo span dei
// dati scope e' ora letto a 5 byte come semi-span "+/-" (vedi radio_icom705.h).
//
// Legato concretamente a Icom705Link (come CwPanel/SatPanel): lo scope CI-V e'
// solo dell'IC-705, la QMX ha il suo pannello (panel_spectrum_qmx.h).
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../ui_widgets.h"
#include "../radio_icom705_link.h"
#include "panel_cluster.h"
#include <vector>
#include <esp_heap_caps.h>

class SpectrumPanel : public Panel {
public:
  SpectrumPanel(Icom705Link *icom, ClusterPanel *cluster = nullptr)
    : icom_(icom), cluster_(cluster) { buildLut(); }

  const char *name() const override { return T("Spettro IC-705", "IC-705 Spectrum"); }

  void onEnter() override {
    lastSeq_ = 0;
    dirty_ = true;
    popup_ = POP_NONE;
    pollIdx_ = 0;
    lastPollMs_ = 0;
  }

  void onExit() override {
    // Spegne lo scope sulla radio: inutile farle mandare dati che nessuno guarda.
    if (scopeOn_ && icom_) icom_->setScopeOn(false);
    scopeOn_ = false;
    popup_ = POP_NONE;
  }

  // -------------------------------------------------------------------------
  void draw(M5Canvas &canvas) override {
    bool connected = icom_ && icom_->isConnected();
    if (connected) pollRadio();

    bool newData = false;
    if (connected && scopeOn_) newData = pollScope();
    diagTick(newData);   // v2.27

    // Ridisegno solo quando serve (vedi nota v2.14 a inizio file). Il canvas
    // del pannello e' persistente: se non lo tocchiamo resta l'ultimo frame.
    uint32_t sig = radioSignature(connected);
    bool sizeChanged = (canvas.width() != lastW_ || canvas.height() != lastH_ || &canvas != lastCanvas_);
    if (!dirty_ && !newData && !sizeChanged && sig == lastSig_ && millis() - lastDrawMs_ < 200) return;
    dirty_ = false;
    lastSig_ = sig;
    lastDrawMs_ = millis();
    lastCanvas_ = &canvas;
    lastW_ = canvas.width(); lastH_ = canvas.height();

    layout(lastW_, lastH_);
    canvas.fillScreen(Theme::COL_BG);
    drawHeader(canvas, connected);

    if (!connected) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(T("Radio IC-705 non collegata (vai in Settaggi).", "IC-705 not connected (go to Settings)."), M, specR_.y + 20);
      return;
    }

    if (!scopeOn_) {
      canvas.fillRect(specR_.x, specR_.y, specR_.w, wfR_.y + wfR_.h - specR_.y, Theme::COL_PANEL_BG);
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(T("Scope spento - tocca \"Scope ON\" in alto a destra.", "Scope off - tap \"Scope ON\" at the top right."), specR_.x + 20, specR_.y + 20);
    } else {
      ensureWaterfall(wfR_.w, wfR_.h);
      double lo = 0, hi = 0;
      bool span = currentSpan(lo, hi);
      drawSpectrum(canvas, span, lo, hi);
      drawScale(canvas, span, lo, hi);
      drawWaterfall(canvas, span, lo, hi);
      if (showList_ && listR_.w > 0) drawSpotList(canvas, listR_);
      if (rawLen_ == 0) {
        canvas.setTextColor(Theme::COL_WARN);
        canvas.setTextSize(Theme::TXT_SMALL);
        canvas.drawString(T("Scope acceso, in attesa dei dati dalla radio...", "Scope on, waiting for data from the radio..."), specR_.x + 10, specR_.y + 10);
      } else if (icom_->scopeOutOfRange()) {
        canvas.setTextColor(Theme::COL_WARN);
        canvas.setTextSize(Theme::TXT_SMALL);
        canvas.drawString(T("Scope fuori range (frequenza fuori dalla finestra Fixed)", "Scope out of range (frequency outside the Fixed window)"), specR_.x + 10, specR_.y + 10);
      }
    }

    drawRadioBar(canvas);
    if (scopeOn_) drawDiag(canvas);   // v2.27
    if (popup_ != POP_NONE) drawPopup(canvas);
  }

  // -------------------------------------------------------------------------
  void onTouch(int x, int y) override {
    dirty_ = true;
    bool connected = icom_ && icom_->isConnected();

    if (popup_ != POP_NONE) {
      int n = popupCount();
      for (int i = 0; i < n; i++) {
        if (UI::hit(x, y, popBtn_[i])) { applyPopup(i); break; }
      }
      popup_ = POP_NONE;   // qualunque tocco chiude il menu
      return;
    }

    // Tasti in alto
    for (int i = 0; i < HB_COUNT; i++) {
      if (!hdrVis_[i] || !UI::hit(x, y, hdr_[i])) continue;
      switch (i) {
        case HB_SCOPE:
          if (!connected) return;
          scopeOn_ = !scopeOn_;
          icom_->setScopeOn(scopeOn_);
          if (scopeOn_) { icom_->setScopeSpeedFast(); clearWaterfall(); }
          return;
        case HB_GAIN_M: gain_ = constrain(gain_ - 0.25f, 0.25f, 4.0f); return;
        case HB_GAIN_P: gain_ = constrain(gain_ + 0.25f, 0.25f, 4.0f); return;
        case HB_AUTO:   autoLevel_ = !autoLevel_; return;
        case HB_SPOT:   spotViewMode() = (spotViewMode() + 1) % 3; return;
        case HB_LIST:   showList_ = !showList_; return;
        default: return;
      }
    }
    if (!connected) return;

    // Barra radio
    if (UI::hit(x, y, tuneDn_)) { tuneBy(-stepHz()); return; }
    if (UI::hit(x, y, tuneUp_)) { tuneBy(+stepHz()); return; }
    if (UI::hit(x, y, stepR_))  { popup_ = POP_STEP; return; }
    for (int i = 0; i < CH_COUNT; i++) {
      if (!UI::hit(x, y, chip_[i])) continue;
      switch (i) {
        case CH_MODE: popup_ = POP_MODE; return;
        case CH_FIL: {
          int f = icom_->filterCode(); if (f < 1 || f > 3) f = 1;
          int m = icom_->modeCode();   if (m < 0) return;
          icom_->setModeFilter((uint8_t) m, (uint8_t) (f % 3 + 1));
          return;
        }
        case CH_SPAN: popup_ = POP_SPAN; return;
        case CH_AGC:  popup_ = POP_AGC; return;
        case CH_PRE:  popup_ = POP_PRE; return;
        case CH_NB:   icom_->setFunc16(0x22, icom_->nbOn() == 1 ? 0 : 1); return;
        case CH_NR:   icom_->setFunc16(0x40, icom_->nrOn() == 1 ? 0 : 1); return;
        case CH_PWR:  popup_ = POP_PWR; return;
        case CH_SPLIT: icom_->setSplit(icom_->splitOn() != 1); icom_->requestSplit(); return;
        case CH_VFO:   icom_->selectVfo(icom_->vfoSel() == 0 ? 1 : 0); icom_->requestFrequency(); icom_->requestOtherFreq(); return;
        case CH_AEQB:  icom_->equalizeVfo(); icom_->requestOtherFreq(); return;
        case CH_VFO2:  icom_->requestOtherFreq(); return;
      }
    }

    // Tocco per sintonizzare (spettro o waterfall)
    if (scopeOn_ && (UI::hit(x, y, specR_) || UI::hit(x, y, wfR_))) {
      double lo, hi;
      if (!currentSpan(lo, hi)) return;
      double f = lo + (double) (x - specR_.x) / (double) specR_.w * (hi - lo);
      int m = icom_->modeCode();
      double rnd = (m == 0x03 || m == 0x07) ? 10.0 : 50.0;
      f = floor(f / rnd + 0.5) * rnd;
      setFreq(f);
    }
  }

  // v2.28: Sinistra/Destra restano la sintonia (passo PASSO) anche fuori
  // dall'editing; Esc chiude il menu a comparsa se aperto. Su/Giu/Tab/Invio
  // muovono il focus sui tasti (key_nav.h).
  bool wantsKey(const KeyEvent &ev) override {
    if (ev.action == KeyAction::Esc) return popup_ != POP_NONE;
    if (ev.action == KeyAction::Left || ev.action == KeyAction::Right)
      return popup_ == POP_NONE && icom_ && icom_->isConnected();
    return false;
  }

  void onKey(const KeyEvent &ev) override {
    if (!icom_ || !icom_->isConnected()) return;
    if (ev.action == KeyAction::Left)  { tuneBy(-stepHz()); dirty_ = true; }
    if (ev.action == KeyAction::Right) { tuneBy(+stepHz()); dirty_ = true; }
    if (ev.action == KeyAction::Esc)   { popup_ = POP_NONE; dirty_ = true; }
  }

private:
  using Rect = UI::Rect;
  static constexpr int M = 12;

  Icom705Link *icom_;
  ClusterPanel *cluster_;
  bool scopeOn_ = false;
  bool autoLevel_ = true;
  bool showList_ = false;
  float gain_ = 1.0f;

  // ---- ridisegno condizionato
  bool dirty_ = true;
  uint32_t lastSig_ = 0;
  unsigned long lastDrawMs_ = 0;
  M5Canvas *lastCanvas_ = nullptr;
  int lastW_ = 0, lastH_ = 0;

  // ---- layout
  enum { HB_SCOPE, HB_GAIN_P, HB_GAIN_LBL, HB_GAIN_M, HB_AUTO, HB_SPOT, HB_LIST, HB_COUNT };
  Rect hdr_[HB_COUNT]; bool hdrVis_[HB_COUNT] = {};
  Rect specR_, scaleR_, wfR_, listR_;
  Rect barR_, tuneDn_, freqR_, tuneUp_, stepR_, meterR_;
  enum { CH_MODE, CH_FIL, CH_SPAN, CH_AGC, CH_PRE, CH_PWR,
         CH_NB, CH_NR, CH_SPLIT, CH_VFO, CH_AEQB, CH_VFO2, CH_COUNT };
  Rect chip_[CH_COUNT];

  void layout(int W, int H) {
    // Riga tasti in alto, allineati a destra; quelli che non ci stanno spariscono
    const int hy = 8, hh = 44, gap = 8;
    static const int widths[HB_COUNT] = {150, 44, 104, 44, 100, 200, 96};
    int titleEnd = 250;
    int x = W - M;
    for (int i = 0; i < HB_COUNT; i++) {
      int w = widths[i];
      bool fits = (x - w) >= titleEnd;
      // il gruppo guadagno (+, etichetta, -) va tutto o niente
      if (i == HB_GAIN_P) fits = (x - (widths[HB_GAIN_P] + widths[HB_GAIN_LBL] + widths[HB_GAIN_M] + 4)) >= titleEnd;
      if (i == HB_GAIN_LBL || i == HB_GAIN_M) fits = hdrVis_[HB_GAIN_P];
      hdrVis_[i] = fits;
      if (!fits) { hdr_[i] = {0, 0, 0, 0}; continue; }
      x -= w;
      hdr_[i] = {x, hy, w, hh};
      x -= (i == HB_GAIN_P || i == HB_GAIN_LBL) ? 2 : gap;
    }

    // Barra radio in basso
    int chipsPerRow = (W >= 800) ? 6 : 4;
    int chipRows = (CH_COUNT + chipsPerRow - 1) / chipsPerRow;
    const int rowH = 56, rowGap = 8;
    int barH = rowH + rowGap + chipRows * (rowH + rowGap);
    barR_ = {M, H - barH - 4, W - 2 * M, barH};

    int ry = barR_.y;
    tuneDn_ = {M, ry, 64, rowH};
    int fw = (W >= 800) ? 330 : 230;
    freqR_  = {tuneDn_.x + 64 + 6, ry, fw, rowH};
    tuneUp_ = {freqR_.x + fw + 6, ry, 64, rowH};
    stepR_  = {tuneUp_.x + 64 + 8, ry, 120, rowH};
    int mx = stepR_.x + 120 + 12;
    meterR_ = {mx, ry, W - M - mx, rowH};
    if (meterR_.w < 120) meterR_.w = 0;

    int cy = ry + rowH + rowGap;
    int cw = (W - 2 * M - (chipsPerRow - 1) * 8) / chipsPerRow;
    for (int i = 0; i < CH_COUNT; i++) {
      int r = i / chipsPerRow, c = i % chipsPerRow;
      chip_[i] = {M + c * (cw + 8), cy + r * (rowH + rowGap), cw, rowH};
    }

    // Spettro / scala / waterfall (+ elenco spot opzionale a destra)
    int top = hy + hh + 8;
    int bottom = barR_.y - 8;
    int gw = W - 2 * M;
    listR_ = {0, 0, 0, 0};
    if (showList_ && cluster_ && gw - 260 - 12 >= 400) {
      listR_ = {M + gw - 260, top, 260, bottom - top};
      gw -= 260 + 12;
    }
    int avail = bottom - top - 22;
    int specH = avail * 32 / 100;
    if (specH < 80) specH = 80;
    specR_  = {M, top, gw, specH};
    scaleR_ = {M, top + specH, gw, 22};
    wfR_    = {M, top + specH + 22, gw, bottom - (top + specH + 22)};
    if (wfR_.h < 20) wfR_.h = 20;
  }

  // ---- header
  void drawHeader(M5Canvas &c, bool connected) {
    c.setTextColor(Theme::COL_ACCENT2);
    c.setTextSize(Theme::TXT_BODY);
    c.drawString("Waterfall IC-705", M, 20);
    for (int i = 0; i < HB_COUNT; i++) {
      if (!hdrVis_[i]) continue;
      const Rect &r = hdr_[i];
      uint32_t bg = Theme::COL_PANEL2;
      String lbl;
      switch (i) {
        case HB_SCOPE: bg = !connected ? Theme::COL_SIDEBAR_BG : (scopeOn_ ? Theme::COL_OK_DIM : Theme::COL_ACCENT_DIM);
                       lbl = scopeOn_ ? "Scope OFF" : "Scope ON"; break;
        case HB_GAIN_M: lbl = "-"; break;
        case HB_GAIN_P: lbl = "+"; break;
        case HB_GAIN_LBL: bg = Theme::COL_PANEL_BG; lbl = "Gain " + String(gain_, 2); break;
        case HB_AUTO: bg = autoLevel_ ? Theme::COL_OK_DIM : Theme::COL_PANEL2; lbl = autoLevel_ ? "Auto ON" : "Auto OFF"; break;
        case HB_SPOT: bg = spotViewMode() == 2 ? Theme::COL_PANEL2 : Theme::COL_ACCENT_DIM; lbl = spotViewLabel(); break;
        case HB_LIST: bg = showList_ ? Theme::COL_ACCENT_DIM : Theme::COL_PANEL2; lbl = T("Lista", "List"); break;
      }
      c.fillRoundRect(r.x, r.y, r.w, r.h, 8, bg);
      if (i != HB_GAIN_LBL) c.drawRoundRect(r.x, r.y, r.w, r.h, 8, Theme::COL_BORDER);
      if (i != HB_GAIN_LBL) KeyNav::add(r.x, r.y, r.w, r.h);   // v2.28
      c.setTextColor(connected || i != HB_SCOPE ? Theme::COL_TEXT : Theme::COL_TEXT_DIM);
      c.setTextSize(Theme::TXT_SMALL);
      int tw = c.textWidth(lbl);
      if (tw > r.w - 8) { Theme::drawFit(c, lbl, r.x + 4, r.y + (r.h - c.fontHeight()) / 2, r.w - 8); }
      else c.drawString(lbl, r.x + (r.w - tw) / 2, r.y + (r.h - c.fontHeight()) / 2);
    }
  }

  // ======================= DATI SCOPE =======================================
  static const int RAW_MAX = icom705::SCOPE_MAX;
  uint8_t raw_[RAW_MAX];
  uint8_t lvl_[RAW_MAX];     // livello normalizzato 0-255 (dopo auto-livello/guadagno)
  float   avg_[RAW_MAX];     // traccia spettro mediata
  int     rawLen_ = 0;
  uint32_t lastSeq_ = 0;
  float floor_ = 20.0f;      // rumore di fondo stimato (unita' radio 0-160)

  // velocita' sweep misurata -> righe di waterfall per sweep
  uint32_t rateCount_ = 0; unsigned long rateT0_ = 0; float sweepsPerSec_ = 10.0f;

  bool pollScope() {
    uint32_t seq = icom_->scopeSeq();
    if (seq == lastSeq_) return false;
    uint32_t delta = seq - lastSeq_;
    lastSeq_ = seq;
    int n = icom_->scopeData(raw_, RAW_MAX);
    if (n <= 0) return false;
    bool lenChanged = (n != rawLen_);
    rawLen_ = n;

    // misura sweep/s (per decidere 1 o 2 righe per sweep)
    rateCount_ += (delta < 50 ? delta : 1);
    unsigned long now = millis();
    if (rateT0_ == 0) rateT0_ = now;
    if (now - rateT0_ >= 2000) {
      sweepsPerSec_ = rateCount_ * 1000.0f / (float) (now - rateT0_);
      rateCount_ = 0; rateT0_ = now;
    }

    // rumore di fondo: 20o percentile dello sweep, mediato nel tempo
    if (autoLevel_) {
      uint16_t hist[256] = {0};
      for (int i = 0; i < n; i++) hist[raw_[i]]++;
      int target = n / 5, acc = 0, p = 0;
      for (p = 0; p < 256; p++) { acc += hist[p]; if (acc >= target) break; }
      floor_ = floor_ * 0.85f + p * 0.15f;
    }

    for (int i = 0; i < n; i++) {
      uint8_t v = norm(raw_[i]);
      lvl_[i] = v;
      avg_[i] = lenChanged ? v : (avg_[i] * 0.55f + v * 0.45f);
    }

    if (wfBuf_) {
      int rows = (sweepsPerSec_ >= 14.0f) ? 1 : 2;
      for (int r = 0; r < rows; r++) pushWaterfallRow();
    }
    return true;
  }

  // Livello radio (0-160 circa per la famiglia IC-7300/705) -> 0-255
  uint8_t norm(uint8_t raw) const {
    float v;
    if (autoLevel_) v = 28.0f + ((float) raw - floor_) * 3.0f * gain_;
    else            v = (float) raw * 1.6f * gain_;
    if (v < 0) v = 0;
    if (v > 255) v = 255;
    return (uint8_t) v;
  }

  // Livello interpolato alla colonna x di una larghezza w
  int levelAt(const uint8_t *src, int x, int w) const {
    if (rawLen_ <= 1) return rawLen_ == 1 ? src[0] : 0;
    float pos = (float) x * (rawLen_ - 1) / (float) (w > 1 ? w - 1 : 1);
    int i = (int) pos; float t = pos - i;
    if (i >= rawLen_ - 1) return src[rawLen_ - 1];
    return (int) (src[i] + (src[i + 1] - src[i]) * t);
  }
  float avgAt(int x, int w) const {
    if (rawLen_ <= 1) return rawLen_ == 1 ? avg_[0] : 0;
    float pos = (float) x * (rawLen_ - 1) / (float) (w > 1 ? w - 1 : 1);
    int i = (int) pos; float t = pos - i;
    if (i >= rawLen_ - 1) return avg_[rawLen_ - 1];
    return avg_[i] + (avg_[i + 1] - avg_[i]) * t;
  }

  // ======================= WATERFALL (buffer circolare) =====================
  uint16_t *wfBuf_ = nullptr;   // swap565, wfW_*wfH_
  int wfW_ = 0, wfH_ = 0, wfHead_ = 0;
  uint16_t lut_[256];

  void buildLut() {
    struct Stop { int at; uint8_t r, g, b; };
    static const Stop s[] = {
      {0, 0, 4, 16}, {35, 0, 22, 90}, {80, 0, 70, 200}, {120, 0, 180, 240},
      {160, 70, 240, 150}, {195, 240, 240, 0}, {225, 255, 130, 0}, {255, 255, 30, 30},
    };
    const int n = sizeof(s) / sizeof(s[0]);
    for (int v = 0; v < 256; v++) {
      int k = 0;
      while (k < n - 2 && v > s[k + 1].at) k++;
      float t = (float) (v - s[k].at) / (float) (s[k + 1].at - s[k].at);
      t = constrain(t, 0.0f, 1.0f);
      uint8_t r = s[k].r + (s[k + 1].r - s[k].r) * t;
      uint8_t g = s[k].g + (s[k + 1].g - s[k].g) * t;
      uint8_t b = s[k].b + (s[k + 1].b - s[k].b) * t;
      uint16_t c = ((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3);
      lut_[v] = (uint16_t) ((c >> 8) | (c << 8));   // swap565 = formato nativo del canvas
    }
  }

  void ensureWaterfall(int w, int h) {
    w = constrain(w, 20, 1600);
    h = constrain(h, 20, 700);
    if (wfBuf_ && w == wfW_ && h == wfH_) return;
    if (wfBuf_) { heap_caps_free(wfBuf_); wfBuf_ = nullptr; }
    wfBuf_ = (uint16_t *) heap_caps_malloc((size_t) w * h * 2, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (!wfBuf_) { wfW_ = wfH_ = 0; return; }
    wfW_ = w; wfH_ = h; wfHead_ = 0;
    clearWaterfall();
  }

  void clearWaterfall() {
    if (!wfBuf_) return;
    uint16_t c = lut_[0];
    for (int i = 0; i < wfW_ * wfH_; i++) wfBuf_[i] = c;
  }

  // La riga piu' recente sta a wfHead_; a schermo si va da wfHead_ in giu'.
  void pushWaterfallRow() {
    wfHead_ = (wfHead_ - 1 + wfH_) % wfH_;
    uint16_t *row = wfBuf_ + (size_t) wfHead_ * wfW_;
    for (int x = 0; x < wfW_; x++) row[x] = lut_[levelAt(lvl_, x, wfW_)];
  }

  void drawWaterfall(M5Canvas &c, bool span, double lo, double hi) {
    const Rect &r = wfR_;
    if (wfBuf_ && wfW_ == r.w) {
      int h = wfH_ < r.h ? wfH_ : r.h;
      int first = wfH_ - wfHead_;              // righe wfHead_..wfH_-1
      if (first > h) first = h;
      c.pushImage(r.x, r.y, wfW_, first, (const lgfx::swap565_t *) (wfBuf_ + (size_t) wfHead_ * wfW_));
      if (h - first > 0)
        c.pushImage(r.x, r.y + first, wfW_, h - first, (const lgfx::swap565_t *) wfBuf_);
    } else {
      c.fillRect(r.x, r.y, r.w, r.h, Theme::COL_PANEL_BG);
    }
    if (!span) return;

    // bordi banda passante (tratteggiati) + VFO
    double pbLo, pbHi;
    if (passband(pbLo, pbHi)) {
      int x1 = xOf(pbLo, lo, hi, r), x2 = xOf(pbHi, lo, hi, r);
      for (int y = r.y; y < r.y + r.h; y += 8) {
        if (x1 >= r.x && x1 < r.x + r.w) c.drawFastVLine(x1, y, 4, Theme::COL_ACCENT2);
        if (x2 >= r.x && x2 < r.x + r.w) c.drawFastVLine(x2, y, 4, Theme::COL_ACCENT2);
      }
    }
    // spot cluster: triangolino in cima al waterfall
    if (cluster_) {
      for (const ClusterSpot &s : cluster_->spots()) {
        if (!spotViewVisible(s)) continue;
        double hz = s.freqKHz * 1000.0;
        if (hz < lo || hz > hi) continue;
        int sx = xOf(hz, lo, hi, r);
        c.fillTriangle(sx, r.y + 10, sx - 5, r.y, sx + 5, r.y, spotColor(s));
      }
    }
  }

  // ======================= SPETTRO ==========================================
  void drawSpectrum(M5Canvas &c, bool span, double lo, double hi) {
    const Rect &r = specR_;
    c.fillRect(r.x, r.y, r.w, r.h, 0x05080C);

    // banda passante evidenziata (sotto a tutto)
    double pbLo, pbHi;
    if (span && passband(pbLo, pbHi)) {
      int x1 = xOf(pbLo, lo, hi, r), x2 = xOf(pbHi, lo, hi, r);
      x1 = max(x1, r.x);
      x2 = min(x2, r.x + r.w);
      if (x2 > x1) c.fillRect(x1, r.y, x2 - x1, r.h, 0x2A2014);
    }

    // griglia orizzontale
    for (int k = 1; k < 4; k++) {
      int gy = r.y + r.h * k / 4;
      for (int gx = r.x; gx < r.x + r.w; gx += 6) c.drawFastHLine(gx, gy, 2, 0x1C2A36);
    }
    // griglia verticale (stessi passi della scala)
    if (span) {
      double step = gridStep(hi - lo);
      for (double f = ceil(lo / step) * step; f <= hi; f += step) {
        int gx = xOf(f, lo, hi, r);
        for (int gy = r.y; gy < r.y + r.h; gy += 6) c.drawFastVLine(gx, gy, 2, 0x1C2A36);
      }
    }

    // area piena + traccia
    if (rawLen_ > 0) {
      int prevY = -1;
      for (int x = 0; x < r.w; x++) {
        float v = avgAt(x, r.w);
        int py = r.y + r.h - 1 - (int) (v * (r.h - 2) / 255.0f);
        int fillH = r.y + r.h - py;
        if (fillH > 0) c.drawFastVLine(r.x + x, py, fillH, 0x0F4C78);
        if (prevY >= 0) c.drawLine(r.x + x - 1, prevY, r.x + x, py, 0x9FE4FF);
        prevY = py;
      }
    }

    // marcatore VFO
    if (span) {
      double vfo = icom_->frequencyHz();
      if (vfo >= lo && vfo <= hi) {
        int vx = xOf(vfo, lo, hi, r);
        c.drawFastVLine(vx, r.y, r.h, Theme::COL_ERR);
        c.drawFastVLine(vx, wfR_.y, 6, Theme::COL_ERR);
      }
      // v2.15: in split, frequenza di TX (VFO non selezionato) in giallo
      double tx = icom_->otherFreqHz();
      if (icom_->splitOn() == 1 && tx >= lo && tx <= hi) {
        int tx_x = xOf(tx, lo, hi, r);
        for (int gy = r.y; gy < r.y + r.h; gy += 4) c.drawFastVLine(tx_x, gy, 2, Theme::COL_WARN);
        c.setTextSize(Theme::TXT_SMALL);
        c.setTextColor(Theme::COL_WARN);
        c.drawString("TX", tx_x + 3, r.y + r.h - c.fontHeight() - 3);
      }
      drawSpotLabels(c, lo, hi);
    }
    c.drawRect(r.x, r.y, r.w, r.h, Theme::COL_BORDER);
  }

  void drawSpotLabels(M5Canvas &c, double lo, double hi) {
    if (!cluster_) return;
    const Rect &r = specR_;
    int usedX[16]; int nUsed = 0;
    c.setTextSize(Theme::TXT_SMALL);
    for (const ClusterSpot &s : cluster_->spots()) {
      if (!spotViewVisible(s)) continue;
      double hz = s.freqKHz * 1000.0;
      if (hz < lo || hz > hi) continue;
      int sx = xOf(hz, lo, hi, r);
      uint32_t col = spotColor(s);
      c.fillTriangle(sx, r.y + 9, sx - 5, r.y, sx + 5, r.y, col);
      bool free = nUsed < 16;
      for (int k = 0; k < nUsed && free; k++) if (abs(usedX[k] - sx) < 90) free = false;
      if (!free) continue;
      usedX[nUsed++] = sx;
      int tw = c.textWidth(s.call);
      int tx = sx - tw / 2;
      if (tx < r.x + 2) tx = r.x + 2;
      if (tx + tw > r.x + r.w - 2) tx = r.x + r.w - 2 - tw;
      c.fillRect(tx - 2, r.y + 11, tw + 4, c.fontHeight() + 2, 0x05080C);
      c.setTextColor(col);
      c.drawString(s.call, tx, r.y + 12);
    }
  }

  void drawScale(M5Canvas &c, bool span, double lo, double hi) {
    const Rect &r = scaleR_;
    c.fillRect(r.x, r.y, r.w, r.h, Theme::COL_PANEL_BG);
    if (!span) return;
    double step = gridStep(hi - lo);
    int dec = (step >= 1000.0) ? 3 : 4;
    c.setTextSize(Theme::TXT_SMALL);
    c.setTextColor(Theme::COL_TEXT_DIM);
    int lastEnd = -1000;
    for (double f = ceil(lo / step) * step; f <= hi; f += step) {
      int gx = xOf(f, lo, hi, specR_);
      c.drawFastVLine(gx, r.y, 5, Theme::COL_TEXT_DIM);
      String s = String(f / 1e6, dec);
      int tw = c.textWidth(s);
      int tx = gx - tw / 2;
      if (tx < r.x || tx + tw > r.x + r.w || tx < lastEnd + 10) continue;
      c.drawString(s, tx, r.y + 6);
      lastEnd = tx + tw;
    }
  }

  static double gridStep(double spanHz) {
    static const double steps[] = {100, 200, 500, 1000, 2000, 2500, 5000, 10000, 20000, 25000, 50000, 100000, 200000};
    double target = spanHz / 8.0;
    for (double s : steps) if (s >= target) return s;
    return 200000;
  }

  static int xOf(double hz, double lo, double hi, const Rect &r) {
    return r.x + (int) ((hz - lo) / (hi - lo) * r.w);
  }

  static uint32_t spotColor(const ClusterSpot &s) {
    return s.isPota ? Theme::COL_OK : (s.isSota ? Theme::COL_WARN : Theme::COL_TEXT);
  }

  // Finestra mostrata dalla radio. v2.14: in modo Center il secondo campo e'
  // il SEMI-span (+/-), come nella CI-V Reference Guide (es. +/-25 kHz).
  bool currentSpan(double &lo, double &hi) {
    if (rawLen_ <= 0) return false;
    double f1 = icom_->scopeCenterOrLoHz(), f2 = icom_->scopeSpanOrHiHz();
    if (icom_->scopeMode() == 0 || icom_->scopeMode() == 2) { lo = f1 - f2; hi = f1 + f2; }
    else { lo = f1; hi = f2; }
    return hi > lo;
  }

  // Banda passante approssimata (larghezze di fabbrica FIL1/2/3 del 705)
  bool passband(double &a, double &b) {
    double f = icom_->frequencyHz();
    if (f <= 0) return false;
    int m = icom_->modeCode(), fil = icom_->filterCode();
    if (fil < 1 || fil > 3) fil = 2;
    static const int ssb[3] = {3000, 2400, 1800}, cw[3] = {1200, 500, 250},
                     am[3] = {9000, 6000, 3000}, fm[3] = {15000, 10000, 7000},
                     rtty[3] = {2400, 500, 250};
    switch (m) {
      case 0x00: a = f - 50 - ssb[fil - 1]; b = f - 50; return true;            // LSB
      case 0x01: a = f + 50; b = f + 50 + ssb[fil - 1]; return true;            // USB
      case 0x03: case 0x07: a = f - cw[fil - 1] / 2.0; b = f + cw[fil - 1] / 2.0; return true;
      case 0x04: case 0x08: a = f - rtty[fil - 1] / 2.0; b = f + rtty[fil - 1] / 2.0; return true;
      case 0x02: a = f - am[fil - 1] / 2.0; b = f + am[fil - 1] / 2.0; return true;
      case 0x05: a = f - fm[fil - 1] / 2.0; b = f + fm[fil - 1] / 2.0; return true;
    }
    return false;
  }

  // ======================= ELENCO SPOT (opzionale) ===========================
  void drawSpotList(M5Canvas &c, const Rect &r) {
    c.fillRoundRect(r.x, r.y, r.w, r.h, 8, Theme::COL_PANEL_BG);
    c.drawRoundRect(r.x, r.y, r.w, r.h, 8, Theme::COL_BORDER);
    c.setTextSize(Theme::TXT_SMALL);
    c.setTextColor(Theme::COL_ACCENT);
    c.drawString(T("Spot Cluster", "Cluster spots"), r.x + 8, r.y + 8);
    const std::vector<ClusterSpot> &spots = cluster_->spots();
    const int rowH = 24;
    int y = r.y + 34, shown = 0;
    for (size_t i = 0; i < spots.size() && y + rowH <= r.y + r.h; i++) {
      const ClusterSpot &s = spots[i];
      if (!spotViewVisible(s)) continue;
      c.setTextColor(spotColor(s));
      Theme::drawFit(c, String(s.freqKHz, 1) + " " + s.call, r.x + 8, y, r.w - 16);
      y += rowH; shown++;
    }
    if (!shown) { c.setTextColor(Theme::COL_TEXT_DIM); c.drawString(T("(nessuno spot)", "(no spots)"), r.x + 8, y); }
  }

  // ======================= BARRA RADIO =======================================
  static constexpr int kSteps[] = {10, 50, 100, 500, 1000, 5000, 10000};
  int stepIdx_ = 2;   // 100 Hz
  int stepHz() const { return kSteps[stepIdx_]; }

  double pendingFreq_ = 0; unsigned long lastTuneMs_ = 0;
  void setFreq(double f) {
    if (f < 30000) return;
    pendingFreq_ = f; lastTuneMs_ = millis();
    icom_->setFrequencyHz(f);
    icom_->requestFrequency();
  }
  void tuneBy(int d) {
    double base = (millis() - lastTuneMs_ < 1000 && pendingFreq_ > 0) ? pendingFreq_ : icom_->frequencyHz();
    if (base <= 0) return;
    base = floor(base / stepHz() + 0.5) * stepHz();   // si allinea al passo, come la manopola del 705
    setFreq(base + d);
  }
  double shownFreq() const {
    return (millis() - lastTuneMs_ < 600 && pendingFreq_ > 0) ? pendingFreq_ : icom_->frequencyHz();
  }

  static String fmtFreq(double hz) {
    if (hz <= 0) return "---.---.---";
    uint32_t h = (uint32_t) (hz + 0.5);
    char b[24];
    snprintf(b, sizeof(b), "%lu.%03lu.%03lu", (unsigned long) (h / 1000000), (unsigned long) (h / 1000 % 1000), (unsigned long) (h % 1000));
    return String(b);
  }

  static const char *modeStr(int m) {
    switch (m) {
      case 0x00: return "LSB"; case 0x01: return "USB"; case 0x02: return "AM";
      case 0x03: return "CW";  case 0x04: return "RTTY"; case 0x05: return "FM";
      case 0x07: return "CW-R"; case 0x08: return "RTTY-R"; case 0x17: return "DV";
    }
    return "---";
  }

  void drawBtn(M5Canvas &c, const Rect &r, const String &lbl, uint32_t bg, uint32_t fg = Theme::COL_TEXT, float sz = Theme::TXT_BODY) {
    c.fillRoundRect(r.x, r.y, r.w, r.h, 8, bg);
    c.drawRoundRect(r.x, r.y, r.w, r.h, 8, Theme::COL_BORDER);
    KeyNav::add(r.x, r.y, r.w, r.h);   // v2.28
    c.setTextSize(sz);
    c.setTextColor(fg);
    int tw = c.textWidth(lbl);
    if (tw > r.w - 8) Theme::drawFit(c, lbl, r.x + 4, r.y + (r.h - c.fontHeight()) / 2, r.w - 8);
    else c.drawString(lbl, r.x + (r.w - tw) / 2, r.y + (r.h - c.fontHeight()) / 2);
  }

  void drawChip(M5Canvas &c, const Rect &r, const char *title, const String &val, bool active) {
    c.fillRoundRect(r.x, r.y, r.w, r.h, 8, active ? Theme::COL_ACCENT_DIM : Theme::COL_PANEL2);
    c.drawRoundRect(r.x, r.y, r.w, r.h, 8, active ? Theme::COL_ACCENT : Theme::COL_BORDER);
    KeyNav::add(r.x, r.y, r.w, r.h);   // v2.28
    c.setTextSize(Theme::TXT_SMALL);
    c.setTextColor(Theme::COL_TEXT_DIM);
    c.drawString(title, r.x + 8, r.y + 4);
    c.setTextSize(Theme::TXT_BODY);
    c.setTextColor(Theme::COL_TEXT);
    Theme::drawFit(c, val, r.x + 8, r.y + r.h - c.fontHeight() - 6, r.w - 12);
  }

  void drawRadioBar(M5Canvas &c) {
    c.fillRoundRect(barR_.x - 6, barR_.y - 6, barR_.w + 12, barR_.h + 8, 10, Theme::COL_PANEL_BG);
    bool conn = icom_ && icom_->isConnected();
    uint32_t dimBg = Theme::COL_PANEL2;

    drawBtn(c, tuneDn_, "<", dimBg);
    drawBtn(c, tuneUp_, ">", dimBg);
    // frequenza grande
    c.fillRoundRect(freqR_.x, freqR_.y, freqR_.w, freqR_.h, 8, 0x05080C);
    c.drawRoundRect(freqR_.x, freqR_.y, freqR_.w, freqR_.h, 8, Theme::COL_BORDER);
    String fs = conn ? fmtFreq(shownFreq()) : String("---.---.---");
    float sz = Theme::TXT_HUGE;
    c.setTextSize(sz);
    while (c.textWidth(fs) > freqR_.w - 16 && sz > 1.0f) { sz -= 0.2f; c.setTextSize(sz); }
    c.setTextColor(Theme::COL_ACCENT);
    c.drawString(fs, freqR_.x + (freqR_.w - c.textWidth(fs)) / 2, freqR_.y + (freqR_.h - c.fontHeight()) / 2);

    String st = stepHz() >= 1000 ? String(String(stepHz() / 1000) + " kHz") : String(String(stepHz()) + " Hz");
    drawChip(c, stepR_, T("PASSO", "STEP"), st, popup_ == POP_STEP);

    if (meterR_.w > 0) drawSMeter(c, meterR_);

    // tasti
    int m = icom_->modeCode();
    int fil = icom_->filterCode();
    drawChip(c, chip_[CH_MODE], T("MODO", "MODE"), modeStr(m), popup_ == POP_MODE);
    drawChip(c, chip_[CH_FIL], T("FILTRO", "FILTER"), (fil >= 1 && fil <= 3) ? String(String("FIL") + String(fil)) : String("---"), false);
    drawChip(c, chip_[CH_SPAN], "SPAN", spanStr(), popup_ == POP_SPAN);
    int agc = icom_->agcCode();
    drawChip(c, chip_[CH_AGC], "AGC", agc == 1 ? "FAST" : agc == 2 ? "MID" : agc == 3 ? "SLOW" : "---", popup_ == POP_AGC);
    drawChip(c, chip_[CH_PRE], "PRE/ATT", preStr(), popup_ == POP_PRE);
    int nb = icom_->nbOn(), nr = icom_->nrOn();
    drawChip(c, chip_[CH_NB], "NB", nb < 0 ? "---" : (nb ? "ON" : "OFF"), nb == 1);
    drawChip(c, chip_[CH_NR], "NR", nr < 0 ? "---" : (nr ? "ON" : "OFF"), nr == 1);
    int pw = icom_->rfPowerCached();
    int sp = icom_->splitOn(), vs = icom_->vfoSel();
    drawChip(c, chip_[CH_SPLIT], "SPLIT", sp < 0 ? "---" : (sp ? "ON" : "OFF"), sp == 1);
    drawChip(c, chip_[CH_VFO], "VFO", vs < 0 ? "A / B" : (vs ? "B" : "A"), false);
    drawChip(c, chip_[CH_AEQB], T("COPIA", "COPY"), "A = B", false);
    drawChip(c, chip_[CH_VFO2], sp == 1 ? "TX (SPLIT)" : T("ALTRO VFO", "OTHER VFO"), fmtFreq(icom_->otherFreqHz()), sp == 1);
    drawChip(c, chip_[CH_PWR], T("POTENZA", "POWER"), pw < 0 ? String("---") : String(String((pw * 100 + 127) / 255) + "%"), popup_ == POP_PWR);
  }

  String spanStr() {
    if (icom_->scopeMode() != 0 && icom_->scopeMode() != 2) return rawLen_ > 0 ? "FIX" : "---";
    double s = icom_->scopeSpanOrHiHz();
    if (s <= 0 || rawLen_ == 0) return "---";
    String v = (s >= 1000) ? String(String(s / 1000.0, (s < 10000 && fmod(s, 1000) != 0) ? 1 : 0) + "k") : String((int) s);
    return String("+/-") + v;
  }
  String preStr() {
    if (icom_->attCode() > 0) return "ATT";
    int p = icom_->preampCode();
    if (p == 1) return "P.AMP1";
    if (p == 2) return "P.AMP2";
    if (p == 0) return "OFF";
    return "---";
  }

  void drawSMeter(M5Canvas &c, const Rect &r) {
    c.fillRoundRect(r.x, r.y, r.w, r.h, 8, 0x05080C);
    c.drawRoundRect(r.x, r.y, r.w, r.h, 8, Theme::COL_BORDER);
    int raw = icom_->sMeterRaw();
    String txt = "S-";
    if (raw >= 0) {
      if (raw <= 120) txt = "S" + String(raw * 9 / 120);
      else txt = "S9+" + String((raw - 120) * 60 / 121);
    }
    c.setTextSize(Theme::TXT_BODY);
    c.setTextColor(Theme::COL_TEXT);
    int tw = c.textWidth("S9+60") + 12;
    c.drawString(txt, r.x + 10, r.y + (r.h - c.fontHeight()) / 2);
    int bx = r.x + tw, bw = r.w - tw - 12, by = r.y + 10, bh = 16;
    if (bw < 40) return;
    c.fillRect(bx, by, bw, bh, 0x101820);
    if (raw > 0) {
      int fillW = (int) ((long) bw * (raw > 241 ? 241 : raw) / 241);
      int s9 = bw * 120 / 241;
      c.fillRect(bx, by, fillW < s9 ? fillW : s9, bh, Theme::COL_OK);
      if (fillW > s9) c.fillRect(bx + s9, by, fillW - s9, bh, Theme::COL_ERR);
    }
    c.setTextSize(Theme::TXT_SMALL);
    c.setTextColor(Theme::COL_TEXT_DIM);
    static const int marks[] = {1, 3, 5, 7, 9};
    for (int k : marks) {
      int mx = bx + (int) ((long) bw * (k * 120 / 9) / 241);
      c.drawFastVLine(mx, by + bh, 4, Theme::COL_TEXT_DIM);
      c.drawString(String(k), mx - 4, by + bh + 6);
    }
    static const int db[] = {20, 40, 60};
    for (int d : db) {
      int mx = bx + (int) ((long) bw * (120 + d * 121 / 60) / 241) - 1;
      c.drawFastVLine(mx, by + bh, 4, Theme::COL_ERR);
      String s = "+" + String(d);
      int tw2 = c.textWidth(s);
      c.drawString(s, d == 60 ? mx - tw2 : mx - tw2 / 2, by + bh + 6);
    }
  }

  // ======================= MENU A COMPARSA ==================================
  enum PopKind { POP_NONE, POP_MODE, POP_SPAN, POP_AGC, POP_PRE, POP_PWR, POP_STEP };
  PopKind popup_ = POP_NONE;
  static const int POP_MAXN = 8;
  Rect popBtn_[POP_MAXN];

  static constexpr uint8_t kModes[] = {0x00, 0x01, 0x03, 0x07, 0x02, 0x05, 0x04, 0x08};
  static constexpr int kSpans[] = {2500, 5000, 10000, 25000, 50000, 100000, 250000, 500000};
  static constexpr int kPwr[] = {5, 10, 25, 50, 75, 100};

  int popupCount() const {
    switch (popup_) {
      case POP_MODE: return 8; case POP_SPAN: return 8; case POP_AGC: return 3;
      case POP_PRE: return 4; case POP_PWR: return 6; case POP_STEP: return 7;
      default: return 0;
    }
  }
  String popupLabel(int i) const {
    switch (popup_) {
      case POP_MODE: return modeStr(kModes[i]);
      case POP_SPAN: {
        String v = (kSpans[i] % 1000) ? String(kSpans[i] / 1000.0, 1) : String(kSpans[i] / 1000);
        return String("+/-") + v + "k";
      }
      case POP_AGC: { static const char *a[] = {"FAST", "MID", "SLOW"}; return a[i]; }
      case POP_PRE: { static const char *p[] = {"OFF", "P.AMP1", "P.AMP2", "ATT 20dB"}; return p[i]; }
      case POP_PWR: return String(kPwr[i]) + "%";
      case POP_STEP: return kSteps[i] >= 1000 ? String(String(kSteps[i] / 1000) + " kHz") : String(String(kSteps[i]) + " Hz");
      default: return "";
    }
  }
  const char *popupTitle() const {
    switch (popup_) {
      case POP_MODE: return T("Modo", "Mode"); case POP_SPAN: return T("Span scope (modo Center)", "Scope span (Center mode)");
      case POP_AGC: return "AGC"; case POP_PRE: return T("Preamplificatore / Attenuatore", "Preamp / Attenuator");
      case POP_PWR: return T("Potenza RF", "RF power"); case POP_STEP: return T("Passo di sintonia", "Tuning step");
      default: return "";
    }
  }
  bool popupActive(int i) const {
    switch (popup_) {
      case POP_MODE: return icom_->modeCode() == kModes[i];
      case POP_AGC: return icom_->agcCode() == i + 1;
      case POP_PRE: return (i == 3) ? icom_->attCode() > 0 : (icom_->attCode() <= 0 && icom_->preampCode() == i);
      case POP_STEP: return stepIdx_ == i;
      case POP_SPAN: return (int) icom_->scopeSpanOrHiHz() == kSpans[i];
      default: return false;
    }
  }

  void drawPopup(M5Canvas &c) {
    KeyNav::overlay();   // v2.28: menu aperto -> il focus resta sulle sue voci
    int n = popupCount();
    int perRow = n <= 4 ? n : (barR_.w >= 760 ? n : (n + 1) / 2);
    int rows = (n + perRow - 1) / perRow;
    const int bh = 60, g = 10;
    int ph = 50 + rows * (bh + g);
    Rect p = {barR_.x, barR_.y - ph - 12, barR_.w, ph};
    c.fillRoundRect(p.x, p.y, p.w, p.h, 10, Theme::COL_SIDEBAR_BG);
    c.drawRoundRect(p.x, p.y, p.w, p.h, 10, Theme::COL_ACCENT2);
    c.setTextSize(Theme::TXT_SMALL);
    c.setTextColor(Theme::COL_ACCENT2);
    c.drawString(popupTitle(), p.x + 14, p.y + 12);
    int bw = (p.w - 28 - (perRow - 1) * g) / perRow;
    for (int i = 0; i < n; i++) {
      int r = i / perRow, k = i % perRow;
      popBtn_[i] = {p.x + 14 + k * (bw + g), p.y + 40 + r * (bh + g), bw, bh};
      bool act = popupActive(i);
      drawBtn(c, popBtn_[i], popupLabel(i), act ? Theme::COL_ACCENT_DIM : Theme::COL_PANEL2, act ? Theme::COL_ACCENT : Theme::COL_TEXT);
    }
  }

  void applyPopup(int i) {
    switch (popup_) {
      case POP_MODE: {
        int fil = icom_->filterCode(); if (fil < 1 || fil > 3) fil = 1;
        icom_->setModeFilter(kModes[i], (uint8_t) fil);
        break;
      }
      case POP_SPAN: icom_->setScopeSpanHalfHz(kSpans[i]); break;
      case POP_AGC:  icom_->setFunc16(0x12, (uint8_t) (i + 1)); break;
      case POP_PRE:
        if (i == 3) { icom_->setFunc16(0x02, 0); icom_->setAtt(0x20); }
        else        { icom_->setAtt(0x00); icom_->setFunc16(0x02, (uint8_t) i); }
        break;
      case POP_PWR:  icom_->setRfPowerLevel(kPwr[i] * 255 / 100); icom_->requestRfPowerQuiet(); break;
      case POP_STEP: stepIdx_ = i; break;
      default: break;
    }
  }

  // ======================= LETTURE PERIODICHE DALLA RADIO ====================
  // S-meter ogni giro (250 ms), piu' UNA delle altre letture a rotazione: cosi'
  // la barra resta allineata anche ai cambi fatti a mano sul 705, senza
  // intasare il CI-V (circa 8 richieste al secondo).
  // ---- v2.27: diagnostica delle pause del waterfall (segnalate dall'utente: ~5 s di
  // movimento e 1-2 s fermo). Ogni 2 s: sweep completi ricevuti, pausa piu' lunga tra due
  // sweep, pacchetti CI-V arrivati dalla radio, pezzi di scope, giro piu' lungo del
  // programma (tempo tra due chiamate a draw()). Se la pausa e' lunga ma il giro no, la
  // radio/rete smette di mandare; se il giro e' lungo, e' il Tab5 che resta occupato.
  // Stampato anche sul monitor seriale. Da togliere quando la causa e' trovata.
  unsigned long dgWin0_ = 0, dgLastCall_ = 0, dgLastSweep_ = 0;
  uint32_t dgSweeps_ = 0, dgPkt0_ = 0, dgPart0_ = 0, dgLoopMax_ = 0, dgGapMax_ = 0;
  String dgText_;
  void diagTick(bool newData) {
    unsigned long now = millis();
    if (dgLastCall_ && now - dgLastCall_ > dgLoopMax_) dgLoopMax_ = now - dgLastCall_;
    dgLastCall_ = now;
    if (newData) {
      if (dgLastSweep_ && now - dgLastSweep_ > dgGapMax_) dgGapMax_ = now - dgLastSweep_;
      dgLastSweep_ = now;
      dgSweeps_++;
    }
    if (dgWin0_ == 0) { dgWin0_ = now; dgPkt0_ = icom705::serPkts(); dgPart0_ = icom705::scopeParts(); return; }
    if (now - dgWin0_ < 2000) return;
    float sec = (now - dgWin0_) / 1000.0f;
    uint32_t pk = icom705::serPkts() - dgPkt0_, pa = icom705::scopeParts() - dgPart0_;
    char b[160];
    snprintf(b, sizeof(b), "diag  sweep/s %.1f  pausa max %lums  pacchetti/s %.0f  pezzi/s %.0f  giro max %lums",
             dgSweeps_ / sec, (unsigned long) dgGapMax_, pk / sec, pa / sec, (unsigned long) dgLoopMax_);
    dgText_ = b;
    Serial.println(b);
    dgWin0_ = now; dgPkt0_ = icom705::serPkts(); dgPart0_ = icom705::scopeParts();
    dgSweeps_ = 0; dgLoopMax_ = 0; dgGapMax_ = 0;
    dirty_ = true;
  }
  void drawDiag(M5Canvas &canvas) {
    if (!dgText_.length()) return;
    canvas.setTextSize(Theme::TXT_SMALL);
    int w = canvas.textWidth(dgText_) + 12, h = canvas.fontHeight() + 6;
    int x = wfR_.x + wfR_.w - w - 4, y = wfR_.y + wfR_.h - h - 4;
    canvas.fillRect(x, y, w, h, 0x000000);
    canvas.setTextColor(Theme::COL_WARN);
    canvas.drawString(dgText_, x + 6, y + 3);
  }

  unsigned long lastPollMs_ = 0;
  int pollIdx_ = 0;
  void pollRadio() {
    unsigned long now = millis();
    if (now - lastPollMs_ < 250) return;
    lastPollMs_ = now;
    icom_->requestSMeter();
    switch (pollIdx_) {
      case 0: icom_->requestMode(); break;
      case 1: icom_->requestFunc16(0x12); break;   // AGC
      case 2: icom_->requestFunc16(0x02); break;   // preamp
      case 3: icom_->requestAtt(); break;
      case 4: icom_->requestFunc16(0x22); break;   // NB
      case 5: icom_->requestFunc16(0x40); break;   // NR
      case 6: icom_->requestRfPowerQuiet(); break;
      case 7: icom_->requestFrequency(); break;
      case 8: icom_->requestSplit(); break;
      case 9: icom_->requestOtherFreq(); break;
    }
    pollIdx_ = (pollIdx_ + 1) % 10;
  }

  uint32_t radioSignature(bool connected) {
    if (!connected) return 0;
    uint32_t h = (uint32_t) (icom_->frequencyHz() / 10.0);
    h = h * 31 + (uint32_t) icom_->modeCode();
    h = h * 31 + (uint32_t) icom_->filterCode();
    h = h * 31 + (uint32_t) icom_->agcCode();
    h = h * 31 + (uint32_t) icom_->preampCode();
    h = h * 31 + (uint32_t) icom_->attCode();
    h = h * 31 + (uint32_t) icom_->nbOn();
    h = h * 31 + (uint32_t) icom_->nrOn();
    h = h * 31 + (uint32_t) icom_->rfPowerCached();
    h = h * 31 + (uint32_t) (icom_->sMeterRaw() / 4);
    h = h * 31 + (uint32_t) icom_->splitOn();
    h = h * 31 + (uint32_t) icom_->vfoSel();
    h = h * 31 + (uint32_t) (icom_->otherFreqHz() / 10.0);
    return h;
  }
};
