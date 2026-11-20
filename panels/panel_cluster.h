// panel_cluster.h - Cluster DX / POTA-SOTA: client telnet verso un DX
// Cluster, lista spot filtrabile per banda/modo, evidenziazione spot
// POTA/SOTA (riconosciuti dal testo del commento), e un pulsante per
// mandare la frequenza dello spot selezionato alla radio (se collegata
// tramite RadioLink - vedi radio_link.h).
//
// *** DA VERIFICARE AL PRIMO COLLEGAMENTO REALE ***
// Il parsing delle righe "DX de ..." e il login automatico sono scritti
// per il formato piu' comune (DXSpider/AR-Cluster), ma ogni cluster ha
// piccole varianti: se qualche spot non si legge bene o il login non
// passa, e' questo il file da aggiustare (parseLine() e pump()).
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../text_input.h"
#include "../radio_link.h"
#include "../wifi_mgr.h"
#include "../activity.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <vector>

struct ClusterSpot {
  String spotter;
  String call;
  double freqKHz = 0;
  String band;
  String comment;
  String timeUtc;
  bool isPota = false;
  bool isSota = false;
};

class ClusterPanel : public Panel {
public:
  // radioSlot: puntatore a UN puntatore RadioLink* (non direttamente alla
  // radio) - novità v0.90, serve perche' da quella versione la radio
  // "attiva" puo' cambiare a runtime (IC-705 o QMX/RedCorner, vedi
  // activeRadioLink() nel .ino): il Cluster deve vedere sempre quella
  // giusta, non quella in uso al momento della costruzione. *radioSlot_
  // puo' essere nullptr se nessuna radio e' ancora collegata - il
  // pulsante "Vai in QRG" semplicemente non compare in quel caso.
  ClusterPanel(OlrConfig &cfg, RadioLink **radioSlot = nullptr) : cfg_(cfg), radio_(radioSlot) {}

  const char *name() const override { return "Cluster / POTA-SOTA"; }

  // Il Cluster parla via telnet: se il WiFi si e' staccato, ritenta in
  // background aprendo questo pannello (non blocca: vedi wifi_mgr.h, v0.82).
  void onEnter() override { WifiMgr::requestReconnect(cfg_, radio() && radio()->usesOwnWifiNetwork()); }
  void onExit() override {
    if (editingField_ >= 0) cancelFieldEdit();
  }

  void draw(M5Canvas &canvas) override {
    pump();

    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Cluster / POTA-SOTA", 20, 20);

    drawConnBar(canvas);
    drawFilters(canvas);
    drawSpotList(canvas);
  }

  void onTouch(int x, int y) override {
    if (editingField_ >= 0) { commitFieldEdit(); return; }

    if (hit(x, y, connBtnX_, connBtnY_, connBtnW_, connBtnH_)) {
      if (client_.connected()) disconnectCluster();
      else connectCluster();
      return;
    }
    if (hit(x, y, hostFieldX_, hostFieldY_, 260, 36)) { startFieldEdit(0); return; }

    // Filtro banda: tasti a scorrimento orizzontale
    for (size_t i = 0; i < bandOptions_.size(); i++) {
      int bx = filterX_ + (int) i * bandBtnW_;
      if (hit(x, y, bx, filterY_, bandBtnW_ - 4, 40)) { bandFilter_ = (int) i; return; }
    }
    // Filtro modo
    for (size_t i = 0; i < modeOptions_.size(); i++) {
      int bx = filterX_ + (int) i * modeBtnW_;
      if (hit(x, y, bx, filterY_ + 48, modeBtnW_ - 4, 40)) { modeFilter_ = (int) i; return; }
    }

    // Riga spot
    int row = (y - listY_) / rowH_;
    auto filtered = filteredSpots();
    if (row >= 0 && row < (int) filtered.size()) {
      selected_ = row;
      return;
    }

    if (hit(x, y, qrgBtnX_, qrgBtnY_, qrgBtnW_, qrgBtnH_) && radio() && radio()->isConnected()) {
      if (selected_ >= 0 && selected_ < (int) filtered.size()) {
        radio()->setFrequencyHz(filtered[(size_t) selected_].freqKHz * 1000.0);
      }
    }
  }

  // Lettura di sola copia degli spot correnti, per l'overlay del pannello
  // Spettro (novita' v1.06): il Cluster resta l'unico "proprietario" della
  // lista, questo non la modifica.
  const std::vector<ClusterSpot> &spots() const { return spots_; }

  void onKey(const KeyEvent &ev) override {
    if (editingField_ < 0) return;
    switch (ev.action) {
      case KeyAction::Enter: commitFieldEdit(); break;
      case KeyAction::Esc: cancelFieldEdit(); break;
      case KeyAction::Backspace:
        if (buf_.length() > 0) buf_.remove(buf_.length() - 1);
        break;
      case KeyAction::Char: buf_ += ev.ch; break;
      default: break;
    }
  }

private:
  OlrConfig &cfg_;
  RadioLink **radio_;   // puntatore al puntatore "radio attiva" nel .ino (v0.90)
  RadioLink *radio() const { return radio_ ? *radio_ : nullptr; }
  WiFiClient client_;
  std::vector<ClusterSpot> spots_;
  String rxBuf_;      // accumulo per il parsing riga-per-riga
  String promptBuf_;  // accumulo per riconoscere il prompt di login

  int bandFilter_ = 0; // indice in bandOptions_, 0 = "Tutte"
  int modeFilter_ = 0; // indice in modeOptions_, 0 = "Tutti"
  int selected_ = -1;
  int editingField_ = -1;
  String buf_;

  std::vector<String> bandOptions_ = {"Tutte", "80m", "40m", "20m", "17m", "15m", "10m", "6m", "2m"};
  std::vector<String> modeOptions_ = {"Tutti", "CW", "SSB", "FT8", "DATA"};

  static constexpr int connBtnX_ = 20, connBtnY_ = 60, connBtnW_ = 140, connBtnH_ = 36;
  static constexpr int hostFieldX_ = 180, hostFieldY_ = 60;
  static constexpr int filterX_ = 20, filterY_ = 110;
  static constexpr int bandBtnW_ = 100, modeBtnW_ = 110;
  static constexpr int listY_ = 210, rowH_ = 34;
  static constexpr int qrgBtnX_ = 900, qrgBtnY_ = 60, qrgBtnW_ = 160, qrgBtnH_ = 36;

  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
  }

  void connectCluster() {
    if (cfg_.clusterHost.length() == 0) return;
    client_.connect(cfg_.clusterHost.c_str(), cfg_.clusterPort);
    rxBuf_ = "";
    promptBuf_ = "";
  }

  void disconnectCluster() { client_.stop(); }

  void startFieldEdit(int fieldId) {
    editingField_ = fieldId;
    buf_ = (fieldId == 0) ? cfg_.clusterHost : "";
    TextInput::setTextEntryMode(true);
  }

  void commitFieldEdit() {
    if (editingField_ == 0) cfg_.clusterHost = buf_;
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
    configSave(cfg_);
  }

  void cancelFieldEdit() {
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
  }

  // Legge quanto disponibile dal socket senza bloccare, gestisce il
  // prompt di login (euristica: "call" + ":" sulla stessa richiesta) e
  // spezza il resto in righe da passare a parseLine().
  void pump() {
    if (!client_.connected()) return;
    while (client_.available()) {
      netActivity::markCluster();   // v0.83: per l'iconina "scambio dati" della barra di stato
      char c = (char) client_.read();
      if (c == '\n') {
        rxBuf_.trim();
        if (rxBuf_.length() > 0) parseLine(rxBuf_);
        rxBuf_ = "";
        promptBuf_ = "";
        continue;
      }
      if (c != '\r') {
        rxBuf_ += c;
        promptBuf_ += c;
        if (promptBuf_.length() > 40) promptBuf_.remove(0, 1);
      }

      String low = promptBuf_;
      low.toLowerCase();
      if (low.indexOf("call") >= 0 && low.endsWith(":")) {
        client_.print(cfg_.callsign + "\r\n");
        promptBuf_ = "";
      }
    }
  }

  // Formato tipico: "DX de SPOTTER:   14025.0  DXCALL      commento   1234Z"
  void parseLine(const String &line) {
    if (!line.startsWith("DX de")) return;
    int colon = line.indexOf(':', 5);
    if (colon < 0) return;

    ClusterSpot s;
    s.spotter = line.substring(5, colon);
    s.spotter.trim();

    String rest = line.substring(colon + 1);
    rest.trim();

    int sp1 = rest.indexOf(' ');
    if (sp1 < 0) return;
    s.freqKHz = rest.substring(0, sp1).toDouble();

    rest = rest.substring(sp1 + 1);
    rest.trim();
    int sp2 = rest.indexOf(' ');
    if (sp2 < 0) { s.call = rest; rest = ""; }
    else { s.call = rest.substring(0, sp2); rest = rest.substring(sp2 + 1); }

    rest.trim();
    s.comment = rest;
    int z = rest.lastIndexOf('Z');
    if (z > 0 && z >= (int) rest.length() - 5) {
      int timeStart = z - 4;
      if (timeStart >= 0) {
        s.timeUtc = rest.substring(timeStart, z + 1);
        s.comment = rest.substring(0, timeStart);
        s.comment.trim();
      }
    }

    String upperComment = s.comment; upperComment.toUpperCase();
    s.isPota = upperComment.indexOf("POTA") >= 0;
    s.isSota = upperComment.indexOf("SOTA") >= 0;
    s.band = bandFromFreq(s.freqKHz);

    spots_.insert(spots_.begin(), s);
    if (spots_.size() > 60) spots_.pop_back();
  }

  static String bandFromFreq(double khz) {
    if (khz >= 3500 && khz <= 4000) return "80m";
    if (khz >= 7000 && khz <= 7300) return "40m";
    if (khz >= 10100 && khz <= 10150) return "30m";
    if (khz >= 14000 && khz <= 14350) return "20m";
    if (khz >= 18068 && khz <= 18168) return "17m";
    if (khz >= 21000 && khz <= 21450) return "15m";
    if (khz >= 24890 && khz <= 24990) return "12m";
    if (khz >= 28000 && khz <= 29700) return "10m";
    if (khz >= 50000 && khz <= 54000) return "6m";
    if (khz >= 144000 && khz <= 148000) return "2m";
    return "?";
  }

  std::vector<ClusterSpot> filteredSpots() {
    std::vector<ClusterSpot> out;
    String band = bandOptions_[(size_t) bandFilter_];
    String mode = modeOptions_[(size_t) modeFilter_];
    for (auto &s : spots_) {
      if (band != "Tutte" && s.band != band) continue;
      if (mode != "Tutti") {
        String up = s.comment; up.toUpperCase();
        if (up.indexOf(mode) < 0) continue;
      }
      out.push_back(s);
    }
    return out;
  }

  void drawConnBar(M5Canvas &canvas) {
    bool connected = client_.connected();
    canvas.fillRoundRect(connBtnX_, connBtnY_, connBtnW_, connBtnH_, 8,
                          connected ? Theme::COL_OK : Theme::COL_ACCENT);
    canvas.setTextColor(Theme::COL_BG);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(connected ? "Disconnetti" : "Connetti", connBtnX_ + 10, connBtnY_ + 10);

    bool editingHost = (editingField_ == 0);
    canvas.setTextColor(editingHost ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
    String shownHost = editingHost ? (buf_ + "_")
                                    : (cfg_.clusterHost.length() ? (cfg_.clusterHost + ":" + String(cfg_.clusterPort)) : "(host non impostato - tocca qui)");
    canvas.drawString(shownHost, hostFieldX_, hostFieldY_ + 10);

    if (radio() && radio()->isConnected()) {
      canvas.fillRoundRect(qrgBtnX_, qrgBtnY_, qrgBtnW_, qrgBtnH_, 8, Theme::COL_ACCENT_DIM);
      canvas.setTextColor(Theme::COL_ACCENT);
      canvas.drawString("Vai in QRG", qrgBtnX_ + 10, qrgBtnY_ + 10);
    }
  }

  void drawFilters(M5Canvas &canvas) {
    canvas.setTextSize(Theme::TXT_SMALL);
    for (size_t i = 0; i < bandOptions_.size(); i++) {
      int bx = filterX_ + (int) i * bandBtnW_;
      bool sel = ((int) i == bandFilter_);
      canvas.fillRoundRect(bx, filterY_, bandBtnW_ - 4, 36, 6, sel ? Theme::COL_ACCENT_DIM : Theme::COL_SIDEBAR_BG);
      canvas.setTextColor(sel ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
      canvas.drawString(bandOptions_[i], bx + 8, filterY_ + 8);
    }
    for (size_t i = 0; i < modeOptions_.size(); i++) {
      int bx = filterX_ + (int) i * modeBtnW_;
      bool sel = ((int) i == modeFilter_);
      canvas.fillRoundRect(bx, filterY_ + 48, modeBtnW_ - 4, 36, 6, sel ? Theme::COL_ACCENT_DIM : Theme::COL_SIDEBAR_BG);
      canvas.setTextColor(sel ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
      canvas.drawString(modeOptions_[i], bx + 8, filterY_ + 56);
    }
  }

  void drawSpotList(M5Canvas &canvas) {
    auto filtered = filteredSpots();
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Ora   Nominativo   Freq.kHz  Banda  Spotter        Commento", 20, listY_ - 26);

    int y = listY_;
    for (size_t i = 0; i < filtered.size() && i < 14; i++) {
      const ClusterSpot &s = filtered[i];
      bool sel = ((int) i == selected_);
      uint32_t col = s.isPota ? Theme::COL_OK : (s.isSota ? Theme::COL_WARN : Theme::COL_TEXT);
      if (sel) canvas.fillRect(16, y - 4, 1040, rowH_ - 4, Theme::COL_ACCENT_DIM);

      String line = s.timeUtc + " " + pad(s.call, 11) + pad(String(s.freqKHz, 1), 10) +
                    pad(s.band, 7) + pad(s.spotter, 14) + s.comment;
      canvas.setTextColor(col);
      canvas.drawString(line, 20, y);
      y += rowH_;
    }
    if (filtered.empty()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString("Nessuno spot (ancora non connesso, o nessuno spot per questi filtri).", 20, y);
    }
  }

  String pad(String s, int n) {
    while ((int) s.length() < n) s += ' ';
    return s.substring(0, n);
  }
};
