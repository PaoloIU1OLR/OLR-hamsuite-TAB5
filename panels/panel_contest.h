// panel_contest.h - calendario contest WA7BNM (novità v0.95): lista contest
// nei prossimi giorni + dettaglio, con aggiornamento manuale dal feed RSS.
// Si appoggia a contest_core.h (stato/logica) e contestcal.h (parsing,
// PORTATO identico dalla Cardputer). Mostra la tabella "tipica" hardcoded
// finche' non si e' mai scaricato nulla (stesso fallback della Cardputer),
// poi passa agli eventi veri una volta aggiornato almeno una volta (la
// cache SD li rende persistenti tra un riavvio e l'altro).
//
// Nota per il Log (v0.95): il modo "Contest" del Log (scambio + progressivo)
// e' in panel_log.h, indipendente da questo pannello - qui c'e' solo il
// calendario/lista, non l'inserimento QSO.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../radio_link.h"
#include "../wifi_mgr.h"
#include "../contest_core.h"

class ContestPanel : public Panel {
public:
  // radioBusySlot: come ClusterPanel, un puntatore al puntatore della radio attiva (IC-705 o
  // QMX/RedCorner) - qui serve solo per sapere se sta usando il WiFi per conto suo (AP del 705),
  // cosi' da non farci base alcun tentativo di riconnessione con WifiMgr mentre e' cosi'.
  ContestPanel(OlrConfig &cfg, RadioLink **radioSlot = nullptr) : cfg_(cfg), radio_(radioSlot) {}

  const char *name() const override { return "Calendario Contest"; }

  void onEnter() override {
    if (!loaded_) { cstcore::load(); cstcore::buildView(); loaded_ = true; }
    WifiMgr::requestReconnect(cfg_, radioBusy());
  }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Calendario Contest", 20, 20);

    // Angolo in alto a sinistra: "Aggiorna" nella lista, "< Lista" nel dettaglio - stesso
    // posto, un bottone solo alla volta (vedi anche onTouch()).
    if (!detail_) {
      canvas.fillRoundRect(btnRefreshX_, btnRefreshY_, btnW_, btnH_, 8, Theme::COL_ACCENT);
      canvas.setTextColor(Theme::COL_BG);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString("Aggiorna", btnRefreshX_ + 20, btnRefreshY_ + 12);

      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      String src = cstcore::useStatic() ? "Elenco tipico (nessun aggiornamento scaricato)" : statusAge();
      canvas.drawString(src, btnRefreshX_ + btnW_ + 20, btnRefreshY_ + 16);
    }

    if (cstcore::status().length()) {
      canvas.setTextColor(cstcore::statusCol());
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(cstcore::status(), 20, 108);   // v1.90: prima a y=76, sopra il bottone "Aggiorna" (60..100)
    }

    if (detail_) drawDetail(canvas); else drawList(canvas);
  }

  void onTouch(int x, int y) override {
    if (detail_) {
      if (hit(x, y, backX_, backY_, backW_, backH_)) { detail_ = false; }
      return;
    }
    if (hit(x, y, btnRefreshX_, btnRefreshY_, btnW_, btnH_)) {
      cstcore::refresh(cfg_, radioBusy(), true);
      return;
    }
    int row = (y - listY_) / rowH_;
    int n = cstcore::count();
    if (row >= 0 && row < visibleRows_ && row + scrollTop_ < n) {
      cstcore::sel() = row + scrollTop_;
      detail_ = true;
      return;
    }
    if (hit(x, y, navDnX_, navDnY_, navBtnW_, navBtnH_) && scrollTop_ + visibleRows_ < n) scrollTop_++;
    else if (hit(x, y, navUpX_, navUpY_, navBtnW_, navBtnH_) && scrollTop_ > 0) scrollTop_--;
  }

private:
  OlrConfig &cfg_;
  RadioLink **radio_;
  bool loaded_ = false;
  bool detail_ = false;
  int scrollTop_ = 0;
  // v1.90: elenco spostato piu' in basso (prima listY_=110: intestazione,
  // riga di stato e bottone "Su" si sovrapponevano al bottone "Aggiorna")
  // e numero di righe calcolato dall'altezza reale del pannello.
  int visibleRows_ = 8;
  static constexpr int rowH_ = 44;
  static constexpr int listY_ = 170;
  static constexpr int btnRefreshX_ = 20, btnRefreshY_ = 60, btnW_ = 150, btnH_ = 40;
  static constexpr int backX_ = 20, backY_ = 60, backW_ = 110, backH_ = 40;
  static constexpr int navBtnW_ = 90, navBtnH_ = 36;
  // Larghezza riga/posizione tasti Su/Giu: dipende dal pannello intero o
  // dimezzato (doppio pannello) - calcolata in draw() con canvas.width()
  // (stesso schema di panel_rotor.h/panel_loop.h), riusata da onTouch().
  int rowW_ = 1040, navUpX_ = 0, navUpY_ = 0, navDnX_ = 0, navDnY_ = 0;

  bool radioBusy() const { return radio_ && *radio_ && (*radio_)->usesOwnWifiNetwork(); }

  bool hit(int x, int y, int bx, int by, int bw, int bh) { return x >= bx && x < bx + bw && y >= by && y < by + bh; }

  String statusAge() {
    char buf[32];
    cstcore::ageText(buf, sizeof(buf));
    return String(buf);
  }

  // Ora/giorno leggibile a partire dai minuti dal 1970 UTC (gli stessi di ContestEv::start/end)
  void fmtWhen(uint32_t startMin, uint32_t /*endMin*/, char *out, size_t n) {
    if (!startMin) { snprintf(out, n, "-"); return; }
    time_t ts = (time_t) startMin * 60UL;
    struct tm t;
    gmtime_r(&ts, &t);
    snprintf(out, n, "%s %02d %s %04d, %02d:%02dZ", CST_WD[t.tm_wday], t.tm_mday, CST_MON[t.tm_mon],
             t.tm_year + 1900, t.tm_hour, t.tm_min);
  }

  void drawList(M5Canvas &canvas) {
    rowW_ = canvas.width() - 40;         // 20px di margine per lato, come il resto del pannello
    visibleRows_ = (canvas.height() - listY_ - 56) / rowH_;
    if (visibleRows_ < 3) visibleRows_ = 3;
    navUpX_ = canvas.width() - navBtnW_ - 20; navUpY_ = listY_ - 46;
    navDnX_ = navUpX_;                    navDnY_ = listY_ + visibleRows_ * rowH_ + 6;

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Nome                                   Modo   Quando (UTC)", 20, listY_ - 26);

    int n = cstcore::count();
    int y = listY_;
    for (int i = 0; i < visibleRows_ && scrollTop_ + i < n; i++) {
      int idx = scrollTop_ + i;
      bool sel = (idx == cstcore::sel());
      canvas.fillRoundRect(20, y, rowW_, rowH_ - 4, 6, sel ? Theme::COL_ACCENT_DIM : Theme::COL_PANEL_BG);
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_BODY);
      if (cstcore::useStatic()) {
        int tn; const cstcore::ContestEntry *T = cstcore::staticTable(tn);
        const cstcore::ContestEntry &e = T[idx];
        Theme::drawFit(canvas, String(e.name) + "  [" + e.mode + "]  " + e.date, 32, y + 8, rowW_ - 24);
      } else {
        const ContestEv &e = cstcore::cev()[cstcore::cevView()[idx]];
        char when[40]; fmtWhen(e.start, e.end, when, sizeof(when));
        Theme::drawFit(canvas, String(e.name) + "  [" + e.mode + "]  " + when, 32, y + 8, rowW_ - 24);
      }
      y += rowH_;
    }
    if (n == 0) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString("Nessun contest nei prossimi giorni.", 32, listY_ + 10);
    }
    canvas.fillRoundRect(navUpX_, navUpY_, navBtnW_, navBtnH_, 6,
                          scrollTop_ > 0 ? Theme::COL_ACCENT : Theme::COL_PANEL_BG);
    canvas.setTextColor(scrollTop_ > 0 ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("^ Su", navUpX_ + 16, navUpY_ + 10);
    canvas.fillRoundRect(navDnX_, navDnY_, navBtnW_, navBtnH_, 6,
                          scrollTop_ + visibleRows_ < n ? Theme::COL_ACCENT : Theme::COL_PANEL_BG);
    canvas.setTextColor(scrollTop_ + visibleRows_ < n ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.drawString("Giu v", navDnX_ + 10, navDnY_ + 10);
  }

  void drawDetail(M5Canvas &canvas) {
    canvas.fillRoundRect(backX_, backY_, backW_, backH_, 8, Theme::COL_ACCENT_DIM);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString("< Lista", backX_ + 10, backY_ + 12);

    int y = 130;
    int n = cstcore::count();
    int idx = cstcore::sel();
    if (idx < 0 || idx >= n) { detail_ = false; return; }

    auto row = [&](const String &label, const String &val) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(label, 40, y);
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(val, 320, y - 4);
      y += 50;
    };

    if (cstcore::useStatic()) {
      int tn; const cstcore::ContestEntry *T = cstcore::staticTable(tn);
      const cstcore::ContestEntry &e = T[idx];
      canvas.setTextColor(Theme::COL_ACCENT);
      canvas.setTextSize(Theme::TXT_TITLE);
      canvas.drawString(e.name, 40, y); y += 60;
      row("Modo", e.mode);
      row("Bande", e.bands);
      row("Scambio", e.exchange);
      row("Quando", e.date);
      row("Link", e.url);
    } else {
      const ContestEv &e = cstcore::cev()[cstcore::cevView()[idx]];
      canvas.setTextColor(Theme::COL_ACCENT);
      canvas.setTextSize(Theme::TXT_TITLE);
      canvas.drawString(e.name, 40, y); y += 60;
      row("Modo (dedotto)", e.mode);
      char when[40]; fmtWhen(e.start, e.end, when, sizeof(when));
      row("Inizio", when);
      char when2[40]; fmtWhen(e.end, e.end, when2, sizeof(when2));
      row("Fine", when2);
      row("Orario", e.local ? "locale del contest" : "UTC");
      row("Periodico", e.weekly ? "si (settimanale)" : "no");
      if (e.ref[0]) row("Rif. WA7BNM", e.ref);
      row("Fonte", "contestcalendar.com (feed RSS)");
    }
  }
};
