// radio_icom705_link.h - adatta il motore icom705 (radio_icom705.h, portato
// dalla OLR Suite Cardputer) all'interfaccia comune RadioLink, cosi' i
// pannelli (Cluster, poi Log/Rotore) continuano a parlare solo con
// RadioLink senza sapere se sotto c'e' WiFi o USB.
//
// icom705:: e' un modulo "globale" (un solo collegamento alla volta, come
// sul Cardputer): questa classe e' pensata per essere istanziata una sola
// volta in OLR_Suite_Tab5.ino.
//
// L'indirizzo CI-V del 705 (0xA4 di default) e il nostro indirizzo
// controller (0xE0, "PC/software di terze parti") non fanno parte del
// trasporto icom705:: - li aggiungiamo qui per costruire/leggere i frame
// CI-V completi (FE FE <to> <from> <cmd> ... FD), esattamente come fa
// l'app Cardputer nel proprio .ino.
//
// v1.16 (20/11/2026): fotografia/ripristino completo della radio,
// AGGANCIATI ALLA CONNESSIONE, non al Doppler satellitare - richiesta
// esplicita dell'utente: "il salvataggio e ripristino dovrebbe essere
// automatico alla connessione e disconnessione della radio... a
// prescindere che io usa il Doppler o solo altre funzioni più leggere".
// Alla connessione (update() rileva icom705::ready() appena diventato
// vero) si fa una fotografia completa della radio (VFO selezionato E
// l'altro: frequenza, modo, filtro, toni; split) con una coda CI-V
// asincrona con conferma PORTATA dalla Cardputer (prima vissuta in
// sat_doppler.h, legata solo al Doppler - vedi quel file per la storia).
// Alla richiesta di disconnessione (requestDisconnect(), chiamata da
// Settings invece di disconnect()) si ripristina tutto e SI RILEGGE la
// radio per verificare, poi si chiude davvero la connessione - cosi'
// qualunque cosa sia stata fatta nel frattempo (Cluster, CW Assist,
// Doppler satellitare, Spettro...) non conta: alla disconnessione la
// radio torna al punto di origine. Se un punto di ripristino resta
// "dirty" da una sessione precedente (es. riavvio/crash a meta' sessione),
// la prossima connessione lo trova e non lo sovrascrive (la fotografia di
// quella sessione precedente e' ancora quella giusta da ripristinare) -
// nessuna UI dedicata necessaria, si risolve da solo alla prossima
// disconnessione vera. Vedi icomsnap:: in fondo al file.
#pragma once
#include "radio_link.h"
#include "radio_icom705.h"
#include <SD.h>
#include <math.h>
#include <string.h>
#include <time.h>

class Icom705Link; // avanti (icomsnap:: lo usa prima della sua definizione)

// ---------------------------------------------------------------------
//  icomsnap:: - fotografia/ripristino completo della radio, agganciati
//  al ciclo di vita della connessione (vedi commento in testa al file).
//  Implementazione completa dopo la classe Icom705Link (le funzioni qui
//  sotto sono dichiarate e usate dalla classe, definite piu' in basso -
//  stesso schema di forward-declare usato altrove nel progetto per le
//  dipendenze circolari tra un modulo e la sua "coda" asincrona).
// ---------------------------------------------------------------------
namespace icomsnap {
  inline void onConnected(Icom705Link &radio);      // appena connessi: fotografia (se non ce n'e' gia' una pendente)
  inline void pump(Icom705Link &radio);             // da chiamare ogni update(): avanza la coda CI-V
  inline bool requestRestore(Icom705Link &radio);   // true se ha avviato un ripristino (aspettare prima di disconnettere davvero)
  inline bool idle();                                // true se non c'e' nessuna fotografia/ripristino in corso
  inline bool restoring();                           // true durante il ripristino (per l'UI di Settings)
}

class Icom705Link : public RadioLink {
public:
  // cfg va già riempita con mode/ssid/wpass/ip/user/pass/audio prima di
  // chiamare begin() (vedi Config in radio_icom705.h).
  Icom705Link(uint8_t civAddr = 0xA4, uint8_t myAddr = 0xE0)
    : civAddr_(civAddr), myAddr_(myAddr) {}

  void setConfig(const icom705::Config &cfg) { cfg_ = cfg; }
  void setCivAddr(uint8_t a) { civAddr_ = a; }

  bool begin() override {
    if (icom705::busy()) return true; // già in corso/collegato
    return icom705::start(cfg_);
  }

  // disconnect() resta per uso interno/emergenza: chiude subito, SENZA
  // ripristinare nulla. I pannelli (Settings) devono chiamare
  // requestDisconnect() invece - vedi commento v1.16 in testa al file.
  void disconnect() { icom705::stop(); }

  // Chiede la disconnessione "vera": avvia il ripristino della fotografia
  // (se ce n'e' una) e chiude solo quando e' finito (o dopo un timeout di
  // sicurezza, in caso la radio sia sparita a meta' ripristino). Va
  // chiamata una volta sola; update() finisce il lavoro.
  void requestDisconnect() {
    if (pendingDisconnect_) return;
    if (icomsnap::requestRestore(*this)) {
      pendingDisconnect_ = true;
      disconnectReqMs_ = millis();
    } else {
      icom705::stop();
    }
  }
  // true mentre si aspetta la fine del ripristino prima di disconnettere
  // davvero (per l'UI di Settings: mostra "Ripristino in corso...").
  bool disconnecting() const { return pendingDisconnect_; }
  bool restoringSnapshot() const { return icomsnap::restoring(); }

  bool busy() const { return icom705::busy(); }
  int state() const { return icom705::g_state; }
  int lastError() const { return icom705::g_err; }
  const char *stateText() const { return icom705::stateText(icom705::g_state); }
  const char *errorText() const { return icom705::errText(icom705::g_err); }
  const char *transportName() const override {
    return cfg_.mode == icom705::MODE_USB ? "USB" : "WiFi";
  }

  // Audio USB per CW Assist (v2.xx): disponibile solo se collegati via USB
  // e se all'ultima connessione e' stata trovata l'interfaccia audio UAC
  // della radio (vedi blocco "AUDIO USB" in radio_icom705.h). cw_assist_
  // audio.h usa questi per mostrare/abilitare l'opzione "Sorgente: USB" e
  // per avviare/fermare davvero lo streaming isocrono.
  bool usbAudioAvailable() const { return icom705::usbAudioAvailable(); }
  bool usbAudioEnabled() const { return icom705::usbAudioEnabled(); }
  void requestUsbAudio(bool on) { icom705::requestUsbAudio(on); }
  uint32_t usbAudioSampleRateHz() const { return icom705::usbAudioSampleRateHz(); }
  const icom705::UsbAudDiag& usbAudioDiag() const { return icom705::usbAudioDiag(); }   // v2.32
  uint8_t  usbAudioChannels() const { return icom705::usbAudioChannels(); }   // v2.35
  uint16_t usbAudioMps() const { return icom705::usbAudioMps(); }
  int usbDevInfoCount() const { return icom705::usbDevInfoCount(); }                        // v2.33
  const icom705::UsbDevInfo& usbDevInfo(int i) const { return icom705::usbDevInfo(i); }

  void update() override {
    uint8_t f[icom705::CIV_MAX], len;
    while (icom705::recvCiv(f, len)) {
      // Frame completo: f[0]=FE f[1]=FE f[2]=to f[3]=from f[4]=cmd f[5..]=dati.
      // *** Bug trovato e corretto qui (v1.06): la versione precedente
      // controllava f[2] (l'indirizzo "to", sempre myAddr_=0xE0) invece di
      // f[4] (il comando vero) - frequencyHz() non si aggiornava mai da
      // una risposta/eco 0x03/0x05. Scoperto rileggendo questo file per
      // aggiungere i comandi scope qui sotto, corretto perche' a costo e
      // rischio zero (nessun'altra logica dipende dal valore vecchio). ***
      // v1.90: anche 0x00 = frequenza inviata spontaneamente dalla radio con
      // "CI-V Transceive" ON (default del 705) quando si gira la manopola:
      // prima frequencyHz() restava ferma al valore dell'ultima richiesta
      // esplicita. len >= 10: FE FE to from cmd + 5 byte BCD (prima >= 9,
      // un byte in meno di quelli poi letti da bcdToHz()).
      if (len >= 10 && (f[4] == 0x00 || f[4] == 0x03 || f[4] == 0x05)) { // frequenza (broadcast/risposta/eco)
        freqHz_ = bcdToHz(&f[5]);
        gotAnyFrame_ = true;
      } else if (len >= 7 && (f[4] == 0x04 || f[4] == 0x01)) {
        // v2.1x: modo (risposta a requestMode(), comando 0x04, oppure
        // broadcast spontaneo "CI-V Transceive" comando 0x01 quando si
        // cambia modo a mano sulla radio - stesso meccanismo gia' usato
        // sopra per la frequenza spontanea, comando 0x00) - richiesto
        // esplicitamente dall'utente per il Log ("se e' collegata una
        // radio il modo deve essere letto da li'"). f[5] = codice modo,
        // f[6] = filtro (non serve al Log, si ignora).
        const char *name = civModeToName(f[5]);
        if (name[0]) modeName_ = name;
        modeCode_ = f[5];   // 03/12/2026: codice grezzo per CW Assist (CW=03, CW-R=07)
        if (len >= 8 && f[6] >= 1 && f[6] <= 3) filter_ = f[6];   // v2.14: FIL1/2/3 per il pannello Waterfall
        gotAnyFrame_ = true;
      } else if (len >= 9 && f[4] == 0x14 && f[5] == 0x09) {
        // 03/12/2026 (CW Assist): pitch CW della radio (0x14 0x09, 0000-0255
        // BCD -> 300..900 Hz) - PORTATO da civParse() di cwassist.h
        // (Cardputer): il decoder cerca il tono vicino a questo valore.
        int lv = bcdMeter(&f[6]);
        int hz = 300 + (lv * 600 + 127) / 255;
        cwPitchHz_ = (hz + 2) / 5 * 5;
        gotAnyFrame_ = true;
      } else if (len >= 8 && f[4] == 0x16 && f[5] == 0x47) {
        // v2.1x: risposta/eco del break-in (0x16 0x47), sia alla query fatta
        // da requestCwBreakIn() sia a un cambio fatto da noi con
        // setCwBreakIn() - PORTATO da txBkinReply() di cwassist.h (civParse),
        // qui solo come cache: la logica "se spento lo forzo semi-attivo e
        // poi lo rimetto com'era" vive in cw_tx.h (CwTxEngine::pump()), non
        // qui, per non mischiare trasporto e logica applicativa.
        cwBkin_ = f[6];
        gotAnyFrame_ = true;
      } else if (len >= 10 && f[4] == 0x26 && f[5] == 0x00) {
        // v2.11 (Accordatore Loop): risposta alla lettura di modo/dati/
        // filtro del VFO selezionato (comando 0x26 0x00 - stesso comando
        // gia' usato da icomsnap:: per la fotografia/ripristino completo,
        // qui letto in parallelo per sapere in CHE modo era la radio prima
        // di forzare FM per l'accordo, e poterlo rimettere uguale dopo -
        // vedi requestModeSelRaw()/modeSelReady()/lastModeSel*() piu' sotto).
        modeSelCode_ = f[6]; modeSelData_ = f[7]; modeSelFil_ = f[8];
        modeSelValid_ = true;
        gotAnyFrame_ = true;
      } else if (len >= 9 && f[4] == 0x15 && f[5] == 0x12) {
        // v2.11 (Accordatore Loop): risposta/eco alla lettura del
        // meter ROS (comando 0x15 0x12) - vedi requestSwr()/swrReady()/
        // lastSwr() piu' sotto. f[6],f[7] = valore letto, 4 cifre BCD
        // (vedi bcdMeter() in fondo al file), f[8] = FD.
        swrRaw_ = bcdMeter(&f[6]);
        swrMs_ = millis();
        swrValid_ = true;
        gotAnyFrame_ = true;
      } else if (len >= 9 && f[4] == 0x14 && f[5] == 0x0A) {
        // v2.11: risposta/eco alla lettura/scrittura del livello di
        // potenza RF (comando 0x14 0x0A) - usato dall'accordatore per
        // salvare il livello prima di abbassarlo e ripristinarlo dopo.
        rfPowerLevel_ = bcdMeter(&f[6]);
        rfPowerLevelValid_ = true;
        gotAnyFrame_ = true;
      } else if (len >= 7 && f[4] == 0x1C && f[5] == 0x00) {
        // v2.11: eco/risposta al PTT (comando 0x1C 0x00) - f[6] = 0 RX, 1 TX.
        pttOn_ = (f[6] != 0);
        gotAnyFrame_ = true;
      } else if (len == 6 && (f[4] == 0xFB || f[4] == 0xFA)) {
        // ACK generico (buono/cattivo) - usato dall'accordatore per
        // sapere se il comando PTT/potenza e' stato accettato davvero.
        lastAckOk_ = (f[4] == 0xFB);
        lastAckMs_ = millis();
        gotAnyFrame_ = true;
      } else if (len >= 8 && f[4] == 0x16 && (f[5] == 0x12 || f[5] == 0x02 || f[5] == 0x22 || f[5] == 0x40)) {
        // v2.14 (barra radio del pannello Waterfall): AGC 1/2/3, preamp 0/1/2,
        // NB 0/1, NR 0/1 - risposte alle letture di requestFunc16().
        if (f[5] == 0x12) agc_ = f[6];
        else if (f[5] == 0x02) preamp_ = f[6];
        else if (f[5] == 0x22) nb_ = f[6];
        else nr_ = f[6];
        gotAnyFrame_ = true;
      } else if (len == 7 && f[4] == 0x0F) {
        split_ = (f[5] == 0x01) ? 1 : 0;   // v2.15: split (0x00 off, 0x01 on, 0x10-0x12 DUP)
        gotAnyFrame_ = true;
      } else if (len >= 12 && f[4] == 0x25 && f[5] == 0x01) {
        otherFreqHz_ = bcdToHz(&f[6]);     // v2.15: frequenza del VFO non selezionato
        gotAnyFrame_ = true;
      } else if (len == 7 && f[4] == 0x11) {
        att_ = f[5];   // v2.14: attenuatore 00 = OFF, 20 = 20 dB
        gotAnyFrame_ = true;
      } else if (len >= 9 && f[4] == 0x15 && f[5] == 0x02) {
        smeter_ = bcdMeter(&f[6]);   // v2.14: S-meter 0000-0241 (S9 = 120, S9+60 = 241)
        gotAnyFrame_ = true;
      } else if (len >= 3) {
        gotAnyFrame_ = true;
      }
      // Fan-out (v1.16): oltre al parsing "semplice" qui sopra, ogni frame
      // va anche a icomsnap:: (coda fotografia/ripristino), che non legge
      // mai direttamente da icom705::recvCiv() - e' una coda distruttiva a
      // un solo consumatore, e questo update() e' quel consumatore. I
      // frame scope (27 00) non arrivano mai qui: vengono intercettati e
      // consumati dentro icom705:: stesso (radio_icom705.h), quindi non
      // c'e' conflitto col loro consumo separato.
      pushFrame(f, len);
    }

    bool nowConn = icom705::ready();
    if (nowConn && !wasConnected_) {
      wasConnected_ = true;
      icomsnap::onConnected(*this);
      requestMode();   // v2.1x: modo attuale subito alla connessione, non solo al primo cambio manuale
      // 02/12/2026: FIX - requestFrequency() (poco sopra, comando CI-V 0x03)
      // esisteva gia' nel file ma non veniva chiamata da NESSUNA parte del
      // progetto (ne' qui ne' altrove) - frequencyHz() restava quindi ferma
      // al valore di default finche' la radio non mandava un broadcast
      // spontaneo per un altro motivo (es. VFO girato a mano, o una nostra
      // setFrequencyHz() precedente il cui eco veniva intercettato). Via USB
      // senza mai aver toccato il VFO non parte mai nessun broadcast, quindi
      // frequencyHz()/il pannello che la mostra restavano vuoti - segnalato
      // dall'utente collegando il CAT via USB. Stessa asimmetria che
      // requestMode() gia' risolveva per il modo (commento subito sopra):
      // ora la frequenza attuale viene richiesta subito alla connessione
      // esattamente come il modo, indipendente dal trasporto (USB o WiFi).
      requestFrequency();
    } else if (!nowConn) {
      wasConnected_ = false;
      modeName_ = "";  // v2.1x: radio sparita -> il Log torna al selettore manuale (modeName() vuoto)
    }
    icomsnap::pump(*this);

    if (pendingDisconnect_) {
      if (icomsnap::idle() || millis() - disconnectReqMs_ > 4000) {
        pendingDisconnect_ = false;
        icom705::stop();
      }
    }
  }

  bool isConnected() const override { return icom705::ready(); }
  int lastErrorCode() const override { return lastError(); } // per il pallino CAT (v1.17)

  // true se la radio sta usando il WiFi per conto proprio (modo AP del
  // 705: la rete e' la radio stessa, non quella di casa) - usato da
  // WifiMgr (v0.82) per non interferire mentre questa connessione e'
  // attiva o in corso. Va chiamato dalla stessa unita' di compilazione
  // dove vive l'oggetto radioLink (es. OLR_Suite_Tab5.ino): vedi nota in
  // wifi_mgr.h sul perche' WifiMgr non puo' controllarlo da solo.
  bool usesOwnWifiNetwork() const override { return icom705::wifiActive() && icom705::mode() == icom705::MODE_AP; }
  bool recentActivity() const override { return icom705::recentActivity(); }
  double frequencyHz() const override { return freqHz_; }
  String modeName() const override { return modeName_; }   // v2.1x

  bool setFrequencyHz(double hz) override {
    if (!icom705::ready()) return false;
    uint8_t bcd[5];
    hzToBcd(hz, bcd);
    uint8_t frame[11] = {
      0xFE, 0xFE, civAddr_, myAddr_, 0x05,
      bcd[0], bcd[1], bcd[2], bcd[3], bcd[4], 0xFD
    };
    return icom705::sendCiv(frame, sizeof(frame));
  }

  // Richiede alla radio la frequenza attuale (comando CI-V 0x03); la
  // risposta arriva nel prossimo update() e aggiorna frequencyHz().
  bool requestFrequency() {
    if (!icom705::ready()) return false;
    uint8_t frame[6] = {0xFE, 0xFE, civAddr_, myAddr_, 0x03, 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }

  // v2.1x: richiede alla radio il modo attuale (comando CI-V 0x04); la
  // risposta arriva nel prossimo update() e aggiorna modeName(). Chiamata
  // subito alla connessione (vedi update()); non serve altrove perche' da
  // li' in poi il 705 avvisa da solo (CI-V Transceive, comando 0x01) ad ogni
  // cambio modo fatto a mano sulla radio.
  bool requestMode() {
    if (!icom705::ready()) return false;
    uint8_t frame[6] = {0xFE, 0xFE, civAddr_, myAddr_, 0x04, 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }

  // 03/12/2026 (CW Assist): pitch CW della radio e codice modo grezzo,
  // come sul Cardputer (radioPitch/radioMode in cwassist.h).
  bool requestCwPitch() { uint8_t s = 0x09; return sendRawCiv(0x14, &s, 1); }
  int cwPitchHz() const { return cwPitchHz_; }   // 0 = non ancora letto
  int modeCode() const { return modeCode_; }     // -1 = non ancora letto
  bool modeIsCw() const { return modeCode_ == 0x03 || modeCode_ == 0x07; }

  // ---- v2.14: barra radio del pannello Waterfall (panel_spectrum.h) -------
  // Valori letti dalla radio (-1 = non ancora letto). Le letture partono da
  // SpectrumPanel::pollRadio() a rotazione, solo mentre il pannello e' aperto.
  int filterCode() const { return filter_; }      // 1..3 (FIL1..FIL3)
  int agcCode() const { return agc_; }            // 1 FAST, 2 MID, 3 SLOW
  int preampCode() const { return preamp_; }      // 0 OFF, 1 P.AMP1, 2 P.AMP2
  int attCode() const { return att_; }            // 0x00 OFF, 0x20 = 20 dB
  int nbOn() const { return nb_; }
  int nrOn() const { return nr_; }
  int sMeterRaw() const { return smeter_; }       // 0..241
  int rfPowerCached() const { return rfPowerLevel_; }   // 0..255 (ultimo letto)
  bool requestSMeter() { uint8_t q = 0x02; return sendRawCiv(0x15, &q, 1); }
  // v2.32 (accordo Loop sul picco di rumore): azzera la lettura prima di una nuova
  // richiesta, cosi' sMeterRaw() >= 0 vuol dire "lettura fresca arrivata".
  void invalidateSMeter() { smeter_ = -1; }
  bool requestFunc16(uint8_t sub) { return sendRawCiv(0x16, &sub, 1); }
  bool requestAtt() { return sendRawCiv(0x11, nullptr, 0); }
  // Lettura potenza senza azzerare rfPowerLevelValid_ (quella resta
  // dell'accordatore Loop, vedi requestRfPowerLevel()).
  bool requestRfPowerQuiet() { uint8_t q = 0x0A; return sendRawCiv(0x14, &q, 1); }
  // Modo + filtro (CI-V 0x06). Aggiorna subito la cache locale, cosi' la
  // barra risponde al tocco senza aspettare la rilettura.
  bool setModeFilter(uint8_t mode, uint8_t fil) {
    uint8_t d[2] = {mode, fil};
    bool ok = sendRawCiv(0x06, d, 2);
    if (ok) {
      modeCode_ = mode; filter_ = fil;
      const char *n = civModeToName(mode);
      if (n[0]) modeName_ = n;
    }
    return ok;
  }
  // Funzioni 0x16 (0x12 AGC, 0x02 preamp, 0x22 NB, 0x40 NR).
  bool setFunc16(uint8_t sub, uint8_t val) {
    uint8_t d[2] = {sub, val};
    bool ok = sendRawCiv(0x16, d, 2);
    if (ok) {
      if (sub == 0x12) agc_ = val; else if (sub == 0x02) preamp_ = val;
      else if (sub == 0x22) nb_ = val; else if (sub == 0x40) nr_ = val;
    }
    return ok;
  }
  bool setAtt(uint8_t v) {
    bool ok = sendRawCiv(0x11, &v, 1);
    if (ok) att_ = v;
    return ok;
  }
  // ---- v2.15: Split / VFO A-B per la barra del Waterfall ----
  int splitOn() const { return split_; }               // -1 non letto, 0 off, 1 on
  double otherFreqHz() const { return otherFreqHz_; }  // VFO non selezionato (0 = non letto)
  int vfoSel() const { return vfoSel_; }               // -1 non noto, 0 = A, 1 = B
  bool requestSplit() { return sendRawCiv(0x0F, nullptr, 0); }
  bool requestOtherFreq() { uint8_t q = 0x01; return sendRawCiv(0x25, &q, 1); }
  bool setSplit(bool on) {
    bool ok = setSplitMode(on ? 0x01 : 0x00);
    if (ok) split_ = on ? 1 : 0;
    return ok;
  }
  // Seleziona VFO A (0) o B (1) - CI-V 0x07 0x00/0x01. Il 705 non ha una
  // lettura diretta di "quale VFO e' attivo": lo si ricorda localmente da
  // quando lo sceglie il Tab (prima e' sconosciuto, -1).
  bool selectVfo(int ab) {
    uint8_t d = (uint8_t) (ab ? 0x01 : 0x00);
    bool ok = sendRawCiv(0x07, &d, 1);
    if (ok) { vfoSel_ = ab ? 1 : 0; double t = freqHz_; freqHz_ = otherFreqHz_ > 0 ? otherFreqHz_ : freqHz_; otherFreqHz_ = t; }
    return ok;
  }
  // A=B (CI-V 0x07 0xA0): copia il VFO attivo sull'altro.
  bool equalizeVfo() {
    uint8_t d = 0xA0;
    bool ok = sendRawCiv(0x07, &d, 1);
    if (ok) otherFreqHz_ = freqHz_;
    return ok;
  }

  // Span dello scope in modo Center: semi-span in Hz (2500 = +/-2.5 kHz ...
  // 500000 = +/-500 kHz), CI-V 27 15 00 + 5 byte BCD. *** da verificare ***
  bool setScopeSpanHalfHz(double hz) {
    uint8_t bcd[5]; hzToBcd(hz, bcd);
    uint8_t d[7] = {0x15, 0x00, bcd[0], bcd[1], bcd[2], bcd[3], bcd[4]};
    return sendRawCiv(0x27, d, 7);
  }
  // Velocita' di sweep dello scope FAST (CI-V 27 1A 00 00; 01 MID, 02 SLOW):
  // piu' sweep al secondo = waterfall piu' fluido. *** da verificare ***
  bool setScopeSpeedFast() {
    uint8_t d[3] = {0x1A, 0x00, 0x00};
    return sendRawCiv(0x27, d, 3);
  }
  // diagnostica audio di rete (sessione UDP audio, porta data dalla radio - di solito 50003)
  bool netAudioReady() const { return icom705::audioReady(); }
  uint32_t netAudioPackets() const { return icom705::g_audPkts; }

  // v2.1x: codice modo CI-V (usato sia nelle risposte 0x04 sia nei broadcast
  // 0x01) -> nome mostrato nel Log. 0x02=AM e 0x07=CW-R dedotti dalla
  // documentazione CI-V Icom (stessa numerazione di tutta la serie IC-7xxx/
  // IC-705); stringa vuota per un codice non riconosciuto (RTTY/altri modi
  // dati non tra le 5 scelte richieste dall'utente per il Log restano quindi
  // "non letti", il selettore manuale resta comunque disponibile).
  static const char *civModeToName(uint8_t m) {
    switch (m) {
      case 0x00: return "LSB";
      case 0x01: return "USB";
      case 0x02: return "AM";
      case 0x03: return "CW";
      case 0x05: return "FM";
      default: return "";
    }
  }

  // ---- Comandi aggiunti in v0.70 per il tracking Doppler dei satelliti
  // (sat_doppler.h): split RX/TX su due VFO separati, scambio A/B (serve
  // solo per impostare i toni sul VFO non selezionato - il 705 non ha un
  // sotto-comando apposito per quello), toni subaudio. setFrequencyHz()
  // sopra resta per l'uso "semplice" (Cluster: "Vai in QRG", un solo VFO).

  // Scrive la frequenza sul VFO selezionato (selected=true, in ricezione)
  // o sull'altro (selected=false, in trasmissione se lo split e' acceso),
  // SENZA cambiare quale VFO e' "in ascolto" - comando CI-V 0x25.
  bool setFrequencyHzVfo(bool selected, double hz) {
    if (!icom705::ready()) return false;
    uint8_t bcd[5]; hzToBcd(hz, bcd);
    uint8_t frame[12] = {
      0xFE, 0xFE, civAddr_, myAddr_, 0x25, (uint8_t)(selected ? 0x00 : 0x01),
      bcd[0], bcd[1], bcd[2], bcd[3], bcd[4], 0xFD
    };
    return icom705::sendCiv(frame, sizeof(frame));
  }
  // mode/data/fil come nei comandi CI-V 0x01/0x26 del 705 (es. mode 0x05 =
  // FM, 0x03 = CW, 0x00 = LSB, 0x01 = USB; data=0 normale; fil=1..3).
  bool setModeVfo(bool selected, uint8_t mode, uint8_t data, uint8_t fil) {
    if (!icom705::ready()) return false;
    uint8_t frame[10] = {0xFE, 0xFE, civAddr_, myAddr_, 0x26,
                          (uint8_t)(selected ? 0x00 : 0x01), mode, data, fil, 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }

  // v2.xx: implementazione per RadioLink::setModeFromBandplan() - vedi
  // radio_link.h per il perche'. Traduce il modo "dedotto" dal Cluster
  // (ClusterPanel::deduceMode(): "CW"/"FT8"/"DATA"/"SSB") in un comando di
  // modo CI-V sul VFO selezionato, secondo la convenzione di bandplan piu'
  // comune: CW resta CW; i modi digitali (FT8/DATA) vanno in USB a
  // prescindere dalla banda (convenzione universale, anche sotto i 10 MHz);
  // SSB va in LSB sotto i 10 MHz e in USB sopra, come da bandplan IARU.
  // *** Semplificazione dichiarata ***: non viene acceso il DATA MODE
  // separato della radio (comando CI-V 0x1A 0x06, filtro dati dedicato) -
  // solo il modo base, sufficiente per ascoltare/operare FT8 in USB. Un
  // modo non riconosciuto (stringa vuota o diversa dalle quattro note) non
  // manda nessun comando, per non rischiare di impostare un modo a caso.
  bool setModeFromBandplan(const String &deducedMode, double freqKHz) override {
    uint8_t m;
    if (deducedMode == "CW") m = 0x03;
    else if (deducedMode == "FT8" || deducedMode == "DATA") m = 0x01;      // USB per i modi digitali
    else if (deducedMode == "SSB") m = (freqKHz < 10000.0) ? 0x00 : 0x01;  // LSB sotto i 10 MHz, USB sopra
    else return false;
    return setModeVfo(true, m, 0, 1);
  }
  // v: 0x00 simplex, 0x01 split acceso, 0x10 "niente DUP-/DUP+" (comando
  // CI-V 0x0F) - stessa sequenza della Cardputer per spegnere il
  // repeater-shift prima di impostare lo split per il satellite.
  bool setSplitMode(uint8_t v) {
    if (!icom705::ready()) return false;
    uint8_t frame[7] = {0xFE, 0xFE, civAddr_, myAddr_, 0x0F, v, 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }
  // Scambia VFO A/B (CI-V 0x07 0xB0).
  bool swapVfoAB() {
    if (!icom705::ready()) return false;
    uint8_t frame[7] = {0xFE, 0xFE, civAddr_, myAddr_, 0x07, 0xB0, 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }
  // Tono subaudio (repeater tone, tsql=false) o tone squelch (tsql=true)
  // acceso/spento - CI-V 0x16, sotto-comando 0x42/0x43.
  bool setToneOnOff(bool tsql, bool on) {
    if (!icom705::ready()) return false;
    uint8_t frame[8] = {0xFE, 0xFE, civAddr_, myAddr_, 0x16,
                         (uint8_t)(tsql ? 0x43 : 0x42), (uint8_t)(on ? 1 : 0), 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }
  // Frequenza del tono, in decimi di Hz (670 = 67.0 Hz) - CI-V 0x1B.
  bool setToneFreq(bool tsql, uint16_t toneDeciHz) {
    if (!icom705::ready()) return false;
    uint8_t bcd[2]; toneToBcd(toneDeciHz, bcd);
    uint8_t frame[9] = {0xFE, 0xFE, civAddr_, myAddr_, 0x1B,
                         (uint8_t)(tsql ? 0x01 : 0x00), bcd[0], bcd[1], 0xFD};
    return icom705::sendCiv(frame, sizeof(frame));
  }

  // ---- Scope/waterfall (CI-V 27 xx), novita' v1.06 - vedi radio_icom705.h
  // (blocco "SCOPE / WATERFALL" in handleScopeFrame()) per il parsing, le
  // fonti citate (CI-V Reference Guide IC-705) e i limiti/ipotesi non
  // confermati (*** DA VERIFICARE ***). setScopeOn() accende SIA lo scope
  // (27 10) SIA l'uscita dati (27 11): senza entrambi la radio non manda
  // "27 00" per niente, secondo il manuale.
  bool setScopeOn(bool on) {
    if (!icom705::ready()) return false;
    uint8_t f1[8] = {0xFE, 0xFE, civAddr_, myAddr_, 0x27, 0x10, (uint8_t)(on ? 1 : 0), 0xFD};
    bool ok1 = icom705::sendCiv(f1, sizeof(f1));
    uint8_t f2[8] = {0xFE, 0xFE, civAddr_, myAddr_, 0x27, 0x11, (uint8_t)(on ? 1 : 0), 0xFD};
    bool ok2 = icom705::sendCiv(f2, sizeof(f2));
    return ok1 && ok2;
  }
  // Numero di sequenza: cambia ad ogni sweep completo ricevuto, per capire
  // se c'e' qualcosa di nuovo da ridisegnare senza doverlo controllare byte
  // per byte.
  uint32_t scopeSeq() const { return icom705::scopeSeq(); }
  // Copia i byte della forma d'onda correnti in out (fino a maxLen); torna
  // quanti byte ha effettivamente copiato.
  int scopeData(uint8_t *out, int maxLen) const { return icom705::scopeData(out, maxLen); }
  uint8_t scopeMode() const { return icom705::scopeMode(); }           // 0 Center/1 Fixed/2 Scroll-C/3 Scroll-F
  double scopeCenterOrLoHz() const { return icom705::scopeF1Hz(); }   // Center: centro; altrimenti: bordo inf.
  double scopeSpanOrHiHz() const { return icom705::scopeF2Hz(); }     // Center: span;   altrimenti: bordo sup.
  bool scopeOutOfRange() const { return icom705::scopeOutOfRange(); }

  // ---- Usati solo da icomsnap:: (v1.16) per costruire comandi CI-V
  // generici (letture 0x25/0x26/0x0F/0x16 sui due VFO) e per leggere i
  // frame dalla coda di fan-out invece che da icom705::recvCiv() (che
  // resta di uso esclusivo di update(), sopra).
  bool sendRawCiv(uint8_t cmd, const uint8_t *data, int n) {
    if (!icom705::ready()) return false;
    uint8_t frame[6 + 16];
    int i = 0;
    frame[i++] = 0xFE; frame[i++] = 0xFE; frame[i++] = civAddr_; frame[i++] = myAddr_;
    frame[i++] = cmd;
    for (int k = 0; k < n; k++) frame[i++] = data[k];
    frame[i++] = 0xFD;
    return icom705::sendCiv(frame, i);
  }

  // ---- v2.1x: CW Assist - trasmissione vera sul 705 (CI-V 0x17 "Send CW
  // Message": si manda testo e la radio lo trasmette col suo keyer interno,
  // a questo non serve un paddle fisico) - PORTATO da civSend()/txSetSpeed()/
  // txBkinReply()/txAbort()/txArm() di cwassist.h (Cardputer). La logica di
  // invio a pezzi/code/tempi resta in cw_tx.h (CwTxEngine): qui solo i
  // comandi CI-V veri e propri, stesso schema di sendRawCiv() sopra ma con
  // un buffer piu' grande (fino a 30 caratteri di testo per pezzo, vedi
  // CwTxEngine::pump() - sendRawCiv() ha solo 16 byte di spazio dati, troppo
  // pochi) e senza il controllo isConnected() generico (lo fa gia' chi
  // chiama, in CwTxEngine::arm()).
  bool cwTxCapable() const { return true; }

  // Un pezzo di testo CW (max ~32 caratteri, gia' sanificato da chi chiama)
  // da mandare col comando 0x17.
  bool sendCwChunk(const char *text, int n) {
    if (!icom705::ready() || n <= 0 || n > 32) return false;
    uint8_t frame[6 + 32];
    int i = 0;
    frame[i++] = 0xFE; frame[i++] = 0xFE; frame[i++] = civAddr_; frame[i++] = myAddr_;
    frame[i++] = 0x17;
    for (int k = 0; k < n; k++) frame[i++] = (uint8_t) text[k];
    frame[i++] = 0xFD;
    return icom705::sendCiv(frame, i);
  }
  // Ferma subito una trasmissione CW in corso (0x17 0xFF).
  bool abortCwTx() {
    uint8_t d = 0xFF;
    return sendCwChunk((const char *) &d, 1);
  }
  // Velocita' del keyer della radio in WPM (6..48), comando 0x14 0x0C - PORTATO
  // da txSetSpeed() di cwassist.h (stessa formula di conversione in livello 0..255).
  bool setCwSpeedWpm(int wpm) {
    if (!icom705::ready()) return false;
    wpm = constrain(wpm, 6, 48);
    int lv = ((wpm - 6) * 255 + 21) / 42;
    lv = constrain(lv, 0, 255);
    uint8_t d[3] = {0x0C, (uint8_t)(((lv / 1000) << 4) | (lv / 100 % 10)), (uint8_t)(((lv / 10 % 10) << 4) | (lv % 10))};
    return sendRawCiv(0x14, d, 3);
  }
  // Chiede alla radio lo stato del break-in (0x16 0x47); la risposta arriva
  // in modo asincrono via update() (vedi sopra) e si legge con cwBreakInState().
  bool requestCwBreakIn() {
    uint8_t q = 0x47;
    return sendRawCiv(0x16, &q, 1);
  }
  // Imposta il break-in: 0=off, 1=semi, 2=full.
  bool setCwBreakIn(uint8_t v) {
    uint8_t d[2] = {0x47, v};
    return sendRawCiv(0x16, d, 2);
  }
  // Ultimo stato di break-in conosciuto (-1 = non ancora letto).
  int cwBreakInState() const { return cwBkin_; }
  // ---- v2.11 (Accordatore automatico Loop Magnetica): lettura ROS,
  // comando PTT e livello di potenza via CI-V - servono solo per far
  // trasmettere la radio un istante a bassa potenza mentre loophttp::
  // sposta il motore della Loop (vedi panels/panel_loop.h, funzione
  // autotune). Stesso schema "manda comando, leggi risposta in
  // update()" gia' usato sopra per modo/break-in - qui pero' il
  // chiamante deve sapere quando il VALORE e' arrivato (swrReady()),
  // non solo mandare il comando, perche' l'accordatore decide il passo
  // successivo in base al numero letto.

  // Chiede alla radio il meter ROS (CI-V 0x15 0x12). La lettura ha senso
  // solo mentre si trasmette (altrimenti torna 1.0 "a vuoto"): va
  // chiamata DOPO aver acceso il PTT e aver aspettato qualche decina di
  // ms perche' il ROS si stabilizzi.
  bool requestSwr() {
    uint8_t q = 0x12;
    swrValid_ = false;
    return sendRawCiv(0x15, &q, 1);
  }
  // true se e' arrivata una lettura ROS non ancora consumata dall'ultima
  // requestSwr() (si azzera ad ogni nuova richiesta, vedi sopra).
  bool swrReady() const { return swrValid_; }
  // Rapporto d'onda stazionaria decodificato dal valore grezzo del meter
  // (0..240), secondo i punti noti della guida CI-V Icom: 0->1.0,
  // 48->1.5, 80->2.0, 120->3.0 - interpolazione lineare a tratti fra
  // questi punti; oltre 120 si considera "fuori scala" e si satura a 9.9
  // (il chiamante lo tratta come "pessimo, non insistere").
  double lastSwr() const {
    int v = swrRaw_;
    if (v <= 0) return 1.0;
    if (v <= 48)  return 1.0 + (v - 0)   * (1.5 - 1.0) / 48.0;
    if (v <= 80)  return 1.5 + (v - 48)  * (2.0 - 1.5) / 32.0;
    if (v <= 120) return 2.0 + (v - 80)  * (3.0 - 2.0) / 40.0;
    // v2.32: oltre 3.0 prima tornava sempre 9.9 - tutto il "fuori accordo" sembrava
    // uguale e la ricerca non sapeva da che parte andare. Ora sale con continuita'
    // (3..10) cosi' anche lontano dal minimo si vede se si migliora o si peggiora.
    if (v > 255) v = 255;
    return 3.0 + (v - 120) * (10.0 - 3.0) / 135.0;
  }
  // Accende/spegne il PTT via CI-V (comando 0x1C 0x00) - "tasta" la
  // radio senza bisogno del PTT fisico/VOX. L'accordatore lo usa SOLO a
  // bassa potenza e per tempi brevissimi (vedi panel_loop.h); se la
  // radio non risponde (non connessa) non fa nulla.
  bool setPtt(bool tx) {
    uint8_t d[2] = {0x00, (uint8_t)(tx ? 0x01 : 0x00)};   // 0x1C sotto-comando 0x00 (TX on/off)
    return sendRawCiv(0x1C, d, 2);
  }

  bool pttOn() const { return pttOn_; }
  // Chiede/imposta il livello di potenza RF (CI-V 0x14 0x0A, 0..255 =
  // 0..100% della potenza massima di banda). L'accordatore legge il
  // livello attuale prima di abbassarlo e lo ripristina identico alla
  // fine (vedi rfPowerLevelReady()/lastRfPowerLevel()).
  bool requestRfPowerLevel() {
    uint8_t q = 0x0A;
    rfPowerLevelValid_ = false;
    return sendRawCiv(0x14, &q, 1);
  }
  bool setRfPowerLevel(int level0to255) {
    level0to255 = constrain(level0to255, 0, 255);
    uint8_t bcd[2];
    meterToBcd((uint16_t) level0to255, bcd);
    uint8_t d[3] = {0x0A, bcd[0], bcd[1]};
    return sendRawCiv(0x14, d, 3);
  }
  bool rfPowerLevelReady() const { return rfPowerLevelValid_; }
  int lastRfPowerLevel() const { return rfPowerLevel_; }

  // Legge modo/dati/filtro del VFO selezionato (CI-V 0x26 0x00) - serve
  // all'accordatore per sapere in che modo era la radio PRIMA di forzare
  // FM (serve una portante costante per leggere il ROS) e poterlo
  // rimettere identico a fine accordo, invece di presumere "normale".
  bool requestModeSelRaw() {
    uint8_t q = 0x00;
    modeSelValid_ = false;
    return sendRawCiv(0x26, &q, 1);
  }
  bool modeSelReady() const { return modeSelValid_; }
  uint8_t lastModeSelCode() const { return modeSelCode_; }
  uint8_t lastModeSelData() const { return modeSelData_; }
  uint8_t lastModeSelFil() const { return modeSelFil_; }

  bool nextFrame(uint8_t *out, uint8_t &len) {
    if (frameRingH_ == frameRingT_) return false;
    const RawFrame &rf = frameRing_[frameRingT_];
    len = rf.len;
    memcpy(out, rf.data, rf.len);
    frameRingT_ = (frameRingT_ + 1) % kFrameRingN_;
    return true;
  }

private:
  icom705::Config cfg_ = {};
  uint8_t civAddr_, myAddr_;
  bool gotAnyFrame_ = false;
  double freqHz_ = 0;
  String modeName_;   // v2.1x: vedi modeName()/civModeToName()
  int cwBkin_ = -1;   // v2.1x: ultimo stato break-in letto (0x16 0x47), -1 = non ancora letto
  int cwPitchHz_ = 0; // 03/12/2026: pitch CW (0x14 0x09)
  int modeCode_ = -1; // 03/12/2026: codice modo CI-V grezzo
  // v2.14: stato radio per la barra del pannello Waterfall (-1 = non letto)
  int split_ = -1, vfoSel_ = -1; double otherFreqHz_ = 0;   // v2.15
  int filter_ = -1, agc_ = -1, preamp_ = -1, att_ = -1, nb_ = -1, nr_ = -1, smeter_ = -1;

  // v2.11 (Accordatore Loop): meter ROS, PTT, livello di potenza.
  int swrRaw_ = 0; bool swrValid_ = false; unsigned long swrMs_ = 0;
  bool pttOn_ = false;
  int rfPowerLevel_ = -1; bool rfPowerLevelValid_ = false;
  bool lastAckOk_ = true; unsigned long lastAckMs_ = 0;
  uint8_t modeSelCode_ = 0, modeSelData_ = 0, modeSelFil_ = 0; bool modeSelValid_ = false;

  // ---- Stato connessione/disconnessione differita e coda fan-out, v1.16.
  bool wasConnected_ = false;
  bool pendingDisconnect_ = false;
  unsigned long disconnectReqMs_ = 0;

  static const int kFrameRingN_ = 16;
  struct RawFrame { uint8_t len; uint8_t data[icom705::CIV_MAX]; };
  RawFrame frameRing_[kFrameRingN_] = {};
  int frameRingH_ = 0, frameRingT_ = 0;

  void pushFrame(const uint8_t *f, uint8_t len) {
    if (len > icom705::CIV_MAX) len = icom705::CIV_MAX;
    RawFrame &rf = frameRing_[frameRingH_];
    rf.len = len;
    memcpy(rf.data, f, len);
    int nh = (frameRingH_ + 1) % kFrameRingN_;
    if (nh == frameRingT_) frameRingT_ = (frameRingT_ + 1) % kFrameRingN_; // overflow: scarta il piu' vecchio
    frameRingH_ = nh;
  }

  static void hzToBcd(double hz, uint8_t *bcd) {
    uint32_t v = (uint32_t) (hz + 0.5);
    for (int i = 0; i < 5; i++) {
      bcd[i] = (uint8_t) (((v % 100) / 10) << 4 | (v % 10));
      v /= 100;
    }
  }

  static double bcdToHz(const uint8_t *bcd) {
    uint32_t v = 0, mul = 1;
    for (int i = 0; i < 5; i++) {
      uint32_t d = (uint32_t) ((bcd[i] >> 4) * 10 + (bcd[i] & 0x0F));
      v += d * mul;
      mul *= 100;
    }
    return (double) v;
  }

  // 4 cifre BCD su 2 byte, cifra piu' significativa nel nibble alto del
  // primo byte (es. 670 decimi di Hz = 67.0 Hz -> 0x06, 0x70).
  static void toneToBcd(uint16_t deciHz, uint8_t *bcd) {
    uint32_t v = deciHz;
    bcd[0] = (uint8_t)(((v / 1000) % 10) << 4 | ((v / 100) % 10));
    bcd[1] = (uint8_t)(((v / 10) % 10) << 4 | (v % 10));
  }
  // v2.11: stesso formato di toneToBcd() (4 cifre decimali su 2 byte BCD,
  // cifra piu' significativa nel nibble alto del primo byte) - usato sia
  // per decodificare le risposte dei meter/potenza (0x15 0x12, 0x14 0x0A)
  // sia per codificare il livello di potenza da impostare. Nome diverso
  // solo per chiarezza (qui il valore e' un intero 0..255/0..240, non
  // decimi di Hz).
  static int bcdMeter(const uint8_t *bcd) {
    return (bcd[0] >> 4) * 1000 + (bcd[0] & 0x0F) * 100 + (bcd[1] >> 4) * 10 + (bcd[1] & 0x0F);
  }
  static void meterToBcd(uint16_t v, uint8_t *bcd) { toneToBcd(v, bcd); }
};

// =======================================================================
//  icomsnap:: - implementazione completa (v1.16).
//
//  Fotografia (alla connessione): una sequenza di LETTURE CI-V (0x25/0x26
//  sui due VFO, 0x0F split, 0x16/0x1B toni), una alla volta, con timeout e
//  3 tentativi ciascuna; se un campo non risponde si lascia il default e
//  si va avanti (fotografia "best effort" ma sempre completa in tempo
//  limitato, mai bloccante). A fine sequenza si salva su SD
//  (/705SAT/radio_restore.txt, stesso formato chiave=valore della
//  Cardputer) e si segna "dirty" (da ripristinare).
//
//  Ripristino (alla disconnessione): una sequenza di SCRITTURE CI-V,
//  fire-and-forget con un piccolo intervallo tra l'una e l'altra (lo
//  stesso stile "a comandi diretti" usato ovunque nel progetto, es.
//  satdop::engageStart() in sat_doppler.h) - niente conferma letta: il
//  timeout di sicurezza di 4s in Icom705Link::update() copre il caso in
//  cui la radio non risponda piu'. A fine sequenza si segna "not dirty".
//
//  Se la radio si disconnette/crasha A META' di una fotografia, i dati
//  parziali si scartano (si resta "not dirty": niente da ripristinare,
//  la vecchia fotografia su SD - se c'era - resta quella valida). Se
//  invece si crasha dopo una fotografia completa ma PRIMA del ripristino,
//  la prossima connessione (onConnected(), vedi sotto) trova la
//  fotografia ancora "dirty" su SD e NON ne fa una nuova: quella vecchia
//  e' ancora il punto di origine giusto, e la disconnessione successiva
//  la ripristinera' normalmente.
// =======================================================================
namespace icomsnap {

#define ICOMSNAP_RESTORE_FILE "/705SAT/radio_restore.txt"

struct RadioSnap {
  bool valid = false;   // fotografia completata almeno una volta
  bool dirty = false;   // non ancora ripristinata (persiste su SD)
  double freqSel = 0, freqOth = 0;
  uint8_t modeSel = 0, dataSel = 0, filSel = 0;
  uint8_t modeOth = 0, dataOth = 0, filOth = 0;
  uint8_t split = 0;
  bool toneOn = false, tsqlOn = false;
  uint16_t toneFreq = 0, tsqlFreq = 0;
};
inline RadioSnap &snap() { static RadioSnap v; return v; }
inline bool &loadedOnce() { static bool v = false; return v; }

enum State : uint8_t { ST_NONE = 0, ST_SNAPSHOT = 1, ST_RESTORE = 2 };
inline uint8_t &state() { static uint8_t v = ST_NONE; return v; }
inline uint8_t &step() { static uint8_t v = 0; return v; }
inline unsigned long &stepMs() { static unsigned long v = 0; return v; }
inline uint8_t &retries() { static uint8_t v = 0; return v; }

static const unsigned long kReadTimeoutMs = 300;
static const uint8_t kMaxRetries = 3;
static const unsigned long kWriteStepMs = 80;

// ---- BCD, copie locali minime (i metodi equivalenti di Icom705Link sono
// privati) - stessa convenzione a 5 byte/frequenza, 2 byte/tono usata nel
// resto del file.
inline double bcdToHzL(const uint8_t *b) {
  uint32_t v = 0, mul = 1;
  for (int i = 0; i < 5; i++) { v += (uint32_t)((b[i] >> 4) * 10 + (b[i] & 0x0F)) * mul; mul *= 100; }
  return (double) v;
}
inline uint16_t toneBcdToDeciHzL(const uint8_t *b) {
  return (uint16_t)(((b[0] >> 4) * 1000) + ((b[0] & 0x0F) * 100) + ((b[1] >> 4) * 10) + (b[1] & 0x0F));
}

// ---- Passi della fotografia: ogni passo manda UNA richiesta di lettura
// e aspetta la risposta giusta (o il timeout) prima di passare al prossimo.
enum SnapStep : uint8_t {
  SS_SPLIT = 0, SS_FREQ_SEL, SS_FREQ_OTH, SS_MODE_SEL, SS_MODE_OTH,
  SS_TONE_ON, SS_TSQL_ON, SS_TONE_FREQ, SS_TSQL_FREQ, SS_DONE
};

inline void sendSnapRequest(Icom705Link &radio, uint8_t s) {
  switch (s) {
    case SS_SPLIT:     radio.sendRawCiv(0x0F, nullptr, 0); break;
    case SS_FREQ_SEL:  { uint8_t d = 0x00; radio.sendRawCiv(0x25, &d, 1); break; }
    case SS_FREQ_OTH:  { uint8_t d = 0x01; radio.sendRawCiv(0x25, &d, 1); break; }
    case SS_MODE_SEL:  { uint8_t d = 0x00; radio.sendRawCiv(0x26, &d, 1); break; }
    case SS_MODE_OTH:  { uint8_t d = 0x01; radio.sendRawCiv(0x26, &d, 1); break; }
    case SS_TONE_ON:   { uint8_t d = 0x42; radio.sendRawCiv(0x16, &d, 1); break; }
    case SS_TSQL_ON:   { uint8_t d = 0x43; radio.sendRawCiv(0x16, &d, 1); break; }
    case SS_TONE_FREQ: { uint8_t d = 0x00; radio.sendRawCiv(0x1B, &d, 1); break; }
    case SS_TSQL_FREQ: { uint8_t d = 0x01; radio.sendRawCiv(0x1B, &d, 1); break; }
    default: break;
  }
}

// Controlla se f e' la risposta al passo s; se si', salva il valore in
// snapTmp e torna true.
inline bool matchSnapReply(RadioSnap &tmp, uint8_t s, const uint8_t *f, uint8_t len) {
  switch (s) {
    case SS_SPLIT:     if (len >= 7 && f[4] == 0x0F) { tmp.split = f[5]; return true; } break;
    case SS_FREQ_SEL:  if (len >= 11 && f[4] == 0x25 && f[5] == 0x00) { tmp.freqSel = bcdToHzL(&f[6]); return true; } break;
    case SS_FREQ_OTH:  if (len >= 11 && f[4] == 0x25 && f[5] == 0x01) { tmp.freqOth = bcdToHzL(&f[6]); return true; } break;
    case SS_MODE_SEL:  if (len >= 10 && f[4] == 0x26 && f[5] == 0x00) { tmp.modeSel = f[6]; tmp.dataSel = f[7]; tmp.filSel = f[8]; return true; } break;
    case SS_MODE_OTH:  if (len >= 10 && f[4] == 0x26 && f[5] == 0x01) { tmp.modeOth = f[6]; tmp.dataOth = f[7]; tmp.filOth = f[8]; return true; } break;
    case SS_TONE_ON:   if (len >= 8 && f[4] == 0x16 && f[5] == 0x42) { tmp.toneOn = f[6] != 0; return true; } break;
    case SS_TSQL_ON:   if (len >= 8 && f[4] == 0x16 && f[5] == 0x43) { tmp.tsqlOn = f[6] != 0; return true; } break;
    case SS_TONE_FREQ: if (len >= 9 && f[4] == 0x1B && f[5] == 0x00) { tmp.toneFreq = toneBcdToDeciHzL(&f[6]); return true; } break;
    case SS_TSQL_FREQ: if (len >= 9 && f[4] == 0x1B && f[5] == 0x01) { tmp.tsqlFreq = toneBcdToDeciHzL(&f[6]); return true; } break;
    default: break;
  }
  return false;
}

// ---- Passi del ripristino: scritture fire-and-forget, un passo ogni
// kWriteStepMs. Vedi commento in testa al namespace per la logica dei
// toni (swap A/B necessario perche' setToneOnOff/setToneFreq non hanno
// un sotto-comando "selected/other" come invece hanno freq/mode).
enum RestoreStep : uint8_t {
  RS_SPLIT_CLEAR = 0, RS_SPLIT_OFF, RS_MODE_SEL, RS_FREQ_SEL, RS_MODE_OTH, RS_FREQ_OTH,
  RS_TONE_SEL1, RS_TONEFREQ_SEL, RS_TSQL_SEL, RS_TSQLFREQ_SEL,
  RS_SWAP1,
  RS_TONE_OTH, RS_TONEFREQ_OTH, RS_TSQL_OTH, RS_TSQLFREQ_OTH,
  RS_SWAP2, RS_SPLIT_RESTORE, RS_DONE
};

inline void sendRestoreStep(Icom705Link &radio, uint8_t s, const RadioSnap &sn) {
  switch (s) {
    case RS_SPLIT_CLEAR:   radio.setSplitMode(0x10); break;
    case RS_SPLIT_OFF:     radio.setSplitMode(0x00); break;
    case RS_MODE_SEL:      radio.setModeVfo(true, sn.modeSel, sn.dataSel, sn.filSel); break;
    case RS_FREQ_SEL:      radio.setFrequencyHzVfo(true, sn.freqSel); break;
    case RS_MODE_OTH:      radio.setModeVfo(false, sn.modeOth, sn.dataOth, sn.filOth); break;
    case RS_FREQ_OTH:      radio.setFrequencyHzVfo(false, sn.freqOth); break;
    case RS_TONE_SEL1:     radio.setToneOnOff(false, sn.toneOn); break;
    case RS_TONEFREQ_SEL:  radio.setToneFreq(false, sn.toneFreq); break;
    case RS_TSQL_SEL:      radio.setToneOnOff(true, sn.tsqlOn); break;
    case RS_TSQLFREQ_SEL:  radio.setToneFreq(true, sn.tsqlFreq); break;
    case RS_SWAP1:          radio.swapVfoAB(); break;
    case RS_TONE_OTH:       radio.setToneOnOff(false, sn.toneOn); break;
    case RS_TONEFREQ_OTH:   radio.setToneFreq(false, sn.toneFreq); break;
    case RS_TSQL_OTH:       radio.setToneOnOff(true, sn.tsqlOn); break;
    case RS_TSQLFREQ_OTH:   radio.setToneFreq(true, sn.tsqlFreq); break;
    case RS_SWAP2:          radio.swapVfoAB(); break;
    case RS_SPLIT_RESTORE:  radio.setSplitMode(sn.split); break;
    default: break;
  }
}

// ---- Persistenza SD (stesso formato chiave=valore della Cardputer).
inline void saveSnap() {
  const RadioSnap &s = snap();
  File f = SD.open(ICOMSNAP_RESTORE_FILE, FILE_WRITE);
  if (!f) { SD.mkdir("/705SAT"); f = SD.open(ICOMSNAP_RESTORE_FILE, FILE_WRITE); }
  if (!f) return;
  f.printf("dirty=%d\n", s.dirty ? 1 : 0);
  f.printf("freqSel=%.0f\nfreqOth=%.0f\n", s.freqSel, s.freqOth);
  f.printf("modeSel=%u\ndataSel=%u\nfilSel=%u\n", s.modeSel, s.dataSel, s.filSel);
  f.printf("modeOth=%u\ndataOth=%u\nfilOth=%u\n", s.modeOth, s.dataOth, s.filOth);
  f.printf("split=%u\n", s.split);
  f.printf("toneOn=%d\ntsqlOn=%d\n", s.toneOn ? 1 : 0, s.tsqlOn ? 1 : 0);
  f.printf("toneFreq=%u\ntsqlFreq=%u\n", s.toneFreq, s.tsqlFreq);
  f.close();
}
inline void loadSnap() {
  RadioSnap &s = snap();
  File f = SD.open(ICOMSNAP_RESTORE_FILE, FILE_READ);
  if (!f) return;
  while (f.available()) {
    String line = f.readStringUntil('\n');
    int eq = line.indexOf('=');
    if (eq < 0) continue;
    String k = line.substring(0, eq), v = line.substring(eq + 1);
    if (k == "dirty") s.dirty = v.toInt() != 0;
    else if (k == "freqSel") s.freqSel = v.toDouble();
    else if (k == "freqOth") s.freqOth = v.toDouble();
    else if (k == "modeSel") s.modeSel = (uint8_t) v.toInt();
    else if (k == "dataSel") s.dataSel = (uint8_t) v.toInt();
    else if (k == "filSel") s.filSel = (uint8_t) v.toInt();
    else if (k == "modeOth") s.modeOth = (uint8_t) v.toInt();
    else if (k == "dataOth") s.dataOth = (uint8_t) v.toInt();
    else if (k == "filOth") s.filOth = (uint8_t) v.toInt();
    else if (k == "split") s.split = (uint8_t) v.toInt();
    else if (k == "toneOn") s.toneOn = v.toInt() != 0;
    else if (k == "tsqlOn") s.tsqlOn = v.toInt() != 0;
    else if (k == "toneFreq") s.toneFreq = (uint16_t) v.toInt();
    else if (k == "tsqlFreq") s.tsqlFreq = (uint16_t) v.toInt();
  }
  f.close();
  s.valid = true;
}

inline RadioSnap &snapTmp() { static RadioSnap v; return v; }

inline void snapStart(Icom705Link &radio) {
  state() = ST_SNAPSHOT;
  step() = SS_SPLIT;
  retries() = 0;
  snapTmp() = RadioSnap();
  sendSnapRequest(radio, step());
  stepMs() = millis();
}

inline void restoreStart(Icom705Link &radio) {
  state() = ST_RESTORE;
  step() = RS_SPLIT_CLEAR;
  sendRestoreStep(radio, step(), snap());
  stepMs() = millis();
}

inline void pumpSnapshot(Icom705Link &radio) {
  if (!radio.isConnected()) { state() = ST_NONE; return; } // radio persa: scarta la fotografia parziale
  uint8_t f[icom705::CIV_MAX], len;
  while (radio.nextFrame(f, len)) {
    if (matchSnapReply(snapTmp(), step(), f, len)) {
      step()++;
      retries() = 0;
      if (step() >= SS_DONE) {
        snap() = snapTmp();
        snap().valid = true;
        snap().dirty = true;
        saveSnap();
        state() = ST_NONE;
        return;
      }
      sendSnapRequest(radio, step());
      stepMs() = millis();
      break; // riparte dal prossimo giro di pump() con lo stato aggiornato
    }
  }
  if (state() == ST_SNAPSHOT && millis() - stepMs() > kReadTimeoutMs) {
    retries()++;
    if (retries() >= kMaxRetries) {
      // campo non risponde: si lascia il default e si va avanti comunque
      step()++;
      retries() = 0;
      if (step() >= SS_DONE) {
        snap() = snapTmp();
        snap().valid = true;
        snap().dirty = true;
        saveSnap();
        state() = ST_NONE;
        return;
      }
    }
    sendSnapRequest(radio, step());
    stepMs() = millis();
  }
}

inline void pumpRestore(Icom705Link &radio) {
  if (millis() - stepMs() < kWriteStepMs) return;
  step()++;
  if (step() >= RS_DONE) {
    snap().dirty = false;
    saveSnap();
    state() = ST_NONE;
    return;
  }
  sendRestoreStep(radio, step(), snap());
  stepMs() = millis();
}

// ---- API pubblica (dichiarata prima della classe Icom705Link).
inline void onConnected(Icom705Link &radio) {
  if (!loadedOnce()) { loadSnap(); loadedOnce() = true; }
  if (snap().dirty) return; // vecchia fotografia non ancora ripristinata: e' ancora lei il punto di origine
  snapStart(radio);
}

inline bool requestRestore(Icom705Link &radio) {
  if (state() == ST_SNAPSHOT) state() = ST_NONE; // fotografia in corso, interrotta: dati parziali scartati
  if (!snap().valid || !snap().dirty) return false;
  restoreStart(radio);
  return true;
}

inline void pump(Icom705Link &radio) {
  if (state() == ST_SNAPSHOT) pumpSnapshot(radio);
  else if (state() == ST_RESTORE) pumpRestore(radio);
}

inline bool idle() { return state() == ST_NONE; }
inline bool restoring() { return state() == ST_RESTORE; }

} // namespace icomsnap
