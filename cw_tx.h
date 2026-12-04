// cw_tx.h - v2.1x: motore di trasmissione CW vero sul 705, per il CW Assist
// del Tab5 - PORTATO da civSend()/txSetSpeed()/txBkinReply()/txAbort()/
// txArm()/txSubmit()/txPump()/txMuted()/txMorse()/elemUnits()/txSanitize()
// di cwassist.h (Cardputer), richiesto esplicitamente dall'utente
// ("trasmettere dal tab5 tramite macro (come su cardputer) o tramite
// immissione da tastiera (testo libero)").
//
// Differenza rispetto al Cardputer: li' tutto parlava direttamente con
// icom705:: (un solo modulo globale); qui si passa dal RadioLink concreto
// (Icom705Link, vedi radio_icom705_link.h) cosi' la logica di invio/code/
// tempi resta separata dal trasporto CI-V vero e proprio.
//
// *** Limite dichiarato, DA VERIFICARE AL PRIMO COLLEGAMENTO VERO ***: il
// comando CI-V 0x17 "Send CW Message" fa generare il CW alla radio col suo
// keyer interno - non esiste un modo CI-V per "tenere il tasto" in tempo
// reale col proprio ritmo. Per questo il tasto fisico Grove (vedi
// panel_cw.h, scheda "TX (paddle)") resta SOLO un oscillatore di
// allenamento: qui si trasmette sempre testo (da una macro o scritto a
// mano), mai il "fist" dell'operatore - scelta confermata esplicitamente
// dall'utente il 02/12/2026.
#pragma once
#include <Arduino.h>
#include "radio_icom705_link.h"
#include "cw_decoder.h"

class CwTxEngine {
public:
  void begin(Icom705Link *radio) { radio_ = radio; }

  bool armed() const { return armed_; }
  const char *lastError() const { return lastErr_; }
  int wpm() const { return wpm_; }
  void setWpm(int w) {
    wpm_ = constrain(w, 6, 48);
    if (armed_ && radio_) radio_->setCwSpeedWpm(wpm_);
  }

  // true = armata (puo' trasmettere); false con lastError() valorizzato.
  bool arm(bool on) {
    if (on) {
      if (armed_) return true;
      if (!radio_ || !radio_->isConnected()) { lastErr_ = T("IC-705 non collegata", "IC-705 not connected"); return false; }
      String m = radio_->modeName();
      if (m.length() && m != "CW") { lastErr_ = T("Metti la radio in modo CW", "Put the radio in CW mode"); return false; }
      armed_ = true;
      bkinSaved_ = -1;
      radio_->setCwSpeedWpm(wpm_);
      radio_->requestCwBreakIn();   // risposta asincrona, gestita in pump()
      lastErr_ = "";
      return true;
    } else {
      abort();
      if (bkinSaved_ >= 0 && radio_ && radio_->isConnected()) radio_->setCwBreakIn((uint8_t) bkinSaved_);
      bkinSaved_ = -1;
      armed_ = false;
      return true;
    }
  }

  // Accoda testo gia' pronto per la radio (sanificato qui dentro). Chi
  // chiama (macro o testo libero) resta responsabile di aggiornare
  // cwactx::Ctx con cwactx::onTx() - stesso schema di txSubmit()
  // sull'originale, tenuto separato qui perche' il contesto QSO vive in
  // cw_smart.h, non in questo motore.
  void submit(const String &text) {
    String t = sanitize(text);
    t.trim();
    if (!t.length()) return;
    queue_ += t;
    queue_ += ' ';
  }

  void abort() {
    if (busy_ && radio_ && radio_->isConnected()) radio_->abortCwTx();
    queue_ = "";
    busy_ = false;
    lastEndMs_ = millis();
  }

  bool busy() const { return busy_; }
  size_t queuedChars() const { return queue_.length(); }
  // istante (millis()) in cui l'ultimo pezzo trasmesso e' finito - usato da
  // cwactx::propose() per sapere da quanto tempo si e' in silenzio dopo una
  // mia trasmissione (es. per riproporre CQ/QRZ dopo 8s senza risposta).
  uint32_t lastTxEndMs() const { return lastEndMs_; }
  // il decoder del CW Assist non dovrebbe "sentire" la propria trasmissione
  // (utile se in futuro RX e TX condividono lo stesso percorso audio).
  bool muted() const { return busy_ || millis() - lastEndMs_ < 400; }

  // Da chiamare ad ogni frame mentre la scheda Assist e' a schermo (stesso
  // schema di pumpAssist()/CwPanel::drawAssist() in panel_cw.h).
  void pump() {
    if (!radio_) return;
    uint32_t now = millis();

    // break-in: letto spento mentre armata e non ancora toccato -> lo forzo
    // in semi (serve perche' 0x17 non trasmette se il break-in e' spento),
    // ricordando il valore originale per ripristinarlo al disarmo - PORTATO
    // da txBkinReply().
    if (armed_ && bkinSaved_ < 0) {
      int v = radio_->cwBreakInState();
      if (v == 0) { bkinSaved_ = 0; radio_->setCwBreakIn(1); }
      else if (v > 0) { bkinSaved_ = -2; }   // gia' attivo: nulla da ripristinare al disarmo
    }

    if (busy_ && (int32_t) (now - chunkEndMs_) >= 0) { busy_ = false; lastEndMs_ = now; }
    if (!armed_ && queue_.length()) queue_ = "";
    if (busy_ || !queue_.length() || !radio_->isConnected()) return;

    // prossimo pezzo: al massimo 30 caratteri, spezzato su uno spazio,
    // senza tagliare un prosegno (^AR) - PORTATO da txPump().
    int len = queue_.length(), lim = len < 30 ? len : 30;
    if (lim < len) {
      int sp = queue_.lastIndexOf(' ', lim - 1);
      if (sp >= 8) lim = sp + 1;
      for (int i = lim - 2; i < lim; i++) if (i >= 0 && queue_[i] == '^') { lim = i; break; }
    }
    if (lim <= 0) lim = len < 30 ? len : 30;
    String chunk = queue_.substring(0, lim);
    queue_.remove(0, lim);
    String sendc = chunk;
    if (!queue_.length()) sendc.trim();   // l'ultimo pezzo senza spazi finali
    if (!sendc.length()) return;

    radio_->sendCwChunk(sendc.c_str(), sendc.length());

    // tempo stimato (PARIS): punto = 1200/wpm ms - solo per sapere quando il
    // pezzo e' "finito" e si puo' mandare il successivo (la radio non manda
    // nessuna conferma di fine-trasmissione via CI-V).
    float dit = 1200.0f / wpm_;
    float t = 80;   // ritardo di elaborazione della radio
    for (int i = 0; i < (int) chunk.length(); i++) {
      char c = chunk[i];
      if (c == ' ') { t += 4 * dit; continue; }
      if (c == '^' && i + 2 < (int) chunk.length()) {
        t += (elemUnits(chunk[i + 1]) + 1 + elemUnits(chunk[i + 2]) + 3) * dit;
        i += 2;
        continue;
      }
      t += (elemUnits(c) + 3) * dit;
    }
    chunkEndMs_ = now + (uint32_t) t;
    busy_ = true;
  }

  // testo scritto -> testo per la radio: maiuscole, solo caratteri ammessi,
  // <AR> -> ^AR (prosegno) - PORTATO da txSanitize(). Esposto come statico
  // cosi' la UI puo' mostrare un'anteprima di cosa verra' davvero inviato.
  static String sanitize(const String &in) {
    String o = "";
    for (int i = 0; i < (int) in.length(); i++) {
      char c = toupper(in[i]);
      if (c == '<') {
        int e = in.indexOf('>', i);
        if (e == i + 3) { o += '^'; o += (char) toupper(in[i + 1]); o += (char) toupper(in[i + 2]); i = e; }
        continue;
      }
      if (c == ' ' || (c != '!' && morseOf(c))) o += c;
    }
    return o;
  }

private:
  Icom705Link *radio_ = nullptr;
  bool armed_ = false;
  const char *lastErr_ = "";
  int wpm_ = 18;
  String queue_;
  bool busy_ = false;
  uint32_t chunkEndMs_ = 0, lastEndMs_ = 0;
  int bkinSaved_ = -1;   // -1 non toccato, -2 gia' attivo (nulla da ripristinare), >=0 valore originale da ripristinare

  static const char *morseOf(char c) {
    switch (c) {
      case '=': return "-...-";
      case '+': return ".-.-.";
      case '(': return "-.--.";
      case ')': return "-.--.-";
      default: return cwdec::morseOf(c);
    }
  }
  static int elemUnits(char c) {   // durata dei segni di un carattere, in punti (senza la pausa dopo)
    const char *m = morseOf(c);
    if (!m) return 0;
    int u = 0;
    for (int i = 0; m[i]; i++) u += (m[i] == '.' ? 1 : 3) + (m[i + 1] ? 1 : 0);
    return u;
  }
};
