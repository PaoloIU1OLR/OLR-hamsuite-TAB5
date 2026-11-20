// wifi_mgr.h - stesso schema usato in OLR Suite Cardputer: piu' reti note,
// connessione automatica a quella piu' forte tra le visibili, fallback alle
// altre. Sul Tab5 il WiFi passa dal modulo ESP32-C6 (via ESP-Hosted): la
// API lato sketch resta la stessa (WiFi.h), solo un po' piu' di latenza
// nella scansione rispetto a un ESP32-S3 con radio integrata.
#pragma once
#include "config.h"

namespace WifiMgr {
  // Scansiona le reti visibili e si connette alla piu' forte tra quelle
  // presenti in cfg.wifi[]. Ritorna true se connesso entro il timeout.
  bool connectBestKnown(const OlrConfig &cfg, uint32_t timeoutMs = 8000);

  bool isConnected();
  String currentSsid();
  int8_t currentRssi();
}
