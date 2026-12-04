// panel_radar.h - Radar Satelliti (NUOVO, v1.5x): vista d'insieme su TUTTI i
// satelliti/passaggi, non solo quello tracciato dal pannello Satelliti (panel_sat.h).
// Richiesta dell'utente (24/11/2026, sfruttare lo schermo grande prima che arrivi il
// Tab5): un "radar" vero e proprio - chi si vede adesso e cosa arriva dopo - senza
// dover aprire il pannello Satelliti e scorrere un satellite alla volta.
//
// Riusa ESCLUSIVAMENTE dati gia' calcolati da sat_core.h (nessuna nuova logica di
// predizione/propagazione scritta qui): satcore::lookAt() per le posizioni correnti,
// satcore::passBuildView() (la stessa funzione gia' usata da SatPanel per il
// selettore a tendina, gia' ordinata per AOS crescente) per l'elenco di TUTTI i
// prossimi passaggi su TUTTI i satelliti. Due viste, in una sola schermata senza
// scrolling (stesso vincolo gia' rispettato da Loop/Rotore v1.37 e Satelliti v1.47):
//
//  1. "Vista radar (adesso)" - stessa vista polare (N/E/S/O, cerchi di elevazione) del
//     pannello Satelliti, ma invece della sola traccia del satellite tracciato mostra
//     la posizione ATTUALE di OGNI satellite sopra l'orizzonte in questo momento
//     (puntino verde se preferito, azzurro altrimenti, con etichetta nominativo).
//  2. "Prossimi passaggi" - diagramma a barre orizzontali nel tempo (stile Gantt): una
//     riga per passaggio, barra da AOS a LOS sulla finestra visibile, colorata per
//     elevazione massima (verde = alta/buona, arancio = media, rosso = radente) - per
//     vedere a colpo d'occhio cosa conviene inseguire. Tocco su una barra -> passa al
//     pannello Satelliti con quel passaggio gia' selezionato (stessa indirezione
//     PanelNav gia' usata da SatPanel per "Log QSO rapido", qui nel verso opposto).
//
// Nessun hardware disponibile per verificarlo (come il resto del progetto finora):
// *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO *** leggibilita' delle etichette nella
// vista radar quando piu' satelliti sono vicini tra loro; se il numero di righe del
// Gantt che entra nella card (calcolato da altezza disponibile / rowH) basta per i
// preferiti tipici dell'utente senza dover scorrere (nessuno scrolling implementato,
// come per gli altri pannelli a card); leggibilita' della percentuale di elevazione
// dentro barre strette (nascosta sotto i 60px, vedi drawGanttCard()).
// v2.04: "solo preferiti" (favOnly_) e' lo stesso filtro condiviso con
// panel_sat.h (SATFAVONLY su OlrConfig) - toccarlo qui o la' li tiene allineati.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../ui_widgets.h"
#include "../sat_core.h"
#include <M5Unified.h>
#include <math.h>

class SatPanel;   // forward: solo per "passa al pannello Satelliti col passaggio scelto"

class RadarPanel : public Panel {
public:
  // satPanel/panelIdxSat: stesso schema di LogPanel/panelIdxLog dentro SatPanel - se
  // nullptr/-1 il tocco su una barra non fa nulla (nessun pannello Satelliti da cui
  // dipendere ancora costruito quando questo pannello viene istanziato nel .ino).
  // v2.04: + OlrConfig&, per il filtro "solo preferiti" condiviso con Satelliti.
  RadarPanel(OlrConfig &cfg, SatPanel *satPanel = nullptr, int panelIdxSat = -1)
      : cfg_(cfg), satPanel_(satPanel), panelIdxSat_(panelIdxSat) {}

  const char *name() const override { return T("Radar Satelliti", "Satellite Radar"); }

  void onEnter() override {
    // v1.90: stessa preparazione del pannello Satelliti (satelliti/TLE +
    // locatore/quota da Settaggi) - prima solo i file, senza la posizione.
    if (satPanel_) satPanel_->prepare();
    else if (satcore::nSats() == 0) { satcore::loadSats(); satcore::loadTle(); }
    if (!favLoaded_) { favOnly_ = cfg_.satFavOnly; favLoaded_ = true; }   // v2.04
  }

  void draw(M5Canvas &canvas) override {
    layout(canvas.width(), canvas.height());
    canvas.fillScreen(Theme::COL_BG);
    drawHeader(canvas);

    int warnY = hdr_.y + hdr_.h + 6;
    if (!satcore::qthOk()) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(T("Locatore non impostato o non valido - vai in Settaggi.", "Locator missing or invalid - go to Settings."), hdr_.x + 16, warnY);
    } else if (statusMsg_.length()) {
      canvas.setTextColor(statusColor_);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(statusMsg_, hdr_.x + 16, warnY);
    }

    passCount_ = satcore::passBuildView(passIdx_, favOnly_);
    drawRadarCard(canvas);
    drawGanttCard(canvas);
  }

  void onTouch(int x, int y) override {
    if (UI::hit(x, y, searchBtn_)) { if (!satcore::predRunning()) satcore::predStart(); return; }
    if (UI::hit(x, y, tleBtn_)) {
      statusMsg_ = satcore::updateTleNow();
      statusColor_ = statusMsg_.startsWith(T("TLE aggiornati", "TLE updated")) ? Theme::COL_OK : Theme::COL_ERR;
      return;
    }
    if (UI::hit(x, y, favBtn_)) { favOnly_ = !favOnly_; cfg_.satFavOnly = favOnly_; configSave(cfg_); return; }   // v2.04
    onTouchGantt(x, y);
  }

private:
  OlrConfig &cfg_;            // v2.04
  bool favLoaded_ = false;    // v2.04
  SatPanel *satPanel_;
  int panelIdxSat_;
  bool favOnly_ = false;
  String statusMsg_;
  uint32_t statusColor_ = Theme::COL_TEXT_DIM;

  int passIdx_[satcore::MAX_PASSES];
  int passCount_ = 0;

  // Finestra temporale di default del Gantt: prossime 6 ore. Si allarga da sola in
  // drawGanttCard() se il primo passaggio della lista (gia' filtrata per preferiti)
  // cade oltre, cosi' un "solo preferiti" con niente nelle prossime 6h non mostra un
  // grafico vuoto mentre l'elenco sotto (volendo, vedi nota) avrebbe comunque un dato.
  static constexpr uint32_t GANTT_WINDOW_DEFAULT = 6UL * 3600UL;

  using Rect = UI::Rect;
  Rect hdr_, searchBtn_, tleBtn_, favBtn_;
  Rect radarCard_, ganttCard_;
  Rect ganttRows_[satcore::MAX_PASSES];     // rettangolo toccabile di ogni barra disegnata
  int ganttRowToPass_[satcore::MAX_PASSES]; // ...e lo slot in satcore::passes() a cui corrisponde
  int ganttRowCount_ = 0;

  // ---------------- layout ----------------
  void layout(int w, int h) {
    if (w <= 0 || h <= 0) return;
    const int M = 16;
    hdr_ = {M, M, w - 2 * M, 56};
    int bw1 = 150, bw2 = 170, bw3 = 170, gap = 10;
    searchBtn_ = {hdr_.x + hdr_.w - bw1, hdr_.y + 8, bw1, 40};
    tleBtn_    = {searchBtn_.x - gap - bw2, hdr_.y + 8, bw2, 40};
    favBtn_    = {tleBtn_.x - gap - bw3, hdr_.y + 8, bw3, 40};

    int rowY = hdr_.y + hdr_.h + 26;
    int rowH = h - rowY - M;
    if (rowH < 150) rowH = 150;
    // Stessa soglia di affiancamento usata da panel_loop.h/panel_rotor.h/panel_sat.h
    // (<760px -> in colonna), per restare coerenti in modalita' doppio pannello.
    bool sideBySide = (w - 2 * M) >= 760;
    if (sideBySide) {
      int radarW = (w - 2 * M) * 38 / 100;
      radarCard_ = {M, rowY, radarW, rowH};
      ganttCard_ = {M + radarW + M, rowY, (w - 2 * M) - radarW - M, rowH};
    } else {
      int radarH = rowH * 40 / 100;
      radarCard_ = {M, rowY, w - 2 * M, radarH};
      ganttCard_ = {M, rowY + radarH + M, w - 2 * M, rowH - radarH - M};
    }
  }

  // ---------------- intestazione (stessi tre bottoni del pannello Satelliti: il
  // motore di ricerca/TLE e' condiviso via satcore::, quindi un tocco qui ha lo
  // stesso effetto di un tocco la') ----------------
  void drawHeader(M5Canvas &canvas) {
    UI::card(canvas, hdr_);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString(T("Radar Satelliti", "Satellite Radar"), hdr_.x + 16, hdr_.y + 16);
    UI::button(canvas, favBtn_, favOnly_ ? T("Solo preferiti: SI", "Favorites only: YES") : T("Solo preferiti: NO", "Favorites only: NO"),
               favOnly_ ? UI::Btn::PRIMARY : UI::Btn::SECONDARY);
    UI::button(canvas, tleBtn_, T("Aggiorna TLE", "Update TLE"), UI::Btn::SECONDARY);
    UI::button(canvas, searchBtn_,
               satcore::predRunning() ? String(String(T("Ricerca ", "Searching ")) + satcore::predProgress() + "%") : String(T("Cerca passaggi", "Find passes")),
               satcore::predRunning() ? UI::Btn::WARN : UI::Btn::PRIMARY);
  }

  // ---------------- card "Vista radar (adesso)": posizione ATTUALE di ogni satellite ----------------
  void drawRadarCard(M5Canvas &canvas) {
    UI::card(canvas, radarCard_, T("Vista radar (adesso)", "Radar view (now)"));
    int avail = radarCard_.h - 60;
    int R = (radarCard_.w - 40 < avail ? radarCard_.w - 40 : avail) / 2;
    if (R > 220) R = 220;
    if (R < 60) R = 60;
    int cx = radarCard_.x + radarCard_.w / 2;
    int cy = radarCard_.y + 46 + R;

    canvas.drawCircle(cx, cy, R, Theme::COL_BORDER);
    canvas.drawCircle(cx, cy, R * 2 / 3, Theme::COL_BORDER);
    canvas.drawCircle(cx, cy, R / 3, Theme::COL_BORDER);
    canvas.drawFastHLine(cx - R, cy, 2 * R + 1, Theme::COL_BORDER);
    canvas.drawFastVLine(cx, cy - R, 2 * R + 1, Theme::COL_BORDER);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("N", cx - 4, cy - R - 16);
    canvas.drawString("E", cx + R + 4, cy - 6);
    canvas.drawString("S", cx - 4, cy + R + 4);
    canvas.drawString(T("O", "W"), cx - R - 16, cy - 6);

    if (!satcore::clockSet() || !satcore::qthOk()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("Ora/locatore non pronti.", "Time/locator not ready."), radarCard_.x + 16, cy + R + 24);
      return;
    }

    int visible = 0;
    for (int i = 0; i < satcore::nSats(); i++) {
      const satcore::Sat &s = satcore::sats()[i];
      if (!s.hasTle) continue;
      sgp4lite::Look L;
      if (!satcore::lookAt(i, satcore::nowT(), L)) continue;
      if (L.el <= 0) continue;
      visible++;
      int px, py;
      polarXY(L.az, L.el, cx, cy, R, px, py);
      uint32_t col = s.fav ? Theme::COL_OK : Theme::COL_ACCENT;
      canvas.fillCircle(px, py, 5, col);
      canvas.setTextColor(col);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(s.name, px + 8, py - 8);
    }
    if (visible == 0) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(T("Nessun satellite sopra l'orizzonte adesso.", "No satellites above the horizon now."), radarCard_.x + 16, cy + R + 24);
    }
  }

  // ---------------- card "Prossimi passaggi": Gantt nel tempo ----------------
  void drawGanttCard(M5Canvas &canvas) {
    int y0 = UI::card(canvas, ganttCard_, T("Prossimi passaggi", "Upcoming passes"));
    ganttRowCount_ = 0;

    canvas.setTextSize(Theme::TXT_SMALL);
    if (!satcore::clockSet()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("Orologio non sincronizzato.", "Clock not synchronized."), ganttCard_.x + 16, y0);
      return;
    }
    if (passCount_ == 0) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("Nessun passaggio nelle prossime 24h - tocca \"Cerca passaggi\".", "No passes in the next 24h - tap \"Find passes\"."),
                         ganttCard_.x + 16, y0);
      return;
    }

    uint32_t now = satcore::nowEpoch();
    int axisX = ganttCard_.x + 150;      // colonna nome satellite a sinistra
    int axisW = ganttCard_.w - 150 - 24; // larghezza utile della timeline
    if (axisW < 80) axisW = 80;
    int rowH = 34;
    int maxRows = (ganttCard_.h - (y0 - ganttCard_.y) - 30) / rowH;
    if (maxRows < 1) maxRows = 1;
    int shown = passCount_ < maxRows ? passCount_ : maxRows;

    // La finestra fissa (6h) si allarga quanto basta per includere almeno il primo
    // passaggio mostrato - cosi' con "Solo preferiti" attivo e il prossimo preferito
    // oltre le 6h, il grafico non resta vuoto pur comparendo il dato nell'elenco.
    uint32_t windowSec = GANTT_WINDOW_DEFAULT;
    if (shown > 0) {
      uint32_t firstAos = satcore::passes()[passIdx_[0]].aos;
      if (firstAos > now && (firstAos - now) > windowSec) windowSec = (firstAos - now) + 1800UL;
    }

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString(T("ora", "now"), axisX, y0);
    canvas.drawString(fmtHHMM(now + windowSec / 2), axisX + axisW / 2 - 16, y0);
    canvas.drawString(fmtHHMM(now + windowSec), axisX + axisW - 36, y0);
    int rulerY = y0 + 20;
    canvas.drawFastHLine(axisX, rulerY, axisW, Theme::COL_BORDER);

    for (int r = 0; r < shown; r++) {
      const satcore::Pass &p = satcore::passes()[passIdx_[r]];
      const satcore::Sat &s = satcore::sats()[p.sat];
      int ry = rulerY + 10 + r * rowH;

      canvas.setTextColor(s.fav ? Theme::COL_OK : Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(s.name, ganttCard_.x + 16, ry + 8);

      long startOff = (long) p.aos - (long) now;
      long endOff   = (long) p.los - (long) now;
      if (startOff < 0) startOff = 0;
      if ((uint32_t) endOff > windowSec) endOff = (long) windowSec;
      if (endOff <= startOff) continue;   // gia' finito o fuori dalla finestra mostrata

      int bx = axisX + (int) ((long) axisW * startOff / (long) windowSec);
      int bw = (int) ((long) axisW * (endOff - startOff) / (long) windowSec);
      if (bw < 6) bw = 6;

      uint32_t col = p.maxEl >= 40 ? Theme::COL_OK : (p.maxEl >= 15 ? Theme::COL_WARN : Theme::COL_ERR);
      bool inProgress = now >= p.aos && now <= p.los;
      canvas.fillRoundRect(bx, ry, bw, rowH - 10, 6, col);
      if (inProgress) canvas.drawRoundRect(bx - 2, ry - 2, bw + 4, rowH - 6, 8, Theme::COL_TEXT);

      if (bw > 60) {
        canvas.setTextColor(Theme::COL_BG);
        canvas.drawString(String((int) p.maxEl, 0), bx + 6, ry + 4);
      }

      if (ganttRowCount_ < satcore::MAX_PASSES) {
        ganttRows_[ganttRowCount_] = {ganttCard_.x + 8, ry - 4, ganttCard_.w - 16, rowH};
        KeyNav::add(ganttCard_.x + 8, ry - 4, ganttCard_.w - 16, rowH);   // v2.28
        ganttRowToPass_[ganttRowCount_] = passIdx_[r];
        ganttRowCount_++;
      }
    }
  }

  void onTouchGantt(int x, int y) {
    if (!satPanel_) return;   // nessun pannello Satelliti collegato: il Gantt resta solo informativo
    for (int i = 0; i < ganttRowCount_; i++) {
      if (UI::hit(x, y, ganttRows_[i])) {
        satPanel_->focusPass(ganttRowToPass_[i]);
        if (panelIdxSat_ >= 0) PanelNav::requestSwitch(panelIdxSat_);
        return;
      }
    }
  }

  // ---------------- utilita' (stesse formule di panel_sat.h, non condivise in un
  // header comune - coerente con come gia' sono duplicate la' rispetto ad altri
  // pannelli del progetto) ----------------
  static void polarXY(float az, float el, int cx, int cy, int R, int &x, int &y) {
    float rr = R * (90.0f - el) / 90.0f;
    float a = az * (float) sgp4lite::DEG;
    x = cx + (int) lroundf(rr * sinf(a));
    y = cy - (int) lroundf(rr * cosf(a));
  }

  static String fmtHHMM(uint32_t epoch2000) {
    time_t t = (time_t) epoch2000 + 946684800L;   // 2000-01-01 00:00 UTC -> epoch Unix
    struct tm tmv;
    gmtime_r(&t, &tmv);
    char b[8];
    snprintf(b, sizeof(b), "%02d:%02d", tmv.tm_hour, tmv.tm_min);
    return String(b);
  }
};
