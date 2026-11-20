#include "wifi_mgr.h"
#include <WiFi.h>

namespace WifiMgr {

bool connectBestKnown(const OlrConfig &cfg, uint32_t timeoutMs) {
  WiFi.mode(WIFI_STA);
  int n = WiFi.scanNetworks();
  if (n <= 0) return false;

  // Trova, tra le reti note in cfg, quella visibile con RSSI migliore
  int bestSlot = -1;
  int32_t bestRssi = -999;
  for (int i = 0; i < n; i++) {
    String ssid = WiFi.SSID(i);
    for (int s = 0; s < OlrConfig::MAX_WIFI_SLOTS; s++) {
      if (cfg.wifi[s].ssid.length() == 0) continue;
      if (cfg.wifi[s].ssid == ssid && WiFi.RSSI(i) > bestRssi) {
        bestRssi = WiFi.RSSI(i);
        bestSlot = s;
      }
    }
  }
  WiFi.scanDelete();
  if (bestSlot < 0) return false;

  WiFi.begin(cfg.wifi[bestSlot].ssid.c_str(), cfg.wifi[bestSlot].pass.c_str());
  uint32_t start = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - start < timeoutMs) {
    delay(100);
  }
  return WiFi.status() == WL_CONNECTED;
}

bool isConnected() { return WiFi.status() == WL_CONNECTED; }
String currentSsid() { return WiFi.SSID(); }
int8_t currentRssi() { return (int8_t) WiFi.RSSI(); }

} // namespace WifiMgr
