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
// del testo intero.
//
// v2.25 (richiesta utente, 04/12/2026): Home "tipo app del cellulare" - un riquadro uguale
// per ogni funzione, con icona colorata (icons.h), nome e stato dal vivo; sulla Home la barra
// laterale NON c'e' (width() = 0). Dentro le funzioni la barra e' sempre a sole icone colorate
// (SIDEBAR_ICON_W): in cima l'icona Home, poi le funzioni, in fondo Rotazione e Doppio pannello.
// La maniglia apri/chiudi della v1.99 non esiste piu' (config.sidebarCollapsed resta nel file
// ma non viene piu' usato).
#pragma once
#include "key_nav.h"   // v2.28
#include <M5GFX.h>
#include "theme.h"
#include "icons.h"   // v2.25

// v2.24/v2.25: un riquadro della Home. Il contenuto lo prepara il .ino (updateHomeInfo()),
// qui solo disegno e tocco. target = pannello da aprire toccandolo (indice in panels[]).
struct HomeTile {
  static constexpr int MAXL = 6;
  String title;
  uint8_t icon = Icons::HOME;      // v2.25
  uint32_t color = Icons::C_HOME;  // v2.25: colore della funzione
  String big;                      // riga grande (frequenza, "7 / 10 QSO"...), vuota = nessuna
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
  uint8_t icon;                    // v2.25: Icons::Id
  uint32_t color;                  // v2.25: colore della funzione
  const char *labelEn = nullptr;   // v2.20: etichetta inglese (nullptr = uguale all'italiana)
  const char *text() const { return (I18n::en() && labelEn) ? labelEn : label; }
};

class Dashboard {
public:
  static constexpr int SIDEBAR_ICON_W = 80;   // v2.25: barra a sole icone (prima 220/64 px)

  // Larghezza della barra laterale in questo momento: 0 sulla Home (v2.25), altrimenti la
  // striscia di icone. Unico punto da cui il .ino la legge.
  int width() const { return home_ ? 0 : SIDEBAR_ICON_W; }
  void setHome(bool h) { home_ = h; }
  bool isHome() const { return home_; }
  // Compatibilita' con il config (SIDEBAR_COLLAPSED): non piu' usati dalla v2.25.
  bool collapsed() const { return true; }
  void setCollapsed(bool) {}

  // selA/selB: indici (in sidebarItems, non in panels[]) dei pannelli attivi nello slot A e B,
  // -1 se lo slot e' vuoto. Se selA==selB==-1 siamo sulla home.
  void draw(M5Canvas &canvas, const SidebarItem *items, int count, int selA, int selB,
             uint8_t rotationMode = 0) {
    int sw = Theme::screenW();
    int sh = Theme::screenH();
    int top = Theme::TOPBAR_H;
    canvas.fillScreen(Theme::COL_BG);

    if (home_) {
      // ---- Home a riquadri: 4 colonne in orizzontale, 2 in verticale ----
      const int G = 14;
      int ax = G, ay = top + G, aw = sw - 2 * G, ah = sh - top - 2 * G;
      int cols = (aw >= 1000) ? 4 : (aw >= 560 ? 2 : 1);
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
      return;
    }
    homeLaidOut_ = false;
    count_ = count;

    // ---- Barra laterale a icone (dentro le funzioni) ----
    const int sbw = SIDEBAR_ICON_W;
    canvas.fillRect(0, top, sbw, sh - top, Theme::COL_SIDEBAR_BG);
    int step = rowStep(count, sh);
    int isz = step - 12; if (isz > sbw - 20) isz = sbw - 20;
    int ix = (sbw - isz) / 2;
    // riga 0 = Home
    Icons::badge(canvas, Icons::HOME, ix, rowY(0, step) + (step - isz) / 2, isz, Icons::C_HOME);
    for (int i = 0; i < count; i++) {
      bool isA = (i == selA), isB = (i == selB);
      int y = rowY(i + 1, step) + (step - isz) / 2;
      Icons::badge(canvas, items[i].icon, ix, y, isz, (isA || isB) ? items[i].color : Icons::dim(items[i].color));
      if (isA || isB) {
        uint32_t oc = isA ? Theme::COL_TEXT : Theme::COL_ACCENT2;   // slot B del doppio pannello in arancio
        canvas.drawRoundRect(ix - 3, y - 3, isz + 6, isz + 6, isz / 5 + 2, oc);
        canvas.drawRoundRect(ix - 4, y - 4, isz + 8, isz + 8, isz / 5 + 3, oc);
      }
    }
    // v2.25: subito sotto l'ultima funzione, separate da una linea: Rotazione e Doppio pannello,
    // solo icone (richiesta utente). Rotazione: lettera al centro dell'icona = modo attuale
    // (A = automatica, O/L = bloccata orizzontale, V/P = bloccata verticale), ogni tocco passa
    // al successivo. Doppio pannello: grigio = spento, colorato = acceso.
    int sepY = rowY(count + 1, step) + 2;
    canvas.drawFastHLine(12, sepY, sbw - 24, Theme::COL_BORDER);
    int fsz = isz - 6;
    int fx = (sbw - fsz) / 2;
    int ry = rowY(count + 1, step) + 8 + (step - fsz) / 2;
    canvas.fillRoundRect(fx, ry, fsz, fsz, fsz / 5, kRotCol);
    {
      int r1 = fsz * 36 / 100, r0 = r1 - (fsz > 50 ? 4 : 3);
      canvas.fillArc(fx + fsz / 2, ry + fsz / 2, r0, r1, 60, 330, 0xFFFFFF);
      int ex = fx + fsz / 2 + r1 * 87 / 100 - 1, ey = ry + fsz / 2 - r1 / 2;   // punta freccia a ~330 gradi
      canvas.fillTriangle(ex - 5, ey - 5, ex + 5, ey - 5, ex, ey + 4, 0xFFFFFF);
      const char *lt[3] = {"A", T("O", "L"), T("V", "P")};
      const char *L = lt[rotationMode % 3];
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.setTextColor(0xFFFFFF);
      canvas.drawString(L, fx + (fsz - canvas.textWidth(L)) / 2 + 1, ry + (fsz - canvas.fontHeight()) / 2 + 1);
    }
    int sy = rowY(count + 2, step) + 8 + (step - fsz) / 2;
    Icons::badge(canvas, Icons::SPLIT, fx, sy, fsz, splitMode_ ? kSplitCol : kOffCol);
  }

  // v2.28: registra gli elementi toccabili della Home / barra laterale per la
  // navigazione da tastiera fisica (key_nav.h). Da chiamare subito dopo draw().
  void registerKeyNav(int count) {
    KeyNav::beginShell();
    if (home_) {
      if (!homeLaidOut_) return;
      for (int i = 0; i < tileCount_; i++) KeyNav::addShell(tileX_[i], tileY_[i], tileW_[i], tileH_);
      return;
    }
    int step = rowStep(count, Theme::screenH());
    for (int r = 0; r <= count + 2; r++) KeyNav::addShell(4, rowY(r, step) + 2, SIDEBAR_ICON_W - 8, step - 4);
  }

  static constexpr int HOME_TILES = 8;
  void setHomeTiles(const HomeTile *t, int n) {
    tileCount_ = n < HOME_TILES ? n : HOME_TILES;
    for (int i = 0; i < HOME_TILES; i++) tiles_[i] = (i < tileCount_) ? t[i] : HomeTile();
  }
  // Indice del riquadro toccato (coordinate schermo), -1 se nessuno.
  int hitTestHome(int x, int y) const {
    if (!homeLaidOut_ || !home_) return -1;
    for (int i = 0; i < tileCount_; i++)
      if (x >= tileX_[i] && x < tileX_[i] + tileW_[i] && y >= tileY_[i] && y < tileY_[i] + tileH_) return i;
    return -1;
  }
  int tileTarget(int i) const { return (i >= 0 && i < HOME_TILES) ? tiles_[i].target : -1; }

  void setSplitMode(bool on) { splitMode_ = on; }
  bool splitMode() const { return splitMode_; }

  // v2.25: tocco sull'icona Home in cima alla barra (riga 0).
  bool hitTestHomeBtn(int x, int y, int count) {
    if (home_ || x >= width()) return false;
    return rowAt(y, count) == 0;
  }

  // Indice della voce toccata (in sidebarItems), -1 se il tocco non e' su una voce.
  int hitTestSidebar(int x, int y, int count) {
    if (home_ || x >= width()) return -1;
    int r = rowAt(y, count);
    if (r < 1 || r > count) return -1;
    return r - 1;
  }

  // 0 = Rotazione, 1 = Doppio pannello, -1 = niente
  int hitTestFooter(int x, int y) {
    if (home_ || x >= width()) return -1;
    int r = rowAt(y, count_);
    if (r == count_ + 1) return 0;
    if (r == count_ + 2) return 1;
    return -1;
  }

private:
  bool splitMode_ = false;
  bool home_ = true;   // v2.25
  int count_ = 7;      // voci della barra (per hitTestFooter)
  HomeTile tiles_[HOME_TILES];
  int tileX_[HOME_TILES] = {}, tileY_[HOME_TILES] = {}, tileW_[HOME_TILES] = {}, tileH_ = 0, tileCount_ = 0;
  bool homeLaidOut_ = false;

  static constexpr int kTopPad = 8;
  static constexpr uint32_t kRotCol = 0x4B5EAA;    // Rotazione (indaco)
  static constexpr uint32_t kSplitCol = 0xDB2777;  // Doppio pannello acceso (fucsia)
  static constexpr uint32_t kOffCol = 0x3A4048;    // spento (grigio)

  int rowY(int row, int step) const { return Theme::TOPBAR_H + kTopPad + row * step + (row > count_ ? 8 : 0); }
  // Passo verticale: Home + count voci + Rotazione + Doppio pannello (+8 px di separatore).
  int rowStep(int count, int sh) const {
    int avail = sh - 8 - (Theme::TOPBAR_H + kTopPad) - 8;
    int step = avail / (count + 3);
    if (step > 80) step = 80;
    if (step < 44) step = 44;   // sotto non e' piu' comodo da toccare col dito
    return step;
  }
  int rowAt(int y, int count) const {
    int sh = Theme::screenH();
    int step = rowStep(count, sh);
    int y0 = Theme::TOPBAR_H + kTopPad;
    if (y < y0) return -1;
    int r = (y - y0) / step;
    if (r > count) r = (y - y0 - 8) / step;   // dopo il separatore
    return (r >= 0 && r <= count + 2) ? r : -1;
  }

  void drawTile(M5Canvas &canvas, const HomeTile &t, int x, int y, int w, int h) {
    canvas.fillRoundRect(x, y, w, h, 14, Theme::COL_PANEL_BG);
    canvas.drawRoundRect(x, y, w, h, 14, Theme::COL_BORDER);
    int m = (w < 260 || h < 200) ? 12 : 16;
    int isz = (w < h ? w : h) * 30 / 100;
    if (isz < 52) isz = 52;
    if (isz > 96) isz = 96;
    Icons::badge(canvas, t.icon, x + m, y + m, isz, t.color);
    // nome della funzione accanto all'icona
    canvas.setTextSize(Theme::TXT_FIELD);
    canvas.setTextColor(Theme::COL_TEXT);
    int fh = canvas.fontHeight();
    Theme::drawFit(canvas, t.title, x + m + isz + 12, y + m + (isz - fh) / 2, w - isz - 2 * m - 12);
    int cy = y + m + isz + 12;
    if (t.big.length()) {
      float sz = Theme::TXT_FIELD;
      canvas.setTextSize(sz);
      while (canvas.textWidth(t.big) > w - 2 * m && sz > 1.0f) { sz -= 0.2f; canvas.setTextSize(sz); }
      canvas.setTextColor(t.bigCol);
      canvas.drawString(t.big, x + m, cy);
      cy += canvas.fontHeight() + 6;
    }
    if (t.bar >= 0) {
      float b = t.bar > 1 ? 1 : t.bar;
      canvas.fillRoundRect(x + m, cy, w - 2 * m, 10, 5, Theme::COL_PANEL2);
      if (b > 0) canvas.fillRoundRect(x + m, cy, (int) ((w - 2 * m) * b), 10, 5, t.barCol);
      cy += 18;
    }
    canvas.setTextSize(Theme::TXT_SMALL);
    int lh = canvas.fontHeight() + 5;
    for (int i = 0; i < t.n; i++) {
      if (cy + lh > y + h - 6) break;
      canvas.setTextColor(t.lineCol[i]);
      Theme::drawFit(canvas, t.lines[i], x + m, cy, w - 2 * m);
      cy += lh;
    }
  }
};
