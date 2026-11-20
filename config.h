// config.h - configurazione condivisa su SD, compatibile con il formato
// usato da OLR Suite QRP / 705-Sat sul Cardputer ADV (stesso config.txt,
// cosi' le due famiglie di firmware possono leggere la stessa SD).
//
// Formato: righe "CHIAVE=VALORE", righe sconosciute vengono conservate e
// riscritte intatte (come gia' deciso per l'unione OLR Suite / 705-Sat).
#pragma once
#include <Arduino.h>
#include <vector>

struct WifiSlot {
  String ssid;
  String pass;
};

struct OlrConfig {
  // Identita' stazione
  String callsign;
  String locator;

  // Reti WiFi note (stesso schema multi-slot del Cardputer: auto-connessione
  // alla piu' forte visibile tra quelle note, fallback alle altre)
  static const int MAX_WIFI_SLOTS = 4;
  WifiSlot wifi[MAX_WIFI_SLOTS];

  // Tipo di radio collegata (novità v0.90): 0=IC-705 (WiFi o USB, CI-V),
  // 1=QRP Labs QMX (USB, CAT stile Kenwood), 2=RedCorner/(tr)uSDX (stesso
  // CAT Kenwood della QMX - l'utente possiede anche questo, vedi qmx.h).
  // La Cardputer ha un concetto analogo (RT_IC705/RT_XIEGU_G90/
  // RT_XIEGU_X6100/RT_QMX/RT_TRUSDX, 5 valori) ma qui NON e' la stessa
  // numerazione: gli Xiegu non sono stati portati (l'utente non li
  // possiede) - occhio se si copia questo campo a mano da un config.txt
  // della Cardputer, non e' compatibile 1:1 come gli altri campi radio.
  uint8_t radioType = 0;

  // IC-705: stessi campi e stesse chiavi su SD della OLR Suite Cardputer
  // (icom705::Config in radio_icom705.h), cosi' la SD resta intercambiabile.
  // radioMode: 0=AP del 705, 1=Rete di casa/hotspot, 2=USB (cavo, CI-V diretto)
  // Usato solo quando radioType==0 (IC-705) - QMX/RedCorner sono solo USB.
  uint8_t radioMode = 0;
  String radioSsid;     // rete creata dal 705 in modo AP
  String radioWpass;
  String radioIp;       // IP della radio (modo Rete; vuoto = automatico in AP)
  String radioUser;     // Network User1 del 705 (Remote Settings)
  String radioPass;
  uint8_t radioCivAddr = 0xA4; // indirizzo CI-V del 705

  // DX Cluster (telnet) per il pannello Cluster/POTA-SOTA
  String clusterHost;
  uint16_t clusterPort = 7300; // porta telnet tipica (DXSpider/AR-Cluster variano)

  // Schermo
  uint8_t brightness = 180; // 0-255
  uint16_t standbySeconds = 120;

  // Rotazione: 0 = Automatica (segue l'IMU/accelerometro del Tab5),
  // 1 = Orizzontale bloccata, 2 = Verticale bloccata.
  uint8_t rotationMode = 0;

  // Fuso orario locale (novità v0.83), offset fisso in minuti da UTC (es.
  // +60 = UTC+1), per l'ora locale nella barra di stato. Nessun cambio
  // automatico ora legale/solare - va aggiornato a mano quando serve.
  int16_t utcOffsetMin = 0;

  // Bluetooth acceso/spento (novità v0.83): non lo usa ancora nessun
  // modulo della suite (come sulla Cardputer). La barra di stato mostra
  // questo stato e lo cambia col tocco, ma NON chiama ancora una vera API
  // radio BT (btStart()/btStop()): il Tab5/ESP32-P4 non ha un controller
  // BT integrato, passa dal coprocessore ESP32-C6 via ESP-Hosted, e non è
  // verificato se/come questa versione del core lo esponga - vedi
  // status_bar.h. Per ora e' solo uno stato persistito, pronto per il
  // giorno in cui si scoprira' come controllare davvero il BT.
  bool btEnabled = false;

  // Quota stazione in metri sul livello del mare (novità v0.84), usata dal
  // modulo Satelliti (satcore::qthAltM()) per il calcolo di AOS/LOS/
  // elevazione - prima fissa a 0 m (pianura), mai esposta in Settaggi.
  // Non presente come campo dedicato sulla Cardputer (che aggiorna la
  // quota solo da un eventuale GPS, non da un'impostazione manuale) -
  // novità di questo progetto.
  int16_t stationAltM = 0;

  // Modo "Contest" del Light QRP Log (novità v0.95), PORTATO dalla
  // Cardputer (chiavi SD CONTEST/CONTESTSER identiche): quando attivo,
  // il modulo di log aggiunge due campi - scambio ricevuto dall'altra
  // stazione (es. zona/provincia/RST, testo libero) e il progressivo
  // (serial) che si e' inviato - salvati in ADIF come SRX_STRING/STX.
  // contestSerial si incrementa da solo dopo ogni QSO salvato in questo
  // modo (persistito per non ripartire da 1 ad ogni riavvio a meta' gara).
  bool logContest = false;
  int contestSerial = 1;

  // Pairing ESP-NOW di Loop/Rotore (novità v0.81) e calibrazione
  // meccanica del Rotore: stesse chiavi SD della Cardputer (LOOPMAC/
  // ROTORMAC/ROTORTRIM/ROTORELTRIM/ROTORAZREV) - caricate in
  // loopnow::/rotornow:: all'avvio (OLR_Suite_Tab5.ino), cosi' il
  // pairing non va ripetuto ad ogni riavvio.
  bool loopPaired = false;
  uint8_t loopMac[6] = {0, 0, 0, 0, 0, 0};
  bool rotorPaired = false;
  uint8_t rotorMac[6] = {0, 0, 0, 0, 0, 0};
  int16_t rotorTrimDeciDeg = 0;
  int16_t rotorElTrimDeciDeg = 0;
  bool rotorAzReverse = true; // confermato invertito sul rotore dell'utente (Cardputer)

  // Righe non riconosciute: conservate per riscrittura fedele
  std::vector<String> unknownLines;

  bool loadedOk = false;
};

// Carica da /OLR_TAB5/config.txt (fallback: /config.txt in radice SD, come
// sul Cardputer, per poter riusare la stessa SD senza doverla riorganizzare)
bool configLoad(OlrConfig &cfg);

// Salva su SD mantenendo le righe sconosciute (mai sovrascrivere dati di cui
// questo firmware non conosce il significato: potrebbero servire al 705-Sat
// o alla OLR Suite Cardputer se la SD viene scambiata tra i due dispositivi)
bool configSave(const OlrConfig &cfg);
