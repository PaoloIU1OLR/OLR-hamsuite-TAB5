// panel_cw.h - CW Trainer (metodo Koch: ascolta caratteri CW generati dal
// Tab5 e scrivi quello che hai sentito) e CW Assist (decodifica CW
// dall'audio, PORTATA dalla OLR Suite Cardputer v2.8 - cw_decoder.h e'
// lo stesso motore cwdecoder.h, identico; cw_assist_audio.h e' la
// sorgente audio, WiFi dall'IC-705 o microfono del Tab5).
//
// *** Cosa NON e' stato portato da cwassist.h (volutamente, per restare
// nello scopo "assistenza all'ascolto", non "operare la radio da qui") ***
// - Tasto CW/break-in/invio CAT dei QSO (civSend/txQueue): e' un keyer CW
//   via CI-V, funzione diversa e più delicata (trasmette davvero);
// - Riconoscimento del contesto QSO (nominativi, parole tipiche CQ/RST/
//   73...) in cwactx.h: estetica/assistenza avanzata, per dopo;
// - Taratura del guadagno del microfono via registri del codec ES8311:
//   specifica del Cardputer ADV, non ha senso sul Tab5 (vedi
//   cw_assist_audio.h).
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../text_input.h"
#include "../cw_decoder.h"
#include "../cw_assist_audio.h"
#include "../radio_icom705_link.h"
#include <M5Unified.h>
#include <string.h>

class CwPanel : public Panel {
public:
  explicit CwPanel(Icom705Link *radio = nullptr) : radio_(radio) {}

  const char *name() const override { return "CW Trainer / CW Assist"; }

  void onEnter() override {}
  void onExit() override {
    if (editing_) TextInput::setTextEntryMode(false);
    editing_ = false;
    if (cwassist::isRunning()) { cwassist::stop(); assistOn_ = false; }
  }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("CW Trainer / CW Assist", 20, 20);

    drawTab(canvas, 0, "Trainer (Koch)", tabTrainerX_);
    drawTab(canvas, 1, "Assist", tabAssistX_);

    if (tab_ == 0) drawTrainer(canvas); else drawAssist(canvas);
  }

  void onTouch(int x, int y) override {
    if (hit(x, y, tabTrainerX_, tabY_, tabW_, tabH_)) { tab_ = 0; return; }
    if (hit(x, y, tabAssistX_, tabY_, tabW_, tabH_)) { tab_ = 1; return; }
    if (tab_ == 0) { onTouchTrainer(x, y); return; }
    onTouchAssist(x, y);
  }

  void onTouchTrainer(int x, int y) {
    if (hit(x, y, listenX_, listenY_, btnW_, btnH_)) { playSequence(); return; }
    if (hit(x, y, answerX_, answerY_, 400, 44)) {
      if (!editing_) { editing_ = true; buf_ = ""; TextInput::setTextEntryMode(true); }
      return;
    }
    if (hit(x, y, checkX_, checkY_, btnW_, btnH_)) { checkAnswer(); return; }
    if (hit(x, y, wpmMinusX_, wpmY_, 50, 40)) { wpm_ = max(5, wpm_ - 1); return; }
    if (hit(x, y, wpmPlusX_, wpmY_, 50, 40)) { wpm_ = min(30, wpm_ + 1); return; }
  }

  void onTouchAssist(int x, int y) {
    if (hit(x, y, aStartX_, aRowY_, 160, 44)) { toggleAssist(); return; }
    if (hit(x, y, aSrcX_, aRowY_, aSrcW_, 44)) { toggleSource(); return; }
    if (hit(x, y, aToneX_, aRowY_, aToneW_, 44)) { cycleToneMode(); return; }
    int y2 = aRowY_ + 56;
    if (hit(x, y, aSensMinusX_, y2, 50, 40)) { adjSens(-1); return; }
    if (hit(x, y, aSensPlusX_ + 70, y2, 50, 40)) { adjSens(1); return; }
    if (hit(x, y, aClearX_, y2, 140, 40)) { assistText_ = ""; return; }
  }

  void onKey(const KeyEvent &ev) override {
    if (!editing_) return;
    switch (ev.action) {
      case KeyAction::Enter: checkAnswer(); break;
      case KeyAction::Esc: editing_ = false; TextInput::setTextEntryMode(false); break;
      case KeyAction::Backspace:
        if (buf_.length() > 0) buf_.remove(buf_.length() - 1);
        break;
      case KeyAction::Char: buf_ += (char) toupper(ev.ch); break;
      default: break;
    }
  }

private:
  int tab_ = 0;
  int kochLevel_ = 2; // numero di caratteri attivi nel set Koch
  int wpm_ = 15;
  String sequence_;
  bool editing_ = false;
  String buf_;
  bool resultShown_ = false;
  bool lastCorrect_ = false;
  int streak_ = 0;

  // ---- CW Assist
  Icom705Link *radio_;
  cwdec::Decoder decoder_;
  bool decoderInit_ = false;
  bool assistOn_ = false;
  String assistText_;
  static constexpr int ASSIST_TEXT_MAX = 600; // tiene solo la coda piu' recente

  static constexpr int aRowY_ = 110;
  // v1.90: bottoni allargati/riposizionati - col font reale "Sorgente: 705
  // (WiFi)" usciva dal suo bottone da 180 px finendo sopra "Tono", e il
  // bottone "Pulisci testo" (x=440) stava sopra la riga WPM/Tono (da x=260).
  static constexpr int aStartX_ = 20, aSrcX_ = 200, aToneX_ = 460;
  static constexpr int aSrcW_ = 240, aToneW_ = 200;
  static constexpr int aSensMinusX_ = 20, aSensPlusX_ = 90, aClearX_ = 230;
  static constexpr int aInfoX_ = 390;

  // Ordine classico del metodo Koch (si aggiunge un carattere alla volta)
  static constexpr const char *kKochOrder = "KMRSUAPTLOWI.NJEF0YV,G5/Q9ZH38B?427C1D6X";

  static constexpr int tabY_ = 60, tabH_ = 40, tabW_ = 220;
  static constexpr int tabTrainerX_ = 20;
  static constexpr int tabAssistX_ = 250;
  static constexpr int listenX_ = 20, listenY_ = 140, btnW_ = 160, btnH_ = 48;
  static constexpr int answerX_ = 20, answerY_ = 220;
  static constexpr int checkX_ = 440, checkY_ = 220;
  static constexpr int wpmMinusX_ = 20, wpmPlusX_ = 180, wpmY_ = 300;

  bool hit(int x, int y, int bx, int by, int bw, int bh) {
    return x >= bx && x < bx + bw && y >= by && y < by + bh;
  }

  void drawTab(M5Canvas &canvas, int idx, const char *label, int x) {
    bool sel = (tab_ == idx);
    canvas.fillRoundRect(x, tabY_, tabW_, tabH_, 8, sel ? Theme::COL_ACCENT_DIM : Theme::COL_SIDEBAR_BG);
    canvas.setTextColor(sel ? Theme::COL_ACCENT : Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(label, x + 14, tabY_ + 10);
  }

  void drawTrainer(M5Canvas &canvas) {
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    String info = "Livello Koch: " + String(kochLevel_) + " caratteri (" +
                  String(kKochOrder).substring(0, kochLevel_) + ")  -  serie corrette di fila: " + String(streak_);
    canvas.drawString(info, 20, 100);

    canvas.fillRoundRect(listenX_, listenY_, btnW_, btnH_, 8, Theme::COL_ACCENT);
    canvas.setTextColor(Theme::COL_BG);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString("Ascolta", listenX_ + 30, listenY_ + 14);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Cosa hai sentito?", answerX_, answerY_ - 24);
    canvas.setTextColor(editing_ ? Theme::COL_ACCENT : Theme::COL_TEXT);
    canvas.setTextSize(Theme::TXT_BODY);
    String shown = editing_ ? (buf_ + "_") : (buf_.length() ? buf_ : "(tocca per scrivere)");
    canvas.drawString(shown, answerX_, answerY_ + 8);

    canvas.fillRoundRect(checkX_, checkY_, btnW_, btnH_, 8, Theme::COL_ACCENT);
    canvas.setTextColor(Theme::COL_BG);
    canvas.drawString("Verifica", checkX_ + 24, checkY_ + 14);

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Velocita'", wpmMinusX_, wpmY_ - 24);
    canvas.fillRoundRect(wpmMinusX_, wpmY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    canvas.drawString("-", wpmMinusX_ + 20, wpmY_ + 10);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString(String(wpm_) + " WPM", wpmMinusX_ + 60, wpmY_ + 10);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.fillRoundRect(wpmPlusX_, wpmY_, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    canvas.drawString("+", wpmPlusX_ + 20, wpmY_ + 10);

    if (resultShown_) {
      canvas.setTextColor(lastCorrect_ ? Theme::COL_OK : Theme::COL_ERR);
      canvas.setTextSize(Theme::TXT_BODY);
      String msg = lastCorrect_ ? ("Corretto! Era: " + sequence_)
                                 : ("Non proprio: era " + sequence_ + ", hai scritto " + buf_);
      canvas.drawString(msg, 20, 380);
    }
  }

  void drawAssist(M5Canvas &canvas) {
    pumpAssist();

    // riga 1: avvia/ferma, sorgente, modo tono
    canvas.fillRoundRect(aStartX_, aRowY_, 160, 44, 8, assistOn_ ? Theme::COL_OK : Theme::COL_ACCENT);
    canvas.setTextColor(Theme::COL_BG);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.drawString(assistOn_ ? "Ferma" : "Avvia", aStartX_ + 40, aRowY_ + 12);

    bool wifiSrc = (cwassist::source() == cwassist::SRC_WIFI);
    canvas.fillRoundRect(aSrcX_, aRowY_, aSrcW_, 44, 8, Theme::COL_SIDEBAR_BG);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString(wifiSrc ? "Sorgente: 705 (WiFi)" : "Sorgente: microfono", aSrcX_ + 10, aRowY_ + 12);

    canvas.fillRoundRect(aToneX_, aRowY_, aToneW_, 44, 8, Theme::COL_SIDEBAR_BG);
    canvas.setTextColor(Theme::COL_TEXT);
    const char *toneLabels[3] = {"Tono: fisso", "Tono: vicino", "Tono: auto"};
    canvas.drawString(toneLabels[decoder_.toneMode() % 3], aToneX_ + 10, aRowY_ + 12);

    // riga 2: sensibilita', WPM stimato, pulisci
    int y2 = aRowY_ + 56;
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Sensibilita'", aSensMinusX_, y2 - 20);
    canvas.fillRoundRect(aSensMinusX_, y2, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("-", aSensMinusX_ + 20, y2 + 10);
    canvas.drawString(String(decoder_.sens()), aSensMinusX_ + 60, y2 + 10);
    canvas.fillRoundRect(aSensPlusX_ + 70, y2, 50, 40, 6, Theme::COL_SIDEBAR_BG);
    canvas.drawString("+", aSensPlusX_ + 90, y2 + 10);

    String info = "WPM: " + String((int) (decoder_.wpm() + 0.5f)) +
                  "   Tono: " + String((int) decoder_.toneHz()) + " Hz";
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString(info, aInfoX_, y2 + 10);

    canvas.fillRoundRect(aClearX_, y2, 140, 40, 6, Theme::COL_SIDEBAR_BG);
    canvas.setTextColor(Theme::COL_TEXT);
    canvas.drawString("Pulisci testo", aClearX_ + 10, y2 + 10);

    // stato collegamento (solo rilevante per la sorgente WiFi)
    canvas.setTextSize(Theme::TXT_SMALL);
    if (wifiSrc) {
      bool connected = radio_ && radio_->isConnected();
      canvas.setTextColor(connected ? Theme::COL_OK : Theme::COL_WARN);
      canvas.drawString(connected ? "IC-705 collegata - audio in arrivo via WiFi"
                                   : "IC-705 non collegata (vedi Settaggi) - niente audio",
                         20, aRowY_ + 112);
    } else {
      canvas.setTextColor(Theme::COL_TEXT_DIM);
      canvas.drawString("Microfono del Tab5 - *** guadagno/livelli da verificare sul hardware reale ***",
                         20, aRowY_ + 112);
    }

    // testo decodificato, a scorrimento (ultime righe che entrano nell'area)
    canvas.setTextColor(Theme::COL_RX);
    canvas.setTextSize(Theme::TXT_BODY);
    drawWrapped(canvas, assistText_, 20, aRowY_ + 150, canvas.width() - 40, 8);
  }

  // Scorre il testo lungo su più righe, mostrando solo le ultime "maxLines"
  // che entrano a partire da y (taglio semplice per larghezza in pixel).
  void drawWrapped(M5Canvas &canvas, const String &txt, int x, int y, int maxW, int maxLines) {
    const int charW = Theme::charW(canvas); // v1.90: misurata sul font reale (prima stima fissa a 11 px)
    int perLine = max(10, maxW / charW);
    int n = txt.length();
    int start = max(0, n - perLine * maxLines);
    String shown = txt.substring(start);
    int line = 0;
    int i = 0;
    while (i < (int) shown.length() && line < maxLines) {
      int take = min((int) shown.length() - i, perLine);
      canvas.drawString(shown.substring(i, i + take), x, y + line * 26);
      i += take;
      line++;
    }
  }

  void pumpAssist() {
    if (!assistOn_) return;
    if (!decoderInit_) { decoder_.begin(8000.0f, 600.0f, wpm_); decoderInit_ = true; }
    int16_t buf[256];
    int n;
    while ((n = cwassist::pull(buf, sizeof(buf) / sizeof(buf[0]))) > 0) {
      decoder_.process(buf, n);
    }
    char out[64];
    int k = decoder_.read(out, sizeof(out) - 1);
    if (k > 0) {
      out[k] = 0;
      assistText_ += out;
      if (assistText_.length() > ASSIST_TEXT_MAX)
        assistText_ = assistText_.substring(assistText_.length() - ASSIST_TEXT_MAX);
    }
  }

  void toggleAssist() {
    if (assistOn_) { cwassist::stop(); assistOn_ = false; return; }
    if (!decoderInit_) { decoder_.begin(8000.0f, 600.0f, wpm_); decoderInit_ = true; }
    assistOn_ = cwassist::start(cwassist::source());
  }

  void toggleSource() {
    cwassist::Source next = (cwassist::source() == cwassist::SRC_WIFI) ? cwassist::SRC_MIC : cwassist::SRC_WIFI;
    if (assistOn_) assistOn_ = cwassist::start(next); // cambia sorgente "a caldo"
    else cwassist::setSource(next); // solo memorizzata, l'hardware parte al prossimo Avvia
  }

  void cycleToneMode() {
    int m = (decoder_.toneMode() + 1) % 3;
    decoder_.setToneMode(m);
  }

  void adjSens(int d) {
    decoder_.setSens(decoder_.sens() + d);
  }

  void playSequence() {
    sequence_ = generateSequence(5);
    resultShown_ = false;
    for (size_t i = 0; i < sequence_.length(); i++) {
      playMorseChar(sequence_[i]);
      delay(unitMs() * 3); // pausa tra lettere
    }
  }

  String generateSequence(int len) {
    String set = String(kKochOrder).substring(0, kochLevel_);
    String out;
    for (int i = 0; i < len; i++) out += set[(size_t) random(0, set.length())];
    return out;
  }

  int unitMs() { return 1200 / wpm_; } // durata del punto, standard PARIS

  void playMorseChar(char c) {
    const char *pattern = morsePattern((char) toupper(c));
    if (!pattern) return;
    int unit = unitMs();
    for (int i = 0; pattern[i] != '\0'; i++) {
      int dur = (pattern[i] == '.') ? unit : unit * 3;
      M5.Speaker.tone(600, (uint32_t) dur);
      delay(dur + unit); // tono + pausa tra elementi
    }
  }

  static const char *morsePattern(char c) {
    switch (c) {
      case 'A': return ".-";     case 'B': return "-...";
      case 'C': return "-.-.";   case 'D': return "-..";
      case 'E': return ".";      case 'F': return "..-.";
      case 'G': return "--.";    case 'H': return "....";
      case 'I': return "..";     case 'J': return ".---";
      case 'K': return "-.-";    case 'L': return ".-..";
      case 'M': return "--";     case 'N': return "-.";
      case 'O': return "---";    case 'P': return ".--.";
      case 'Q': return "--.-";   case 'R': return ".-.";
      case 'S': return "...";    case 'T': return "-";
      case 'U': return "..-";    case 'V': return "...-";
      case 'W': return ".--";    case 'X': return "-..-";
      case 'Y': return "-.--";   case 'Z': return "--..";
      case '0': return "-----";  case '1': return ".----";
      case '2': return "..---";  case '3': return "...--";
      case '4': return "....-";  case '5': return ".....";
      case '6': return "-....";  case '7': return "--...";
      case '8': return "---..";  case '9': return "----.";
      case '.': return ".-.-.-"; case ',': return "--..--";
      case '?': return "..--..";  case '/': return "-..-.";
      default: return nullptr;
    }
  }

  void checkAnswer() {
    editing_ = false;
    TextInput::setTextEntryMode(false);
    lastCorrect_ = buf_.equalsIgnoreCase(sequence_);
    resultShown_ = true;
    if (lastCorrect_) {
      streak_++;
      if (streak_ >= 3 && kochLevel_ < (int) strlen(kKochOrder)) {
        kochLevel_++;
        streak_ = 0;
      }
    } else {
      streak_ = 0;
    }
  }
};
