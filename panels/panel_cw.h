// panel_cw.h - CW Trainer (ascolta caratteri CW generati dal Tab5 e scrivi
// quello che hai sentito) e CW Assist (decodifica CW dall'audio, PORTATA
// dalla OLR Suite Cardputer v2.8 - cw_decoder.h e' lo stesso motore
// cwdecoder.h, identico; cw_assist_audio.h e' la sorgente audio, WiFi
// dall'IC-705 o microfono del Tab5).
//
// v1.97: Trainer RIALLINEATO alle modalita'/impostazioni della Cardputer
// v2.8 (richiesta esplicita dell'utente, 30/11/2026: "guarda le modalita
// e impostazioni che abbiamo su cardputer e ribaltiamole qui"):
// - 4 modalita' (prima solo Koch): Caratteri (Standard), Gruppi-5,
//   Nominativi, Koch - stessa logica di generazione di OLR_Suite_v2.8.ino
//   (selectNewTarget(), righe ~11020-11060), semplificata per il Tab5
//   (nessuno spazio tra i gruppi, confrontato comunque senza spazi come
//   fa normalizeAnswer() sulla Cardputer).
// - Velocita' effettiva/spaziatura Farnsworth (effWpm_, prima assente -
//   solo la velocita' dei caratteri era regolabile): stessa formula di
//   playMorseCore() sulla Cardputer (righe ~10428-10436), col vincolo
//   Koch (gap allargato, caratteri comunque veloci) replicato identico.
// - Regolazione volume (volume_, 20..255): prima il Trainer non chiamava
//   MAI M5.Speaker.setVolume() - suonava al volume di default
//   (probabilmente basso), da cui la segnalazione "audio molto molto
//   basso". Ora richiamato prima di ogni sequenza, come curVol() fa
//   sulla Cardputer.
// - Categorie di caratteri (Lettere/Numeri/Punteggiatura/Abbreviazioni)
//   per le modalita' Caratteri e Gruppi-5, stesso elenco di
//   trainingItems[] della Cardputer (righe ~412-431).
// - Nominativi: prefisso + cifra + 2-3 lettere, come selectNewTarget()
//   modalita' Callsign - lista prefissi SEMPLIFICATA (piatta, senza i
//   pesi per continente di pickCallPrefix(), non essenziali per
//   l'allenamento all'ascolto).
// - NON portato (deliberatamente, fuori scopo "ascolto"): TX/paddle/
//   keyer (keyMode/keySwap/keyDitPin/keyDahPin - serve hardware paddle
//   non presente sul Tab5), tono/attesa iniziale/durata sessione/
//   auto-velocita'/prefisso VVV (si puo' aggiungere in seguito se
//   richiesto).
//
// v1.98 (CW, 30/11/2026): aggiunta "Caratteri custom" - mancava rispetto
// alla Cardputer (richiesta esplicita dell'utente: "verifica ed integra").
// PORTATO da customCharsString/useCustomChars/handleCustomInput() della
// Cardputer (OLR_Suite_v2.8.ino, righe ~10286-10366 e ~11034-11036): una
// lista libera di caratteri/cifre (max 20, tutto maiuscolo) che l'utente
// digita, con un interruttore ON/OFF; quando attiva, selectNewTarget()
// pesca SEMPRE un carattere a caso da quella lista invece che dalla
// categoria/gruppo/nominativo della modalita' corrente - stessa priorita'
// della Cardputer (vince su Caratteri/Gruppi-5/Nominativi, MAI su Koch,
// che ha sempre il proprio set fisso). Qui non c'e' un menu a parte come
// sulla Cardputer (K_UP/K_DN + INVIO): tocco diretto del campo testo nella
// schermata Trainer, stesso editing a riquadro di "Cosa hai sentito?".
// Non persistito su SD (come charWpm_/volume_/mode_, gia' cosi' prima):
// si azzera a un nuovo avvio - DIVENTATO persistito in v2.04, vedi sotto.
//
// v2.04 (30/11/2026): su richiesta esplicita dell'utente ("ogni valore che
// imposto in qualsiasi schermata deve memorizzarsi e devo ritrovarlo al
// riavvio") - modo, livello Koch, velocita' carattere/effettiva, volume,
// categorie attive e lo stato/lista "caratteri custom" ora si caricano da
// OlrConfig al primo onEnter() di questo pannello (una volta sola: cfgLoaded_)
// e si salvano su SD (configSave()) subito dopo ogni modifica, con le stesse
// chiavi SD di config.h/config.cpp (CWMODE/CWKOCH/CWWPM/CWEFFWPM/CWVOL/
// CWCATS/CWCUSTOMON/CWCUSTOM).
//
// *** Cosa NON e' stato portato da cwassist.h (volutamente, per restare
// nello scopo "assistenza all'ascolto", non "operare la radio da qui") ***
// - Tasto CW/break-in/invio CAT dei QSO (civSend/txQueue): e' un keyer CW
//   via CI-V, funzione diversa e più delicata (trasmette davvero);
// - Riconoscimento del contesto QSO (nominativi, parole tipiche CQ/RST/
//   73...) in cwactx.h: estetica/assistenza avanzata, per dopo;
// - Taratura del guadagno del microfono via registri del codec ES8311:
//   specifica del Cardputer ADV, non ha senso sul Tab5 (vedi
//   cw_assist_audio.h).
#pragma once
#include <vector>
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../text_input.h"
#include "../cw_decoder.h"
#include "../cw_assist_audio.h"
#include "../radio_icom705_link.h"
#include "../cwactx_core.h"
#include "../cw_tx.h"
#include "../cw_smart.h"
#include <M5Unified.h>
#include <string.h>

enum class CwMode : uint8_t { Standard, Groups5, Callsigns, Koch };

// v2.1x: 4 modalita' della scheda TX (paddle) - PORTATO da txMode 0..5 di
// runTxSession() della Cardputer (OLR_Suite_v2.8.ino): qui Eco lettere/
// gruppi/nominativi della Cardputer diventano UNA sola voce "Echo" perche'
// condividono gia' generateSequence() (mode_/categorie/custom della scheda
// Trainer) invece della pool separata echoPool().
enum class TxMode : uint8_t { Free, Echo, Phrase, Qso };

class CwPanel : public Panel {
public:
  // v2.04: + OlrConfig&, per caricare/salvare le impostazioni del Trainer.
  CwPanel(OlrConfig &cfg, Icom705Link *radio = nullptr) : cfg_(cfg), radio_(radio) {}

  const char *name() const override { return "CW Trainer / CW Assist"; }

  // v2.04: le impostazioni si caricano una volta sola (cfgLoaded_), non ad
  // ogni onEnter() - altrimenti una modifica appena fatta e subito salvata
  // verrebbe comunque rispettata (si ricaricherebbe lo stesso valore), ma
  // e' piu' chiaro cosi': "carica allo start del pannello, poi vive in RAM
  // e si salva ad ogni tocco che cambia qualcosa".
  void onEnter() override {
    if (!cfgLoaded_) { loadFromCfg(); cfgLoaded_ = true; }
    autoPickSource();   // v2.37
    if (!cwSmartLoaded_) {
      cwSmart_.begin(&cfg_);
      cwTx_.begin(radio_);
      cwSmart_.name() = cfg_.cwaName;
      cwSmart_.qth() = cfg_.cwaQth;
      cwSmart_.rig() = cfg_.cwaRig;
      cwSmart_.ant() = cfg_.cwaAnt;
      cwSmart_.pwr() = cfg_.cwaPwr;
      cwSmart_.rst() = cfg_.cwaRst;
      cwSmart_.sotaRef() = cfg_.cwaSotaRef;
      cwTx_.setWpm(cfg_.cwaTxWpm);
      cwSmartLoaded_ = true;
    }
  }
  void onExit() override {
    if (editing_ || customEditing_ || dxEditing_ || txFreeEditing_ || qsoEditField_ >= 0) TextInput::setTextEntryMode(false);
    editing_ = false;
    customEditing_ = false;   // v1.98
    dxEditing_ = false;       // v2.1x
    txFreeEditing_ = false;   // v2.1x
    qsoEditField_ = -1;       // v2.1x
    autoNextPending_ = false;   // v2.1x: si esce dal pannello, niente auto-continua in sospeso al rientro
    txAutoNextPending_ = false; // v2.1x: idem per un bersaglio TX in sospeso
    decRun_ = false;
    { DecLock lk(decMux_); cwassist::demoSet(false, nullptr, 600.0f); }   // 03/12/2026
    if (cwassist::isRunning()) { cwassist::stop(); assistOn_ = false; }
    if (cwTx_.armed()) cwTx_.arm(false);   // v2.1x: si esce dal pannello, TX sempre disarmata per sicurezza
    keyerDisable();   // v2.40: niente tono rimasto acceso uscendo dal pannello
  }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("CW Trainer / CW Assist", 20, 20);

    layoutTabs(canvas.width());   // v2.29
    layoutAll(canvas.width());   // v2.29: posizioni di tutte le schede
    drawTab(canvas, 0, "Trainer", tabTrainerX_);
    drawTab(canvas, 1, "Assist", tabAssistX_);
    drawTab(canvas, 2, tabW_ < 180 ? "TX" : "TX (paddle)", tabTxX_);
    drawTab(canvas, 3, T("Impostazioni", "Settings"), tabSettingsX_);

    // v2.1x: il tasto fisico del paddle va letto ad ogni frame mentre la
    // scheda TX e' a schermo, non solo sul tocco - vedi keyerTick(). Se si
    // cambia scheda mentre si sta tenendo premuto il paddle, keying_ resta
    // "vero" fino al prossimo rilascio: innocuo (il tono si ferma comunque
    // al rilascio), ma si esce dalla TX solo quando il paddle e' libero per
    // evitare di lasciare un tono acceso a schermo cambiato.
    // 03/12/2026: l'ascolto CW Assist si svuota ad OGNI frame, qualunque
    // scheda sia aperta (prima solo dentro drawAssist(): sulla scheda TX o
    // Impostazioni l'anello da 0,5 s traboccava e l'audio andava perso).
    pumpAssist();
    if (tab_ != 2) keyerDisable();   // v2.40: keyer attivo solo con la scheda TX a schermo

    if (tab_ == 0) drawTrainer(canvas);
    else if (tab_ == 1) drawAssist(canvas);
    else if (tab_ == 2) drawTx(canvas);
    else drawSettings(canvas);
  }

  void onTouch(int x, int y) override {
    if (hit(x, y, tabTrainerX_, tabY_, tabW_, tabH_)) { tab_ = 0; return; }
    if (hit(x, y, tabAssistX_, tabY_, tabW_, tabH_)) { tab_ = 1; return; }
    if (hit(x, y, tabTxX_, tabY_, tabW_, tabH_)) { tab_ = 2; return; }
    if (hit(x, y, tabSettingsX_, tabY_, tabW_, tabH_)) { tab_ = 3; return; }
    if (tab_ == 0) { onTouchTrainer(x, y); return; }
    if (tab_ == 1) { onTouchAssist(x, y); return; }
    if (tab_ == 2) { onTouchTx(x, y); return; }
    onTouchSettings(x, y);
  }

  // v2.1x: semplificata - le impostazioni (velocita'/volume/modo/categorie/
  // custom/durata/auto-velocita'/keyer) sono ora tutte nella scheda
  // "Impostazioni" (vedi onTouchSettings()), per lasciare qui solo il
  // percorso di allenamento vero e proprio (Ascolta/risposta/Verifica) -
  // richiesta dell'utente per evitare che questa schermata torni affollata.
  void onTouchTrainer(int x, int y) {
    if (hit(x, y, listenX_, listenY_, btnW_, btnH_)) {
      startOrReplaySequence();
      return;
    }
    if (hit(x, y, answerX_, answerY_, answerW_, 44)) {
      if (!editing_) {
        if (customEditing_) { customEditing_ = false; TextInput::setTextEntryMode(false); }   // v1.98: un editing alla volta
        editing_ = true; buf_ = ""; TextInput::setTextEntryMode(true);
      }
      return;
    }
    if (hit(x, y, checkX_, checkY_, checkW_, btnH_)) { checkAnswer(); return; }
  }

  void onTouchAssist(int x, int y) {
    if (hit(x, y, aStartX_, aRowY_, 160, 44)) { toggleAssist(); return; }
    if (hit(x, y, aSrcX_, aRowY_, aSrcW_, 44)) { toggleSource(); return; }
    if (hit(x, y, aToneX_, aToneY_, aToneW_, 44)) { cycleToneMode(); return; }
    if (hit(x, y, aDemoX_, aDemoY_, aDemoW_, 44)) { toggleDemo(); return; }
    // 03/12/2026: tocco sulla riga diagnostica del microfono = cambia canale (auto/sin/des)
    if (!cwassist::demoActive() && cwassist::source() == cwassist::SRC_MIC && y >= aStatY_ - 12 && y <= aStatY_ + (narrow_ ? 70 : 28) && x < 1100) {
      cwassist::cycleMicChannelMode();
      { DecLock lk(decMux_); decoder_.begin(8000.0f, 600.0f, charWpm_); }   // ripartenza pulita della stima di velocita'
      return;
    }
    int y2 = aRow2Y_;   // v2.29
    if (hit(x, y, aSensMinusX_, y2, 50, 40)) { adjSens(-1); return; }
    if (hit(x, y, aSensPlusX_ + 70, y2, 50, 40)) { adjSens(1); return; }
    if (hit(x, y, aClearX_, y2, 140, 40)) {
      assistText_ = ""; assistAttr_ = ""; cwSmart_.reset();   // v2.1x: azzera anche contesto/evidenza
      // v2.08-RTOSexp23: oltre al testo, azzera anche la stima di velocita'/pause imparata dal
      // decoder (dit/letterGap/wordGap) - segnalato dall'utente: via microfono decodifica quasi
      // solo "E" a qualunque Sensibilita'. Se un tratto lungo viene spezzato da un buco/eco nel
      // segnale acustico, i pezzi (piu' corti del vero punto/linea) possono trascinare la stima
      // di velocita' verso l'alto; una volta "sporca" restava cosi' per tutta la sessione (il
      // decoder non si re-inizializzava mai dopo la primissima volta). "Pulisci testo" ora da'
      // anche un ripartenza pulita della velocita' senza dover spegnere/riaccendere il microfono.
      { DecLock lk(decMux_); decoder_.begin(8000.0f, 600.0f, charWpm_); }
      return;
    }

    // ---- v2.1x: scheda TX (sotto il testo decodificato) - vedi drawTxSection()
    if (hit(x, y, aArmX_, aTxY_, aArmW_, aArmH_)) {
      if (cwTx_.armed()) cwTx_.arm(false);
      else cwTx_.arm(true);
      return;
    }
    if (hit(x, y, aWpmMinusX_, aTxY_, 50, aArmH_)) { cwTx_.setWpm(cwTx_.wpm() - 1); cfg_.cwaTxWpm = cwTx_.wpm(); saveToCfg(); return; }
    if (hit(x, y, aWpmPlusX_, aTxY_, 50, aArmH_)) { cwTx_.setWpm(cwTx_.wpm() + 1); cfg_.cwaTxWpm = cwTx_.wpm(); saveToCfg(); return; }
    if (hit(x, y, aDxEditX_, aDxY_, aDxEditW_, aArmH_)) {
      if (!dxEditing_) {
        closeOtherEditors(EditField::Dx);
        dxEditing_ = true; dxBuf_ = cwSmart_.dxCall(); TextInput::setTextEntryMode(true);
      }
      return;
    }
    // v2.1x (02/12/2026): richiesta esplicita dell'utente - "avendo piu'
    // spazio che sul cardputer vorrei che a schermo comparissero sia la
    // macro proposta che un testo alternativo e/o un tasto libero da
    // digitare". Prima un tocco su una macro la rendeva "attiva" al posto
    // della proposta (le due si escludevano a vicenda); ora restano SEMPRE
    // visibili insieme in due riquadri distinti (vedi drawTxSection()):
    // "Proposta" (sempre la macro scelta dal contesto del QSO) e
    // "Alternativa" (quella scelta a mano qui sotto, indipendente), ciascuna
    // col proprio pulsante Invia - niente piu' doppio tocco per inviare.
    if (hit(x, y, aPropInviaX_, aPropY_ + 6, aPropInviaW_, 32)) { sendMacroN(cwSmart_.proposedMacro()); return; }
    if (hit(x, y, aAltInviaX_, aAltY_ + 6, aAltInviaW_, 32)) { sendMacroN(altMacro_); return; }
    for (int i = 0; i < 5; i++) {
      int cx = chipX(i);   // v2.29
      if (hit(x, y, cx, chipY(i), aChipW_, aChipH_)) { altMacro_ = i + 1; return; }
    }
    if (hit(x, y, aFreeX_, aFreeY_, aFreeW_, aFreeH_)) {
      if (!txFreeEditing_) {
        closeOtherEditors(EditField::FreeText);
        txFreeEditing_ = true; TextInput::setTextEntryMode(true);
      }
      return;
    }
    if (hit(x, y, aFreeSendX_, aFreeBtnY_, aFreeSendW_, aFreeH_)) { sendFreeText(); return; }
    if (hit(x, y, aFreeClearX_, aFreeBtnY_, aFreeClearW_, aFreeH_)) { txFreeBuf_ = ""; return; }
  }

  // v2.1x: un solo campo di testo in editing alla volta tra quelli della
  // scheda Assist (dx/testo libero) - stesso principio gia' usato per
  // editing_/customEditing_ nella Trainer ("un editing alla volta").
  enum class EditField { None, Dx, FreeText };
  void closeOtherEditors(EditField keep) {
    if (keep != EditField::Dx && dxEditing_) { dxEditing_ = false; TextInput::setTextEntryMode(false); }
    if (keep != EditField::FreeText && txFreeEditing_) { txFreeEditing_ = false; TextInput::setTextEntryMode(false); }
  }

  // Invia la macro n (se armata e costruibile) e aggiorna il contesto QSO.
  void sendMacroN(int n) {
    if (!cwTx_.armed()) { return; }   // il bottone "Arma TX" mostra gia' il perche' non si puo'
    String txt; const char *err = "";
    if (!cwSmart_.buildMacro(n, txt, &err)) return;
    cwTx_.submit(txt);
    cwSmart_.onSent(n, txt);
  }
  void sendFreeText() {
    if (!cwTx_.armed() || !txFreeBuf_.length()) return;
    String sanitized = CwTxEngine::sanitize(txFreeBuf_);
    cwTx_.submit(txFreeBuf_);
    cwSmart_.onSent(0, sanitized);
    txFreeBuf_ = "";
  }

  // v2.1x: scheda TX (paddle) - interruttore Libero/Esercizio, Riascolta/
  // Nuovo bersaglio/Valuta (solo in Esercizio) e Cancella; il keyer vero e
  // proprio gira sul task "cwkey" (v2.40, vedi keyerTaskLoop()), non dal tocco.
  void onTouchTx(int x, int y) {
    // v2.40: velocita' keyer (5..40 WPM) e tono (300..1200 Hz, passi da 50)
    if (hit(x, y, txSpdX_, txStepY_, txStepBtnW_, txStepH_)) { keyWpm_ = constrain(keyWpm_ - 1, 5, 40); saveToCfg(); return; }
    if (hit(x, y, txSpdX_ + txStepBtnW_ + txStepValW_, txStepY_, txStepBtnW_, txStepH_)) { keyWpm_ = constrain(keyWpm_ + 1, 5, 40); saveToCfg(); return; }
    if (hit(x, y, txToneX_, txStepY_, txStepBtnW_, txStepH_)) { toneHz_ = constrain(toneHz_ - 50, 300, 1200); saveToCfg(); previewTone(); return; }
    if (hit(x, y, txToneX_ + txStepBtnW_ + txStepValW_, txStepY_, txStepBtnW_, txStepH_)) { toneHz_ = constrain(toneHz_ + 50, 300, 1200); saveToCfg(); previewTone(); return; }
    if (hit(x, y, txModeFreeX_, txModeFreeY_, txModeW_, txModeH_))   { switchTxMode(TxMode::Free); return; }
    if (hit(x, y, txModeEchoX_, txModeEchoY_, txModeW_, txModeH_))   { switchTxMode(TxMode::Echo); return; }
    if (hit(x, y, txModePhraseX_, txModePhraseY_, txModeW_, txModeH_)) { switchTxMode(TxMode::Phrase); return; }
    if (hit(x, y, txModeQsoX_, txModeQsoY_, txModeW_, txModeH_))    { switchTxMode(TxMode::Qso); return; }
    if (txMode_ != TxMode::Free) {
      if (txMode_ != TxMode::Phrase && hit(x, y, txListenX_, txListenY_, txListenW_, txListenH_)) { playTxTarget(); return; }
      if (hit(x, y, txSkipX_, txListenY_, txSkipW_, txListenH_)) { startNewTxTarget(); return; }
      if (txWaitingSend_ && hit(x, y, txEvalX_, txOnAirY_, txEvalW_, txOnAirH_)) { evaluateTx(); return; }
    }
    if (hit(x, y, txClearX_, txOnAirY_, txClearW_, txOnAirH_)) { txBuf_ = ""; txCur_ = ""; return; }
  }

  // v2.1x: scheda Impostazioni - tutto cio' che prima stava nella Trainer
  // (vedi commento su onTouchTrainer()), piu' durata/auto-velocita'/keyer.
  void onTouchSettings(int x, int y) {
    if (hit(x, y, modeX_, modeRowY_, 240, 40)) { cycleMode(); saveToCfg(); return; }
    // categorie (solo Caratteri/Gruppi-5)
    if (mode_ == CwMode::Standard || mode_ == CwMode::Groups5) {
      const int *catX = catX_;   // v2.29
      for (int c = 0; c < 4; c++) {
        if (hit(x, y, catX[c], catY_[c], catChipW_, 40)) { catEnabled_[c] = !catEnabled_[c]; saveToCfg(); return; }
      }
    }
    // riga velocita': carattere (sx) e spaziatura/Farnsworth (dx)
    if (hit(x, y, wpmMinusX_, wpmY_, 50, 40)) { charWpm_ = constrain(charWpm_ - 1, 5, 40); if (effWpm_ > charWpm_) effWpm_ = charWpm_; saveToCfg(); return; }
    if (hit(x, y, wpmPlusX_, wpmY_, 50, 40)) { charWpm_ = constrain(charWpm_ + 1, 5, 40); saveToCfg(); return; }
    if (hit(x, y, effMinusX_, effY_, 50, 40)) { effWpm_ = constrain(effWpm_ - 1, 5, charWpm_); saveToCfg(); return; }
    if (hit(x, y, effPlusX_, effY_, 50, 40)) { effWpm_ = constrain(effWpm_ + 1, 5, charWpm_); saveToCfg(); return; }
    // riga volume (sx) e durata sessione (dx)
    if (hit(x, y, volMinusX_, volRowY_, 50, 40)) { volume_ = constrain(volume_ - 15, 20, 255); saveToCfg(); return; }
    if (hit(x, y, volPlusX_, volRowY_, 50, 40)) { volume_ = constrain(volume_ + 15, 20, 255); saveToCfg(); return; }
    if (hit(x, y, durMinusX_, durY_, 50, 40)) { durationSec_ = constrain(durationSec_ - 10, 30, 600); saveToCfg(); return; }
    if (hit(x, y, durPlusX_, durY_, 50, 40)) { durationSec_ = constrain(durationSec_ + 10, 30, 600); saveToCfg(); return; }
    // riga 2: auto-velocita' (sx), modo keyer (centro), inverti paddle (dx)
    if (hit(x, y, autoSpdX_, settRow2Y_, autoSpdW_, 40)) { autoSpeed_ = !autoSpeed_; saveToCfg(); return; }
    if (hit(x, y, keyModeX_, keyRowY_, keyModeW_, 40)) { keyMode_ = (keyMode_ + 1) % 3; saveToCfg(); return; }
    if (hit(x, y, keySwapX_, keyRowY_, keySwapW_, 40)) { keySwap_ = !keySwap_; saveToCfg(); return; }
    // v1.98: "Caratteri custom" - PORTATO dalla Cardputer, vedi commento in
    // testa al file. Mai per Koch (ha sempre il proprio set fisso).
    if (mode_ != CwMode::Koch) {
      if (hit(x, y, customToggleX_, customRowY_, customToggleW_, 40)) {
        useCustomChars_ = !useCustomChars_ && customChars_.length() > 0;   // come Cardputer: ON solo se la lista non e' vuota
        saveToCfg();
        return;
      }
      if (hit(x, y, customFieldX_, customFieldY_, customFieldW_, 40)) {
        if (!customEditing_) {
          if (editing_) { editing_ = false; TextInput::setTextEntryMode(false); }
          customEditing_ = true; customBuf_ = customChars_; TextInput::setTextEntryMode(true);
        }
        return;
      }
    }
    // v2.1x: "Dati per le macro CW" (Assist) - 7 campi compatti, stesso
    // meccanismo di editing di "Caratteri custom" sopra, generalizzato con
    // qsoEditField_ (vedi onKeyQso()/qsoFieldRef()).
    for (int f = 0; f < 7; f++) {
      int fx = qsoFieldX_[f];
      if (hit(x, y, fx, qsoFieldY_[f], qsoFieldW_, 40)) {
        if (qsoEditField_ != f) {
          closeOtherEditors(EditField::None);
          if (editing_) { editing_ = false; TextInput::setTextEntryMode(false); }
          if (customEditing_) { customEditing_ = false; TextInput::setTextEntryMode(false); }
          qsoEditField_ = f;
          String *ref = qsoFieldRef(f);
          qsoBuf_ = ref ? *ref : "";
          TextInput::setTextEntryMode(true);
        }
        return;
      }
    }
  }

  void onKey(const KeyEvent &ev) override {
    if (customEditing_) { onKeyCustom(ev); return; }   // v1.98
    if (dxEditing_) { onKeyDx(ev); return; }            // v2.1x
    if (txFreeEditing_) { onKeyFreeText(ev); return; }  // v2.1x
    if (qsoEditField_ >= 0) { onKeyQso(ev); return; }   // v2.1x
    if (!editing_) return;
    switch (ev.action) {
      case KeyAction::Enter: checkAnswer(); break;
      case KeyAction::Esc: editing_ = false; TextInput::setTextEntryMode(false); break;
      case KeyAction::Backspace:
        if (buf_.length() > 0) buf_.remove(buf_.length() - 1);
        break;
      case KeyAction::Char: buf_ += (char) toupper(ev.ch); break;
      default: break;
    }
  }

  // v1.98: editing del campo "Caratteri custom" - stesso schema di
  // handleCustomInput() sulla Cardputer (solo alfanumerici, max 20,
  // sempre maiuscolo, INVIO salva e attiva se non vuoto).
  void onKeyCustom(const KeyEvent &ev) {
    switch (ev.action) {
      case KeyAction::Enter:
        customChars_ = customBuf_;
        customEditing_ = false;
        TextInput::setTextEntryMode(false);
        useCustomChars_ = customChars_.length() > 0;
        saveToCfg();   // v2.04
        break;
      case KeyAction::Esc:
        customEditing_ = false;
        TextInput::setTextEntryMode(false);
        break;
      case KeyAction::Backspace:
        if (customBuf_.length() > 0) customBuf_.remove(customBuf_.length() - 1);
        break;
      case KeyAction::Char: {
        char c = (char) toupper(ev.ch);
        if (isalnum((unsigned char) c) && customBuf_.length() < 20) customBuf_ += c;
        break;
      }
      default: break;
    }
  }

  // v2.1x: editing "Correggi DX" - solo alfanumerici e '/', maiuscolo,
  // INVIO conferma la correzione manuale (vince per 3 minuti, vedi
  // cw_smart.h::reinforceDx tramite setDxCall()).
  void onKeyDx(const KeyEvent &ev) {
    switch (ev.action) {
      case KeyAction::Enter:
        cwSmart_.setDxCall(dxBuf_);
        dxEditing_ = false;
        TextInput::setTextEntryMode(false);
        break;
      case KeyAction::Esc:
        dxEditing_ = false;
        TextInput::setTextEntryMode(false);
        break;
      case KeyAction::Backspace:
        if (dxBuf_.length() > 0) dxBuf_.remove(dxBuf_.length() - 1);
        break;
      case KeyAction::Char: {
        char c = (char) toupper(ev.ch);
        if ((isalnum((unsigned char) c) || c == '/') && dxBuf_.length() < 15) dxBuf_ += c;
        break;
      }
      default: break;
    }
  }

  // v2.1x: editing del testo libero da trasmettere - qualunque carattere
  // ammesso dal CW (CwTxEngine::sanitize() scarta il resto all'invio), chiuso
  // dal tasto "Invia" (non da INVIO, per evitare invii accidentali mentre si
  // scrive - l'A164 fisica potrebbe comunque avere INVIO vicino ad altri
  // tasti; con la tastiera touch INVIO chiude solo l'editing, non trasmette).
  void onKeyFreeText(const KeyEvent &ev) {
    switch (ev.action) {
      case KeyAction::Enter:
      case KeyAction::Esc:
        txFreeEditing_ = false;
        TextInput::setTextEntryMode(false);
        break;
      case KeyAction::Backspace:
        if (txFreeBuf_.length() > 0) txFreeBuf_.remove(txFreeBuf_.length() - 1);
        break;
      case KeyAction::Char:
        if (txFreeBuf_.length() < 120) txFreeBuf_ += ev.ch;
        break;
      default: break;
    }
  }

  // v2.1x: editing dei campi "Dati per le macro CW" (scheda Impostazioni) -
  // qsoEditField_ indica quale campo (0 Nome,1 QTH,2 RIG,3 ANT,4 PWR,5 RST,
  // 6 rif. SOTA), vedi onTouchSettings()/drawSettings().
  void onKeyQso(const KeyEvent &ev) {
    switch (ev.action) {
      case KeyAction::Enter: {
        String *dst = qsoFieldRef(qsoEditField_);
        if (dst) *dst = qsoBuf_;
        saveQsoFieldToCfg(qsoEditField_);
        qsoEditField_ = -1;
        TextInput::setTextEntryMode(false);
        saveToCfg();
        break;
      }
      case KeyAction::Esc:
        qsoEditField_ = -1;
        TextInput::setTextEntryMode(false);
        break;
      case KeyAction::Backspace:
        if (qsoBuf_.length() > 0) qsoBuf_.remove(qsoBuf_.length() - 1);
        break;
      case KeyAction::Char: {
        char c = (char) toupper(ev.ch);
        if (qsoBuf_.length() < 24) qsoBuf_ += c;
        break;
      }
      default: break;
    }
  }
  String *qsoFieldRef(int f) {
    switch (f) {
      case 0: return &cwSmart_.name();
      case 1: return &cwSmart_.qth();
      case 2: return &cwSmart_.rig();
      case 3: return &cwSmart_.ant();
      case 4: return &cwSmart_.pwr();
      case 5: return &cwSmart_.rst();
      case 6: return &cwSmart_.sotaRef();
      default: return nullptr;
    }
  }
  void saveQsoFieldToCfg(int f) {
    switch (f) {
      case 0: cfg_.cwaName = cwSmart_.name(); break;
      case 1: cfg_.cwaQth = cwSmart_.qth(); break;
      case 2: cfg_.cwaRig = cwSmart_.rig(); break;
      case 3: cfg_.cwaAnt = cwSmart_.ant(); break;
      case 4: cfg_.cwaPwr = cwSmart_.pwr(); break;
      case 5: cfg_.cwaRst = cwSmart_.rst(); break;
      case 6: cfg_.cwaSotaRef = cwSmart_.sotaRef(); break;
      default: break;
    }
  }

private:
  OlrConfig &cfg_;          // v2.04
  bool cfgLoaded_ = false;  // v2.04: carica le impostazioni dal primo onEnter(), una volta sola
  int tab_ = 0;

  // ---- Trainer
  CwMode mode_ = CwMode::Koch;
  int kochLevel_ = 2; // numero di caratteri attivi nel set Koch
  int charWpm_ = 20;  // v1.97: velocita' dei caratteri (prima "wpm_")
  int effWpm_ = 10;   // v1.97: velocita' effettiva/Farnsworth (NUOVO)
  int volume_ = 200;  // v1.97: volume altoparlante, 20..255 (NUOVO)
  bool catEnabled_[4] = {true, true, false, false}; // Lettere, Numeri, Punteggiatura, Abbreviazioni
  // v1.98: "Caratteri custom" - PORTATO da customCharsString/useCustomChars
  // della Cardputer. Quando attivo (e non vuoto) sostituisce la selezione
  // casuale di Caratteri/Gruppi-5/Nominativi; mai per Koch.
  bool useCustomChars_ = false;
  String customChars_;        // max 20 caratteri alfanumerici, maiuscolo
  bool customEditing_ = false;
  String customBuf_;
  String sequence_;
  bool editing_ = false;
  String buf_;
  bool resultShown_ = false;
  bool lastCorrect_ = false;
  int streak_ = 0;
  // v2.1x: "esercizio continuo" (replica del loop PH_LISTEN/PH_INPUT della
  // Cardputer, vedi checkAnswer()) - invece del delay() bloccante della
  // Cardputer (che qui fermerebbe anche la lettura touch di tutto il resto
  // dell'interfaccia, cosa che questo fork RTOS cerca apposta di evitare),
  // si programma il prossimo giro con un timestamp controllato ad ogni
  // draw(): il feedback resta visibile per la stessa durata, ma senza
  // bloccare il loop().
  bool autoNextPending_ = false;
  unsigned long autoNextAtMs_ = 0;

  // v2.1x: sessione a tempo + auto-velocita' - PORTATO da durationSec/
  // sessionStartTime/autoSpeed/streakCorrect/wrongStreak/sessChar/sessEff
  // della Cardputer (startTraining()/submitAnswer(), vedi checkAnswer()):
  // sessChar_/sessEff_ sono la velocita' EFFETTIVA della sessione in corso
  // (parte uguale a charWpm_/effWpm_, sale/scende con l'auto-velocita' se
  // attiva), sessBaseChar_/sessBaseEff_ restano fissi alla velocita' di
  // partenza per calcolare lo scarto. streakCorrect_/wrongStreak_ sono
  // indipendenti da streak_ (quello serve solo al livello Koch, invariato).
  bool autoSpeed_ = false;
  int durationSec_ = 60;
  bool sessionActive_ = false;
  unsigned long sessionStartMs_ = 0;
  int sessCorrect_ = 0, sessWrong_ = 0;
  int sessBaseChar_ = 0, sessBaseEff_ = 0, sessChar_ = 0, sessEff_ = 0, sessPeak_ = 0;
  int streakCorrect_ = 0, wrongStreak_ = 0;

  // v2.1x: keyer CW per paddle esterno collegato alla Grove (G53=punto,
  // G54=linea) - PORTATO da readPad()/sendEl()/il ciclo iambic di
  // runTxSession() della Cardputer (OLR_Suite_v2.8.ino righe ~10682-10900),
  // vedi keyerTick()/sendTxElement(). Usato dalla scheda TX (tab_==2): un
  // oscillatore di pratica (sidetone) per allenarsi ad inviare CW col
  // proprio paddle - non invia nulla via CAT/radio (vedi nota in testa al
  // file sul perche' il TX "vero" non e' stato portato).
  static constexpr int keyDitPin_ = 53;   // Grove G53 - punto
  static constexpr int keyDahPin_ = 54;   // Grove G54 - linea
  bool keyPinsReady_ = false;
  uint8_t keyMode_ = 0;      // 0 iambic B, 1 iambic A, 2 tasto verticale
  bool keySwap_ = false;     // inverte punto/linea (mancini)
  // v2.40: tono e velocita' del keyer impostabili dalla scheda TX (richiesta
  // dell'utente). toneHz_ vale anche per l'ascolto del Trainer e dei
  // bersagli TX; keyWpm_ e' solo del paddle (separata dalla velocita'
  // d'ascolto charWpm_, come su un keyer vero).
  int toneHz_ = 600;
  int keyWpm_ = 18;
  bool keying_ = false;              // v2.1x: per l'indicatore "ON AIR" (letto dal frame successivo)
  String txCur_;                     // punti/linee della lettera in corso di invio
  String txBuf_;                     // testo decodificato di questa sessione TX

  // v2.1x: modalita' TX - PORTATO da runTxSession()/txMakeTarget()/
  // txRegister() della Cardputer (OLR_Suite_v2.8.ino righe ~10682-10940),
  // segnalato mancante dall'utente ("non vedo gli esercizi di tx con il
  // paddle"): prima la scheda TX era solo un oscillatore di pratica libero
  // (sempre, senza bersaglio ne' valutazione). v2.1x (01/12/2026, richiesta
  // esplicita): aggiunte TUTTE le modalita' della Cardputer (Libero, Eco
  // -nota/serie-, Frase da copiare e inviare, QSO simulato - vedi TxMode),
  // la simulazione QSO inclusa (prima deliberatamente omessa, l'utente l'ha
  // richiesta: "la piu' divertente"). Eco usa la STESSA generazione della
  // scheda Trainer (generateSequence() - rispetta mode_/categorie/caratteri
  // custom, un solo selettore di contenuto condiviso invece della pool
  // separata echoPool() della Cardputer). Confronto normalizzato
  // (maiuscolo/senza spazi, come txNorm()).
  TxMode txMode_ = TxMode::Free;
  String txTarget_;   // Echo/Frase: bersaglio; QSO: ultimo messaggio "ascoltato" dalla controparte
  String txExpect_;   // cosa si deve inviare in risposta (per Echo/Frase = txTarget_, per QSO diverso)
  String txQsoCall_;  // nominativo simulato della controparte (solo QSO)
  int txQsoStep_ = 0; // 0=chiamata CQ, 1=scambio rapporti, 2=saluti finali (solo QSO)
  bool txQsoJustCompleted_ = false;
  bool txWaitingSend_ = false;
  bool txSessionActive_ = false;
  unsigned long txSessionStartMs_ = 0;
  int txSessCorrect_ = 0, txSessWrong_ = 0;
  bool txResultShown_ = false;
  bool txLastCorrect_ = false;
  String txLastGot_;
  bool txAutoNextPending_ = false;
  unsigned long txAutoNextAtMs_ = 0;
  int txSessBaseChar_ = 0, txSessBaseEff_ = 0, txSessChar_ = 0, txSessEff_ = 0;
  int txStreakCorrect_ = 0, txWrongStreak_ = 0;

  // v2.1x: frasi per la modalita' "Frase" - PORTATO da txPhrases[] della
  // Cardputer, placeholder MYCALL sostituito col nominativo di
  // Impostazioni (cfg_.callsign), o "NOCALL" se non impostato.
  static constexpr const char *kTxPhrases[] = {
    "CQ CQ DE MYCALL MYCALL K",
    "UR RST 599 599",
    "QTH IS ROMA ROMA",
    "NAME HR IS OM OM",
    "RIG HR QRP 5W ANT WIRE",
    "TNX FER QSO 73 GL",
    "QSL VIA BURO PSE",
    "HW CPY? BK",
  };
  static constexpr int kTxPhraseCount = sizeof(kTxPhrases) / sizeof(kTxPhrases[0]);

  // ---- CW Assist
  Icom705Link *radio_;
  cwdec::Decoder decoder_;
  bool decoderInit_ = false;
  bool assistOn_ = false;
  // 03/12/2026: decodifica in un task FreeRTOS dedicato (decTaskBody()),
  // non piu' dentro draw(): sul Tab5 un giro di schermo puo' superare mezzo
  // secondo e l'audio in coda traboccava (pezzi persi -> testo senza senso,
  // verificato con la Demo). decMux_ protegge decoder_ tra task e UI.
  SemaphoreHandle_t decMux_ = nullptr;
  TaskHandle_t decTask_ = nullptr;
  volatile bool decRun_ = false;
  char decOut_[256];
  volatile uint32_t decOutW_ = 0, decOutR_ = 0;
  unsigned long lastPumpMs_ = 0, gapWinMs_ = 0;
  uint32_t gapMax_ = 0, gapMaxShown_ = 0;
  // 03/12/2026: allineamento al Cardputer (cwassist.h radioService()/
  // applyDecoderSettings()): pitch CW e modo letti dalla radio, ricerca del
  // tono scelta dall'utente ("vicino" diventa "auto" se la radio non e' in CW).
  int userToneMode_ = cwdec::Decoder::TONE_AUTO;   // v2.37: default Auto (richiesta dell'utente)
  unsigned long lastModePollMs_ = 0, lastPitchPollMs_ = 0, lastDiagMs_ = 0;
  uint32_t diagPktPrev_ = 0, diagPushPrev_ = 0;
  int diagPktRate_ = 0, diagSampleRate_ = 0;
  String assistText_;
  String assistAttr_;   // v2.1x: attributo per carattere, parallelo ad assistText_ (vedi cw_smart.h)
  static constexpr int ASSIST_TEXT_MAX = 600; // tiene solo la coda piu' recente

  // v2.1x: evidenza nominativi + macro di risposta (comprese le macro
  // intelligenti), motore CI-V vero per trasmettere - richiesta esplicita
  // dell'utente ("implementiamo... la decodifica con evidenza dei
  // nominativi, e tutto il sistema di macro di risposta, comprese le macro
  // intelligenti" + "voglio trasmettere dal tab5 tramite macro... o tramite
  // immissione da tastiera"). Il paddle Grove (scheda "TX (paddle)") resta
  // solo per allenarsi, confermato dall'utente il 02/12/2026.
  CwSmart cwSmart_;
  CwTxEngine cwTx_;
  bool cwSmartLoaded_ = false;
  unsigned long lastRxCharMs_ = 0;
  bool dxEditing_ = false;
  String dxBuf_;
  bool txFreeEditing_ = false;
  String txFreeBuf_;
  int qsoEditField_ = -1;   // 0 Nome,1 QTH,2 RIG,3 ANT,4 PWR,5 RST,6 rif.SOTA - vedi onKeyQso()
  int altMacro_ = 0;        // v2.1x: macro "Alternativa" scelta a mano (0 = nessuna), indipendente dalla proposta
  String qsoBuf_;

  static constexpr int aRowY_ = 110;
  // v1.90: bottoni allargati/riposizionati - col font reale "Sorgente: 705
  // (WiFi)" usciva dal suo bottone da 180 px finendo sopra "Tono", e il
  // bottone "Pulisci testo" (x=440) stava sopra la riga WPM/Tono (da x=260).
  static constexpr int aStartX_ = 20, aSrcX_ = 200;
  static constexpr int aSrcW_ = 240, aToneW_ = 200;
  int aToneX_ = 460, aToneY_ = 110;
  static constexpr int aDemoW_ = 140;
  int aDemoX_ = 680, aDemoY_ = 110;   // 03/12/2026: pulsante Demo
  // v2.12: l'etichetta "Sensibilita'" e' stata spostata dalla riga sopra
  // (dove si sovrapponeva al tasto Avvia di riga 1) alla riga 2 stessa,
  // a sinistra dei tasti -/+: c'e' spazio orizzontale a sufficienza su
  // schermo Tab5. Tutto il resto della riga 2 e' stato spostato a destra
  // della stessa quantita' per fargli posto (vedi drawAssist()).
  static constexpr int aSensLabelX_ = 20;
  static constexpr int aSensMinusX_ = 150, aSensPlusX_ = 220, aClearX_ = 360;
  int aInfoX_ = 520, aInfoY_ = 176, aRow2Y_ = 166, aStatY_ = 222, aTextY_ = 260;   // v2.29

  // v2.1x: scheda TX della scheda Assist (sotto il testo decodificato) -
  // arma/disarma, nominativo DX voltato, 5 macro (quella proposta/attiva
  // evidenziata), testo libero.
  // v2.08-RTOSexp22 (02/12/2026): l'utente segnala che col canvas reale
  // (altezza pannello = 720 - TOPBAR_H(56) = 664 px, vedi OLR_Suite_Tab5_RTOS.ino)
  // il fondo della scheda TX usciva dallo schermo - aFreeY_(648)+aFreeH_(44)=692,
  // e con la riga "In trasmissione..." sotto arrivava a 696: 32 px oltre i 664
  // disponibili, pure senza quella riga gia' 28 px oltre. Richiesto esplicitamente
  // di recuperare spazio riducendo l'area del testo decodificato (sotto, maxLines
  // passato da 4 a 2 in drawAssist()) e qui tutte le Y della scheda TX spostate
  // in alto di 50 px: il nuovo fondo (aFreeY_+aFreeH_+4 = 646) resta sotto i 664
  // con un margine di 18 px.
  int aTxY_ = 420;
  static constexpr int aArmX_ = 20, aArmW_ = 170, aArmH_ = 44;
  static constexpr int aWpmMinusX_ = 210, aWpmPlusX_ = 330;
  static constexpr int aDxW_ = 260, aDxEditW_ = 150;
  int aDxX_ = 420, aDxEditX_ = 690, aDxY_ = 420;
  // v2.1x (02/12/2026): "Proposta" (sempre la macro dal contesto del QSO) e
  // "Alternativa" (scelta a mano dai 5 chip sotto) fianco a fianco, sempre
  // visibili insieme - richiesta esplicita dell'utente, vedi onTouchAssist().
  static constexpr int aPropH_ = 70, aPropX_ = 20, aPropInviaW_ = 100, aAltInviaW_ = 100;
  int aPropY_ = 474, aPropW_ = 500;
  int aPropInviaX_ = 404;   // dentro il riquadro Proposta, in alto a destra
  int aAltX_ = 540, aAltY_ = 474, aAltW_ = 500;
  int aAltInviaX_ = 924;     // dentro il riquadro Alternativa (aAltX_+404)
  static constexpr int aChipH_ = 36, aChipGap_ = 10, aChipX0_ = 20;
  int aChipY_ = 552, aChipW_ = 190, aChipPerRow_ = 5;
  int chipX(int i) const { return aChipX0_ + (i % aChipPerRow_) * (aChipW_ + aChipGap_); }
  int chipY(int i) const { return aChipY_ + (i / aChipPerRow_) * (aChipH_ + 10); }
  static constexpr int aFreeX_ = 20, aFreeH_ = 44, aFreeSendW_ = 150, aFreeClearW_ = 150;
  int aFreeY_ = 598, aFreeW_ = 400, aFreeBtnY_ = 598;
  int aFreeSendX_ = 440;
  int aFreeClearX_ = 610;

  // v2.29: layout di tutte le schede. A schermo intero (>= 1000 px) i valori storici; sotto
  // (doppio pannello, ~574 px utili) le righe troppo larghe vanno a capo: in quel caso il
  // pannello e' piu' alto dello schermo e scorre (vedi contentHeight()).
  bool narrow_ = false;
  void layoutAll(int w) {
    narrow_ = w < 1000;
    int R = w - 20;   // bordo destro utile
    if (!narrow_) {
      checkX_ = 440; checkW_ = 160; answerW_ = 400;
      aToneX_ = 460; aToneY_ = aRowY_; aDemoX_ = 680; aDemoY_ = aRowY_;
      aRow2Y_ = aRowY_ + 56; aInfoX_ = 520; aInfoY_ = aRow2Y_ + 10; aStatY_ = aRowY_ + 112; aTextY_ = aRowY_ + 150;
      aTxY_ = 420; aDxX_ = 420; aDxEditX_ = 690; aDxY_ = aTxY_;
      aPropY_ = 474; aPropW_ = 500; aPropInviaX_ = 404; aAltX_ = 540; aAltY_ = 474; aAltW_ = 500; aAltInviaX_ = 924;
      aChipY_ = 552; aChipW_ = 190; aChipPerRow_ = 5;
      aFreeY_ = 598; aFreeW_ = 400; aFreeBtnY_ = 598; aFreeSendX_ = 440; aFreeClearX_ = 610;
      txModeW_ = 190; txModeFreeX_ = 20; txModeEchoX_ = 224; txModePhraseX_ = 428; txModeQsoX_ = 632;
      txModeFreeY_ = txModeEchoY_ = txModePhraseY_ = txModeQsoY_ = txModeY_;
      txListenY_ = 204; txStatusY_ = 268; txOnAirY_ = 360; txOnAirW_ = 200; txEvalX_ = 240; txEvalW_ = 180; txClearX_ = 440; txClearW_ = 180; txTextY_ = 460;
      // v2.40: Velocita'/Tono sulla riga di Riascolta, a destra di "Nuovo bersaglio" (finisce a 480)
      txStepY_ = txListenY_; txSpdX_ = 500; txToneX_ = txSpdX_ + 2 * txStepBtnW_ + txStepValW_ + 16;   // finisce a 952
      catChipW_ = 190; for (int c = 0; c < 4; c++) { catX_[c] = 20 + c * 210; catY_[c] = catRowY_; }
      wpmY_ = 260; effMinusX_ = 400; effPlusX_ = 560; effY_ = wpmY_;
      volRowY_ = 370; durMinusX_ = 400; durPlusX_ = 560; durY_ = volRowY_;
      settRow2Y_ = 420; keyModeX_ = 320; keyModeW_ = 260; keyRowY_ = settRow2Y_; keySwapX_ = 620; keySwapW_ = 220;
      customRowY_ = 530; customFieldX_ = 260; customFieldW_ = 420; customFieldY_ = customRowY_;
      qsoRowY_ = 610; qsoFieldW_ = 130; for (int f = 0; f < 7; f++) { qsoFieldX_[f] = 20 + f * 140; qsoFieldY_[f] = qsoRowY_; }
      return;
    }
    // ---- Trainer: risposta piu' corta, Verifica al bordo destro
    checkW_ = 150; checkX_ = R - checkW_; answerW_ = checkX_ - 20 - 16;
    // ---- Assist
    aToneX_ = 20; aToneY_ = aRowY_ + 52; aDemoX_ = 20 + aToneW_ + 10; aDemoY_ = aToneY_;
    aRow2Y_ = aToneY_ + 56; aInfoX_ = 20; aInfoY_ = aRow2Y_ + 52; aStatY_ = aInfoY_ + 30; aTextY_ = aStatY_ + 76;
    aTxY_ = aTextY_ + 88; aDxY_ = aTxY_ + 56; aDxX_ = 20; aDxEditX_ = R - aDxEditW_;
    aPropW_ = R - aPropX_; aPropY_ = aDxY_ + 56; aPropInviaX_ = aPropX_ + aPropW_ - aPropInviaW_ - 6;
    aAltX_ = aPropX_; aAltW_ = aPropW_; aAltY_ = aPropY_ + aPropH_ + 8; aAltInviaX_ = aAltX_ + aAltW_ - aAltInviaW_ - 6;
    aChipPerRow_ = 3; aChipW_ = (R - aChipX0_ - 2 * aChipGap_) / 3; aChipY_ = aAltY_ + aPropH_ + 10;
    aFreeY_ = aChipY_ + 2 * (aChipH_ + 10); aFreeW_ = R - aFreeX_; aFreeBtnY_ = aFreeY_ + aFreeH_ + 8;
    aFreeSendX_ = aFreeX_; aFreeClearX_ = aFreeX_ + aFreeSendW_ + 16;
    // ---- TX: modalita' 2 per riga, ON AIR/Valuta/Cancella divisi in tre
    txModeW_ = (R - 20 - txModeGap_) / 2;
    txModeFreeX_ = 20; txModeEchoX_ = 20 + txModeW_ + txModeGap_; txModePhraseX_ = 20; txModeQsoX_ = txModeEchoX_;
    txModeFreeY_ = txModeEchoY_ = txModeY_; txModePhraseY_ = txModeQsoY_ = txModeY_ + txModeH_ + 10;
    txListenY_ = txModePhraseY_ + txModeH_ + 16;
    txStepY_ = txListenY_ + txListenH_ + 14; txSpdX_ = 20; txToneX_ = txSpdX_ + 2 * txStepBtnW_ + txStepValW_ + 16;   // v2.40
    txStatusY_ = txStepY_ + txStepH_ + 20; txOnAirY_ = txStatusY_ + 92;
    txOnAirW_ = (R - 20 - 20) / 3; txEvalW_ = txClearW_ = txOnAirW_;
    txEvalX_ = 20 + txOnAirW_ + 10; txClearX_ = txEvalX_ + txOnAirW_ + 10; txTextY_ = txOnAirY_ + txOnAirH_ + 40;
    // ---- Impostazioni: categorie 2 per riga, ogni coppia -/+ su una riga propria
    catChipW_ = (R - 20 - 10) / 2;
    for (int c = 0; c < 4; c++) { catX_[c] = 20 + (c % 2) * (catChipW_ + 10); catY_[c] = catRowY_ + (c / 2) * 50; }
    wpmY_ = catRowY_ + 50 + 80; effMinusX_ = 20; effPlusX_ = 180; effY_ = wpmY_ + 80;
    volRowY_ = effY_ + 80; durMinusX_ = 20; durPlusX_ = 180; durY_ = volRowY_ + 80;
    settRow2Y_ = durY_ + 80; keyRowY_ = settRow2Y_ + 80; keyModeX_ = 20; keyModeW_ = 260; keySwapX_ = 290; keySwapW_ = R - keySwapX_;
    customRowY_ = keyRowY_ + 80; customFieldX_ = 20; customFieldW_ = R - 20; customFieldY_ = customRowY_ + 50;
    qsoRowY_ = customFieldY_ + 80; qsoFieldW_ = (R - 20 - 3 * 10) / 4;
    for (int f = 0; f < 7; f++) { qsoFieldX_[f] = 20 + (f % 4) * (qsoFieldW_ + 10); qsoFieldY_[f] = qsoRowY_ + (f / 4) * 50; }
  }

  // Altezza del contenuto: a schermo intero quella di sempre, stretta dipende dalla scheda.
  int contentHeight(int w, int h) override {
    if (w >= 1000) return h;
    layoutAll(w);
    int need = h;
    switch (tab_) {
      case 1: need = aFreeBtnY_ + aFreeH_ + 40; break;
      case 2: need = txTextY_ + 10 * 26 + 20; break;
      case 3: need = qsoFieldY_[6] + 40 + 24; break;
      default: break;
    }
    return need > h ? need : h;
  }

  // Ordine classico del metodo Koch (si aggiunge un carattere alla volta)
  static constexpr const char *kKochOrder = "KMRSUAPTLOWI.NJEF0YV,G5/Q9ZH38B?427C1D6X";

  // v1.97: elenco caratteri/gruppi per le modalita' Caratteri/Gruppi-5,
  // stesso elenco di trainingItems[] della Cardputer v2.8 (senza i campi
  // non usati qui). isWord=true per le abbreviazioni (escluse dai Gruppi-5,
  // come !trainingItems[i].isWord sulla Cardputer).
  struct CwItem { const char *text; bool isWord; uint8_t cat; };
  static constexpr CwItem kItems[] = {
    {"A", false, 0}, {"B", false, 0}, {"C", false, 0}, {"D", false, 0}, {"E", false, 0},
    {"F", false, 0}, {"G", false, 0}, {"H", false, 0}, {"I", false, 0}, {"J", false, 0},
    {"K", false, 0}, {"L", false, 0}, {"M", false, 0}, {"N", false, 0}, {"O", false, 0},
    {"P", false, 0}, {"Q", false, 0}, {"R", false, 0}, {"S", false, 0}, {"T", false, 0},
    {"U", false, 0}, {"V", false, 0}, {"W", false, 0}, {"X", false, 0}, {"Y", false, 0}, {"Z", false, 0},
    {"0", false, 1}, {"1", false, 1}, {"2", false, 1}, {"3", false, 1}, {"4", false, 1},
    {"5", false, 1}, {"6", false, 1}, {"7", false, 1}, {"8", false, 1}, {"9", false, 1},
    {".", false, 2}, {"?", false, 2},
    {"GM", true, 3}, {"GA", true, 3}, {"TU", true, 3}, {"DE", true, 3}, {"QSO", true, 3}, {"QRP", true, 3},
  };
  static constexpr int kItemCount = sizeof(kItems) / sizeof(kItems[0]);

  // v1.97: prefissi nominativi (lista piatta, senza i pesi per continente
  // di pickCallPrefix() sulla Cardputer - non essenziali per l'ascolto)
  static constexpr const char *kCallPrefixes[] = {
    "IU", "IK", "IZ", "DL", "F", "EA", "G", "ON", "OH", "K", "W", "VK", "JA", "PY", "ZS"
  };
  static constexpr int kCallPrefixCount = sizeof(kCallPrefixes) / sizeof(kCallPrefixes[0]);

  static constexpr int tabY_ = 60, tabH_ = 40;
  // v2.29: le 4 schede si dividono la larghezza vera del pannello (tetto 220 px come prima) -
  // in doppio pannello (~600 px) la quarta (Impostazioni) finiva fuori e "TX (paddle)" tagliata.
  int lastW_ = 1200;
  int tabW_ = 220;
  int tabTrainerX_ = 20, tabAssistX_ = 250, tabTxX_ = 480, tabSettingsX_ = 710;
  void layoutTabs(int w) {
    lastW_ = w;
    tabW_ = (w - 40 - 3 * 10) / 4; if (tabW_ > 220) tabW_ = 220;
    tabTrainerX_ = 20; tabAssistX_ = 20 + (tabW_ + 10); tabTxX_ = 20 + 2 * (tabW_ + 10); tabSettingsX_ = 20 + 3 * (tabW_ + 10);
  }

  // ---- Trainer: solo il percorso di allenamento (v2.1x) ----
  // v2.1x: righe piu' distanziate (richiesta esplicita dell'utente, "diamo
  // piu' spazio tra le righe") - listenY_/answerY_=checkY_/resultY_ spostate
  // piu' in basso rispetto a prima (140/240/240/320), stesso ordine e stessa
  // logica, solo piu' margine libero tra un blocco e il successivo.
  static constexpr int listenX_ = 20, listenY_ = 170, btnW_ = 160, btnH_ = 48;
  static constexpr int answerX_ = 20, answerY_ = 280;
  static constexpr int checkY_ = 280;
  int checkX_ = 440, checkW_ = 160, answerW_ = 400;   // v2.29: calcolati in layoutAll()
  static constexpr int resultY_ = 380;

  // ---- Impostazioni (v2.1x: tutto cio' che prima stava nella Trainer, piu'
  // durata/auto-velocita'/keyer - spostato qui apposta per lasciare la
  // Trainer snella, richiesta esplicita dell'utente). Ogni etichetta usa un
  // offset "-28" e ogni riga ha almeno 12px di margine libero da quella
  // sopra, stessa disciplina della correzione overlap precedente.
  // v2.12: +30px su tutte le righe della scheda Impostazioni - l'etichetta
  // "Modo esercizio" (disegnata a modeRowY_-28) cadeva a y=82, dentro la
  // barra delle schede (tabY_=60/tabH_=40 -> fino a y=100), sovrapponendosi
  // al testo del tab "Trainer". Spostando l'intera colonna in blocco si
  // mantiene invariata la spaziatura fra le righe sottostanti.
  static constexpr int modeRowY_ = 140;
  static constexpr int modeX_ = 20;
  // v2.29: da qui in giu' posizioni non piu' costanti ma calcolate in layoutAll(): a schermo
  // intero restano i valori storici, sotto i 1000 px (doppio pannello) le righe troppo
  // larghe vanno a capo e il pannello scorre (contentHeight()).
  static constexpr int catRowY_ = 210;   // v2.12: +30, vedi nota su modeRowY_
  int catChipW_ = 190;
  int catX_[4] = {20, 230, 440, 650}, catY_[4] = {210, 210, 210, 210};
  int wpmY_ = 260;
  static constexpr int wpmMinusX_ = 20, wpmPlusX_ = 180;          // vel. carattere
  int effMinusX_ = 400, effPlusX_ = 560, effY_ = 260;              // v1.97: spaziatura
  int volRowY_ = 370;   // v2.12: +30, vedi nota su modeRowY_
  static constexpr int volMinusX_ = 20, volPlusX_ = 180;           // volume
  int durMinusX_ = 400, durPlusX_ = 560, durY_ = 370;              // v2.1x: durata sessione (s)
  int settRow2Y_ = 420;
  static constexpr int autoSpdX_ = 20, autoSpdW_ = 260;            // v2.1x: auto-velocita' ON/OFF
  int keyModeX_ = 320, keyModeW_ = 260, keyRowY_ = 420;            // v2.1x: modo keyer paddle (ciclico)
  int keySwapX_ = 620, keySwapW_ = 220;                            // v2.1x: inverti paddle
  // v1.98: riga "Caratteri custom" - mai per Koch.
  int customRowY_ = 530;   // v2.12: +30, vedi nota su modeRowY_
  static constexpr int customToggleX_ = 20, customToggleW_ = 220;
  int customFieldX_ = 260, customFieldW_ = 420, customFieldY_ = 530;

  // v2.1x: "Dati per le macro CW" (Nome/QTH/RIG/ANT/PWR/RST/rif. SOTA) -
  // 7 campi compatti in una riga sola, sotto "Caratteri custom".
  int qsoRowY_ = 610;   // v2.12: +30, vedi nota su modeRowY_ (ultima riga: 610+40=650, entro i ~664px disponibili)
  int qsoFieldW_ = 130;
  int qsoFieldX_[7] = {20, 160, 300, 440, 580, 720, 860};
  int qsoFieldY_[7] = {610, 610, 610, 610, 610, 610, 610};
  static constexpr const char *qsoFieldLabel_[7] = {"Nome", "QTH", "RIG", "ANT", "PWR", "RST", "Rif. SOTA"};

  // ---- TX (paddle) - v2.1x: 4 modalita' (richiesta esplicita dell'utente,
  // 01/12/2026: "Libera / il tab5 manda una nota o una serie / il tab5
  // propone una frase da inviare / QSO simulato" - PORTATO per intero da
  // txMode 0..5 di runTxSession() della Cardputer, qui ridotto a 4 voci
  // perche' Eco lettere/gruppi/nominativi condividono gia' lo stesso
  // generateSequence() della scheda Trainer, vedi TxMode sotto). Righe,
  // ben distanziate su richiesta esplicita: 1) selettore modalita' (4
  // bottoni) 2) Riascolta/Nuovo bersaglio (se non Libero) 3) stato (tempo/
  // OK/ER/WPM o bersaglio/"tocca a te") 4) indicatore ON AIR + (solo se in
  // attesa d'invio) Valuta + Cancella. Sotto: testo decodificato.
  static constexpr int txModeY_ = 140, txModeH_ = 48, txModeGap_ = 14;
  int txModeW_ = 190;
  int txModeFreeX_ = 20, txModeEchoX_ = 224, txModePhraseX_ = 428, txModeQsoX_ = 632;
  int txModeFreeY_ = 140, txModeEchoY_ = 140, txModePhraseY_ = 140, txModeQsoY_ = 140;
  int txListenY_ = 204; static constexpr int txListenH_ = 44;
  static constexpr int txListenX_ = 20, txListenW_ = 220;      // "Riascolta", nascosto in modo Frase
  static constexpr int txSkipX_ = 260, txSkipW_ = 220;         // "Nuovo bersaglio"/"Nuova frase"/"Salta passo"
  int txStatusY_ = 268;
  static constexpr int txOnAirX_ = 20, txOnAirH_ = 60;
  int txOnAirY_ = 360, txOnAirW_ = 200;
  int txEvalX_ = 240, txEvalW_ = 180;                          // "Valuta", solo se in attesa d'invio
  int txClearX_ = 440, txClearW_ = 180;
  int txTextY_ = 460;
  // v2.40: regolazioni velocita' keyer / tono nella scheda TX: [-] valore [+]
  static constexpr int txStepBtnW_ = 44, txStepValW_ = 130, txStepH_ = 44;
  int txStepY_ = 204;
  int txSpdX_ = 500, txToneX_ = 760;   // inizio di ciascun gruppo (bottone "-")

  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
  }

  void drawTab(M5Canvas &canvas, int idx, const char *label, int x) {
    bool sel = (tab_ == idx);
    canvas.fillRoundRect(x, tabY_, tabW_, tabH_, 8, sel ? Theme::COL_ACCENT_DIM : Theme::COL_SIDEBAR_BG);
    KeyNav::add(x, tabY_, tabW_, tabH_);   // v2.28
    canvas.setTextColor(sel ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    Theme::drawFit(canvas, label, x + 12, tabY_ + 10, tabW_ - 20);   // v2.29
  }

  const char *modeLabel() const {
    switch (mode_) {
      case CwMode::Standard:  return T("Modo: Caratteri", "Mode: Characters");
      case CwMode::Groups5:   return T("Modo: Gruppi-5", "Mode: 5-groups");
      case CwMode::Callsigns: return T("Modo: Nominativi", "Mode: Callsigns");
      case CwMode::Koch:
      default:                return T("Modo: Koch", "Mode: Koch");
    }
  }

  void cycleMode() {
    switch (mode_) {
      case CwMode::Standard:  mode_ = CwMode::Groups5;   break;
      case CwMode::Groups5:   mode_ = CwMode::Callsigns; break;
      case CwMode::Callsigns: mode_ = CwMode::Koch;      break;
      case CwMode::Koch:
      default:                mode_ = CwMode::Standard;  break;
    }
    resultShown_ = false;
  }

  // v2.1x: semplificata al solo percorso di allenamento (Ascolta/risposta/
  // Verifica/risultato) - velocita'/volume/modo/categorie/custom/durata/
  // auto-velocita'/keyer sono ora nella scheda "Impostazioni"
  // (drawSettings()), su richiesta esplicita dell'utente per non far
  // tornare affollata questa schermata.
  void drawTrainer(M5Canvas &canvas) {
    // v2.1x: controllato ad ogni frame mentre la scheda Trainer e' a schermo -
    // vedi checkAnswer()/autoNextPending_. Appena scade la pausa di feedback,
    // parte da sola la prossima sequenza (esercizio continuo).
    if (autoNextPending_ && (long) (millis() - autoNextAtMs_) >= 0) {
      playSequence();
    }
    // v2.1x: fine sessione a tempo (durationSec_, PORTATO da runTraining()
    // della Cardputer: "if (millis()-sessionStartTime >= durationSec*1000)").
    if (sessionActive_ && millis() - sessionStartMs_ >= (unsigned long) durationSec_ * 1000UL) {
      sessionActive_ = false;
      autoNextPending_ = false;
      if (editing_) { editing_ = false; TextInput::setTextEntryMode(false); }
      resultShown_ = false;
    }

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    String info = String(modeLabel());
    if (mode_ == CwMode::Koch)
      info += T("  -  livello: ", "  -  level: ") + String(kochLevel_) + T(" caratteri (", " characters (") + String(kKochOrder).substring(0, kochLevel_) + ")";
    else if (useCustomChars_ && customChars_.length() > 0)
      info += T("  -  custom attivo: ", "  -  custom active: ") + customChars_;   // v1.98
    canvas.drawString(info, 20, 112);   // v2.12: +12px, era troppo aderente al bordo inferiore delle schede (tabY_+tabH_=100)

    // v2.1x: seconda riga - stato sessione (durata/OK/ER/velocita'), PORTATO
    // da drawTrainHeader() della Cardputer ("%d/%dWPM ... T:%lds OK:%d ER:%d").
    String info2;
    if (sessionActive_) {
      long remain = (long) durationSec_ - (long) ((millis() - sessionStartMs_) / 1000);
      if (remain < 0) remain = 0;
      info2 = String(remain) + T("s rimanenti  -  OK:", "s left  -  OK:") + String(sessCorrect_) + "  ER:" + String(sessWrong_) +
              "  -  " + String(curChar()) + "/" + String(curEff()) + " WPM";
      if (autoSpeed_) info2 += "  (auto)";
    } else {
      info2 = T("Tocca Ascolta per iniziare una sessione di ", "Tap Listen to start a session of ") + String(durationSec_) + T("s  -  serie corrette di fila: ", "s  -  correct in a row: ") + String(streak_);
    }
    Theme::drawFit(canvas, info2, 20, 148, lastW_ - 40);   // v2.29: drawFit; v2.12: +12px, segue lo spostamento della riga sopra

    canvas.fillRoundRect(listenX_, listenY_, btnW_, btnH_, 8, Theme::COL_ACCENT);
    KeyNav::add(listenX_, listenY_, btnW_, btnH_);   // v2.28
    canvas.setTextColor(Theme::COL_BG);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(T("Ascolta", "Listen"), listenX_ + 30, listenY_ + 14);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("Cosa hai sentito?", "What did you hear?"), answerX_, answerY_ - 28);
    canvas.setTextColor(editing_ ? Theme::COL_ACCENT : Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    String shown = editing_ ? (buf_ + "_") : (buf_.length() ? buf_ : T("(tocca per scrivere)", "(tap to type)"));
    Theme::drawFit(canvas, shown, answerX_, answerY_ + 8, answerW_);   // v2.29
    KeyNav::add(answerX_, answerY_, answerW_, 44);   // v2.28: campo risposta

    canvas.fillRoundRect(checkX_, checkY_, checkW_, btnH_, 8, Theme::COL_ACCENT);
    KeyNav::add(checkX_, checkY_, checkW_, btnH_);   // v2.28
    canvas.setTextColor(Theme::COL_BG);
    canvas.drawString(T("Verifica", "Check"), checkX_ + 24, checkY_ + 14);

    if (resultShown_) {
      canvas.setTextColor(lastCorrect_ ? Theme::COL_OK : Theme::COL_ERR);
      canvas.setTextSize(Theme::TXT_BODY);
      String msg = lastCorrect_ ? (T("Corretto! Era: ", "Correct! It was: ") + sequence_)
                                 : (T("Non proprio: era ", "Not quite: it was ") + sequence_ + T(", hai scritto ", ", you wrote ") + buf_);
      Theme::drawWrap(canvas, msg, 20, resultY_, lastW_ - 40, 30);   // v2.29: a capo
    } else if (!sessionActive_ && (sessCorrect_ > 0 || sessWrong_ > 0)) {
      // v2.1x: riepilogo lasciato a schermo dopo la fine della sessione a
      // tempo, finche' non se ne avvia una nuova (Ascolta) - PORTATO dalla
      // schermata di report della Cardputer, semplificato a una riga.
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(T("Sessione terminata: ", "Session ended: ") + String(sessCorrect_) + T(" corrette, ", " correct, ") + String(sessWrong_) +
                         T(" errori, velocita' finale ", " errors, final speed ") + String(curChar()) + " WPM", 20, resultY_);
    }
  }

  // v2.29: riga diagnostica sotto i controlli - a schermo intero troncata, stretta a capo (3 righe max)
  void drawStat(M5Canvas &canvas, const String &t) {
    if (!narrow_) { Theme::drawFit(canvas, t, 20, aStatY_, lastW_ - 40); return; }
    int maxC = (lastW_ - 40) / Theme::charW(canvas);
    Theme::drawWrap(canvas, (int) t.length() > 3 * maxC ? t.substring(0, 3 * maxC - 2) + ".." : t, 20, aStatY_, lastW_ - 40, 22);
  }

  void drawAssist(M5Canvas &canvas) {

    // riga 1: avvia/ferma, sorgente, modo tono
    canvas.fillRoundRect(aStartX_, aRowY_, 160, 44, 8, assistOn_ ? Theme::COL_OK : Theme::COL_ACCENT);
    KeyNav::add(aStartX_, aRowY_, 160, 44);   // v2.28
    canvas.setTextColor(Theme::COL_BG);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(assistOn_ ? T("Ferma", "Stop") : T("Avvia", "Start"), aStartX_ + 40, aRowY_ + 12);

    cwassist::Source curSrc = cwassist::source();
    bool wifiSrc = (curSrc == cwassist::SRC_WIFI);
    bool usbSrc = (curSrc == cwassist::SRC_USB);
    canvas.fillRoundRect(aSrcX_, aRowY_, aSrcW_, 44, 8, Theme::COL_SIDEBAR_BG);
    KeyNav::add(aSrcX_, aRowY_, aSrcW_, 44);   // v2.28
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT);
    const char *srcLabel = wifiSrc ? T("Sorgente: 705 (WiFi)", "Source: 705 (WiFi)") : usbSrc ? T("Sorgente: 705 (USB)", "Source: 705 (USB)") : T("Sorgente: microfono", "Source: microphone");
    canvas.drawString(srcLabel, aSrcX_ + 10, aRowY_ + 12);

    canvas.fillRoundRect(aToneX_, aToneY_, aToneW_, 44, 8, Theme::COL_SIDEBAR_BG);
    KeyNav::add(aToneX_, aToneY_, aToneW_, 44);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    const char *toneLabels[3] = {T("Tono: fisso", "Tone: fixed"), T("Tono: vicino", "Tone: near"), T("Tono: auto", "Tone: auto")};
    canvas.drawString(toneLabels[userToneMode_ % 3], aToneX_ + 10, aToneY_ + 12);

    // riga 2: sensibilita', WPM stimato, pulisci
    int y2 = aRow2Y_;   // v2.29
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("Sensibilita'", "Sensitivity"), aSensLabelX_, y2 + 10);   // v2.12: ora sulla riga 2, non piu' sopra (si sovrapponeva al tasto Avvia)
    canvas.fillRoundRect(aSensMinusX_, y2, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(aSensMinusX_, y2, 50, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("-", aSensMinusX_ + 20, y2 + 10);
    canvas.drawString(String(decoder_.sens()), aSensMinusX_ + 60, y2 + 10);
    canvas.fillRoundRect(aSensPlusX_ + 70, y2, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(aSensPlusX_ + 70, y2, 50, 40);   // v2.28
    canvas.drawString("+", aSensPlusX_ + 90, y2 + 10);

    // v2.08-RTOSexp21: livello audio visto dal decoder (gia' calcolato da
    // cw_decoder.h, mai mostrato finora su nessuna sorgente) - prima cosa da
    // guardare per capire se il problema e' "non arriva niente" o "arriva
    // ma troppo debole/rumoroso perche' il decoder riconosca un tono".
    String info = "WPM: " + String((int) (decoder_.wpm() + 0.5f)) +
                  T("   Tono: ", "   Tone: ") + String((int) decoder_.toneHz()) + " Hz" +
                  T("   Liv: ", "   Lvl: ") + String((int) decoder_.levelDb()) + " dB";
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString(info, aInfoX_, aInfoY_);

    {   // 03/12/2026: pulsante Demo (riga 1, a destra di "Tono")
      bool d = cwassist::demoActive();
      canvas.fillRoundRect(aDemoX_, aDemoY_, aDemoW_, 44, 6, d ? Theme::COL_ACCENT : Theme::COL_SIDEBAR_BG);
      KeyNav::add(aDemoX_, aDemoY_, aDemoW_, 44);   // v2.28
      canvas.setTextColor(d ? Theme::COL_PANEL_BG : Theme::COL_TEXT);
      canvas.drawString(d ? "Demo: ON" : "Demo", aDemoX_ + 12, aDemoY_ + 12);
    }
    canvas.fillRoundRect(aClearX_, y2, 140, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(aClearX_, y2, 140, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString(T("Pulisci testo", "Clear text"), aClearX_ + 10, y2 + 10);

    // stato collegamento (rilevante per le sorgenti 705, WiFi o USB)
    canvas.setTextSize(Theme::TXT_SMALL);
    if (cwassist::demoActive()) {
      canvas.setTextColor(Theme::COL_ACCENT);
      drawStat(canvas, T("DEMO: CW sintetico 22 WPM, 600 Hz - audio vero escluso   giro schermo max: ", "DEMO: synthetic CW 22 WPM, 600 Hz - real audio off   max screen loop: ") +
                        String(gapMaxShown_) + T(" ms   persi: ", " ms   lost: ") + String(cwassist::diagOverflows()));
    } else if (wifiSrc) {
      bool connected = radio_ && radio_->isConnected();
      canvas.setTextColor(connected ? Theme::COL_OK : Theme::COL_WARN);
      // 03/12/2026: diagnostica vera (come "pk/s" sul Cardputer) invece del
      // solo "collegata": sessione audio UDP pronta?, pacchetti/s ricevuti,
      // campioni/s a 8 kHz arrivati al decoder (atteso ~8000), pitch letto.
      if (!connected) {
        drawStat(canvas, T("IC-705 non collegata (vedi Settaggi) - niente audio", "IC-705 not connected (see Settings) - no audio"));
      } else {
        bool aud = radio_->netAudioReady();
        if (!aud || diagPktRate_ == 0 || diagSampleRate_ < 4000) canvas.setTextColor(Theme::COL_WARN);
        drawStat(canvas, String("Audio WiFi: ") + (aud ? T("sessione OK", "session OK") : T("sessione NON aperta", "session NOT open")) +
                          T("   pacchetti/s: ", "   packets/s: ") + String(diagPktRate_) +
                          T("   campioni/s: ", "   samples/s: ") + String(diagSampleRate_) +
                          T("   pitch radio: ", "   radio pitch: ") + (radio_->cwPitchHz() > 0 ? String(radio_->cwPitchHz()) + " Hz" : String("?")) +
                          T("   modo: ", "   mode: ") + (radio_->modeCode() < 0 ? String("?") : (radio_->modeIsCw() ? String("CW") : String(T("non CW", "not CW")))) +
                          T("   persi: ", "   lost: ") + String(cwassist::diagOverflows()));
      }
    } else if (usbSrc) {
      bool catOk = radio_ && radio_->isConnected();
      bool connected = catOk && radio_->usbAudioAvailable();
      canvas.setTextColor(connected ? Theme::COL_OK : Theme::COL_WARN);
      if (!connected) {
        // v2.32: messaggi distinti - prima "IC-705 non collegata" anche quando il CAT
        // via USB funzionava e mancava solo l'interfaccia audio, che confondeva.
        if (cfg_.radioMode != 2) {
          drawStat(canvas, catOk
                   ? T("Radio collegata via WiFi: per l'audio USB scegli 'Cavo USB' in Settaggi (o usa la sorgente WiFi)", "Radio connected via WiFi: for USB audio choose 'USB cable' in Settings (or use the WiFi source)")
                   : T("USB: in Settaggi scegli modo radio 'Cavo USB' e collega la radio, poi Avvia", "USB: in Settings choose radio mode 'USB cable', connect the radio, then Start"));
        } else if (!catOk) {
          drawStat(canvas, T("IC-705 non collegata via USB (vedi Settaggi) - niente audio", "IC-705 not connected via USB (see Settings) - no audio"));
        } else {
          const icom705::UsbAudDiag& dg = radio_->usbAudioDiag();
          // v2.33: identikit di ogni dispositivo visto sul cavo - VID:PID, classe
          // del dispositivo e classi delle interfacce (02=CDC 0A=dati 01=audio 09=hub
          // FF=proprietaria), "?" se non apribile.
          String ids = "";
          for (int k = 0; k < radio_->usbDevInfoCount(); k++) {
            const icom705::UsbDevInfo& di = radio_->usbDevInfo(k);
            char b[64];
            if (!di.nOpen) snprintf(b, sizeof(b), " | #%d ?", k);
            else {
              snprintf(b, sizeof(b), " | #%d %04X:%04X c%02X s%u i:", k, di.vid, di.pid, di.devClass, di.speed);
            }
            ids += b;
            for (int q = 0; di.nOpen && q < di.nIntf && q < 8; q++) { char c[4]; snprintf(c, sizeof(c), "%02X", di.cls[q]); ids += c; if (q + 1 < di.nIntf && q < 7) ids += ","; }
          }
          drawStat(canvas, T("Audio USB NON trovato  disp:", "USB audio NOT found  dev:") + String(dg.nDev) +
                           T(" audio:", " audio:") + String(dg.nAudIntf) + ids);
        }
      } else {
        // 03/12/2026: stessa diagnostica del WiFi - se campioni/s resta 0 lo
        // streaming isocrono non consegna nulla (vedi log seriale [usbFindAudio]).
        if (!radio_->usbAudioEnabled() || diagSampleRate_ < 4000) canvas.setTextColor(Theme::COL_WARN);
        const icom705::UsbAudDiag& dg = radio_->usbAudioDiag();   // v2.32: errori claim/submit e transfer a schermo
        String err = "";
        if (dg.claimErr > 0)  err += T("  ERR claim:", "  ERR claim:") + String(dg.claimErr, HEX);
        if (dg.submitErr > 0) err += T("  ERR submit:", "  ERR submit:") + String(dg.submitErr, HEX);
        if (dg.onOtherDev) err += T("  (hub)", "  (hub)");
        err += "  ok/err:" + String(dg.xferOk) + "/" + String(dg.xferBad);
        // v2.35: dettaglio dei pacchetti (byte veri arrivati) e formato letto dal descrittore
        err += "  pkt:" + String(dg.pktData) + "/" + String(dg.pktTotal) +
               " byte:" + String(dg.bytesTotal) + " ult:" + String(dg.lastLen) + "/st" + String(dg.lastSt) +
               " bad:" + String(dg.pktBadSt) + " sink:" + String(dg.sinkCalls) +
               "  fmt:" + String(radio_->usbAudioChannels()) + "ch mps" + String(radio_->usbAudioMps()) +
               " setIf:" + String(dg.setIfOk);   // v2.36: 1 = alt-setting attivato dal codec
        drawStat(canvas, String("Audio USB: ") + (radio_->usbAudioEnabled() ? T("streaming attivo", "streaming active") : T("streaming NON attivo", "streaming NOT active")) +
                          "   " + String(radio_->usbAudioSampleRateHz()) + " Hz" +
                          T("   campioni/s: ", "   samples/s: ") + String(diagSampleRate_) +
                          T("   pitch radio: ", "   radio pitch: ") + (radio_->cwPitchHz() > 0 ? String(radio_->cwPitchHz()) + " Hz" : String("?")) +
                          T("   persi: ", "   lost: ") + String(cwassist::diagOverflows()) + err);
      }
    } else {
      // v2.08-RTOSexp21: al posto del placeholder fisso, diagnostica vera
      // letta da cwassist:: - risponde alla domanda "perche' non decodifica
      // nulla col microfono": se "blocchi" resta a 0 il problema e' a monte
      // (M5.Mic non consegna mai campioni sul Tab5, hardware/driver), se
      // cresce ma il livello e' molto basso (es. sotto -40/-30 dB, da
      // confrontare empiricamente col "Liv" del decoder sopra quando una
      // sorgente 705 funzionante decodifica bene) il problema e' guadagno o
      // distanza/volume dalla radio, non il firmware.
      bool micOk = cwassist::micDiagStarted();
      canvas.setTextColor(micOk ? Theme::COL_OK : Theme::COL_WARN);
      String micLine;
      if (!micOk) {
        micLine = T("Microfono Tab5 non avviato (M5.Mic.begin() fallito - mic non supportato dal driver?)", "Tab5 microphone not started (M5.Mic.begin() failed - mic not supported by driver?)");
      } else {
        uint32_t blocks = cwassist::micDiagBlocks();
        int ch = cwassist::micDiagChannel();
        // 03/12/2026: livello di ENTRAMBI i canali + scelta canale (tocco su questa riga:
        // auto -> sin -> des), per capire quale porta davvero il CW.
        int cm = cwassist::micChannelMode();
        micLine = "Mic " + String(cwassist::micDiagRateHz()) + " Hz x" + String(cwassist::micDiagMag()) +
                  T("  blocchi: ", "  blocks: ") + String(blocks) +
                  T("  sin: ", "  L: ") + String((int) cwassist::micDiagLevelDbL()) + " dB" +
                  T("  des: ", "  R: ") + String((int) cwassist::micDiagLevelDbR()) + " dB" +
                  T("  canale [tocca]: ", "  channel [tap]: ") + (cm == 0 ? "auto" : (cm == 1 ? T("SIN", "L") : T("DES", "R"))) +
                  (ch < 0 ? "" : (ch == 0 ? T(" (sin)", " (L)") : T(" (des)", " (R)"))) +
                  T("  persi: ", "  lost: ") + String(cwassist::diagOverflows());
        if (blocks == 0) canvas.setTextColor(Theme::COL_WARN); // avviato ma zero blocchi: nessun campione mai arrivato
      }
      drawStat(canvas, micLine);
    }

    // testo decodificato, a scorrimento (ultime righe che entrano
    // nell'area) - v2.1x: colorato per evidenziare nominativi/parole chiave
    // (vedi drawWrappedColored()/cw_smart.h), spazio ridotto a 4 righe
    // (prima 8) per fare posto alla scheda TX sotto.
    canvas.setTextSize(Theme::TXT_BODY);
    // v2.08-RTOSexp22: da 4 a 2 righe per recuperare spazio verticale per la
    // scheda TX sotto (vedi nota su aTxY_ in cima al file).
    drawWrappedColored(canvas, assistText_, assistAttr_, 20, aTextY_, canvas.width() - 40, 2);

    drawTxSection(canvas);
  }

  // Scorre il testo lungo su più righe, mostrando solo le ultime "maxLines"
  // che entrano a partire da y (taglio semplice per larghezza in pixel).
  void drawWrapped(M5Canvas &canvas, const String &txt, int x, int y, int maxW, int maxLines) {
    const int charW = Theme::charW(canvas); // v1.90: misurata sul font reale (prima stima fissa a 11 px)
    int perLine = max(10, maxW / charW);
    int n = txt.length();
    int start = max(0, n - perLine * maxLines);
    String shown = txt.substring(start);
    int line = 0;
    int i = 0;
    while (i < (int) shown.length() && line < maxLines) {
      int take = min((int) shown.length() - i, perLine);
      canvas.drawString(shown.substring(i, i + take), x, y + line * 26);
      i += take;
      line++;
    }
  }

  // v2.1x: come drawWrapped(), ma colora ogni carattere secondo il suo
  // attributo (attr, parallelo a txt - vedi cw_smart.h): '4' nominativo,
  // '5' RST, '6' parola chiave, '7' informazione (NAME/QTH/...), '2'
  // carattere non riconosciuto, tutto il resto normale. Disegna run di
  // caratteri con lo stesso colore in un'unica drawString() per riga
  // (invece di un drawChar() per carattere) per restare leggero.
  // 03/12/2026 (segnalato dall'utente: le 2 righe uscivano dal bordo destro
  // e tutto il testo scorreva di un carattere a ogni lettera nuova):
  // - larghezza misurata davvero con textWidth() sul pezzo di riga, non piu'
  //   "numero caratteri x larghezza di una M" (a dimensione 1.2 l'arrotonda-
  //   mento si accumulava lungo la riga);
  // - a capo sulle parole, calcolato dall'inizio del testo: le righe gia'
  //   piene restano ferme, si sale di una riga solo quando ne inizia una nuova.
  // Le posizioni di inizio riga si ricalcolano solo quando il testo cambia.
  std::vector<int> wrapStarts_;
  size_t wrapLen_ = (size_t) -1;
  int wrapW_ = -1;
  String wrapHead_;
  void rewrap(M5Canvas &canvas, const String &txt, int maxW) {
    wrapStarts_.clear();
    int n = txt.length();
    int i = 0;
    while (i < n) {
      wrapStarts_.push_back(i);
      int lastSpace = -1, j = i;
      while (j < n) {
        if (canvas.textWidth(txt.substring(i, j + 1)) > maxW) break;
        if (txt[j] == ' ') lastSpace = j;
        j++;
      }
      if (j >= n) break;
      if (j == i) j = i + 1;                            // un carattere comunque
      else if (lastSpace > i) j = lastSpace + 1;        // a capo dopo l'ultimo spazio
      while (j < n && txt[j] == ' ') j++;               // la riga nuova non inizia con spazi
      i = j;
    }
    wrapLen_ = txt.length();
    wrapW_ = maxW;
    wrapHead_ = txt.substring(0, min(16, n));
  }
  void drawWrappedColored(M5Canvas &canvas, const String &txt, const String &attr, int x, int y, int maxW, int maxLines) {
    // ricalcolo solo se il testo e' cambiato (lunghezza o inizio, che cambia
    // quando si taglia la coda a ASSIST_TEXT_MAX o si pulisce) o la larghezza
    String head = txt.substring(0, min(16, (int) txt.length()));
    if (txt.length() != wrapLen_ || maxW != wrapW_ || head != wrapHead_) rewrap(canvas, txt, maxW);
    int n = txt.length();
    int nl = (int) wrapStarts_.size();
    int first = max(0, nl - maxLines);
    const int lineH = 26;   // come prima: la scheda TX sotto e' posizionata su questo passo
    for (int l = first; l < nl; l++) {
      int a = wrapStarts_[l];
      int b = (l + 1 < nl) ? wrapStarts_[l + 1] : n;
      while (b > a && txt[b - 1] == ' ' && l + 1 < nl) b--;   // niente spazi in coda alla riga
      int cx = x;
      int j = a;
      while (j < b) {
        char code = (j < (int) attr.length()) ? attr[j] : '0';
        int k = j;
        while (k < b && ((k < (int) attr.length()) ? attr[k] : '0') == code) k++;
        canvas.setTextColor(attrColor(code));
        String run = txt.substring(j, k);
        canvas.drawString(run, cx, y + (l - first) * lineH);
        cx += canvas.textWidth(run);
        j = k;
      }
    }
  }
  static uint32_t attrColor(char code) {
    switch (code) {
      case '4': return Theme::COL_ACCENT;   // nominativo
      case '5': return Theme::COL_OK;       // RST
      case '6': return Theme::COL_WARN;     // parola chiave
      case '7': return Theme::COL_ACCENT2;  // informazione (NAME/QTH/RIG/...)
      case '2': return Theme::COL_TEXT_DIM; // carattere non riconosciuto
      default:  return Theme::COL_RX;       // testo normale
    }
  }

  // v2.1x: scheda TX della scheda Assist - arma/disarma, velocita', DX
  // votato/corretto a mano, 5 macro (quella attiva evidenziata, con
  // anteprima del testo o dell'errore), testo libero. PORTATO dall'UI
  // Fn+1..5/TAB/Fn+Spazio/Fn+N della Cardputer, qui tutta a tocco.
  void drawTxSection(M5Canvas &canvas) {
    bool armed = cwTx_.armed();
    canvas.fillRoundRect(aArmX_, aTxY_, aArmW_, aArmH_, 8, armed ? Theme::COL_WARN : Theme::COL_ACCENT);
    KeyNav::add(aArmX_, aTxY_, aArmW_, aArmH_);   // v2.28
    canvas.setTextColor(Theme::COL_BG);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(armed ? T("TX ARMATA", "TX ARMED") : T("Arma TX", "Arm TX"), aArmX_ + 14, aTxY_ + 12);

    canvas.setTextSize(Theme::TXT_SMALL);
    if (!armed && cwTx_.lastError()[0]) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString(cwTx_.lastError(), aArmX_, aTxY_ - 20);
    } else {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("Trasmissione CW vera (CI-V) - macro o testo libero", "Real CW transmission (CI-V) - macros or free text"), aArmX_, aTxY_ - 20);
    }

    canvas.fillRoundRect(aWpmMinusX_, aTxY_, 50, aArmH_, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(aWpmMinusX_, aTxY_, 50, aArmH_);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("-", aWpmMinusX_ + 20, aTxY_ + 12);
    canvas.drawString(String(cwTx_.wpm()) + " wpm", aWpmMinusX_ + 60, aTxY_ + 12);
    canvas.fillRoundRect(aWpmPlusX_, aTxY_, 50, aArmH_, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(aWpmPlusX_, aTxY_, 50, aArmH_);   // v2.28
    canvas.drawString("+", aWpmPlusX_ + 20, aTxY_ + 12);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("DX:", aDxX_, aDxY_ + 12);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.drawString(cwSmart_.dxCall().length() ? cwSmart_.dxCall() : "-", aDxX_ + 50, aDxY_ + 12);
    canvas.fillRoundRect(aDxEditX_, aDxY_, aDxEditW_, aArmH_, 6, dxEditing_ ? Theme::COL_OK : Theme::COL_SIDEBAR_BG);
    KeyNav::add(aDxEditX_, aDxY_, aDxEditW_, aArmH_);   // v2.28
    canvas.setTextColor(dxEditing_ ? Theme::COL_BG : Theme::COL_TEXT);
    canvas.drawString(dxEditing_ ? dxBuf_ + "_" : T("Correggi DX", "Edit DX"), aDxEditX_ + 10, aDxY_ + 12);

    // v2.1x (02/12/2026): "Proposta" (dal contesto del QSO) e "Alternativa"
    // (scelta a mano dai 5 chip sotto) sempre visibili insieme, ciascuna col
    // proprio testo completo e un pulsante Invia - richiesta esplicita
    // dell'utente, avendo il Tab5 molto piu' spazio del Cardputer.
    static const char *const macroNames[6] = {"", "CQ", T("Rispondi DX", "Answer DX"), T("Rapporto", "Report"), T("73 finali", "Final 73"), "QRZ?"};
    int proposed = cwSmart_.proposedMacro();
    drawMacroBox(canvas, aPropX_, aPropY_, aPropW_, T("Proposta", "Suggested"), proposed, aPropInviaX_, aPropInviaW_, Theme::COL_OK);
    drawMacroBox(canvas, aAltX_, aAltY_, aAltW_, T("Alternativa", "Alternative"), altMacro_, aAltInviaX_, aAltInviaW_, Theme::COL_ACCENT);

    // 5 chip per scegliere l'Alternativa (la Proposta segue sempre da sola
    // il contesto del QSO, non si tocca qui).
    for (int i = 0; i < 5; i++) {
      int n = i + 1;
      int cx = chipX(i);   // v2.29
      bool sel = (n == altMacro_);
      canvas.fillRoundRect(cx, chipY(i), aChipW_, aChipH_, 6, sel ? Theme::COL_ACCENT : Theme::COL_SIDEBAR_BG);
      KeyNav::add(cx, chipY(i), aChipW_, aChipH_);   // v2.28
      canvas.setTextColor(sel ? Theme::COL_BG : (n == proposed ? Theme::COL_OK : Theme::COL_TEXT));
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(String(n) + " " + macroNames[n], cx + 8, chipY(i) + 10);
    }

    // testo libero + Invia + Cancella
    canvas.fillRoundRect(aFreeX_, aFreeY_, aFreeW_, aFreeH_, 6, txFreeEditing_ ? Theme::COL_OK : Theme::COL_SIDEBAR_BG);
    KeyNav::add(aFreeX_, aFreeY_, aFreeW_, aFreeH_);   // v2.28
    canvas.setTextColor(txFreeEditing_ ? Theme::COL_BG : Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_SMALL);
    String shown = txFreeBuf_.length() ? txFreeBuf_ : T("Testo libero...", "Free text...");
    Theme::drawFit(canvas, txFreeEditing_ ? txFreeBuf_ + "_" : shown, aFreeX_ + 10, aFreeY_ + 16, aFreeW_ - 20);   // v2.29
    canvas.fillRoundRect(aFreeSendX_, aFreeBtnY_, aFreeSendW_, aFreeH_, 6, Theme::COL_ACCENT);
    KeyNav::add(aFreeSendX_, aFreeBtnY_, aFreeSendW_, aFreeH_);   // v2.28
    canvas.setTextColor(Theme::COL_BG);
    canvas.drawString(T("Invia", "Send"), aFreeSendX_ + 50, aFreeBtnY_ + 16);
    canvas.fillRoundRect(aFreeClearX_, aFreeBtnY_, aFreeClearW_, aFreeH_, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(aFreeClearX_, aFreeBtnY_, aFreeClearW_, aFreeH_);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString(T("Cancella", "Clear"), aFreeClearX_ + 30, aFreeBtnY_ + 16);

    if (cwTx_.busy() || cwTx_.queuedChars()) {
      // v2.1x: sotto la riga del testo libero (non a fianco) per restare
      // dentro lo schermo anche con la barra laterale espansa.
      canvas.setTextColor(Theme::COL_WARN);
      canvas.drawString(T("In trasmissione... (", "Transmitting... (") + String((int) cwTx_.queuedChars()) + T(" caratteri in coda)", " characters queued)"),
                         aFreeX_, aFreeBtnY_ + aFreeH_ + 4);
    }
  }

  // v2.1x: riquadro "Proposta"/"Alternativa" - titolo, macro n/nome, testo
  // completo che verrebbe inviato (o il motivo per cui non si puo'), e un
  // pulsante Invia proprio. n==0 (nessuna proposta/alternativa ancora
  // scelta) mostra solo un placeholder, senza pulsante Invia attivo.
  void drawMacroBox(M5Canvas &canvas, int x, int by, int w, const char *title, int n, int inviaX, int inviaW, uint32_t accent) {
    static const char *const macroNames[6] = {"", "CQ", T("Rispondi DX", "Answer DX"), T("Rapporto", "Report"), T("73 finali", "Final 73"), "QRZ?"};
    canvas.fillRoundRect(x, by, w, aPropH_, 8, Theme::COL_SIDEBAR_BG);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString(String(title) + (n ? (": " + String(n) + " " + macroNames[n]) : T(" (nessuna)", " (none)")), x + 10, by + 6);
    canvas.setTextSize(Theme::TXT_BODY);
    if (n) {
      String txt; const char *err = "";
      bool ok = cwSmart_.buildMacro(n, txt, &err);
      canvas.setTextColor(ok ? Theme::COL_TEXT : Theme::COL_WARN);
      canvas.drawString(ok ? txt : String(err), x + 10, by + 34);
      canvas.fillRoundRect(inviaX, by + 6, inviaW, 32, 6, accent);
      KeyNav::add(inviaX, by + 6, inviaW, 32);   // v2.28
      canvas.setTextColor(Theme::COL_BG);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(T("Invia", "Send"), inviaX + 26, by + 16);
    } else {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("Tocca una delle 5 macro qui sotto", "Tap one of the 5 macros below"), x + 10, by + 34);
    }
  }

  static const char *keyModeLabel(uint8_t m) {
    switch (m) {
      case 0: return "Keyer: Iambic B";
      case 1: return "Keyer: Iambic A";
      default: return T("Keyer: tasto verticale", "Keyer: straight key");
    }
  }

  // v2.1x: scheda "Impostazioni" - raccoglie TUTTE le impostazioni CW
  // (tono/velocita'/pausa/volume/categorie/custom/durata/auto-velocita'/
  // keyer), prima sparse nella Trainer. Scelta fatta su richiesta esplicita
  // dell'utente ("valuta se mettere queste impostazioni in una scheda
  // dedicata..."): qui c'e' spazio per tutte senza rischiare le sovrapposizioni
  // gia' corrette una volta sulla Trainer.
  void drawSettings(M5Canvas &canvas) {
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("Modo esercizio", "Exercise mode"), modeX_, modeRowY_ - 28);
    canvas.fillRoundRect(modeX_, modeRowY_, 240, 40, 8, Theme::COL_ACCENT_DIM);
    KeyNav::add(modeX_, modeRowY_, 240, 40);   // v2.28
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(modeLabel(), modeX_ + 14, modeRowY_ + 10);

    // categorie (solo Caratteri/Gruppi-5 - Koch e Nominativi hanno un set fisso)
    if (mode_ == CwMode::Standard || mode_ == CwMode::Groups5) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      Theme::drawFit(canvas, T("Categorie (tocca per attivare/disattivare)", "Categories (tap to toggle)"), 20, catRowY_ - 28, lastW_ - 40);
      const char *catLabels[4] = {T("Lettere", "Letters"), T("Numeri", "Numbers"), T("Punteggiat.", "Punct."), T("Abbreviaz.", "Abbrev.")};
      const int *catX = catX_;   // v2.29
      for (int c = 0; c < 4; c++) {
        canvas.fillRoundRect(catX[c], catY_[c], catChipW_, 40, 8, catEnabled_[c] ? Theme::COL_OK : Theme::COL_SIDEBAR_BG);
        KeyNav::add(catX[c], catY_[c], catChipW_, 40);   // v2.28
        canvas.setTextColor(catEnabled_[c] ? Theme::COL_BG : Theme::COL_TEXT_DIM);
        canvas.setTextSize(Theme::TXT_BODY);
        canvas.drawString(catLabels[c], catX[c] + 10, catY_[c] + 10);
      }
    }

    // riga velocita': carattere + spaziatura (Farnsworth)
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("Vel. carattere", "Char speed"), wpmMinusX_, wpmY_ - 28);
    canvas.fillRoundRect(wpmMinusX_, wpmY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(wpmMinusX_, wpmY_, 50, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString("-", wpmMinusX_ + 20, wpmY_ + 10);
    canvas.drawString(String(charWpm_) + " WPM", wpmMinusX_ + 60, wpmY_ + 10);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.fillRoundRect(wpmPlusX_, wpmY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(wpmPlusX_, wpmY_, 50, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("+", wpmPlusX_ + 20, wpmY_ + 10);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("Spaziatura (eff.)", "Spacing (eff.)"), effMinusX_, effY_ - 28);
    canvas.fillRoundRect(effMinusX_, effY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(effMinusX_, effY_, 50, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString("-", effMinusX_ + 20, effY_ + 10);
    canvas.drawString(String(effWpm_) + " WPM", effMinusX_ + 60, effY_ + 10);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.fillRoundRect(effPlusX_, effY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(effPlusX_, effY_, 50, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("+", effPlusX_ + 20, effY_ + 10);

    // riga volume (sx) + durata sessione (dx)
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Volume", volMinusX_, volRowY_ - 28);
    canvas.fillRoundRect(volMinusX_, volRowY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(volMinusX_, volRowY_, 50, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString("-", volMinusX_ + 20, volRowY_ + 10);
    canvas.drawString(String(volume_), volMinusX_ + 60, volRowY_ + 10);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.fillRoundRect(volPlusX_, volRowY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(volPlusX_, volRowY_, 50, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("+", volPlusX_ + 20, volRowY_ + 10);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("Durata esercizio (s)", "Exercise length (s)"), durMinusX_, durY_ - 28);
    canvas.fillRoundRect(durMinusX_, durY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(durMinusX_, durY_, 50, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString("-", durMinusX_ + 20, durY_ + 10);
    canvas.drawString(String(durationSec_) + "s", durMinusX_ + 60, durY_ + 10);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.fillRoundRect(durPlusX_, durY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    KeyNav::add(durPlusX_, durY_, 50, 40);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("+", durPlusX_ + 20, durY_ + 10);

    // riga 2: auto-velocita' (sx), modo keyer (centro), inverti paddle (dx)
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    Theme::drawFit(canvas, T("Auto-velocita' (+2 WPM ogni 10 corrette, -1 ogni 2 errate)", "Auto-speed (+2 WPM every 10 correct, -1 every 2 wrong)"), autoSpdX_, settRow2Y_ - 28, lastW_ - 20 - autoSpdX_);
    canvas.fillRoundRect(autoSpdX_, settRow2Y_, autoSpdW_, 40, 8, autoSpeed_ ? Theme::COL_OK : Theme::COL_SIDEBAR_BG);
    KeyNav::add(autoSpdX_, settRow2Y_, autoSpdW_, 40);   // v2.28
    canvas.setTextColor(autoSpeed_ ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(autoSpeed_ ? T("Auto-vel.: ON", "Auto-spd: ON") : T("Auto-vel.: OFF", "Auto-spd: OFF"), autoSpdX_ + 14, settRow2Y_ + 10);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    Theme::drawFit(canvas, T("Paddle (scheda TX, Grove G53/G54)", "Paddle (TX tab, Grove G53/G54)"), keyModeX_, keyRowY_ - 28, lastW_ - 20 - keyModeX_);
    canvas.fillRoundRect(keyModeX_, keyRowY_, keyModeW_, 40, 8, Theme::COL_ACCENT_DIM);
    KeyNav::add(keyModeX_, keyRowY_, keyModeW_, 40);   // v2.28
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(keyModeLabel(keyMode_), keyModeX_ + 14, keyRowY_ + 10);

    canvas.fillRoundRect(keySwapX_, keyRowY_, keySwapW_, 40, 8, keySwap_ ? Theme::COL_OK : Theme::COL_SIDEBAR_BG);
    KeyNav::add(keySwapX_, keyRowY_, keySwapW_, 40);   // v2.28
    canvas.setTextColor(keySwap_ ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.drawString(keySwap_ ? T("Paddle: invertito", "Paddle: reversed") : T("Paddle: normale", "Paddle: normal"), keySwapX_ + 10, keyRowY_ + 10);

    // v1.98: riga "Caratteri custom" - mai per Koch (set fisso proprio).
    if (mode_ != CwMode::Koch) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      Theme::drawFit(canvas, T("Caratteri custom (se ON, sostituisce le scelte sopra)", "Custom characters (if ON, replaces the choices above)"), customToggleX_, customRowY_ - 28, lastW_ - 20 - customToggleX_);

      bool can = customChars_.length() > 0;
      canvas.fillRoundRect(customToggleX_, customRowY_, customToggleW_, 40, 8,
                            useCustomChars_ ? Theme::COL_OK : Theme::COL_SIDEBAR_BG);
      KeyNav::add(customToggleX_, customRowY_, customToggleW_, 40);   // v2.28
      canvas.setTextColor(useCustomChars_ ? Theme::COL_BG : Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(useCustomChars_ ? "Custom: ON" : "Custom: OFF", customToggleX_ + 14, customRowY_ + 10);

      canvas.fillRoundRect(customFieldX_, customFieldY_, customFieldW_, 40, 8, Theme::COL_SIDEBAR_BG);
      KeyNav::add(customFieldX_, customFieldY_, customFieldW_, 40);   // v2.28
      canvas.setTextColor(customEditing_ ? Theme::COL_ACCENT : (can ? Theme::COL_TEXT : Theme::COL_TEXT_DIM));
      String shownC = customEditing_ ? (customBuf_ + "_") : (can ? customChars_ : T("(tocca per digitare, es. KM59)", "(tap to type, e.g. KM59)"));
      Theme::drawFit(canvas, shownC, customFieldX_ + 12, customFieldY_ + 10, customFieldW_ - 20);   // v2.29
    }

    // v2.1x: "Dati per le macro CW" - usati dalle macro di risposta della
    // scheda Assist (segnaposto {NAME}{QTH}{RIG}{ANT}{PWR}{RST}{SOTAREF} -
    // vedi cwactx_core.h). Il riferimento POTA e il modo Contest usano
    // gia' le impostazioni generali (Settaggi -> Parco POTA / Contest).
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    Theme::drawFit(canvas, T("Dati per le macro CW (Assist) - segnaposto {NAME}{QTH}{RIG}{ANT}{PWR}{RST}{SOTAREF}", "Data for CW macros (Assist) - placeholders {NAME}{QTH}{RIG}{ANT}{PWR}{RST}{SOTAREF}"),
                       qsoFieldX_[0], qsoRowY_ - 28, lastW_ - 20 - qsoFieldX_[0]);
    for (int f = 0; f < 7; f++) {
      bool ed = (qsoEditField_ == f);
      String *ref = qsoFieldRef(f);
      String val = ref ? *ref : "";
      canvas.fillRoundRect(qsoFieldX_[f], qsoFieldY_[f], qsoFieldW_, 40, 6, ed ? Theme::COL_OK : Theme::COL_SIDEBAR_BG);
      KeyNav::add(qsoFieldX_[f], qsoFieldY_[f], qsoFieldW_, 40);   // v2.28
      canvas.setTextColor(ed ? Theme::COL_BG : (val.length() ? Theme::COL_TEXT : Theme::COL_TEXT_DIM));
      static const char *const qsoFieldLabelEn[7] = {"Name", "QTH", "RIG", "ANT", "PWR", "RST", "SOTA ref."};   // v2.20
      String shown = ed ? (qsoBuf_ + "_") : (val.length() ? val : String(T(qsoFieldLabel_[f], qsoFieldLabelEn[f])));
      Theme::drawFit(canvas, shown, qsoFieldX_[f] + 8, qsoFieldY_[f] + 10, qsoFieldW_ - 14);   // v2.29
    }
  }

  // ====================================================================
  // v2.40: keyer su task FreeRTOS dedicato ("cwkey", core 0, priorita' 3).
  // Prima (v2.1x) il paddle era letto una volta per FRAME dentro drawTx():
  // durata di punti/linee e pause dipendevano dal ritmo di ridisegno e non
  // dai WPM, e la pausa tra due elementi superava quasi sempre la soglia di
  // "fine lettera" -> ogni elemento diventava una lettera da solo (solo E e
  // T, tenendo premuto una serie lenta di E o T: segnalato dall'utente).
  // Ora il task campiona i contatti ogni 1 ms con antirimbalzo (3 letture
  // uguali), accende/spegne il tono con tempi esatti e mette ogni elemento
  // ('.' o '-') in una coda; la UI (keyerTick(), sempre da drawTx()) svuota
  // la coda e chiude lettere/parole guardando il silenzio misurato dal task.
  // Il task lavora solo con la scheda TX a schermo (kEnabled_); altrimenti
  // dorme a passi di 20 ms. Carico: trascurabile (poche letture GPIO al ms).
  // Le variabili k* sono scritte da un solo lato (UI -> parametri, task ->
  // stato) e sono parole a 32 bit: niente mutex necessario.
  // ====================================================================
  volatile bool kEnabled_ = false;      // UI -> task: scheda TX attiva
  volatile bool kParked_ = true;        // task -> UI: fermo, tono spento
  volatile int kUnitMs_ = 66;           // UI -> task: durata del punto (1200/WPM)
  volatile int kToneHz_ = 600;          // UI -> task
  volatile uint8_t kMode_ = 0;          // UI -> task: 0 iambic B, 1 iambic A, 2 verticale
  volatile bool kSwap_ = false;         // UI -> task
  volatile bool kKeying_ = false;       // task -> UI: tono acceso (indicatore)
  volatile bool kIdle_ = true;          // task -> UI: nessun elemento in corso/in memoria
  volatile unsigned long kLastElEndMs_ = 0;   // task -> UI: fine dell'ultimo elemento
  QueueHandle_t kQueue_ = nullptr;
  TaskHandle_t kTask_ = nullptr;

  static void keyerTaskEntry(void *arg) { static_cast<CwPanel *>(arg)->keyerTaskLoop(); }

  void keyerEnsureTask() {
    if (kTask_) return;
    if (!kQueue_) kQueue_ = xQueueCreate(64, sizeof(char));
    pinMode(keyDitPin_, INPUT_PULLUP);
    pinMode(keyDahPin_, INPUT_PULLUP);
    keyPinsReady_ = true;
    xTaskCreatePinnedToCore(keyerTaskEntry, "cwkey", 3072, this, 3, &kTask_, 0);
  }

  // Ferma il keyer e aspetta (max ~30 ms) che il task abbia spento il tono:
  // serve prima di suonare un bersaglio (playTxAudio()) per non avere due
  // "proprietari" dell'altoparlante nello stesso momento.
  void keyerDisable() {
    if (!kEnabled_) return;
    kEnabled_ = false;
    for (int i = 0; i < 30 && !kParked_; i++) delay(1);
    keying_ = false;
  }

  void keyerTaskLoop() {
    const TickType_t tick1 = pdMS_TO_TICKS(1) > 0 ? pdMS_TO_TICKS(1) : 1;
    enum : uint8_t { S_IDLE, S_ELEM, S_GAP } st = S_IDLE;
    bool ditSt = false, dahSt = false;          // stato antirimbalzato
    uint8_t ditCnt = 0, dahCnt = 0;
    bool memDit = false, memDah = false, curDah = false;
    bool vertDown = false, toneOn = false;
    unsigned long nextMs = 0, vertT0 = 0;

    for (;;) {
      if (!kEnabled_) {
        if (toneOn) { M5.Speaker.stop(); toneOn = false; }
        st = S_IDLE; memDit = memDah = false; vertDown = false;
        kKeying_ = false; kIdle_ = true; kParked_ = true;
        vTaskDelay(pdMS_TO_TICKS(20) > 0 ? pdMS_TO_TICKS(20) : 1);
        continue;
      }
      kParked_ = false;

      // ---- lettura con antirimbalzo (contatto chiuso = LOW, INPUT_PULLUP)
      bool rd = digitalRead(keyDitPin_) == LOW;
      bool rh = digitalRead(keyDahPin_) == LOW;
      if (kSwap_) { bool t = rd; rd = rh; rh = t; }
      if (rd != ditSt) { if (++ditCnt >= 3) { ditSt = rd; ditCnt = 0; } } else ditCnt = 0;
      if (rh != dahSt) { if (++dahCnt >= 3) { dahSt = rh; dahCnt = 0; } } else dahCnt = 0;

      unsigned long now = millis();
      int unit = kUnitMs_;
      if (unit < 20) unit = 20;

      if (kMode_ == 2) {
        // ---- tasto verticale: tono finche' premuto, < 2 unita' = punto
        // (contatto su G53; con "inverti" su G54).
        if (ditSt && !vertDown) {
          vertDown = true; vertT0 = now;
          M5.Speaker.tone((float) kToneHz_); toneOn = true;
          kKeying_ = true; kIdle_ = false;
        } else if (!ditSt && vertDown) {
          vertDown = false;
          M5.Speaker.stop(); toneOn = false;
          char c = (now - vertT0 < (unsigned long) (2 * unit)) ? '.' : '-';
          kLastElEndMs_ = now;
          if (kQueue_) xQueueSend(kQueue_, &c, 0);
          kKeying_ = false; kIdle_ = true;
        }
        vTaskDelay(tick1);
        continue;
      }

      // ---- iambic (A=1, B=0) - stessa logica della v2.1x (porting di
      // runTxSession() della Cardputer), ora con tempi al millisecondo.
      switch (st) {
        case S_IDLE: {
          if (ditSt) memDit = true;
          if (dahSt) memDah = true;
          bool wantDah;
          if (memDit && memDah) wantDah = !curDah;    // squeeze: alterna
          else if (memDah) wantDah = true;
          else if (memDit) wantDah = false;
          else { kIdle_ = true; break; }             // niente premuto
          curDah = wantDah;
          memDit = memDah = false;
          kIdle_ = false;
          char c = wantDah ? '-' : '.';
          if (kQueue_) xQueueSend(kQueue_, &c, 0);
          M5.Speaker.tone((float) kToneHz_); toneOn = true;
          kKeying_ = true;
          nextMs = now + (unsigned long) (wantDah ? unit * 3 : unit);
          st = S_ELEM;
          break;
        }
        case S_ELEM:
          // Iambic B: la paletta opposta premuta DURANTE l'elemento viene
          // ricordata (Iambic A no).
          if (kMode_ == 0) {
            if (!curDah && dahSt) memDah = true;
            if (curDah && ditSt) memDit = true;
          }
          if ((long) (now - nextMs) >= 0) {
            M5.Speaker.stop(); toneOn = false;
            kKeying_ = false;
            kLastElEndMs_ = now;
            nextMs = now + (unsigned long) unit;     // pausa tra elementi: 1 unita'
            st = S_GAP;
          }
          break;
        case S_GAP:
          // durante la pausa si ricordano entrambe le palette (A e B)
          if (ditSt) memDit = true;
          if (dahSt) memDah = true;
          if ((long) (now - nextMs) >= 0) st = S_IDLE;
          break;
      }
      vTaskDelay(tick1);
    }
  }

  static char decodeMorseChar(const String &pat) {
    if (pat.length() == 0) return 0;
    static const char kChars[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.,?/";
    for (size_t i = 0; i < sizeof(kChars) - 1; i++) {
      const char *p = morsePattern(kChars[i]);
      if (p && pat == p) return kChars[i];
    }
    return '?';
  }

  // v2.40: chiusura lettera/parola dal silenzio misurato dal task keyer, e
  // solo a keyer fermo (prima si guardava anche a meta' di una linea e lo
  // spazio tra parole non veniva mai aggiunto: la lettera si chiudeva gia' a
  // 2 unita' e a quel punto il controllo delle 5 unita' non scattava piu').
  // Soglie: fine lettera >= 2 unita' di silenzio, spazio >= 5 unita'.
  void keyerFlushIfSilent(int unit) {
    if (!kIdle_) return;
    unsigned long silence = millis() - kLastElEndMs_;
    if (txCur_.length() && silence >= (unsigned long) (2 * unit)) {
      char c = decodeMorseChar(txCur_);
      if (c) txBuf_ += c;
      txCur_ = "";
    }
    if (!txCur_.length() && silence > (unsigned long) (5 * unit) && txBuf_.length() && !txBuf_.endsWith(" "))
      txBuf_ += " ";
    if (txBuf_.length() > ASSIST_TEXT_MAX) txBuf_ = txBuf_.substring(txBuf_.length() - ASSIST_TEXT_MAX);
  }

  // v2.40: lato UI del keyer - passa i parametri al task, raccoglie gli
  // elementi dalla coda, aggiorna l'indicatore e chiude lettere/parole.
  void keyerTick() {
    keyerEnsureTask();
    kUnitMs_ = 1200 / constrain(keyWpm_, 5, 40);
    kToneHz_ = toneHz_;
    kMode_ = keyMode_;
    kSwap_ = keySwap_;
    if (!kEnabled_) {
      M5.Speaker.setVolume(volume_);
      if (kQueue_) xQueueReset(kQueue_);
      kEnabled_ = true;
    }
    char c;
    while (kQueue_ && xQueueReceive(kQueue_, &c, 0) == pdTRUE) {
      txCur_ += c;
      if (txCur_.length() > 8) txCur_ = txCur_.substring(txCur_.length() - 8);   // sequenza assurda: non cresce
    }
    keying_ = kKeying_;
    keyerFlushIfSilent(kUnitMs_);
  }

  // v2.1x: scheda TX - oscillatore di pratica per paddle esterno (Libero,
  // comportamento di sempre) oppure una delle modalita' con bersaglio
  // (Esercizio/Frase/QSO sim., vedi switchTxMode()/evaluateTx()). NON
  // invia nulla via CAT/radio (vedi nota in testa al file).
  void drawTx(M5Canvas &canvas) {
    keyerTick();

    if (txAutoNextPending_ && (long) (millis() - txAutoNextAtMs_) >= 0) startNewTxTarget();
    if (txMode_ != TxMode::Free && txSessionActive_ && millis() - txSessionStartMs_ >= (unsigned long) durationSec_ * 1000UL) {
      // v2.1x: stessa durata a tempo della scheda Trainer (durationSec_,
      // Impostazioni) - fine sessione, torna in modo Libero.
      switchTxMode(TxMode::Free);
    }

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    // v2.1x: a y=104 (subito sotto la barra delle schede, tabY_=60/tabH_=40 ->
    // finisce a 100), bug di sovrapposizione con la barra schede gia'
    // corretto in precedenza (v2.08-RTOSexp7).
    Theme::drawFit(canvas, T("Paddle su Grove: G53=punto (dit), G54=linea (dah) - ", "Paddle on Grove: G53=dot (dit), G54=dash (dah) - ") +
                       String(keyModeLabel(keyMode_)) + (keySwap_ ? T(", invertito", ", reversed") : ""),
                       20, 104, lastW_ - 40);   // v2.29

    // ---- selettore modalita' (4 bottoni) - richiesta esplicita dell'utente
    // (01/12/2026): Libera / Eco (nota o serie) / Frase (da inviare col
    // paddle) / QSO simulato.
    drawTxModeBtn(canvas, txModeFreeX_, txModeFreeY_,   T("Libero", "Free"),    txMode_ == TxMode::Free);
    drawTxModeBtn(canvas, txModeEchoX_, txModeEchoY_,   T("Esercizio", "Exercise"), txMode_ == TxMode::Echo);
    drawTxModeBtn(canvas, txModePhraseX_, txModePhraseY_, T("Frase", "Phrase"),     txMode_ == TxMode::Phrase);
    drawTxModeBtn(canvas, txModeQsoX_, txModeQsoY_,    "QSO sim.",  txMode_ == TxMode::Qso);

    if (txMode_ != TxMode::Free) {
      if (txMode_ != TxMode::Phrase) {
        // "Riascolta": nascosto in modo Frase - li' il testo e' mostrato
        // (non suonato), si copia a vista e si invia, non c'e' nulla da
        // riascoltare.
        canvas.fillRoundRect(txListenX_, txListenY_, txListenW_, txListenH_, 8, Theme::COL_ACCENT_DIM);
        KeyNav::add(txListenX_, txListenY_, txListenW_, txListenH_);   // v2.28
        canvas.setTextColor(Theme::COL_ACCENT);
        canvas.setTextSize(Theme::TXT_BODY);
        canvas.drawString(T("Riascolta", "Replay"), txListenX_ + 14, txListenY_ + 10);
      }

      canvas.fillRoundRect(txSkipX_, txListenY_, txSkipW_, txListenH_, 8, Theme::COL_SIDEBAR_BG);
      KeyNav::add(txSkipX_, txListenY_, txSkipW_, txListenH_);   // v2.28
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_BODY);
      const char *skipLabel = (txMode_ == TxMode::Phrase) ? T("Nuova frase", "New phrase")
                             : (txMode_ == TxMode::Qso)    ? T("Salta passo", "Skip step")
                                                            : T("Nuovo bersaglio", "New target");
      canvas.drawString(skipLabel, txSkipX_ + 14, txListenY_ + 10);

      canvas.setTextSize(Theme::TXT_BODY);
      if (txResultShown_) {
        canvas.setTextColor(txLastCorrect_ ? Theme::COL_OK : Theme::COL_ERR);
        String msg;
        if (txLastCorrect_) {
          msg = (txMode_ == TxMode::Qso && txQsoJustCompleted_) ? T("Corretto - QSO completato!", "Correct - QSO completed!") : T("Corretto!", "Correct!");
          if (txMode_ != TxMode::Qso) msg += T("  Era: ", "  It was: ") + txExpect_;
        } else {
          msg = T("Non proprio: attesa \"", "Not quite: expected \"") + txExpect_ + T("\", hai inviato \"", "\", you sent \"") + txLastGot_ + "\"";
        }
        Theme::drawWrap(canvas, msg, 20, txStatusY_, lastW_ - 40, 30);   // v2.29
      } else if (txWaitingSend_) {
        canvas.setTextColor(Theme::COL_OK);
        String hint = (txMode_ == TxMode::Echo)
                        ? T("Tocca a te - invia col paddle quello che hai sentito, poi Valuta", "Your turn - send with the paddle what you heard, then Evaluate")
                        : T("Invia col paddle: ", "Send with the paddle: ") + txExpect_;
        Theme::drawWrap(canvas, hint, 20, txStatusY_, lastW_ - 40, 30);   // v2.29
      } else {
        canvas.setTextColor(Theme::COL_TEXT_DIM);
        canvas.drawString(T("Ascolta...", "Listen..."), 20, txStatusY_);
      }

      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      long remain = (long) durationSec_ - (long) ((millis() - txSessionStartMs_) / 1000);
      if (remain < 0) remain = 0;
      String info2 = String(remain) + T("s rimanenti  -  OK:", "s left  -  OK:") + String(txSessCorrect_) + "  ER:" + String(txSessWrong_) +
                     "  -  " + String(curTxChar()) + "/" + String(curTxEff()) + " WPM";
      if (txMode_ == TxMode::Qso) info2 += T("  -  passo ", "  -  step ") + String(txQsoStep_ + 1) + "/3";
      if (autoSpeed_) info2 += "  (auto)";
      // v2.1x: 34px sotto la riga di stato (prima 26, richiesta esplicita
      // "diamo piu' spazio tra le righe" estesa a tutte le schermate).
      Theme::drawFit(canvas, info2, 20, txStatusY_ + (narrow_ ? 62 : 34), lastW_ - 40);   // v2.29
    }

    // v2.40: regolazioni velocita' keyer e tono (sempre visibili, anche in Libero)
    drawTxStepper(canvas, txSpdX_, String(keyWpm_) + " WPM");
    drawTxStepper(canvas, txToneX_, String(toneHz_) + " Hz");

    canvas.fillRoundRect(txOnAirX_, txOnAirY_, txOnAirW_, txOnAirH_, 10, keying_ ? Theme::COL_ERR : Theme::COL_SIDEBAR_BG);
    canvas.setTextColor(keying_ ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    Theme::drawFit(canvas, keying_ ? T("IN TRASMISSIONE", "TRANSMITTING") : T("fermo", "idle"), txOnAirX_ + 12, txOnAirY_ + 20, txOnAirW_ - 20);

    if (txMode_ != TxMode::Free && txWaitingSend_) {
      canvas.fillRoundRect(txEvalX_, txOnAirY_, txEvalW_, txOnAirH_, 10, Theme::COL_ACCENT);
      KeyNav::add(txEvalX_, txOnAirY_, txEvalW_, txOnAirH_);   // v2.28
      canvas.setTextColor(Theme::COL_BG);
      canvas.drawString(T("Valuta", "Evaluate"), txEvalX_ + 40, txOnAirY_ + 20);
    }

    canvas.fillRoundRect(txClearX_, txOnAirY_, txClearW_, txOnAirH_, 10, Theme::COL_SIDEBAR_BG);
    KeyNav::add(txClearX_, txOnAirY_, txClearW_, txOnAirH_);   // v2.28
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString(T("Cancella", "Clear"), txClearX_ + 30, txOnAirY_ + 20);

    canvas.setTextColor(Theme::COL_RX);
    canvas.setTextSize(Theme::TXT_BODY);
    String shown = txBuf_ + (txCur_.length() ? (" [" + txCur_ + "]") : "");
    drawWrapped(canvas, shown, 20, txTextY_, canvas.width() - 40, 10);
  }

  // v2.40: breve bip al nuovo tono, per sentirlo subito mentre lo si regola
  void previewTone() {
    if (kKeying_) return;   // si sta manipolando: non disturbare
    M5.Speaker.setVolume(volume_);
    M5.Speaker.tone((float) toneHz_, 120);
  }

  // v2.40: gruppo [-] valore [+] della scheda TX
  void drawTxStepper(M5Canvas &canvas, int x, const String &value) {
    int y = txStepY_;
    int px = x + txStepBtnW_ + txStepValW_;
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.fillRoundRect(x, y, txStepBtnW_, txStepH_, 8, Theme::COL_ACCENT_DIM);
    canvas.fillRoundRect(px, y, txStepBtnW_, txStepH_, 8, Theme::COL_ACCENT_DIM);
    KeyNav::add(x, y, txStepBtnW_, txStepH_);
    KeyNav::add(px, y, txStepBtnW_, txStepH_);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.drawString("-", x + txStepBtnW_ / 2 - canvas.textWidth("-") / 2, y + 10);
    canvas.drawString("+", px + txStepBtnW_ / 2 - canvas.textWidth("+") / 2, y + 10);
    canvas.drawRoundRect(x + txStepBtnW_ + 4, y, txStepValW_ - 8, txStepH_, 8, Theme::COL_TEXT_DIM);
    canvas.setTextColor(Theme::COL_TEXT);
    int tw = canvas.textWidth(value);
    int vx = x + txStepBtnW_ + (txStepValW_ - tw) / 2;
    if (tw > txStepValW_ - 16) vx = x + txStepBtnW_ + 8;
    Theme::drawFit(canvas, value, vx, y + 10, txStepValW_ - 16);
  }

  void drawTxModeBtn(M5Canvas &canvas, int x, int y, const char *label, bool active) {
    canvas.fillRoundRect(x, y, txModeW_, txModeH_, 8, active ? Theme::COL_OK : Theme::COL_SIDEBAR_BG);
    KeyNav::add(x, y, txModeW_, txModeH_);   // v2.28
    canvas.setTextColor(active ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    Theme::drawFit(canvas, label, x + 14, y + 10, txModeW_ - 24);
  }

  // ---- modalita' TX (v2.1x) - vedi commento sui membri txMode_ ecc.

  int curTxChar() const { return txSessionActive_ ? txSessChar_ : charWpm_; }
  int curTxEff()  const { return txSessionActive_ ? txSessEff_  : effWpm_; }

  // v2.1x: nominativo proprio per Frase/QSO - fallback generico se non
  // ancora impostato in Impostazioni (cfg_.callsign vuoto di default).
  String myCallForTx() const {
    return cfg_.callsign.length() > 0 ? cfg_.callsign : String("NOCALL");
  }

  void switchTxMode(TxMode m) {
    if (txMode_ == m) return;   // gia' attivo: un nuovo tocco non deve riavviare la sessione
    txMode_ = m;
    txBuf_ = ""; txCur_ = "";
    txAutoNextPending_ = false;
    txResultShown_ = false;
    txWaitingSend_ = false;
    txQsoStep_ = 0; txQsoCall_ = ""; txQsoJustCompleted_ = false;
    if (m == TxMode::Free) {
      txSessionActive_ = false;
      txTarget_ = ""; txExpect_ = "";
    } else {
      txSessionActive_ = true;
      txSessionStartMs_ = millis();
      txSessCorrect_ = 0; txSessWrong_ = 0;
      txStreakCorrect_ = 0; txWrongStreak_ = 0;
      txSessBaseChar_ = charWpm_; txSessBaseEff_ = effWpm_;
      txSessChar_ = charWpm_; txSessEff_ = effWpm_;
      startNewTxTarget();
    }
  }

  // v2.1x: frase casuale per la modalita' "Frase" - PORTATO da
  // txMakeTarget(4) della Cardputer, placeholder MYCALL sostituito col
  // nominativo proprio.
  String generateTxPhrase() {
    String t = kTxPhrases[random(0, kTxPhraseCount)];
    t.replace("MYCALL", myCallForTx());
    return t;
  }

  void startNewTxTarget() {
    txAutoNextPending_ = false;
    txResultShown_ = false;
    txQsoJustCompleted_ = false;
    txBuf_ = ""; txCur_ = "";
    if (txMode_ == TxMode::Qso) {
      // v2.1x: simulazione QSO completa - PORTATO da runTxSession()
      // txMode==5 della Cardputer (OLR_Suite_v2.8.ino righe ~10806-10816),
      // richiesta esplicita dell'utente ("la piu' divertente"): 3 passi
      // (chiamata CQ, scambio rapporti 5NN, saluti finali), la controparte
      // simulata "trasmette" (suonata in CW, da copiare ad orecchio) e
      // l'utente invia la risposta col paddle (testo d'aiuto mostrato,
      // come il testo da copiare non fa).
      String my = myCallForTx();
      if (txQsoCall_.length() == 0) txQsoCall_ = generateCallsign();
      String say;
      if (txQsoStep_ == 0) {
        say = "CQ CQ DE " + txQsoCall_ + " " + txQsoCall_ + " K";
        txExpect_ = txQsoCall_ + " DE " + my + " K";
      } else if (txQsoStep_ == 1) {
        say = my + " DE " + txQsoCall_ + " UR 5NN 5NN K";
        txExpect_ = txQsoCall_ + " DE " + my + " R 5NN K";
      } else {
        say = "R TU 73 DE " + txQsoCall_ + " SK";
        txExpect_ = "73 DE " + my + " SK";
      }
      txTarget_ = say;
      playTxAudio(say);
      txWaitingSend_ = true;
    } else if (txMode_ == TxMode::Phrase) {
      // Testo da copiare - PORTATO da txMode==4 della Cardputer: NON
      // suonato, si legge a schermo e si invia col paddle.
      txTarget_ = generateTxPhrase();
      txExpect_ = txTarget_;
      txWaitingSend_ = true;
    } else {
      // Echo (nota o serie) - stessa generazione (mode_/categorie/custom)
      // della scheda Trainer.
      txTarget_ = generateSequence();
      txExpect_ = txTarget_;
      playTxAudio(txTarget_);
      txWaitingSend_ = true;
    }
  }

  // Riascolta manualmente l'ultimo bersaglio/messaggio (bottone
  // "Riascolta") - non disponibile in modo Frase, vedi drawTx()/onTouchTx().
  void playTxTarget() {
    if (txTarget_.length() == 0) return;
    playTxAudio(txTarget_);
    txBuf_ = ""; txCur_ = "";
    txWaitingSend_ = true;
    txResultShown_ = false;
  }

  // v2.1x: sintesi CW di un messaggio (bersaglio Echo, o "trasmissione"
  // della controparte simulata in QSO) - stessa formula Farnsworth di
  // playSequence()/la vecchia playTxTarget(), estesa a gestire gli SPAZI
  // tra le parole (necessari per i messaggi QSO, mai presenti nei
  // bersagli Echo) con una pausa di 7 unita' (convenzione PARIS).
  void playTxAudio(const String &msg) {
    if (msg.length() == 0) return;
    keyerDisable();   // v2.40: il keyer riparte da solo al prossimo drawTx()
    int chUsed = curTxChar();
    int effUsed = curTxEff();
    if (mode_ == CwMode::Koch) {
      int kw = max(5, chUsed / 2);
      if (effUsed > kw) effUsed = kw;
    }
    float dit = 1200.0f / chUsed;
    float ta = dit;
    if (effUsed < chUsed) ta = (60000.0f / effUsed - 31.0f * dit) / 19.0f;
    if (ta < dit) ta = dit;
    uint32_t letterGap = (uint32_t) (3.0f * ta + 0.5f);
    uint32_t wordGap = (uint32_t) (7.0f * ta + 0.5f);

    M5.Speaker.setVolume(volume_);
    for (size_t i = 0; i < msg.length(); i++) {
      char c = (char) toupper(msg[i]);
      if (c == ' ') { delay(wordGap); continue; }
      const char *pattern = morsePattern(c);
      if (!pattern) continue;
      for (int k = 0; pattern[k] != '\0'; k++) {
        int dur = (pattern[k] == '.') ? (int) dit : (int) (dit * 3);
        M5.Speaker.tone((float) toneHz_, (uint32_t) dur);   // v2.40: tono impostabile
        delay(dur + (int) dit);
      }
      delay(letterGap);
    }
  }

  // v2.1x: valutazione dell'invio - PORTATO da txRegister() della Cardputer
  // (OLR_Suite_v2.8.ino righe ~10539-10563): confronto normalizzato
  // (maiuscolo, senza spazi, come txNorm()) per Echo/Frase, confronto
  // "contiene" (nominativi/5NN/73, come txMode==5 della Cardputer, righe
  // ~10842-10848) per QSO - la risposta reale puo' avere piccole varianti
  // di formato. Poi la stessa auto-velocita' per streak (10 corrette di
  // fila -> +2 WPM, tetto 50; 2 errate di fila -> -1 WPM, pavimento alla
  // velocita' di partenza della sessione).
  void evaluateTx() {
    if (!txWaitingSend_) return;
    String got = txBuf_; got.toUpperCase(); got.replace(" ", ""); got.trim();
    bool ok;
    if (txMode_ == TxMode::Qso) {
      String my = myCallForTx(); my.toUpperCase();
      String callN = txQsoCall_; callN.toUpperCase();
      if (txQsoStep_ == 0)      ok = got.indexOf(callN) >= 0 && got.indexOf(my) >= 0;
      else if (txQsoStep_ == 1) ok = got.indexOf(callN) >= 0 && got.indexOf(my) >= 0 && got.indexOf("5NN") >= 0;
      else                      ok = got.indexOf(my) >= 0 && got.indexOf("73") >= 0;
    } else {
      String exp = txExpect_; exp.toUpperCase(); exp.replace(" ", ""); exp.trim();
      ok = got.equals(exp) && got.length() > 0;
    }
    txLastCorrect_ = ok;
    txLastGot_ = txBuf_;
    txResultShown_ = true;
    txWaitingSend_ = false;

    if (txLastCorrect_) {
      txSessCorrect_++;
      txStreakCorrect_++;
      txWrongStreak_ = 0;
      if (autoSpeed_ && txStreakCorrect_ >= 10 && txSessChar_ < 50) {
        txSessChar_ = min(50, txSessChar_ + 2);
        txStreakCorrect_ = 0;
      }
    } else {
      txSessWrong_++;
      txStreakCorrect_ = 0;
      txWrongStreak_++;
      M5.Speaker.tone(200, 200);
      if (autoSpeed_ && txWrongStreak_ >= 2) {
        txWrongStreak_ = 0;
        if (txSessChar_ > txSessBaseChar_) txSessChar_--;
      }
    }
    txSessEff_ = constrain(txSessBaseEff_ + (txSessChar_ - txSessBaseChar_), 3, txSessChar_);

    if (txMode_ == TxMode::Qso && txLastCorrect_) {
      txQsoStep_++;
      if (txQsoStep_ >= 3) {
        txQsoJustCompleted_ = true;
        txQsoStep_ = 0;
        txQsoCall_ = "";
      }
    }

    txAutoNextPending_ = true;
    txAutoNextAtMs_ = millis() + (txLastCorrect_ ? 900 : 1300);   // un po' piu' lungo della RX: c'e' da rileggere cosa si e' inviato
  }

  // 03/12/2026: PORTATO da radioService()/applyDecoderSettings() del
  // Cardputer - mancava del tutto sul Tab5: il decoder restava sempre a
  // 600 Hz "vicino" (finestra 450-750 Hz) anche con pitch della radio
  // diverso o radio in SSB, dove il Cardputer passa in ricerca automatica.
  void radioDecoderSync() {
    unsigned long now = millis();
    bool fromRadio = cwassist::source() != cwassist::SRC_MIC;
    if (fromRadio && radio_ && radio_->isConnected()) {
      if (now - lastModePollMs_ >= 1000) { lastModePollMs_ = now; radio_->requestMode(); }
      if (now - lastPitchPollMs_ >= 5000 || (radio_->cwPitchHz() == 0 && now - lastPitchPollMs_ >= 1500)) {
        lastPitchPollMs_ = now;
        radio_->requestCwPitch();
      }
    }
    bool demo = cwassist::demoActive();
    DecLock lk(decMux_);
    float p = (!demo && fromRadio && radio_ && radio_->cwPitchHz() > 0) ? (float) radio_->cwPitchHz() : 600.0f;
    decoder_.setPitch(p);
    int m = userToneMode_;
    if (m == cwdec::Decoder::TONE_NEAR && !demo) {
      if (!fromRadio) m = cwdec::Decoder::TONE_AUTO;   // microfono: tono piu' forte
      else if (radio_ && radio_->modeCode() >= 0 && !radio_->modeIsCw()) m = cwdec::Decoder::TONE_AUTO;
    }
    if (m != decoder_.toneMode()) decoder_.setToneMode(m);

    if (now - lastDiagMs_ >= 1000) {
      uint32_t pk = radio_ ? radio_->netAudioPackets() : 0;
      uint32_t ps = cwassist::diagPushed();
      diagPktRate_ = (int) (pk - diagPktPrev_);
      diagSampleRate_ = (int) (ps - diagPushPrev_);
      diagPktPrev_ = pk; diagPushPrev_ = ps;
      lastDiagMs_ = now;
    }
  }

  struct DecLock {
    SemaphoreHandle_t m;
    explicit DecLock(SemaphoreHandle_t x) : m(x) { if (m) xSemaphoreTake(m, portMAX_DELAY); }
    ~DecLock() { if (m) xSemaphoreGive(m); }
  };

  static void decTaskEntry(void *arg) { static_cast<CwPanel *>(arg)->decTaskBody(); }
  void decTaskBody() {
    int16_t buf[256];
    char out[64];
    for (;;) {
      if (decRun_) {
        DecLock lk(decMux_);
        int n, guard = 0;
        while (guard++ < 64 && (n = cwassist::pull(buf, sizeof(buf) / sizeof(buf[0]))) > 0) {
          // v2.1x: mentre si trasmette (0x17) non si processa l'audio (sidetone)
          if (!cwTx_.muted()) decoder_.process(buf, n);
        }
        int k = decoder_.read(out, sizeof(out));
        for (int i = 0; i < k; i++) {
          if (decOutW_ - decOutR_ < sizeof(decOut_)) { decOut_[decOutW_ % sizeof(decOut_)] = out[i]; decOutW_ = decOutW_ + 1; }
        }
      }
      vTaskDelay(pdMS_TO_TICKS(10));
    }
  }
  void ensureDecTask() {
    if (!decMux_) decMux_ = xSemaphoreCreateMutex();
    if (!decTask_) xTaskCreatePinnedToCore(decTaskEntry, "cwdec", 8192, this, 2, &decTask_, 0);
  }

  // v2.37: sorgente scelta in automatico dallo stato della radio (richiesta dell'utente):
  // nessuna connessione -> microfono, CAT via cavo -> USB, CAT via WiFi -> WiFi. Si applica
  // solo quando lo stato della connessione CAMBIA (e a ascolto fermo): una scelta fatta a
  // mano col tasto "Sorgente" resta valida finche' la radio non si collega/scollega.
  int lastLinkState_ = -1;   // -1 mai visto, 0 nessuna, 1 USB, 2 WiFi
  void autoPickSource() {
    int st = 0;
    if (radio_ && radio_->isConnected()) st = (strcmp(radio_->transportName(), "USB") == 0) ? 1 : 2;
    if (st == lastLinkState_) return;
    lastLinkState_ = st;
    if (assistOn_ || cwassist::demoActive()) return;   // ascolto in corso: non si tocca
    cwassist::setSource(st == 1 ? cwassist::SRC_USB : st == 2 ? cwassist::SRC_WIFI : cwassist::SRC_MIC);
  }

  void pumpAssist() {
    autoPickSource();   // v2.37
    cwTx_.pump();   // v2.1x: la TX avanza anche se l'ascolto e' spento (assistOn_ false)
    if (!assistOn_) { decRun_ = false; lastPumpMs_ = 0; }
    if (assistOn_) {
      ensureDecTask();
      if (!decoderInit_) { DecLock lk(decMux_); decoder_.begin(8000.0f, 600.0f, charWpm_); decoderInit_ = true; }
      radioDecoderSync();
      decRun_ = true;
      // 03/12/2026: l'audio lo processa decTaskBody(); qui solo i caratteri pronti
      bool got = false;
      while (decOutR_ != decOutW_) {
        char c = decOut_[decOutR_ % sizeof(decOut_)];
        decOutR_ = decOutR_ + 1;
        cwSmart_.feedChar(c, assistText_, assistAttr_);
        lastRxCharMs_ = millis();
        got = true;
      }
      // diagnostica: giro UI piu' lungo nell'ultimo secondo (era la causa dei pezzi persi)
      unsigned long nowMs = millis();
      if (lastPumpMs_) { uint32_t g = nowMs - lastPumpMs_; if (g > gapMax_) gapMax_ = g; }
      lastPumpMs_ = nowMs;
      if (nowMs - gapWinMs_ >= 1000) { gapMaxShown_ = gapMax_; gapMax_ = 0; gapWinMs_ = nowMs; }
      if (got) {
        if (assistText_.length() > ASSIST_TEXT_MAX) {
          int cut = assistText_.length() - ASSIST_TEXT_MAX;
          assistText_ = assistText_.substring(cut);
          assistAttr_ = assistAttr_.substring(cut);
        }
      }
    }
    // v2.1x: proposta della macro successiva dal contesto del QSO - va
    // aggiornata anche senza ascolto attivo (es. dopo una mia TX, per
    // proporre "ripeti CQ" dopo qualche secondo di silenzio).
    bool txIdle = !cwTx_.busy() && cwTx_.queuedChars() == 0;
    cwSmart_.updateProposal(txIdle, lastRxCharMs_, cwTx_.lastTxEndMs());
  }

  void toggleAssist() {
    if (assistOn_) { decRun_ = false; { DecLock lk(decMux_); cwassist::demoSet(false, nullptr, 600.0f); } cwassist::stop(); assistOn_ = false; return; }
    // v2.08-RTOSexp23: reinizializza il decoder ad OGNI "Avvia", non solo alla primissima
    // volta (decoderInit_ restava vero per tutto l'avvio del firmware) - una stima di
    // velocita'/pause imparata male durante un ascolto rumoroso (tipicamente il microfono)
    // restava "sporca" anche cambiando sorgente o ripetendo la prova, finche' non si
    // riavviava il Tab5. Vedi anche "Pulisci testo" (stesso reset, senza dover fermare
    // l'ascolto).
    { DecLock lk(decMux_); decoder_.begin(8000.0f, 600.0f, charWpm_); }
    decoderInit_ = true;
    assistOn_ = cwassist::start(cwassist::source());
  }

  // Cicla WiFi -> USB -> Microfono -> WiFi... L'opzione USB viene saltata
  // se l'ultima connessione non ha trovato l'interfaccia audio della radio
  // (cwassist::usbAvailable(), v2.xx) - niente da mostrare se non c'e'.
  void toggleSource() {
    cwassist::Source cur = cwassist::source();
    cwassist::Source next = (cur == cwassist::SRC_WIFI) ? cwassist::SRC_USB
                           : (cur == cwassist::SRC_USB)  ? cwassist::SRC_MIC
                                                          : cwassist::SRC_WIFI;
    // 04/12/2026: l'opzione USB non si salta piu' - prima spariva dal ciclo se la radio
    // non era (ancora) collegata via cavo, e l'utente non aveva modo di sceglierla.
    // Il pannello spiega cosa manca (vedi riga di diagnostica USB).
    if (assistOn_) assistOn_ = cwassist::start(next); // cambia sorgente "a caldo"
    else cwassist::setSource(next); // solo memorizzata, l'hardware parte al prossimo Avvia
  }

  // 03/12/2026: Demo come sul Cardputer - CW sintetico (22 WPM, rumore,
  // evanescenza, lieve irregolarita') mandato direttamente al decoder senza
  // passare da microfono/radio. Se la demo decodifica bene, il decoder e'
  // a posto e il problema e' nell'audio in ingresso.
  void toggleDemo() {
    bool on = !cwassist::demoActive();
    if (on && !assistOn_) assistOn_ = cwassist::start(cwassist::source());
    if (on && !assistOn_) return;   // ascolto non avviabile (es. microfono)
    DecLock lk(decMux_);
    cwassist::demoSet(on, cfg_.callsign.c_str(), 600.0f);
    decoder_.begin(8000.0f, 600.0f, charWpm_);
    assistText_ = ""; assistAttr_ = ""; cwSmart_.reset();
  }

  void cycleToneMode() {
    userToneMode_ = (userToneMode_ + 1) % 3;   // 03/12/2026: scelta utente; quella effettiva la decide radioDecoderSync()
    DecLock lk(decMux_);
    decoder_.setToneMode(userToneMode_);
  }

  void adjSens(int d) {
    DecLock lk(decMux_);
    decoder_.setSens(decoder_.sens() + d);
  }

  // ---- Generazione sequenza per modalita' (v1.97) ----

  void ensureCategory() {
    bool any = false;
    for (int i = 0; i < 4; i++) if (catEnabled_[i]) any = true;
    if (!any) catEnabled_[0] = true; // come ensureSomethingEnabled() sulla Cardputer: fallback Lettere
  }

  String generateKoch() {
    String out;
    for (int i = 0; i < 5; i++) {
      int idx = (random(0, 3) == 0) ? kochLevel_ - 1 : random(0, kochLevel_); // il carattere nuovo esce piu' spesso
      out += kKochOrder[idx];
    }
    return out;
  }

  String generateStandard() {
    ensureCategory();
    int valid[kItemCount], n = 0;
    for (int i = 0; i < kItemCount; i++) if (catEnabled_[kItems[i].cat]) valid[n++] = i;
    if (n == 0) return "K";
    return String(kItems[valid[random(0, n)]].text);
  }

  String generateGroups5() {
    ensureCategory();
    int valid[kItemCount], n = 0;
    for (int i = 0; i < kItemCount; i++) if (catEnabled_[kItems[i].cat] && !kItems[i].isWord) valid[n++] = i;
    if (n == 0) for (int i = 0; i < 26; i++) valid[n++] = i; // fallback: lettere A-Z
    String out;
    for (int g = 0; g < 5; g++) out += String(kItems[valid[random(0, n)]].text);
    return out;
  }

  String generateCallsign() {
    String out = kCallPrefixes[random(0, kCallPrefixCount)];
    out += String((int) random(0, 10));
    int n = random(2, 4); // 2 o 3 lettere di suffisso
    for (int i = 0; i < n; i++) out += (char) ('A' + random(0, 26));
    return out;
  }

  String generateSequence() {
    // v1.98: "Caratteri custom" - PORTATO da selectNewTarget() della
    // Cardputer (OLR_Suite_v2.8.ino, riga ~11034): se attivo vince su
    // Caratteri/Gruppi-5/Nominativi, MAI su Koch (stessa priorita').
    if (mode_ != CwMode::Koch && useCustomChars_ && customChars_.length() > 0)
      return String(customChars_[random(0, customChars_.length())]);
    switch (mode_) {
      case CwMode::Standard:  return generateStandard();
      case CwMode::Groups5:   return generateGroups5();
      case CwMode::Callsigns: return generateCallsign();
      case CwMode::Koch:
      default:                return generateKoch();
    }
  }

  // v2.1x: velocita' EFFETTIVAMENTE in uso in questo momento - durante una
  // sessione a tempo (sessionActive_) e' sessChar_/sessEff_ (che l'auto-
  // velocita' di checkAnswer() puo' aver spostato da charWpm_/effWpm_),
  // altrimenti sono le impostazioni base della scheda Impostazioni. Stesso
  // ruolo di curChar()/curEff() sulla Cardputer.
  int curChar() const { return sessionActive_ ? sessChar_ : charWpm_; }
  int curEff()  const { return sessionActive_ ? sessEff_  : effWpm_; }

  // v1.97: velocita' effettiva (Farnsworth) - stessa formula di
  // playMorseCore() sulla Cardputer: gli elementi dentro una lettera
  // restano alla velocita' "carattere", solo le pause tra lettere si
  // allungano fino a raggiungere la velocita' "effettiva" impostata.
  int unitMs() { return 1200 / curChar(); } // durata del punto, standard PARIS

  // v2.1x: tasto "Ascolta" - avvia una NUOVA sessione a tempo se non ce n'e'
  // gia' una in corso (azzera OK/ER/velocita' di sessione, PORTATO da
  // startTraining() della Cardputer), altrimenti si limita a far ripartire
  // l'ascolto (tocco manuale durante una sessione gia' avviata) senza
  // toccare le statistiche accumulate.
  void startOrReplaySequence() {
    if (!sessionActive_) {
      sessionActive_ = true;
      sessionStartMs_ = millis();
      sessCorrect_ = 0; sessWrong_ = 0;
      streakCorrect_ = 0; wrongStreak_ = 0;
      sessBaseChar_ = charWpm_; sessBaseEff_ = effWpm_;
      sessChar_ = charWpm_; sessEff_ = effWpm_; sessPeak_ = charWpm_;
    }
    playSequence();
  }

  void playSequence() {
    autoNextPending_ = false;   // v2.1x: un nuovo "Ascolta" manuale annulla un auto-continua in sospeso
    sequence_ = generateSequence();
    resultShown_ = false;

    int chUsed = curChar();
    int effUsed = curEff();
    if (mode_ == CwMode::Koch) { // Koch: caratteri veloci, pause ampie (come sulla Cardputer)
      int kw = max(5, chUsed / 2);
      if (effUsed > kw) effUsed = kw;
    }
    float dit = 1200.0f / chUsed;
    float ta = dit;
    if (effUsed < chUsed) ta = (60000.0f / effUsed - 31.0f * dit) / 19.0f;
    if (ta < dit) ta = dit;
    uint32_t letterGap = (uint32_t) (3.0f * ta + 0.5f);

    M5.Speaker.setVolume(volume_); // v1.97: prima non veniva mai chiamato -> audio al volume di default
    for (size_t i = 0; i < sequence_.length(); i++) {
      playMorseChar(sequence_[i]);
      delay(letterGap);
    }

    // v2.1x: il "cursore" va DIRETTAMENTE nell'inserimento della lettera
    // ascoltata appena finisce l'audio - richiesta esplicita dell'utente
    // ("se ogni volta devo cliccare perdo tempo"): niente piu' tocco
    // manuale sul campo risposta, ne' dopo "Ascolta" ne' dopo ogni ripresa
    // automatica dell'esercizio (checkAnswer() richiama questa stessa
    // funzione tramite autoNextPending_/drawTrainer()).
    if (customEditing_) { customEditing_ = false; TextInput::setTextEntryMode(false); }
    editing_ = true;
    buf_ = "";
    TextInput::setTextEntryMode(true);
  }

  void playMorseChar(char c) {
    const char *pattern = morsePattern((char) toupper(c));
    if (!pattern) return;
    int unit = unitMs();
    for (int i = 0; pattern[i] != '\0'; i++) {
      int dur = (pattern[i] == '.') ? unit : unit * 3;
      M5.Speaker.tone((float) toneHz_, (uint32_t) dur);   // v2.40: tono impostabile
      delay(dur + unit); // tono + pausa tra elementi (sempre 1 unita', mai allargata dal Farnsworth)
    }
  }

  static const char *morsePattern(char c) {
    switch (c) {
      case 'A': return ".-";     case 'B': return "-...";
      case 'C': return "-.-.";   case 'D': return "-..";
      case 'E': return ".";      case 'F': return "..-.";
      case 'G': return "--.";    case 'H': return "....";
      case 'I': return "..";     case 'J': return ".---";
      case 'K': return "-.-";    case 'L': return ".-..";
      case 'M': return "--";     case 'N': return "-.";
      case 'O': return "---";    case 'P': return ".--.";
      case 'Q': return "--.-";   case 'R': return ".-.";
      case 'S': return "...";    case 'T': return "-";
      case 'U': return "..-";    case 'V': return "...-";
      case 'W': return ".--";    case 'X': return "-..-";
      case 'Y': return "-.--";   case 'Z': return "--..";
      case '0': return "-----";  case '1': return ".----";
      case '2': return "..---";  case '3': return "...--";
      case '4': return "....-";  case '5': return ".....";
      case '6': return "-....";  case '7': return "--...";
      case '8': return "---..";  case '9': return "----.";
      case '.': return ".-.-.-"; case ',': return "--..--";
      case '?': return "..--..";  case '/': return "-..-.";
      default: return nullptr;
    }
  }

  // v2.1x: dopo aver valutato la risposta, l'esercizio ora CONTINUA da solo -
  // replica del meccanismo della Cardputer (submitAnswer(), OLR_Suite_v2.8.ino
  // righe ~11187-11236): la', dopo aver mostrato il feedback per una breve
  // pausa, si richiama subito selectNewTarget()+trainPhase=PH_LISTEN, che fa
  // ripartire l'ascolto del prossimo carattere senza un nuovo tocco su
  // "Ascolta". Segnalato dall'utente: "Quando un esercizio parte non
  // continua, premo Verifica e l'esercizio si ferma". Qui replicato SENZA il
  // delay() bloccante della Cardputer (vedi commento su autoNextPending_):
  // si programma solo il momento in cui il prossimo playSequence() scattera',
  // cosi' il feedback resta visibile a schermo per la stessa durata invece di
  // sparire subito dentro una chiamata bloccante.
  void checkAnswer() {
    // v2.1x: INVIO a vuoto = "ripeti" - PORTATO identico da submitAnswer()
    // della Cardputer ("if (u.length()==0) { trainPhase=PH_LISTEN; return; }"):
    // non conta come tentativo (ne' giusto ne' sbagliato), fa solo ripartire
    // subito l'ascolto, senza la pausa di feedback dell'esercizio continuo.
    if (buf_.length() == 0) {
      editing_ = false;
      TextInput::setTextEntryMode(false);
      playSequence();
      return;
    }
    editing_ = false;
    TextInput::setTextEntryMode(false);
    lastCorrect_ = buf_.equalsIgnoreCase(sequence_);
    resultShown_ = true;
    if (lastCorrect_) {
      streak_++;
      if (mode_ == CwMode::Koch && streak_ >= 3 && kochLevel_ < (int) strlen(kKochOrder)) {
        kochLevel_++;
        streak_ = 0;
        saveToCfg();   // v2.04: il progresso Koch e' un'impostazione come le altre, si ritrova al riavvio
      }
    } else {
      streak_ = 0;
      M5.Speaker.tone(200, 200);   // v2.1x: stesso avviso sonoro sull'errore della Cardputer (showFeedback())
    }

    // v2.1x: auto-velocita' + statistiche di sessione - PORTATO identico da
    // submitAnswer() della Cardputer (OLR_Suite_v2.8.ino righe ~11192-11217):
    // 10 risposte corrette di fila (streakCorrect_, indipendente da streak_
    // che serve solo al livello Koch) -> +2 WPM (tetto 50); 2 errate di fila
    // -> -1 WPM (pavimento sessBaseChar_, la velocita' di partenza). sessEff_
    // segue lo stesso scarto applicato a sessBaseEff_, come sulla Cardputer.
    if (sessionActive_) {
      if (lastCorrect_) {
        sessCorrect_++;
        streakCorrect_++;
        wrongStreak_ = 0;
        if (autoSpeed_ && streakCorrect_ >= 10 && sessChar_ < 50) {
          sessChar_ = min(50, sessChar_ + 2);
          streakCorrect_ = 0;
          if (sessChar_ > sessPeak_) sessPeak_ = sessChar_;
        }
      } else {
        sessWrong_++;
        streakCorrect_ = 0;
        wrongStreak_++;
        if (autoSpeed_ && wrongStreak_ >= 2) {
          wrongStreak_ = 0;
          if (sessChar_ > sessBaseChar_) sessChar_--;
        }
      }
      sessEff_ = constrain(sessBaseEff_ + (sessChar_ - sessBaseChar_), 3, sessChar_);
    }

    autoNextPending_ = true;
    autoNextAtMs_ = millis() + (lastCorrect_ ? 650 : 900);   // v2.1x: stessa durata di pausa della Cardputer
  }

  // v2.04: carica le impostazioni del Trainer da OlrConfig - chiamato una
  // sola volta, al primo onEnter() di questo pannello (cfg_ e' gia' stata
  // letta da SD dal setup() del .ino a quel punto).
  void loadFromCfg() {
    mode_ = (CwMode) constrain((int) cfg_.cwMode, 0, 3);
    kochLevel_ = constrain(cfg_.cwKochLevel, 2, (int) strlen(kKochOrder));
    charWpm_ = constrain(cfg_.cwCharWpm, 5, 40);
    effWpm_ = constrain(cfg_.cwEffWpm, 5, charWpm_);
    volume_ = constrain(cfg_.cwVolume, 20, 255);
    for (int c = 0; c < 4; c++) catEnabled_[c] = (cfg_.cwCatMask & (1 << c)) != 0;
    useCustomChars_ = cfg_.cwCustomOn;
    customChars_ = cfg_.cwCustomChars;
    // v2.1x: durata sessione/auto-velocita'/keyer paddle - vedi Impostazioni.
    durationSec_ = constrain(cfg_.cwDurationSec, 30, 600);
    autoSpeed_ = cfg_.cwAutoSpeed;
    keyMode_ = (uint8_t) constrain((int) cfg_.cwKeyMode, 0, 2);
    keySwap_ = cfg_.cwKeySwap;
    toneHz_ = constrain(cfg_.cwToneHz, 300, 1200);   // v2.40
    keyWpm_ = constrain(cfg_.cwKeyWpm, 5, 40);       // v2.40
  }

  // v2.04: riporta lo stato corrente in OlrConfig e salva su SD - chiamato
  // dopo ogni tocco che cambia un'impostazione del Trainer (vedi onTouchTrainer()/
  // onKeyCustom()/checkAnswer()).
  void saveToCfg() {
    cfg_.cwMode = (uint8_t) mode_;
    cfg_.cwKochLevel = kochLevel_;
    cfg_.cwCharWpm = charWpm_;
    cfg_.cwEffWpm = effWpm_;
    cfg_.cwVolume = volume_;
    uint8_t mask = 0;
    for (int c = 0; c < 4; c++) if (catEnabled_[c]) mask |= (1 << c);
    cfg_.cwCatMask = mask;
    cfg_.cwCustomOn = useCustomChars_;
    cfg_.cwCustomChars = customChars_;
    cfg_.cwDurationSec = durationSec_;    // v2.1x
    cfg_.cwAutoSpeed = autoSpeed_;        // v2.1x
    cfg_.cwKeyMode = keyMode_;            // v2.1x
    cfg_.cwKeySwap = keySwap_;            // v2.1x
    cfg_.cwToneHz = toneHz_;              // v2.40
    cfg_.cwKeyWpm = keyWpm_;              // v2.40
    configSave(cfg_);
  }
};
