// radio_qmx_link.h - adatta il motore qmx (qmx.h, PORTATO dalla OLR Suite
// Cardputer in v0.90) all'interfaccia comune RadioLink, cosi' Cluster
// ("Vai in QRG") puo' parlare con la QRP Labs QMX o col RedCorner/uSDX+
// esattamente come parla con l'IC-705 (radio_icom705_link.h), senza
// saperlo.
//
// qmx:: e' un modulo "globale" (un solo collegamento alla volta): questa
// classe va istanziata una sola volta in OLR_Suite_Tab5.ino, come
// Icom705Link. radioType in config.h decide quale delle due e' quella
// "attiva" in un dato momento (vedi activeRadioLink() nel .ino) - non
// sono usate insieme.
//
// A differenza dell'IC-705, il protocollo CAT stile Kenwood della QMX non
// ha equivalenti dei comandi CI-V per split RX/TX, VFO selezionato/non
// selezionato o toni subaudio usati dal Doppler dei satelliti
// (sat_doppler.h) - infatti anche sulla Cardputer il Doppler funziona
// solo con radio Icom (comandi CI-V nativi, vedi dopplerStep()/engState
// nell'.ino originale). Qui non viene quindi riprodotto: coi
// pannelli Satelliti/CW Assist con QMX/RedCorner attivi restano semplicemente
// "radio non collegata" per quelle funzioni, mentre Cluster/Log (frequenza
// semplice) funzionano tramite RadioLink come con l'IC-705.
#pragma once
#include "radio_link.h"
#include "qmx.h"

class QmxLink : public RadioLink {
public:
  bool begin() override {
    if (qmx::busy()) return true; // già in corso/collegato
    qmx::Config c = {};
    qmx::start(c); // non bloccante: avvia il task USB, join lo stato con isConnected()/busy()
    return true;
  }

  void disconnect() { qmx::stop(); }
  bool busy() const { return qmx::busy(); }
  int lastError() const { return qmx::g_err; }
  const char *stateText() const { return qmx::stateText(qmx::g_state); }
  const char *errorText() const { return qmx::errText(qmx::g_err); }
  const char *transportName() const override { return "USB"; }

  // Il parsing CAT avviene nel task USB dedicato (qmx.h), non serve
  // svuotare nessuna coda qui - a differenza di Icom705Link::update(),
  // che legge i frame CI-V dalla coda icom705::recvCiv().
  void update() override {}

  bool isConnected() const override { return qmx::ready(); }

  // Niente WiFi coinvolto: sempre false, a differenza dell'IC-705 in
  // modo AP (vedi Icom705Link::usesOwnWifiNetwork()).
  bool usesOwnWifiNetwork() const override { return false; }
  bool recentActivity() const override { return qmx::recentActivity(); }

  double frequencyHz() const override { return (double) qmx::getFreq(); }

  bool setFrequencyHz(double hz) override {
    if (!qmx::ready()) return false;
    qmx::setFreq((uint32_t) (hz + 0.5));
    return true;
  }
};
