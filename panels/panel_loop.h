// panel_loop.h - Loop Magnetica (controllo manuale), per il Tab5.
//
// *** Cosa fa questo pannello ***: si aggancia alla rete WiFi AP dell'ESP32 della Loop e parla
// con la sua API HTTP (vedi http_loop_rotor.h) per muovere (passi relativi), andare a posizione
// assoluta, azzerare (calibrazione), gestire le 8 memorie (banda -> posizione) e leggere i
// limiti min/max. Tutta l'intelligenza (posizione, limiti, memorie, anti-gioco/backlash) resta
// sulla ESP32 della Loop: questo pannello e' solo un telecomando, esattamente come la pagina
// web che la Loop gia' serve al telefono (http://192.168.4.1) - stessa API, stesso ruolo.
//
// v2.09: trasporto passato da ESP-NOW (muto su questo hardware, vedi espnow_loop_rotor.h) a
// HTTP su WiFi STA: il Tab5 si aggancia alla rete AP "OLR_Loop" della Loop invece che restare
// sulla rete di casa - come gia' fa il telefono. Mentre e' agganciato, Cluster/POTA/IC-705-WiFi
// restano fermi (un solo WiFi alla volta sul Tab5): la stessa limitazione che l'utente ha gia'
// accettato usando il telefono al posto del Cardputer per questi due moduli.
//
// v1.37: RIDISEGNATO a card (ui_widgets.h), su richiesta esplicita dell'utente (21/11/2026) per
// somigliare alla web app del rotore (http://192.168.4.1/app) - card scure con bordo, badge
// "pill" di stato, bottoni colorati per funzione. Stesso layout logico di prima (header con
// stato+pairing, posizione, movimento, memorie), solo il disegno e' cambiato: nessuna logica
// ESP-NOW toccata. Tutto in un'unica schermata, nessuno scrolling - gia' cosi' nella versione
// precedente (il contenuto non arrivava a riempire i ~664px disponibili sotto la barra di
// stato), qui il margine e' stato usato per card piu' leggibili invece che per stringere.
// v2.04: passo di movimento manuale (stepIdx_) persistito su OlrConfig
// (LOOPSTEP), su richiesta dell'utente di ritrovare ogni impostazione al
// riavvio.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../ui_widgets.h"
#include "../http_loop_rotor.h"
#include "../radio_icom705_link.h"
#include <M5Unified.h>
#include <math.h>

class LoopPanel : public Panel {
public:
  // v2.11: + Icom705Link&, per l'accordo automatico (ROS/PTT/potenza via
  // CI-V - vedi blocco "ACCORDO AUTOMATICO" piu' sotto). E' lo STESSO
  // oggetto radioLink del .ino (non una copia), concreto apposta: le
  // funzioni ROS/PTT/potenza sono specifiche dell'IC-705, non fanno parte
  // dell'interfaccia comune RadioLink (RedCorner/QMX non le hanno).
  LoopPanel(OlrConfig &cfg, Icom705Link &icomRadio) : cfg_(cfg), icomRadio_(icomRadio) {}

  const char *name() const override { return T("Loop Magnetica", "Magnetic Loop"); }

  void onEnter() override {
    loophttp::setScreenActive(true);
    if (!cfgLoaded_) { stepIdx_ = constrain(cfg_.loopStepIdx, 0, 4); cfgLoaded_ = true; }   // v2.04
  }
  // Disconnette anche dalla rete AP della Loop: appena si esce dal pannello il WiFi torna
  // libero per Cluster/POTA/IC-705 (vedi radioUsesOwnWifi in OLR_Suite_Tab5_RTOS.ino) - niente
  // resta agganciato in sottofondo a una rete che l'utente non sta piu' guardando.
  void onExit() override {
    if (atState_ != AT_OFF) atAbort(T("pannello chiuso", "panel closed"));   // v2.11: mai lasciare la radio tastata/a potenza ridotta
    loophttp::setScreenActive(false);
    // 03/12/2026 fix (schermata azzurra con ridisegno dell'interfaccia,
    // segnalata dall'utente "ogni volta che ... esco" dalla Loop): qui
    // onExit() viene chiamato a meta' dello stesso giro di loop() che gestisce
    // il cambio pannello, PRIMA che il nuovo pannello venga disegnato e messo
    // a schermo (drawPanelInto()/pushSprite() in OLR_Suite_Tab5_RTOS.ino) -
    // loophttp::disconnect() pero' chiama WiFi.disconnect(true) in modo
    // bloccante, e su questo hardware (ESP32-P4 + coprocessore WiFi ESP32-C6
    // via ESP-Hosted/SDIO) le operazioni WiFi possono fermare il thread
    // principale per un tempo non trascurabile (stesso bus/co-processore gia'
    // dietro ai crash SDIO risolti in precedenza, vedi v2.09/v2.10) - se il
    // blocco capita proprio a cavallo del cambio schermata, il frame che ne
    // risulta puo' uscire corrotto invece che con il nuovo pannello.
    // Fix: non disconnettere qui. Si rimanda la vera WiFi.disconnect() al
    // prossimo giro di tick() (chiamato comunque ad ogni loop(), anche a
    // pannello non attivo - vedi .ino), cosi' avviene DOPO che lo schermo ha
    // gia' mostrato il nuovo pannello invece che a meta' della transizione.
    // *** DA VERIFICARE SU HARDWARE REALE *** (nessun modo di riprodurre il
    // glitch grafico senza il Tab5 vero davanti).
    pendingLoopDisconnect_ = true;
  }

  void draw(M5Canvas &canvas) override {
    layout(canvas.width(), canvas.height());
    canvas.fillScreen(Theme::COL_BG);

    bool linked = loophttp::isLinked();
    bool connected = loophttp::isConnected();
    bool connecting = loophttp::isConnecting();
    bool error = loophttp::hadError();

    // --- Header: titolo + pill di stato + pulsante connetti/disconnetti ---
    UI::card(canvas, hdr_);
    canvas.setTextColor(Theme::COL_ACCENT2); // v1.79: titolo in accento arancio (stile "Smart Desk Display")
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString(T("Loop Magnetica", "Magnetic Loop"), hdr_.x + 16, hdr_.y + 16);
    UI::Pill st = linked ? UI::Pill::OK : (connected ? UI::Pill::WARN : (error ? UI::Pill::WARN : UI::Pill::NEUTRAL));
    String stTxt = linked ? T("Collegata", "Linked") : (connecting ? T("Aggancio rete...", "Joining network...") :
                   (connected ? T("Agganciata (risposta assente)", "Joined (no reply)") : (error ? T("Errore: ", "Error: ") + loophttp::lastError() : T("Non agganciata", "Not joined"))));
    UI::pill(canvas, hdrTwoRows_ ? hdr_.x + 16 : hdr_.x + 300, hdr_.y + (hdrTwoRows_ ? 64 : 16), stTxt, st);
    UI::button(canvas, pairBtn_,
               connecting ? T("Aggancio...", "Joining...") : ((connected || error) ? T("Disconnetti", "Disconnect") : T("Connetti alla Loop", "Connect to Loop")),
               connecting ? UI::Btn::WARN : UI::Btn::PRIMARY);

    // --- Card Posizione ---
    int cy = UI::card(canvas, posCard_, T("Posizione", "Position"));
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(2.4f);
    canvas.drawString(String(loophttp::remotePos()), posCard_.x + 16, cy);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString(T("limiti ", "limits ") + String(loophttp::remoteMin()) + " .. " + String(loophttp::remoteMax()),
                       posCard_.x + 16, cy + 56);
    if (loophttp::remoteMoving()) {
      UI::pill(canvas, posCard_.x + 16, cy + 92, T("IN MOVIMENTO", "MOVING"), UI::Pill::WARN);
    } else if (loophttp::remoteUncertain()) {
      UI::pill(canvas, posCard_.x + 16, cy + 92, T("DA RICALIBRARE", "NEEDS CALIBRATION"), UI::Pill::WARN);
    }

    // --- Card Movimento manuale ---
    cy = UI::card(canvas, mvCard_, T("Movimento manuale", "Manual movement"));
    const int steps[5] = {1, 10, 50, 200, 1000};
    int step = steps[stepIdx_];
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(T("Passo: ", "Step: ") + String(step), mvCard_.x + 16, cy + 8);
    UI::button(canvas, stepBtn_, T("cambia", "change"), UI::Btn::SECONDARY);
    UI::button(canvas, mvMinus_, "- " + String(step));
    UI::button(canvas, mvPlus_,  "+ " + String(step));
    UI::button(canvas, zeroBtn_, T("Azzera qui", "Zero here"), UI::Btn::SECONDARY);
    UI::button(canvas, stopBtn_, "STOP", UI::Btn::DANGER);

    // --- Card Memorie ---
    cy = UI::card(canvas, memCard_, T("Memorie (freq -> posizione)", "Memories (freq -> position)"));
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    Theme::drawFit(canvas, T("Tocca il nome per andare, SALVA per registrare la posizione attuale", "Tap a name to go there, SAVE to store the current position"), memCard_.x + 16, cy, memCard_.w - 32);   // v2.29

    // --- v2.11: Accordo automatico (ROS via CI-V) - riga sotto la spiegazione sopra ---
    {
      bool atRunning = (atState_ != AT_OFF);
      bool canTune = loophttp::isConnected() && icomRadio_.isConnected() &&
                      strcmp(icomRadio_.transportName(), "USB") == 0;
      UI::button(canvas, atBtn_, atRunning ? T("ANNULLA ACCORDO", "CANCEL TUNING") : T("Accorda (ROS)", "Tune (SWR)"),
                 atRunning ? UI::Btn::DANGER : (canTune ? UI::Btn::PRIMARY : UI::Btn::SECONDARY));

      // v2.12: riquadro frequenza letta dalla radio via USB, accanto al
      // tasto Accorda - richiesto esplicitamente dall'utente per vedere a
      // colpo d'occhio su quale QRG sta lavorando l'accordo automatico.
      canvas.fillRoundRect(atFreqBox_.x, atFreqBox_.y, atFreqBox_.w, atFreqBox_.h, 8, Theme::COL_SIDEBAR_BG);
      canvas.setTextColor(icomRadio_.isConnected() ? Theme::COL_TEXT : Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      String freqStr = icomRadio_.isConnected()
                            ? String(icomRadio_.frequencyHz() / 1000000.0, 4) + " MHz"
                            : "-- MHz";
      canvas.drawString(freqStr, atFreqBox_.x + 12, atFreqBox_.y + 14);

      // v2.12: lo stato testuale, prima a destra del tasto (dove ora c'e' il
      // riquadro frequenza, segnalato come sovrapposto dall'utente), e'
      // sceso sulla riga sotto, a tutta larghezza della card.
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      String st;
      if (atRunning) st = atStatusMsg_;
      else if (!loophttp::isConnected()) st = T("Serve la Loop agganciata", "The Loop must be joined");
      else if (strcmp(icomRadio_.transportName(), "USB") != 0) st = T("Serve l'IC-705 via USB (il Wi-Fi e' impegnato dalla Loop)", "IC-705 via USB required (WiFi is used by the Loop)");
      else if (!icomRadio_.isConnected()) st = T("IC-705 non collegato", "IC-705 not connected");
      else st = T("Pronto - modo FM e potenza bassa impostati e ripristinati in automatico", "Ready - FM mode and low power are set and restored automatically");
      Theme::drawFit(canvas, st, atBtn_.x, atBtn_.y + atBtn_.h + 10, memCard_.w - 32);   // v2.29
    }

    for (int i = 0; i < LOOP_MEM_N; i++) {
      const char *nm = loophttp::memories()[i].name;
      String label = (nm[0] ? String(nm) : String("mem") + String(i)) +
                      " (" + String(loophttp::memories()[i].position) + ")";
      UI::button(canvas, memGo_[i], label);
      UI::button(canvas, memSave_[i], T("SALVA", "SAVE"), UI::Btn::WARN);
    }
  }

  void onTouch(int x, int y) override {
    layout(lastW_, lastH_);
    if (UI::hit(x, y, pairBtn_)) {
      if (loophttp::isConnecting() || pendingLoopConnect_) return;
      if (loophttp::isConnected() || loophttp::hadError()) { loophttp::disconnect(); return; }
      // 02/12/2026 (fix crash riportato dall'utente: schermata azzurra
      // chiara o riavvio totale "soprattutto usando le connessioni alla
      // Loop"): il Tab5 ha UNA sola radio WiFi STA. Se l'IC-705 e' ancora
      // collegato in WiFi (MODE_AP o MODE_NET - vedi radio_icom705.h), il
      // suo netTask dedicato (stesso core 1 del loop() principale) ha
      // ancora socket UDP aperti legati alla rete ATTUALE. loophttp::
      // connect() qui sotto strappa subito il WiFi (WiFi.disconnect() +
      // WiFi.begin() verso la rete della Loop) - se lo fa mentre netTask
      // sta ancora leggendo/scrivendo quei socket, l'interfaccia cambia
      // rete sotto di lui: esattamente il crash riportato. Fix: se il 705
      // e' in WiFi, fermarlo SUBITO (disconnect() immediato - non
      // requestDisconnect(), che tenterebbe un ripristino della radio
      // ormai irraggiungibile una volta lasciata la sua rete) e aspettare
      // in tick() che il suo task di rete sia davvero uscito
      // (icomRadio_.busy()==false) prima di toccare il WiFi per la Loop.
      // *** DA VERIFICARE SU HARDWARE REALE ***, stima dal solo codice.
      if (icomRadio_.busy() && strcmp(icomRadio_.transportName(), "WiFi") == 0) {
        icomRadio_.disconnect();
        pendingLoopConnect_ = true;
        pendingLoopConnectMs_ = millis();
      } else {
        loophttp::connect(cfg_.loopApSsid, cfg_.loopApPass);
      }
      return;
    }
    if (UI::hit(x, y, stepBtn_)) { stepIdx_ = (stepIdx_ + 1) % 5; cfg_.loopStepIdx = stepIdx_; configSave(cfg_); return; }   // v2.04

    // v2.11: Accordo automatico - avvia/annulla, indipendente dagli altri comandi sotto
    // (serve poterlo annullare anche se per qualche motivo isConnected() diventasse falso).
    if (UI::hit(x, y, atBtn_)) {
      if (atState_ != AT_OFF) atAbort(T("annullato dall'utente", "cancelled by user"));
      else atStart();
      return;
    }

    const int steps[5] = {1, 10, 50, 200, 1000};
    int step = steps[stepIdx_];
    if (!loophttp::isConnected()) return;   // i comandi sotto richiedono la connessione all'AP della Loop
    if (atState_ != AT_OFF) return;         // v2.11: niente comandi manuali mentre l'accordo automatico lavora
    if (UI::hit(x, y, mvMinus_)) { loophttp::sendMove(-step); return; }
    if (UI::hit(x, y, mvPlus_))  { loophttp::sendMove(step);  return; }
    if (UI::hit(x, y, zeroBtn_)) { loophttp::sendZero(); return; }
    if (UI::hit(x, y, stopBtn_)) { loophttp::sendStop(); return; }

    for (int i = 0; i < LOOP_MEM_N; i++) {
      if (UI::hit(x, y, memGo_[i]))   { loophttp::memGo(i); return; }
      if (UI::hit(x, y, memSave_[i])) { loophttp::memSet(i, loophttp::memories()[i].name); return; }
    }
  }

  // Richiamato dal main loop del .ino: avanza l'aggancio WiFi/il polling HTTP e, appena
  // collegata, forza subito un /api/status (memorie+limiti) invece di aspettare 1s.
  void tick() {
    // 03/12/2026 fix: esegue qui, un giro dopo onExit() (vedi commento li'),
    // la vera WiFi.disconnect() rimandata per non farla cadere a meta' della
    // transizione di schermata verso il pannello successivo.
    if (pendingLoopDisconnect_) {
      pendingLoopDisconnect_ = false;
      loophttp::disconnect();
    }

    // 02/12/2026: completa l'aggancio alla Loop rimandato dal tocco su
    // "Connetti" quando il 705 era ancora in WiFi (vedi onTouch()) - si
    // aspetta che il suo netTask sia davvero uscito (busy()==false) prima
    // di toccare il WiFi, con un tetto di sicurezza (il 705 potrebbe non
    // chiudersi mai per qualche motivo imprevisto: non si resta bloccati
    // in eterno senza mai agganciare la Loop).
    if (pendingLoopConnect_) {
      // 03/12/2026 (ancora schermate blu sul cambio radio<->Loop, segnalato
      // dall'utente dopo il primo fix): i 500ms fissi di prima potevano
      // scadere PRIMA che il netTask del 705 avesse davvero finito di
      // toccare il WiFi (WiFi.mode(WIFI_OFF) finale in modo AP, dentro
      // netTask() di radio_icom705.h, avviene appena prima che busy()
      // torni false) - in quel caso si procedeva comunque a chiamare
      // loophttp::connect() (altro WiFi.begin()) in parallelo. Ora si
      // aspetta che busy() sia falso DA ALMENO 150ms (non solo il primo
      // istante) prima di toccare il WiFi per la Loop, cosi' c'e' margine
      // anche se il netTask tocca il driver WiFi un'ultima volta proprio
      // nell'istante in cui si azzera. Tetto di sicurezza alzato a 2500ms
      // (il teardown del 705 include gia' fino a ~90ms di vTaskDelay piu'
      // l'attesa dei pacchetti di disconnessione) per non restare bloccati
      // se per qualche motivo il netTask non esce mai.
      bool idleNow = !icomRadio_.busy();
      if (idleNow) {
        if (!pendingLoopIdleSeen_) { pendingLoopIdleSeen_ = true; pendingLoopIdleMs_ = millis(); }
      } else {
        pendingLoopIdleSeen_ = false;
      }
      bool settled = pendingLoopIdleSeen_ && (millis() - pendingLoopIdleMs_ > 150);
      bool safetyTimeout = millis() - pendingLoopConnectMs_ > 2500;
      if (settled || safetyTimeout) {
        pendingLoopConnect_ = false;
        pendingLoopIdleSeen_ = false;
        loophttp::connect(cfg_.loopApSsid, cfg_.loopApPass);
      }
    }

    static bool wasConnected = false;
    loophttp::poll();
    bool nowConnected = loophttp::isConnected();
    if (nowConnected && !wasConnected) loophttp::refreshNow();
    wasConnected = nowConnected;
    if (!nowConnected && atState_ != AT_OFF) atAbort(T("Loop disconnessa", "Loop disconnected"));   // v2.11: rete persa a meta' accordo
    atTick();                                                               // v2.11
  }

private:
  OlrConfig &cfg_;             // v2.04
  Icom705Link &icomRadio_;     // v2.11
  bool cfgLoaded_ = false;     // v2.04
  bool pendingLoopConnect_ = false;        // 02/12/2026: vedi onTouch()/tick()
  unsigned long pendingLoopConnectMs_ = 0; // 02/12/2026: vedi onTouch()/tick()
  bool pendingLoopIdleSeen_ = false;       // 03/12/2026: vedi tick() - busy()==false "stabile" da almeno 150ms
  unsigned long pendingLoopIdleMs_ = 0;    // 03/12/2026: vedi tick()
  bool pendingLoopDisconnect_ = false;     // 03/12/2026: vedi onExit()/tick() - rimanda la WiFi.disconnect() di un giro
  using Rect = UI::Rect;
  int lastW_ = 0, lastH_ = 0;
  Rect hdr_, pairBtn_, posCard_, mvCard_, memCard_;
  Rect stepBtn_, mvMinus_, mvPlus_, zeroBtn_, stopBtn_;
  Rect memGo_[LOOP_MEM_N], memSave_[LOOP_MEM_N];
  Rect atBtn_;        // v2.11
  Rect atFreqBox_;    // v2.12: riquadro frequenza radio (richiesta esplicita utente)
  int stepIdx_ = 2;  // default 50

  // Calcola tutti i rettangoli (card + bottoni) a partire dalla dimensione
  // reale del canvas - chiamato sia da draw() che da onTouch(), cosi' i due
  // restano sempre d'accordo (stesso schema di Dashboard::rowStep()/
  // hitTestSidebar()). Pensato per restare leggibile anche se il pannello e'
  // piu' stretto (modalita' doppio pannello): le card di riga 1 passano in
  // colonna se non c'e' spazio per affiancarle.
  void layout(int w, int h) {
    if (w <= 0 || h <= 0) return;
    lastW_ = w; lastH_ = h;
    const int M = 16;

    // v2.29: in doppio pannello (foto dell'utente, 04/12/2026) il tasto "Connetti alla Loop"
    // copriva lo stato "Non agganciata": sotto i 700 px l'intestazione va su due righe
    // (titolo sopra, stato a sinistra e tasto a destra sotto).
    hdrTwoRows_ = (w - 2 * M) < 700;
    hdr_ = {M, M, w - 2 * M, hdrTwoRows_ ? 112 : 64};
    pairBtn_ = {hdr_.x + hdr_.w - 216, hdr_.y + (hdrTwoRows_ ? 60 : 12), 200, 40};

    int row1Y = hdr_.y + hdr_.h + M;
    bool sideBySide = (w - 2 * M) >= 760;  // sotto questa larghezza le due card vanno in colonna
    int row1H = sideBySide ? 220 : 180;

    if (sideBySide) {
      int posW = (w - 2 * M - M) * 42 / 100;
      int mvW  = (w - 2 * M - M) - posW;
      posCard_ = {M, row1Y, posW, row1H};
      mvCard_  = {M + posW + M, row1Y, mvW, row1H};
    } else {
      posCard_ = {M, row1Y, w - 2 * M, row1H};
      mvCard_  = {M, row1Y + row1H + M, w - 2 * M, row1H};
      row1H = 2 * row1H + M;  // altezza totale occupata dalla riga 1 (ora due righe)
    }

    canvasRow1H_ = row1H;

    // Riga bottoni dentro la card Movimento: passo / -step / +step / azzera / stop
    int mvInnerY = mvCard_.y + 46;
    stepBtn_ = {mvCard_.x + mvCard_.w - 150, mvInnerY - 6, 134, 44};
    int by = mvInnerY + 54;
    int avail = mvCard_.w - 2 * 16 - 3 * 12;  // 4 bottoni, 3 spazi tra loro
    int bw = avail / 4; if (bw < 90) bw = 90;
    int bx = mvCard_.x + 16;
    mvMinus_ = {bx, by, bw, 56};
    mvPlus_  = {bx + 1 * (bw + 12), by, bw, 56};
    zeroBtn_ = {bx + 2 * (bw + 12), by, bw, 56};
    stopBtn_ = {bx + 3 * (bw + 12), by, bw, 56};

    int row2Y = row1Y + canvasRow1H_ + M;
    int row2H = h - row2Y - M;
    if (row2H < 100) row2H = 100;  // margine di sicurezza, non dovrebbe capitare a 1280x720
    memCard_ = {M, row2Y, w - 2 * M, row2H};

    // v2.12 fix: la riga "Accordo automatico" partiva a memCard_.y+32, SOPRA
    // la spiegazione "Tocca il nome per andare, SALVA..." disegnata da
    // UI::card() a memCard_.y+50 - il bottone ci veniva disegnato sopra
    // (sovrapposizione segnalata dall'utente: "due righe scritte che si
    // sovrappongono e una parte al di sotto del tasto"). Spostata sotto la
    // spiegazione, con margine.
    atBtn_ = {memCard_.x + 16, memCard_.y + 80, 240, 44};   // v2.11/v2.12: riga "Accordo automatico"
    // v2.12: riquadro frequenza letta dalla radio via USB, accanto al
    // tasto Accorda (richiesta esplicita dell'utente) - vedi drawFreqBox_
    // in draw().
    atFreqBox_ = {atBtn_.x + atBtn_.w + 16, atBtn_.y, 180, 44};

    // v2.16 fix: "memorie 6 e 7 escono dal fondo della pagina" (segnalato dall'utente) -
    // con 3 colonne le 8 memorie andavano su 3 righe da 64 px fissi, oltre il bordo della
    // card. Ora si usano 4 colonne appena le celle restano larghe almeno 230 px, e il passo
    // delle righe si adatta allo spazio che resta davvero sotto la riga "Accordo".
    int cols = 4;
    while (cols > 1 && (memCard_.w - 32 - (cols - 1) * 16) / cols < 230) cols--;
    int cellW = (memCard_.w - 32 - (cols - 1) * 16) / cols;
    int goW = cellW * 2 / 3;
    int svW = cellW - goW - 8;
    int startY = atBtn_.y + atBtn_.h + 36;   // v2.12: segue la posizione del bottone Accorda + riga di stato sotto
    int rows = (LOOP_MEM_N + cols - 1) / cols;
    int availH = (memCard_.y + memCard_.h - 10) - startY;
    int pitch = rows > 0 ? availH / rows : 64;
    if (pitch > 64) pitch = 64;
    if (pitch < 40) pitch = 40;
    int btnH = pitch - 8;
    for (int i = 0; i < LOOP_MEM_N; i++) {
      int col = i % cols, row = i / cols;
      int rx = memCard_.x + 16 + col * (cellW + 16);
      int ry = startY + row * pitch;
      memGo_[i]   = {rx, ry, goW, btnH};
      memSave_[i] = {rx + goW + 8, ry, svW, btnH};
    }
  }

  int canvasRow1H_ = 220;
  bool hdrTwoRows_ = false;

  // v2.29: in colonna (doppio pannello) il contenuto non sta nei ~664 px: le memorie
  // finivano fuori dal fondo. Altezza richiesta = fino all'ultima riga di memorie; il .ino
  // fa scorrere il pannello (barra a destra, o le frecce della tastiera).
  int contentHeight(int w, int h) override {
    const int M = 16;
    if ((w - 2 * M) >= 760) return h;
    int hdrH = ((w - 2 * M) < 700) ? 112 : 64;
    int row2Y = M + hdrH + M + (2 * 180 + M) + M;
    int memW = w - 2 * M;
    int cols = 4;
    while (cols > 1 && (memW - 32 - (cols - 1) * 16) / cols < 230) cols--;
    int rows = (LOOP_MEM_N + cols - 1) / cols;
    int need = row2Y + 80 + 44 + 36 + rows * 64 + 10 + M;
    return need > h ? need : h;
  }

  // =====================================================================
  //  v2.11 - ACCORDO AUTOMATICO (ROS via CI-V)
  //
  //  Idea (confermata dall'utente, 02/12/2026): la radio e' sempre
  //  all'IC-705 collegato via USB (il Wi-Fi del Tab5 e' impegnato
  //  dall'AP della Loop, vedi guardia in draw()/onTouch()). Le 8
  //  memorie della Loop sono nominate con la frequenza in MHz (es.
  //  "7.100", "14.175"...) e la posizione del motore scende quasi
  //  linearmente al salire della frequenza. Sequenza:
  //
  //   1) interpola la posizione fra le due memorie piu' vicine alla
  //      frequenza letta dalla radio (coarsePositionFromFreq()) e ci
  //      manda il motore (loophttp::sendGoto) - NESSUNA trasmissione
  //      in questa fase;
  //   2) salva modo e livello di potenza RF attuali, forza il modo FM
  //      (0x05 - portante costante durante il PTT, necessaria per una
  //      lettura ROS affidabile: su SSB/CW senza modulare/tastare il
  //      meter non direbbe niente di utile) e abbassa la potenza a ~1W
  //      (TUNE_RF_LEVEL) - entrambi ripristinati IDENTICI a fine accordo;
  //   3) tasta il PTT via CI-V per pochi ms alla volta, legge il meter
  //      ROS (comando 15 12), stasta subito - una "camminata" (hill-
  //      climbing) che prova prima una direzione poi l'altra e si ferma
  //      appena il ROS e' <= 1.5 (accettabile per l'utente) o dopo
  //      MAX_PROBES letture;
  //   4) riporta il motore nella MIGLIOR posizione trovata (mai peggio
  //      del punto di partenza) e ripristina potenza E MODO originali -
  //      SEMPRE, anche se l'accordo viene annullato o la Loop si
  //      disconnette a meta' (vedi atAbort(), onExit(), tick() sopra).
  //
  //  Tempo di trasmissione: ogni lettura tasta per ~450ms al massimo
  //  (impostazione PROBE_KEY_MS+margine) con un tetto duro di sicurezza
  //  (HARD_KEY_MS) che stasta comunque anche se la risposta ROS non
  //  arriva mai - non si resta MAI tastati in attesa. Con MAX_PROBES=9
  //  il totale e' circa 4s di trasmissione cumulativa nel caso peggiore
  //  (molto meno dei 20-30s che l'utente ha giudicato eccessivi), piu'
  //  un tetto di sicurezza complessivo di 25s da quando parte la prima
  //  tastata (non conta il tempo per il solo spostamento grezzo, che
  //  non trasmette nulla).
  enum AtState {
    AT_OFF = 0,
    AT_WAIT_COARSE,                          // spostamento grezzo in corso (nessuna TX)
    AT_WAIT_SAVE_MODE,                       // legge il modo attuale, poi forza FM (serve una portante costante per il ROS)
    AT_WAIT_SAVE_POWER,                      // legge il livello di potenza attuale, poi lo abbassa per l'accordo
    AT_PROBE_KEY, AT_PROBE_SETTLE, AT_PROBE_READ, AT_PROBE_UNKEY,  // una lettura ROS
    AT_DECIDE,                               // decide il prossimo passo in base alle letture
    AT_STEP_MOVE,                            // un passo del motore fra una lettura e l'altra
    AT_GOTO_BEST, AT_WAIT_GOTO_BEST,         // torna al miglior punto trovato (ripristina anche la potenza, vedi sotto)
    AT_DONE_FLASH                            // messaggio finale mostrato per qualche secondo
  };
  static constexpr double SWR_TARGET_GOOD = 1.3;   // sotto questo: "ottimo", si ferma subito
  static constexpr double SWR_TARGET_OK   = 1.5;   // sotto questo: "accettabile", si ferma comunque
  static constexpr int    TUNE_RF_LEVEL   = 26;    // ~1W: 255/10W*1W, IC-705 in HF (10W max)
  static constexpr int    MAX_PROBES      = 9;     // letture ROS massime per tutto l'accordo
  static constexpr unsigned long PROBE_SETTLE_MS = 150;  // attesa dopo il PTT prima di leggere il ROS
  static constexpr unsigned long HARD_KEY_MS     = 800;  // tetto duro: stasta comunque entro questo tempo
  static constexpr unsigned long TUNE_WALL_MS    = 25000; // tetto di sicurezza totale dalla prima tastata
  static constexpr unsigned long MOVE_WAIT_MS    = 60000; // tetto per l'attesa di uno spostamento (nessuna TX, puo' essere lungo)

  AtState atState_ = AT_OFF;
  unsigned long atPhaseMs_ = 0;    // inizio della fase corrente (per i timeout)
  unsigned long atTxStartMs_ = 0;  // inizio della prima tastata (per TUNE_WALL_MS)
  String atStatusMsg_ = "";
  int savedPowerLevel_ = -1;
  uint8_t savedModeCode_ = 0, savedModeData_ = 0, savedModeFil_ = 0;
  bool savedModeValid_ = false;
  int32_t atCurPos_ = 0, atBestPos_ = 0, atStep_ = 50;
  double atBestSwr_ = 99.0, atLastSwr_ = 99.0;
  int atProbeCount_ = 0;
  int atDir_ = 0;          // direzione scelta per la camminata (+1/-1), valida solo da TS_TRY_PLUS in poi
  enum TrialStage { TS_BASELINE, TS_TRY_PLUS, TS_TRY_MINUS, TS_WALK };
  TrialStage atTrial_ = TS_BASELINE;

  // Converte il nome di una memoria ("7.100", "14.175"...) in MHz. Con il
  // punto decimale il valore e' gia' in MHz (convenzione delle memorie
  // dell'utente); senza punto ma con un numero grande si assume kHz
  // (es. "7100" -> 7.100 MHz), per restare robusti a entrambi i formati.
  static double atMemFreqMHz(const char *nm) {
    String s(nm);
    s.trim();
    if (s.length() == 0) return -1.0;
    bool hasDot = s.indexOf('.') >= 0;
    double v = s.toFloat();
    if (v <= 0.0) return -1.0;
    if (!hasDot && v > 1000.0) v /= 1000.0;
    return v;
  }

  // Interpola la posizione di partenza fra le due memorie piu' vicine alla
  // frequenza data (fuori dall'intervallo delle memorie: resta sul bordo
  // piu' vicino). outSpan = distanza in passi fra le due memorie usate
  // (serve per calibrare il passo iniziale della ricerca fine). Torna
  // false solo se nessuna memoria ha un nome interpretabile come
  // frequenza (Loop mai configurata).
  bool atCoarsePositionFromFreq(double freqMHz, int32_t &outPos, int32_t &outSpan) {
    struct Pt { double f; int32_t pos; };
    Pt pts[LOOP_MEM_N];
    int n = 0;
    for (int i = 0; i < LOOP_MEM_N; i++) {
      double f = atMemFreqMHz(loophttp::memories()[i].name);
      if (f > 0) pts[n++] = {f, loophttp::memories()[i].position};
    }
    if (n == 0) return false;
    for (int i = 1; i < n; i++) {   // insertion sort per frequenza - n <= 8, va benissimo
      Pt k = pts[i]; int j = i - 1;
      while (j >= 0 && pts[j].f > k.f) { pts[j + 1] = pts[j]; j--; }
      pts[j + 1] = k;
    }
    outSpan = 300;   // default se si resta sul bordo (nessun intervallo da misurare)
    if (freqMHz <= pts[0].f) { outPos = pts[0].pos; return true; }
    if (freqMHz >= pts[n - 1].f) { outPos = pts[n - 1].pos; return true; }
    for (int i = 0; i < n - 1; i++) {
      if (freqMHz >= pts[i].f && freqMHz <= pts[i + 1].f) {
        double t = (freqMHz - pts[i].f) / (pts[i + 1].f - pts[i].f);
        outPos = pts[i].pos + (int32_t) lroundf(t * (pts[i + 1].pos - pts[i].pos));
        outSpan = abs((int32_t) (pts[i + 1].pos - pts[i].pos));
        return true;
      }
    }
    return false;
  }

  void atStart() {
    if (atState_ != AT_OFF) return;
    if (!loophttp::isConnected() || !icomRadio_.isConnected() ||
        strcmp(icomRadio_.transportName(), "USB") != 0) {
      atStatusMsg_ = T("Condizioni non valide: serve Loop agganciata + IC-705 via USB", "Invalid conditions: Loop joined + IC-705 via USB required");
      return;   // niente da annullare, non e' mai partito (atState_ resta AT_OFF)
    }
    double freqMHz = icomRadio_.frequencyHz() / 1.0e6;
    int32_t coarsePos, span;
    if (!atCoarsePositionFromFreq(freqMHz, coarsePos, span)) {
      atStatusMsg_ = T("Nessuna memoria valida (nomi non interpretabili come frequenza)", "No valid memory (names not readable as frequencies)");
      return;
    }
    atCurPos_ = coarsePos;
    atBestPos_ = coarsePos;
    atStep_ = constrain(span / 15, 15, 150);
    atBestSwr_ = 99.0;
    atProbeCount_ = 0;
    atDir_ = 0;
    atTrial_ = TS_BASELINE;
    savedPowerLevel_ = -1;
    savedModeValid_ = false;
    // v2.12 fix: atTxStartMs_ NON veniva mai azzerato dopo il primo accordo
    // (ne' qui ne' in atAbort()/a fine AT_DONE_FLASH) - al secondo tentativo
    // restava il timestamp della primissima tastata della sessione, quindi
    // il controllo "tempo massimo superato" in cima ad atTick() (TUNE_WALL_MS
    // = 25s) scattava SUBITO al primo tick dopo AT_WAIT_COARSE (ogni
    // tentativo successivo al primo avviene quasi certamente piu' di 25s
    // dopo), interrompendo l'accordo prima ancora di arrivare alla prima
    // lettura ROS - il motore si era pero' gia' mosso (sendGoto() appena
    // sotto e' gia' partito) ed era ancora in movimento quando lo stato e'
    // tornato AT_OFF: da qui "il motore gira ma non verifica piu' il ROS"
    // segnalato dall'utente dal secondo tentativo in poi.
    atTxStartMs_ = 0;
    atStatusMsg_ = T("Spostamento grezzo in corso...", "Coarse positioning...");
    atPhaseMs_ = millis();
    loophttp::sendGoto(coarsePos);
    atState_ = AT_WAIT_COARSE;
  }

  // Interrompe subito l'accordo in qualunque fase si trovi: stasta il PTT
  // se necessario, ripristina la potenza se l'avevamo gia' salvata, e
  // torna al punto di partenza AT_OFF. Chiamata sia dall'utente (bottone
  // ANNULLA) sia automaticamente (onExit(), Loop disconnessa, timeout).
  void atAbort(const char *why) {
    if (atState_ == AT_OFF) return;
    bool wasKeyed = (atState_ == AT_PROBE_KEY || atState_ == AT_PROBE_SETTLE || atState_ == AT_PROBE_READ);
    if (wasKeyed) icomRadio_.setPtt(false);
    if (savedPowerLevel_ >= 0) { icomRadio_.setRfPowerLevel(savedPowerLevel_); savedPowerLevel_ = -1; }
    if (savedModeValid_) { icomRadio_.setModeVfo(true, savedModeCode_, savedModeData_, savedModeFil_); savedModeValid_ = false; }
    atStatusMsg_ = String(T("Accordo interrotto: ", "Tuning aborted: ")) + why;
    atState_ = AT_OFF;
  }

  // Un passo della macchina a stati, chiamato da tick() ad ogni giro -
  // mai bloccante piu' di una chiamata HTTP/CI-V (gia' cosi' per tutte le
  // altre funzioni di loophttp/icomRadio_ usate nel resto del pannello).
  void atTick() {
    if (atState_ == AT_OFF) return;
    unsigned long now = millis();

    // Tetto di sicurezza complessivo, SOLO da quando parte la prima tastata
    // (la sola fase che trasmette davvero) - vedi commento in testa al blocco.
    if (atTxStartMs_ != 0 && now - atTxStartMs_ > TUNE_WALL_MS) {
      atAbort(T("tempo massimo di accordo superato", "maximum tuning time exceeded"));
      return;
    }

    switch (atState_) {
      case AT_WAIT_COARSE:
        if (now - atPhaseMs_ > MOVE_WAIT_MS) { atAbort(T("il motore non ha risposto", "the motor did not respond")); return; }
        if (!loophttp::remoteMoving()) {
          atStatusMsg_ = T("Lettura modo attuale...", "Reading current mode...");
          icomRadio_.requestModeSelRaw();
          atPhaseMs_ = now;
          atState_ = AT_WAIT_SAVE_MODE;
        }
        break;

      case AT_WAIT_SAVE_MODE:
        if (icomRadio_.modeSelReady()) {
          savedModeCode_ = icomRadio_.lastModeSelCode();
          savedModeData_ = icomRadio_.lastModeSelData();
          savedModeFil_ = icomRadio_.lastModeSelFil();
          savedModeValid_ = true;
          atStatusMsg_ = T("Imposto FM per una lettura ROS affidabile...", "Setting FM for a reliable SWR reading...");
          icomRadio_.setModeVfo(true, 0x05, 0, 1);   // 0x05 = FM, portante costante durante il PTT
          icomRadio_.requestRfPowerLevel();
          atPhaseMs_ = now;
          atState_ = AT_WAIT_SAVE_POWER;
        } else if (now - atPhaseMs_ > 1000) {
          // il modo non si legge: non lo tocco (non saprei a cosa tornare dopo) -
          // avviso soltanto che tocca all'utente aver gia' messo FM/RTTY.
          savedModeValid_ = false;
          atStatusMsg_ = T("Modo non letto: verifica tu di essere gia' in FM o RTTY", "Mode not read: make sure you are already in FM or RTTY");
          icomRadio_.requestRfPowerLevel();
          atPhaseMs_ = now;
          atState_ = AT_WAIT_SAVE_POWER;
        }
        break;

      case AT_WAIT_SAVE_POWER:
        if (icomRadio_.rfPowerLevelReady()) {
          savedPowerLevel_ = icomRadio_.lastRfPowerLevel();
          atStatusMsg_ = T("Abbasso la potenza per l'accordo...", "Lowering power for tuning...");
          icomRadio_.setRfPowerLevel(TUNE_RF_LEVEL);
          atPhaseMs_ = now;
          atState_ = AT_PROBE_KEY;
        } else if (now - atPhaseMs_ > 1000) {
          // la radio non ha risposto alla lettura: procedo comunque (non posso
          // sapere il livello originale, quindi NON lo tocco - niente abbassamento
          // di potenza senza poterla ripristinare dopo).
          savedPowerLevel_ = -1;
          atStatusMsg_ = T("Potenza non letta: procedo senza cambiarla (verifica tu che sia bassa)", "Power not read: continuing without changing it (make sure it is low)");
          atState_ = AT_PROBE_KEY;
        }
        break;

      case AT_PROBE_KEY:
        atStatusMsg_ = T("Lettura ROS #", "Reading SWR #") + String(atProbeCount_ + 1) + "...";
        icomRadio_.setPtt(true);
        if (atTxStartMs_ == 0) atTxStartMs_ = now;   // v2.11: fa partire il tetto di sicurezza qui
        atPhaseMs_ = now;
        atState_ = AT_PROBE_SETTLE;
        break;

      case AT_PROBE_SETTLE:
        if (now - atPhaseMs_ > PROBE_SETTLE_MS) {
          icomRadio_.requestSwr();
          atPhaseMs_ = now;
          atState_ = AT_PROBE_READ;
        }
        break;

      case AT_PROBE_READ:
        if (icomRadio_.swrReady() || now - atPhaseMs_ > HARD_KEY_MS) {
          atLastSwr_ = icomRadio_.swrReady() ? icomRadio_.lastSwr() : 9.9;  // nessuna risposta -> trattato come "pessimo"
          icomRadio_.setPtt(false);
          atPhaseMs_ = now;
          atState_ = AT_PROBE_UNKEY;
        }
        break;

      case AT_PROBE_UNKEY:
        // piccola pausa senza trasmettere, per non incollare una tastata
        // alla successiva - non serve attendere risposta, solo tempo.
        if (now - atPhaseMs_ > 120) { atProbeCount_++; atState_ = AT_DECIDE; }
        break;

      case AT_DECIDE:
        atDecideNext();
        break;

      case AT_STEP_MOVE:
        if (now - atPhaseMs_ > MOVE_WAIT_MS) { atAbort(T("il motore non ha risposto", "the motor did not respond")); return; }
        if (!loophttp::remoteMoving()) atState_ = AT_PROBE_KEY;
        break;

      case AT_GOTO_BEST:
        atStatusMsg_ = T("Torno al miglior punto trovato...", "Returning to the best point found...");
        loophttp::sendGoto(atBestPos_);
        atPhaseMs_ = now;
        atState_ = AT_WAIT_GOTO_BEST;
        break;

      case AT_WAIT_GOTO_BEST:
        if (now - atPhaseMs_ > MOVE_WAIT_MS || !loophttp::remoteMoving()) {
          if (savedPowerLevel_ >= 0) {
            icomRadio_.setRfPowerLevel(savedPowerLevel_);
            savedPowerLevel_ = -1;
          }
          if (savedModeValid_) {
            icomRadio_.setModeVfo(true, savedModeCode_, savedModeData_, savedModeFil_);
            savedModeValid_ = false;
          }
          char buf[96];
          const char *verdict = (atBestSwr_ <= SWR_TARGET_GOOD) ? T("ottimo", "excellent") :
                                 (atBestSwr_ <= SWR_TARGET_OK) ? T("accettabile", "acceptable") : T("non accordata", "not tuned");
          snprintf(buf, sizeof(buf), T("Fine accordo (%s): ROS %.2f, posizione %ld", "Tuning done (%s): SWR %.2f, position %ld"), verdict, atBestSwr_, (long) atBestPos_);
          atStatusMsg_ = buf;
          atPhaseMs_ = now;
          atState_ = AT_DONE_FLASH;
        }
        break;

      case AT_DONE_FLASH:
        if (now - atPhaseMs_ > 6000) atState_ = AT_OFF;   // il messaggio resta visibile qualche secondo, poi si torna normali
        break;

      default: break;
    }
  }

  // Dopo ogni lettura ROS: decide se e' il momento di fermarsi (obiettivo
  // raggiunto o budget esaurito) oppure quale passo fare prima della
  // prossima lettura. Camminata in 3 fasi (atTrial_): TS_BASELINE (appena
  // letto il punto di partenza) -> prova +step; TS_TRY_PLUS -> se ha
  // migliorato si continua in quella direzione (TS_WALK), altrimenti si
  // torna alla partenza e si prova -step; TS_TRY_MINUS -> se migliora si
  // cammina in quella direzione, altrimenti ci si ferma sul migliore gia'
  // trovato (sempre almeno il punto di partenza, mai peggio); TS_WALK ->
  // si continua finche' migliora, ci si ferma appena peggiora.
  void atDecideNext() {
    if (atLastSwr_ < atBestSwr_) { atBestSwr_ = atLastSwr_; atBestPos_ = atCurPos_; }

    bool reachedGoal = (atLastSwr_ <= SWR_TARGET_OK);
    bool outOfProbes = (atProbeCount_ >= MAX_PROBES);
    if (reachedGoal || outOfProbes) { atState_ = AT_GOTO_BEST; return; }

    switch (atTrial_) {
      case TS_BASELINE:
        atTrial_ = TS_TRY_PLUS;
        atDir_ = +1;
        atCurPos_ += atStep_;
        loophttp::sendMove(atStep_);
        break;

      case TS_TRY_PLUS:
        if (atLastSwr_ <= atBestSwr_) {   // +step e' il migliore finora -> direzione giusta, si continua
          atTrial_ = TS_WALK;
          atCurPos_ += atStep_;
          loophttp::sendMove(atStep_);
        } else {                          // +step non ha aiutato -> torna alla partenza e un passo oltre, in -
          atTrial_ = TS_TRY_MINUS;
          atDir_ = -1;
          int32_t target = atBestPos_ - atStep_;   // atBestPos_ e' ancora il punto di partenza qui
          int32_t delta = target - atCurPos_;
          atCurPos_ = target;
          loophttp::sendMove(delta);
        }
        break;

      case TS_TRY_MINUS:
        if (atLastSwr_ <= atBestSwr_) {   // -step e' il migliore finora -> si continua in quella direzione
          atTrial_ = TS_WALK;
          atCurPos_ += atDir_ * atStep_;
          loophttp::sendMove(atDir_ * atStep_);
        } else {                          // ne' +step ne' -step hanno aiutato -> si resta sul punto di partenza
          atState_ = AT_GOTO_BEST;
          return;
        }
        break;

      case TS_WALK:
        if (atLastSwr_ <= atBestSwr_) {   // ancora meglio (o pari): si continua nella stessa direzione
          atCurPos_ += atDir_ * atStep_;
          loophttp::sendMove(atDir_ * atStep_);
        } else {                          // peggiorato: ci si ferma sul migliore gia' trovato
          atState_ = AT_GOTO_BEST;
          return;
        }
        break;
    }
    atPhaseMs_ = millis();
    atState_ = AT_STEP_MOVE;
  }
};
