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

  // v1.93: ritenta l'aggancio se non ancora presente - serve per il caso
  // segnalato dall'utente (A164 collegata DOPO l'accensione del Tab5):
  // begin() viene chiamato una sola volta in setup(), quindi se l'I2C non
  // risponde in quel preciso istante present_ restava false per sempre,
  // senza nessun nuovo tentativo. Rate-limitata internamente (non piu' di
  // un tentativo ogni 2s): sicura da richiamare ad ogni giro di loop() -
  // vedi TextInput::update() in text_input.h. Non fa nulla se gia' presente.
  // v1.94: force=true salta il rate-limit e ritenta SUBITO - usato da
  // TextInput::setTextEntryMode() quando l'utente tocca un campo di testo,
  // cosi' se l'A164 e' stata collegata nel frattempo viene trovata ed usata
  // immediatamente invece di aprire prima la tastiera touch e aspettare
  // fino a 2s il prossimo giro automatico.
  void recheck(bool force = false);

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
  unsigned long lastRetryMs_ = 0;
};

extern Tab5Keyboard Keyboard5;
