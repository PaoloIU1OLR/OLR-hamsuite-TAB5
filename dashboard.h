// dashboard.h - home screen: sidebar moduli (sempre visibile, ma dalla v1.99
// comprimibile) + area con widget affiancati quando non e' selezionato nessun
// pannello. Dal 20/11/2026 la sidebar supporta anche l'evidenziazione di DUE
// pannelli attivi insieme (modalita' doppio pannello, es. Log + Cluster
// affiancati), e in fondo ha due pulsanti: Ruota schermo e Doppio pannello on/off.
//
// Novità v0.83: la barra di stato (status_bar.h) e' ora IN ALTO (prima
// era in fondo, nonostante il nome storico "TOPBAR_H" in theme.h), quindi
// sidebar/footer/widget partono tutti da y = Theme::TOPBAR_H in giu'
// invece che da y = 0. Orologio UTC e WiFi sono stati tolti dai widget
// della home: li mostra ora la barra in alto, su ogni schermata, non solo
// qui.
//
// v1.99: su richiesta esplicita dell'utente, la sidebar puo' ridursi a una
// striscia "a icona" (collapsed_, maniglia in alto "<< Chiudi"/">>"): niente
// piu' larghezza fissa Theme::SIDEBAR_W ovunque nel progetto, ora si passa
// sempre da width() (qui) cosi' .ino e questo file restano d'accordo su
// quanto spazio la sidebar occupa davvero in un dato momento. Da compressa,
// ogni voce mostra solo le prime lettere dell'etichetta (shortLabel()) invece
// del testo intero - niente icone vere disegnate (nessuna libreria icone nel
// progetto, stesso vincolo "solo testo" di sempre, vedi theme.h).
#pragma once
#include <M5GFX.h>
#include <ctype.h>   // v1.99: toupper() per shortLabel()
#include "theme.h"

// v2.24: un riquadro della Home (6 in tutto). Il contenuto lo prepara il .ino (updateHomeInfo()),
// qui solo disegno e tocco. target = pannello da aprire toccandolo (indice in panels[]),
// -1 = non toccabile, -2 = azione speciale gestita dal .ino (es. aggiorna propagazione).
struct HomeTile {
  static constexpr int MAXL = 6;
  String title;
  String big;                      // riga grande (frequenza, ora, "7 / 10 QSO"...), vuota = nessuna
  uint32_t bigCol = 0xE8EEF2;
  float bar = -1;                  // 0..1 = barra di avanzamento sotto la riga grande, <0 = nessuna
  uint32_t barCol = 0x4FE080;
  String lines[MAXL];
  uint32_t lineCol[MAXL] = {};
  int n = 0;
  int target = -1;
  void add(const String &s, uint32_t c = 0x7E8A93) { if (n < MAXL) { lines[n] = s; lineCol[n] = c; n++; } }
};

struct SidebarItem {
  const char *label;
  int panelIndex;
  const char *labelEn = nullptr;   // v2.20: etichetta inglese (nullptr = uguale all'italiana)
  const char *text() const { return (I18n::en() && labelEn) ? labelEn : label; }
};

class Dashboard {
public:
  // v1.99: larghezza "vera" della sidebar in questo momento (espansa o
  // compressa) - unico punto da cui .ino deve leggerla, al posto del vecchio
  // Theme::SIDEBAR_W usato direttamente ovunque.
  int width() const { return collapsed_ ? Theme::SIDEBAR_W_COLLAPSED : Theme::SIDEBAR_W; }
  bool collapsed() const { return collapsed_; }
  void toggleCollapsed() { collapsed_ = !collapsed_; }
  // v2.04: per ripristinare lo stato salvato in OlrConfig all'avvio (setup()
  // nel .ino), senza passare da toggleCollapsed() (che inverte soltanto).
  void setCollapsed(bool c) { collapsed_ = c; }

  // selA/selB: indici (in sidebarItems, non in panels[]) dei pannelli
  // attivi nello slot A e nello slot B. -1 se lo slot e' vuoto. Se
  // selA==selB==-1 siamo sulla home.
  void draw(M5Canvas &canvas, const SidebarItem *items, int count, int selA, int selB,
             uint8_t rotationMode = 0) {
    int sw = Theme::screenW();
    int sh = Theme::screenH();
    int top = Theme::TOPBAR_H;   // v0.83: la barra di stato ora sta sopra a tutto questo
    int sbw = width();
    canvas.fillScreen(Theme::COL_BG);

    // --- Sidebar ---
    canvas.fillRect(0, top, sbw, sh - top, Theme::COL_SIDEBAR_BG);

    // --- Maniglia apri/chiudi (v1.99) ---
    canvas.fillRect(0, top, sbw, kToggleH, Theme::COL_PANEL2);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    if (collapsed_) {
      int tw = canvas.textWidth(">>");
      canvas.drawString(">>", (sbw - tw) / 2, top + 10);
    } else {
      canvas.drawString(T("<< Chiudi menu", "<< Close menu"), 14, top + 10);
    }

    int step = rowStep(count, sh);   // v1.06: passo dinamico, non piu' fisso a 64 -
                                      // con 8 voci si comportava gia' esattamente come
                                      // prima (passo=64); con la 9a (Spettro IC-705)
                                      // un passo fisso avrebbe sovrapposto l'ultima
                                      // voce ai pulsanti in fondo (vedi rowStep()/
                                      // hitTestSidebar(), che deve restare in accordo)
    int y = top + kToggleH + 18;
    for (int i = 0; i < count; i++) {
      bool isA = (i == selA);
      bool isB = (i == selB);
      int rowH = (step - 8 < 56) ? step - 8 : 56;
      if (isA || isB) {
        canvas.fillRect(0, y - 8, sbw, rowH,
                         isA ? Theme::COL_ACCENT_DIM : 0x2A2A1E);
      }
      canvas.setTextColor((isA || isB) ? Theme::COL_ACCENT : Theme::COL_TEXT);
      canvas.setTextSize(Theme::TXT_SIDEBAR);   // v1.99: ingrandito (prima TXT_BODY) - c'e'
                                                  // piu' spazio con le etichette accorciate
      if (collapsed_) {
        String abbr = shortLabel(items[i].text());
        int tw = canvas.textWidth(abbr);
        canvas.drawString(abbr, (sbw - tw) / 2, y);
      } else {
        // 02/12/2026: controllo generale sovrapposizioni - con la sidebar
        // espansa (220px) un'etichetta come "Cluster/POTA" a TXT_SIDEBAR
        // arriva quasi al bordo destro e finiva sopra al badge "A"/"B" del
        // doppio pannello (disegnato a sbw-30). drawFit lascia spazio per il
        // badge solo quando serve davvero (isA/isB), troncando con ".." se
        // l'etichetta e' troppo lunga anche cosi'.
        int labelMaxW = (isA || isB) ? (sbw - 24 - 34) : (sbw - 24 - 8);
        Theme::drawFit(canvas, items[i].text(), 24, y, labelMaxW);
        if (isA) canvas.drawString("A", sbw - 30, y);
        if (isB) canvas.drawString("B", sbw - 30, y);
      }
      y += step;
    }

    // --- Pulsanti in fondo alla sidebar ---
    int footerTop = footerY(sh);
    canvas.fillRect(0, footerTop, sbw, 56, Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    const char *rotLabels[3] = {T("Auto (sensore)", "Auto (sensor)"), T("Bloccata: Orizz.", "Locked: Land."), T("Bloccata: Vert.", "Locked: Portr.")};
    if (collapsed_) {
      canvas.drawString("ROT", 14, footerTop + 20);
    } else {
      canvas.drawString(T("Rotazione:", "Rotation:"), 16, footerTop + 6);
      canvas.setTextColor(Theme::COL_TEXT);
      canvas.drawString(rotLabels[rotationMode % 3], 16, footerTop + 30);
    }

    canvas.fillRect(0, footerTop + 60, sbw, 56,
                     splitMode_ ? Theme::COL_ACCENT_DIM : Theme::COL_PANEL_BG);
    canvas.setTextColor(splitMode_ ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
    if (collapsed_) {
      canvas.drawString(splitMode_ ? "2:ON" : "2:OFF", 10, footerTop + 60 + 18);
    } else {
      canvas.drawString(splitMode_ ? T("Doppio: ON", "Split: ON") : T("Doppio: OFF", "Split: OFF"), 16, footerTop + 60 + 18);
    }

    // --- Widget di stato (dashboard vera e propria, quando home) ---
    // Orologio UTC/locale e WiFi non sono piu' qui dalla v0.83: li mostra
    // la barra di stato in alto, su ogni schermata (status_bar.h).
    // v1.90: i due widget non sono piu' segnaposto "(da portare)" - il
    // contenuto lo prepara il .ino (homeSat_/homeSpots_, vedi setHomeInfo()),
    // che ha accesso a satcore:: e alla lista spot del Cluster; qui solo disegno.
    // v2.24: Home a riquadri toccabili (5: 3+2 in orizzontale; in verticale 2 colonne o 1).
    if (selA < 0 && selB < 0) {
      const int G = 14;
      int ax = sbw + G, ay = top + G, aw = sw - sbw - 2 * G, ah = sh - top - 2 * G;
      // 3 colonne in orizzontale; in verticale 2 colonne se c'e' spazio (sidebar ridotta),
      // altrimenti una colonna sola da 6 riquadri (richiesta utente: impaginazione verticale).
      int cols = (aw >= 760) ? 3 : (aw >= 560 ? 2 : 1);
      int n = tileCount_ > 0 ? tileCount_ : 1;
      int rows = (n + cols - 1) / cols;
      int th = (ah - (rows - 1) * G) / rows;
      for (int i = 0; i < n; i++) {
        int c = i % cols, r = i / cols;
        int inRow = (n - r * cols) < cols ? (n - r * cols) : cols;   // l'ultima fila incompleta si allarga
        int tw = (aw - (inRow - 1) * G) / inRow;
        tileX_[i] = ax + c * (tw + G); tileY_[i] = ay + r * (th + G); tileW_[i] = tw; tileH_ = th;
        drawTile(canvas, tiles_[i], tileX_[i], tileY_[i], tw, th);
      }
      homeLaidOut_ = true;
    } else {
      homeLaidOut_ = false;
    }
  }

  static constexpr int HOME_TILES = 6;
  void setHomeTiles(const HomeTile *t, int n) {
    tileCount_ = n < HOME_TILES ? n : HOME_TILES;
    for (int i = 0; i < HOME_TILES; i++) tiles_[i] = (i < tileCount_) ? t[i] : HomeTile();
  }
  // Indice del riquadro toccato (coordinate schermo), -1 se nessuno.
  int hitTestHome(int x, int y) const {
    if (!homeLaidOut_) return -1;
    for (int i = 0; i < tileCount_; i++)
      if (x >= tileX_[i] && x < tileX_[i] + tileW_[i] && y >= tileY_[i] && y < tileY_[i] + tileH_) return i;
    return -1;
  }
  int tileTarget(int i) const { return (i >= 0 && i < HOME_TILES) ? tiles_[i].target : -1; }

  void setSplitMode(bool on) { splitMode_ = on; }
  bool splitMode() const { return splitMode_; }

  // v1.99: tocco sulla maniglia apri/chiudi in alto alla sidebar (striscia
  // alta kToggleH, su tutta la larghezza attuale di width()) - va controllato
  // PRIMA di hitTestSidebar() dal chiamante, altrimenti ci finirebbe dentro
  // come se fosse la voce 0.
  bool hitTestToggle(int x, int y) {
    if (x >= width()) return false;
    if (y < Theme::TOPBAR_H || y >= Theme::TOPBAR_H + kToggleH) return false;
    return true;
  }

  // Ritorna l'indice della voce sidebar toccata, o -1 se il tocco non e'
  // sulla sidebar (quindi va passato al pannello attivo o ai pulsanti).
  int hitTestSidebar(int x, int y, int count) {
    if (x >= width()) return -1;
    if (y < Theme::TOPBAR_H + kToggleH) return -1;   // sotto maniglia+barra di stato, non sopra
    if (y >= footerY(Theme::screenH())) return -1;
    int row = (y - Theme::TOPBAR_H - kToggleH - 10) / rowStep(count, Theme::screenH());
    if (row < 0 || row >= count) return -1;
    return row;
  }

  // 0 = pulsante "Ruota schermo", 1 = pulsante "Doppio pannello", -1 = no hit
  int hitTestFooter(int x, int y) {
    if (x >= width()) return -1;
    int top = footerY(Theme::screenH());
    if (y < top) return -1;
    if (y < top + 56) return 0;
    if (y < top + 116) return 1;
    return -1;
  }

private:
  bool splitMode_ = false;
  bool collapsed_ = false;   // v1.99
  HomeTile tiles_[6];
  int tileX_[6] = {}, tileY_[6] = {}, tileW_[6] = {}, tileH_ = 0, tileCount_ = 0;
  bool homeLaidOut_ = false;

  void drawTile(M5Canvas &canvas, const HomeTile &t, int x, int y, int w, int h) {
    canvas.fillRoundRect(x, y, w, h, 12, Theme::COL_PANEL_BG);
    canvas.drawRoundRect(x, y, w, h, 12, t.target != -1 ? Theme::COL_BORDER : Theme::COL_PANEL_BG);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_ACCENT2);
    Theme::drawFit(canvas, t.title, x + 16, y + 12, w - 50);
    if (t.target != -1) {   // segno ">" = riquadro toccabile
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString(">", x + w - 24, y + 12);
    }
    int cy = y + (h < 230 ? 34 : 40);
    if (t.big.length()) {
      float sz = (h < 230) ? Theme::TXT_FIELD : Theme::TXT_HUGE;   // riquadri bassi (verticale a 1 colonna): testo grande ridotto
      canvas.setTextSize(sz);
      while (canvas.textWidth(t.big) > w - 32 && sz > 1.0f) { sz -= 0.2f; canvas.setTextSize(sz); }
      canvas.setTextColor(t.bigCol);
      canvas.drawString(t.big, x + 16, cy);
      cy += canvas.fontHeight() + 8;
    }
    if (t.bar >= 0) {
      float b = t.bar > 1 ? 1 : t.bar;
      canvas.fillRoundRect(x + 16, cy, w - 32, 12, 6, Theme::COL_PANEL2);
      if (b > 0) canvas.fillRoundRect(x + 16, cy, (int) ((w - 32) * b), 12, 6, t.barCol);
      cy += 22;
    }
    canvas.setTextSize(Theme::TXT_SMALL);
    int lh = canvas.fontHeight() + 6;
    for (int i = 0; i < t.n; i++) {
      if (cy + lh > y + h - 6) break;
      canvas.setTextColor(t.lineCol[i]);
      Theme::drawFit(canvas, t.lines[i], x + 16, cy, w - 32);
      cy += lh;
    }
  }

  static constexpr int kToggleH = 40;   // v1.99: altezza della maniglia apri/chiudi

  // Dalla v0.83 la barra di stato e' in alto, non più in fondo: qui sotto
  // non c'e' più nulla da cui stare lontani, quindi il footer della
  // sidebar arriva fino quasi al bordo inferiore vero dello schermo.
  int footerY(int sh) { return sh - 130; }

  // Passo verticale di ogni voce della sidebar (v1.06): 64px come sempre
  // finche' le voci ci stanno, si restringe solo se servono di piu' - cosi'
  // draw() e hitTestSidebar() restano sempre d'accordo su dove cade ogni riga.
  // v1.99: parte da kToggleH invece che da un margine fisso di 20, per via
  // della nuova maniglia apri/chiudi in cima alla sidebar.
  int rowStep(int count, int sh) {
    int avail = footerY(sh) - (Theme::TOPBAR_H + kToggleH + 10);
    int step = (count > 0) ? avail / count : 64;
    if (step > 64) step = 64;
    if (step < 40) step = 40;   // non scendere sotto una misura ancora toccabile col dito
    return step;
  }

  // v1.99: abbreviazione automatica di un'etichetta per la sidebar compressa -
  // prime lettere fino al primo spazio/slash o a 3 caratteri, maiuscole. Niente
  // icone vere disegnate (il progetto non ha una libreria di icone, solo testo).
  static String shortLabel(const char *label) {
    String s;
    for (int i = 0; label[i] && s.length() < 3; i++) {
      char c = label[i];
      if (c == ' ' || c == '/') break;
      s += (char) toupper(c);
    }
    if (s.length() == 0) s = "?";
    return s;
  }


};
