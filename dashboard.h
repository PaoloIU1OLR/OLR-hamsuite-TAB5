// dashboard.h - home screen: sidebar moduli (sempre visibile) + area con
// widget affiancati quando non e' selezionato nessun pannello. Dal
// 20/11/2026 la sidebar supporta anche l'evidenziazione di DUE pannelli
// attivi insieme (modalita' doppio pannello, es. Log + Cluster affiancati),
// e in fondo ha due pulsanti: Ruota schermo e Doppio pannello on/off.
//
// Novità v0.83: la barra di stato (status_bar.h) e' ora IN ALTO (prima
// era in fondo, nonostante il nome storico "TOPBAR_H" in theme.h), quindi
// sidebar/footer/widget partono tutti da y = Theme::TOPBAR_H in giu'
// invece che da y = 0. Orologio UTC e WiFi sono stati tolti dai widget
// della home: li mostra ora la barra in alto, su ogni schermata, non solo
// qui.
#pragma once
#include <M5GFX.h>
#include "theme.h"

struct SidebarItem {
  const char *label;
  int panelIndex;
};

class Dashboard {
public:
  // selA/selB: indici (in sidebarItems, non in panels[]) dei pannelli
  // attivi nello slot A e nello slot B. -1 se lo slot e' vuoto. Se
  // selA==selB==-1 siamo sulla home.
  void draw(M5Canvas &canvas, const SidebarItem *items, int count, int selA, int selB,
             uint8_t rotationMode = 0) {
    int sw = Theme::screenW();
    int sh = Theme::screenH();
    int top = Theme::TOPBAR_H;   // v0.83: la barra di stato ora sta sopra a tutto questo
    canvas.fillScreen(Theme::COL_BG);

    // --- Sidebar ---
    canvas.fillRect(0, top, Theme::SIDEBAR_W, sh - top, Theme::COL_SIDEBAR_BG);
    int step = rowStep(count, sh);   // v1.06: passo dinamico, non piu' fisso a 64 -
                                      // con 8 voci si comportava gia' esattamente come
                                      // prima (passo=64); con la 9a (Spettro IC-705)
                                      // un passo fisso avrebbe sovrapposto l'ultima
                                      // voce ai pulsanti in fondo (vedi rowStep()/
                                      // hitTestSidebar(), che deve restare in accordo)
    int y = top + 20;
    for (int i = 0; i < count; i++) {
      bool isA = (i == selA);
      bool isB = (i == selB);
      int rowH = (step - 8 < 56) ? step - 8 : 56;
      if (isA || isB) {
        canvas.fillRect(0, y - 8, Theme::SIDEBAR_W, rowH,
                         isA ? Theme::COL_ACCENT_DIM : 0x2A2A1E);
      }
      canvas.setTextColor((isA || isB) ? Theme::COL_ACCENT : Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(items[i].label, 24, y);
      if (isA) canvas.drawString("A", Theme::SIDEBAR_W - 30, y);
      if (isB) canvas.drawString("B", Theme::SIDEBAR_W - 30, y);
      y += step;
    }

    // --- Pulsanti in fondo alla sidebar ---
    int footerTop = footerY(sh);
    canvas.fillRect(0, footerTop, Theme::SIDEBAR_W, 56, Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    const char *rotLabels[3] = {"Auto (sensore)", "Bloccata: Orizz.", "Bloccata: Vert."};
    canvas.drawString("Rotazione:", 16, footerTop + 6);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString(rotLabels[rotationMode % 3], 16, footerTop + 30);

    canvas.fillRect(0, footerTop + 60, Theme::SIDEBAR_W, 56,
                     splitMode_ ? Theme::COL_ACCENT_DIM : Theme::COL_PANEL_BG);
    canvas.setTextColor(splitMode_ ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
    canvas.drawString(splitMode_ ? "Doppio: ON" : "Doppio: OFF", 16, footerTop + 60 + 18);

    // --- Widget di stato (dashboard vera e propria, quando home) ---
    // Orologio UTC/locale e WiFi non sono piu' qui dalla v0.83: li mostra
    // la barra di stato in alto, su ogni schermata (status_bar.h).
    // v1.90: i due widget non sono piu' segnaposto "(da portare)" - il
    // contenuto lo prepara il .ino (homeSat_/homeSpots_, vedi setHomeInfo()),
    // che ha accesso a satcore:: e alla lista spot del Cluster; qui solo disegno.
    if (selA < 0 && selB < 0) {
      int areaW = sw - Theme::SIDEBAR_W - 40;
      bool stacked = areaW < 760;   // schermo in verticale: uno sotto l'altro
      int colW = stacked ? areaW : (areaW - 10) / 2;
      int x1 = Theme::SIDEBAR_W + 20, y1 = top + 20;
      int x2 = stacked ? x1 : x1 + colW + 10, y2 = stacked ? y1 + 250 : y1;
      drawWidget(canvas, x1, y1, colW, 230, "Prossimo satellite", homeSat_, homeSatCount_);
      drawWidget(canvas, x2, y2, colW, 230, "Ultimi spot Cluster/POTA", homeSpots_, homeSpotCount_);
    }
  }

  // v1.90: righe dei due widget della home (max HOME_LINES ciascuno).
  static constexpr int HOME_LINES = 6;
  void setHomeInfo(const String *sat, int satCount, const String *spots, int spotCount) {
    homeSatCount_ = satCount < HOME_LINES ? satCount : HOME_LINES;
    homeSpotCount_ = spotCount < HOME_LINES ? spotCount : HOME_LINES;
    for (int i = 0; i < homeSatCount_; i++) homeSat_[i] = sat[i];
    for (int i = 0; i < homeSpotCount_; i++) homeSpots_[i] = spots[i];
  }

  void setSplitMode(bool on) { splitMode_ = on; }
  bool splitMode() const { return splitMode_; }

  // Ritorna l'indice della voce sidebar toccata, o -1 se il tocco non e'
  // sulla sidebar (quindi va passato al pannello attivo o ai pulsanti).
  int hitTestSidebar(int x, int y, int count) {
    if (x >= Theme::SIDEBAR_W) return -1;
    if (y < Theme::TOPBAR_H) return -1;   // sotto la barra di stato, non sopra (v0.83)
    if (y >= footerY(Theme::screenH())) return -1;
    int row = (y - Theme::TOPBAR_H - 12) / rowStep(count, Theme::screenH());
    if (row < 0 || row >= count) return -1;
    return row;
  }

  // 0 = pulsante "Ruota schermo", 1 = pulsante "Doppio pannello", -1 = no hit
  int hitTestFooter(int x, int y) {
    if (x >= Theme::SIDEBAR_W) return -1;
    int top = footerY(Theme::screenH());
    if (y < top) return -1;
    if (y < top + 56) return 0;
    if (y < top + 116) return 1;
    return -1;
  }

private:
  bool splitMode_ = false;
  String homeSat_[HOME_LINES], homeSpots_[HOME_LINES];
  int homeSatCount_ = 0, homeSpotCount_ = 0;

  // Dalla v0.83 la barra di stato e' in alto, non più in fondo: qui sotto
  // non c'e' più nulla da cui stare lontani, quindi il footer della
  // sidebar arriva fino quasi al bordo inferiore vero dello schermo.
  int footerY(int sh) { return sh - 130; }

  // Passo verticale di ogni voce della sidebar (v1.06): 64px come sempre
  // finche' le voci ci stanno (fino a 8, cioe' lo spazio disponibile reale
  // sul Tab5 a 1280x720 orizzontale - confermato dal comportamento gia'
  // verificato visivamente prima di questa modifica), si restringe solo se
  // servono di piu' (qui: la 9a voce "Spettro IC-705") - cosi' draw() e
  // hitTestSidebar() restano sempre d'accordo su dove cade ogni riga.
  int rowStep(int count, int sh) {
    int avail = footerY(sh) - (Theme::TOPBAR_H + 20);
    int step = (count > 0) ? avail / count : 64;
    if (step > 64) step = 64;
    if (step < 40) step = 40;   // non scendere sotto una misura ancora toccabile col dito
    return step;
  }

  void drawWidget(M5Canvas &canvas, int x, int y, int w, int h, const char *title, const String *lines, int n) {
    canvas.fillRoundRect(x, y, w, h, 12, Theme::COL_PANEL_BG);
    canvas.drawRoundRect(x, y, w, h, 12, Theme::COL_BORDER);
    canvas.setTextColor(Theme::COL_ACCENT2);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(title, x + 20, y + 16);
    if (n <= 0) {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString("(nessun dato)", x + 20, y + 52);
      return;
    }
    // prima riga in evidenza, le altre normali
    for (int i = 0; i < n; i++) {
      canvas.setTextColor(i == 0 ? Theme::COL_TEXT : Theme::COL_TEXT_DIM);
      canvas.setTextSize(i == 0 ? Theme::TXT_BODY : Theme::TXT_SMALL);
      Theme::drawFit(canvas, lines[i], x + 20, y + 52 + (i == 0 ? 0 : 14 + i * 26), w - 40);
    }
  }
};
