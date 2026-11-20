// keyboard.h - wrapper per la Tab5 Keyboard (A164, I2C: SDA=G0 SCL=G1 INT=G50,
// indirizzo 0x6D), basata sulla libreria ufficiale M5Unit-KEYBOARD
// (M5UnitUnified + M5Utility + M5HAL), confermata e compilata con successo
// il 20/11/2026.
//
// Strategia: modalita' HID (keycode USB standard) invece di Normal
// (righe/colonne specifiche del layout fisico A164), per avere da subito
// frecce/Invio/Backspace/Esc/lettere senza tarature.
//
// Dal 20/11/2026 questo wrapper e' usato insieme a virtual_keyboard.h
// tramite text_input.h, che unifica tastiera fisica e tastiera touch a
// schermo (quella a schermo si attiva in automatico solo se la A164 non
// e' collegata - vedi isPresent()).
#pragma once
#include <Arduino.h>

enum class KeyAction {
  None,
  Up, Down, Left, Right,
  Enter, Backspace, Esc, Tab,
  Char // carattere stampabile in evt.ch
};

struct KeyEvent {
  KeyAction action = KeyAction::None;
  char ch = 0;
};

class Tab5Keyboard {
public:
  // Inizializza I2C (G0/G1) e la libreria M5Unit-KEYBOARD per l'A164.
  // Ritorna false se la tastiera non risponde (es. Tab5 usato solo a touch,
  // o tastiera fisica non agganciata: in quel caso usiamo la tastiera
  // virtuale a schermo, vedi virtual_keyboard.h).
  bool begin();

  bool isPresent() const { return present_; }

  // Da chiamare nel loop(): aggiorna la coda eventi della libreria.
  void update();

  // true se c'e' almeno un evento pronto da leggere con nextEvent()
  bool hasEvent();
  KeyEvent nextEvent();

  // Passa tra modalita' navigazione (frecce/Invio=comandi) e testo libero
  // (lettere/cifre tradotte in evt.ch)
  void setTextEntryMode(bool enabled);

private:
  bool present_ = false;
  bool textMode_ = false;
};

extern Tab5Keyboard Keyboard5;
