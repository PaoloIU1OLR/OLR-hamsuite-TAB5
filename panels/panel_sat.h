// panel_sat.h - Satelliti (passaggi, tracking, Doppler, calibrazione e invio al Rotore),
// PORTATO dalla OLR Suite Cardputer v2.8: il motore e' sat_core.h. Da v0.70 il Doppler e'
// anche AGGANCIATO ALLA RADIO (sat_doppler.h), usando lo stesso radioLink/Icom705Link
// condiviso con Cluster - non un collegamento CAT dedicato ai satelliti.
//
// Flusso (come sulla Cardputer, adattato al touch):
//  1. "Passaggi": lista dei prossimi passaggi (24h), "Cerca passaggi" per calcolarla,
//     "Aggiorna TLE" per scaricarli da Celestrak. Tocca un passaggio per entrare nel tracking.
//  2. "Tracking": AZ/EL correnti del satellite scelto, selezione del transponder, e due
//     agganci INDIPENDENTI:
//     - Radio (sat_doppler.h): "Aggancia" sposta la radio in split RX/TX sul transponder
//       scelto e la segue in Doppler 4 volte al secondo; sui lineari parte in "ricerca"
//       (segui a mano l'RX, il TX viene agganciato di conseguenza) e si passa a "Blocca" una
//       volta trovato il segnale. "Sgancia" ripristina (approssimato: solo la frequenza del
//       VFO selezionato - vedi sat_doppler.h per i dettagli e il perche').
//     - Rotore (sat_core.h + espnow_loop_rotor.h): se agganciato e la base NON e' orientata
//       per questo passaggio, chiede di ruotare il treppiede e confermare; poi manda l'intero
//       passaggio in un colpo solo (RCMD_PASS_LOAD) - il rotore lo segue da solo.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../sat_core.h"
#include "../sat_doppler.h"
#include "../config.h"
#include "../radio_icom705_link.h"
#include <M5Unified.h>
#include <time.h>
#include <math.h>

class SatPanel : public Panel {
public:
  // radio puo' essere nullptr (nessun collegamento IC-705 impostato): in quel caso il
  // tracking funziona comunque, solo senza Doppler automatico sulla radio.
  SatPanel(OlrConfig &cfg, Icom705Link *radio) : cfg_(cfg), radio_(radio) {}

  const char *name() const override { return "Satelliti"; }

  void onEnter() override {
    if (!inited_) {
      satcore::loadSats();
      satcore::loadTle();
      inited_ = true;
    }
    satcore::qthAltM() = cfg_.stationAltM;   // quota stazione (novità v0.84, da Settaggi)
    satcore::applyQth(cfg_.locator.c_str());
    espnow_loop_rotor_init();   // vedi panel_loop.h: idempotente, aggancia un pairing salvato (v0.81)
    rotornow::setScreenActive(true);
  }
  void onExit() override { rotornow::setScreenActive(false); }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Satelliti", 20, 20);

    drawTab(canvas, 0, "Passaggi", tabPassX_);
    drawTab(canvas, 1, "Tracking", tabTrkX_);

    if (!satcore::qthOk()) {
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString("Locatore non impostato o non valido - vai in Settaggi.", 20, 70);
    }
    if (tab_ == 0) drawPasses(canvas); else drawTracking(canvas);
  }

  void onTouch(int x, int y) override {
    if (hit(x, y, tabPassX_, tabY_, tabW_, tabH_)) { tab_ = 0; return; }
    if (hit(x, y, tabTrkX_, tabY_, tabW_, tabH_)) { tab_ = 1; return; }
    if (tab_ == 0) onTouchPasses(x, y); else onTouchTracking(x, y);
  }

  // Richiamato dal main loop del .ino, sempre (come Loop/Rotore): ricerca passaggi in
  // background e inseguimento continuo del rotore quando serve.
  void tick() {
    if (!satcore::clockSet()) {
      time_t tn = time(nullptr);
      if (tn > 1700000000L) satcore::setClockFromUnix(tn);
    }
    satcore::predTick();
    satcore::rotorTrackTick();
    if (radio_) satdop::step(*radio_);
  }

private:
  OlrConfig &cfg_;
  Icom705Link *radio_;
  bool inited_ = false;
  int tab_ = 0;
  bool favOnly_ = false;
  String statusMsg_;
  uint32_t statusColor_ = Theme::COL_TEXT_DIM;

  int tabPassX_ = 20, tabTrkX_ = 220, tabY_ = 54, tabW_ = 180, tabH_ = 40;
  int passIdx_[satcore::MAX_PASSES];
  int passCount_ = 0;
  int passScrollTop_ = 0;

  void drawTab(M5Canvas &canvas, int, const char *label, int x) {
    bool active = (label[0] == 'P') == (tab_ == 0);
    canvas.fillRoundRect(x, tabY_, tabW_, tabH_, 8, active ? Theme::COL_ACCENT : Theme::COL_ACCENT_DIM);
    canvas.setTextColor(active ? Theme::COL_BG : Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(label, x + 14, tabY_ + 10);
  }

  void drawPasses(M5Canvas &canvas) {
    int y0 = 110;
    canvas.fillRoundRect(20, y0, 200, 44, 8, Theme::COL_ACCENT_DIM);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(satcore::predRunning() ? ("Ricerca... " + String(satcore::predProgress()) + "%")
                                              : "Cerca passaggi",
                       30, y0 + 12);
    canvas.fillRoundRect(240, y0, 200, 44, 8, Theme::COL_ACCENT_DIM);
    canvas.drawString("Aggiorna TLE", 250, y0 + 12);
    canvas.fillRoundRect(460, y0, 170, 44, 8, favOnly_ ? Theme::COL_ACCENT : Theme::COL_ACCENT_DIM);
    canvas.drawString(favOnly_ ? "Solo preferiti: SI" : "Solo preferiti: NO", 470, y0 + 12);

    if (statusMsg_.length()) {
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.setTextColor(statusColor_);
      canvas.drawString(statusMsg_, 650, y0 + 16);
    }

    passCount_ = satcore::passBuildView(passIdx_, favOnly_);
    int rowY = y0 + 64;
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("Satellite        AOS (tra)      Durata     El.max", 20, rowY);
    rowY += 30;
    uint32_t now = satcore::clockSet() ? satcore::nowEpoch() : 0;
    int rowsVisible = (canvas.height() - rowY - 20) / 48;
    for (int r = 0; r < rowsVisible && r + passScrollTop_ < passCount_; r++) {
      const satcore::Pass &p = satcore::passes()[passIdx_[r + passScrollTop_]];
      const satcore::Sat &s = satcore::sats()[p.sat];
      int ry = rowY + r * 48;
      bool inProgress = now >= p.aos && now <= p.los;
      canvas.fillRoundRect(20, ry, canvas.width() - 40, 42, 6,
                            inProgress ? Theme::COL_ACCENT_DIM : (uint32_t)0x1C2229);
      canvas.setTextColor(s.fav ? Theme::COL_OK : Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(String(s.name), 30, ry + 10);
      long toAos = (long)p.aos - (long)now;
      String whenStr = inProgress ? "IN CORSO" : fmtDur(toAos);
      canvas.drawString(whenStr, 260, ry + 10);
      canvas.drawString(fmtDur((long)p.los - (long)p.aos), 460, ry + 10);
      canvas.drawString(String(p.maxEl, 0) + "\xB0", 620, ry + 10);
    }
  }

  void onTouchPasses(int x, int y) {
    int y0 = 110;
    if (hit(x, y, 20, y0, 200, 44)) {
      if (!satcore::predRunning()) satcore::predStart();
      return;
    }
    if (hit(x, y, 240, y0, 200, 44)) {
      statusMsg_ = "Aggiorno TLE...";
      statusColor_ = Theme::COL_WARN;
      statusMsg_ = satcore::updateTleNow();
      statusColor_ = statusMsg_.startsWith("TLE aggiornati") ? Theme::COL_OK : Theme::COL_ERR;
      return;
    }
    if (hit(x, y, 460, y0, 170, 44)) { favOnly_ = !favOnly_; return; }

    int rowY = y0 + 64 + 30;
    int rowsVisible = 10;
    for (int r = 0; r < rowsVisible && r + passScrollTop_ < passCount_; r++) {
      int ry = rowY + r * 48;
      if (hit(x, y, 20, ry, 1200, 42)) { selectPass(passIdx_[r + passScrollTop_]); return; }
    }
  }

  // Entra nel tracking per il passaggio scelto - stessa logica di enterTracking() Cardputer.
  void selectPass(int passSlot) {
    // Se la radio e' agganciata in Doppler su un satellite/transponder, va sganciata PRIMA
    // di cambiare satellite tracciato: trkDopK() usa satcore::trkSat() corrente, quindi un
    // aggancio rimasto attivo continuerebbe a correggere la frequenza sul satellite sbagliato.
    if (radio_ && satdop::engState() != satdop::ENG_OFF) satdop::disengage(*radio_);
    satcore::trkXp() = 0;
    satcore::trkSat() = satcore::passes()[passSlot].sat;
    satcore::trkComputeTrack();
    if (rotornow::isPaired()) {
      float cAz, cHalf;
      bool have = satcore::rotorPassCenterAz(cAz, cHalf);
      bool needCalib = have && (!rotornow::calibrated() || rotornow::trackedSatId() != satcore::trkSat() ||
                                 fabs(fmod(cAz - rotornow::calibCenterAz() + 540.0f, 360.0f) - 180.0f) > 20.0f);
      if (needCalib) {
        calibTargetAz_ = cAz;
        calibHalfSpan_ = cHalf;
        rotornow::calibrated() = false;
        rotornow::trackedSatId() = satcore::trkSat();
        rotornow::park();
        tab_ = 1;
        return;
      }
    }
    if (rotornow::isPaired() && satcore::trkPassOk()) satcore::rotorSendPass();
    tab_ = 1;
  }

  float calibTargetAz_ = 0, calibHalfSpan_ = 0;

  void drawTracking(M5Canvas &canvas) {
    int y = 110;
    if (!satcore::trkPassOk()) {
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString("Nessun passaggio selezionato - vai in \"Passaggi\" e toccane uno.", 20, y);
      return;
    }
    const satcore::Sat &s = satcore::sats()[satcore::trkSat()];
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString(String(s.name), 20, y);

    sgp4lite::Look L;
    bool have = satcore::clockSet() && satcore::qthOk() && s.hasTle && satcore::lookAt(satcore::trkSat(), satcore::nowT(), L);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(Theme::COL_ACCENT);
    if (have) {
      canvas.drawString("AZ " + String(L.az, 1) + "\xB0   EL " + String(L.el, 1) + "\xB0   " +
                             String(L.range, 0) + " km",
                         260, y + 4);
    }

    uint32_t now = satcore::nowEpoch();
    long toAos = (long)satcore::trkPass().aos - (long)now;
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    String phase = (now < satcore::trkPass().aos) ? ("AOS tra " + fmtDur(toAos))
                 : (now <= satcore::trkPass().los) ? ("IN CORSO - termina tra " + fmtDur((long)satcore::trkPass().los - (long)now))
                 : "TERMINATO";
    canvas.drawString(phase + "   El.max " + String(satcore::trkPass().maxEl, 0) + "\xB0", 20, y + 44);

    // Selettore transponder (</>) + Doppler + stato radio
    int xpN = satcore::trkXpCount();
    int xi = xpN > 0 ? satcore::trkXpIndex(satcore::trkXp() % (xpN ? xpN : 1)) : -1;
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    if (xi >= 0) {
      const satcore::Xpdr &xp = satcore::xps()[xi];
      canvas.fillRoundRect(20, y + 60, 44, 40, 6, Theme::COL_ACCENT_DIM);
      canvas.drawString("<", 36, y + 68);
      canvas.fillRoundRect(320, y + 60, 44, 40, 6, Theme::COL_ACCENT_DIM);
      canvas.drawString(">", 336, y + 68);
      canvas.drawString("Transponder " + String(xp.label) + " (" + String(xp.type == satcore::XP_FM ? "FM" : xp.type == satcore::XP_LIN ? "LIN" : "LINN") + ")",
                         74, y + 68);
      double k;
      if (have && satcore::trkDopK(k)) {
        double dn = (xp.type == satcore::XP_FM) ? xp.dnLo : (satdop::linLocked() ? satdop::trkDnSat() : (xp.dnLo + xp.dnHi) / 2.0);
        canvas.setTextSize(Theme::TXT_SMALL);
        canvas.setTextColor(Theme::COL_TEXT_DIM);
        canvas.drawString("downlink corretto: " + String(dn * k / 1e6, 4) + " MHz   uplink corretto: " +
                               String(satcore::trkUpFor(xp, dn) / k / 1e6, 4) + " MHz",
                           20, y + 104);
      }
    } else {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString("Nessun transponder per questo satellite.", 20, y + 68);
    }

    // Radio: aggancio Doppler (sat_doppler.h) - indipendente dal Rotore
    int rrY = y + 128;
    if (!radio_ || !radio_->isConnected()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString("Radio non collegata - vai in Settaggi per il Doppler automatico.", 20, rrY);
    } else if (satdop::engState() == satdop::ENG_OFF) {
      canvas.fillRoundRect(20, rrY, 220, 48, 8, Theme::COL_ACCENT_DIM);
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString("Aggancia radio (Doppler)", 32, rrY + 14);
    } else {
      bool fm = xi >= 0 && satcore::xps()[xi].type == satcore::XP_FM;
      canvas.fillRoundRect(20, rrY, 180, 48, 8, 0x3A2A1E);
      canvas.setTextColor(Theme::COL_WARN);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString("Sgancia radio", 36, rrY + 14);
      if (!fm) {
        canvas.fillRoundRect(220, rrY, 180, 48, 8, satdop::linLocked() ? Theme::COL_OK : Theme::COL_ACCENT_DIM);
        canvas.setTextColor(satdop::linLocked() ? Theme::COL_BG : Theme::COL_TEXT);
        canvas.drawString(satdop::linLocked() ? "Bloccato (sblocca)" : "Blocca su RX", 232, rrY + 14);
      }
      canvas.setTextColor(satdop::engState() == satdop::ENG_ON ? Theme::COL_OK : Theme::COL_WARN);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(satdop::msg(), 420, rrY + 18);
    }

    int rowY = y + 190;
    if (rotornow::isPaired() && !rotornow::calibrated() && rotornow::trackedSatId() == satcore::trkSat()) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString("Rotore al centro: ruota il TREPPIEDE (non i servi) finche' il boom non punta a " +
                             String(calibTargetAz_, 0) + "\xB0" + " (bussola).",
                         20, rowY);
      canvas.fillRoundRect(20, rowY + 40, 260, 56, 8, Theme::COL_OK);
      canvas.setTextColor(Theme::COL_BG);
      canvas.drawString("Confermato: invia passaggio", 32, rowY + 56);
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(rotornow::azReverse() ? "Azimut: invertito" : "Azimut: normale", 320, rowY + 56);
      canvas.fillRoundRect(500, rowY + 40, 160, 56, 8, Theme::COL_ACCENT_DIM);
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.drawString("Inverti azimut", 512, rowY + 58);
    } else if (rotornow::isPaired()) {
      canvas.setTextColor(Theme::COL_OK);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(satcore::rotorPassSent() ? "Passaggio inviato al rotore (autonomo)." : "Rotore pronto per questo passaggio.",
                         20, rowY);
      canvas.fillRoundRect(20, rowY + 40, 220, 56, 8, Theme::COL_ACCENT_DIM);
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.drawString("Rimanda il passaggio", 32, rowY + 56);
      canvas.fillRoundRect(260, rowY + 40, 160, 56, 8, 0x3A2A1E);
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString("Scalibra", 300, rowY + 58);
    } else {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString("Rotore non agganciato - vai nel pannello Rotore per il pairing, se vuoi puntarlo.",
                         20, rowY);
    }
  }

  void onTouchTracking(int x, int y) {
    if (!satcore::trkPassOk()) return;
    int y2 = 110;

    int xpN = satcore::trkXpCount();
    if (hit(x, y, 20, y2 + 60, 44, 40) && xpN > 0) { satcore::trkXp() = (satcore::trkXp() + xpN - 1) % xpN; satdop::linLocked() = false; return; }
    if (hit(x, y, 320, y2 + 60, 44, 40) && xpN > 0) { satcore::trkXp() = (satcore::trkXp() + 1) % xpN; satdop::linLocked() = false; return; }

    int rrY = y2 + 128;
    int xi = xpN > 0 ? satcore::trkXpIndex(satcore::trkXp() % xpN) : -1;
    if (radio_ && radio_->isConnected()) {
      if (satdop::engState() == satdop::ENG_OFF) {
        if (hit(x, y, 20, rrY, 220, 48) && xi >= 0) { satdop::engageStart(*radio_, xi); return; }
      } else {
        if (hit(x, y, 20, rrY, 180, 48)) { satdop::disengage(*radio_); return; }
        bool fm = xi >= 0 && satcore::xps()[xi].type == satcore::XP_FM;
        if (!fm && hit(x, y, 220, rrY, 180, 48)) { satdop::linLocked() = !satdop::linLocked(); return; }
      }
    }

    int rowY = y2 + 190;
    if (rotornow::isPaired() && !rotornow::calibrated() && rotornow::trackedSatId() == satcore::trkSat()) {
      if (hit(x, y, 20, rowY + 40, 260, 56)) {
        rotornow::calibCenterAz() = calibTargetAz_;
        rotornow::calibrated() = true;
        satcore::rotorSendPass();
        return;
      }
      if (hit(x, y, 500, rowY + 40, 160, 56)) { rotornow::azReverse() = !rotornow::azReverse(); rotornow::cfgDirty() = true; return; }
    } else if (rotornow::isPaired()) {
      if (hit(x, y, 20, rowY + 40, 220, 56)) { satcore::rotorSendPass(); return; }
      if (hit(x, y, 260, rowY + 40, 160, 56)) { rotornow::calibrated() = false; return; }
    }
  }

  static String fmtDur(long s) {
    if (s < 0) s = 0;
    long hh = s / 3600, mm = (s % 3600) / 60, ss = s % 60;
    char b[16];
    if (hh > 0) snprintf(b, sizeof(b), "%ld:%02ld:%02ld", hh, mm, ss);
    else snprintf(b, sizeof(b), "%02ld:%02ld", mm, ss);
    return String(b);
  }
  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x <= bx + bw && y >= by && y <= by + bh;
  }
};
