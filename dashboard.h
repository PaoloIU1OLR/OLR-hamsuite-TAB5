// dashboard.h - home screen: sidebar moduli (sempre visibile) + area con
// widget affiancati quando non e' selezionato nessun pannello. Dal
// 20/11/2026 la sidebar supporta anche l'evidenziazione di DUE pannelli
// attivi insieme (modalita' doppio pannello, es. Log + Cluster affiancati),
// e in fondo ha due pulsanti: Ruota schermo e Doppio pannello on/off.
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
    canvas.fillScreen(Theme::COL_BG);

    // --- Sidebar ---
    canvas.fillRect(0, 0, Theme::SIDEBAR_W, sh - Theme::TOPBAR_H, Theme::COL_SIDEBAR_BG);
    int y = 20;
    for (int i = 0; i < count; i++) {
      bool isA = (i == selA);
      bool isB = (i == selB);
      if (isA || isB) {
        canvas.fillRect(0, y - 8, Theme::SIDEBAR_W, 56,
                         isA ? Theme::COL_ACCENT_DIM : 0x2A2A1E);
      }
      canvas.setTextColor((isA || isB) ? Theme::COL_ACCENT : Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(items[i].label, 24, y);
      if (isA) canvas.drawString("A", Theme::SIDEBAR_W - 30, y);
      if (isB) canvas.drawString("B", Theme::SIDEBAR_W - 30, y);
      y += 64;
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
    if (selA < 0 && selB < 0) {
      int colW = (sw - Theme::SIDEBAR_W - 60) / 3;
      drawWidget(canvas, Theme::SIDEBAR_W + 20, 20, colW, 140, "Orologio UTC", "--:--:--");
      drawWidget(canvas, Theme::SIDEBAR_W + 30 + colW, 20, colW, 140, "WiFi", "non connesso");
      drawWidget(canvas, Theme::SIDEBAR_W + 40 + 2 * colW, 20, colW, 140, "Prossimo satellite", "(da portare)");
      drawWidget(canvas, Theme::SIDEBAR_W + 20, 180, sw - Theme::SIDEBAR_W - 40, 140,
                 "Ultimi spot Cluster/POTA", "(da portare)");
    }
  }

  void setSplitMode(bool on) { splitMode_ = on; }
  bool splitMode() const { return splitMode_; }

  // Ritorna l'indice della voce sidebar toccata, o -1 se il tocco non e'
  // sulla sidebar (quindi va passato al pannello attivo o ai pulsanti).
  int hitTestSidebar(int x, int y, int count) {
    if (x >= Theme::SIDEBAR_W) return -1;
    if (y >= footerY(Theme::screenH())) return -1;
    int row = (y - 12) / 64;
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

  int footerY(int sh) { return sh - Theme::TOPBAR_H - 130; }

  void drawWidget(M5Canvas &canvas, int x, int y, int w, int h, const char *title, const char *value) {
    canvas.fillRoundRect(x, y, w, h, 12, Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(title, x + 20, y + 16);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString(value, x + 20, y + 56);
  }
};
