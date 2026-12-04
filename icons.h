// icons.h - v2.25: icone delle funzioni disegnate con primitive M5GFX (niente font di icone,
// niente bitmap in flash): ogni icona e' un quadrato arrotondato del colore della funzione con
// il disegno in bianco sopra. Stessi colori nella Home a riquadri e nella barra laterale.
// Costo: poche decine di fillRect/fillCircle/fillTriangle per icona, trascurabile.
#pragma once
#include <M5GFX.h>
#include <math.h>

namespace Icons {

enum Id : uint8_t { HOME, LOG, CLUSTER, CW, WATERFALL, SAT, LOOP, ROTOR, SETTINGS, ROTATE, SPLIT };

// Colore di ogni funzione (richiesta utente: un colore diverso per ogni disegno)
constexpr uint32_t C_HOME     = 0x475569;
constexpr uint32_t C_LOG      = 0x2E9E5B;
constexpr uint32_t C_CLUSTER  = 0xE07A1F;
constexpr uint32_t C_CW       = 0xC0392B;
constexpr uint32_t C_WF       = 0x2D6FD6;
constexpr uint32_t C_SAT      = 0x7B4FD0;
constexpr uint32_t C_LOOP     = 0x0E9AA7;
constexpr uint32_t C_ROTOR    = 0xB8860B;
constexpr uint32_t C_SETTINGS = 0x6B7280;

// Colore attenuato (meta' strada verso lo sfondo) per le voci non selezionate della barra.
inline uint32_t dim(uint32_t c, uint32_t bg = 0x181D22) {
  uint32_t r = (((c >> 16) & 0xFF) + ((bg >> 16) & 0xFF)) / 2;
  uint32_t g = (((c >> 8) & 0xFF) + ((bg >> 8) & 0xFF)) / 2;
  uint32_t b = ((c & 0xFF) + (bg & 0xFF)) / 2;
  return (r << 16) | (g << 8) | b;
}

// Linea spessa (due triangoli + estremi tondi).
inline void tline(lgfx::LGFXBase &g, float x0, float y0, float x1, float y1, float w, uint32_t c) {
  float dx = x1 - x0, dy = y1 - y0, L = sqrtf(dx * dx + dy * dy);
  int rr = (int) (w / 2 + 0.5f);
  if (L < 0.5f) { g.fillCircle(lroundf(x0), lroundf(y0), rr, c); return; }
  float nx = -dy / L * w / 2, ny = dx / L * w / 2;
  g.fillTriangle(lroundf(x0 + nx), lroundf(y0 + ny), lroundf(x0 - nx), lroundf(y0 - ny), lroundf(x1 + nx), lroundf(y1 + ny), c);
  g.fillTriangle(lroundf(x0 - nx), lroundf(y0 - ny), lroundf(x1 - nx), lroundf(y1 - ny), lroundf(x1 + nx), lroundf(y1 + ny), c);
  g.fillCircle(lroundf(x0), lroundf(y0), rr, c);
  g.fillCircle(lroundf(x1), lroundf(y1), rr, c);
}

// Anello (cerchio spesso).
inline void ring(lgfx::LGFXBase &g, int cx, int cy, int r, int w, uint32_t fg, uint32_t bg) {
  g.fillCircle(cx, cy, r, fg);
  g.fillCircle(cx, cy, r - w, bg);
}

// Disegno dell'icona (in bianco) centrato in (cx,cy), dentro un quadrato di lato s.
// bg = colore del fondo, usato per i "tagli".
inline void glyph(lgfx::LGFXBase &g, uint8_t id, int cx, int cy, int s, uint32_t bg) {
  const uint32_t W = 0xFFFFFF;
  float u = s / 24.0f;                 // unita' di disegno: l'icona e' pensata su una griglia 24x24
  float lw = u * 2.2f; if (lw < 2) lw = 2;
  auto X = [&](float v) { return cx + (v - 12) * u; };
  auto Y = [&](float v) { return cy + (v - 12) * u; };
  switch (id) {
    case HOME:
      g.fillTriangle(lroundf(X(2)), lroundf(Y(12)), lroundf(X(12)), lroundf(Y(3)), lroundf(X(22)), lroundf(Y(12)), W);
      g.fillRect(lroundf(X(5)), lroundf(Y(11)), lroundf(14 * u), lroundf(10 * u), W);
      g.fillRect(lroundf(X(10)), lroundf(Y(14)), lroundf(4 * u), lroundf(7 * u), bg);
      break;
    case LOG:
      g.fillRoundRect(lroundf(X(5)), lroundf(Y(3)), lroundf(15 * u), lroundf(18 * u), lroundf(2 * u), W);
      for (int i = 0; i < 3; i++) tline(g, X(9), Y(8 + i * 4), X(17), Y(8 + i * 4), u * 1.6f, bg);
      tline(g, X(7), Y(4), X(7), Y(20), u * 1.2f, bg);   // dorso del quaderno
      break;
    case CLUSTER:
      g.fillCircle(lroundf(X(12)), lroundf(Y(12)), lroundf(2.4f * u), W);
      for (int k = 0; k < 2; k++) {
        int r1 = lroundf((6 + k * 5) * u), r0 = r1 - (int) lw;
        g.fillArc(lroundf(X(12)), lroundf(Y(12)), r0, r1, 320, 360, W);
        g.fillArc(lroundf(X(12)), lroundf(Y(12)), r0, r1, 0, 40, W);
        g.fillArc(lroundf(X(12)), lroundf(Y(12)), r0, r1, 140, 220, W);
      }
      break;
    case CW: {
      const float px[] = {2, 6, 6, 10, 10, 13, 13, 18, 18, 22};
      const float py[] = {16, 16, 7, 7, 16, 16, 7, 7, 16, 16};
      for (int i = 0; i < 9; i++) tline(g, X(px[i]), Y(py[i]), X(px[i + 1]), Y(py[i + 1]), lw, W);
      break;
    }
    case WATERFALL: {
      const float px[] = {2, 6, 9, 12, 15, 18, 22};
      const float py[] = {14, 12, 13, 4, 13, 11, 14};
      for (int i = 0; i < 6; i++) tline(g, X(px[i]), Y(py[i]), X(px[i + 1]), Y(py[i + 1]), lw, W);
      for (int i = 0; i < 3; i++) tline(g, X(3), Y(17.5f + i * 2.5f), X(21), Y(17.5f + i * 2.5f), u * 1.2f, W);
      break;
    }
    case SAT:
      g.fillRect(lroundf(X(9)), lroundf(Y(9)), lroundf(6 * u), lroundf(6 * u), W);
      g.fillRect(lroundf(X(1.5f)), lroundf(Y(8)), lroundf(5.5f * u), lroundf(8 * u), W);
      g.fillRect(lroundf(X(17)), lroundf(Y(8)), lroundf(5.5f * u), lroundf(8 * u), W);
      tline(g, X(7), Y(12), X(9), Y(12), u * 1.4f, W);
      tline(g, X(15), Y(12), X(17), Y(12), u * 1.4f, W);
      tline(g, X(12), Y(9), X(12), Y(4), u * 1.4f, W);
      g.fillCircle(lroundf(X(12)), lroundf(Y(3.5f)), lroundf(1.6f * u), W);
      break;
    case LOOP:
      ring(g, lroundf(X(12)), lroundf(Y(10)), lroundf(8 * u), (int) lw, W, bg);
      tline(g, X(12), Y(18), X(12), Y(22), lw, W);
      tline(g, X(8), Y(22), X(16), Y(22), lw, W);
      ring(g, lroundf(X(12)), lroundf(Y(15.5f)), lroundf(2.4f * u), (int) (lw * 0.7f) + 1, W, bg);
      break;
    case ROTOR:
      ring(g, lroundf(X(12)), lroundf(Y(12)), lroundf(10 * u), (int) lw, W, bg);
      g.fillTriangle(lroundf(X(12)), lroundf(Y(4.5f)), lroundf(X(9)), lroundf(Y(12)), lroundf(X(15)), lroundf(Y(12)), W);
      g.fillTriangle(lroundf(X(12)), lroundf(Y(19.5f)), lroundf(X(9)), lroundf(Y(12)), lroundf(X(15)), lroundf(Y(12)), dim(W, bg));
      break;
    case SETTINGS:
      for (int i = 0; i < 8; i++) {
        float a = i * 3.14159265f / 4;
        tline(g, X(12 + cosf(a) * 6), Y(12 + sinf(a) * 6), X(12 + cosf(a) * 9.5f), Y(12 + sinf(a) * 9.5f), u * 3.2f, W);
      }
      g.fillCircle(lroundf(X(12)), lroundf(Y(12)), lroundf(7.5f * u), W);
      g.fillCircle(lroundf(X(12)), lroundf(Y(12)), lroundf(3 * u), bg);
      break;
    case ROTATE: {
      int r1 = lroundf(8 * u), r0 = r1 - (int) lw;
      g.fillArc(lroundf(X(12)), lroundf(Y(12)), r0, r1, 40, 320, W);
      float a = 320 * 3.14159265f / 180;
      float ex = X(12) + cosf(a) * 7 * u, ey = Y(12) + sinf(a) * 7 * u;
      g.fillTriangle(lroundf(ex - 4 * u), lroundf(ey - 3 * u), lroundf(ex + 4 * u), lroundf(ey - 3 * u), lroundf(ex), lroundf(ey + 4 * u), W);
      break;
    }
    case SPLIT:
      g.fillRoundRect(lroundf(X(2)), lroundf(Y(5)), lroundf(9 * u), lroundf(14 * u), lroundf(1.5f * u), W);
      g.fillRoundRect(lroundf(X(13)), lroundf(Y(5)), lroundf(9 * u), lroundf(14 * u), lroundf(1.5f * u), W);
      break;
  }
}

// Quadrato arrotondato colorato + icona, angolo in alto a sinistra (x,y), lato size.
inline void badge(lgfx::LGFXBase &g, uint8_t id, int x, int y, int size, uint32_t col) {
  g.fillRoundRect(x, y, size, size, size / 5, col);
  int s = size * 62 / 100;
  glyph(g, id, x + size / 2, y + size / 2, s, col);
}

} // namespace Icons
