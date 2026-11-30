// panel_log.h - Light QRP Log: primo modulo reale portato dalla OLR Suite
// Cardputer. Inserimento QSO (nominativo, banda, modo, RST, locatore,
// parco POTA, note), dupe-check (stesso nominativo/banda/modo nella
// sessione corrente), contatore QSO POTA, salvataggio su SD in formato
// ADIF semplificato in /OLR_TAB5/LOG/log_YYYYMMDD.adi (compatibile con
// qualunque programma di log che importa ADIF).
//
// v0.40: rilegge il file ADIF del giorno da SD al primo onEnter() (cosi' i
// QSO di oggi restano visibili anche dopo un riavvio), e precompila banda/
// modo dall'ultimo QSO per velocizzare il logging POTA in sequenza.
// v0.95: modo "Contest" (cfg.logContest, tasto in alto) - PORTATO dalla
// Cardputer (stessi tag ADIF SRX_STRING/STX): quando attivo il modulo
// aggiunge due campi, scambio ricevuto dall'altra stazione (testo libero)
// e progressivo inviato (precompilato da cfg.contestSerial, che si
// incrementa da solo ad ogni QSO salvato in questo modo - editabile a
// mano come gli altri campi, non con tasti +/- dedicati come sulla
// Cardputer: qui ogni campo si edita allo stesso modo, touch+tastiera).
// v1.4x: struct QsoEntry e scrittura ADIF spostate in qso_log.h (condiviso
// col pannello Satelliti, vedi quel file), con l'aggiunta di freqTxMHz/
// freqRxMHz/satName per i QSO loggati dal nuovo tasto "Log QSO rapido" di
// quel pannello - quickLogSatQso() qui sotto e' il punto d'ingresso.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../text_input.h"
#include "../qso_log.h"
#include "../log_backup.h"
#include "../radio_link.h"
#include <SD.h>
#include <time.h>
#include <vector>

using QsoEntry = qsolog::QsoEntry;

class LogPanel : public Panel {
public:
  // v1.90: radioSlot = &g_activeRadio del .ino (stessa indirezione di
  // Cluster), per precompilare frequenza/banda dal VFO della radio collegata.
  explicit LogPanel(OlrConfig &cfg, RadioLink **radioSlot = nullptr) : cfg_(cfg), radio_(radioSlot) {}

  const char *name() const override { return "Light QRP Log"; }

  void onEnter() override {
    // v1.90: si ricarica anche se nel frattempo e' cambiato il giorno UTC o
    // l'orologio si e' sincronizzato (prima: caricato una sola volta, quindi
    // se il Log veniva aperto prima dell'NTP restava agganciato a
    // log_nosync.adi per tutta la sessione, e dopo mezzanotte UTC mostrava
    // ancora i QSO del giorno prima con il contatore POTA sbagliato).
    String today, dummyTime;
    nowUtc(today, dummyTime);
    if (!loaded_ || today != loadedDay_) { loadTodayFromSd(); loaded_ = true; loadedDay_ = today; }
  }
  void onExit() override {
    if (editingField_ >= 0) cancelFieldEdit();
  }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Light QRP Log", 20, 20);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    String info = String(entries_.size()) + " QSO oggi  -  " + String(potaCount()) + " POTA";
    canvas.drawString(info, 20, 60);

    canvas.fillRoundRect(btnNewX_, btnNewY_, btnW_, btnH_, 8,
                          formOpen_ ? Theme::COL_ACCENT_DIM : Theme::COL_ACCENT);
    canvas.setTextColor(Theme::COL_BG);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(formOpen_ ? "Chiudi" : "Nuovo QSO", btnNewX_ + 16, btnNewY_ + 12);

    canvas.fillRoundRect(btnContestX_, btnContestY_, btnContestW_, btnH_, 8,
                         cfg_.logContest ? Theme::COL_OK : Theme::COL_PANEL_BG);
    canvas.setTextColor(cfg_.logContest ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(String("Contest: ") + (cfg_.logContest ? "SI" : "NO"), btnContestX_ + 14, btnContestY_ + 12);

    if (dupeWarning_) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString("Possibile DUPE: stesso nominativo/banda/modo gia' loggato oggi.",
                         btnContestX_ + btnContestW_ + 20, btnNewY_ + 14);
    }

    if (formOpen_) drawForm(canvas); else drawList(canvas);
  }

  void onTouch(int x, int y) override {
    if (hit(x, y, btnNewX_, btnNewY_, btnW_, btnH_)) {
      if (editingField_ >= 0) commitFieldEdit();
      formOpen_ = !formOpen_;
      if (formOpen_) prefillFromLast();
      if (!formOpen_) dupeWarning_ = false;
      return;
    }
    if (hit(x, y, btnContestX_, btnContestY_, btnContestW_, btnH_)) {
      if (!formOpen_) { cfg_.logContest = !cfg_.logContest; configSave(cfg_); }
      return;
    }

    if (!formOpen_) return;
    if (editingField_ >= 0) { commitFieldEdit(); return; }

    int row = (y - formY_) / rowH_ + formScroll_;
    if (y >= formY_ && row >= 0 && row < fieldCount()) startFieldEdit(row);
  }

  void onKey(const KeyEvent &ev) override {
    if (editingField_ < 0) return;
    switch (ev.action) {
      case KeyAction::Enter: commitFieldEdit(); break;
      case KeyAction::Esc: cancelFieldEdit(); break;
      case KeyAction::Backspace:
        if (buf_.length() > 0) buf_.remove(buf_.length() - 1);
        break;
      case KeyAction::Char:
        buf_ += ev.ch;
        break;
      default: break;
    }
  }

  // v1.4x: punto d'ingresso per il tasto "Log QSO rapido" del pannello
  // Satelliti - apre il modulo di inserimento gia' precompilato (banda,
  // modo, frequenze TX/RX corrette per Doppler, nome satellite) e pronto
  // per digitare il nominativo (che il satellite non puo' fornire da solo).
  // Richiede PanelNav::requestSwitch(PANEL_LOG) lato chiamante per portare
  // davvero questo pannello in primo piano (vedi panel_base.h/.ino).
  void quickLogSatQso(const QsoEntry &prefill) {
    if (editingField_ >= 0) cancelFieldEdit();
    draft_ = prefill;
    formOpen_ = true;
    startFieldEdit(0);   // nominativo, pronto per digitare
  }

private:
  OlrConfig &cfg_;
  RadioLink **radio_ = nullptr;   // v1.90
  RadioLink *radio() const { return radio_ ? *radio_ : nullptr; }
  std::vector<QsoEntry> entries_;
  bool loaded_ = false;
  String loadedDay_;   // v1.90: giorno UTC del file caricato
  int formScroll_ = 0; // v1.90: righe del modulo nascoste in alto per lasciare visibile il campo sopra la tastiera touch
  bool formOpen_ = false;
  bool dupeWarning_ = false;

  static constexpr int kFieldCountBase = 8;
  static constexpr int kFieldCountContest = 10;   // +Scambio ricevuto, +Progressivo (v0.95)
  int editingField_ = -1;
  String buf_;
  QsoEntry draft_;

  static constexpr int rowH_ = 44;
  static constexpr int formX_ = 20;
  static constexpr int formY_ = 140;
  static constexpr int btnNewX_ = 20, btnNewY_ = 80, btnW_ = 160, btnH_ = 44;
  static constexpr int btnContestX_ = 200, btnContestY_ = 80, btnContestW_ = 150;

  int fieldCount() const { return cfg_.logContest ? kFieldCountContest : kFieldCountBase; }

  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
  }

  String *fieldRef(int row) {
    switch (row) {
      case 0: return &draft_.call;
      case 1: return &draft_.band;
      case 2: return &draft_.mode;
      case 3: return &draft_.rstTx;
      case 4: return &draft_.rstRx;
      case 5: return &draft_.locator;
      case 6: return &draft_.pota;
      case 7: return &draft_.notes;
      case 8: return &draft_.exchR;    // solo se cfg_.logContest (v0.95)
      case 9: return &draft_.serial;
    }
    return nullptr;
  }

  const char *fieldLabel(int row) {
    static const char *labels[kFieldCountContest] = {
      "Nominativo", "Banda", "Modo", "RST TX", "RST RX", "Locatore", "Parco POTA", "Note",
      "Scambio ricevuto", "Progressivo (S/N)"
    };
    return labels[row];
  }

  void startFieldEdit(int row) {
    String *ref = fieldRef(row);
    if (!ref) return;
    editingField_ = row;
    buf_ = *ref;
    if (row == 0) dupeWarning_ = false;   // v1.90: l'avviso DUPE resta visibile mentre si compilano gli altri campi
    TextInput::setTextEntryMode(true);
  }

  void commitFieldEdit() {
    if (editingField_ < 0) return;
    String *ref = fieldRef(editingField_);
    if (ref) *ref = buf_;
    int finished = editingField_;
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
    // v1.90: controllo DUPE subito dopo il nominativo (prima veniva fatto
    // solo al salvataggio e poi azzerato all'istante da startFieldEdit(0),
    // quindi l'avviso non compariva mai).
    if (finished == 0) {
      draft_.call.trim();
      draft_.call.toUpperCase();
      dupeWarning_ = draft_.call.length() > 0 && isDupe(draft_);
    }
    if (finished == 2) applyDefaultRst();   // v1.90: modo appena scritto -> RST proposto nei due campi successivi
    if (finished == fieldCount() - 1) {
      saveDraft();
    } else {
      startFieldEdit(finished + 1);
    }
  }

  void cancelFieldEdit() {
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
  }

  void drawForm(M5Canvas &canvas) {
    // v1.90: se la tastiera touch e' aperta copre il fondo dello schermo
    // (300 px): si scorre il modulo quanto basta per tenere il campo in
    // modifica sopra di essa. Con la tastiera fisica A164 non succede nulla.
    int panelBottomOnScreen = Theme::TOPBAR_H + canvas.height();
    int kbTop = Theme::screenH() - VKeyboard.height();
    int visibleBottom = canvas.height() - (kbTop < panelBottomOnScreen ? panelBottomOnScreen - kbTop : 0);
    int maxRows = (visibleBottom - formY_) / rowH_;
    if (maxRows < 1) maxRows = 1;
    if (editingField_ >= 0) {
      if (editingField_ < formScroll_) formScroll_ = editingField_;
      if (editingField_ >= formScroll_ + maxRows) formScroll_ = editingField_ - maxRows + 1;
    } else if (!VKeyboard.isVisible()) {
      formScroll_ = 0;
    }
    int y = formY_;
    for (int i = formScroll_; i < fieldCount(); i++) {
      bool editing = (editingField_ == i);
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(fieldLabel(i), formX_, y);

      String *ref = fieldRef(i);
      String shown = editing ? (buf_ + "_") : (ref ? *ref : "");
      if (shown.length() == 0) shown = "-";
      canvas.setTextColor(editing ? Theme::COL_ACCENT : Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(shown, formX_ + 220, y - 4);
      y += rowH_;
      if (y + rowH_ > canvas.height()) break;
    }
  }

  void drawList(M5Canvas &canvas) {
    int y = 140;
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    String header = "Ora    Nominativo  Banda Modo  RST       POTA";
    if (cfg_.logContest) header += "   S/N   Scambio";
    canvas.drawString(header, formX_, y);
    y += 30;
    int shown = 0;
    for (int i = (int) entries_.size() - 1; i >= 0 && shown < 10; i--, shown++) {
      const QsoEntry &e = entries_[i];
      String line = e.timeUtc + "  " + pad(e.call, 10) + pad(e.band, 6) + pad(e.mode, 5) +
                    pad(e.rstTx + "/" + e.rstRx, 10) + (cfg_.logContest ? pad(e.pota, 6) : e.pota);
      if (cfg_.logContest) line += pad(e.serial, 5) + e.exchR;
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.drawString(line, formX_, y);
      y += 28;
    }
    if (entries_.empty()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString("Nessun QSO loggato in questa sessione.", formX_, y);
    }
  }

  String pad(String s, int n) {
    while ((int) s.length() < n) s += ' ';
    return s.substring(0, n);
  }

  int potaCount() {
    int c = 0;
    for (auto &e : entries_) if (e.pota.length() > 0) c++;
    return c;
  }

  bool isDupe(const QsoEntry &e) {
    for (auto &x : entries_) {
      if (x.call.equalsIgnoreCase(e.call) && x.band == e.band && x.mode == e.mode) return true;
    }
    return false;
  }

  void nowUtc(String &dateOut, String &timeOut) {
    time_t now = time(nullptr);
    struct tm t;
    gmtime_r(&now, &t);
    if (t.tm_year + 1900 < 2024) {
      dateOut = "00000000";
      timeOut = "----";
      return;
    }
    char buf[16];
    snprintf(buf, sizeof(buf), "%04d%02d%02d", t.tm_year + 1900, t.tm_mon + 1, t.tm_mday);
    dateOut = buf;
    snprintf(buf, sizeof(buf), "%02d%02d", t.tm_hour, t.tm_min);
    timeOut = buf;
  }

  void saveDraft() {
    draft_.call.trim();
    draft_.call.toUpperCase();
    if (draft_.call.length() == 0) {   // v1.90: niente QSO senza nominativo (Invio ripetuto su tutti i campi)
      startFieldEdit(0);
      return;
    }
    nowUtc(draft_.dateUtc, draft_.timeUtc);
    draft_.myCall = cfg_.callsign;     // v1.90: STATION_CALLSIGN/OPERATOR nell'ADIF (usati da POTA)
    draft_.myGrid = cfg_.locator;      // v1.90: MY_GRIDSQUARE
    if (draft_.freqTxMHz.length() == 0 && radio() && radio()->isConnected() && radio()->frequencyHz() > 0)
      draft_.freqTxMHz = String(radio()->frequencyHz() / 1e6, 6);   // v1.90: FREQ dal VFO, se la radio e' collegata
    bool dupeNow = isDupe(draft_);

    entries_.push_back(draft_);
    appendToFile(draft_);
    if (cfg_.logContest) { cfg_.contestSerial++; configSave(cfg_); }   // progressivo: avanti di uno ad ogni QSO contest (v0.95)
    draft_ = QsoEntry();
    prefillFromLast(); // banda/modo dell'ultimo QSO: in POTA si resta quasi sempre sullo stesso
    startFieldEdit(0); // pronto per il prossimo QSO (logging rapido in POTA)
    dupeWarning_ = dupeNow;   // v1.90: dopo startFieldEdit(0), che lo azzera
  }

  // Precompila banda e modo del prossimo QSO con quelli dell'ultimo loggato
  // (da SD o in questa sessione), solo se il modulo e' ancora vuoto.
  void prefillFromLast() {
    if (cfg_.logContest && draft_.serial.length() == 0) draft_.serial = String(cfg_.contestSerial);   // v0.95
    // v1.90: con una radio collegata la banda viene dal VFO (piu' affidabile
    // dell'ultimo QSO, se nel frattempo si e' cambiata banda).
    if (draft_.band.length() == 0 && radio() && radio()->isConnected()) {
      String b = bandFromHz(radio()->frequencyHz());
      if (b.length()) draft_.band = b;
    }
    if (!entries_.empty()) {
      if (draft_.band.length() == 0) draft_.band = entries_.back().band;
      if (draft_.mode.length() == 0) draft_.mode = entries_.back().mode;
    }
    applyDefaultRst();
  }

  // v1.90: RST di default secondo il modo (si corregge al volo se serve):
  // 599 in CW, 59 in fonia; vuoto per i modi digitali (lo decide l'operatore).
  void applyDefaultRst() {
    String m = draft_.mode; m.toUpperCase();
    const char *defRst = (m == "CW") ? "599" : ((m == "SSB" || m == "FM" || m == "AM" || m == "USB" || m == "LSB") ? "59" : "");
    if (draft_.rstTx.length() == 0 && defRst[0]) draft_.rstTx = defRst;
    if (draft_.rstRx.length() == 0 && defRst[0]) draft_.rstRx = defRst;
  }

  // v1.90: banda (nomenclatura ADIF, come il resto del Log) da una frequenza in Hz.
  static String bandFromHz(double hz) {
    double k = hz / 1000.0;
    if (k >= 1800 && k <= 2000) return "160m";
    if (k >= 3500 && k <= 4000) return "80m";
    if (k >= 5250 && k <= 5450) return "60m";
    if (k >= 7000 && k <= 7300) return "40m";
    if (k >= 10100 && k <= 10150) return "30m";
    if (k >= 14000 && k <= 14350) return "20m";
    if (k >= 18068 && k <= 18168) return "17m";
    if (k >= 21000 && k <= 21450) return "15m";
    if (k >= 24890 && k <= 24990) return "12m";
    if (k >= 28000 && k <= 29700) return "10m";
    if (k >= 50000 && k <= 54000) return "6m";
    if (k >= 144000 && k <= 148000) return "2m";
    if (k >= 420000 && k <= 450000) return "70cm";
    return "";
  }

  // Rilegge da SD il file ADIF (semplificato) del giorno corrente, scritto
  // da appendToFile(): stesso formato "<TAG:len>valore ... <EOR>".
  void loadTodayFromSd() {
    entries_.clear();
    String today, dummyTime;
    nowUtc(today, dummyTime);
    String path = (today == "00000000") ? "/OLR_TAB5/LOG/log_nosync.adi" : ("/OLR_TAB5/LOG/log_" + today + ".adi");
    if (!SD.exists(path)) return;
    File f = SD.open(path, FILE_READ);
    if (!f) return;
    String content;
    content.reserve((size_t) f.size() + 1);
    while (f.available()) content += (char) f.read();
    f.close();

    QsoEntry cur;
    bool any = false;
    int pos = 0;
    int n = (int) content.length();
    while (pos < n) {
      int lt = content.indexOf('<', pos);
      if (lt < 0) break;
      int gt = content.indexOf('>', lt);
      if (gt < 0) break;
      String spec = content.substring(lt + 1, gt);
      int colon = spec.indexOf(':');
      String tag = colon >= 0 ? spec.substring(0, colon) : spec;
      tag.toUpperCase();
      if (tag == "EOR") {
        if (any) entries_.push_back(cur);
        cur = QsoEntry();
        any = false;
        pos = gt + 1;
        continue;
      }
      if (colon < 0) { pos = gt + 1; continue; } // campo senza lunghezza (non dovrebbe capitare qui): si salta
      int len = spec.substring(colon + 1).toInt();
      if (len < 0 || gt + 1 + len > n) break;
      String val = content.substring(gt + 1, gt + 1 + len);
      pos = gt + 1 + len;
      any = true;
      if (tag == "CALL") cur.call = val;
      else if (tag == "QSO_DATE") cur.dateUtc = val;
      else if (tag == "TIME_ON") cur.timeUtc = val;
      else if (tag == "BAND") cur.band = val;
      else if (tag == "MODE") cur.mode = val;
      else if (tag == "RST_SENT") cur.rstTx = val;
      else if (tag == "RST_RCVD") cur.rstRx = val;
      else if (tag == "GRIDSQUARE") cur.locator = val;
      else if (tag == "MY_SIG_INFO") cur.pota = val;
      else if (tag == "STX") cur.serial = val;         // v0.95
      else if (tag == "SRX_STRING") cur.exchR = val;   // v0.95
      else if (tag == "FREQ") cur.freqTxMHz = val;     // v1.4x
      else if (tag == "FREQ_RX") cur.freqRxMHz = val;  // v1.4x
      else if (tag == "SAT_NAME") cur.satName = val;   // v1.4x
      else if (tag == "COMMENT") cur.notes = val;
    }
  }

  void appendToFile(const QsoEntry &e) {
    qsolog::appendToFile(e);        // v1.4x: scrittura ADIF condivisa, vedi qso_log.h
    logbackup::onQsoSaved(cfg_, e); // v1.5x: copia di backup locale + coda upload opzionale, vedi log_backup.h
  }
};
