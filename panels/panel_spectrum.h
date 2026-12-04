// panel_spectrum.h - Spettro + Waterfall per l'IC-705, con sovrapposti gli
// spot Cluster/POTA/SOTA alla loro frequenza - novita' v1.06.
//
// Usa i comandi CI-V 27 xx (scope waveform data) che la radio stessa calcola
// e trasmette: NESSUNA FFT fatta da noi, nessuna dipendenza nuova. Vedi il
// blocco "SCOPE / WATERFALL" in radio_icom705.h per il formato dei dati, le
// fonti citate (CI-V Reference Guide IC-705, stessa famiglia di comandi
// IC-7300/IC-9700/IC-7610/IC-905/IC-7850) e le ipotesi non confermate.
//
// *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO ***
// Oltre ai punti gia' segnalati in radio_icom705.h (formato esatto dei
// campi frequenza/span e del byte di livello), qui restano da verificare:
// - se la radio richiede "CI-V USB Port -> Unlink from [REMOTE]" e/o un
//   baud specifico per mandare lo scope data anche sul canale WiFi (il
//   manuale lo lega esplicitamente alla porta USB fisica per alcuni
//   modelli; non e' chiaro se la stessa condizione valga per il canale
//   CI-V via rete usato qui);
// - se la radio *confermi* lo stato scope ON (qui si assume lo stato
//   richiesto localmente via setScopeOn(), senza leggere una risposta);
// - la direzione/verso di LGFX_Sprite::scroll() usata per il waterfall
//   (qui si assume che scroll(0,1) sposti il contenuto verso il basso,
//   liberando la riga y=0 per il nuovo sweep).
//
// Legato concretamente a Icom705Link (come CwPanel/SatPanel, non tramite
// l'interfaccia generica RadioLink): lo scope CI-V e' una funzione solo
// dell'IC-705, la QMX non ne ha uno (vedi piano progetto, idea futura del
// panadapter via I/Q USB per la QMX, modulo separato).
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../radio_icom705_link.h"
#include "panel_cluster.h"
#include <vector>

class SpectrumPanel : public Panel {
public:
  // cluster puo' essere nullptr: in quel caso l'overlay spot semplicemente
  // non disegna nulla (niente di specifico da gestire altrove).
  SpectrumPanel(Icom705Link *icom, ClusterPanel *cluster = nullptr)
    : icom_(icom), cluster_(cluster) {}

  const char *name() const override { return "Spettro IC-705"; }

  void onEnter() override {
    // v2.08-RTOSexp16: lo sprite del waterfall ora si crea/ridimensiona
    // dinamicamente in draw() -> ensureWaterfall(), per usare tutta la
    // larghezza disponibile dello schermo invece della vecchia risoluzione
    // interna fissa 480x220 (richiesta utente: "va alzato un po' di
    // livello... estenderlo alla larghezza della pagina disponibile").
    // Qui si resetta solo lo stato: lo sprite vero e proprio viene creato
    // al primo draw() con le dimensioni reali del canvas.
    lastSeq_ = 0;
  }

  void onExit() override {
    // Spegne lo scope sulla radio quando si esce dal pannello: non ha senso
    // farla continuare a mandare dati che nessuno guarda (e sulla porta
    // USB fisica, secondo il manuale, lo scope data occupa la linea anche
    // per altri usi).
    if (scopeOn_ && icom_) icom_->setScopeOn(false);
    scopeOn_ = false;
  }

  void draw(M5Canvas &canvas) override {
    lastCanvasW_ = canvas.width();   // v2.12 fix: vedi nota su lastCanvasW_ piu' sotto
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Spettro / Waterfall - IC-705", 20, 20);

    bool connected = icom_ && icom_->isConnected();
    drawToggle(canvas, connected);
    drawGainControl(canvas);

    canvas.setTextSize(Theme::TXT_SMALL);
    if (!connected) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString("Radio IC-705 non collegata (vai in Settaggi).", 20, 72);
      return;
    }
    if (!scopeOn_) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString("Scope spento - tocca \"Accendi scope\" per avviarlo.", 20, 72);
      return;
    }

    int plotX = 20, plotY = 108;
    int plotH = 150;

    // v2.08-RTOSexp16: largezza disponibile sul canvas - prima il grafico e
    // il waterfall erano forzati a un massimo fisso di 480px (risoluzione
    // interna dello sprite) anche su schermi molto piu' larghi, lasciando
    // uno spazio vuoto enorme. Richiesta utente: usare tutta la larghezza
    // disponibile. La colonna elenco spot a destra (v1.80) resta, ma solo
    // se avanza spazio sufficiente (>= 260px) dopo aver dato la priorita'
    // al grafico/waterfall; altrimenti il grafico prende tutta la pagina e
    // l'elenco testuale si nasconde (gli spot restano comunque visibili
    // come overlay sul grafico e, novita', sul waterfall stesso).
    int availW = canvas.width() - 40;
    const int kListColW = 260, kListGap = 20;
    bool showList = (cluster_ != nullptr) && (availW - kListColW - kListGap >= 400);
    int plotW = showList ? (availW - kListColW - kListGap) : availW;

    int wfY = plotY + plotH + 14;
    int wfH = canvas.height() - wfY - 10;
    // ensureWaterfall()/pollScope() prima di disegnare: il secondo scrive la
    // nuova riga nello sprite usando le dimensioni correnti (waterfall_.width()),
    // quindi lo sprite va (ri)creato con la larghezza giusta per prima.
    ensureWaterfall(plotW, wfH);
    pollScope();

    drawFreqAxis(canvas, plotX, plotY - 18, plotW);
    drawSpectrumLine(canvas, plotX, plotY, plotW, plotH);
    drawOverlaySpots(canvas, plotX, plotY, plotW, plotH);

    if (wfH > 20 && waterfall_.getBuffer()) {
      waterfall_.pushSprite(&canvas, plotX, wfY);
      // v2.08-RTOSexp16: spot Cluster sovrapposti anche sul waterfall
      // (richiesta utente), non solo sulla linea spettro sopra - disegnati
      // ogni draw() direttamente sul canvas (non dentro lo sprite che
      // scorre), cosi' restano fissi come riga di riferimento in cima al
      // waterfall invece di scorrere via col tempo.
      drawWaterfallSpotMarkers(canvas, plotX, wfY, plotW, wfH);
    }

    // v1.80: elenco spot Cluster accanto allo spettro, a destra - richiesto
    // dall'utente dopo aver visto un mockup del pannello: prima gli spot
    // comparivano solo come triangolini overlay sul grafico (drawOverlaySpots,
    // solo quelli dentro lo span corrente), qui si vede anche l'elenco
    // testuale completo (ultimi spot, qualunque frequenza). Sola lettura di
    // cluster_->spots() - nessuna logica nuova, nessuna modifica al Cluster.
    if (showList) {
      int listX = plotX + plotW + kListGap;
      int listW = canvas.width() - listX - 20;
      drawSpotList(canvas, listX, plotY - 18, listW, (wfY + wfH) - (plotY - 18));
    }

    if (g_rawLen_ == 0) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString("Scope acceso ma nessun dato ancora arrivato (normale nei primi secondi).", 20, canvas.height() - 24);
    } else if (icom_->scopeOutOfRange()) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString("Scope \"fuori range\" secondo la radio (span/centro da aggiustare sulla radio stessa).", 20, canvas.height() - 24);
    }
  }

  void onTouch(int x, int y) override {
    if (hit(x, y, toggleX(), toggleY_, toggleW_, toggleH_)) {
      if (!icom_ || !icom_->isConnected()) return;
      scopeOn_ = !scopeOn_;
      icom_->setScopeOn(scopeOn_);
      if (scopeOn_ && waterfall_.getBuffer()) waterfall_.fillScreen(Theme::COL_PANEL_BG);
      return;
    }
    // v2.xx: guadagno traccia/waterfall regolabile - richiesto dall'utente
    // dopo il primo collegamento vero ("il waterfall va alzato un po' di
    // livello"): il byte 0-255 che arriva dalla radio (vedi nota a inizio
    // file, mai confermato il significato esatto) viene semplicemente
    // moltiplicato prima di disegnare, non e' un problema del protocollo.
    if (hit(x, y, spotBtnX(), gainY_, spotBtnW_, gainBtnH_)) { spotViewMode() = (spotViewMode() + 1) % 3; return; }
    if (hit(x, y, gainMinusX(), gainY_, gainBtnW_, gainBtnH_)) { setGain(gain_ - 0.25f); return; }
    if (hit(x, y, gainPlusX(), gainY_, gainBtnW_, gainBtnH_)) { setGain(gain_ + 0.25f); return; }
  }

private:
  Icom705Link *icom_;
  ClusterPanel *cluster_;
  bool scopeOn_ = false;
  uint32_t lastSeq_ = 0;

  // 03/12/2026 fix: "il campo Guadagno esce dalla pagina a destra" (segnalato
  // dall'utente). toggleX_/gainMinusX_/gainPlusX_ erano costanti assolute
  // (900/1060) pensate per lo schermo intero a 1280px - a differenza del
  // resto del pannello, che usa sempre canvas.width() (vedi availW/plotW piu'
  // sopra, nota v2.08-RTOSexp16), questi controlli non si adattavano quando
  // il canvas e' piu' stretto (vista doppio-pannello/affiancata), finendo
  // disegnati oltre il bordo destro visibile. Ora si allineano a destra
  // rispetto alla larghezza vera del canvas, memorizzata qui ad ogni draw()
  // e riusata da onTouch() (che non riceve il canvas) per calcolare le
  // stesse coordinate usate per il disegno.
  int lastCanvasW_ = 1280;

  int toggleX() const {
    int x = lastCanvasW_ - 20 - toggleW_;
    return x < 240 ? 240 : x;   // non sovrapporre il titolo a sinistra su canvas molto stretti
  }
  int gainPlusX() const {
    int x = lastCanvasW_ - 20 - gainBtnW_;
    return x < 400 ? 400 : x;
  }
  static constexpr int spotBtnW_ = 230;
  int spotBtnX() const { int x = gainMinusX() - 20 - spotBtnW_; return x < 20 ? 20 : x; }   // 04/12/2026: filtro spot
  int gainMinusX() const {
    return gainPlusX() - gainBtnW_ - 120;   // 120px per l'etichetta "Guadagno X.XXx" fra i due bottoni
  }

  // v2.08-RTOSexp16: lo sprite del waterfall viene (ri)creato alla
  // larghezza/altezza reali dell'area disponibile (vedi ensureWaterfall()),
  // non piu' a una risoluzione interna fissa 480x220 - cosi' si usa tutta
  // la larghezza della pagina invece di ritagliare. Si ridimensiona solo
  // quando le dimensioni cambiano davvero (rotazione/doppio-pannello), non
  // ad ogni frame. Limite di sicurezza per non sprecare PSRAM se il canvas
  // fosse enorme (non il caso sul Tab5, 1280px, ma per prudenza).
  static const int WF_MAX_W = 1600, WF_MAX_H = 600;
  int curWfW_ = 0, curWfH_ = 0;
  M5Canvas waterfall_{};

  void ensureWaterfall(int w, int h) {
    if (w < 20) w = 20;
    if (h < 20) h = 20;
    if (w > WF_MAX_W) w = WF_MAX_W;
    if (h > WF_MAX_H) h = WF_MAX_H;
    if (w == curWfW_ && h == curWfH_ && waterfall_.getBuffer()) return;
    waterfall_.deleteSprite();
    waterfall_.setColorDepth(16);
    waterfall_.createSprite(w, h);
    curWfW_ = w; curWfH_ = h;
    if (waterfall_.getBuffer()) waterfall_.fillScreen(Theme::COL_PANEL_BG);
  }

  static const int RAW_MAX = icom705::SCOPE_MAX;
  uint8_t g_raw_[RAW_MAX];
  int     g_rawLen_ = 0;

  static constexpr int toggleY_ = 20, toggleW_ = 200, toggleH_ = 40;

  // v2.xx: guadagno applicato al livello 0-255 prima di disegnare traccia e
  // waterfall - di fabbrica a 2.0 (invece di 1.0) perche' il livello grezzo
  // della radio e' risultato troppo basso graficamente al primo collegamento
  // vero (segnalazione dell'utente, 01/12/2026). Regolabile +/- 0.25, range
  // 0.5-6.0 - *** valori scelti a occhio, da affinare sul campo ***.
  float gain_ = 2.0f;
  static constexpr int gainY_ = 70, gainBtnW_ = 40, gainBtnH_ = 36;

  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
  }

  void setGain(float g) {
    if (g < 0.5f) g = 0.5f;
    if (g > 6.0f) g = 6.0f;
    gain_ = g;
  }

  // Applica il guadagno e satura a 255 - usata sia dalla traccia che dal
  // waterfall, cosi' restano sempre coerenti tra loro.
  uint8_t gained(uint8_t raw) const {
    int v = (int) (raw * gain_ + 0.5f);
    return (uint8_t) (v > 255 ? 255 : (v < 0 ? 0 : v));
  }

  void drawToggle(M5Canvas &canvas, bool connected) {
    int tx = toggleX();
    uint32_t col = !connected ? Theme::COL_SIDEBAR_BG : (scopeOn_ ? Theme::COL_OK : Theme::COL_ACCENT_DIM);
    canvas.fillRoundRect(tx, toggleY_, toggleW_, toggleH_, 8, col);
    canvas.setTextColor(connected ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(scopeOn_ ? "Spegni scope" : "Accendi scope", tx + 14, toggleY_ + 12);
  }

  void drawGainControl(M5Canvas &canvas) {
    int gMinus = gainMinusX(), gPlus = gainPlusX();
    canvas.fillRoundRect(spotBtnX(), gainY_, spotBtnW_, gainBtnH_, 6, spotViewMode() == 1 ? Theme::COL_ACCENT_DIM : Theme::COL_SIDEBAR_BG);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(spotViewLabel(), spotBtnX() + 12, gainY_ + 8);
    canvas.fillRoundRect(gMinus, gainY_, gainBtnW_, gainBtnH_, 6, Theme::COL_SIDEBAR_BG);
    canvas.fillRoundRect(gPlus, gainY_, gainBtnW_, gainBtnH_, 6, Theme::COL_SIDEBAR_BG);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("-", gMinus + 16, gainY_ + 8);
    canvas.drawString("+", gPlus + 14, gainY_ + 8);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    String lbl = "Guadagno " + String(gain_, 2) + "x";
    canvas.drawCenterString(lbl, gMinus + gainBtnW_ + (gPlus - gMinus - gainBtnW_) / 2, gainY_ + 8);
  }

  // Legge l'ultimo sweep arrivato (se nuovo) e aggiorna il buffer locale +
  // la riga in cima al waterfall. Chiamato ad ogni draw(): il confronto
  // con lastSeq_ evita di rifare il lavoro se non e' arrivato niente di
  // nuovo dall'ultima volta.
  void pollScope() {
    uint32_t seq = icom_->scopeSeq();
    if (seq == lastSeq_) return;
    lastSeq_ = seq;
    g_rawLen_ = icom_->scopeData(g_raw_, RAW_MAX);
    if (g_rawLen_ <= 0 || !waterfall_.getBuffer()) return;

    // *** DA VERIFICARE: verso di scroll() - vedi nota a inizio file ***
    int w = waterfall_.width();
    waterfall_.scroll(0, 1);
    for (int x = 0; x < w; x++) {
      int bin = (x * g_rawLen_) / w;
      if (bin >= g_rawLen_) bin = g_rawLen_ - 1;
      waterfall_.drawPixel(x, 0, wfColor(gained(g_raw_[bin])));
    }
  }

  // Gradiente blu -> azzurro accento -> ambra -> rosso, sugli stessi colori
  // del resto della UI (Theme::COL_*) invece di una tabella arbitraria.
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

  // Bordo basso/alto della finestra mostrata dalla radio, dai dati scope
  // (centro+span in modo Center, bordo inf/sup altrimenti - vedi
  // radio_icom705.h). Torna false se non si ha ancora nessun dato valido.
  bool currentSpan(double &loHz, double &hiHz) {
    if (g_rawLen_ <= 0) return false;
    double f1 = icom_->scopeCenterOrLoHz(), f2 = icom_->scopeSpanOrHiHz();
    if (icom_->scopeMode() == 0) { loHz = f1 - f2 / 2.0; hiHz = f1 + f2 / 2.0; }
    else { loHz = f1; hiHz = f2; }
    return hiHz > loHz;
  }

  void drawFreqAxis(M5Canvas &canvas, int x, int y, int w) {
    double lo, hi;
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    if (!currentSpan(lo, hi)) { canvas.drawString("(in attesa della radio...)", x, y); return; }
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
      int lvl = gained(g_raw_[bin]);               // 0-255 dopo il guadagno regolabile (vedi gain_)
      int py = y + h - 1 - (lvl * (h - 1) / 255);
      if (prevX >= 0) canvas.drawLine(x + prevX, prevY, x + sx, py, Theme::COL_ACCENT);
      prevX = sx; prevY = py;
    }
  }

  // v1.80: elenco testuale degli spot Cluster, nella colonna a destra dello
  // spettro/waterfall. Mostra gli spot piu' recenti per primi (stesso ordine
  // di cluster_->spots(), che li inserisce in testa - vedi parseLine() in
  // panel_cluster.h), troncando il commento se non ci sta in larghezza.
  // Stessa codifica colore della lista nel pannello Cluster: verde=POTA,
  // arancio-avviso=SOTA, testo normale altrimenti.
  void drawSpotList(M5Canvas &canvas, int x, int y, int w, int h) {
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Cluster", x, y);

    if (!cluster_) {
      canvas.drawString("(nessun Cluster collegato)", x, y + 24);
      return;
    }
    const std::vector<ClusterSpot> &spots = cluster_->spots();
    if (spots.empty()) {
      canvas.drawString("(nessuno spot)", x, y + 24);
      return;
    }

    const int rowH = 26;
    int maxRows = (h - 24) / rowH;
    if (maxRows < 1) return;
    // Caratteri circa 7px a TXT_SMALL: stima grezza per troncare il
    // commento, non serve essere esatti (overflow al massimo di 1-2 lettere).
    int maxChars = w / Theme::charW(canvas);   // v1.90: misurata sul font reale (prima 7 px fissi)
    if (maxChars < 10) maxChars = 10;

    int shown = 0;
    for (size_t i = 0; i < spots.size() && shown < maxRows; i++, shown++) {   // shown-- nel corpo se lo spot e' filtrato
      const ClusterSpot &s = spots[i];
      if (!spotViewVisible(s)) { shown--; continue; }
      uint32_t col = s.isPota ? Theme::COL_OK : (s.isSota ? Theme::COL_WARN : Theme::COL_TEXT);
      String line = s.timeUtc + " " + s.call + " " + String(s.freqKHz, 1);
      if (s.comment.length()) line += " " + s.comment;
      if ((int) line.length() > maxChars) line = line.substring(0, maxChars - 3) + "...";
      canvas.setTextColor(col);
      canvas.drawString(line, x, y + 24 + shown * rowH);
    }
  }

  void drawOverlaySpots(M5Canvas &canvas, int x, int y, int w, int h) {
    if (!cluster_) return;
    double lo, hi;
    if (!currentSpan(lo, hi)) return;
    int lastLabelX[12]; int nLabels = 0;   // 04/12/2026: niente etichette sovrapposte
    for (const ClusterSpot &s : cluster_->spots()) {
      if (!spotViewVisible(s)) continue;
      double hz = s.freqKHz * 1000.0;
      if (hz < lo || hz > hi) continue;
      int sx = x + (int) (((hz - lo) / (hi - lo)) * w);
      uint32_t col = s.isPota ? Theme::COL_OK : (s.isSota ? Theme::COL_WARN : Theme::COL_ACCENT);
      canvas.fillTriangle(sx, y - 1, sx - 5, y - 10, sx + 5, y - 10, col);
      bool free = nLabels < 12;
      for (int k = 0; k < nLabels && free; k++) if (abs(lastLabelX[k] - sx) < 80) free = false;
      if (!free) continue;
      lastLabelX[nLabels++] = sx;
      canvas.setTextColor(col);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(s.call, sx - 10, y - 24);
    }
  }

  // v2.08-RTOSexp16: stessa idea di drawOverlaySpots() ma per il waterfall -
  // richiesta utente ("aggiungere gli spot che compaiano sul waterfall").
  // Disegnata ogni draw() sopra allo sprite appena incollato (non dentro lo
  // sprite stesso, che scorre verso il basso nel tempo): un marcatore nello
  // sprite verrebbe "trascinato giu'" dal prossimo scroll() e sparirebbe
  // nel giro di una riga, mentre qui resta un riferimento fisso in cima al
  // waterfall, riallineato automaticamente ad ogni frame alla frequenza
  // corrente dello spot (utile se cambia lo span della radio).
  void drawWaterfallSpotMarkers(M5Canvas &canvas, int x, int y, int w, int h) {
    if (!cluster_) return;
    double lo, hi;
    if (!currentSpan(lo, hi)) return;
    int tickH = 10;
    if (tickH > h) tickH = h;
    for (const ClusterSpot &s : cluster_->spots()) {
      if (!spotViewVisible(s)) continue;
      double hz = s.freqKHz * 1000.0;
      if (hz < lo || hz > hi) continue;
      int sx = x + (int) (((hz - lo) / (hi - lo)) * w);
      uint32_t col = s.isPota ? Theme::COL_OK : (s.isSota ? Theme::COL_WARN : Theme::COL_ACCENT);
      canvas.fillTriangle(sx, y + tickH, sx - 4, y, sx + 4, y, col);
    }
  }
};
