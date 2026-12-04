// panel_spectrum_qmx.h - Spettro + Waterfall per la QRP Labs QMX (e il
// RedCorner/uSDX+, se espone la stessa interfaccia audio USB), con
// sovrapposti gli spot Cluster/POTA/SOTA alla loro frequenza - novita'
// v1.16.
//
// A DIFFERENZA del pannello Spettro IC-705 (panel_spectrum.h, v1.06), qui la
// radio NON calcola nulla da sola: manda solo campioni I/Q grezzi via USB
// audio (comando CAT "Q9 1;"), e la FFT la facciamo noi (vedi fft_lite.h e
// il blocco "I/Q USB" in qmx.h per il motore completo e tutte le ipotesi
// *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO *** - formato dei campioni,
// ordine dei canali I/Q, sample rate, assenza di gestione del feedback di
// sincronizzazione). Il disegno (spettro, waterfall, overlay spot) riusa
// quasi parola per parola quello scritto per panel_spectrum.h, perche'
// entrambi espongono i dati nello stesso formato (buffer 0-255 + getter
// "sequence").
//
// Legato concretamente a QmxLink (come CwPanel/SatPanel sono legati a
// Icom705Link): il panadapter I/Q e' una funzione solo della QMX/RedCorner,
// non dell'interfaccia generica RadioLink.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../radio_qmx_link.h"
#include "panel_cluster.h"
#include <vector>

class SpectrumQmxPanel : public Panel {
public:
  // cluster puo' essere nullptr: in quel caso l'overlay spot semplicemente
  // non disegna nulla (niente di specifico da gestire altrove).
  SpectrumQmxPanel(QmxLink *qmx, ClusterPanel *cluster = nullptr)
    : qmx_(qmx), cluster_(cluster) {}

  const char *name() const override { return T("Spettro QMX", "QMX Spectrum"); }

  void onEnter() override {
    if (!waterfall_.getBuffer()) {
      waterfall_.setColorDepth(16);
      waterfall_.createSprite(WF_W, WF_H);
    }
    if (waterfall_.getBuffer()) waterfall_.fillScreen(Theme::COL_PANEL_BG);
    lastSeq_ = 0;
  }

  void onExit() override {
    // Spegne lo streaming I/Q quando si esce dal pannello: non ha senso
    // continuare a occupare banda USB isocrona per dati che nessuno guarda.
    if (iqOn_ && qmx_) qmx_->setIqMode(false);
    iqOn_ = false;
  }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Spettro / Waterfall - QMX", 20, 20);

    bool connected = qmx_ && qmx_->isConnected();
    drawToggle(canvas, connected);

    canvas.setTextSize(Theme::TXT_SMALL);
    if (!connected) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("Radio QMX/RedCorner non collegata (vai in Settaggi).", "QMX/RedCorner not connected (go to Settings)."), 20, 72);
      return;
    }
    if (!qmx_->iqAvailable()) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString(T("Nessuna interfaccia audio I/Q trovata su questo dispositivo USB", "No I/Q audio interface found on this USB device"), 20, 72);
      canvas.drawString(T("(probabile RedCorner/uSDX+ senza scheda audio - solo la QMX/QMX+ ce l'ha).", "(probably a RedCorner/uSDX+ without sound card - only QMX/QMX+ has one)."), 20, 92);
      return;
    }
    if (!iqOn_) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("I/Q spento - tocca \"Accendi I/Q\" per avviarlo.", "I/Q off - tap \"I/Q ON\" to start it."), 20, 72);
      return;
    }

    pollIq();

    int plotX = 20, plotY = 108;
    int plotW = canvas.width() - 40;
    if (plotW > WF_W) plotW = WF_W;         // niente stiramento oltre la risoluzione interna
    int plotH = 150;

    drawFreqAxis(canvas, plotX, plotY - 18, plotW);
    drawSpectrumLine(canvas, plotX, plotY, plotW, plotH);
    drawOverlaySpots(canvas, plotX, plotY, plotW, plotH);

    int wfY = plotY + plotH + 14;
    int wfH = canvas.height() - wfY - 10;
    if (wfH > 20 && waterfall_.getBuffer()) {
      waterfall_.pushSprite(&canvas, plotX, wfY);
    }

    if (g_rawLen_ == 0) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString(T("I/Q acceso ma nessun blocco ancora elaborato (normale nei primi secondi).", "I/Q on but no block processed yet (normal in the first seconds)."), 20, canvas.height() - 24);
    } else if (!qmx_->iqConfirmed()) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString(T("Riscontro \"Q9n;\" non ancora visto - la radio potrebbe non aver accettato il comando.", "No \"Q9n;\" reply seen yet - the radio may not have accepted the command."), 20, canvas.height() - 24);
    }
  }

  void onTouch(int x, int y) override {
    if (hit(x, y, toggleX_, toggleY_, toggleW_, toggleH_)) {
      if (!qmx_ || !qmx_->isConnected() || !qmx_->iqAvailable()) return;
      iqOn_ = !iqOn_;
      qmx_->setIqMode(iqOn_);
      if (iqOn_ && waterfall_.getBuffer()) waterfall_.fillScreen(Theme::COL_PANEL_BG);
    }
  }

private:
  QmxLink *qmx_;
  ClusterPanel *cluster_;
  bool iqOn_ = false;
  uint32_t lastSeq_ = 0;

  // Stessa risoluzione interna fissa di panel_spectrum.h (480x220) -
  // indipendente dalla rotazione/doppio-pannello, ritagliata non stirata.
  static const int WF_W = 480, WF_H = 220;
  M5Canvas waterfall_{};

  // Il buffer qmx::g_iqMag ha IQ_FFT_N=256 bin fissi (vedi qmx.h) - qui non
  // includiamo qmx.h direttamente (lo fa radio_qmx_link.h), quindi usiamo
  // una costante locale identica invece di icom705::SCOPE_MAX (quella e'
  // variabile, questa e' fissa per via della FFT).
  static const int RAW_MAX = 256;
  uint8_t g_raw_[RAW_MAX];
  int     g_rawLen_ = 0;

  static constexpr int toggleX_ = 900, toggleY_ = 20, toggleW_ = 200, toggleH_ = 40;

  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
  }

  void drawToggle(M5Canvas &canvas, bool connected) {
    uint32_t col = !connected ? Theme::COL_SIDEBAR_BG : (iqOn_ ? Theme::COL_OK : Theme::COL_ACCENT_DIM);
    canvas.fillRoundRect(toggleX_, toggleY_, toggleW_, toggleH_, 8, col);
    KeyNav::add(toggleX_, toggleY_, toggleW_, toggleH_);   // v2.28
    canvas.setTextColor(connected ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(iqOn_ ? T("Spegni I/Q", "I/Q OFF") : T("Accendi I/Q", "I/Q ON"), toggleX_ + 14, toggleY_ + 12);
  }

  // Legge l'ultimo blocco FFT pronto (se nuovo) e aggiorna il buffer locale
  // + la riga in cima al waterfall. Chiamato ad ogni draw(): il confronto
  // con lastSeq_ evita di rifare il lavoro se non e' arrivato niente di
  // nuovo dall'ultima volta.
  void pollIq() {
    uint32_t seq = qmx_->iqSeq();
    if (seq == lastSeq_) return;
    lastSeq_ = seq;
    g_rawLen_ = qmx_->iqData(g_raw_, RAW_MAX);
    if (g_rawLen_ <= 0 || !waterfall_.getBuffer()) return;

    // *** DA VERIFICARE: verso di scroll(), stessa ipotesi di panel_spectrum.h ***
    waterfall_.scroll(0, 1);
    for (int x = 0; x < WF_W; x++) {
      int bin = (x * g_rawLen_) / WF_W;
      if (bin >= g_rawLen_) bin = g_rawLen_ - 1;
      waterfall_.drawPixel(x, 0, wfColor(g_raw_[bin]));
    }
  }

  // Stesso gradiente blu -> azzurro accento -> ambra -> rosso di
  // panel_spectrum.h, sugli stessi colori Theme::COL_* della UI.
  static uint32_t wfColor(uint8_t level) {
    struct Stop { uint8_t at; uint32_t col; };
    static const Stop stops[] = {
      {0,   0x0A1420},
      {70,  Theme::COL_ACCENT_DIM},
      {150, Theme::COL_ACCENT},
      {210, Theme::COL_WARN},
      {255, Theme::COL_ERR},
    };
    int n = sizeof(stops) / sizeof(stops[0]);
    for (int i = 0; i < n - 1; i++) {
      if (level >= stops[i].at && level <= stops[i + 1].at) {
        float t = (stops[i + 1].at == stops[i].at) ? 0
                  : (float)(level - stops[i].at) / (float)(stops[i + 1].at - stops[i].at);
        return lerpColor(stops[i].col, stops[i + 1].col, t);
      }
    }
    return stops[n - 1].col;
  }

  static uint32_t lerpColor(uint32_t a, uint32_t b, float t) {
    uint8_t ar = (a >> 16) & 0xFF, ag = (a >> 8) & 0xFF, ab = a & 0xFF;
    uint8_t br = (b >> 16) & 0xFF, bg = (b >> 8) & 0xFF, bb = b & 0xFF;
    uint8_t r = (uint8_t)(ar + (br - ar) * t);
    uint8_t g = (uint8_t)(ag + (bg - ag) * t);
    uint8_t bl = (uint8_t)(ab + (bb - ab) * t);
    return ((uint32_t)r << 16) | ((uint32_t)g << 8) | bl;
  }

  // A differenza del 705 (che manda centro+span o lo/hi via CI-V), qui lo
  // span e' fisso (il sample rate dell'I/Q, vedi qmx.h::iqSampleRateHz -
  // *** DA VERIFICARE ***) e il centro e' semplicemente la frequenza VFO
  // corrente della QMX.
  bool currentSpan(double &loHz, double &hiHz) {
    if (g_rawLen_ <= 0 || !qmx_) return false;
    double center = qmx_->frequencyHz();
    double span = qmx_->iqSampleRateHz();
    if (center <= 0 || span <= 0) return false;
    loHz = center - span / 2.0;
    hiHz = center + span / 2.0;
    return true;
  }

  void drawFreqAxis(M5Canvas &canvas, int x, int y, int w) {
    double lo, hi;
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    if (!currentSpan(lo, hi)) { canvas.drawString(T("(in attesa della radio...)", "(waiting for the radio...)"), x, y); return; }
    canvas.drawString(String(lo / 1e6, 4) + " MHz", x, y);
    String hiS = String(hi / 1e6, 4) + " MHz";
    canvas.drawRightString(hiS, x + w, y);   // v1.90: allineato a destra dal font reale (prima stima fissa 7 px/carattere)
  }

  void drawSpectrumLine(M5Canvas &canvas, int x, int y, int w, int h) {
    canvas.drawRect(x, y, w, h, Theme::COL_ACCENT_DIM);
    if (g_rawLen_ <= 0) return;
    int prevX = -1, prevY = 0;
    for (int sx = 0; sx < w; sx++) {
      int bin = (sx * g_rawLen_) / w;
      if (bin >= g_rawLen_) bin = g_rawLen_ - 1;
      int lvl = g_raw_[bin];                      // 0-255, scala relativa (vedi qmx.h::iqRunFft)
      int py = y + h - 1 - (lvl * (h - 1) / 255);
      if (prevX >= 0) canvas.drawLine(x + prevX, prevY, x + sx, py, Theme::COL_ACCENT);
      prevX = sx; prevY = py;
    }
  }

  void drawOverlaySpots(M5Canvas &canvas, int x, int y, int w, int h) {
    if (!cluster_) return;
    double lo, hi;
    if (!currentSpan(lo, hi)) return;
    for (const ClusterSpot &s : cluster_->spots()) {
      double hz = s.freqKHz * 1000.0;
      if (hz < lo || hz > hi) continue;
      int sx = x + (int) (((hz - lo) / (hi - lo)) * w);
      uint32_t col = s.isPota ? Theme::COL_OK : (s.isSota ? Theme::COL_WARN : Theme::COL_ACCENT);
      canvas.fillTriangle(sx, y - 1, sx - 5, y - 10, sx + 5, y - 10, col);
      canvas.setTextColor(col);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(s.call, sx - 10, y - 24);
    }
  }
};
