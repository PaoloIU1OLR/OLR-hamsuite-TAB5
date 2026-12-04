// panel_sat.h - Satelliti (passaggi, tracking, Doppler, calibrazione, invio al Rotore
// e log rapido del QSO), PORTATO dalla OLR Suite Cardputer v2.8: il motore e' sat_core.h.
// Dalla v0.70 il Doppler e' anche AGGANCIATO ALLA RADIO (sat_doppler.h), usando lo
// stesso radioLink/Icom705Link condiviso con Cluster - non un collegamento CAT dedicato.
//
// v1.4x: RIDISEGNATO A CARD (ui_widgets.h, stesso stile di Loop/Rotore v1.37), su
// richiesta esplicita dell'utente (21/11/2026), con tre richieste precise:
//  1. "lista selezionabile [...] a tendina, [...] ordinati per tempo mancante al
//     passaggio in ordine crescente" -> satcore::passBuildView() ordina gia' cosi'
//     (qsort su Pass.aos, vedi sat_core.h): qui diventa un selettore a tendina in
//     cima allo schermo (selector_/ddList_), non piu' una lista "Passaggi" a tutto
//     schermo separata dal "Tracking". Niente piu' due tab: tutto in una schermata.
//  2. "tutti i dati che compaiono sul cardputer [...] arricchire visto il display
//     grande" -> il merge delle due pagine "Tracking"/"dettagli passaggio" della
//     Cardputer (drawTracking() + trkPage==1) in un'unica card "Dati satellite" (AZ/EL,
//     direzione/range/range-rate, fase AOS/LOS, punto sotto il satellite, AOS/MAX/LOS
//     con azimut e durata, NORAD+eta' TLE, transponder+RX/TX corretti+Doppler+tono), PIU'
//     la vista polare della Cardputer (drawPolar/polarXY, qui ridisegnata con la palette
//     del progetto) in una card a parte - su schermo piccolo erano o uno o l'altro, qui
//     stanno insieme sempre.
//  3. "sotto [...] la possibilita di inviare il passaggio a rotore, impostare e gestire
//     doppler sulla radio, un pulsante per mettere a log un qso [...] freq tx e freq rx.
//     se il passaggio viene inviato al rotore dovra comparire l'indicazione di stato del
//     rotore e la posizione" -> tre card in fondo: Rotore (stato/calibrazione/invio E,
//     NUOVO rispetto alla Cardputer, la posizione live del rotore - rotornow::remoteAz()/
//     remoteEl(), gia' ricevuta via heartbeat ma mai mostrata qui prima), Radio/Doppler
//     (aggancia/sgancia/blocca, come prima), e Log QSO (NUOVO: "Log QSO rapido" apre il
//     pannello Log gia' precompilato con banda/modo/frequenze TX-RX corrette per Doppler/
//     nome satellite - vedi qso_log.h e PanelNav in panel_base.h per il cambio pannello).
//
// Migliorie aggiunte di mia iniziativa, visto lo schermo grande (21/11/2026):
//  - Selezione automatica del primo passaggio (il piu' vicino) appena la lista e' pronta,
//    senza dover toccare una riga - sulla Cardputer/versione precedente serviva sempre un
//    tocco esplicito.
//  - La card Rotore mostra SEMPRE posizione e stato di collegamento del rotore quando
//    agganciato (non solo quando un passaggio e' stato inviato), perche' il dato arriva
//    comunque dal heartbeat ESP-NOW (espnow_loop_rotor.h) e prima non veniva mai mostrato
//    in questo pannello.
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../ui_widgets.h"
#include "../wifi_mgr.h"   // v1.99: WifiMgr::isConnected() per l'auto-aggiornamento TLE
#include "../sat_core.h"
#include "../sat_doppler.h"
#include "../config.h"
#include "../radio_icom705_link.h"
#include "../qso_log.h"
#include "../http_loop_rotor.h"   // v2.22: invio del passaggio al rotore via WiFi/HTTP (/api/passload)
#include <M5Unified.h>
#include <time.h>
#include <math.h>

class LogPanel;   // forward: solo per il puntatore del "Log QSO rapido" (vedi .ino)

class SatPanel : public Panel {
public:
  // radio puo' essere nullptr (nessun collegamento IC-705 impostato): il tracking
  // funziona comunque, solo senza Doppler automatico sulla radio. logPanel/panelIdxLog
  // servono solo per "Log QSO rapido" (v1.4x) - se logPanel e' nullptr il tasto resta
  // disabilitato invece di bloccare il resto del pannello.
  // v1.99: + panelIdxRadar, indice di RadarPanel in panels[] - su richiesta
  // dell'utente "Radar satelliti" non ha piu' una voce propria nel menu
  // laterale, si raggiunge da un bottone qui dentro (stesso schema PanelNav
  // gia' usato per "Log QSO rapido"). -1 = bottone disabilitato.
  SatPanel(OlrConfig &cfg, Icom705Link *radio, LogPanel *logPanel = nullptr, int panelIdxLog = -1,
           int panelIdxRadar = -1)
      : cfg_(cfg), radio_(radio), logPanel_(logPanel), panelIdxLog_(panelIdxLog), panelIdxRadar_(panelIdxRadar) {}

  const char *name() const override { return T("Satelliti", "Satellites"); }

  // v1.90: caricamento satelliti/TLE + posizione stazione, ora richiamabile
  // anche da fuori (Radar Satelliti, home, ricerca automatica in tick()):
  // prima avveniva solo aprendo questo pannello, quindi il Radar aperto per
  // primo diceva "Locatore non impostato" anche col locatore gia' in Settaggi.
  void prepare() {
    if (!inited_) {
      satcore::loadSats();
      satcore::loadTle();
      // v2.1x: rilegge l'ultimo elenco passaggi salvato su SD (se c'e') -
      // cosi' dopo un riavvio la home/il Radar mostrano subito un risultato
      // (con la sua eta', vedi updateHomeInfo() nel .ino) invece di restare
      // su "Ricerca passaggi..." per tutta la durata della prima ricerca
      // automatica qui sotto in tick(). Richiesta esplicita dell'utente
      // ("ad ogni avvio ricomincia da capo").
      // v2.1x fix (01/12/2026, segnalato dall'utente su hardware vero: "Prossimo
      // passaggio viene calcolato sempre"): se la cache e' stata letta con successo,
      // lastAutoPred_ parte comunque da 0 ad ogni boot (e' una variabile in RAM,
      // non persistita), quindi la condizione "lastAutoPred_ == 0" sotto in tick()
      // faceva scattare SEMPRE una ricerca completa subito dopo l'avvio, anche con
      // una cache appena salvata e ancora fresca (< 6h). Si inizializza invece
      // lastAutoPred_ con l'eta' della cache: la ricerca automatica riparte solo
      // se la cache manca o ha davvero piu' di 6 ore.
      if (satcore::loadPassesCache()) {
        lastAutoPred_ = satcore::predCacheEpoch();
      }
      inited_ = true;
    }
    if (cfg_.locator != lastLoc_ || cfg_.stationAltM != lastAlt_) {
      satcore::qthAltM() = cfg_.stationAltM;   // quota stazione (v0.84, da Settaggi)
      satcore::applyQth(cfg_.locator.c_str());
      lastLoc_ = cfg_.locator;
      lastAlt_ = cfg_.stationAltM;
    }
  }

  // v1.99: aggiorna i TLE da soli se obsoleti, invece di doverlo chiedere
  // ogni volta col bottone "Aggiorna TLE" - su richiesta esplicita
  // dell'utente ("non deve scaricarli ad ogni accensione, solo se
  // obsoleti"). Chiamata SOLO da onEnter() (non da prepare(), che tick()
  // richiama ad ogni giro anche a pannello chiuso) - updateTleNow() resta
  // sincrona/bloccante per qualche secondo (vedi nota in sat_core.h e nel
  // .ino): deliberatamente NON fatta scattare in sottofondo mentre l'utente
  // sta usando un altro pannello, dove un blocco improvviso senza causa
  // visibile sarebbe anche piu' fastidioso del bottone manuale. Un SOLO
  // tentativo per sessione (autoTleChecked_), non ad ogni apertura del
  // pannello. *** Ancora bloccante quando scatta: non e' la soluzione al
  // touch lento segnalato, solo evita i download inutili ad ogni
  // accensione quando i TLE sono gia' freschi. ***
  void maybeAutoUpdateTle() {
    if (autoTleChecked_) return;
    if (!satcore::clockSet() || !WifiMgr::isConnected()) return; // ritenta al prossimo prepare()
    autoTleChecked_ = true; // un solo tentativo per sessione, riuscito o no
    if (!tleIsStale()) return;
    statusMsg_ = satcore::updateTleNow();
    statusColor_ = statusMsg_.startsWith(T("TLE aggiornati", "TLE updated")) ? Theme::COL_OK : Theme::COL_ERR;
  }

  // "Obsoleto" = manca del tutto (mai scaricato, SD vuota) o piu' vecchio
  // della soglia, per almeno un satellite reale (demo escluso).
  bool tleIsStale() const {
    constexpr float kMaxAgeDays = 3.0f;
    for (int i = 0; i < satcore::nSats(); i++) {
      if (satcore::sats()[i].norad == DEMO_NORAD) continue;
      if (!satcore::sats()[i].hasTle) return true;
      if (satcore::tleAgeDays(i) > kMaxAgeDays) return true;
    }
    return false;
  }

  void onEnter() override {
    lastLoc_ = "\x01";   // forza applyQth() all'ingresso, come prima
    prepare();
    maybeAutoUpdateTle();   // v1.99: solo qui, mai in sottofondo da tick() - vedi commento sopra
    espnow_loop_rotor_init();   // idempotente: aggancia un pairing salvato (v0.81)
    rotornow::setScreenActive(true);
    if (!favLoaded_) { favOnly_ = cfg_.satFavOnly; favLoaded_ = true; }   // v2.04
  }
  void onExit() override { rotornow::setScreenActive(false); }

  void draw(M5Canvas &canvas) override {
    layout(canvas.width(), canvas.height());
    canvas.fillScreen(Theme::COL_BG);

    // Lista passaggi: sempre ricostruita (leggera), ordinata per AOS crescente da
    // satcore::passBuildView() - e' il requisito 1) dell'utente, gia' garantito dal
    // motore (qsort su Pass.aos), qui si tratta solo di presentarla a tendina.
    passCount_ = satcore::passBuildView(passIdx_, favOnly_);
    // v1.90: passaggio selezionato finito da piu' di un minuto -> si passa
    // da soli al prossimo (prima restava "TERMINATO" finche' non si toccava
    // l'elenco). Non con la radio agganciata: lo sgancio lo decide l'utente.
    if (satSelected_ && satcore::trkPassOk() && satcore::clockSet() &&
        satcore::nowEpoch() > satcore::trkPass().los + 60 && satdop::engState() == satdop::ENG_OFF)
      satSelected_ = false;
    // Selezione automatica del primo passaggio (il piu' vicino), una volta sola finche'
    // l'utente non sceglie altro o la lista resta vuota - miglioria rispetto a prima.
    if (!satSelected_ && passCount_ > 0) selectPass(passIdx_[0]);

    drawHeader(canvas);

    if (!satcore::qthOk()) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(T("Locatore non impostato o non valido - vai in Settaggi.", "Locator missing or invalid - go to Settings."), statusX_, statusY_);
    } else if (statusMsg_.length()) {
      canvas.setTextColor(statusColor_);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(statusMsg_, statusX_, statusY_);
    }

    drawSelector(canvas);

    if (satSelected_ && satcore::trkPassOk()) {
      drawDataCard(canvas);
      drawPolarCard(canvas);
      drawRotorCard(canvas);
      drawDopplerCard(canvas);
      drawLogCard(canvas);
    } else {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(passCount_ > 0 ? T("Seleziona un passaggio dall'elenco sopra.", "Select a pass from the list above.")
                                        : T("Nessun passaggio nelle prossime 24h - tocca \"Cerca passaggi\".", "No passes in the next 24h - tap \"Find passes\"."),
                         dataCard_.x + 20, dataCard_.y + 20);
    }

    // La tendina si disegna PER ULTIMA, sopra a tutto il resto (e' un overlay modale).
    if (dropdownOpen_) drawDropdown(canvas);
  }

  // v2.28: Esc da tastiera fisica chiude la tendina (invece di tornare alla Home)
  bool wantsKey(const KeyEvent &ev) override { return dropdownOpen_ && ev.action == KeyAction::Esc; }
  void onKey(const KeyEvent &ev) override { if (ev.action == KeyAction::Esc) dropdownOpen_ = false; }

  void onTouch(int x, int y) override {
    // Con la tendina aperta, il tocco va SOLO a lei (modale): un tocco fuori dalle
    // righe la chiude senza fare altro, cosi' come un tocco su una riga seleziona e
    // chiude. Questo evita di premere per sbaglio un bottone sottostante.
    if (dropdownOpen_) { onTouchDropdown(x, y); return; }

    if (UI::hit(x, y, searchBtn_)) { if (!satcore::predRunning()) satcore::predStart(); return; }
    if (UI::hit(x, y, tleBtn_)) {
      statusMsg_ = satcore::updateTleNow();
      statusColor_ = statusMsg_.startsWith(T("TLE aggiornati", "TLE updated")) ? Theme::COL_OK : Theme::COL_ERR;
      return;
    }
    if (UI::hit(x, y, favBtn_)) { favOnly_ = !favOnly_; cfg_.satFavOnly = favOnly_; configSave(cfg_); return; }   // v2.04
    if (panelIdxRadar_ >= 0 && UI::hit(x, y, radarBtn_)) { PanelNav::requestSwitch(panelIdxRadar_); return; }
    if (UI::hit(x, y, selector_)) { dropdownOpen_ = passCount_ > 0; return; }

    if (!satSelected_ || !satcore::trkPassOk()) return;
    onTouchData(x, y);
    onTouchRotor(x, y);
    onTouchDoppler(x, y);
    onTouchLog(x, y);
  }

  // v1.5x: usato dal nuovo pannello "Radar Satelliti" (panel_radar.h) per aprire qui
  // direttamente un passaggio scelto la', senza duplicare la logica di selezione/
  // calibrazione gia' scritta in selectPass() - stesso schema del "Log QSO rapido"
  // (PanelNav), ma nel verso opposto (Radar -> Satelliti invece di Satelliti -> Log).
  void focusPass(int passSlot) { selectPass(passSlot); }

  // Richiamato dal main loop del .ino, sempre (come Loop/Rotore): ricerca passaggi in
  // background e inseguimento continuo del rotore quando serve.
  // v2.12: budgetMs inoltrato a satcore::predTick() - il .ino passa un
  // valore piu' alto quando Satelliti/Radar non sono la vista attiva (vedi
  // nota su predTick() in sat_core.h).
  void tick(unsigned long predBudgetMs = 4) {
    rhTick();   // v2.22: invio passaggio al rotore via WiFi (vedi rhTick())
    time_t tn = time(nullptr);
    if (!satcore::clockSet()) {
      if (tn > 1700000000L) satcore::setClockFromUnix(tn);
    } else if (tn > 1700000000L && millis() - lastClockCheckMs_ > 60000UL) {
      // v1.90: riallinea l'orologio interno di satcore:: se l'ora di sistema
      // e' stata corretta dopo (NTP arrivato dopo l'RTC, o RTC impreciso):
      // prima veniva preso una volta sola e poi mai piu' aggiornato.
      lastClockCheckMs_ = millis();
      long diff = (long) (tn - 946684800L) - (long) satcore::nowEpoch();
      if (diff > 2 || diff < -2) satcore::setClockFromUnix(tn);
    }
    // v1.90: ricerca passaggi automatica - al primo momento utile (ora e
    // locatore validi) e poi ogni 6 ore, senza dover toccare "Cerca
    // passaggi" (che resta per forzarla a mano). Serve anche ai widget
    // della home e al Radar.
    if (satcore::clockSet() && cfg_.locator.length() >= 4) {
      prepare();
      uint32_t now = satcore::nowEpoch();
      if (satcore::qthOk() && !satcore::predRunning() &&
          (lastAutoPred_ == 0 || now - lastAutoPred_ > 6UL * 3600UL)) {
        lastAutoPred_ = now;
        satcore::predStart();
      }
    }
    satcore::predTick(predBudgetMs);
    satcore::rotorTrackTick();
    if (radio_) satdop::step(*radio_);
  }

private:
  OlrConfig &cfg_;
  Icom705Link *radio_;
  LogPanel *logPanel_;
  int panelIdxLog_;
  int panelIdxRadar_ = -1;   // v1.99
  bool inited_ = false;
  String lastLoc_ = "\x01";   // v1.90: ultimo locatore/quota applicati (prepare())
  int lastAlt_ = -32768;
  uint32_t lastAutoPred_ = 0;    // v1.90: epoca dell'ultima ricerca automatica
  unsigned long lastClockCheckMs_ = 0;
  bool autoTleChecked_ = false;  // v1.99: un solo tentativo di auto-aggiornamento TLE per sessione

  bool favOnly_ = false;
  bool favLoaded_ = false;   // v2.04: favOnly_ caricato da OlrConfig una volta sola
  bool satSelected_ = false;
  bool dropdownOpen_ = false;
  int ddScroll_ = 0;   // v2.12: offset di scorrimento della tendina (vedi drawDropdown()/onTouchDropdown())
  static constexpr int ddRowsMax_ = 9;   // v2.12: righe visibili fisse nella tendina, oltre si scorre
  String statusMsg_;
  uint32_t statusColor_ = Theme::COL_TEXT_DIM;

  int passIdx_[satcore::MAX_PASSES];
  int passCount_ = 0;

  float calibTargetAz_ = 0, calibHalfSpan_ = 0;

  // ======================================================================
  //  v2.22 - PASSAGGIO AL ROTORE VIA WIFI/HTTP (Tab5: niente ESP-NOW)
  // ----------------------------------------------------------------------
  // Richiesta dell'utente: inviare l'INTERO passaggio al rotore (come faceva il Cardputer via
  // ESP-NOW con RCMD_PASS_LOAD) usando lo stesso "escamotage" della Loop: il Tab5 si aggancia
  // per qualche secondo alla rete AP del rotore (OLR_Rotor), manda il passaggio a /api/passload
  // e si stacca - da li' il rotore lo segue da solo col proprio orologio. Se l'IC-705 era
  // collegato in WiFi, prima lo si stacca (come per la Loop: disconnect() immediato e attesa che
  // il suo task di rete sia uscito) e alla fine lo si ricollega da solo, cosi' il WiFi torna alla
  // radio per il Doppler. Con la radio via USB il WiFi e' libero e la radio non si tocca.
  enum RhState { RH_IDLE, RH_RADIO_OFF, RH_CONNECTING, RH_SEND, RH_RELEASE, RH_RADIO_ON, RH_DONE, RH_ERROR };
  RhState rh_ = RH_IDLE;
  unsigned long rhMs_ = 0, rhIdleMs_ = 0;
  bool rhIdleSeen_ = false, rhRadioWasWifi_ = false, rhSentOk_ = false;
  String rhMsg_;

  bool rhBusy() const { return rh_ != RH_IDLE && rh_ != RH_DONE && rh_ != RH_ERROR; }
  bool rhNeedCalib() const {
    return satcore::trkPassOk() && (!rotorhttp::calibrated() || rotorhttp::trackedSatId() != satcore::trkSat());
  }
  void rhFail(const String &why) {
    rotorhttp::disconnect();
    rhMsg_ = why;
    rh_ = rhRadioWasWifi_ ? RH_RADIO_ON : RH_ERROR;   // anche in caso d'errore si riaggancia la radio
    rhSentOk_ = false;
    rhMs_ = millis();
  }

  void rhStart() {
    if (rhBusy() || !satcore::trkPassOk()) return;
    if (radio_ && satdop::engState() != satdop::ENG_OFF) satdop::disengage(*radio_);
    rhSentOk_ = false;
    rhMsg_ = "";
    rhRadioWasWifi_ = radio_ && cfg_.radioType == 0 && radio_->busy() && strcmp(radio_->transportName(), "WiFi") == 0;
    if (rhRadioWasWifi_) {
      radio_->disconnect();   // immediato (niente ripristino: la radio sta per diventare irraggiungibile)
      rh_ = RH_RADIO_OFF;
      rhIdleSeen_ = false;
    } else {
      if (loophttp::isActive()) loophttp::disconnect();
      rotorhttp::connect(cfg_.rotorApSsid, cfg_.rotorApPass);
      rh_ = RH_CONNECTING;
    }
    rhMs_ = millis();
  }

  void rhReconnectRadio() {
    if (!radio_ || cfg_.radioType != 0) return;
    icom705::Config c = {};
    c.mode = cfg_.radioMode;
    cfg_.radioSsid.toCharArray(c.ssid, sizeof(c.ssid));
    cfg_.radioWpass.toCharArray(c.wpass, sizeof(c.wpass));
    cfg_.radioIp.toCharArray(c.ip, sizeof(c.ip));
    cfg_.radioUser.toCharArray(c.user, sizeof(c.user));
    cfg_.radioPass.toCharArray(c.pass, sizeof(c.pass));
    c.audio = (cfg_.radioMode != 2) ? 1 : 0;
    radio_->setCivAddr(cfg_.radioCivAddr);
    radio_->setConfig(c);
    radio_->begin();
  }

  void rhTick() {
    unsigned long now = millis();
    switch (rh_) {
      case RH_RADIO_OFF: {   // aspetta che il task di rete del 705 sia davvero uscito (come panel_loop.h)
        bool idle = !radio_->busy();
        if (idle) { if (!rhIdleSeen_) { rhIdleSeen_ = true; rhIdleMs_ = now; } } else rhIdleSeen_ = false;
        if ((rhIdleSeen_ && now - rhIdleMs_ > 150) || now - rhMs_ > 2500) {
          if (loophttp::isActive()) loophttp::disconnect();
          rotorhttp::connect(cfg_.rotorApSsid, cfg_.rotorApPass);
          rh_ = RH_CONNECTING; rhMs_ = now;
        }
        break;
      }
      case RH_CONNECTING:   // rotorhttp::poll() gira gia' da RotorPanel::tick() ad ogni giro di loop()
        if (rotorhttp::isConnected()) { rh_ = RH_SEND; rhMs_ = now; }
        else if (rotorhttp::hadError() || now - rhMs_ > 12000)
          rhFail(String(T("Rotore non raggiunto: ", "Rotator not reached: ")) + rotorhttp::lastError());
        break;
      case RH_SEND: {
        if (now - rhMs_ < 300) break;   // un attimo di assestamento dopo l'aggancio
        String body, reply;
        if (!satcore::rotorPassBody(body, rotorhttp::calibCenterAz(), rotorhttp::azReverse(),
                                    rotorhttp::trimDeciDeg(), rotorhttp::elTrimDeciDeg())) {
          rhFail(T("Passaggio non valido o gia' terminato", "Pass invalid or already ended"));
          break;
        }
        if (!rotorhttp::sendPass(body, reply)) { rhFail(String(T("Invio fallito: ", "Send failed: ")) + rotorhttp::lastError()); break; }
        rhSentOk_ = true;
        rotorhttp::trackedSatId() = satcore::trkSat();
        rhMsg_ = String(T("Passaggio caricato nel rotore (", "Pass loaded into the rotator (")) + reply + ")";
        rotorhttp::disconnect();
        rh_ = rhRadioWasWifi_ ? RH_RADIO_ON : RH_DONE;
        rhMs_ = now;
        break;
      }
      case RH_RADIO_ON:
        // modo AP: la rete e' la radio stessa, basta una breve pausa dopo aver lasciato il rotore.
        // Modo "rete di casa": serve prima che WifiMgr riagganci casa (il .ino attende 4 s di quiete).
        if (cfg_.radioMode == 1) {
          if (WifiMgr::isConnected() || now - rhMs_ > 25000) { rhReconnectRadio(); rh_ = rhSentOk_ ? RH_DONE : RH_ERROR; rhMs_ = now; }
        } else if (now - rhMs_ > 1500) {
          rhReconnectRadio(); rh_ = rhSentOk_ ? RH_DONE : RH_ERROR; rhMs_ = now;
        }
        break;
      default: break;
    }
  }

  String rhStatusText(uint32_t &col) const {
    col = Theme::COL_TEXT_DIM;
    switch (rh_) {
      case RH_RADIO_OFF:  col = Theme::COL_WARN; return T("Libero il WiFi dalla radio...", "Freeing WiFi from the radio...");
      case RH_CONNECTING: col = Theme::COL_WARN; return String(T("Mi collego al rotore (", "Connecting to the rotator (")) + cfg_.rotorApSsid + ")...";
      case RH_SEND:       col = Theme::COL_WARN; return T("Invio del passaggio...", "Sending the pass...");
      case RH_RADIO_ON:   col = Theme::COL_WARN; return rhSentOk_ ? String(T("Caricato - riaggancio la radio...", "Loaded - reconnecting the radio..."))
                                                                 : String(rhMsg_ + T(" - riaggancio la radio...", " - reconnecting the radio..."));
      case RH_DONE:       col = Theme::COL_OK;   return rhMsg_ + (rhRadioWasWifi_ ? T(". Radio ricollegata: riaggancia il Doppler.", ". Radio reconnected: re-engage Doppler.") : "");
      case RH_ERROR:      col = Theme::COL_ERR;  return rhMsg_;
      default: break;
    }
    if (!satcore::trkPassOk()) return T("Nessun passaggio selezionato.", "No pass selected.");
    if (rhSentOk_) { col = Theme::COL_OK; return T("Passaggio caricato: il rotore lo segue da solo.", "Pass loaded: the rotator follows it on its own."); }
    return String(T("Rotore via WiFi (rete ", "Rotator via WiFi (network ")) + cfg_.rotorApSsid + ")";
  }

  void drawRotorCardHttp(M5Canvas &canvas, int y) {
    int x = rotorCard_.x + 16, w = rotorCard_.w - 32;
    uint32_t col;
    String st = rhStatusText(col);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(col);
    Theme::drawFit(canvas, st, x, y, w);
    y += 24;
    bool needCalib = rhNeedCalib();
    if (satcore::trkPassOk() && needCalib && !rhBusy()) {
      canvas.setTextColor(Theme::COL_WARN);
      Theme::drawFit(canvas, String(T("Ruota il TREPPIEDE: boom verso ", "Turn the TRIPOD: boom towards ")) + String(calibTargetAz_, 0) +
                         T(" gradi (bussola), poi conferma.", " degrees (compass), then confirm."), x, y, w);
    }
    y += 28;
    int mainW = w * 60 / 100;
    rotSendBtn_ = {x, y, mainW - 6, 44};
    rotRecalBtn_ = {x + mainW, y, w - mainW, 44};
    rotCalibConfirm_ = rotSendBtn_;
    rotCalibInvert_ = rotRecalBtn_;
    if (!satcore::trkPassOk()) return;
    if (rhBusy()) {
      UI::button(canvas, rotSendBtn_, T("In corso...", "Working..."), UI::Btn::SECONDARY);
      return;
    }
    if (needCalib) {
      UI::button(canvas, rotSendBtn_, T("Confermato: invia", "Confirmed: send"), UI::Btn::PRIMARY);
      UI::button(canvas, rotRecalBtn_, T("Inverti AZ", "Reverse AZ"), UI::Btn::SECONDARY);
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      Theme::drawFit(canvas, rotorhttp::azReverse() ? T("(azimut: invertito)", "(azimuth: reversed)") : T("(azimut: normale)", "(azimuth: normal)"),
                     x, y + 52, w);
    } else {
      UI::button(canvas, rotSendBtn_, rhSentOk_ ? T("Rimanda", "Resend") : T("Invia passaggio", "Send pass"), UI::Btn::PRIMARY);
      UI::button(canvas, rotRecalBtn_, T("Scalibra", "Uncalibrate"), UI::Btn::WARN);
    }
  }

  void onTouchRotorHttp(int x, int y) {
    if (!satcore::trkPassOk() || rhBusy()) return;
    if (rhNeedCalib()) {
      if (UI::hit(x, y, rotCalibConfirm_)) {
        rotorhttp::calibCenterAz() = calibTargetAz_;
        rotorhttp::calibrated() = true;
        rotorhttp::trackedSatId() = satcore::trkSat();
        rhStart();
        return;
      }
      if (UI::hit(x, y, rotCalibInvert_)) { rotorhttp::azReverse() = !rotorhttp::azReverse(); rotorhttp::cfgDirty() = true; return; }
    } else {
      if (UI::hit(x, y, rotSendBtn_)) { rhStart(); return; }
      if (UI::hit(x, y, rotRecalBtn_)) { rotorhttp::calibrated() = false; rhSentOk_ = false; return; }
    }
  }

  using Rect = UI::Rect;
  int lastW_ = 0, lastH_ = 0;
  bool hdrTwoRows_ = false;   // v2.29

  // v2.29: in colonna (doppio pannello/verticale) Dati, Vista polare, Rotore, Doppler e Log
  // non stanno nei ~664 px (la card Rotore era tagliata in fondo): si scorre.
  int contentHeight(int w, int h) override {
    const int M = 16;
    if ((w - 2 * M) >= 760) return h;
    int hdrH = ((w - 2 * M) < 900) ? 108 : 56;
    int row1Y = M + hdrH + 22 + 52 + 16;
    int row2Y = row1Y + (2 * 220 + M) + M;
    int need = row2Y + 3 * 210 + M;
    return need > h ? need : h;
  }
  Rect hdr_, searchBtn_, tleBtn_, favBtn_, radarBtn_, selector_, ddList_;
  Rect ddNavUp_, ddNavDn_;   // v2.12: bottoni Su/Giu della tendina
  Rect dataCard_, polarCard_, rotorCard_, dopplerCard_, logCard_;
  int statusX_ = 0, statusY_ = 0;
  // righe toccabili dentro le card (ricalcolate ad ogni layout(), come dentro Loop/Rotore)
  Rect rotCalibConfirm_, rotCalibInvert_, rotSendBtn_, rotRecalBtn_;
  Rect xpPrev_, xpNext_, dopEngageBtn_, dopDisengageBtn_, dopLockBtn_, logBtn_;

  // ---------------- layout ----------------
  void layout(int w, int h) {
    if (w <= 0 || h <= 0) return;
    lastW_ = w; lastH_ = h;
    const int M = 16;

    // v2.29: sotto i 900 px (doppio pannello, foto dell'utente del 04/12/2026) i 4 tasti a
    // destra del titolo uscivano a sinistra coprendo "Satelliti": intestazione su due righe,
    // titolo sopra e i tasti divisi in parti uguali sotto.
    hdrTwoRows_ = (w - 2 * M) < 900;
    hdr_ = {M, M, w - 2 * M, hdrTwoRows_ ? 108 : 56};
    if (hdrTwoRows_) {
      int n = (panelIdxRadar_ >= 0) ? 4 : 3, gap = 10;
      int bw = (hdr_.w - 24 - (n - 1) * gap) / n, by = hdr_.y + 58, bx = hdr_.x + 12;
      if (panelIdxRadar_ >= 0) { radarBtn_ = {bx, by, bw, 40}; bx += bw + gap; } else radarBtn_ = {0, 0, 0, 0};
      favBtn_    = {bx, by, bw, 40}; bx += bw + gap;
      tleBtn_    = {bx, by, bw, 40}; bx += bw + gap;
      searchBtn_ = {bx, by, bw, 40};
    } else {
    int bw1 = 150, bw2 = 170, bw3 = 170, bw4 = 130, gap = 10;
    searchBtn_ = {hdr_.x + hdr_.w - bw1, hdr_.y + 8, bw1, 40};
    tleBtn_    = {searchBtn_.x - gap - bw2, hdr_.y + 8, bw2, 40};
    favBtn_    = {tleBtn_.x - gap - bw3, hdr_.y + 8, bw3, 40};
    radarBtn_  = {favBtn_.x - gap - bw4, hdr_.y + 8, bw4, 40};   // v1.99: "Radar" (ex voce propria nel menu)
    }
    statusX_ = hdr_.x + 16; statusY_ = hdr_.y + hdr_.h + 2;

    int selY = hdr_.y + hdr_.h + 22;
    selector_ = {M, selY, w - 2 * M, 52};
    // v2.12 fix: altezza FISSA a ddRowsMax_ righe (prima variava con
    // passCount_, capping comunque a 8 senza alcun modo di vedere il resto -
    // segnalato dall'utente: "dovrebbero essere 13+Demo ma vedo solo 7 [..]
    // non ho possibilita' di scorrere"). Ora c'e' sempre spazio per una
    // barra Su/Giu in fondo (vedi drawDropdown()) quando le righe non
    // ci stanno tutte.
    ddList_ = {M, selector_.y + selector_.h + 4, w - 2 * M, ddRowsMax_ * 44 + 36 + 48};

    int row1Y = selector_.y + selector_.h + 16;
    bool sideBySide = (w - 2 * M) >= 760;
    int row1H = 290;
    if (sideBySide) {
      int dataW = (w - 2 * M - M) * 62 / 100;
      int polW  = (w - 2 * M - M) - dataW;
      dataCard_  = {M, row1Y, dataW, row1H};
      polarCard_ = {M + dataW + M, row1Y, polW, row1H};
    } else {
      row1H = 220;
      dataCard_  = {M, row1Y, w - 2 * M, row1H};
      polarCard_ = {M, row1Y + row1H + M, w - 2 * M, row1H};
      row1H = 2 * row1H + M;
    }

    int row2Y = row1Y + row1H + M;
    int row2H = h - row2Y - M;
    if (row2H < 150) row2H = 150;
    if (sideBySide) {
      int colW = (w - 2 * M - 2 * M) / 3;
      rotorCard_   = {M, row2Y, colW, row2H};
      dopplerCard_ = {M + colW + M, row2Y, colW, row2H};
      logCard_     = {M + 2 * (colW + M), row2Y, colW, row2H};
    } else {
      int colH = row2H / 3;
      rotorCard_   = {M, row2Y, w - 2 * M, colH};
      dopplerCard_ = {M, row2Y + colH, w - 2 * M, colH};
      logCard_     = {M, row2Y + 2 * colH, w - 2 * M, colH};
    }
  }

  // ---------------- intestazione ----------------
  void drawHeader(M5Canvas &canvas) {
    UI::card(canvas, hdr_);
    canvas.setTextColor(Theme::COL_ACCENT2); // v1.79: titolo in accento arancio (stile "Smart Desk Display")
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString(T("Satelliti", "Satellites"), hdr_.x + 16, hdr_.y + 16);
    // v2.29: etichette corte quando l'intestazione e' su due righe (tasti stretti)
    if (hdrTwoRows_)
      UI::button(canvas, favBtn_, favOnly_ ? T("Pref.: SI", "Fav: YES") : T("Pref.: NO", "Fav: NO"), favOnly_ ? UI::Btn::PRIMARY : UI::Btn::SECONDARY);
    else
    UI::button(canvas, favBtn_, favOnly_ ? T("Solo preferiti: SI", "Favorites only: YES") : T("Solo preferiti: NO", "Favorites only: NO"),
               favOnly_ ? UI::Btn::PRIMARY : UI::Btn::SECONDARY);
    UI::button(canvas, tleBtn_, hdrTwoRows_ ? String("TLE") : String(T("Aggiorna TLE", "Update TLE")), UI::Btn::SECONDARY);
    if (panelIdxRadar_ >= 0) UI::button(canvas, radarBtn_, "Radar", UI::Btn::SECONDARY);
    UI::button(canvas, searchBtn_,
               satcore::predRunning() ? String(String(hdrTwoRows_ ? "" : T("Ricerca ", "Searching ")) + satcore::predProgress() + "%")
                                      : String(hdrTwoRows_ ? T("Cerca", "Find") : T("Cerca passaggi", "Find passes")),
               satcore::predRunning() ? UI::Btn::WARN : UI::Btn::PRIMARY);
  }

  // ---------------- selettore a tendina ----------------
  void drawSelector(M5Canvas &canvas) {
    UI::card(canvas, selector_);
    KeyNav::add(selector_.x, selector_.y, selector_.w, selector_.h);   // v2.28: apre la tendina
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    uint32_t now = satcore::clockSet() ? satcore::nowEpoch() : 0;
    String line;
    if (satSelected_ && satcore::trkPassOk()) {
      const satcore::Sat &s = satcore::sats()[satcore::trkSat()];
      const satcore::Pass &p = satcore::trkPass();
      bool inProgress = now >= p.aos && now <= p.los;
      line = String(s.name) + "  -  " + (inProgress ? String(T("IN CORSO", "IN PROGRESS")) : String(String(T("AOS tra ", "AOS in ")) + fmtDur((long) p.aos - (long) now))) +
             "   el.max " + String(p.maxEl, 0);
    } else if (passCount_ == 0) {
      line = T("Nessun passaggio nelle prossime 24h", "No passes in the next 24h");
    } else {
      line = String(T("Tocca per scegliere un passaggio (", "Tap to choose a pass (")) + String(passCount_) + T(" disponibili)", " available)");
    }
    canvas.drawString(line, selector_.x + 16, selector_.y + 16);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString(dropdownOpen_ ? "^" : "v", selector_.x + selector_.w - 30, selector_.y + 16);
  }

  void drawDropdown(M5Canvas &canvas) {
    KeyNav::overlay();   // v2.28: tendina aperta -> il focus va solo sulle sue righe
    canvas.fillRoundRect(ddList_.x, ddList_.y, ddList_.w, ddList_.h, 10, Theme::COL_PANEL2);
    canvas.drawRoundRect(ddList_.x, ddList_.y, ddList_.w, ddList_.h, 10, Theme::COL_BORDER);
    uint32_t now = satcore::clockSet() ? satcore::nowEpoch() : 0;
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString(T("Satellite        AOS (tra)      Durata     El.max", "Satellite        AOS (in)       Duration   El.max"), ddList_.x + 16, ddList_.y + 8);
    int rowsVisible = ddRowsMax_;
    // v2.12: clamp dello scorrimento - cambia se la lista si accorcia/allunga
    // (es. dopo un "Cerca passaggi" o quando un passaggio scade).
    int maxScroll = passCount_ > rowsVisible ? passCount_ - rowsVisible : 0;
    if (ddScroll_ > maxScroll) ddScroll_ = maxScroll;
    if (ddScroll_ < 0) ddScroll_ = 0;
    for (int r = 0; r < rowsVisible && ddScroll_ + r < passCount_; r++) {
      int i = ddScroll_ + r;
      const satcore::Pass &p = satcore::passes()[passIdx_[i]];
      const satcore::Sat &s = satcore::sats()[p.sat];
      int ry = ddList_.y + 32 + r * 44;
      bool inProgress = now >= p.aos && now <= p.los;
      bool isSel = satSelected_ && p.sat == satcore::trkSat();
      canvas.fillRoundRect(ddList_.x + 8, ry, ddList_.w - 16, 40, 6,
                            isSel ? Theme::COL_ACCENT_DIM : (inProgress ? 0x24301C : Theme::COL_PANEL_BG));
      KeyNav::add(ddList_.x + 8, ry, ddList_.w - 16, 40);
      canvas.setTextColor(s.fav ? Theme::COL_OK : Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(String(s.name), ddList_.x + 24, ry + 8);
      long toAos = (long) p.aos - (long) now;
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.drawString(inProgress ? String(T("IN CORSO", "IN PROGRESS")) : fmtDur(toAos), ddList_.x + 260, ry + 8);
      canvas.drawString(fmtDur((long) p.los - (long) p.aos), ddList_.x + 460, ry + 8);
      canvas.drawString(String(p.maxEl, 0), ddList_.x + 620, ry + 8);
    }

    // v2.12: barra Su/Giu in fondo alla tendina, sempre visibile (disabilitata
    // quando non c'e' altro da scorrere in quella direzione) - stesso schema
    // gia' usato in panel_contest.h per l'elenco contest.
    int footY = ddList_.y + 36 + rowsVisible * 44 + 4;
    bool canUp = ddScroll_ > 0;
    bool canDn = ddScroll_ + rowsVisible < passCount_;
    ddNavUp_ = {ddList_.x + 16, footY, 150, 40};
    ddNavDn_ = {ddList_.x + ddList_.w - 166, footY, 150, 40};
    KeyNav::add(ddNavUp_.x, ddNavUp_.y, ddNavUp_.w, ddNavUp_.h);
    KeyNav::add(ddNavDn_.x, ddNavDn_.y, ddNavDn_.w, ddNavDn_.h);
    canvas.fillRoundRect(ddNavUp_.x, ddNavUp_.y, ddNavUp_.w, ddNavUp_.h, 6,
                          canUp ? Theme::COL_ACCENT : Theme::COL_PANEL_BG);
    canvas.setTextColor(canUp ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("^ Su", "^ Up"), ddNavUp_.x + 16, ddNavUp_.y + 10);
    canvas.fillRoundRect(ddNavDn_.x, ddNavDn_.y, ddNavDn_.w, ddNavDn_.h, 6,
                          canDn ? Theme::COL_ACCENT : Theme::COL_PANEL_BG);
    canvas.setTextColor(canDn ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.drawString(T("Giu v", "Down v"), ddNavDn_.x + 10, ddNavDn_.y + 10);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    String counter = passCount_ > 0
                          ? (String(ddScroll_ + 1) + "-" + String(min(ddScroll_ + rowsVisible, passCount_)) + T(" di ", " of ") + String(passCount_))
                          : "";
    canvas.drawString(counter, ddList_.x + ddList_.w / 2 - 60, footY + 10);
  }

  void onTouchDropdown(int x, int y) {
    if (!UI::hit(x, y, ddList_)) { dropdownOpen_ = false; return; }
    if (UI::hit(x, y, ddNavUp_)) { if (ddScroll_ > 0) ddScroll_--; return; }
    if (UI::hit(x, y, ddNavDn_)) { if (ddScroll_ + ddRowsMax_ < passCount_) ddScroll_++; return; }
    int rowsVisible = ddRowsMax_;
    for (int r = 0; r < rowsVisible && ddScroll_ + r < passCount_; r++) {
      int ry = ddList_.y + 32 + r * 44;
      if (UI::hit(x, y, ddList_.x + 8, ry, ddList_.w - 16, 40)) {
        selectPass(passIdx_[ddScroll_ + r]);
        dropdownOpen_ = false;
        return;
      }
    }
  }

  // Entra nel tracking per il passaggio scelto - stessa logica di enterTracking() Cardputer,
  // adattata: non c'e' piu' un cambio di "tab", solo lo stato selezionato cambia.
  void selectPass(int passSlot) {
    if (radio_ && satdop::engState() != satdop::ENG_OFF) satdop::disengage(*radio_);
    satcore::trkXp() = 0;
    satcore::trkSat() = satcore::passes()[passSlot].sat;
    satcore::trkComputeTrack();
    satSelected_ = true;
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
        return;
      }
    }
    if (rotornow::isPaired() && satcore::trkPassOk()) satcore::rotorSendPass();
    // v2.22: rotore via WiFi/HTTP (Tab5: niente ESP-NOW) - stessa regola di calibrazione
    // (centro-arco piu' di 20 gradi diverso da quello confermato, o satellite diverso), ma
    // l'invio parte solo col tasto: richiede di cedere il WiFi della radio per qualche secondo.
    if (!rotornow::isPaired()) {
      float cAz, cHalf;
      if (satcore::rotorPassCenterAz(cAz, cHalf)) {
        bool needCalib = !rotorhttp::calibrated() || rotorhttp::trackedSatId() != satcore::trkSat() ||
                         fabs(fmod(cAz - rotorhttp::calibCenterAz() + 540.0f, 360.0f) - 180.0f) > 20.0f;
        calibTargetAz_ = cAz;
        calibHalfSpan_ = cHalf;
        if (needCalib) { rotorhttp::calibrated() = false; rotorhttp::trackedSatId() = satcore::trkSat(); }
      }
      rhSentOk_ = false;
      if (rh_ == RH_DONE || rh_ == RH_ERROR) rh_ = RH_IDLE;
    }
  }

  // ---------------- card "Dati satellite" ----------------
  void drawDataCard(M5Canvas &canvas) {
    int y = UI::card(canvas, dataCard_, T("Dati satellite", "Satellite data"));
    const satcore::Sat &s = satcore::sats()[satcore::trkSat()];
    int xi = satcore::trkXpCount() > 0 ? satcore::trkXpIndex(satcore::trkXp() % satcore::trkXpCount()) : -1;

    sgp4lite::Look L;
    bool have = satcore::clockSet() && satcore::qthOk() && s.hasTle && satcore::lookAt(satcore::trkSat(), satcore::nowT(), L);

    // v1.90: card compattata (titolo a TXT_TITLE invece di 1.9, "sotto il
    // satellite" sulla stessa riga di direzione/distanza): col font reale il
    // contenuto superava di ~50 px l'altezza della card (290 px) e finiva
    // sopra le card Rotore/Radio/Log.
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.setTextColor(have && L.el > 0 ? Theme::COL_OK : Theme::COL_TEXT_DIM);
    canvas.drawString(String(s.name) + "   AZ " + (have ? String(L.az, 1) : String("--")) +
                           "  EL " + (have ? String(L.el, 1) : String("--")),
                       dataCard_.x + 16, y);
    y += 30;

    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    if (have) {
      Theme::drawFit(canvas, compass(L.az) + "  " + String((int) L.range) + " km  " + String(L.rangeRate, 2) + " km/s" +
                             T("   sotto: ", "   below: ") + String(L.lat, 1) + "," + String(L.lon, 1) + " " + String((int) L.alt) + " km",
                         dataCard_.x + 16, y, dataCard_.w - 32);
    }
    y += 22;

    uint32_t now = satcore::nowEpoch();
    const satcore::Pass &p = satcore::trkPass();
    String phase = (now < p.aos) ? String(String(T("AOS tra ", "AOS in ")) + fmtDur((long) p.aos - (long) now))
                 : (now <= p.los) ? String(String(T("IN CORSO - termina tra ", "IN PROGRESS - ends in ")) + fmtDur((long) p.los - (long) now))
                 : String(T("TERMINATO (ricalcolo al prossimo giro)", "ENDED (recalculated next round)"));
    canvas.setTextColor(now >= p.aos && now <= p.los ? Theme::COL_OK : Theme::COL_WARN);
    canvas.drawString(phase + "   el.max " + String(p.maxEl, 0), dataCard_.x + 16, y);
    y += 22;


    char h1[12], h2[12], h3[12];
    fmtHMS(p.aos, h1); fmtHMS(p.tca, h2); fmtHMS(p.los, h3);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.drawString("AOS " + String(h1) + " az " + String((int) p.aosAz) + " " + compass(p.aosAz) +
                           "   MAX " + String(h2) + " el " + String((int) (p.maxEl + 0.5f)),
                       dataCard_.x + 16, y);
    y += 20;
    canvas.drawString("LOS " + String(h3) + " az " + String((int) p.losAz) + " " + compass(p.losAz) +
                           T("   durata ", "   duration ") + String((int) ((p.los - p.aos + 30) / 60)) + " min",
                       dataCard_.x + 16, y);
    y += 22;

    float age = satcore::tleAgeDays(satcore::trkSat());
    canvas.setTextColor(age > 7.0f ? Theme::COL_WARN : Theme::COL_TEXT_DIM);
    canvas.drawString("NORAD " + String(s.norad) + T("   TLE di ", "   TLE age ") + String(age, 1) + T(" giorni", " days"),
                       dataCard_.x + 16, y);
    y += 22;

    canvas.drawFastHLine(dataCard_.x + 16, y, dataCard_.w - 32, Theme::COL_BORDER);
    y += 10;

    int xpN = satcore::trkXpCount();
    xpPrev_ = {dataCard_.x + 16, y, 40, 36};
    xpNext_ = {dataCard_.x + 76, y, 40, 36};
    if (xi >= 0) {
      const satcore::Xpdr &xp = satcore::xps()[xi];
      UI::button(canvas, xpPrev_, "<", UI::Btn::SECONDARY);
      UI::button(canvas, xpNext_, ">", UI::Btn::SECONDARY);
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(String(xp.label) + " (" + (xp.type == satcore::XP_FM ? "FM" : xp.type == satcore::XP_LIN ? "LIN" : "LINN") + ")",
                         dataCard_.x + 126, y + 6);
      y += 40;

      double k;
      if (have && satcore::trkDopK(k)) {
        bool scan = radio_ && satdop::engState() == satdop::ENG_ON && xp.type != satcore::XP_FM && !satdop::linLocked();
        double dnSat = (xp.type == satcore::XP_FM) ? (double) xp.dnLo : (scan ? satdop::trkDnSat() : (xp.dnLo + xp.dnHi) / 2.0);
        double upSat = satcore::trkUpFor(xp, dnSat);
        double rx = dnSat * k, tx = upSat / k;
        if (radio_ && satdop::engState() == satdop::ENG_ON && satdop::trkRxNow() > 0) {
          rx = satdop::trkRxNow(); tx = satdop::trkTxNow();
        }
        lastRxHz_ = rx; lastTxHz_ = tx;   // v1.4x: ultimi valori calcolati, per "Log QSO rapido"
        canvas.setTextColor(Theme::COL_ACCENT);
        canvas.setTextSize(Theme::TXT_SMALL);
        canvas.drawString("RX " + String(rx / 1e6, 4) + " MHz    TX " + String(tx / 1e6, 4) + " MHz", dataCard_.x + 16, y);
        y += 20;
        long dRx = lround(rx - dnSat), dTx = lround(tx - upSat);
        canvas.setTextColor(Theme::COL_TEXT_DIM);
        canvas.drawString("Doppler " + String(dRx / 1000.0, 1) + "/" + String(dTx / 1000.0, 1) + " kHz" +
                               (xp.type == satcore::XP_FM
                                    ? (xp.tone10 ? String(String(T("    tono ", "    tone ")) + String(xp.tone10 / 10.0, 1) + " Hz") : String(T("    senza tono", "    no tone")))
                                    : String("")),
                           dataCard_.x + 16, y);
      }
    } else {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("Nessun transponder per questo satellite.", "No transponder for this satellite."), dataCard_.x + 16, y);
      lastRxHz_ = lastTxHz_ = 0;
    }
  }

  void onTouchData(int x, int y) {
    int xpN = satcore::trkXpCount();
    if (xpN <= 0) return;
    if (UI::hit(x, y, xpPrev_)) { satcore::trkXp() = (satcore::trkXp() + xpN - 1) % xpN; satdop::linLocked() = false; return; }
    if (UI::hit(x, y, xpNext_)) { satcore::trkXp() = (satcore::trkXp() + 1) % xpN; satdop::linLocked() = false; return; }
  }

  // ---------------- card "Vista polare" ----------------
  void drawPolarCard(M5Canvas &canvas) {
    UI::card(canvas, polarCard_, T("Vista polare", "Polar view"));
    int avail = polarCard_.h - 60;
    int R = (polarCard_.w - 40 < avail ? polarCard_.w - 40 : avail) / 2;
    if (R > 140) R = 140;
    if (R < 40) R = 40;
    int cx = polarCard_.x + polarCard_.w / 2;
    int cy = polarCard_.y + 46 + R;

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

    int px = 0, py = 0;
    bool havePt = false;
    for (int i = 0; i < satcore::TRK_PTS; i++) {
      if (satcore::trkEl(i) < 0) { havePt = false; continue; }
      int px2, py2;
      polarXY(satcore::trkAz(i), satcore::trkEl(i), cx, cy, R, px2, py2);
      if (havePt) canvas.drawLine(px, py, px2, py2, Theme::COL_OK);
      px = px2; py = py2; havePt = true;
    }
    int ax, ay;
    polarXY(satcore::trkAz(0), 0, cx, cy, R, ax, ay);
    canvas.fillRect(ax - 2, ay - 2, 5, 5, Theme::COL_ACCENT);   // AOS

    sgp4lite::Look L;
    const satcore::Sat &s = satcore::sats()[satcore::trkSat()];
    bool have = satcore::clockSet() && satcore::qthOk() && s.hasTle && satcore::lookAt(satcore::trkSat(), satcore::nowT(), L);
    if (have && L.el > 0) {
      int nx, ny;
      polarXY(L.az, L.el, cx, cy, R, nx, ny);
      canvas.fillCircle(nx, ny, 5, Theme::COL_WARN);
      canvas.drawCircle(nx, ny, 7, Theme::COL_TEXT);
    }

    // Badge rotore/Doppler nell'angolo, stesso schema della Cardputer (ROT/AUTO).
    String rotBadge;
    uint32_t rotCol = Theme::COL_TEXT_DIM;
    if (rotornow::isPaired()) {
      if (satcore::rotorPassSent()) { rotBadge = "ROT AUTO"; rotCol = Theme::COL_OK; }
      else {
        bool rThis = rotornow::isLinked() && rotornow::calibrated() && rotornow::trackedSatId() == satcore::trkSat();
        rotBadge = "ROT"; rotCol = !rotornow::isLinked() ? Theme::COL_ERR : (rThis ? Theme::COL_OK : Theme::COL_WARN);
      }
    }
    if (rotBadge.length()) {
      canvas.setTextColor(rotCol);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(rotBadge, polarCard_.x + 16, polarCard_.y + polarCard_.h - 24);
    }
    if (radio_ && satdop::engState() == satdop::ENG_ON) {
      canvas.setTextColor(Theme::COL_OK);
      canvas.drawString("DOP", polarCard_.x + polarCard_.w - 50, polarCard_.y + polarCard_.h - 24);
    }
  }

  // ---------------- card "Rotore" ----------------
  void drawRotorCard(M5Canvas &canvas) {
    int y = UI::card(canvas, rotorCard_, T("Rotore", "Rotator"));
    bool needCalib = rotornow::isPaired() && !rotornow::calibrated() && rotornow::trackedSatId() == satcore::trkSat();

    if (!rotornow::isPaired()) { drawRotorCardHttp(canvas, y); return; }
    if (!rotornow::isPaired()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      // 03/12/2026 fix: drawString() senza limite di larghezza faceva uscire
      // questa frase (lunga) dal bordo destro della card "Rotore" quando il
      // pannello e' nel layout a 3 colonne affiancate (card larga ~1/3
      // schermo) - segnalato dall'utente come "scritte grigie che escono dal
      // contorno dei riquadri". drawFit() la accorcia con ".." se necessario.
      Theme::drawFit(canvas, T("Non agganciato - vai nel pannello Rotore per il pairing, se vuoi puntarlo.", "Not paired - use the Rotator panel to pair it if you want to aim it."),
                      rotorCard_.x + 16, y, rotorCard_.w - 32);
      return;
    }

    // v1.4x: posizione e stato di collegamento del rotore, sempre visibili quando
    // agganciato (prima si vedeva solo il badge ROT/AUTO nella vista polare, non la
    // posizione vera e propria) - dato gia' disponibile dal heartbeat ESP-NOW.
    UI::pill(canvas, rotorCard_.x + 16, y, rotornow::isLinked() ? T("Collegato", "Linked") : T("Link assente", "No link"),
              rotornow::isLinked() ? UI::Pill::OK : UI::Pill::ERR);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(String(T("Posizione: AZ ", "Position: AZ ")) + String(rotornow::remoteAz() / 10.0, 1) +
                           "  EL " + String(rotornow::remoteEl() / 10.0, 1) + " (servo)",
                       rotorCard_.x + 150, y + 6);
    y += 40;

    if (needCalib) {
      canvas.setTextColor(Theme::COL_WARN);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(String(T("Ruota il TREPPIEDE finche' il boom non punta a ", "Turn the TRIPOD until the boom points to ")) + String(calibTargetAz_, 0) + T(" (bussola).", " (compass)."),
                         rotorCard_.x + 16, y);
      y += 26;
      // 02/12/2026: controllo generale sovrapposizioni - "Confermato: invia
      // passaggio" (28 caratteri) e "Inverti azimut" non entravano nei
      // bottoni stretti usati qui (220px/170px) quando la card e' nella
      // colonna da 1/3 (layout affiancato Rotore/Doppler/Log): il testo
      // scriveva oltre il bordo, e "Inverti azimut" finiva dentro la nota
      // "(ora: invertito)" disegnata subito dopo sulla stessa riga. Bottoni
      // ora a tutta larghezza della card (si tronca comunque con ".." se la
      // card fosse davvero troppo stretta, vedi UI::button); nota spostata
      // su una riga propria sotto il bottone invece che di fianco.
      rotCalibConfirm_ = {rotorCard_.x + 16, y, rotorCard_.w - 32, 48};
      UI::button(canvas, rotCalibConfirm_, T("Confermato: invia passaggio", "Confirmed: send pass"), UI::Btn::PRIMARY);
      y += 56;
      rotCalibInvert_ = {rotorCard_.x + 16, y, rotorCard_.w - 32, 44};
      UI::button(canvas, rotCalibInvert_, T("Inverti azimut", "Reverse azimuth"), UI::Btn::SECONDARY);
      y += 50;
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(rotornow::azReverse() ? T("(ora: invertito)", "(now: reversed)") : T("(ora: normale)", "(now: normal)"), rotCalibInvert_.x, y);
    } else {
      canvas.setTextColor(Theme::COL_OK);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(satcore::rotorPassSent() ? T("Passaggio inviato al rotore (autonomo).", "Pass sent to the rotator (autonomous).") : T("Rotore pronto per questo passaggio.", "Rotator ready for this pass."),
                         rotorCard_.x + 16, y);
      y += 30;
      // 02/12/2026: stessa correzione - "Rimanda il passaggio"/"Invia il
      // passaggio" (190px) finiva sopra al bottone "Scalibra" accanto
      // (x+216) nella colonna stretta. Impilati invece che affiancati, ognuno
      // a tutta larghezza della card.
      rotSendBtn_ = {rotorCard_.x + 16, y, rotorCard_.w - 32, 48};
      UI::button(canvas, rotSendBtn_, satcore::rotorPassSent() ? T("Rimanda il passaggio", "Resend the pass") : T("Invia il passaggio", "Send the pass"), UI::Btn::PRIMARY);
      y += 56;
      rotRecalBtn_ = {rotorCard_.x + 16, y, rotorCard_.w - 32, 44};
      UI::button(canvas, rotRecalBtn_, T("Scalibra", "Uncalibrate"), UI::Btn::WARN);
    }
  }

  void onTouchRotor(int x, int y) {
    if (!rotornow::isPaired()) { onTouchRotorHttp(x, y); return; }   // v2.22
    bool needCalib = rotornow::isPaired() && !rotornow::calibrated() && rotornow::trackedSatId() == satcore::trkSat();
    if (needCalib) {
      if (UI::hit(x, y, rotCalibConfirm_)) {
        rotornow::calibCenterAz() = calibTargetAz_;
        rotornow::calibrated() = true;
        satcore::rotorSendPass();
        return;
      }
      if (UI::hit(x, y, rotCalibInvert_)) { rotornow::azReverse() = !rotornow::azReverse(); rotornow::cfgDirty() = true; return; }
    } else if (rotornow::isPaired()) {
      if (UI::hit(x, y, rotSendBtn_)) { satcore::rotorSendPass(); return; }
      if (UI::hit(x, y, rotRecalBtn_)) { rotornow::calibrated() = false; return; }
    }
  }

  // ---------------- card "Radio (Doppler)" ----------------
  void drawDopplerCard(M5Canvas &canvas) {
    int y = UI::card(canvas, dopplerCard_, "Radio (Doppler)");
    if (!radio_ || !radio_->isConnected()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.setTextSize(Theme::TXT_SMALL);
      // 03/12/2026 fix: stessa correzione della card "Rotore" (vedi sopra) -
      // testo lungo senza limite di larghezza usciva dal riquadro "Radio
      // (Doppler)" in layout a 3 colonne.
      Theme::drawFit(canvas, T("Radio non collegata - vai in Settaggi per il Doppler automatico.", "Radio not connected - go to Settings for automatic Doppler."),
                      dopplerCard_.x + 16, y, dopplerCard_.w - 32);
      return;
    }
    int xi = satcore::trkXpCount() > 0 ? satcore::trkXpIndex(satcore::trkXp() % satcore::trkXpCount()) : -1;
    bool fm = xi >= 0 && satcore::xps()[xi].type == satcore::XP_FM;

    // 02/12/2026: controllo generale sovrapposizioni - "Aggancia radio
    // (Doppler)" (220px) e "Bloccato (sblocca)" (accanto a "Sgancia radio",
    // 150px) non entravano nei bottoni nella colonna stretta (layout
    // affiancato Rotore/Doppler/Log) e scrivevano oltre il bordo. Bottoni a
    // tutta larghezza della card, impilati invece che affiancati.
    if (satdop::engState() == satdop::ENG_OFF) {
      dopEngageBtn_ = {dopplerCard_.x + 16, y, dopplerCard_.w - 32, 48};
      UI::button(canvas, dopEngageBtn_, T("Aggancia radio (Doppler)", "Engage radio (Doppler)"), UI::Btn::PRIMARY);
    } else {
      dopDisengageBtn_ = {dopplerCard_.x + 16, y, dopplerCard_.w - 32, 48};
      UI::button(canvas, dopDisengageBtn_, T("Sgancia radio", "Release radio"), UI::Btn::WARN);
      y += 56;
      if (!fm) {
        dopLockBtn_ = {dopplerCard_.x + 16, y, dopplerCard_.w - 32, 44};
        UI::button(canvas, dopLockBtn_, satdop::linLocked() ? T("Bloccato (sblocca)", "Locked (unlock)") : T("Blocca su RX", "Lock on RX"),
                   satdop::linLocked() ? UI::Btn::PRIMARY : UI::Btn::SECONDARY);
        y += 50;
      } else dopLockBtn_ = {0, 0, 0, 0};
      canvas.setTextColor(satdop::engState() == satdop::ENG_ON ? Theme::COL_OK : Theme::COL_WARN);
      canvas.setTextSize(Theme::TXT_SMALL);
      canvas.drawString(satdop::msg(), dopplerCard_.x + 16, y);
    }
  }

  void onTouchDoppler(int x, int y) {
    if (!radio_ || !radio_->isConnected()) return;
    int xi = satcore::trkXpCount() > 0 ? satcore::trkXpIndex(satcore::trkXp() % satcore::trkXpCount()) : -1;
    if (satdop::engState() == satdop::ENG_OFF) {
      if (UI::hit(x, y, dopEngageBtn_) && xi >= 0) satdop::engageStart(*radio_, xi);
    } else {
      if (UI::hit(x, y, dopDisengageBtn_)) { satdop::disengage(*radio_); return; }
      if (dopLockBtn_.w > 0 && UI::hit(x, y, dopLockBtn_)) satdop::linLocked() = !satdop::linLocked();
    }
  }

  // ---------------- card "Log QSO" ----------------
  void drawLogCard(M5Canvas &canvas) {
    int y = UI::card(canvas, logCard_, "Log QSO");
    bool haveFreq = lastRxHz_ > 0 && lastTxHz_ > 0;
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    if (haveFreq) {
      canvas.drawString("RX " + String(lastRxHz_ / 1e6, 4) + " MHz   TX " + String(lastTxHz_ / 1e6, 4) + " MHz",
                         logCard_.x + 16, y);
    } else {
      // 03/12/2026 fix: stessa correzione della card "Rotore"/"Radio
      // (Doppler)" (vedi sopra) - frase lunga senza limite di larghezza
      // usciva dal riquadro "Log QSO" in layout a 3 colonne.
      Theme::drawFit(canvas, T("Frequenze non disponibili (nessun transponder o Doppler non calcolabile).", "Frequencies not available (no transponder or Doppler not computable)."),
                      logCard_.x + 16, y, logCard_.w - 32);
    }
    y += 30;
    logBtn_ = {logCard_.x + 16, y, logCard_.w - 32 > 220 ? 220 : logCard_.w - 32, 48};
    bool enabled = haveFreq && logPanel_ != nullptr;
    UI::button(canvas, logBtn_, T("Log QSO rapido", "Quick QSO log"), enabled ? UI::Btn::PRIMARY : UI::Btn::SECONDARY);
    if (logPanel_ == nullptr) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      // 03/12/2026 fix: "(Log non collegato)" era disegnata a fianco del
      // bottone (logBtn_.x + logBtn_.w + 16) senza limite di larghezza - con
      // la card stretta della vista a 3 colonne il bottone (fino a 220px) +
      // 16px di margine lasciava pochissimo spazio prima del bordo destro, e
      // la scritta usciva dal riquadro. Ora e' limitata allo spazio residuo
      // nella card (o nascosta del tutto se non ce n'e' abbastanza).
      int remainingW = logCard_.x + logCard_.w - 16 - (logBtn_.x + logBtn_.w + 16);
      if (remainingW > 20) {
        Theme::drawFit(canvas, T("(Log non collegato)", "(Log not linked)"), logBtn_.x + logBtn_.w + 16, y + 16, remainingW);
      }
    }
  }

  void onTouchLog(int x, int y) {
    bool haveFreq = lastRxHz_ > 0 && lastTxHz_ > 0;
    if (!haveFreq || !logPanel_ || !UI::hit(x, y, logBtn_)) return;

    const satcore::Sat &s = satcore::sats()[satcore::trkSat()];
    int xi = satcore::trkXpCount() > 0 ? satcore::trkXpIndex(satcore::trkXp() % satcore::trkXpCount()) : -1;

    qsolog::QsoEntry e;
    e.band = bandFromHz(lastRxHz_);
    e.mode = (xi >= 0 && satcore::xps()[xi].type == satcore::XP_FM) ? "FM" : "SSB";
    e.freqTxMHz = String(lastTxHz_ / 1e6, 6);
    e.freqRxMHz = String(lastRxHz_ / 1e6, 6);
    e.satName = String(s.name);
    if (xi >= 0) e.notes = String("via ") + satcore::xps()[xi].label;

    logPanel_->quickLogSatQso(e);
    if (panelIdxLog_ >= 0) PanelNav::requestSwitch(panelIdxLog_);
  }

  // ---------------- utilita' ----------------
  static void polarXY(float az, float el, int cx, int cy, int R, int &x, int &y) {
    float rr = R * (90.0f - el) / 90.0f;
    float a = az * (float) sgp4lite::DEG;
    x = cx + (int) lroundf(rr * sinf(a));
    y = cy - (int) lroundf(rr * cosf(a));
  }

  static String compass(float az) {
    static const char *const n[8] = {"N", "NE", "E", "SE", "S", "SO", "O", "NO"};
    static const char *const nEn[8] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};   // v2.20
    int i = (int) ((az + 22.5f) / 45.0f) & 7;
    return T(n[i], nEn[i]);
  }

  // Banda ADIF approssimata dalla frequenza (Hz) - copre le bande usate dai satelliti
  // radioamatoriali comuni (VHF/UHF/L-band); vuota se fuori da queste.
  static String bandFromHz(double hz) {
    double m = hz / 1e6;
    if (m >= 28.0 && m < 29.7) return "10m";
    if (m >= 50.0 && m < 54.0) return "6m";
    if (m >= 144.0 && m < 148.0) return "2m";
    if (m >= 420.0 && m < 450.0) return "70cm";
    if (m >= 902.0 && m < 928.0) return "33cm";
    if (m >= 1240.0 && m < 1300.0) return "23cm";
    if (m >= 2300.0 && m < 2450.0) return "13cm";
    return "";
  }

  static String fmtDur(long s) {
    if (s < 0) s = 0;
    long hh = s / 3600, mm = (s % 3600) / 60, ss = s % 60;
    char b[16];
    if (hh > 0) snprintf(b, sizeof(b), "%ld:%02ld:%02ld", hh, mm, ss);
    else snprintf(b, sizeof(b), "%02ld:%02ld", mm, ss);
    return String(b);
  }

  // Formatta un epoch "secondi dal 2000" (come usato da satcore::Pass) in HH:MM:SS UTC.
  static void fmtHMS(uint32_t epoch2000, char *b) {
    time_t t = (time_t) epoch2000 + 946684800L;   // 2000-01-01 00:00 UTC -> epoch Unix
    struct tm tmv;
    gmtime_r(&t, &tmv);
    snprintf(b, 12, "%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
  }

  double lastRxHz_ = 0, lastTxHz_ = 0;   // v1.4x: ultimi RX/TX corretti, per "Log QSO rapido"
};
