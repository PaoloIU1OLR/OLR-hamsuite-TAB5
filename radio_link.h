// radio_link.h - interfaccia comune per il collegamento con la radio
// (IC-705, CI-V), indipendente dal trasporto: WiFi (protocollo di rete
// Icom, porte 50001/50002/50003) o USB (CI-V diretto via porta seriale
// CDC "IC-705 Serial Port A (CI-V)", come documentato nel manuale IC-705).
//
// I moduli (Cluster, Log, Satelliti/Rotore...) parlano SOLO con questa
// interfaccia, mai con l'implementazione concreta: cosi' "manda questa
// frequenza alla radio" funziona allo stesso modo sia che il 705 sia
// collegato via WiFi sia via USB, e il modulo non deve saperlo.
#pragma once
#include <Arduino.h>

class RadioLink {
public:
  virtual ~RadioLink() {}

  // Da chiamare una volta (apre socket/porta). Ritorna false se il
  // trasporto non e' disponibile (es. nessun host configurato).
  virtual bool begin() = 0;

  // Da chiamare nel loop(): non deve bloccare per più di qualche ms.
  virtual void update() = 0;

  virtual bool isConnected() const = 0;

  // true se questo trasporto sta usando il WiFi per conto proprio (es.
  // modo AP del 705: la rete e' la radio stessa, non quella di casa) -
  // usato da WifiMgr (v0.82) per non interferirci mentre e' attivo.
  // Default false: solo Icom705Link in modo AP lo mette a true.
  virtual bool usesOwnWifiNetwork() const { return false; }

  // true se c'e' stato un vero scambio dati (TX/RX) di recente - per
  // l'iconina "scambio dati" della barra di stato (v0.83). Default false.
  virtual bool recentActivity() const { return false; }

  // Codice dell'ultimo errore di collegamento (0 = nessuno) - per il
  // pallino "CAT" della barra di stato (v1.17): verde se isConnected(),
  // rosso se non connessa ma con un errore recente (lastErrorCode()!=0),
  // grigio altrimenti (inattiva o tentativo in corso). Default 0:
  // Icom705Link/QmxLink lo riempiono davvero (vedi lastError() in
  // ciascuna classe).
  virtual int lastErrorCode() const { return 0; }

  // Frequenza in Hz. setFrequencyHz invia il comando CI-V 0x05.
  virtual bool setFrequencyHz(double hz) = 0;
  virtual double frequencyHz() const = 0;

  virtual const char *transportName() const = 0; // "WiFi" / "USB" / "Nessuno"

  // v2.1x: modo attuale letto dalla radio (es. "USB", "LSB", "CW", "AM",
  // "FM"), richiesto esplicitamente dall'utente per il Log ("se e' collegata
  // una radio il modo deve essere letto da li'"). Stringa vuota = radio non
  // collegata o modo non leggibile con questo collegamento (default qui,
  // comportamento invariato per chi non lo implementa) - solo IC-705 lo
  // implementa per ora via CI-V, vedi radio_icom705_link.h.
  virtual String modeName() const { return ""; }

  // v2.xx: imposta il modo dato un modo "dedotto" generico (es. "CW",
  // "SSB", "FT8", "DATA" - vedi ClusterPanel::deduceMode() in
  // panel_cluster.h) e la frequenza in kHz, cosi' il chiamante (es. "Vai in
  // QRG" del Cluster) non deve conoscere i dettagli CI-V/CAT della radio
  // concreta. Richiesto per correggere un bug segnalato dall'utente:
  // cambiare frequenza da uno spot senza adattare il modo al bandplan
  // (es. da 14250 USB a uno spot CW a 14025 restava in USB). Default: non
  // implementato (nessun comando mandato, nessun modulo si rompe se non
  // lo implementa) - vedi radio_icom705_link.h per l'unica implementazione
  // vera per ora.
  virtual bool setModeFromBandplan(const String &deducedMode, double freqKHz) {
    (void) deducedMode; (void) freqKHz; return false;
  }

  // 02/12/2026: aggiunta per l'integrazione del pannello FT8 (portata dalla
  // fork FT8Tab5, dove serviva per tenere premuto il PTT durante l'invio
  // GFSK): true = PTT giu' (trasmetti), false = PTT su (ricevi). Default
  // false/non implementato, coerente con lo schema gia' in uso in questo
  // file (nessun modulo esistente si rompe se non lo implementa).
  // Icom705Link la implementa gia' (CI-V 0x1C/0x00, concreta in
  // radio_icom705_link.h, da prima di questa modifica - qui diventa
  // ufficialmente un override di questa virtuale); QmxLink la implementa
  // in radio_qmx_link.h (CAT TX;/RX;, portata da FT8Tab5).
  virtual bool setPtt(bool tx) { (void) tx; return false; }

  // 02/12/2026, integrazione FT8 (seguito di setPtt() sopra): due possibili
  // percorsi per mandare l'audio FT8 sintetizzato alla radio, SENZA cavo
  // audio esterno (ft8_tx_audio.h sceglie fra i due, vedi quel file):
  //  - usesNetworkAudioTx(): true se questa radio accetta PCM via rete
  //    (icom705::sendAudioPcm(), stessa sessione UDP gia' usata per l'audio
  //    RX) - SOLO Icom705Link in WiFi (AP o Rete) lo mette a true, vedi
  //    radio_icom705_link.h.
  //  - usesUsbAudioTx()/usbAudioTxStart()/usbAudioTxPush()/usbAudioTxQueued()/
  //    usbAudioTxStop(): percorso USB generico, per QMX/RedCorner o il 705
  //    via USB. *** NON implementato in questa integrazione *** (la fork
  //    FT8Tab5 lo aggiungeva con un blocco USB isocrono OUT mai provato su
  //    hardware, sia in qmx.h sia in radio_icom705.h - volutamente non
  //    portato qui per non toccare codice USB gia' delicato e funzionante,
  //    vedi la valutazione di integrazione): restano tutti ai default sotto
  //    (false/0/no-op) per OGNI radio, quindi ft8_tx_audio.h::playUsbAudio()
  //    fallira' sempre e ft8_engine.h::send() si rifiutera' di trasmettere
  //    (comportamento gia' previsto e sicuro, vedi quel file) quando la
  //    radio attiva e' QMX/RedCorner o il 705 via USB - solo il 705 in WiFi
  //    puo' trasmettere FT8 in questa integrazione. Il PTT via CAT (setPtt()
  //    sopra) resta comunque disponibile anche per QMX: quello che manca e'
  //    SOLO la consegna dell'audio sintetizzato, non il comando PTT.
  virtual bool usesNetworkAudioTx() const { return false; }
  virtual bool usesUsbAudioTx() const { return false; }
  virtual bool usbAudioTxStart() { return false; }
  virtual int  usbAudioTxPush(const int16_t* /*pcm*/, int /*n*/) { return 0; }
  virtual int  usbAudioTxQueued() const { return 0; }
  virtual void usbAudioTxStop() {}

  // 02/12/2026, integrazione FT8: richiesto dal selettore di frequenza del
  // pannello FT8 (panel_ft8.h) - quando si sceglie una frequenza la radio
  // deve passare in modo dati (USB-D), non solo cambiare frequenza,
  // altrimenti il TX potrebbe uscire in fonia invece che nel modo dati
  // atteso da FT8. Default: non supportato. Icom705Link la implementa
  // (radio_icom705_link.h, nuova setDataModeOn() + questo override);
  // QmxLink resta al default (nessun comando CAT equivalente scritto per
  // questa radio, ne' qui ne' nella fork FT8Tab5 originale).
  virtual bool setDataModeUsb() { return false; }
};
