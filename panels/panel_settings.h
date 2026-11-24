// panel_settings.h - nominativo, locatore, rotazione schermo, reti WiFi (4
// slot, come sul Cardputer), Cluster, collegamento radio (IC-705 via
// WiFi/USB, o da v0.90 QRP Labs QMX/RedCorner via USB - config.radioType),
// luminosita' e standby. Serve anche da esempio di editing testo con
// TextInput (tastiera A164 o virtuale touch, vedi text_input.h).
#pragma once
#include "../panel_base.h"
#include "../theme.h"
#include "../config.h"
#include "../text_input.h"
#include "../radio_icom705_link.h"
#include "../radio_qmx_link.h"
#include "../wifi_mgr.h"

class SettingsPanel : public Panel {
public:
  // radioIcom/radioQmx: entrambi gli oggetti radio concreti (uno per
  // tipo), SEMPRE gli stessi due del .ino - radioType (v0.90) decide solo
  // quale dei due questo pannello collega/scollega/mostra come attivo.
  SettingsPanel(OlrConfig &cfg, Icom705Link *radioIcom, QmxLink *radioQmx)
    : cfg_(cfg), radio_(radioIcom), radioQmx_(radioQmx) {}

  const char *name() const override { return "Settaggi"; }

  void onEnter() override { editingField_ = -1; }
  void onExit() override {
    if (editingField_ >= 0) commitEdit();
    configSave(cfg_);
  }

  void draw(M5Canvas &canvas) override {
    canvas.fillScreen(Theme::COL_PANEL_BG);
    canvas.setTextColor(Theme::COL_ACCENT);
    canvas.setTextSize(Theme::TXT_TITLE);
    canvas.drawString("Settaggi", 40, 30);

    int y = 100;
    drawField(canvas, 0, "Nominativo", cfg_.callsign, y); y += rowH_;
    drawField(canvas, 1, "Locatore",   cfg_.locator,  y); y += rowH_;
    drawRotationField(canvas, y); y += rowH_;
    drawUtcOffsetField(canvas, y); y += rowH_;
    for (int i = 0; i < OlrConfig::MAX_WIFI_SLOTS; i++) {
      String label = "WiFi " + String(i + 1) + " SSID";
      drawField(canvas, 10 + i, label.c_str(), cfg_.wifi[i].ssid, y);
      y += rowH_;
    }
    drawField(canvas, 20, "Cluster host", cfg_.clusterHost, y); y += rowH_;
    drawField(canvas, 21, "Cluster porta", String(cfg_.clusterPort), y); y += rowH_;
    drawField(canvas, 22, "Quota stazione (m)", String(cfg_.stationAltM), y); y += rowH_;
    // v1.5x: URL opzionale per il backup automatico del log (vedi log_backup.h) -
    // vuoto (default) = upload disattivato, resta comunque sempre attiva la copia
    // locale su SD in /OLR_TAB5/LOG_BACKUP/, che non ha bisogno di nessun campo qui.
    drawField(canvas, 25, "Backup log (URL, vuoto=OFF)", cfg_.logBackupUrl, y); y += rowH_;

    y += 10;
    static const char *radioTypeNames[3] = {"IC-705", "QRP Labs QMX", "RedCorner (uSDX+)"};
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString(String("--- Radio: ") + radioTypeNames[cfg_.radioType % 3] + " ---", 40, y); y += 36;
    drawRadioTypeField(canvas, y); y += rowH_;
    if (cfg_.radioType == 0) { // Solo IC-705 ha WiFi/Remote - QMX/RedCorner sono solo USB
      drawRadioModeField(canvas, y); y += rowH_;
      if (cfg_.radioMode != 2) { // 2 = USB: rete/IP non servono
        drawField(canvas, 31, "Rete del 705 (SSID)", cfg_.radioSsid, y); y += rowH_;
        drawField(canvas, 32, "Password rete", cfg_.radioWpass.length() ? "********" : "", y); y += rowH_;
        if (cfg_.radioMode == 1) { // Rete di casa/hotspot: serve l'IP
          drawField(canvas, 33, "IP radio", cfg_.radioIp, y); y += rowH_;
        }
      }
      drawField(canvas, 34, "Utente radio (Remote)", cfg_.radioUser, y); y += rowH_;
      drawField(canvas, 35, "Password radio", cfg_.radioPass.length() ? "********" : "", y); y += rowH_;
    } else {
      yModeRow_ = yField31_ = yField32_ = yField33_ = yField34_ = yField35_ = -1; // niente da toccare qui
    }
    drawConnectRow(canvas, y); y += rowH_;

    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.setTextSize(Theme::TXT_SMALL);
    canvas.drawString("Tocca un campo per modificarlo. Invio = conferma, Esc = annulla.",
                       40, y + 16);
  }

  void onTouch(int x, int y) override {
    if (editingField_ >= 0) { commitEdit(); return; }
    int row = (y - 100) / rowH_;
    if (row == 2) { cycleRotation(); return; }
    if (row == 3) { cycleUtcOffset(); return; }
    if (row >= 0 && row <= 11) {
      int fieldId = rowFieldId(row);
      if (fieldId >= 0) startEdit(fieldId);
      return;
    }
    // Oltre la riga 10 (Quota stazione) c'e' la sezione radio, le cui righe
    // si spostano secondo radioMode: confrontiamo la y reale.
    onTouchRadioSection(y);
  }

  void onKey(const KeyEvent &ev) override {
    if (editingField_ < 0) return;
    switch (ev.action) {
      case KeyAction::Enter: commitEdit(); break;
      case KeyAction::Esc: cancelEdit(); break;
      case KeyAction::Backspace:
        if (buf_.length() > 0) buf_.remove(buf_.length() - 1);
        break;
      case KeyAction::Char:
        buf_ += ev.ch;
        break;
      default: break;
    }
  }

private:
  OlrConfig &cfg_;
  Icom705Link *radio_;
  QmxLink *radioQmx_;
  int editingField_ = -1;
  String buf_;
  static constexpr int rowH_ = 56;

  // Righe in ordine di disegno: 0=nominativo,1=locatore,2=rotazione,
  // 3=fuso orario locale (novità v0.83, per la barra di stato),
  // 4..7=wifi,8=cluster host,9=cluster porta,10=quota stazione (novità
  // v0.84, per il modulo Satelliti),11=URL backup log (novità v1.5x), poi
  // radio modo/ssid/wpass/ (ip solo se modo Rete)/utente/password/connetti.
  // Per via dei campi che appaiono/scompaiono secondo radioMode, il tocco
  // e' instradato per fieldId invece di ricalcolare l'indice di riga esatto:
  // vedi drawField/drawRadioModeField/drawConnectRow, che memorizzano la y
  // di ciascun campo cliccabile.
  int rowFieldId(int row) {
    if (row == 0) return 0;
    if (row == 1) return 1;
    if (row >= 4 && row <= 7) return 10 + (row - 4);
    if (row == 8) return 20;
    if (row == 9) return 21;
    if (row == 10) return 22;
    if (row == 11) return 25;
    return -1; // righe radio: gestite da hitRow_ (vedi draw*)
  }

  // y di inizio di ogni riga cliccabile della sezione radio, aggiornato a
  // ogni draw() cosi' onTouch() puo' confrontare la y toccata.
  int yTypeRow_ = -1, yModeRow_ = -1, yField31_ = -1, yField32_ = -1, yField33_ = -1,
      yField34_ = -1, yField35_ = -1, yConnectRow_ = -1;

  String *fieldRef(int fieldId) {
    if (fieldId == 0) return &cfg_.callsign;
    if (fieldId == 1) return &cfg_.locator;
    if (fieldId >= 10 && fieldId < 10 + OlrConfig::MAX_WIFI_SLOTS)
      return &cfg_.wifi[fieldId - 10].ssid;
    if (fieldId == 20) return &cfg_.clusterHost;
    if (fieldId == 25) return &cfg_.logBackupUrl;
    if (fieldId == 31) return &cfg_.radioSsid;
    if (fieldId == 32) return &cfg_.radioWpass;
    if (fieldId == 33) return &cfg_.radioIp;
    if (fieldId == 34) return &cfg_.radioUser;
    if (fieldId == 35) return &cfg_.radioPass;
    return nullptr; // 21 (porta cluster) e 22 (quota stazione) sono numerici, gestiti a parte
  }

  void startEdit(int fieldId) {
    editingField_ = fieldId;
    if (fieldId == 21) { buf_ = String(cfg_.clusterPort); }
    else if (fieldId == 22) { buf_ = String(cfg_.stationAltM); }
    else {
      String *ref = fieldRef(fieldId);
      if (!ref) { editingField_ = -1; return; }
      buf_ = *ref;
    }
    TextInput::setTextEntryMode(true);
  }

  void commitEdit() {
    if (editingField_ < 0) return;
    if (editingField_ == 21) {
      cfg_.clusterPort = (uint16_t) constrain(buf_.toInt(), 1, 65535);
    } else if (editingField_ == 22) {
      cfg_.stationAltM = (int16_t) constrain(buf_.toInt(), -500, 9000);
    } else {
      String *ref = fieldRef(editingField_);
      if (ref) *ref = buf_;
    }
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
    configSave(cfg_);
  }

  void cancelEdit() {
    editingField_ = -1;
    TextInput::setTextEntryMode(false);
  }

  void cycleRotation() {
    cfg_.rotationMode = (cfg_.rotationMode + 1) % 3;
    configSave(cfg_);
    // L'applicazione effettiva (M5.Display.setRotation + resize canvas,
    // e in modalita' Automatica la lettura dell'IMU) avviene nel loop()
    // principale - vedi OLR_Suite_Tab5.ino / computeRotation().
  }

  void cycleRadioMode() {
    cfg_.radioMode = (cfg_.radioMode + 1) % 3; // 0=AP,1=Rete,2=USB
    configSave(cfg_);
  }

  // Tipo di radio attiva (novità v0.90): 0=IC-705, 1=QMX, 2=RedCorner -
  // vedi config.h. Avvisa il .ino (setActiveRadioType(), dichiarata
  // prima dell'#include di questo file) cosi' Cluster e la barra di
  // stato vedono subito la radio giusta, non solo al prossimo riavvio.
  void cycleRadioType() {
    cfg_.radioType = (cfg_.radioType + 1) % 3;
    configSave(cfg_);
    setActiveRadioType(cfg_.radioType);
  }

  // v1.16: disconnect() -> requestDisconnect() (fotografia/ripristino
  // automatici alla connessione/disconnessione - vedi icomsnap:: in
  // radio_icom705_link.h); se e' gia' in corso un ripristino, il tasto
  // non deve far nulla (si attende che finisca, vedi drawConnectRow()).
  void toggleRadioConnect() {
    if (cfg_.radioType != 0) {   // QMX o RedCorner: stesso motore Kenwood, nessuna config da preparare
      if (!radioQmx_) return;
      if (radioQmx_->busy() || radioQmx_->isConnected()) { radioQmx_->requestDisconnect(); return; }
      radioQmx_->begin();
      return;
    }
    if (!radio_) return;
    if (radio_->disconnecting()) return;
    if (radio_->busy() || radio_->isConnected()) { radio_->requestDisconnect(); return; }
    // Modo "Rete di casa": il collegamento alla radio si aspetta il WiFi
    // di casa gia' acceso (vedi radio_icom705.h, doConnect() fallisce
    // subito altrimenti) - meglio dare una spinta qui invece di aspettare
    // che l'utente riprovi a mano (wifi_mgr.h, v0.82; non blocca).
    if (cfg_.radioMode == 1) WifiMgr::requestReconnect(cfg_, radio_->usesOwnWifiNetwork());
    icom705::Config c = {};
    c.mode = cfg_.radioMode;
    cfg_.radioSsid.toCharArray(c.ssid, sizeof(c.ssid));
    cfg_.radioWpass.toCharArray(c.wpass, sizeof(c.wpass));
    cfg_.radioIp.toCharArray(c.ip, sizeof(c.ip));
    cfg_.radioUser.toCharArray(c.user, sizeof(c.user));
    cfg_.radioPass.toCharArray(c.pass, sizeof(c.pass));
    // Audio di rete per CW Assist: richiesto in automatico in modo WiFi
    // (AP o Rete), inutile in USB (il cavo porta solo CI-V, niente audio).
    c.audio = (cfg_.radioMode != 2) ? 1 : 0;
    radio_->setCivAddr(cfg_.radioCivAddr);
    radio_->setConfig(c);
    radio_->begin();
  }

  void drawField(M5Canvas &canvas, int fieldId, const char *label, const String &value, int y) {
    bool editing = (editingField_ == fieldId);
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString(label, 40, y);

    canvas.setTextColor(editing ? Theme::COL_ACCENT : Theme::COL_TEXT);
    String shown = editing ? (buf_ + "_") : value;
    if (shown.length() == 0) shown = "(vuoto)";
    canvas.drawString(shown, 420, y);

    if (fieldId == 31) yField31_ = y;
    else if (fieldId == 32) yField32_ = y;
    else if (fieldId == 33) yField33_ = y;
    else if (fieldId == 34) yField34_ = y;
    else if (fieldId == 35) yField35_ = y;
  }

  void drawRotationField(M5Canvas &canvas, int y) {
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("Rotazione schermo", 40, y);
    canvas.setTextColor(Theme::COL_TEXT);
    const char *labels[3] = {"Automatica (sensore)", "Orizzontale (bloccata)", "Verticale (bloccata)"};
    canvas.drawString(labels[cfg_.rotationMode % 3], 420, y);
  }

  // Fuso orario locale (novità v0.83): offset fisso in minuti da UTC, usato
  // dalla barra di stato per mostrare l'ora locale accanto a quella UTC.
  // Scelto apposta un offset fisso invece di un fuso IANA vero: niente
  // cambio automatico ora legale/solare (semplificazione dichiarata, come
  // altre di questo progetto) - va aggiornato a mano due volte l'anno dove
  // serve. Passo di 30 minuti per coprire anche i fusi non multipli di 1h.
  void drawUtcOffsetField(M5Canvas &canvas, int y) {
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("Fuso orario locale", 40, y);
    canvas.setTextColor(Theme::COL_TEXT);
    int off = cfg_.utcOffsetMin;
    char buf[24];
    snprintf(buf, sizeof(buf), "UTC%s%d:%02d", off >= 0 ? "+" : "-", abs(off) / 60, abs(off) % 60);
    canvas.drawString(buf, 420, y);
  }

  void cycleUtcOffset() {
    cfg_.utcOffsetMin += 30;
    if (cfg_.utcOffsetMin > 14 * 60) cfg_.utcOffsetMin = -12 * 60; // range UTC-12..UTC+14
    configSave(cfg_);
  }

  // Tipo di radio collegata (novità v0.90): IC-705 (WiFi o USB, CI-V) o
  // QMX/RedCorner (solo USB, CAT Kenwood - stesso motore qmx.h, cambia
  // solo il nome mostrato). La Cardputer ha anche Xiegu G90/X6100, non
  // portati qui (l'utente non li possiede) - vedi config.h.
  void drawRadioTypeField(M5Canvas &canvas, int y) {
    yTypeRow_ = y;
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("Tipo radio", 40, y);
    canvas.setTextColor(Theme::COL_TEXT);
    static const char *labels[3] = {"IC-705", "QRP Labs QMX", "RedCorner (uSDX+)"};
    canvas.drawString(labels[cfg_.radioType % 3], 420, y);
  }

  void drawRadioModeField(M5Canvas &canvas, int y) {
    yModeRow_ = y;
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("Collegamento 705", 40, y);
    canvas.setTextColor(Theme::COL_TEXT);
    const char *labels[3] = {"WiFi: rete del 705 (AP)", "WiFi: rete di casa/hotspot", "Cavo USB"};
    canvas.drawString(labels[cfg_.radioMode % 3], 420, y);
  }

  void drawConnectRow(M5Canvas &canvas, int y) {
    yConnectRow_ = y;
    canvas.setTextSize(Theme::TXT_BODY);
    canvas.setTextColor(Theme::COL_TEXT_DIM);
    canvas.drawString("Radio", 40, y);
    bool kenwood = cfg_.radioType != 0;
    bool connected = kenwood ? (radioQmx_ && radioQmx_->isConnected()) : (radio_ && radio_->isConnected());
    bool busy = (kenwood ? (radioQmx_ && radioQmx_->busy()) : (radio_ && radio_->busy())) && !connected;
    // v1.16: mentre si ripristina la fotografia prima della disconnessione
    // vera (solo IC-705: QMX ripristina in modo sincrono, vedi
    // QmxLink::requestDisconnect()), mostralo invece dello stato normale.
    bool disconnecting = !kenwood && radio_ && radio_->disconnecting();
    canvas.setTextColor(disconnecting ? Theme::COL_WARN : (connected ? Theme::COL_OK : (busy ? Theme::COL_WARN : Theme::COL_TEXT)));
    String txt = "[ COLLEGA ]";
    if (disconnecting) txt = "Ripristino in corso...";
    else if (connected) txt = "COLLEGATA - [ SCOLLEGA ]";
    else if (busy) txt = String(kenwood ? radioQmx_->stateText() : radio_->stateText()) + " - [ ANNULLA ]";
    else if (kenwood && radioQmx_ && radioQmx_->lastError() != 0) txt = String(radioQmx_->errorText()) + " - [ RIPROVA ]";
    else if (!kenwood && radio_ && radio_->lastError() != 0) txt = String(radio_->errorText()) + " - [ RIPROVA ]";
    canvas.drawString(txt, 420, y);
  }

  // onTouch non puo' usare solo "riga fissa" per la sezione radio (i campi
  // 31/32/33 appaiono/scompaiono secondo radioMode, e da v0.90 l'intera
  // sotto-sezione IC-705 secondo radioType): qui confrontiamo la y toccata
  // con quella memorizzata da draw() per ciascun campo.
  void onTouchRadioSection(int y) {
    const int tol = rowH_ / 2;
    auto near = [&](int ry) { return ry >= 0 && abs(y - ry) < tol; };
    if (near(yTypeRow_)) { cycleRadioType(); return; }
    if (near(yModeRow_)) { cycleRadioMode(); return; }
    if (near(yField31_)) { startEdit(31); return; }
    if (near(yField32_)) { startEdit(32); return; }
    if (near(yField33_)) { startEdit(33); return; }
    if (near(yField34_)) { startEdit(34); return; }
    if (near(yField35_)) { startEdit(35); return; }
    if (near(yConnectRow_)) { toggleRadioConnect(); return; }
  }
};
