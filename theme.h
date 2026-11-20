// theme.h - palette, layout e costanti comuni per la UI touch 1280x720 del Tab5
// Stesso spirito grafico della OLR Suite su Cardputer (testo, niente icone RLE),
// ma pensato per un touchscreen grande: pannelli affiancati invece di un solo
// schermo alla volta.
#pragma once
#include <M5Unified.h>

namespace Theme {
  // Risoluzione nativa Tab5 (MIPI-DSI 5", lato lungo) - usata solo come
  // riferimento/default. A runtime la UI usa sempre screenW()/screenH()
  // qui sotto, cosi' la rotazione schermo (0/90/180/270) cambia davvero
  // il layout invece di lasciare un'area vuota o tagliata.
  constexpr int SCREEN_W = 1280;
  constexpr int SCREEN_H = 720;

  // Dimensioni correnti del display, dopo l'eventuale M5.Display.setRotation().
  inline int32_t screenW() { return M5.Display.width(); }
  inline int32_t screenH() { return M5.Display.height(); }

  // Barra laterale moduli (sempre visibile, tap per cambiare pannello attivo)
  constexpr int SIDEBAR_W = 220;

  // Barra di stato IN ALTO (vedi status_bar.h): ora locale + UTC, scambio
  // dati, WiFi, Bluetooth, scorciatoia Settaggi - sempre visibile, comune
  // a tutti i pannelli. Prima della v0.83 questo spazio era riservato ma
  // disegnato in fondo allo schermo (drawTopBar() nel .ino, nome storico
  // non più corretto dopo lo spostamento).
  constexpr int TOPBAR_H = 56;

  // Colori (stile scuro, alto contrasto, leggibile anche con sole diretto in POTA)
  constexpr uint32_t COL_BG         = 0x101418; // sfondo generale
  constexpr uint32_t COL_SIDEBAR_BG = 0x181D22;
  constexpr uint32_t COL_PANEL_BG   = 0x14191E;
  constexpr uint32_t COL_ACCENT     = 0x3FB6FF; // azzurro OLR (coerente coi nominativi DX in CW Assist)
  constexpr uint32_t COL_ACCENT_DIM = 0x1E4A66;
  constexpr uint32_t COL_TEXT       = 0xE8EEF2;
  constexpr uint32_t COL_TEXT_DIM   = 0x7E8A93;
  constexpr uint32_t COL_WARN       = 0xFFB020;
  constexpr uint32_t COL_ERR        = 0xFF4F4F;
  constexpr uint32_t COL_OK         = 0x4FE080;
  constexpr uint32_t COL_RST        = 0x4FE080; // evidenziazione RST (come CW Assist su Cardputer)

  // Dimensioni testo (M5GFX setTextSize equivalenti su schermo 1280x720)
  constexpr float TXT_TITLE = 1.6f;
  constexpr float TXT_BODY  = 1.2f;
  constexpr float TXT_SMALL = 0.9f;

  // Target tocco minimo (dita, non stilo): almeno 64px lato
  constexpr int TOUCH_MIN = 64;
}
