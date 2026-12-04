// key_nav.h - v2.28: navigazione con FRECCE / INVIO / TAB / ESC dalla tastiera
// fisica A164 (richiesta dell'utente, 04/12/2026: "non abbiamo pensato all'uso
// dei tasti freccia ed invio se sto usando la tastiera fisica").
//
// Idea: un "cursore di focus" unico, in coordinate SCHERMO, che si muove tra
// tutti gli elementi toccabili visibili (riquadri della Home, icone della barra
// laterale, bottoni/campi/righe di lista dei pannelli). INVIO non chiama codice
// nuovo nei pannelli: inietta un TOCCO sintetico al centro dell'elemento a
// fuoco nella stessa coda del touch vero (g_touchQueue nel .ino) - quindi ogni
// azione fa esattamente quello che farebbe il dito, compresi cambio pannello,
// apertura campi di testo, ecc. Nessuna logica duplicata, nessun rischio nuovo
// sui pannelli.
//
// Come si popola l'elenco degli elementi:
//  - barra laterale / Home: il .ino li aggiunge ad ogni fotogramma (addShell).
//  - pannelli: durante draw() i bottoni chiamano KeyNav::add(x,y,w,h) in
//    coordinate LOCALI del pannello; il .ino apre/chiude la raccolta attorno a
//    draw() (beginPanel/endPanel) e qui si sommano gli offset dello slot.
//    UI::button() lo fa da solo; i bottoni disegnati "a mano" hanno una riga
//    KeyNav::add() accanto al loro fillRoundRect.
//  - se un pannello salta il ridisegno (Satelliti/Radar a ritmo ridotto, o
//    draw() condizionato) la raccolta resta vuota e si tiene quella precedente.
//
// Il focus e' invisibile finche' non si preme una freccia/Tab: chi usa solo il
// touch non vede nulla di diverso. Un tocco vero lo nasconde di nuovo.
// Costo: poche decine di rettangoli per fotogramma, nessuna allocazione dinamica.
#pragma once
#include <Arduino.h>
#include <M5GFX.h>
#include <limits.h>
#include "theme.h"

namespace KeyNav {

  struct R { int16_t x, y, w, h; };

  static constexpr int MAX_SHELL = 24;
  static constexpr int MAX_PANEL = 96;

  // ---- stato (inline: un'unica copia per tutto il programma)
  inline R shell[MAX_SHELL]; inline int shellN = 0;
  inline R slot[2][MAX_PANEL]; inline int slotN[2] = {0, 0};
  inline R build[MAX_PANEL]; inline int buildN = 0;
  inline int buildSlot = -1;          // -1 = nessuna raccolta in corso
  inline int buildOx = 0, buildOy = 0, buildW = 0, buildH = 0;
  inline int slotPanel[2] = {-1, -1}; // pannello a cui si riferisce l'elenco dello slot

  inline bool visible = false;        // focus mostrato?
  inline int fx = -1, fy = -1;        // centro dell'elemento a fuoco (schermo)
  inline int pendingPanelSlot = -1;   // dopo un cambio pannello: porta il focus sul primo elemento di questo slot

  // ---- raccolta
  inline void beginShell() { shellN = 0; }
  inline void addShell(int x, int y, int w, int h) {
    if (shellN < MAX_SHELL && w > 4 && h > 4) shell[shellN++] = { (int16_t) x, (int16_t) y, (int16_t) w, (int16_t) h };
  }

  inline void beginPanel(int s, int panelIdx, int ox, int oy, int w, int h) {
    buildSlot = s; buildN = 0; buildOx = ox; buildOy = oy; buildW = w; buildH = h;
    if (slotPanel[s] != panelIdx) { slotPanel[s] = panelIdx; slotN[s] = 0; }
  }
  // Chiamata dai pannelli (coordinate locali). Fuori da una raccolta non fa nulla.
  inline void add(int x, int y, int w, int h) {
    if (buildSlot < 0 || buildN >= MAX_PANEL || w <= 4 || h <= 4) return;
    // ritaglia all'area del pannello: elementi fuori schermo non si possono "toccare"
    if (x >= buildW || y >= buildH || x + w <= 0 || y + h <= 0) return;
    if (x < 0) { w += x; x = 0; }
    if (y < 0) { h += y; y = 0; }
    if (x + w > buildW) w = buildW - x;
    if (y + h > buildH) h = buildH - y;
    build[buildN++] = { (int16_t) (x + buildOx), (int16_t) (y + buildOy), (int16_t) w, (int16_t) h };
  }
  // Overlay/menu a comparsa: scarta gli elementi raccolti finora in questo draw(),
  // cosi' il focus resta solo sulle voci dell'overlay (sotto non si "tocca").
  inline void overlay() { if (buildSlot >= 0) buildN = 0; }
  inline void endPanel(bool drewNow) {
    if (buildSlot < 0) return;
    if (drewNow && buildN > 0) {
      memcpy(slot[buildSlot], build, sizeof(R) * buildN);
      slotN[buildSlot] = buildN;
    }
    buildSlot = -1;
  }
  inline void clearSlot(int s) { slotN[s] = 0; slotPanel[s] = -1; }
  // v2.29: lo slot e' stato fatto scorrere di dy pixel sullo schermo: sposta subito gli
  // elementi gia' raccolti (un pannello a ritmo ridotto potrebbe non ridisegnare a questo giro).
  inline void shiftSlot(int s, int dy) {
    for (int i = 0; i < slotN[s]; i++) slot[s][i].y += dy;
  }

  // ---- elenco combinato
  inline int count() { return shellN + slotN[0] + slotN[1]; }
  inline const R &at(int i) {
    if (i < shellN) return shell[i];
    i -= shellN;
    if (i < slotN[0]) return slot[0][i];
    return slot[1][i - slotN[0]];
  }
  inline int cx(const R &r) { return r.x + r.w / 2; }
  inline int cy(const R &r) { return r.y + r.h / 2; }

  // Elemento attualmente a fuoco: quello che contiene (fx,fy), o il piu' vicino.
  inline int current() {
    int n = count(); if (n == 0) return -1;
    int best = -1; long bestD = LONG_MAX;
    for (int i = 0; i < n; i++) {
      const R &r = at(i);
      if (fx >= r.x && fx < r.x + r.w && fy >= r.y && fy < r.y + r.h) {
        long d = (long) abs(cx(r) - fx) + abs(cy(r) - fy);   // il piu' "centrato" tra quelli che lo contengono
        if (d < bestD || bestD >= 0x40000000L) { bestD = d; best = i; }
        continue;
      }
      long dx = cx(r) - fx, dy = cy(r) - fy;
      long d = 0x40000000L + dx * dx + dy * dy;
      if (d < bestD) { bestD = d; best = i; }
    }
    return best;
  }

  // Primo elemento in ordine di lettura (alto->basso, sinistra->destra) di un gruppo.
  inline int firstOf(int from, int n) {
    int best = -1;
    for (int i = from; i < from + n; i++) {
      const R &a = at(i);
      if (best < 0) { best = i; continue; }
      const R &b = at(best);
      if (a.y + a.h / 3 < b.y || (abs(a.y - b.y) <= b.h / 3 && a.x < b.x)) best = i;
    }
    return best;
  }
  inline void focusOn(int i) { if (i >= 0) { const R &r = at(i); fx = cx(r); fy = cy(r); } }

  // Mostra il focus (prima pressione): sul primo elemento del pannello a fuoco
  // se c'e', altrimenti sul primo elemento della Home/barra.
  inline void show(int focusedSlot) {
    visible = true;
    int i = -1;
    if (slotN[focusedSlot] > 0) i = firstOf(shellN + (focusedSlot ? slotN[0] : 0), slotN[focusedSlot]);
    else if (slotN[0] > 0) i = firstOf(shellN, slotN[0]);
    else if (shellN > 0) i = firstOf(0, shellN);
    focusOn(i);
  }

  // Spostamento direzionale: dir 0=Su 1=Giu 2=Sinistra 3=Destra.
  // Punteggio = distanza lungo la direzione + 2x lo scarto sull'asse
  // perpendicolare (0 se gli elementi si sovrappongono su quell'asse, cosi' si
  // preferiscono quelli sulla stessa riga/colonna).
  inline bool move(int dir) {
    int cur = current(); if (cur < 0) return false;
    const R &c = at(cur);
    int n = count(), best = -1; long bestS = LONG_MAX;
    for (int i = 0; i < n; i++) {
      if (i == cur) continue;
      const R &r = at(i);
      long prim, perp;
      if (dir <= 1) {
        prim = (dir == 0) ? (long) c.y - (r.y + r.h) : (long) r.y - (c.y + c.h);
        if (prim < -(min(c.h, r.h) / 2)) continue;          // non sta da quella parte
        if (prim < 0) prim = 0;
        long ov = min(c.x + c.w, r.x + r.w) - max(c.x, r.x);
        perp = ov > 0 ? 0 : -ov;
      } else {
        prim = (dir == 2) ? (long) c.x - (r.x + r.w) : (long) r.x - (c.x + c.w);
        if (prim < -(min(c.w, r.w) / 2)) continue;
        if (prim < 0) prim = 0;
        long ov = min(c.y + c.h, r.y + r.h) - max(c.y, r.y);
        perp = ov > 0 ? 0 : -ov;
      }
      long s = prim + 2 * perp;
      if (s < bestS) { bestS = s; best = i; }
    }
    if (best < 0) return false;
    focusOn(best);
    return true;
  }

  // Tab: elemento successivo in ordine di lettura (ciclico su tutto lo schermo).
  inline void next() {
    int cur = current(), n = count(); if (cur < 0 || n < 2) return;
    const R &c = at(cur);
    auto key = [](const R &r) { return (long) (r.y + r.h / 2) / 12 * 100000L + r.x; };
    long kc = key(c), bestK = LONG_MAX, minK = LONG_MAX; int best = -1, first = -1;
    for (int i = 0; i < n; i++) {
      if (i == cur) continue;
      long k = key(at(i));
      if (k > kc && k < bestK) { bestK = k; best = i; }
      if (k < minK) { minK = k; first = i; }
    }
    focusOn(best >= 0 ? best : first);
  }

  // Disegna il riquadro di focus sul canvas schermo (dopo i pannelli).
  inline void drawOverlay(M5Canvas &canvas, int focusedSlot) {
    if (pendingPanelSlot >= 0 && slotN[pendingPanelSlot] > 0) {
      focusOn(firstOf(shellN + (pendingPanelSlot ? slotN[0] : 0), slotN[pendingPanelSlot]));
      pendingPanelSlot = -1;
    }
    if (!visible) return;
    int i = current(); if (i < 0) return;
    const R &r = at(i);
    fx = cx(r); fy = cy(r);   // aggancia il focus all'elemento (segue riposizionamenti/scorrimenti)
    for (int k = 0; k < 3; k++)
      canvas.drawRoundRect(r.x - 3 - k, r.y - 3 - k, r.w + 6 + 2 * k, r.h + 6 + 2 * k, 10, Theme::COL_ACCENT2);
  }
}
