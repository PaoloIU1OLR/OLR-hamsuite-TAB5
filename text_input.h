// text_input.h - unifica tastiera fisica A164 (keyboard.h) e tastiera
// virtuale touch (virtual_keyboard.h): i pannelli (Settaggi, Log, ...)
// devono usare SOLO queste funzioni per l'editing testo, non Keyboard5 o
// VKeyboard direttamente, cosi' funzionano in entrambi i casi senza saperlo.
//
// Regola: la tastiera virtuale appare in automatico solo se quella fisica
// NON e' agganciata (Keyboard5.isPresent() == false). Se l'A164 e' attaccata
// si usa sempre quella: niente overlay touch che ruba spazio schermo.
#pragma once
#include "keyboard.h"
#include "virtual_keyboard.h"

namespace TextInput {

  inline void update() {
    Keyboard5.update();
  }

  inline bool hasEvent() {
    return Keyboard5.hasEvent() || VKeyboard.hasEvent();
  }

  inline KeyEvent nextEvent() {
    if (Keyboard5.hasEvent()) return Keyboard5.nextEvent();
    return VKeyboard.nextEvent();
  }

  // Da chiamare quando un campo di testo prende/perde il focus.
  inline void setTextEntryMode(bool enabled) {
    Keyboard5.setTextEntryMode(enabled);
    if (!Keyboard5.isPresent()) {
      if (enabled) VKeyboard.show();
      else VKeyboard.hide();
    }
  }

  // true se il touch e' stato "rubato" dalla tastiera virtuale (va
  // chiamato per primo nel gestore touch, prima di sidebar/pannelli).
  inline bool onTouch(int x, int y, int screenW, int screenH) {
    return VKeyboard.onTouch(x, y, screenW, screenH);
  }

  inline void draw(M5Canvas &canvas, int screenW, int screenH) {
    VKeyboard.draw(canvas, screenW, screenH);
  }

}
