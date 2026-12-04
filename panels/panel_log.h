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
// v2.01: schermata ridisegnata su richiesta esplicita dell'utente ("importa
// il funzionamento dal fw per Cardputer mantenendo la logica e le
// funzionalita'"), confrontata col vero drawLogExt()/checkDupe() della
// Cardputer (OLR_Suite_v2.8.ino): il campo Nominativo ha ora un blocco suo,
// grande (Theme::TXT_HUGE, come "NOMINATIVO in grande" sulla Cardputer),
// SEMPRE visibile in cima al modulo (non scorre via con gli altri campi) e
// con l'avviso DUPE/gia'-lavorato accanto invece che in una riga separata
// in alto - stesso schema, stesso posto. Il controllo DUPE e' ora a due
// livelli come checkDupe() della Cardputer (1 = stesso nominativo/banda/
// modo di oggi, 2 = stesso nominativo ma banda/modo diversi, solo
// informativo) invece del semplice booleano di prima, e usa baseCallOf()
// (porta /P, /QRP, /M... come la Cardputer) invece del confronto esatto.
// Il resto - set di campi (Banda, Locatore, Parco POTA, Note...), modalita'
// Contest, editing sequenziale campo-per-campo, salvataggio ADIF - e'
// INVARIATO: sono funzionalita' proprie del Tab5 (il Nominativo "in grande"
// che la Cardputer mostra non ne cambia nessuna, solo lo stile).
// v2.02: su richiesta dell'utente ("organizza la schermata in modo che le
// voci compaiano piu' grandi, sfruttando meglio la dimensione del
// display"), gli altri campi (sotto al Nominativo) non sono piu' una lista
// stretta a una colonna con testo piccolo - erano pensati per un display
// molto piu' stretto del 5" 1280x720 del Tab5. Ora sono una griglia di card
// (2-4 colonne secondo lo spazio disponibile, calcolate da layoutGrid()),
// stesso stile della card Nominativo ma piu' piccole, con etichetta a
// Theme::TXT_BODY e valore a Theme::TXT_FIELD (nuovo, piu' grande del
// vecchio TXT_BODY usato prima per i valori). Editing/dupe-check/salvataggio
// ADIF INVARIATI: cambia solo la disposizione a schermo.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../text_input.h"
#include "../qso_log.h"
#include "../log_backup.h"
#include "../radio_link.h"
#include "../qrz_lookup.h"
#include <WiFi.h>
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

  // v2.24: riepilogo della giornata per il riquadro "Attivazione" della Home - carica il file
  // ADIF del giorno anche se il Log non e' mai stato aperto (stessa regola di onEnter()).
  // total = QSO di oggi; firstHHMM/lastHHMM = orari UTC del primo/ultimo; lastHour = QSO negli
  // ultimi 60 minuti; lastCalls = ultimi nominativi (piu' recente per primo).
  void homeSummary(int &total, String &firstHHMM, String &lastHHMM, int &lastHour, String *lastCalls, int &nCalls, int maxCalls) {
    ensureLoaded();
    total = (int) entries_.size();
    firstHHMM = total ? entries_.front().timeUtc : String("");
    lastHHMM = total ? entries_.back().timeUtc : String("");
    nCalls = 0;
    for (int i = total - 1; i >= 0 && nCalls < maxCalls; i--) lastCalls[nCalls++] = entries_[(size_t) i].call;
    lastHour = 0;
    time_t now = time(nullptr);
    struct tm t; gmtime_r(&now, &t);
    int nowMin = t.tm_hour * 60 + t.tm_min;
    for (auto &e : entries_) {
      if (e.timeUtc.length() < 4) continue;
      int m = e.timeUtc.substring(0, 2).toInt() * 60 + e.timeUtc.substring(2, 4).toInt();
      int d = nowMin - m;
      if (d >= 0 && d < 60) lastHour++;
    }
  }

  // v2.31: contatore dell'attivazione POTA/SOTA in corso (richiesta dell'utente) - QSO di oggi
  // (giorno UTC, come vuole la regola POTA) fatti come MIA attivazione con il riferimento
  // attuale (cfg_.myPota), contando una sola volta lo stesso nominativo sulla stessa banda e
  // modo (i doppioni non valgono). -1 se l'attivazione non e' attiva o manca il riferimento.
  // Solo calcolo sui QSO gia' in memoria: nessun accesso a SD (lo fa ensureLoaded(), a parte).
  int activationCount() const {
    if (!cfg_.logActivation || cfg_.myPota.length() == 0) return -1;
    std::vector<String> seen;
    for (auto &e : entries_) {
      if (!e.potaIsMine || !e.pota.equalsIgnoreCase(cfg_.myPota)) continue;
      String k = e.call + "|" + e.band + "|" + e.mode;
      k.toUpperCase();
      bool dup = false;
      for (auto &x : seen) if (x == k) { dup = true; break; }
      if (!dup) seen.push_back(k);
    }
    return (int) seen.size();
  }

  void onEnter() override { ensureLoaded(); }

  void ensureLoaded() {
    // v1.90: si ricarica anche se nel frattempo e' cambiato il giorno UTC o
    // l'orologio si e' sincronizzato (prima: caricato una sola volta, quindi
    // se il Log veniva aperto prima dell'NTP restava agganciato a
    // log_nosync.adi per tutta la sessione, e dopo mezzanotte UTC mostrava
    // ancora i QSO del giorno prima con il contatore POTA sbagliato).
    String today, dummyTime;
    nowUtc(today, dummyTime);
    if (!loaded_ || today != loadedDay_) {
      loadTodayFromSd();
      loaded_ = true;
      loadedDay_ = today;
      // v2.1x: se cambia il giorno UTC mentre si era a meta' di una
      // correzione (editingIndex_ puntava a un indice del vettore appena
      // ricostruito da SD), si abbandona senza salvare invece di rischiare
      // di sovrascrivere un QSO sbagliato con un indice non piu' valido.
      if (editingIndex_ >= 0) { editingIndex_ = -1; formOpen_ = false; draft_ = QsoEntry(); }
    }
  }
  void onExit() override {
    if (editingField_ >= 0) cancelFieldEdit();
  }

  void draw(M5Canvas &canvas) override {
    lastW_ = canvas.width();   // v2.1x: per i bottoni ancorati al bordo destro (qrzBtnX())
    // v2.1x: se una radio e' collegata, il Modo segue il suo VFO ad ogni
    // frame (solo per un QSO nuovo, mai mentre si corregge uno gia' salvato -
    // editingIndex_ >= 0 - dove il valore storico non va alterato da solo).
    if (formOpen_ && editingIndex_ < 0) syncModeFromRadio();
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString(editingIndex_ >= 0 ? T("Light QRP Log - Correzione QSO", "Light QRP Log - Edit QSO") : "Light QRP Log", 20, 20);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    // v2.31: durante un'attivazione, al posto del semplice conteggio "N POTA" il contatore
    // vero (riferimento + QSO validi / 10), arancio finche' non si arriva a 10, poi verde.
    int act = activationCount();
    String info = String(entries_.size()) + T(" QSO oggi  -  ", " QSOs today  -  ");
    if (act >= 0) {
      info += cfg_.myPota + ": " + String(act) + "/10" + (act >= 10 ? T("  valida!", "  valid!") : "");
      canvas.setTextColor(act >= 10 ? Theme::COL_OK : Theme::COL_ACCENT2);
    } else {
      info += String(potaCount()) + " POTA";
    }
    // v2.1x: richiesta esplicita dell'utente ("non c'e' un modo per
    // correggere il logbook") - tocca una riga della lista per aprirla in
    // modifica, vedi rowAt()/startEditEntry().
    if (!formOpen_ && !entries_.empty() && !narrow()) info += T("  -  tocca un QSO per correggerlo", "  -  tap a QSO to edit it");
    bool refOnInfo = narrow() && editingIndex_ < 0 && cfg_.logActivation;   // v2.29: il riferimento sta qui a destra
    Theme::drawFit(canvas, info, 20, 60, (refOnInfo ? refX() - 12 : lastW_ - 20) - 20);

    canvas.fillRoundRect(btnNewX_, btnNewY_, btnW_, btnH_, 8,
                          formOpen_ ? Theme::COL_ACCENT_DIM : Theme::COL_ACCENT);
    KeyNav::add(btnNewX_, btnNewY_, btnW_, btnH_);   // v2.28
    canvas.setTextColor(Theme::COL_BG);
    canvas.setTextSize(Theme::TXT_BODY);
    String btn1 = !formOpen_ ? T("Nuovo QSO", "New QSO") : (editingIndex_ >= 0 ? T("Annulla", "Cancel") : T("Chiudi", "Close"));
    canvas.drawString(btn1, btnNewX_ + 16, btnNewY_ + 12);

    if (editingIndex_ >= 0) {
      // v2.1x: in correzione, al posto del tasto Contest ci sono Salva/Elimina.
      canvas.fillRoundRect(saveX(), btnContestY_, saveW(), btnH_, 8, Theme::COL_OK);
      KeyNav::add(saveX(), btnContestY_, saveW(), btnH_);
      canvas.setTextColor(Theme::COL_BG);
      canvas.setTextSize(Theme::TXT_BODY);
      Theme::drawFit(canvas, T("Salva modifiche", "Save changes"), saveX() + 14, btnContestY_ + 12, saveW() - 24);

      canvas.fillRoundRect(delX(), btnContestY_, delW(), btnH_, 8, Theme::COL_ERR);
      KeyNav::add(delX(), btnContestY_, delW(), btnH_);
      canvas.setTextColor(Theme::COL_BG);
      Theme::drawFit(canvas, T("Elimina QSO", "Delete QSO"), delX() + 14, btnContestY_ + 12, delW() - 24);
    } else {
      canvas.fillRoundRect(btnContestX_, btnContestY_, btnContestW_, btnH_, 8,
                           cfg_.logContest ? Theme::COL_OK : Theme::COL_PANEL_BG);
      if (!formOpen_) KeyNav::add(btnContestX_, btnContestY_, btnContestW_, btnH_);
      canvas.setTextColor(cfg_.logContest ? Theme::COL_BG : Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(String("Contest: ") + (cfg_.logContest ? T("SI", "YES") : "NO"), btnContestX_ + 14, btnContestY_ + 12);

      // v2.1x: "sto facendo un'attivazione POTA/SOTA?" - stessa riga di
      // Contest, richiesta esplicita dell'utente (01/12/2026). Quando SI, il
      // riferimento (cfg_.myPota) si vede e si edita subito accanto, senza
      // dover entrare nei Settaggi - vedi fieldRef()/commitFieldEdit() per
      // il campo 50.
      canvas.fillRoundRect(actX(), btnContestY_, actW(), btnH_, 8,
                           cfg_.logActivation ? Theme::COL_OK : Theme::COL_PANEL_BG);
      if (!formOpen_) KeyNav::add(actX(), btnContestY_, actW(), btnH_);
      if (!formOpen_ && cfg_.logActivation) KeyNav::add(refX(), refY(), refW(), refH());
      canvas.setTextColor(cfg_.logActivation ? Theme::COL_BG : Theme::COL_TEXT_DIM);
      Theme::drawFit(canvas, String(narrow() ? "POTA/SOTA: " : T("Attivazione POTA/SOTA: ", "POTA/SOTA activation: ")) + (cfg_.logActivation ? T("SI", "YES") : "NO"),
                     actX() + 14, btnContestY_ + 12, actW() - 24);

      if (cfg_.logActivation) {
        bool editingRef = (editingField_ == F_ACTREF);
        canvas.setTextColor(editingRef ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
        String shownRef = editingRef ? (buf_ + "_")
                                      : (cfg_.myPota.length() ? cfg_.myPota : String(T("(tocca per il riferimento)", "(tap to set reference)")));
        if (narrow()) canvas.setTextSize(Theme::TXT_SMALL);
        Theme::drawFit(canvas, shownRef, refX(), refY() + (narrow() ? 8 : 12), refW());
      }
    }

    // v2.01: l'avviso DUPE non e' piu' qui in una riga separata - e' nel
    // blocco Nominativo del modulo (drawCallBlock()), come sulla Cardputer.
    if (formOpen_) drawForm(canvas); else drawList(canvas);
    if (formOpen_ && modePicking_) drawModePicker(canvas);   // v2.1x: overlay sopra il modulo
  }

  void onTouch(int x, int y) override {
    // v2.1x: il selettore Modo (USB/LSB/CW/AM/FM) e' un overlay a tutta
    // larghezza sopra il resto del modulo - mentre e' aperto, ogni tocco va
    // SOLO a lui (stessa convenzione gia' usata per editingField_>=0 piu'
    // sotto: un tocco "altrove" chiude senza scegliere nulla di nuovo).
    if (modePicking_) { onTouchModePicker(x, y); return; }

    if (hit(x, y, btnNewX_, btnNewY_, btnW_, btnH_)) {
      if (editingField_ >= 0) commitFieldEdit();
      if (formOpen_) {
        // "Chiudi" (QSO nuovo abbandonato) o "Annulla" (correzione scartata)
        formOpen_ = false;
        editingIndex_ = -1;
        draft_ = QsoEntry();
      } else {
        formOpen_ = true;
        editingIndex_ = -1;
        draft_ = QsoEntry();
        prefillFromLast();
      }
      return;
    }
    if (editingIndex_ >= 0) {
      if (hit(x, y, saveX(), btnContestY_, saveW(), btnH_)) { saveEditedEntry(); return; }
      if (hit(x, y, delX(), btnContestY_, delW(), btnH_)) { deleteEditedEntry(); return; }
    } else if (hit(x, y, btnContestX_, btnContestY_, btnContestW_, btnH_)) {
      if (!formOpen_) { cfg_.logContest = !cfg_.logContest; configSave(cfg_); }
      return;
    } else if (hit(x, y, actX(), btnContestY_, actW(), btnH_)) {
      if (!formOpen_) { cfg_.logActivation = !cfg_.logActivation; configSave(cfg_); }
      return;
    } else if (cfg_.logActivation && hit(x, y, refX(), refY(), refW(), refH())) {
      if (!formOpen_) startFieldEdit(F_ACTREF);
      return;
    }

    if (!formOpen_) {
      // v2.1x: se si sta editando il riferimento attivazione (F_ACTREF, unico
      // campo editabile fuori dal modulo QSO) un tocco altrove lo conferma,
      // invece di restare bloccato in modifica - stessa convenzione usata
      // sotto per i campi del modulo (editingField_ >= 0 -> commitFieldEdit()).
      if (editingField_ >= 0) { commitFieldEdit(); return; }
      // v2.1x: tocco su una riga della lista -> apre il modulo per correggerla.
      int idx = rowAt(x, y);
      if (idx >= 0) startEditEntry(idx);
      return;
    }
    if (editingField_ >= 0) { commitFieldEdit(); return; }

    // v2.1x: bottone "Cerca su QRZ" nell'angolo del blocco Nominativo - va
    // controllato PRIMA della zona di tocco generica del blocco (sotto),
    // altrimenti il tocco aprirebbe la tastiera sul Nominativo invece di
    // lanciare la ricerca.
    if (draft_.call.length() > 0 && hit(x, y, qrzBtnX(), qrzBtnY_, qrzBtnW_, qrzBtnH_)) {
      doQrzLookup();
      return;
    }

    // v2.01: il blocco Nominativo (campo 0) e' grande e fisso in cima, non
    // nella griglia - ha la sua zona di tocco a parte.
    if (y >= formY_ && y < formY_ + callBlockH_) { startFieldEdit(0); return; }

    // v2.02: gli altri campi sono una griglia di card (gridCols_ colonne,
    // geometria calcolata l'ultima volta da drawForm()/layoutGrid() - stessa
    // convenzione "layout salvato nei membri, riusato in onTouch" di
    // panel_sat.h). Fuori dall'area card: nessun campo. v2.1x: lo slot RST
    // TX/RX e' una card doppia - meta' sinistra/destra del tocco sceglie il
    // campo (vedi buildSlots()/drawFieldCardPair()).
    if (gridCols_ < 1) return;
    if (y < gridTop_ || x < formX_) return;
    int col = (x - formX_) / (gridColW_ + gridGap_);
    if (col >= gridCols_) return;
    int xInCol = (x - formX_) - col * (gridColW_ + gridGap_);
    if (xInCol > gridColW_) return;   // tocco nel corridoio fra colonne
    int visRow = (y - gridTop_) / (cardH_ + gridGap_);
    if ((y - gridTop_) - visRow * (cardH_ + gridGap_) > cardH_ - 10) return; // tocco nel corridoio fra righe
    int g = (visRow + formScroll_) * gridCols_ + col;   // indice di slot (0 = primo slot dopo il Nominativo)
    FieldSlot slots[8];
    int n = buildSlots(slots);
    if (g < 0 || g >= n) return;
    int field = slots[g].a;
    if (slots[g].b >= 0 && xInCol > gridColW_ / 2) field = slots[g].b;   // meta' destra della card -> RST RX
    startFieldEdit(field);
  }

  // v2.28: Esc da tastiera fisica chiude il selettore Modo (invece di tornare alla Home)
  bool wantsKey(const KeyEvent &ev) override { return modePicking_ && ev.action == KeyAction::Esc; }

  void onKey(const KeyEvent &ev) override {
    if (modePicking_ && editingField_ < 0) { if (ev.action == KeyAction::Esc) modePicking_ = false; return; }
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
      // v2.05: le frecce della tastiera fisica A164 spostano il focus su un
      // altro campo, su segnalazione dell'utente che non riusciva a farlo -
      // prima l'UNICO modo di cambiare campo da tastiera era Invio, che va
      // sempre e solo avanti in sequenza e sull'ultimo campo salva subito il
      // QSO. Qui invece ci si puo' muovere liberamente avanti/indietro (per
      // correggere un campo precedente) senza rischiare un salvataggio
      // involontario: moveFieldFocus() si ferma al primo/ultimo campo invece
      // di andare oltre. Sinistra/Destra = campo precedente/successivo
      // nell'ordine dei campi; Su/Giu' = una riga sopra/sotto nella griglia.
      // v2.1x: Su/Giu' ora si spostano per RIGA DI SLOT (non piu' di campo
      // grezzo) - da quando RST TX/RX condividono una card, "campo+gridCols_"
      // non corrisponde piu' alla posizione visiva sullo schermo. Sinistra/
      // Destra restano semplice +-1 sull'indice di campo: per lo slot RST
      // questo significa passare naturalmente dalla meta' sinistra (TX) a
      // quella destra (RX) della stessa card, che e' esattamente il
      // comportamento atteso.
      case KeyAction::Right: moveFieldFocus(1); break;
      case KeyAction::Left:  moveFieldFocus(-1); break;
      case KeyAction::Down:  moveFieldFocusRow(1); break;
      case KeyAction::Up:    moveFieldFocusRow(-1); break;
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

  static constexpr int kFieldCountBase = 8;
  static constexpr int kFieldCountContest = 10;   // +Scambio ricevuto, +Progressivo (v0.95)
  // v2.1x: "campo" 50 = riferimento attivazione (cfg_.myPota, un'impostazione
  // persistita, non un campo del QSO) - editabile da fieldRef()/
  // commitFieldEdit() con lo stesso meccanismo testo/tastiera degli altri
  // campi, ma fuori dalla griglia/sequenza INVIO del modulo QSO (vedi
  // moveFieldFocus()/moveFieldFocusRow() sotto, che lo escludono).
  static constexpr int F_ACTREF = 50;
  int editingField_ = -1;
  String buf_;
  QsoEntry draft_;
  int lastW_ = 1060;   // v2.1x: larghezza canvas, per i bottoni ancorati a destra (qrzBtnX())
  // v2.1x: true mentre e' aperto il selettore Modo (USB/LSB/CW/AM/FM) al
  // posto della tastiera - vedi startFieldEdit()/onTouchModePicker().
  bool modePicking_ = false;
  // v2.1x: ultimo esito di "Cerca su QRZ" (bottone nel blocco Nominativo, o
  // ricerca automatica all'inserimento del nominativo - vedi autoQrzLookup())
  // e a quale nominativo si riferisce (qrzStatusCall_): mostrato finche'
  // draft_.call resta lo stesso, sparisce da solo appena il nominativo cambia
  // o si passa a un nuovo QSO (niente piu' timeout a tempo - richiesta
  // esplicita dell'utente di vedere il nome mentre lavora il QSO, non per
  // pochi secondi soltanto).
  String qrzStatus_;
  String qrzStatusCall_;
  // v2.1x: -1 = modulo aperto per un QSO nuovo, altrimenti indice in
  // entries_ del QSO aperto in correzione (vedi startEditEntry()/
  // saveEditedEntry()/deleteEditedEntry()).
  int editingIndex_ = -1;

  static constexpr int formX_ = 20;
  static constexpr int formY_ = 140;
  static constexpr int callBlockH_ = 96;   // v2.01: altezza del blocco Nominativo "in grande"
  // v2.1x: bottone "Cerca su QRZ", nell'angolo in basso a destra del blocco
  // Nominativo (ancorato al bordo destro come qrgBtnX() del Cluster, per
  // restare dentro il pannello anche in doppio pannello).
  static constexpr int qrzBtnY_ = formY_ + 50, qrzBtnW_ = 200, qrzBtnH_ = 34;
  int qrzBtnX() const { return lastW_ - qrzBtnW_ - 20; }
  // v2.1x: selettore Modo (USB/LSB/CW/AM/FM) - overlay a tutta larghezza
  // subito sotto il blocco Nominativo, al posto della tastiera.
  static constexpr const char *kModeOptions[] = {"USB", "LSB", "CW", "AM", "FM"};
  static constexpr int kModeOptionCount = 5;
  static constexpr int modePickY_ = formY_ + callBlockH_ + 8, modePickH_ = 64;
  static constexpr int modePickBtnW_ = 150, modePickGap_ = 12;
  // v2.02: griglia dei campi sotto al Nominativo. cardH_ = altezza di ogni
  // card (stessa misura del blocco Nominativo, per lo stesso ritmo visivo);
  // cardTargetW_ = larghezza "comoda" di una card, usata per decidere quante
  // colonne entrano nello spazio disponibile (vedi layoutGrid()).
  static constexpr int cardH_ = 96;
  static constexpr int cardTargetW_ = 300;
  static constexpr int gridGap_ = 16;
  // v2.1x: bottoni leggermente piu' alti ("ingrandiamo tutto" sulla prima
  // schermata) - formY_/formY_+callBlockH_ (modulo di inserimento, gia'
  // ritenuto di misura giusta dall'utente) non toccati.
  static constexpr int btnNewX_ = 20, btnNewY_ = 80, btnW_ = 160, btnH_ = 48;
  static constexpr int btnContestX_ = 200, btnContestY_ = 80, btnContestW_ = 150;
  // v2.1x: bottoni "Salva modifiche"/"Elimina QSO", stessa riga/altezza del
  // tasto Contest - visibili solo in correzione (editingIndex_ >= 0).
  // v2.29: posizioni ora calcolate sulla larghezza vera (vedi narrow() sotto)
  // v2.1x: tasto "Attivazione POTA/SOTA: SI/NO", stessa riga di Contest,
  // visibile solo FUORI dalla correzione (stessa condizione di Contest) -
  // nessuna sovrapposizione reale con Salva/Elimina sopra, mai disegnati
  // insieme. Il riferimento (cfg_.myPota) si edita subito dopo, se attiva.
  // v2.29: in doppio pannello (~600 px, foto dell'utente del 04/12/2026) "Attivazione
  // POTA/SOTA" usciva dalla meta' e il riferimento, Salva ed Elimina finivano fuori
  // schermo. Sotto i 1000 px: tasto Attivazione fino al bordo con etichetta corta,
  // riferimento nella riga informativa in alto a destra, Salva/Elimina divisi a meta'
  // nello spazio dopo "Annulla". A schermo intero le misure restano quelle di sempre.
  bool narrow() const { return lastW_ < 1000; }
  int actX() const { return 366; }
  int actW() const { return narrow() ? lastW_ - 20 - 366 : 360; }
  int refX() const { return narrow() ? lastW_ / 2 : 742; }
  int refY() const { return narrow() ? 50 : btnContestY_; }
  int refW() const { return narrow() ? lastW_ / 2 - 20 : 260; }
  int refH() const { return narrow() ? 32 : btnH_; }
  int saveW() const { return narrow() ? (lastW_ - 20 - 200 - 12) / 2 : 220; }
  int saveX() const { return narrow() ? 200 : 380; }
  int delX() const { return narrow() ? saveX() + saveW() + 12 : 620; }
  int delW() const { return narrow() ? saveW() : 190; }

  // v2.02: geometria della griglia, calcolata da layoutGrid() (chiamato da
  // drawForm()) e riusata da onTouch() - stessa convenzione di
  // panel_sat.h::layout()/favBtn_ ecc.
  int gridCols_ = 0;
  int gridColW_ = 0;
  int gridTop_ = 0;

  int fieldCount() const { return cfg_.logContest ? kFieldCountContest : kFieldCountBase; }

  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
  }

  String *fieldRef(int row) {
    switch (row) {
      case 0: return &draft_.call;
      case 1: return &draft_.freqKHz;   // v2.1x: era &draft_.band - vedi applyFreqDerived()
      case 2: return &draft_.mode;
      case 3: return &draft_.rstTx;
      case 4: return &draft_.rstRx;
      case 5: return &draft_.locator;
      case 6: return &draft_.pota;
      case 7: return &draft_.notes;
      case 8: return &draft_.exchR;    // solo se cfg_.logContest (v0.95)
      case 9: return &draft_.serial;
      case F_ACTREF: return &cfg_.myPota;   // v2.1x: riferimento attivazione, fuori dalla griglia QSO
    }
    return nullptr;
  }

  const char *fieldLabel(int row) {
    // v2.1x: il campo 6 cambia etichetta (e significato) secondo il tasto
    // "Attivazione POTA/SOTA" della schermata precedente - richiesto
    // esplicitamente dall'utente, che si era chiesto se "Locatore"/"POTA"
    // fossero riferiti a se' o al corrispondente: Locatore (campo 5) e'
    // SEMPRE del corrispondente lavorato (standard ADIF GRIDSQUARE, non
    // cambia); questo campo invece e' la MIA attivazione quando il tasto e'
    // SI (precompilato da cfg_.myPota, scritto come MY_SIG/MY_SIG_INFO), o
    // il riferimento del corrispondente quando e' NO (scritto come SIG/
    // SIG_INFO) - vedi qso_log.h::buildAdifLine()/prefillFromLast().
    if (row == 6) return cfg_.logActivation ? T("Mia attivazione POTA/SOTA", "My POTA/SOTA activation") : T("POTA/SOTA del corrispondente", "Station worked POTA/SOTA");
    static const char *labels[kFieldCountContest] = {
      "Nominativo", "Frequenza (kHz)", "Modo", "RST TX", "RST RX", "Locatore", "Parco POTA", "Note",
      "Scambio ricevuto", "Progressivo (S/N)"
    };
    static const char *labelsEn[kFieldCountContest] = {   // v2.20
      "Callsign", "Frequency (kHz)", "Mode", "RST TX", "RST RX", "Locator", "POTA park", "Notes",
      "Exchange received", "Serial (S/N)"
    };
    return T(labels[row], labelsEn[row]);
  }

  // v2.1x: RST TX e RST RX ora condividono una sola card della griglia
  // (stessa riga, richiesta esplicita dell'utente), invece di due celle
  // separate che potevano finire su righe diverse secondo gridCols_. La
  // griglia non itera piu' direttamente sui campi 1..fieldCount()-1, ma su
  // "slot": quasi tutti un campo solo, lo slot RST ne contiene due (a=RST TX,
  // b=RST RX, disegnati fianco a fianco nella stessa card da
  // drawFieldCardPair()). b = -1 per uno slot a campo singolo.
  struct FieldSlot { int a; int b; };
  int buildSlots(FieldSlot *out) const {
    int n = 0;
    out[n++] = {1, -1};   // Frequenza
    out[n++] = {2, -1};   // Modo
    out[n++] = {3, 4};    // RST TX + RST RX, stessa card
    out[n++] = {5, -1};   // Locatore
    out[n++] = {6, -1};   // Parco POTA
    out[n++] = {7, -1};   // Note
    if (cfg_.logContest) {
      out[n++] = {8, -1}; // Scambio ricevuto
      out[n++] = {9, -1}; // Progressivo
    }
    return n;
  }
  static int slotOf(const FieldSlot *slots, int n, int field) {
    if (field <= 0) return -1;
    for (int i = 0; i < n; i++) if (slots[i].a == field || slots[i].b == field) return i;
    return -1;
  }

  void startFieldEdit(int row) {
    // v2.1x: il campo Modo non si digita piu' - richiesta esplicita
    // dell'utente ("vorrei che il modo non fosse da inserire con la
    // tastiera"). Intercetta qui PRIMA della tastiera cosi' che valga per
    // ogni modo di raggiungere il campo (touch sulla card, frecce da
    // tastiera via moveFieldFocus()/moveFieldFocusRow()).
    if (row == 2) { openModePicker(); return; }
    String *ref = fieldRef(row);
    if (!ref) return;
    editingField_ = row;
    buf_ = *ref;
    TextInput::setTextEntryMode(true);
  }

  // v2.1x: apre il selettore Modo (USB/LSB/CW/AM/FM) - usato sia quando si
  // tocca la card Modo sia quando ci si arriva con le frecce da tastiera.
  void openModePicker() {
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
    modePicking_ = true;
  }

  // v2.1x: tocco dentro il selettore Modo - FUORI dai 5 bottoni chiude senza
  // scegliere nulla (stessa convenzione "tocco altrove annulla" degli altri
  // overlay del Tab5, es. i menu a tendina).
  void onTouchModePicker(int x, int y) {
    int bx = formX_ + 12;
    for (int i = 0; i < kModeOptionCount; i++) {
      if (hit(x, y, bx, modePickY_, modePickBtnW_, modePickH_ - 16)) {
        draft_.mode = kModeOptions[i];
        applyDefaultRst();   // v1.90: stesso effetto collaterale di quando il modo si scriveva a mano
        modePicking_ = false;
        return;
      }
      bx += modePickBtnW_ + modePickGap_;
    }
    modePicking_ = false;
  }

  void drawModePicker(M5Canvas &canvas) {
    KeyNav::overlay();   // v2.28: con il selettore aperto il focus va solo sui 5 modi
    int w = canvas.width() - formX_ - 20;
    canvas.fillRoundRect(formX_, modePickY_ - 8, w, modePickH_, 8, Theme::COL_PANEL_BG);
    canvas.drawRoundRect(formX_, modePickY_ - 8, w, modePickH_, 8, Theme::COL_ACCENT);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("Modo:", "Mode:"), formX_ + 12, modePickY_ - 4);
    int bx = formX_ + 12;
    int by = modePickY_ + 14;
    canvas.setTextSize(Theme::TXT_BODY);
    for (int i = 0; i < kModeOptionCount; i++) {
      bool sel = draft_.mode == kModeOptions[i];
      canvas.fillRoundRect(bx, by, modePickBtnW_, modePickH_ - 16, 6, sel ? Theme::COL_ACCENT_DIM : Theme::COL_SIDEBAR_BG);
      KeyNav::add(bx, by, modePickBtnW_, modePickH_ - 16);
      canvas.setTextColor(sel ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
      canvas.drawString(kModeOptions[i], bx + 14, by + 8);
      bx += modePickBtnW_ + modePickGap_;
    }
  }

  // v2.1x: lettura automatica del modo dalla radio, se collegata - richiesta
  // esplicita dell'utente ("se e' collegata anche il modo deve essere letto
  // dalla radio"). Solo IC-705 per ora (radio_icom705_link.h); QMX/RedCorner
  // non espongono ancora un comando CAT di lettura modo in questo firmware
  // (vedi radio_qmx_link.h) - RadioLink::modeName() di base torna sempre "",
  // il che lascia semplicemente il selettore manuale come unica scelta.
  void syncModeFromRadio() {
    if (!radio() || !radio()->isConnected()) return;
    String m = radio()->modeName();
    if (m.length() > 0 && m != draft_.mode) {
      draft_.mode = m;
      applyDefaultRst();
    }
  }

  // v2.1x: ricerca su QRZ.com - bottone "Cerca su QRZ" nel blocco
  // Nominativo (manuale) o autoQrzLookup() (automatica, vedi sotto).
  // Chiamata BLOCCANTE (vedi qrz_lookup.h, due richieste HTTPS in serie,
  // fino a qualche secondo): accettabile per un tocco esplicito; per la
  // chiamata automatica e' lo stesso compromesso accettato esplicitamente
  // dall'utente ("vorrei vedere il nome quando inserisco il nominativo"),
  // vedi commento su autoQrzLookup(). Compila Locatore/Note solo se vuoti,
  // per non sovrascrivere correzioni manuali gia' fatte sul QSO in corso.
  void doQrzLookup() {
    String call = draft_.call;
    call.trim();
    call.toUpperCase();
    if (call.length() == 0) return;
    qrzlookup::Result r = qrzlookup::lookup(cfg_.qrzUser, cfg_.qrzPass, call);
    qrzStatusCall_ = draft_.call;   // v2.1x: a quale nominativo si riferisce questo esito
    if (r.ok) {
      if (draft_.locator.length() == 0 && r.grid.length()) draft_.locator = r.grid;
      String info = r.name;
      if (r.qth.length()) info += (info.length() ? " - " : "") + r.qth;
      if (draft_.notes.length() == 0) draft_.notes = info;
      qrzStatus_ = "QRZ: " + info;
    } else {
      qrzStatus_ = "QRZ: " + r.error;
    }
  }

  // v2.1x: ricerca AUTOMATICA su QRZ.com non appena si lascia il campo
  // Nominativo (commitFieldEdit()/moveFieldFocus(), campo 0) - richiesta
  // esplicita dell'utente (01/12/2026): "vorrei vedere il nome del
  // corrispondente quando inserisco il nominativo", solo se QRZ e'
  // configurato e c'e' una connessione. Tre condizioni, tutte verificate
  // PRIMA di aprire qualunque connessione (mai un tentativo "alla cieca"):
  // credenziali presenti, nominativo non vuoto, WiFi gia' connesso ora
  // (WiFi.status(), controllo locale e istantaneo - se non c'e' rete non si
  // prova nemmeno, niente attesa di un timeout). Non ripete la ricerca per
  // lo stesso nominativo ad ogni Invio/freccia (qrzStatusCall_). *** Nota
  // sul compromesso bloccante ***: a differenza del resto del modulo (pile-
  // up rapido, Invio non deve mai fermarsi), questa chiamata FERMA
  // l'interfaccia per la durata della ricerca (tipicamente 1-3s, fino al
  // timeout di qrz_lookup.h) subito dopo aver scritto il nominativo, prima
  // di passare a RST TX - accettato esplicitamente dall'utente insieme alla
  // richiesta; se risultasse fastidioso in un vero pile-up, la soluzione
  // immediata (senza toccare codice) e' lasciare le credenziali QRZ vuote
  // nei Settaggi e usare solo il bottone manuale.
  void autoQrzLookup() {
    if (cfg_.qrzUser.length() == 0 || cfg_.qrzPass.length() == 0) return;
    if (draft_.call.length() == 0) return;
    if (WiFi.status() != WL_CONNECTED) return;
    if (qrzStatusCall_ == draft_.call) return;
    doQrzLookup();
  }

  // v2.1x: sequenza INVIO rapida per il pile-up - richiesta esplicita
  // dell'utente ("in un pile up non perdo tempo"): Nominativo -> Invio ->
  // RST TX -> Invio -> RST RX -> Invio -> salva il QSO e torna pronto per il
  // Nominativo successivo. Prima Invio avanzava in sequenza su TUTTI i campi
  // (Frequenza, Modo, Locatore, Parco POTA, Note, ...) - ora quegli altri
  // campi si raggiungono SOLO col touch (gia' cosi' in onTouch()): se li si
  // lascia con Invio dalla tastiera e' un'edit mirata di un campo singolo,
  // il modulo resta aperto sullo stesso campo senza avanzare da solo altrove
  // (ne' si salva il QSO). Frequenza/Modo restano normalmente quelli
  // dell'ultimo QSO (prefillFromLast()) o del VFO della radio collegata -
  // in POTA si resta quasi sempre sulla stessa banda/modo per tutto il
  // pile-up, si tocca il campo solo quando cambia davvero.
  void commitFieldEdit() {
    if (editingField_ < 0) return;
    String *ref = fieldRef(editingField_);
    if (ref) *ref = buf_;
    int finished = editingField_;
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
    if (finished == 0) { draft_.call.trim(); draft_.call.toUpperCase(); autoQrzLookup(); }
    if (finished == 1) applyFreqDerived();  // v2.1x: frequenza appena scritta -> banda/FREQ ADIF derivati
    if (finished == 2) applyDefaultRst();   // v1.90: modo appena scritto -> RST proposto nei due campi successivi
    if (finished == F_ACTREF) {
      // v2.1x: F_ACTREF scrive direttamente cfg_.myPota (un'impostazione
      // persistita, non un campo del QSO) - va salvata su SD qui, e anche
      // riproposta subito nel QSO in corso se l'attivazione e' "mia" (stesso
      // comportamento di prefillFromLast(), senza aspettare il prossimo QSO).
      configSave(cfg_);
      if (cfg_.logActivation) draft_.pota = cfg_.myPota;
      return;
    }

    // v2.1x: in correzione di un QSO gia' salvato (editingIndex_ >= 0) niente
    // avanzamento automatico ne' salvataggio - si corregge un campo per volta
    // col touch e si conferma tutto insieme col tasto "Salva modifiche"
    // (vedi saveEditedEntry()), altrimenti la sequenza INVIO qui sotto
    // (pensata per il pile-up di un QSO NUOVO) finirebbe per richiamare
    // saveDraft() e accodare un QSO duplicato invece di correggere quello
    // aperto.
    if (editingIndex_ >= 0) return;

    if (finished == 0) startFieldEdit(3);        // Nominativo -> RST TX
    else if (finished == 3) startFieldEdit(4);   // RST TX -> RST RX
    else if (finished == 4) saveDraft();         // RST RX -> salva, pronto per il prossimo nominativo
    // qualunque altro campo (raggiunto solo col touch): nessun avanzamento
    // automatico, il modulo resta aperto cosi' com'e'.
  }

  void cancelFieldEdit() {
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
  }

  // v2.05: come commitFieldEdit() ma verso un campo qualsiasi (non
  // necessariamente il successivo) e SENZA salvare il QSO anche se si
  // raggiunge l'ultimo campo - e' solo spostamento del focus da tastiera,
  // vedi onKey(). Stessi effetti collaterali di commitFieldEdit() quando si
  // lascia un campo che li richiede (Nominativo: trim+maiuscolo; Modo: RST
  // proposto), applicati al campo che si lascia.
  void moveFieldFocus(int delta) {
    if (editingField_ < 0) return;
    if (editingField_ == F_ACTREF) return;   // v2.1x: fuori dalla griglia QSO, niente frecce
    int leaving = editingField_;
    String *ref = fieldRef(leaving);
    if (ref) *ref = buf_;
    if (leaving == 0) { draft_.call.trim(); draft_.call.toUpperCase(); autoQrzLookup(); }
    if (leaving == 1) applyFreqDerived();   // v2.1x
    if (leaving == 2) applyDefaultRst();
    int next = leaving + delta;
    if (next < 0) next = 0;
    if (next > fieldCount() - 1) next = fieldCount() - 1;
    if (next == leaving) return;   // gia' al bordo della griglia: non fare nulla
    startFieldEdit(next);
  }

  // v2.1x: come moveFieldFocus() ma spostandosi di "rowDelta" RIGHE nella
  // griglia a slot (vedi buildSlots()) invece che di campi grezzi - necessario
  // perche' lo slot RST TX/RX occupa una sola riga di griglia pur coprendo
  // due campi. Dal campo 0 (Nominativo, fuori griglia) si scende/sale
  // comunque di una riga piena di griglia (comportamento precedente).
  void moveFieldFocusRow(int rowDelta) {
    if (editingField_ < 0) return;
    FieldSlot slots[8];
    int n = buildSlots(slots);
    int curSlot = slotOf(slots, n, editingField_);
    int cols = gridCols_ > 0 ? gridCols_ : 1;
    if (curSlot < 0) { moveFieldFocus(rowDelta * cols); return; }   // campo 0: nessuno slot sopra
    bool wasB = (slots[curSlot].b == editingField_);
    int leaving = editingField_;
    String *ref = fieldRef(leaving);
    if (ref) *ref = buf_;
    if (leaving == 1) applyFreqDerived();
    if (leaving == 2) applyDefaultRst();
    int target = curSlot + rowDelta * cols;
    if (target < 0) target = 0;
    if (target > n - 1) target = n - 1;
    int newField = (wasB && slots[target].b >= 0) ? slots[target].b : slots[target].a;
    if (newField == leaving) return;   // gia' al bordo: non fare nulla
    startFieldEdit(newField);
  }

  void drawForm(M5Canvas &canvas) {
    // v2.01: il blocco Nominativo (campo 0) e' grande e FISSO in cima al
    // modulo - non scorre via con gli altri campi (vedi commento in testa
    // al file).
    drawCallBlock(canvas);

    // v2.02: gli altri campi sono una griglia di card, non piu' una lista
    // stretta - sfrutta la larghezza vera dello schermo invece di usare solo
    // la colonna di sinistra. v2.1x: itera su "slot" (buildSlots()), non piu'
    // su campi grezzi - lo slot RST TX/RX occupa una sola card doppia.
    FieldSlot slots[8];
    int gridN = buildSlots(slots);
    layoutGrid(canvas.width());
    gridTop_ = formY_ + callBlockH_ + gridGap_;

    // v1.90: se la tastiera touch e' aperta copre il fondo dello schermo:
    // si scorre la griglia quanto basta per tenere la card in modifica
    // sopra di essa. Con la tastiera fisica A164 non succede nulla.
    int panelBottomOnScreen = Theme::TOPBAR_H + canvas.height();
    int kbTop = Theme::screenH() - VKeyboard.height();
    int visibleBottom = canvas.height() - (kbTop < panelBottomOnScreen ? panelBottomOnScreen - kbTop : 0);
    int maxRows = (visibleBottom - gridTop_ + gridGap_) / (cardH_ + gridGap_);
    if (maxRows < 1) maxRows = 1;
    int rowsTotal = (gridN + gridCols_ - 1) / gridCols_;

    // formScroll_ conta righe di griglia, a partire dal primo slot (il campo 0
    // non scorre mai via, resta nel blocco Nominativo in alto).
    int editingSlot = slotOf(slots, gridN, editingField_);
    int editingRow = (editingSlot >= 0) ? editingSlot / gridCols_ : -1;
    if (editingRow >= 0) {
      if (editingRow < formScroll_) formScroll_ = editingRow;
      if (editingRow >= formScroll_ + maxRows) formScroll_ = editingRow - maxRows + 1;
    } else if (!VKeyboard.isVisible()) {
      formScroll_ = 0;
    }
    if (formScroll_ > rowsTotal - 1) formScroll_ = rowsTotal > 0 ? rowsTotal - 1 : 0;
    if (formScroll_ < 0) formScroll_ = 0;

    for (int g = 0; g < gridN; g++) {
      int row = g / gridCols_;
      if (row < formScroll_) continue;
      int visRow = row - formScroll_;
      if (visRow >= maxRows) break;
      int col = g % gridCols_;
      int cx = formX_ + col * (gridColW_ + gridGap_);
      int cy = gridTop_ + visRow * (cardH_ + gridGap_);
      if (slots[g].b < 0) drawFieldCard(canvas, slots[g].a, cx, cy);
      else drawFieldCardPair(canvas, slots[g].a, slots[g].b, cx, cy);
    }
  }

  // v2.02: quante colonne entrano nella larghezza disponibile (stesso
  // calcolo sia per disegnare sia, via gridCols_/gridColW_, per il
  // hit-test di onTouch() - vedi commento li'). availW e' la stessa
  // larghezza usata dal blocco Nominativo (canvas.width() - formX_ - 20).
  void layoutGrid(int canvasW) {
    int availW = canvasW - formX_ - 20;
    int cols = (availW + gridGap_) / (cardTargetW_ + gridGap_);
    if (cols < 1) cols = 1;
    if (cols > 4) cols = 4;
    gridCols_ = cols;
    gridColW_ = (availW - (cols - 1) * gridGap_) / cols;
  }

  // v2.02: una card campo della griglia (etichetta piccola sopra, valore
  // grande sotto) - stesso stile a card del blocco Nominativo ma piu'
  // piccola, e con Theme::TXT_FIELD al posto di Theme::TXT_HUGE per il
  // valore.
  void drawFieldCard(M5Canvas &canvas, int i, int cx, int cy) {
    bool editing = (editingField_ == i);
    int ch = cardH_ - 10;
    canvas.fillRoundRect(cx, cy, gridColW_, ch, 8, Theme::COL_PANEL_BG);
    canvas.drawRoundRect(cx, cy, gridColW_, ch, 8, editing ? Theme::COL_ACCENT : Theme::COL_BORDER);
    KeyNav::add(cx, cy, gridColW_, ch);   // v2.28

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    Theme::drawFit(canvas, fieldLabel(i), cx + 14, cy + 8, gridColW_ - 28);

    String *ref = fieldRef(i);
    String shown = editing ? (buf_ + "_") : (ref ? *ref : "");
    if (shown.length() == 0) shown = "-";
    canvas.setTextColor(editing ? Theme::COL_ACCENT : Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_FIELD);
    Theme::drawFit(canvas, shown, cx + 14, cy + 34, gridColW_ - 28);
  }

  // v2.1x: card doppia per lo slot RST TX/RX - stesso stile/dimensioni di
  // drawFieldCard() ma con due valori affiancati nella stessa card (sinistra
  // = fieldA/RST TX, destra = fieldB/RST RX), separati da una linea sottile;
  // ciascuna meta' si tocca ed edita separatamente (vedi onTouch()).
  void drawFieldCardPair(M5Canvas &canvas, int fieldA, int fieldB, int cx, int cy) {
    bool editingA = (editingField_ == fieldA);
    bool editingB = (editingField_ == fieldB);
    int ch = cardH_ - 10;
    canvas.fillRoundRect(cx, cy, gridColW_, ch, 8, Theme::COL_PANEL_BG);
    canvas.drawRoundRect(cx, cy, gridColW_, ch, 8, (editingA || editingB) ? Theme::COL_ACCENT : Theme::COL_BORDER);
    canvas.drawFastVLine(cx + gridColW_ / 2, cy + 8, ch - 16, Theme::COL_BORDER);
    KeyNav::add(cx, cy, gridColW_ / 2 - 4, ch);                      // v2.28: RST TX
    KeyNav::add(cx + gridColW_ / 2 + 4, cy, gridColW_ / 2 - 4, ch);  //        RST RX

    int halfW = gridColW_ / 2;
    drawHalfField(canvas, fieldA, cx + 14, cy, halfW - 20, editingA);
    drawHalfField(canvas, fieldB, cx + halfW + 14, cy, halfW - 20, editingB);
  }

  void drawHalfField(M5Canvas &canvas, int field, int cx, int cy, int w, bool editing) {
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    Theme::drawFit(canvas, fieldLabel(field), cx, cy + 8, w);

    String *ref = fieldRef(field);
    String shown = editing ? (buf_ + "_") : (ref ? *ref : "");
    if (shown.length() == 0) shown = "-";
    canvas.setTextColor(editing ? Theme::COL_ACCENT : Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_FIELD);
    Theme::drawFit(canvas, shown, cx, cy + 34, w);
  }

  // v2.01: blocco Nominativo "in grande" - PORTATO dalla Cardputer
  // (drawLogExt(): "NOMINATIVO" piccolo sopra, testo a textSize 4 sotto,
  // avviso DUPE/gia'-lavorato accanto all'etichetta). Qui niente display
  // esterno separato: e' semplicemente la parte alta del modulo, sempre
  // visibile, con una card leggera per distinguerlo dagli altri campi.
  void drawCallBlock(M5Canvas &canvas) {
    bool editing = (editingField_ == 0);
    int bw = canvas.width() - formX_ - 20;
    int bh = callBlockH_ - 10;
    canvas.fillRoundRect(formX_, formY_, bw, bh, 8, Theme::COL_PANEL_BG);
    canvas.drawRoundRect(formX_, formY_, bw, bh, 8, editing ? Theme::COL_ACCENT : Theme::COL_BORDER);
    // v2.28: se c'e' il bottone QRZ, il blocco si registra solo a sinistra di esso
    KeyNav::add(formX_, formY_, draft_.call.length() > 0 ? qrzBtnX() - formX_ - 12 : bw, bh);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("NOMINATIVO", "CALLSIGN"), formX_ + 16, formY_ + 8);

    int dk = dupeKind();
    if (dk == 1) {
      canvas.setTextColor(Theme::COL_ERR);
      canvas.drawString("DUPE!", formX_ + bw - 140, formY_ + 8);
    } else if (dk == 2) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString(T("gia' lavorato oggi (altra banda/modo)", "worked today (other band/mode)"), formX_ + 180, formY_ + 8);
    }

    String call = editing ? buf_ : draft_.call;
    canvas.setTextSize(Theme::TXT_HUGE);
    if (call.length() == 0 && !editing) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("Nominativo", "Callsign"), formX_ + 16, formY_ + 32);
    } else {
      canvas.setTextColor(dk == 1 ? Theme::COL_ERR : (editing ? Theme::COL_ACCENT : Theme::COL_TEXT));
      canvas.drawString(call + (editing ? "_" : ""), formX_ + 16, formY_ + 32);
    }

    // v2.1x: bottone "Cerca su QRZ" (richiesta esplicita dell'utente:
    // "scaricare alcuni dati del QSO... il nome o altri dati salienti") -
    // solo con un nominativo gia' scritto, altrimenti non c'e' nulla da
    // cercare. Da v2.1x la ricerca parte anche da sola non appena si lascia
    // il campo Nominativo (autoQrzLookup(), se QRZ e' configurato e c'e'
    // connessione) - il bottone resta comunque utile per ritentare (es. se
    // all'inserimento non c'era ancora WiFi). L'esito resta visibile finche'
    // si riferisce al nominativo attuale (qrzStatusCall_ == draft_.call),
    // sparisce da solo appena il nominativo cambia o si passa a un nuovo QSO
    // - niente piu' timeout a tempo, richiesta esplicita dell'utente di
    // vedere il nome del corrispondente mentre lavora il QSO.
    if (draft_.call.length() > 0) {
      int bx = qrzBtnX();
      canvas.fillRoundRect(bx, qrzBtnY_, qrzBtnW_, qrzBtnH_, 6, Theme::COL_SIDEBAR_BG);
      KeyNav::add(bx, qrzBtnY_, qrzBtnW_, qrzBtnH_);
      canvas.drawRoundRect(bx, qrzBtnY_, qrzBtnW_, qrzBtnH_, 6, Theme::COL_ACCENT);
      canvas.setTextColor(Theme::COL_ACCENT);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(T("Cerca su QRZ", "QRZ lookup"), bx + 16, qrzBtnY_ + 10);

      if (qrzStatus_.length() > 0 && qrzStatusCall_ == draft_.call) {
        canvas.setTextColor(Theme::COL_TEXT_DIM);
        Theme::drawFit(canvas, qrzStatus_, formX_ + 16, qrzBtnY_ + 10, bx - formX_ - 32);
      }
    }
  }

  // v2.01: DUPE live (PORTATO da checkDupe() della Cardputer), ricalcolato
  // ad ogni frame sul nominativo attualmente a schermo - in digitazione
  // (buf_) o gia' scritto (draft_.call) - non piu' solo al termine della
  // digitazione del campo. 0 = nessuno, 1 = DUPE (stesso nominativo base,
  // banda e modo gia' loggati oggi), 2 = nominativo gia' lavorato oggi ma
  // su banda/modo diversi (solo informativo, come sulla Cardputer).
  int dupeKind() const {
    String call = (editingField_ == 0) ? buf_ : draft_.call;
    call.trim();
    if (call.length() < 3) return 0;
    String me = baseCallOf(call);
    bool otherBandMode = false;
    for (size_t i = 0; i < entries_.size(); i++) {
      if ((int) i == editingIndex_) continue;   // v2.1x: in correzione, non confrontare il QSO con se stesso
      const QsoEntry &x = entries_[i];
      if (baseCallOf(x.call) != me) continue;
      if (x.band == draft_.band && x.mode == draft_.mode) return 1;
      otherBandMode = true;
    }
    return otherBandMode ? 2 : 0;
  }

  // v2.01: nominativo "base" senza prefissi/suffissi portatili (/P, /QRP,
  // /M, /MM, F/...) - stesso algoritmo di baseCallOf() della Cardputer: il
  // pezzo piu' lungo tra gli "/" e' il nominativo vero.
  static String baseCallOf(String in) {
    in.trim();
    in.toUpperCase();
    String best, cur;
    for (int i = 0; i <= (int) in.length(); i++) {
      char c = (i < (int) in.length()) ? in[i] : '/';
      if (c == '/') {
        if (cur.length() > best.length()) best = cur;
        cur = "";
      } else {
        cur += c;
      }
    }
    return best;
  }

  // v2.1x: ingrandita su richiesta esplicita dell'utente ("la prima
  // schermata occupa una porzione minima del display") - prima usava
  // TXT_SMALL (0.9) con un massimo fisso di 10 righe a 28px di passo,
  // lasciando vuota buona parte dei 664px disponibili sotto la barra dei
  // bottoni. Ora: intestazione e righe a TXT_FIELD (1.6, stessa misura usata
  // dai valori del modulo di inserimento), passo di riga listRowH_ e numero
  // di righe calcolato per riempire davvero lo spazio verticale disponibile
  // invece di un limite fisso a 10.
  static constexpr int listTop_ = 190;
  static constexpr int listRowH_ = 48;

  // v2.1x: indice in entries_ di ogni riga visibile (dall'alto in basso),
  // ricostruito ad ogni drawList() - usato da rowAt() per il tocco (correzione).
  std::vector<int> visibleRows_;

  void drawList(M5Canvas &canvas) {
    visibleRows_.clear();
    int y = listTop_;
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    String header = T("Ora    Nominativo  Freq(kHz) Modo  RST       POTA", "Time   Callsign    Freq(kHz) Mode  RST       POTA");   // stesse larghezze di colonna
    if (cfg_.logContest) header += T("   S/N   Scambio", "   S/N   Exch.");
    canvas.drawString(header, formX_, y);
    y += listRowH_;
    int maxRows = (canvas.height() - y - 20) / listRowH_;
    if (maxRows < 1) maxRows = 1;
    int shown = 0;
    canvas.setTextSize(Theme::TXT_FIELD);
    for (int i = (int) entries_.size() - 1; i >= 0 && shown < maxRows; i--, shown++) {
      const QsoEntry &e = entries_[i];
      String freqCol = e.freqKHz.length() ? e.freqKHz : e.band;   // v2.1x: fallback banda per i QSO vecchi/satellite
      String line = e.timeUtc + "  " + pad(e.call, 10) + pad(freqCol, 9) + pad(e.mode, 5) +
                    pad(e.rstTx + "/" + e.rstRx, 10) + (cfg_.logContest ? pad(e.pota, 6) : e.pota);
      if (cfg_.logContest) line += pad(e.serial, 5) + e.exchR;
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.drawString(line, formX_, y);
      KeyNav::add(formX_ - 6, y - 6, canvas.width() - formX_ - 14, listRowH_ - 8);   // v2.28: QSO da correggere
      visibleRows_.push_back(i);
      y += listRowH_;
    }
    if (entries_.empty()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      Theme::drawFit(canvas, T("Nessun QSO loggato in questa sessione.", "No QSOs logged in this session."), formX_, y, lastW_ - formX_ - 20);   // v2.29
    }
  }

  // v2.1x: indice in entries_ della riga della lista toccata in (x,y), o -1
  // se il tocco e' fuori dalle righe disegnate da drawList() (intestazione
  // compresa).
  int rowAt(int x, int y) const {
    if (x < formX_) return -1;
    int rowsTop = listTop_ + listRowH_;   // sotto l'intestazione
    if (y < rowsTop) return -1;
    int row = (y - rowsTop) / listRowH_;
    if (row < 0 || row >= (int) visibleRows_.size()) return -1;
    return visibleRows_[row];
  }

  void startEditEntry(int idx) {
    if (idx < 0 || idx >= (int) entries_.size()) return;
    if (editingField_ >= 0) cancelFieldEdit();
    editingIndex_ = idx;
    draft_ = entries_[idx];
    formOpen_ = true;
    formScroll_ = 0;
  }

  // v2.1x: conferma le correzioni fatte sul QSO in editingIndex_ - sostituisce
  // l'entry in entries_[] e riscrive per intero il file ADIF del giorno
  // (rewriteTodayFile()), visto che e' un formato ad append e non si puo'
  // correggere una riga sola gia' scritta su SD.
  void saveEditedEntry() {
    if (editingIndex_ < 0 || editingIndex_ >= (int) entries_.size()) return;
    if (editingField_ >= 0) { String *ref = fieldRef(editingField_); if (ref) *ref = buf_; editingField_ = -1; TextInput::setTextEntryMode(false); }
    draft_.call.trim();
    draft_.call.toUpperCase();
    entries_[editingIndex_] = draft_;
    rewriteTodayFile();
    formOpen_ = false;
    editingIndex_ = -1;
    draft_ = QsoEntry();
  }

  void deleteEditedEntry() {
    if (editingIndex_ < 0 || editingIndex_ >= (int) entries_.size()) return;
    entries_.erase(entries_.begin() + editingIndex_);
    rewriteTodayFile();
    formOpen_ = false;
    editingIndex_ = -1;
    draft_ = QsoEntry();
  }

  // v2.1x: riscrive da zero il file ADIF di oggi a partire da entries_[] (in
  // RAM) - serve per correggere/eliminare un QSO, dato che appendToFile()
  // scrive solo in append e qui potrebbe servire cambiare/togliere una riga
  // nel mezzo del file. Stesso formato/stesse funzioni di scrittura di
  // qso_log.h (buildAdifLine()/appendLineToFile()), nessun formato nuovo.
  void rewriteTodayFile() {
    String today, dummyTime;
    nowUtc(today, dummyTime);
    String path = qsolog::pathForDate(today);
    qsolog::ensureLogDir("LOG");
    SD.remove(path);
    for (auto &e : entries_) qsolog::appendLineToFile("LOG", path, qsolog::buildAdifLine(e));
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

    entries_.push_back(draft_);
    appendToFile(draft_);
    if (cfg_.logContest) { cfg_.contestSerial++; configSave(cfg_); }   // progressivo: avanti di uno ad ogni QSO contest (v0.95)
    draft_ = QsoEntry();
    prefillFromLast(); // banda/modo dell'ultimo QSO: in POTA si resta quasi sempre sullo stesso
    startFieldEdit(0); // pronto per il prossimo QSO (logging rapido in POTA) - dupeKind() si azzera da solo (draft_.call vuoto)
  }

  // Precompila frequenza e modo del prossimo QSO con quelli dell'ultimo loggato
  // (da SD o in questa sessione), solo se il modulo e' ancora vuoto.
  void prefillFromLast() {
    if (cfg_.logContest && draft_.serial.length() == 0) draft_.serial = String(cfg_.contestSerial);   // v0.95
    // v1.90: con una radio collegata la frequenza viene dal VFO (piu' affidabile
    // dell'ultimo QSO, se nel frattempo si e' cambiata banda). v2.1x: precompila
    // il campo Frequenza (kHz) invece della sola banda - banda/FREQ ADIF seguono
    // da applyFreqDerived().
    if (draft_.freqKHz.length() == 0 && radio() && radio()->isConnected() && radio()->frequencyHz() > 0) {
      draft_.freqKHz = String((long) (radio()->frequencyHz() / 1000.0));
      applyFreqDerived();
    }
    if (!entries_.empty()) {
      if (draft_.freqKHz.length() == 0) { draft_.freqKHz = entries_.back().freqKHz; applyFreqDerived(); }
      if (draft_.mode.length() == 0) draft_.mode = entries_.back().mode;
    }
    // v2.1x: "Parco POTA" precompilato dalla propria attivazione (Settaggi,
    // cfg_.myPota) - richiesta esplicita dell'utente ("dove inserisco la
    // referenza della mia eventuale attivazione pota?"): prima andava
    // ridigitato a mano identico per ogni QSO dell'attivazione. Resta comunque
    // modificabile/azzerabile per il singolo QSO (es. un contatto fuori POTA).
    // v2.1x: precompilazione e significato (mia attivazione vs. riferimento
    // del corrispondente) seguono il tasto "Attivazione POTA/SOTA" della
    // schermata precedente - vedi fieldLabel()/qso_log.h::buildAdifLine().
    // Quando il tasto e' NO, il campo parte vuoto ad ogni nuovo QSO (il
    // riferimento del corrispondente e' diverso per ogni QSO, non ha senso
    // riproporre quello del QSO precedente).
    draft_.potaIsMine = cfg_.logActivation;
    if (cfg_.logActivation && draft_.pota.length() == 0 && cfg_.myPota.length() > 0) draft_.pota = cfg_.myPota;
    applyDefaultRst();
  }

  // v2.1x: sostituisce il vecchio campo "Banda" - l'operatore digita la
  // frequenza in kHz (es. "7150", come si scrive comunemente in POTA/SOTA) e
  // da qui si derivano sia la banda ADIF (BAND, nomenclatura standard, usata
  // anche dal dupe-check) sia il tag FREQ (MHz, stesso formato "6 decimali"
  // gia' usato dall'autocompilazione da radio in saveDraft()). Richiamata
  // ogni volta che si lascia il campo Frequenza (commitFieldEdit()/
  // moveFieldFocus()) e durante prefillFromLast().
  void applyFreqDerived() {
    double kHz = draft_.freqKHz.toDouble();
    if (kHz <= 0) { draft_.band = ""; return; }
    double hz = kHz * 1000.0;
    String b = bandFromHz(hz);
    if (b.length()) draft_.band = b;
    draft_.freqTxMHz = String(hz / 1e6, 6);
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
        // v2.1x: ricostruisce freqKHz (solo per la colonna Frequenza del
        // modulo Log) da FREQ se presente - QSO salvati prima di questo campo
        // (o loggati dal pannello Satelliti) mostreranno comunque la banda,
        // vedi drawList()/drawFieldCard().
        if (any && cur.freqKHz.length() == 0 && cur.freqTxMHz.length() > 0) {
          double mhz = cur.freqTxMHz.toDouble();
          if (mhz > 0) cur.freqKHz = String((long) (mhz * 1000.0 + 0.5));
        }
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
      else if (tag == "MY_SIG_INFO") { cur.pota = val; cur.potaIsMine = true; }   // v2.1x: mia attivazione
      else if (tag == "SIG_INFO") { cur.pota = val; cur.potaIsMine = false; }     // v2.1x: riferimento del corrispondente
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
