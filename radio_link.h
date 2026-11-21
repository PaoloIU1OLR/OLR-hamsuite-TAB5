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

  // Codice di errore dell'ultimo tentativo di collegamento (0 = nessun
  // errore) - per il pallino "CAT" verde/rosso/grigio della barra di
  // stato (v1.17, lavorata in un'altra sessione Claude in parallelo:
  // vedi radio_icom705_link.h/radio_qmx_link.h per gli override concreti,
  // entrambi richiamano il loro lastError() già esistente). Default 0:
  // nessuna implementazione concreta che non lo sovrascrive mostra mai
  // il pallino rosso.
  virtual int lastErrorCode() const { return 0; }

  // Frequenza in Hz. setFrequencyHz invia il comando CI-V 0x05.
  virtual bool setFrequencyHz(double hz) = 0;
  virtual double frequencyHz() const = 0;

  virtual const char *transportName() const = 0; // "WiFi" / "USB" / "Nessuno"
};
