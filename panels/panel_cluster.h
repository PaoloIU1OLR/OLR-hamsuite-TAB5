// panel_cluster.h - Cluster DX / POTA-SOTA: client telnet verso un DX
// Cluster, lista spot filtrabile per banda/modo, evidenziazione spot
// POTA/SOTA (riconosciuti dal testo del commento per gli spot da telnet,
// gia' certi per quelli dall'API - vedi v2.08-RTOSexp18 sotto), e un
// pulsante per mandare la frequenza dello spot selezionato alla radio (se
// collegata tramite RadioLink - vedi radio_link.h).
//
// *** DA VERIFICARE AL PRIMO COLLEGAMENTO REALE ***
// Il parsing delle righe "DX de ..." e il login automatico sono scritti
// per il formato piu' comune (DXSpider/AR-Cluster), ma ogni cluster ha
// piccole varianti: se qualche spot non si legge bene o il login non
// passa, e' questo il file da aggiustare (parseLine() e pump()).
//
// v2.04: filtro banda/modo persistito su OlrConfig (CLBANDF/CLMODEF), su
// richiesta dell'utente di ritrovare ogni impostazione al riavvio.
//
// v2.08-RTOSexp18: oltre agli spot del Cluster telnet, si scaricano anche gli spot
// POTA/SOTA dall'API pubblica (potasota_core.h, stesso schema della Cardputer) e si
// aggiungono alla STESSA lista spots_ - richiesta esplicita dell'utente: "venisse
// scaricato sia il cluster dal telnet che dall'api e comparissero tutti insieme a
// meno che non seleziono solo POTA/SOTA". Il filtro "solo POTA/SOTA" (potaSotaOnly_,
// v2.1x) si applica automaticamente anche a questi, visto che condividono la stessa
// lista/stessi filtri/stesso overlay sullo Spettro - vedi pumpApiSpots()/ingestApiSpot().
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../text_input.h"
#include "../radio_link.h"
#include "../wifi_mgr.h"
#include "../activity.h"
#include "../potasota_core.h"
#include <WiFi.h>
#include <WiFiClient.h>
#include <vector>

struct ClusterSpot {
  String spotter;
  String call;
  double freqKHz = 0;
  String band;
  String comment;
  String timeUtc;
  bool isPota = false;
  bool isSota = false;
  String mode;   // v1.90: modo dedotto (commento, o in mancanza piano di banda) - vedi deduceMode()
};

// 04/12/2026: gli spot POTA/SOTA (centinaia dall'API) riempivano overlay, elenco di
// Spettro/Waterfall e widget Home ("invasivi"). Filtro SOLO per queste viste (il pannello
// Cluster mostra sempre tutto, con i suoi filtri): 0=tutti, 1=senza POTA/SOTA (default), 2=nessuno.
inline uint8_t &spotViewMode() { static uint8_t m = 1; return m; }
inline bool spotViewVisible(const ClusterSpot &s) {
  uint8_t m = spotViewMode();
  if (m == 2) return false;
  if (m == 1 && (s.isPota || s.isSota)) return false;
  return true;
}
inline const char *spotViewLabel() {
  switch (spotViewMode()) {   // v2.20: IT/EN
    case 0: return T("Spot: tutti", "Spots: all");
    case 1: return T("Spot: no POTA/SOTA", "Spots: no POTA/SOTA");
    default: return T("Spot: nessuno", "Spots: none");
  }
}

class ClusterPanel : public Panel {
public:
  // radioSlot: puntatore a UN puntatore RadioLink* (non direttamente alla
  // radio) - novità v0.90, serve perche' da quella versione la radio
  // "attiva" puo' cambiare a runtime (IC-705 o QMX/RedCorner, vedi
  // activeRadioLink() nel .ino): il Cluster deve vedere sempre quella
  // giusta, non quella in uso al momento della costruzione. *radioSlot_
  // puo' essere nullptr se nessuna radio e' ancora collegata - il
  // pulsante "Vai in QRG" semplicemente non compare in quel caso.
  ClusterPanel(OlrConfig &cfg, RadioLink **radioSlot = nullptr) : cfg_(cfg), radio_(radioSlot) {}

  const char *name() const override { return "Cluster / POTA-SOTA"; }

  // Il Cluster parla via telnet: se il WiFi si e' staccato, ritenta in
  // background aprendo questo pannello (non blocca: vedi wifi_mgr.h, v0.82).
  // v2.04: i filtri banda/modo si caricano da OlrConfig una volta sola (il
  // primo onEnter()), su richiesta dell'utente di ritrovare ogni
  // impostazione al riavvio.
  void onEnter() override {
    WifiMgr::requestReconnect(cfg_, radio() && radio()->usesOwnWifiNetwork());
    if (!cfgLoaded_) {
      bandFilter_ = constrain(cfg_.clusterBandFilter, 0, (int) bandOptions_.size() - 1);
      modeFilter_ = constrain(cfg_.clusterModeFilter, 0, (int) modeOptions_.size() - 1);
      potaSotaOnly_ = cfg_.clusterPotaSotaOnly;   // v2.1x
      cfgLoaded_ = true;
    }
    // v2.1x: ogni volta che si riapre il pannello si da' un'altra possibilita'
    // al tentativo automatico (vedi pump()), anche se l'utente aveva
    // disconnesso a mano l'ultima volta.
    userDisconnected_ = false;
  }
  void onExit() override {
    if (editingField_ >= 0) cancelFieldEdit();
  }

  // v2.12: wrapper pubblico per pump() (privato piu' sotto) - serve al .ino
  // per avanzare la connessione telnet/il fetch POTA-SOTA in sottofondo
  // anche quando questo pannello non e' quello a schermo (vedi loop()),
  // cosi' il widget home "Ultimi spot Cluster/POTA" si popola da solo
  // invece di restare vuoto finche' non si visita il pannello Cluster.
  void tick() { pump(); }

  void draw(M5Canvas &canvas) override {
    pump();

    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Cluster / POTA-SOTA", 20, 20);

    drawConnBar(canvas);
    drawFilters(canvas);
    drawSpotList(canvas);
  }

  void onTouch(int x, int y) override {
    if (editingField_ >= 0) { commitFieldEdit(); return; }

    if (hit(x, y, connBtnX_, connBtnY_, connBtnW_, connBtnH_)) {
      if (client_.connected()) { userDisconnected_ = true; disconnectCluster(); }
      else { userDisconnected_ = false; connectCluster(); }
      return;
    }
    if (hit(x, y, hostFieldX_, hostFieldY_, hostFieldW(), 36)) { startFieldEdit(0); return; }

    // Filtro banda: tasti a scorrimento orizzontale
    for (size_t i = 0; i < bandOptions_.size(); i++) {
      int bx = filterX_ + (int) i * bandBtnW();
      if (hit(x, y, bx, filterY_, bandBtnW() - 4, 40)) {
        bandFilter_ = (int) i;
        cfg_.clusterBandFilter = bandFilter_; configSave(cfg_);   // v2.04
        return;
      }
    }
    // Filtro modo
    for (size_t i = 0; i < modeOptions_.size(); i++) {
      int bx = filterX_ + (int) i * modeBtnW();
      if (hit(x, y, bx, filterY_ + 48, modeBtnW() - 4, 40)) {
        modeFilter_ = (int) i;
        cfg_.clusterModeFilter = modeFilter_; configSave(cfg_);   // v2.04
        return;
      }
    }
    // v2.1x: filtro "solo POTA/SOTA" - pulsante sulla stessa riga dei
    // filtri Modo, subito dopo l'ultimo di essi (richiesta dell'utente,
    // 01/12/2026: "un pulsante sulla stessa riga delle modalita").
    // Indipendente dal filtro Modo/Banda: si combinano tutti insieme in
    // filteredSpots().
    if (hit(x, y, potaBtnX(), filterY_ + 48, potaBtnW_ - 4, 40)) {
      // 04/12/2026: 3 stati a rotazione - Tutti -> Solo POTA/SOTA -> No POTA/SOTA ("separarli",
      // richiesta utente: gli spot POTA/SOTA sommergevano il resto). "No POTA/SOTA" non e' salvato.
      if (!potaSotaOnly_ && !noPotaSota_) potaSotaOnly_ = true;
      else if (potaSotaOnly_) { potaSotaOnly_ = false; noPotaSota_ = true; }
      else noPotaSota_ = false;
      cfg_.clusterPotaSotaOnly = potaSotaOnly_; configSave(cfg_);
      return;
    }

    // v2.12: barra Su/Giu per scorrere la lista spot (vedi drawSpotList())
    auto filtered = filteredSpots();
    if (hit(x, y, navUpX_, navUpY_, navBtnW_, navBtnH_)) { if (clusterScroll_ > 0) clusterScroll_--; return; }
    if (hit(x, y, navDnX_, navDnY_, navBtnW_, navBtnH_)) {
      if (clusterScroll_ + visibleRows_ < (int) filtered.size()) clusterScroll_++;
      return;
    }

    // Riga spot
    int row = (y - listY_) / rowH_;
    if (y >= listY_ && row >= 0 && row < visibleRows_ && clusterScroll_ + row < (int) filtered.size()) {
      // v1.90: si ricorda QUALE spot (nominativo + frequenza), non la sua
      // posizione: i nuovi spot entrano in cima alla lista e prima facevano
      // scivolare la selezione su un altro spot - "Vai in QRG" mandava la
      // radio sulla frequenza sbagliata.
      size_t i = (size_t) (clusterScroll_ + row);
      selCall_ = filtered[i].call;
      selFreqKHz_ = filtered[i].freqKHz;
      selMode_ = filtered[i].mode;   // v2.xx: serve a "Vai in QRG" per il modo (vedi sotto)
      return;
    }

    if (hit(x, y, qrgBtnX(), qrgBtnY_, qrgBtnW_, qrgBtnH_) && radio() && radio()->isConnected()) {
      // v2.xx: bug segnalato dall'utente (01/12/2026) - "Vai in QRG"
      // cambiava solo la frequenza, mai il modo: andando ad es. da 14250
      // USB a uno spot CW a 14025 la radio restava in USB. Il modo dedotto
      // dello spot selezionato (deduceMode(), vedi filteredSpots()) viene
      // ora tradotto in un comando CI-V di modo e mandato SUBITO DOPO la
      // frequenza (non prima: cambiare modo prima del filtro giusto puo'
      // dare risultati strani su alcune radio, lo stesso ordine "frequenza
      // poi modo" usato dal Doppler satellitare in sat_doppler.h).
      if (selFreqKHz_ > 0) {
        radio()->setFrequencyHz(selFreqKHz_ * 1000.0);
        radio()->setModeFromBandplan(selMode_, selFreqKHz_);
      }
    }
  }

  // Lettura di sola copia degli spot correnti, per l'overlay del pannello
  // Spettro (novita' v1.06): il Cluster resta l'unico "proprietario" della
  // lista, questo non la modifica.
  const std::vector<ClusterSpot> &spots() const { return spots_; }

  void onKey(const KeyEvent &ev) override {
    if (editingField_ < 0) return;
    switch (ev.action) {
      case KeyAction::Enter: commitFieldEdit(); break;
      case KeyAction::Esc: cancelFieldEdit(); break;
      case KeyAction::Backspace:
        if (buf_.length() > 0) buf_.remove(buf_.length() - 1);
        break;
      case KeyAction::Char: buf_ += ev.ch; break;
      default: break;
    }
  }

private:
  OlrConfig &cfg_;
  RadioLink **radio_;   // puntatore al puntatore "radio attiva" nel .ino (v0.90)
  RadioLink *radio() const { return radio_ ? *radio_ : nullptr; }
  WiFiClient client_;
  std::vector<ClusterSpot> spots_;
  String rxBuf_;      // accumulo per il parsing riga-per-riga
  String promptBuf_;  // accumulo per riconoscere il prompt di login

  int bandFilter_ = 0; // indice in bandOptions_, 0 = "Tutte"
  int modeFilter_ = 0; // indice in modeOptions_, 0 = "Tutti"
  bool potaSotaOnly_ = false; // v2.1x: mostra solo spot POTA/SOTA
  bool noPotaSota_ = false;   // 04/12/2026: nasconde gli spot POTA/SOTA (non persistito)
  bool cfgLoaded_ = false; // v2.04: i filtri si caricano da OlrConfig una volta sola
  String selCall_;          // v1.90: spot selezionato, per identita' (vedi onTouch)
  double selFreqKHz_ = 0;
  String selMode_;          // v2.xx: modo dedotto dello spot selezionato, per "Vai in QRG" (vedi onTouch)
  bool loginSent_ = false;  // v1.90: il nominativo si manda una volta sola per connessione
  unsigned long loginAtMs_ = 0;
  bool shDxSent_ = false;   // v1.90: richiesta "sh/dx 30" inviata (storico spot all'avvio)
  unsigned long shDxSentAtMs_ = 0;      // v2.08-RTOSexp17
  bool shDxRetrySent_ = false;          // v2.08-RTOSexp17: un solo ritentativo se non arriva nulla
  size_t preShDxSpotCount_ = 0;         // v2.08-RTOSexp17: per capire se sh/dx ha fruttato spot
  bool userDisconnected_ = false;      // v2.1x: l'utente ha premuto "Disconnetti" a mano
  unsigned long lastAutoConnectMs_ = 0; // v2.1x: throttle del tentativo di auto-connessione

  // v2.08-RTOSexp18: fetch periodico degli spot POTA/SOTA dall'API (vedi
  // potasota_core.h) - indipendente dalla connessione telnet del Cluster (puo'
  // avvenire anche se il Cluster e' disconnesso/non impostato). Fetch SINCRONO
  // (bloccante qualche secondo): per questo non e' ad ogni draw() ma ogni
  // POTASOTA_REFRESH_MS, e solo mentre questo pannello e' aperto.
  static constexpr unsigned long POTASOTA_REFRESH_MS = 10UL * 60UL * 1000UL;  // 10 minuti
  unsigned long lastApiFetchMs_ = 0;
  bool apiFetchedOnce_ = false;

  // v2.08-RTOSexp18: tetto comune a spots_ (prima 60, pensato solo per gli spot da
  // telnet) - alzato per fare posto anche agli spot POTA/SOTA dall'API, che possono
  // essere centinaia. Il Tab5 ha RAM ampia (32MB PSRAM) a differenza del Cardputer
  // (dove serviva una quota separata per fonte, vedi pAdd() in OLR_Suite_v2.8.ino).
  static constexpr size_t kMaxSpots_ = 400;

  int lastW_ = 1060;
  // v2.12 fix: prima un tetto fisso (12 righe, oltre mai visibili e nessun
  // modo di scorrere - segnalato dall'utente: "non ho modo di scorrere
  // verso il basso quindi vedo solo gli ultimi 12 spot"). Ora il numero di
  // righe si calcola dall'altezza reale del pannello (vedi drawSpotList()),
  // con una barra Su/Giu per il resto - stesso schema di panel_contest.h.
  static constexpr int MAX_ROWS = 12;   // tetto storico, non piu' usato per il disegno: vedi visibleRows_
  int visibleRows_ = 12;
  int clusterScroll_ = 0;
  int navUpX_ = 0, navUpY_ = 0, navDnX_ = 0, navDnY_ = 0;
  static constexpr int navBtnW_ = 90, navBtnH_ = 32;
  int editingField_ = -1;
  String buf_;

  std::vector<String> bandOptions_ = {"Tutte", "80m", "40m", "20m", "17m", "15m", "10m", "6m", "2m"};
  std::vector<String> modeOptions_ = {"Tutti", "CW", "SSB", "FT8", "DATA"};

  static constexpr int connBtnX_ = 20, connBtnY_ = 60, connBtnW_ = 140, connBtnH_ = 36;
  static constexpr int hostFieldX_ = 180, hostFieldY_ = 60;
  static constexpr int filterX_ = 20, filterY_ = 110;
  static constexpr int potaBtnW_ = 190, potaBtnGap_ = 14;   // v2.29: spostati qui, servono a modeBtnW()
  // v2.29: larghezze dei filtri calcolate sulla larghezza vera del pannello - in doppio
  // pannello (~600 px) i 9 filtri banda da 100 px uscivano a destra (si vedeva solo fino a
  // 15m) e il tasto POTA/SOTA dopo i filtri Modo spariva. Tetto ai valori di sempre.
  int bandBtnW() const { int w = (lastW_ - filterX_ - 16) / (int) bandOptions_.size(); return w > 100 ? 100 : w; }
  int modeBtnW() const { int w = (lastW_ - filterX_ - 16 - potaBtnW_ - potaBtnGap_) / (int) modeOptions_.size(); return w > 110 ? 110 : w; }
  // v2.1x: a 240 (prima 210) - col filtro Modo che occupa 158..194px,
  // l'intestazione della lista (listY_-26) cadeva DENTRO il filtro
  // Modo (184, sovrapposizione) - bug di spaziatura segnalato dall'utente
  // (01/12/2026, "distanziamo tra loro le scritte in modo che non si
  // sovrappongano"), corretto qui.
  static constexpr int listY_ = 240, rowH_ = 34;
  static constexpr int qrgBtnY_ = 60, qrgBtnW_ = 160, qrgBtnH_ = 36;
  // v1.90: prima fisso a x=900 - in doppio pannello (~530 px) il bottone
  // "Vai in QRG" finiva fuori dal pannello. Ora ancorato al bordo destro.
  int qrgBtnX() const { return lastW_ - qrgBtnW_ - 20; }
  int hostFieldW() const { int w = qrgBtnX() - hostFieldX_ - 12; return w > 260 ? 260 : (w < 120 ? 120 : w); }   // v2.29
  // v2.1x: pulsante "solo POTA/SOTA", subito dopo l'ultimo filtro Modo
  // sulla stessa riga (filterY_+48) - vedi richiesta utente in cima al file.
  int potaBtnX() const { return filterX_ + (int) modeOptions_.size() * modeBtnW() + potaBtnGap_; }

  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
  }

  void connectCluster() {
    if (cfg_.clusterHost.length() == 0) return;
    if (!WifiMgr::isConnected()) return;   // v1.90: senza rete il connect() bloccava inutilmente per secondi
    client_.connect(cfg_.clusterHost.c_str(), cfg_.clusterPort);
    rxBuf_ = "";
    promptBuf_ = "";
    loginSent_ = false;
    shDxSent_ = false;
    shDxRetrySent_ = false;
    shDxSentAtMs_ = 0;
    preShDxSpotCount_ = 0;
    loginAtMs_ = 0;
  }

  void disconnectCluster() { client_.stop(); }

  // v2.08-RTOSexp18: scarica (fetch SINCRONO, vedi potasota_core.h) e aggiunge gli spot
  // POTA/SOTA dall'API pubblica, indipendentemente dal Cluster telnet. Throttle a
  // POTASOTA_REFRESH_MS, e solo se c'e' una rete (altrimenti l'HTTPClient perderebbe
  // comunque tempo a fallire la connessione).
  void pumpApiSpots() {
    if (!WifiMgr::isConnected()) return;
    unsigned long now = millis();
    if (apiFetchedOnce_ && now - lastApiFetchMs_ < POTASOTA_REFRESH_MS) return;
    lastApiFetchMs_ = now;
    apiFetchedOnce_ = true;
    std::vector<potasota::ApiSpot> fetched;
    potasota::fetchPota(fetched);   // esito (conteggio/codice errore) non mostrato in UI per ora -
    potasota::fetchSota(fetched);   // *** DA VERIFICARE: aggiungere un indicatore se serve capire se fallisce ***
    for (const potasota::ApiSpot &a : fetched) ingestApiSpot(a);
  }

  // Converte un ApiSpot (potasota_core.h) in ClusterSpot e lo aggiunge a spots_ - STESSA
  // lista degli spot da telnet (richiesta utente: "comparissero tutti insieme"), cosi'
  // passano automaticamente dagli stessi filtri banda/modo/"solo POTA-SOTA" e dagli
  // stessi overlay (spettro/waterfall). A differenza di addSpot()/parseShDxLine() (spot
  // da telnet, inseriti in testa o in coda a seconda che siano "live" o storico), questi
  // si aggiungono in coda: non hanno un ordine di arrivo "live" significativo quanto gli
  // spot DX de, e non devono spingere via quelli appena arrivati dal Cluster.
  void ingestApiSpot(const potasota::ApiSpot &a) {
    ClusterSpot s;
    s.call = a.call;
    s.freqKHz = a.freqKHz;
    s.mode = a.mode;
    s.spotter = (a.src == 0) ? "API-POTA" : "API-SOTA";   // colonna "Spotter" vuota per gli spot da telnet
    s.comment = a.ref;
    if (a.name.length()) s.comment += " " + a.name;
    s.timeUtc = a.timeUtc;
    s.isPota = (a.src == 0);
    s.isSota = (a.src == 1);
    s.band = bandFromFreq(s.freqKHz);
    for (auto &x : spots_)   // gia' presente (stesso nominativo/fonte/frequenza): si aggiorna sul posto
      if (x.call == s.call && x.isPota == s.isPota && x.isSota == s.isSota && fabs(x.freqKHz - s.freqKHz) < 0.5) {
        x = s;
        return;
      }
    // Oltre il tetto comune (kMaxSpots_), si toglie PRIMA dal FONDO (non dalla testa,
    // dove stanno gli spot live piu' recenti del Cluster telnet - vedi addSpot()): qui e
    // in parseShDxLine() gli spot si aggiungono in coda, quindi il fondo e' il punto
    // piu' vecchio di questi due gruppi. Tolto prima di spingere il nuovo, altrimenti si
    // rischierebbe di togliere proprio quello appena aggiunto.
    if (spots_.size() >= kMaxSpots_) spots_.pop_back();
    spots_.push_back(s);
  }

  void startFieldEdit(int fieldId) {
    editingField_ = fieldId;
    buf_ = (fieldId == 0) ? cfg_.clusterHost : "";
    TextInput::setTextEntryMode(true);
  }

  void commitFieldEdit() {
    if (editingField_ == 0) cfg_.clusterHost = buf_;
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
    configSave(cfg_);
  }

  void cancelFieldEdit() {
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
  }

  // Legge quanto disponibile dal socket senza bloccare, gestisce il
  // prompt di login (euristica: "call" + ":" sulla stessa richiesta) e
  // spezza il resto in righe da passare a parseLine().
  void pump() {
    // v2.08-RTOSexp18: il fetch POTA/SOTA dall'API e' indipendente dalla
    // connessione telnet (puo' avvenire anche a Cluster disconnesso/non
    // impostato) - va quindi chiamato PRIMA del "return" qui sotto se il
    // telnet non e' connesso, altrimenti non partirebbe mai senza un host
    // Cluster configurato.
    pumpApiSpots();

    // v2.1x fix (01/12/2026, segnalato dall'utente: "non scarica automaticamente
    // quando ha verificato di avere connessione internet, bisogna premere
    // Connetti") - prima la connessione al cluster partiva SOLO dal tasto
    // "Connetti" in onTouch(): se il WiFi si collegava dopo l'apertura del
    // pannello (o il pannello veniva aperto quando il WiFi non era ancora
    // pronto), restava disconnesso finche' l'utente non toccava il bottone.
    // Ora si ritenta da soli, non piu' spesso di ogni 10s (connectCluster()/
    // client_.connect() puo' bloccare per un paio di secondi se l'host non
    // risponde) e solo se l'utente non ha disconnesso a mano in questa
    // sessione del pannello (userDisconnected_, azzerato ad ogni onEnter()).
    if (!client_.connected() && !userDisconnected_ && WifiMgr::isConnected() &&
        millis() - lastAutoConnectMs_ > 10000UL) {
      lastAutoConnectMs_ = millis();
      connectCluster();
    }
    if (!client_.connected()) return;
    while (client_.available()) {
      netActivity::markCluster();   // v0.83: per l'iconina "scambio dati" della barra di stato
      char c = (char) client_.read();
      if (c == '\n') {
        rxBuf_.trim();
        if (rxBuf_.length() > 0) parseLine(rxBuf_);
        rxBuf_ = "";
        promptBuf_ = "";
        continue;
      }
      if (c != '\r') {
        rxBuf_ += c;
        promptBuf_ += c;
        if (promptBuf_.length() > 40) promptBuf_.remove(0, 1);
      }

      // v1.90: riconosce sia "Please enter your call:" sia "login: " (DXSpider),
      // anche con lo spazio finale dopo i due punti (prima falliva: endsWith(":")),
      // e manda il nominativo una volta sola per connessione.
      if (!loginSent_ && (c == ':' || c == ' ')) {
        String low = promptBuf_;
        low.trim();
        low.toLowerCase();
        if ((low.indexOf("call") >= 0 || low.indexOf("login") >= 0) && low.endsWith(":")) {
          client_.print(cfg_.callsign + "\r\n");
          promptBuf_ = "";
          loginSent_ = true;
          loginAtMs_ = millis();
        }
      }
    }
    // v1.90: ultimi 30 spot subito dopo il login, come sulla Cardputer (v1.6:
    // il comando va mandato dopo una pausa, altrimenti il cluster lo ignora).
    // Senza, la lista restava vuota finche' non arrivava uno spot nuovo.
    // v2.08-RTOSexp17 (segnalato dall'utente: con la riconnessione automatica
    // all'apertura del pannello/all'avvio, a volte la lista restava vuota -
    // "probabilmente invia il comando troppo presto"): pausa portata da 3 a
    // 4 secondi (appena dopo il boot il cluster puo' impiegare un po' di piu'
    // a finire il MOTD rispetto a una riconnessione a meta' sessione), e
    // aggiunto UN ritentativo 5s dopo se non e' arrivato nessuno spot nel
    // frattempo (preShDxSpotCount_ confronta la dimensione di spots_ prima e
    // dopo), invece di lasciare la lista vuota per tutta la sessione.
    // *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO ***: i tempi (4s/5s) sono
    // scelti a occhio, da affinare se il problema si ripresenta.
    if (loginSent_ && !shDxSent_ && millis() - loginAtMs_ > 4000) {
      preShDxSpotCount_ = spots_.size();
      client_.print("sh/dx 30\r\n");
      shDxSent_ = true;
      shDxSentAtMs_ = millis();
    }
    if (shDxSent_ && !shDxRetrySent_ && spots_.size() == preShDxSpotCount_ &&
        millis() - shDxSentAtMs_ > 5000) {
      client_.print("sh/dx 30\r\n");
      shDxRetrySent_ = true;
    }
  }

  // Formato tipico: "DX de SPOTTER:   14025.0  DXCALL      commento   1234Z"
  void parseLine(const String &line) {
    if (!line.startsWith("DX de")) { parseShDxLine(line); return; }
    int colon = line.indexOf(':', 5);
    if (colon < 0) return;

    ClusterSpot s;
    s.spotter = line.substring(5, colon);
    s.spotter.trim();

    String rest = line.substring(colon + 1);
    rest.trim();

    int sp1 = rest.indexOf(' ');
    if (sp1 < 0) return;
    s.freqKHz = rest.substring(0, sp1).toDouble();

    rest = rest.substring(sp1 + 1);
    rest.trim();
    int sp2 = rest.indexOf(' ');
    if (sp2 < 0) { s.call = rest; rest = ""; }
    else { s.call = rest.substring(0, sp2); rest = rest.substring(sp2 + 1); }

    rest.trim();
    s.comment = rest;
    int z = rest.lastIndexOf('Z');
    if (z > 0 && z >= (int) rest.length() - 5) {
      int timeStart = z - 4;
      if (timeStart >= 0) {
        s.timeUtc = rest.substring(timeStart, z + 1);
        s.comment = rest.substring(0, timeStart);
        s.comment.trim();
      }
    }

    String upperComment = s.comment; upperComment.toUpperCase();
    s.isPota = upperComment.indexOf("POTA") >= 0;
    s.isSota = upperComment.indexOf("SOTA") >= 0;
    s.band = bandFromFreq(s.freqKHz);
    s.mode = deduceMode(s);
    spots_.insert(spots_.begin(), s);
    if (spots_.size() > kMaxSpots_) spots_.pop_back();
  }

  // v1.90: righe di risposta a "sh/dx" (formato diverso dagli spot live):
  //   "  14025.0  JA1XYZ      28-Nov-2026 1810Z  CQ CQ           <IU1ABC>"
  // freq, nominativo, data, ora, commento, <spotter>. Le righe arrivano dal
  // piu' recente al piu' vecchio: si aggiungono IN CODA, cosi' gli spot live
  // successivi (inseriti in testa) restano sopra. Righe che non tornano col
  // formato vengono ignorate.
  void parseShDxLine(const String &lineIn) {
    String line = lineIn;
    line.trim();
    if (line.length() < 20 || !isdigit((unsigned char) line[0])) return;
    int lt = line.lastIndexOf('<'), gt = line.lastIndexOf('>');
    if (lt < 0 || gt < lt) return;
    ClusterSpot s;
    s.spotter = line.substring(lt + 1, gt);
    String rest = line.substring(0, lt);
    rest.trim();
    int sp = rest.indexOf(' ');
    if (sp < 0) return;
    s.freqKHz = rest.substring(0, sp).toDouble();
    if (s.freqKHz < 1000) return;
    rest = rest.substring(sp + 1); rest.trim();
    sp = rest.indexOf(' ');
    if (sp < 0) return;
    s.call = rest.substring(0, sp);
    rest = rest.substring(sp + 1); rest.trim();
    sp = rest.indexOf(' ');                    // data (dd-Mon-yyyy): non usata
    if (sp < 0 || rest.indexOf('-') < 0 || rest.indexOf('-') > sp) return;
    rest = rest.substring(sp + 1); rest.trim();
    sp = rest.indexOf(' ');
    String tm = sp < 0 ? rest : rest.substring(0, sp);
    if (!tm.endsWith("Z")) return;
    s.timeUtc = tm;
    s.comment = sp < 0 ? String("") : rest.substring(sp + 1);
    s.comment.trim();
    String up = s.comment; up.toUpperCase();
    s.isPota = up.indexOf("POTA") >= 0;
    s.isSota = up.indexOf("SOTA") >= 0;
    s.band = bandFromFreq(s.freqKHz);
    s.mode = deduceMode(s);
    for (auto &x : spots_) if (x.call == s.call && fabs(x.freqKHz - s.freqKHz) < 0.5) return;   // gia' presente
    if (spots_.size() >= kMaxSpots_) return;
    spots_.push_back(s);
  }

  // v1.90: modo dello spot. Prima il filtro "CW/SSB/FT8/DATA" cercava la
  // parola solo nel commento, e la maggior parte degli spot non la
  // contiene: col filtro attivo la lista si svuotava quasi del tutto. Ora:
  // prima il commento, poi le frequenze FT8 standard, poi il segmento CW
  // del piano di banda IARU R1 (approssimato), altrimenti SSB in HF.
  static String deduceMode(const ClusterSpot &s) {
    String up = s.comment; up.toUpperCase();
    if (up.indexOf("FT8") >= 0) return "FT8";
    if (up.indexOf("FT4") >= 0 || up.indexOf("RTTY") >= 0 || up.indexOf("PSK") >= 0 || up.indexOf("JS8") >= 0) return "DATA";
    if (up.indexOf("CW") >= 0) return "CW";
    if (up.indexOf("SSB") >= 0 || up.indexOf("USB") >= 0 || up.indexOf("LSB") >= 0) return "SSB";
    static const double ft8[] = {1840, 3573, 5357, 7074, 10136, 14074, 18100, 21074, 24915, 28074, 50313, 144174};
    for (double f : ft8) if (fabs(s.freqKHz - f) <= 3.0) return "FT8";
    struct Seg { double lo, hi; };
    static const Seg cw[] = {{1810, 1838}, {3500, 3570}, {7000, 7040}, {10100, 10130}, {14000, 14070},
                             {18068, 18095}, {21000, 21070}, {24890, 24915}, {28000, 28070}, {50000, 50100}, {144000, 144150}};
    for (const Seg &g : cw) if (s.freqKHz >= g.lo && s.freqKHz < g.hi) return "CW";
    return "SSB";
  }

  static String bandFromFreq(double khz) {
    if (khz >= 3500 && khz <= 4000) return "80m";
    if (khz >= 7000 && khz <= 7300) return "40m";
    if (khz >= 10100 && khz <= 10150) return "30m";
    if (khz >= 14000 && khz <= 14350) return "20m";
    if (khz >= 18068 && khz <= 18168) return "17m";
    if (khz >= 21000 && khz <= 21450) return "15m";
    if (khz >= 24890 && khz <= 24990) return "12m";
    if (khz >= 28000 && khz <= 29700) return "10m";
    if (khz >= 50000 && khz <= 54000) return "6m";
    if (khz >= 144000 && khz <= 148000) return "2m";
    return "?";
  }

  std::vector<ClusterSpot> filteredSpots() {
    std::vector<ClusterSpot> out;
    String band = bandOptions_[(size_t) bandFilter_];
    String mode = modeOptions_[(size_t) modeFilter_];
    for (auto &s : spots_) {
      if (band != "Tutte" && s.band != band) continue;
      if (mode != "Tutti" && s.mode != mode) continue;   // v1.90: modo dedotto (vedi deduceMode())
      if (potaSotaOnly_ && !s.isPota && !s.isSota) continue;   // v2.1x
      if (noPotaSota_ && (s.isPota || s.isSota)) continue;     // 04/12/2026
      out.push_back(s);
    }
    return out;
  }

  void drawConnBar(M5Canvas &canvas) {
    lastW_ = canvas.width();
    bool connected = client_.connected();
    canvas.fillRoundRect(connBtnX_, connBtnY_, connBtnW_, connBtnH_, 8,
                          connected ? Theme::COL_OK : Theme::COL_ACCENT);
    KeyNav::add(connBtnX_, connBtnY_, connBtnW_, connBtnH_);   // v2.28
    KeyNav::add(hostFieldX_, hostFieldY_, hostFieldW(), 36);
    canvas.setTextColor(Theme::COL_BG);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(connected ? T("Disconnetti", "Disconnect") : T("Connetti", "Connect"), connBtnX_ + 10, connBtnY_ + 10);

    bool editingHost = (editingField_ == 0);
    canvas.setTextColor(editingHost ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
    String shownHost = editingHost ? (buf_ + "_")
                                    : (cfg_.clusterHost.length() ? (cfg_.clusterHost + ":" + String(cfg_.clusterPort)) : String(T("(host non impostato - tocca qui)", "(host not set - tap here)")));
    Theme::drawFit(canvas, shownHost, hostFieldX_, hostFieldY_ + 10, hostFieldW());   // v2.29: non finisce sotto "Vai in QRG"

    if (radio() && radio()->isConnected()) {
      bool can = selFreqKHz_ > 0;
      canvas.fillRoundRect(qrgBtnX(), qrgBtnY_, qrgBtnW_, qrgBtnH_, 8, can ? Theme::COL_ACCENT : Theme::COL_ACCENT_DIM);
      KeyNav::add(qrgBtnX(), qrgBtnY_, qrgBtnW_, qrgBtnH_);
      canvas.setTextColor(can ? Theme::COL_BG : Theme::COL_ACCENT);
      canvas.drawString(T("Vai in QRG", "Go to QRG"), qrgBtnX() + 10, qrgBtnY_ + 10);
    }
  }

  void drawFilters(M5Canvas &canvas) {
    canvas.setTextSize(Theme::TXT_SMALL);
    for (size_t i = 0; i < bandOptions_.size(); i++) {
      int bx = filterX_ + (int) i * bandBtnW();
      bool sel = ((int) i == bandFilter_);
      canvas.fillRoundRect(bx, filterY_, bandBtnW() - 4, 36, 6, sel ? Theme::COL_ACCENT_DIM : Theme::COL_SIDEBAR_BG);
      KeyNav::add(bx, filterY_, bandBtnW() - 4, 36);
      canvas.setTextColor(sel ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
      Theme::drawFit(canvas, bandOptions_[i] == "Tutte" ? String(T("Tutte", "All")) : bandOptions_[i], bx + 6, filterY_ + 8, bandBtnW() - 14);   // v2.29: drawFit   // v2.20: valore interno resta "Tutte"
    }
    for (size_t i = 0; i < modeOptions_.size(); i++) {
      int bx = filterX_ + (int) i * modeBtnW();
      bool sel = ((int) i == modeFilter_);
      canvas.fillRoundRect(bx, filterY_ + 48, modeBtnW() - 4, 36, 6, sel ? Theme::COL_ACCENT_DIM : Theme::COL_SIDEBAR_BG);
      KeyNav::add(bx, filterY_ + 48, modeBtnW() - 4, 36);
      canvas.setTextColor(sel ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
      Theme::drawFit(canvas, modeOptions_[i] == "Tutti" ? String(T("Tutti", "All")) : modeOptions_[i], bx + 6, filterY_ + 56, modeBtnW() - 14);   // v2.29: drawFit
    }
    // v2.1x: pulsante "solo POTA/SOTA", stessa riga dei filtri Modo, colore
    // OK (verde, come gli spot POTA in lista) quando attivo per riconoscerlo
    // a colpo d'occhio dagli altri filtri (ACCENT_DIM).
    {
      bool sel = potaSotaOnly_ || noPotaSota_;
      canvas.fillRoundRect(potaBtnX(), filterY_ + 48, potaBtnW_ - 4, 36, 6,
                           potaSotaOnly_ ? Theme::COL_OK : (noPotaSota_ ? Theme::COL_WARN : Theme::COL_SIDEBAR_BG));
      KeyNav::add(potaBtnX(), filterY_ + 48, potaBtnW_ - 4, 36);
      canvas.setTextColor(sel ? Theme::COL_BG : Theme::COL_TEXT_DIM);
      Theme::drawFit(canvas, potaSotaOnly_ ? T("Solo POTA/SOTA", "POTA/SOTA only") : (noPotaSota_ ? "No POTA/SOTA" : T("Tutti gli spot", "All spots")), potaBtnX() + 8, filterY_ + 56, potaBtnW_ - 18);
    }
  }

  void drawSpotList(M5Canvas &canvas) {
    auto filtered = filteredSpots();
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("Ora   Nominativo   Freq.kHz  Banda  Spotter        Commento", "Time  Callsign     Freq.kHz  Band   Spotter        Comment"), 20, listY_ - 26);

    // v2.12 fix: righe calcolate dall'altezza reale del pannello, riservando
    // 44px in fondo per la barra Su/Giu - prima un tetto fisso (MAX_ROWS=12)
    // nascondeva senza possibilita' di scorrimento qualunque spot oltre il
    // 12simo (segnalato dall'utente).
    visibleRows_ = (canvas.height() - listY_ - 44) / rowH_;
    if (visibleRows_ < 3) visibleRows_ = 3;
    int maxScroll = (int) filtered.size() > visibleRows_ ? (int) filtered.size() - visibleRows_ : 0;
    if (clusterScroll_ > maxScroll) clusterScroll_ = maxScroll;
    if (clusterScroll_ < 0) clusterScroll_ = 0;

    int y = listY_;
    for (int r = 0; r < visibleRows_ && clusterScroll_ + r < (int) filtered.size(); r++) {
      const ClusterSpot &s = filtered[(size_t) (clusterScroll_ + r)];
      bool sel = selFreqKHz_ > 0 && s.call == selCall_ && fabs(s.freqKHz - selFreqKHz_) < 0.05;
      uint32_t col = s.isPota ? Theme::COL_OK : (s.isSota ? Theme::COL_WARN : Theme::COL_TEXT);
      if (sel) canvas.fillRect(16, y - 4, canvas.width() - 32, rowH_ - 4, Theme::COL_ACCENT_DIM);
      KeyNav::add(16, y - 2, canvas.width() - 32, rowH_ - 6);   // v2.28: riga spot selezionabile da tastiera

      String line = s.timeUtc + " " + pad(s.call, 11) + pad(String(s.freqKHz, 1), 10) +
                    pad(s.band, 7) + pad(s.spotter, 14) + s.comment;
      canvas.setTextColor(col);
      Theme::drawFit(canvas, line, 20, y, canvas.width() - 40);
      y += rowH_;
    }
    if (filtered.empty()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(T("Nessuno spot (ancora non connesso, o nessuno spot per questi filtri).", "No spots (not connected yet, or no spots for these filters)."), 20, y);
    }

    // v2.12: barra Su/Giu + contatore, sotto l'ultima riga visibile.
    navUpX_ = 20; navUpY_ = listY_ + visibleRows_ * rowH_ + 6;
    navDnX_ = navUpX_ + navBtnW_ + 12; navDnY_ = navUpY_;
    bool canUp = clusterScroll_ > 0;
    bool canDn = clusterScroll_ + visibleRows_ < (int) filtered.size();
    canvas.fillRoundRect(navUpX_, navUpY_, navBtnW_, navBtnH_, 6, canUp ? Theme::COL_ACCENT : Theme::COL_PANEL_BG);
    KeyNav::add(navUpX_, navUpY_, navBtnW_, navBtnH_);
    canvas.setTextColor(canUp ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(T("^ Su", "^ Up"), navUpX_ + 12, navUpY_ + 8);
    canvas.fillRoundRect(navDnX_, navDnY_, navBtnW_, navBtnH_, 6, canDn ? Theme::COL_ACCENT : Theme::COL_PANEL_BG);
    KeyNav::add(navDnX_, navDnY_, navBtnW_, navBtnH_);
    canvas.setTextColor(canDn ? Theme::COL_BG : Theme::COL_TEXT_DIM);
    canvas.drawString(T("Giu v", "Down v"), navDnX_ + 6, navDnY_ + 8);
    if (!filtered.empty()) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(String(clusterScroll_ + 1) + "-" + String(min((int) filtered.size(), clusterScroll_ + visibleRows_)) +
                             T(" di ", " of ") + String((int) filtered.size()),
                         navDnX_ + navBtnW_ + 20, navDnY_ + 8);
    }
  }

  String pad(String s, int n) {
    while ((int) s.length() < n) s += ' ';
    return s.substring(0, n);
  }
};
