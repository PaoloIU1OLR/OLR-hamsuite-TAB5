// status_bar.h - barra di stato in ALTO, sempre visibile su ogni schermata
// (novità v0.83, richiesta dall'utente: "un sistema simile a come succede
// sui cellulari"). Mostra ora locale + UTC, un'iconina "scambio dati" (si
// accende quando CAT/Cluster/ESP-NOW hanno scambiato qualcosa di recente),
// WiFi, un pallino "CAT" verde/rosso/grigio per la radio collegata (novità
// v1.17, qualunque sia il trasporto USB/WiFi - vedi sotto), e una
// scorciatoia per i Settaggi. Disegno vettoriale semplice (niente icone
// RLE), stesso spirito del resto della UI - vedi theme.h.
//
// *** RIMOSSO in v1.17: icona/toggle Bluetooth ***
// Tolti su richiesta dell'utente: il Tab5 (ESP32-P4) non ha un controller
// BT integrato (passerebbe dal coprocessore ESP32-C6 via ESP-Hosted, non
// verificato se/come questa versione di ESP-Hosted/Arduino core lo esponga
// - vedi nota in wifi_mgr.h), quindi non c'era nessuna radio BT vera dietro
// l'icona, solo uno stato persistito senza effetto. Tolto per ora; se in
// futuro si scoprirà come controllare davvero il BT su questo hardware, si
// potrà rimettere con la stessa logica di prima (icona + toggle + campo
// persistito su SD).
#pragma once
#include <M5GFX.h>
#include <time.h>
#include <math.h>
#include "theme.h"
#include "config.h"
#include "wifi_mgr.h"
#include "radio_link.h"
#include "activity.h"

namespace StatusBar {

enum class Action { NONE, OPEN_SETTINGS, CYCLE_BRIGHTNESS };   // v2.31: + tasto luminosita'

// v2.31: luminosita' ciclica dal tasto "sole" della barra (richiesta dell'utente: a ogni
// pressione passa al livello successivo e resta memorizzata al riavvio). Stessi 5 passi della
// riga "Luminosita'" in Settaggi (20/40/60/80/100%, mai a zero: schermo nero); dopo il 100%
// si riparte dal 20%. Il .ino applica il valore (setBrightness) e lo salva su SD (BRIGHT).
// v2.37: livelli piu' distinti e minimo molto piu' basso (richiesta dell'utente: "poca
// differenza tra le selezioni, la minima puo' essere piu' bassa"): 3/10/25/55/100%. La
// percezione dell'occhio e' circa logaritmica, quindi passi crescenti sembrano uniformi.
// Usati anche dalla riga "Luminosita'" in Settaggi (stesso array, BRIGHT_STEPS).
static const uint8_t BRIGHT_STEPS[5] = {3, 26, 64, 140, 255};   // v2.38: primo livello ~1% (prima 3%)
inline uint8_t nextBrightness(uint8_t cur) {
  for (int i = 0; i < 5; i++) if (BRIGHT_STEPS[i] > cur + 1) return BRIGHT_STEPS[i];
  return BRIGHT_STEPS[0];
}
// v2.37: indice del livello attuale (0-4) - per i raggi del sole nella barra.
inline int brightnessLevel(uint8_t cur) {
  int lv = 0;
  for (int i = 0; i < 5; i++) if (cur + 1 >= BRIGHT_STEPS[i]) lv = i;
  return lv;
}

// Soglia di sanità per l'epoch NTP, stessa convenzione usata altrove nella
// OLR Suite (Cardputer: ntpApply() in OLR_Suite_v2.8.ino) - sotto questa
// soglia l'orologio non è ancora sincronizzato.
constexpr time_t NTP_SANE_EPOCH = 1700000000L;

inline void formatHms(time_t t, char *out, size_t outLen) {
  struct tm tmv;
  gmtime_r(&t, &tmv);
  snprintf(out, outLen, "%02d:%02d:%02d", tmv.tm_hour, tmv.tm_min, tmv.tm_sec);
}

// Disegna la barra (y=0, altezza Theme::TOPBAR_H, larghezza piena) e
// ritorna le zone cliccabili calcolate, cosi' onTouch() non deve
// ridisegnare per sapere dove sono i bottoni.
struct Layout {
  int xBright, xBatt, xAct, xWifi, xCat, xSettings, boxW_bright, boxW_batt, boxW_act, boxW_wifi, boxW_cat, boxW_settings;
};

// v1.90: sotto questa larghezza (schermo in verticale) la barra passa alla versione compatta.
inline bool isNarrow(int sw) { return sw < 1000; }

inline Layout computeLayout(int sw) {
  Layout L;
  L.boxW_settings = 150;
  L.boxW_cat      = 130;
  L.boxW_wifi     = 190;
  L.boxW_act      = 50;
  L.boxW_batt     = 112;   // v1.48: icona batteria + percentuale
  L.boxW_bright   = 56;    // v2.31: tasto luminosita' (sole), stessa misura anche in verticale
  if (isNarrow(sw)) {
    // v1.90: schermo in verticale (720 px): con le misure piene i cinque box
    // occupavano 664 px e finivano sopra l'orologio. Versione compatta:
    // solo icone (niente SSID, niente "(USB)/(WiFi)"), "Impost." abbreviato.
    L.boxW_settings = 110;
    L.boxW_cat      = 70;
    L.boxW_wifi     = 56;
    L.boxW_act      = 40;
    L.boxW_batt     = 100;
  }
  const int gap = 8;
  L.xSettings = sw - L.boxW_settings;
  L.xCat      = L.xSettings - gap - L.boxW_cat;
  L.xWifi     = L.xCat - gap - L.boxW_wifi;
  L.xAct      = L.xWifi - gap - L.boxW_act;
  L.xBatt     = L.xAct - gap - L.boxW_batt;
  L.xBright   = L.xBatt - gap - L.boxW_bright;
  return L;
}

// v2.31: activationCount = QSO validi dell'attivazione POTA/SOTA in corso (vedi
// LogPanel::activationCount()), -1 se non si sta attivando: al posto del nominativo.
inline void draw(M5Canvas &canvas, const OlrConfig &cfg, const RadioLink &radio, int activationCount = -1) {
  int sw = Theme::screenW();
  int H = Theme::TOPBAR_H;
  canvas.fillRect(0, 0, sw, H, Theme::COL_SIDEBAR_BG);
  canvas.drawFastHLine(0, H - 1, sw, Theme::COL_ACCENT_DIM);

  // --- Orologio: UTC sempre, locale secondo il fuso impostato in Settaggi ---
  canvas.setTextSize(Theme::TXT_BODY);
  time_t now = time(nullptr);
  char buf[24];
  int clockEnd = 20;   // v2.31: dove finisce l'orologio, per non scriverci sopra a destra
  if (now < NTP_SANE_EPOCH) {
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    const char *dash = isNarrow(sw) ? "UTC --:--:--" : T("UTC --:--:--  |  Locale --:--:--", "UTC --:--:--  |  Local --:--:--");
    canvas.drawString(dash, 20, H / 2 - 10);   // v1.90: "|" al posto del punto centrale (non ASCII, il font non lo ha)
    clockEnd = 20 + canvas.textWidth(dash);
  } else {
    formatHms(now, buf, sizeof(buf));
    canvas.setTextColor(Theme::COL_ACCENT2); // v1.79: ora UTC in accento arancio (stile "Smart Desk Display")
    String line = String("UTC ") + buf;
    canvas.drawString(line, 20, H / 2 - 10);
    clockEnd = 20 + canvas.textWidth(line);
    time_t localT = now + (time_t) cfg.utcOffsetMin * 60;
    formatHms(localT, buf, sizeof(buf));
    if (!isNarrow(sw)) {   // v1.90: in verticale non c'e' spazio anche per l'ora locale
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      String loc = String(T("|  Locale ", "|  Local ")) + buf;
      canvas.drawString(loc, 20 + 210, H / 2 - 10);
      clockEnd = 20 + 210 + canvas.textWidth(loc);
    }
  }

  Layout L = computeLayout(sw);

  // --- Nominativo, solo se c'e' spazio (schermo largo / orizzontale) ---
  // v2.31: durante un'attivazione POTA/SOTA al suo posto il contatore (es. "IT-1234  7/10",
  // arancio, verde da 10 in su). Si prova dal testo piu' lungo al piu' corto e si scrive solo
  // quello che sta tra la fine dell'orologio e il tasto luminosita' (niente sovrapposizioni).
  {
    canvas.setTextSize(Theme::TXT_SMALL);
    int right = L.xBright - 16;
    int avail = right - (clockEnd + 16);
    String cand[3];
    int nc = 0;
    uint32_t col = Theme::COL_TEXT_DIM;
    if (activationCount >= 0) {
      String cnt = String(activationCount) + "/10";
      col = activationCount >= 10 ? Theme::COL_OK : Theme::COL_ACCENT2;
      if (cfg.myPota.length()) cand[nc++] = cfg.myPota + "  " + cnt;
      cand[nc++] = "POTA " + cnt;
      cand[nc++] = cnt;
    } else if (sw >= 900) {
      cand[nc++] = cfg.callsign.length() ? cfg.callsign : String(T("(nominativo non impostato)", "(callsign not set)"));
    }
    for (int i = 0; i < nc; i++) {
      if (canvas.textWidth(cand[i]) <= avail) {
        canvas.setTextColor(col);
        canvas.drawRightString(cand[i], right, H / 2 - 6);
        break;
      }
    }
  }

  // --- v2.31: tasto luminosita' - un sole i cui raggi accesi indicano il livello attuale
  //     (8 raggi = 100%), tocco = livello successivo (vedi nextBrightness()). ---
  {
    static const int kLit[5] = {1, 2, 4, 6, 8};   // v2.37: raggi accesi per livello (1..5)
    int lit = kLit[brightnessLevel(cfg.brightness)];
    int cx = L.xBright + L.boxW_bright / 2, cy = H / 2;
    canvas.fillRoundRect(L.xBright + 2, cy - 20, L.boxW_bright - 4, 40, 8, Theme::COL_PANEL_BG);
    canvas.fillCircle(cx, cy, 6, Theme::COL_ACCENT2);
    for (int i = 0; i < 8; i++) {
      // raggio i-esimo, partendo da quello in alto e girando in senso orario
      float a = (float) i * 0.7853982f - 1.5707963f;
      float ca = cosf(a), sa = sinf(a);
      uint32_t rc = (i < lit) ? Theme::COL_ACCENT2 : Theme::COL_TEXT_DIM;
      canvas.drawLine(cx + (int) (ca * 10), cy + (int) (sa * 10), cx + (int) (ca * 15), cy + (int) (sa * 15), rc);
      canvas.drawLine(cx + (int) (ca * 10) + 1, cy + (int) (sa * 10), cx + (int) (ca * 15) + 1, cy + (int) (sa * 15), rc);
    }
  }

  // --- Batteria: icona + percentuale + stato carica (novita' v1.48,
  //     richiesta esplicita dell'utente: indicatore sempre visibile su
  //     tutte le schermate, "cosa importantissima"). Il Tab5 ha batteria
  //     integrata gestita da M5Unified (M5.Power) - niente hardware
  //     aggiuntivo. getBatteryLevel() ritorna -1 se il fuel gauge non e'
  //     leggibile (board/variante senza PMIC esposto): in quel caso si
  //     disegna l'icona vuota/grigia con "--%" invece di un dato inventato. ---
  {
    int battLevel = M5.Power.getBatteryLevel();           // 0-100, oppure -1 se sconosciuto
    bool charging = (M5.Power.isCharging() == m5::Power_Class::is_charging);
    bool known = (battLevel >= 0);
    if (!known) battLevel = 0;
    if (battLevel > 100) battLevel = 100;

    uint32_t battCol;
    if (charging)            battCol = Theme::COL_ACCENT;
    else if (!known)         battCol = Theme::COL_TEXT_DIM;
    else if (battLevel <= 15) battCol = Theme::COL_ERR;
    else if (battLevel <= 35) battCol = Theme::COL_WARN;
    else                       battCol = Theme::COL_OK;

    // Corpo batteria (icona vettoriale stile telefono, stesso spirito
    // delle freccette/barre WiFi qui sopra - niente icone RLE).
    int bodyW = 34, bodyH = 20;
    int bx0 = L.xBatt + 4;
    int by0 = H / 2 - bodyH / 2;
    canvas.drawRoundRect(bx0, by0, bodyW, bodyH, 3, battCol);
    canvas.fillRect(bx0 + bodyW, by0 + 5, 4, bodyH - 10, battCol);   // "polo" positivo
    int padding = 3;
    int innerW = bodyW - padding * 2;
    int fillW = known ? (innerW * battLevel) / 100 : 0;
    if (fillW > 0) {
      canvas.fillRoundRect(bx0 + padding, by0 + padding, fillW, bodyH - padding * 2, 2, battCol);
    }
    if (charging) {
      // Fulmine stilizzato (due triangoli a zig-zag), colore di sfondo per
      // restare leggibile sopra la barra di riempimento.
      int cx = bx0 + bodyW / 2, cy = H / 2;
      canvas.fillTriangle(cx + 3, by0 + 2, cx - 5, cy + 1, cx + 1, cy + 1, Theme::COL_SIDEBAR_BG);
      canvas.fillTriangle(cx - 3, by0 + bodyH - 2, cx + 5, cy - 1, cx - 1, cy - 1, Theme::COL_SIDEBAR_BG);
    }

    canvas.setTextColor(battCol);
    canvas.setTextSize(Theme::TXT_SMALL);
    String battTxt = known ? (String(battLevel) + "%") : String("--%");
    canvas.drawString(battTxt, bx0 + bodyW + 10, H / 2 - 8);
  }

  // --- Scambio dati: due freccette, accese se c'e' stato traffico di
  //     recente su CAT/Cluster/ESP-NOW (RadioLink::recentActivity() vive
  //     nella stessa unita' di compilazione di radioLink - v0.82/v0.83). ---
  bool active = radio.recentActivity() || netActivity::recent();
  uint32_t actCol = active ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM;
  int acx = L.xAct + L.boxW_act / 2, acy = H / 2;
  canvas.fillTriangle(acx - 10, acy - 2, acx, acy - 12, acx + 10, acy - 2, actCol);   // freccia su
  canvas.fillTriangle(acx - 10, acy + 2, acx, acy + 12, acx + 10, acy + 2, actCol);   // freccia giu'

  // --- WiFi: 4 barrette di segnale (stile telefono), più SSID/stato ---
  bool wifiOk = WifiMgr::isConnected();
  bool wifiBusy = WifiMgr::isBusy();
  uint32_t wifiCol = wifiOk ? Theme::COL_OK : (wifiBusy ? Theme::COL_WARN : Theme::COL_TEXT_DIM);
  int bx = L.xWifi + 6, by = H / 2 + 10;
  for (int i = 0; i < 4; i++) {
    int barH = 8 + i * 6;
    uint32_t c = wifiOk ? wifiCol : Theme::COL_TEXT_DIM;
    canvas.fillRect(bx + i * 10, by - barH, 7, barH, c);
  }
  canvas.setTextSize(Theme::TXT_SMALL);
  canvas.setTextColor(wifiCol);
  String wifiTxt = wifiOk ? WifiMgr::currentSsid() : String(wifiBusy ? T("ricerca...", "searching...") : T("non connesso", "offline"));
  if (wifiTxt.length() > 10) wifiTxt = wifiTxt.substring(0, 9) + "..";   // v1.90: 10 caratteri al nuovo font (box da 190 px)
  if (!isNarrow(sw)) canvas.drawString(wifiTxt, bx + 46, H / 2 - 8);

  // --- CAT: pallino verde/rosso/grigio + scritta "CAT" (novità v1.17,
  //     richiesta dall'utente) - indicatore unico per la radio CAT attiva
  //     (IC-705 o QMX/RedCorner, quale sia), indipendente dal trasporto
  //     USB/WiFi: il modulo non lo sa e non gli interessa, parla solo con
  //     l'interfaccia comune RadioLink (isConnected()/lastErrorCode()). ---
  bool catOk = radio.isConnected();
  bool catErr = !catOk && radio.lastErrorCode() != 0;
  uint32_t catCol = catOk ? Theme::COL_OK : (catErr ? Theme::COL_ERR : Theme::COL_TEXT_DIM);
  int catR = 9;
  int catcx = L.xCat + catR + 6, catcy = H / 2;
  canvas.fillCircle(catcx, catcy, catR, catCol);
  canvas.setTextColor(catCol);
  canvas.setTextSize(Theme::TXT_SMALL);
  String catTxt = "CAT";
  if (catOk && !isNarrow(sw)) catTxt += String(" (") + radio.transportName() + ")";
  canvas.drawString(catTxt, catcx + catR + 8, H / 2 - 8);

  // --- Scorciatoia Settaggi ---
  canvas.fillRoundRect(L.xSettings + 10, H / 2 - 18, L.boxW_settings - 20, 36, 8, Theme::COL_PANEL_BG);
  canvas.setTextColor(Theme::COL_ACCENT);
  canvas.setTextSize(Theme::TXT_SMALL);
  canvas.drawCenterString(isNarrow(sw) ? T("Impost.", "Setup") : T("Impostazioni", "Settings"), L.xSettings + L.boxW_settings / 2, H / 2 - 8);   // v1.90: abbreviato in verticale
}

// x/y in coordinate SCHERMO (la barra occupa l'intera larghezza, non solo
// l'area a destra della sidebar) - va chiamata PRIMA di qualunque altro
// hit-test del tocco, perche' sta sopra a tutto il resto (sidebar e pannelli
// partono tutti da y = Theme::TOPBAR_H in giu', dalla v0.83).
inline Action onTouch(int x, int y, OlrConfig &cfg) {
  (void) cfg; // non più usato qui da quando il toggle BT è stato tolto (v1.17); tenuto per compatibilità di firma
  if (y < 0 || y >= Theme::TOPBAR_H) return Action::NONE;
  int sw = Theme::screenW();
  Layout L = computeLayout(sw);
  if (x >= L.xSettings) return Action::OPEN_SETTINGS;
  if (x >= L.xWifi) return Action::OPEN_SETTINGS;   // tocco sul WiFi -> stessa scorciatoia (Settaggi)
  if (x >= L.xBright && x < L.xBright + L.boxW_bright) return Action::CYCLE_BRIGHTNESS;   // v2.31
  return Action::NONE;
}

} // namespace StatusBar
