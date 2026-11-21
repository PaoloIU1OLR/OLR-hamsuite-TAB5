// ui_widgets.h - NUOVO in v1.37: helper di disegno "a card" per uno stile
// grafico coerente su tutti i pannelli, richiesto esplicitamente dall'utente
// (21/11/2026) a somiglianza della web app del rotore satellitare
// (http://192.168.4.1/app, vedi ESPNOW_Rotore_HTTP.ino: card scure con
// bordo sottile, badge "pill" colorati per lo stato, bottoni con stile
// primario/secondario/warn/danger). La palette di theme.h era già vicina a
// quella della web app (stesso bg/accent/ok/warn/err, scoperto riguardando
// entrambi i file) - qui si aggiungono solo i pezzi di LAYOUT che mancavano,
// cosi' ogni pannello li riusa invece di disegnare fillRect/drawString a
// mano come prima (vedi versioni precedenti di panel_loop.h/panel_rotor.h).
//
// Pensato per essere il punto di partenza anche dei prossimi pannelli
// (istruzione dell'utente: "uno stile che manterremo in tutte le
// schermate") - non solo Loop/Rotore.
#pragma once
#include <M5GFX.h>
#include "theme.h"

namespace UI {

  // Rettangolo semplice, usato sia per disegnare (draw) che per il touch
  // (onTouch) - calcolato una sola volta per frame da un metodo layout()
  // nel pannello, cosi' draw() e onTouch() restano sempre d'accordo (stesso
  // schema già usato altrove nel progetto, es. Dashboard::rowStep()).
  struct Rect {
    int x = 0, y = 0, w = 0, h = 0;
  };

  enum class Pill { OK, WARN, ERR, NEUTRAL };
  enum class Btn  { PRIMARY, SECONDARY, WARN, DANGER };

  inline bool hit(int x, int y, const Rect &r) {
    return x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h;
  }
  inline bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x <= bx + bw && y >= by && y <= by + bh;
  }

  // Card: sfondo leggermente diverso da quello generale + bordo sottile
  // (equivalente a .card/section della web app), con titolo opzionale in
  // alto a sinistra. Ritorna la y da cui iniziare a disegnare il contenuto
  // (sotto al titolo, o subito dentro al margine se non c'e' titolo).
  inline int card(M5Canvas &canvas, const Rect &r, const char *title = nullptr) {
    canvas.fillRoundRect(r.x, r.y, r.w, r.h, 10, Theme::COL_PANEL_BG);
    canvas.drawRoundRect(r.x, r.y, r.w, r.h, 10, Theme::COL_BORDER);
    int contentY = r.y + 14;
    if (title) {
      canvas.setTextColor(Theme::COL_ACCENT);
      canvas.setTextSize(Theme::TXT_BODY);
      canvas.drawString(title, r.x + 16, contentY);
      contentY += 36;
    }
    return contentY;
  }

  // Badge "pill" di stato (come .pill.ok/.warn/.err della web app): sfondo
  // tenue (variante _DIM del colore) + testo nel colore pieno corrispondente.
  inline void pill(M5Canvas &canvas, int x, int y, const String &text, Pill state) {
    uint32_t fg, bg;
    switch (state) {
      case Pill::OK:   fg = Theme::COL_OK;      bg = Theme::COL_OK_DIM;   break;
      case Pill::WARN: fg = Theme::COL_WARN;    bg = Theme::COL_WARN_DIM; break;
      case Pill::ERR:  fg = Theme::COL_ERR;     bg = Theme::COL_ERR_DIM;  break;
      default:         fg = Theme::COL_TEXT_DIM; bg = Theme::COL_PANEL2;  break;
    }
    canvas.setTextSize(Theme::TXT_SMALL);
    int tw = canvas.textWidth(text);
    int w = tw + 28, h = 32;
    canvas.fillRoundRect(x, y, w, h, h / 2, bg);
    canvas.setTextColor(fg);
    canvas.drawString(text, x + 14, y + 8);
  }

  // Bottone standard (sostituisce i vari fillRoundRect+drawString ripetuti a
  // mano in ogni pannello). PRIMARY = azione principale (accent piena, come
  // i bottoni della web app); SECONDARY = azione normale; WARN/DANGER per
  // azioni da segnalare (es. STOP, SALVA) - stessa logica delle classi
  // .warn/button.red della web app.
  inline void button(M5Canvas &canvas, const Rect &r, const String &label, Btn style = Btn::SECONDARY) {
    uint32_t bg, fg;
    switch (style) {
      case Btn::PRIMARY:   bg = Theme::COL_ACCENT;     fg = Theme::COL_BG;   break;
      case Btn::WARN:      bg = Theme::COL_WARN;       fg = Theme::COL_BG;   break;
      case Btn::DANGER:    bg = Theme::COL_ERR;        fg = Theme::COL_TEXT; break;
      default:             bg = Theme::COL_ACCENT_DIM; fg = Theme::COL_TEXT; break;
    }
    canvas.fillRoundRect(r.x, r.y, r.w, r.h, 8, bg);
    canvas.setTextColor(fg);
    canvas.setTextSize(Theme::TXT_BODY);
    // Centratura verticale approssimata per una riga di testo a TXT_BODY
    // (1.2f) - sufficiente per i bottoni usati finora (etichette corte).
    canvas.drawString(label, r.x + 12, r.y + r.h / 2 - 11);
  }
}
