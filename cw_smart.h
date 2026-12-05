// cw_smart.h - v2.1x: riconoscimento nominativi/parole chiave nel testo
// decodificato dal CW Assist ("evidenza dei nominativi") e sistema di macro
// di risposta, comprese le macro intelligenti (motore cwactx_core.h) -
// PORTATO da cwassist.h della Cardputer (isCallsign/isMyCall/callLike/
// isRst/colorCall/colorRst/colorAttr/hamming1/callVote/reinforceDx/
// wordDone/buildMacro/sendMacro/loadMacros), richiesto esplicitamente
// dall'utente.
//
// Differenza rispetto al Cardputer: li' il testo decodificato viveva in un
// buffer circolare fisso (tl[]/ta[], RAM limitata dell'ESP32 "classico");
// qui il Tab5 (32MB PSRAM) usa gia' una semplice String (assistText_, vedi
// panel_cw.h) - si tiene quindi una seconda String "parallela" (attrText_)
// con un carattere di attributo per ogni carattere di testo, stessi codici
// dell'originale: '0' niente, '2' carattere non riconosciuto, '3' prosegno,
// '4' nominativo, '5' RST, '6' parola chiave, '7' informazione (NAME/QTH/...).
// Troncamento/azzeramento di assistText_ va sempre rispecchiato su
// attrText_ (stessa lunghezza, stesso momento) - vedi panel_cw.h::pumpAssist().
#pragma once
#include <Arduino.h>
#include <SD.h>
#include <ctype.h>
#include "cwactx_core.h"
#include "cw_split.h"   // v2.39: parole attaccate (CQCQDEIU1OLR -> CQ CQ DE IU1OLR)
#include "config.h"

class CwSmart {
public:
  // Chiamato una volta da onEnter()/costruttore del pannello.
  void begin(OlrConfig *cfg) {
    cfg_ = cfg;
    loadMacros();
  }

  void reset() {
    cwactx::reset(qc_);
    dxCall_ = "";
    prevCall_ = "";
    for (int i = 0; i < NCAND; i++) { cands_[i].call = ""; cands_[i].score = 0; }
    prevWord_ = ""; prev2Word_ = "";
    wordBuf_ = "";
    infoLabel_ = "";
    expectVal_ = 0;
  }

  const cwactx::Ctx &ctx() const { return qc_; }
  const String &dxCall() const { return dxCall_; }
  void setDxCall(String s) {   // correzione manuale ("Correggi DX")
    s.trim(); s.toUpperCase();
    if (!s.length()) return;
    reinforceDx(s);
  }

  // Da chiamare un carattere alla volta, nello stesso ordine in cui arriva
  // dal decoder CW (pumpAssist()) - aggiorna testo e attributi in parallelo
  // e riconosce le parole non appena finiscono (spazio/a capo). PORTATO da
  // addRx() di cwassist.h, adattato a String invece del buffer circolare.
  void feedChar(char c, String &text, String &attr) {
    if (c == '<') proOpen_ = true;   // dentro un prosegno (es. <SK>): resta cosi' fino al '>'
    uint8_t a = proOpen_ ? 3 : (c == '*' ? 2 : 0);
    if (c == ' ' || c == '\n') {
      wordDone(text, attr);
    } else {
      if (wordBuf_.length() == 0) wordStart_ = text.length();
      if (wordBuf_.length() < 23) wordBuf_ += c;
    }
    bool skipDupSpace = (c == ' ' && text.length() && (text[text.length() - 1] == ' ' || text[text.length() - 1] == '\n'));
    if (!skipDupSpace) {
      text += c;
      attr += (char) ('0' + a);
    }
    if (c == '>') proOpen_ = false;
  }

  // ---- proposta della macro successiva (dal contesto del QSO), da
  // richiamare periodicamente (ogni ~150ms va bene, PORTATO da ctxUpdate())
  void updateProposal(bool txIdle, uint32_t lastRxCharMs, uint32_t txLastEndMs) {
    uint32_t now = millis();
    if (now - lastCtxCheckMs_ < 150) return;
    lastCtxCheckMs_ = now;
    propId_ = cwactx::propose(qc_, now, lastRxCharMs, txLastEndMs, txIdle);
    if (qc_.ver != lastCtxVer_) { lastCtxVer_ = qc_.ver; manualSel_ = 0; }
  }
  int proposedMacro() const { return propId_; }
  int activeMacro() const { return manualSel_ ? manualSel_ : propId_; }
  void cycleMacro() { int cur = activeMacro(); manualSel_ = cur % 5 + 1; }
  void selectMacro(int n) { manualSel_ = (n == activeMacro()) ? 0 : n; }   // tocco diretto su una macro: la seleziona (o torna alla proposta se gia' attiva)

  // Costruisce il testo della macro n (1..5). false = manca qualcosa (err spiega cosa).
  bool buildMacro(int n, String &out, const char **err) {
    out = ""; builtInfoMask_ = 0;
    if (err) *err = "";
    if (n < 1 || n > 5) return false;
    if (qc_.tAgain && qc_.lastMacro == n && lastTxText_.length()) { out = lastTxText_; return true; }   // "AGN": ripete identica
    cwactx::MacroVals v;
    String me = cfg_ ? cfg_->callsign : "";
    if (!me.length()) me = "NOCALL";
    v.me = me.c_str();
    v.dx = dxCall_.c_str();
    v.rst = rst_.length() ? rst_.c_str() : "599";
    String potaRef = cfg_ ? cfg_->myPota : "";
    bool contest = cfg_ ? cfg_->logContest : false;
    String tag = cqModeTag(contest, potaRef, sotaRef_);
    v.tag = tag.c_str();
    v.greet = qc_.greet;
    v.his = qc_.hisName;
    char exch[32] = "";
    if (contest) snprintf(exch, sizeof(exch), "%03d", cfg_ ? cfg_->contestSerial : 1);
    else if (potaRef.length() && sotaRef_.length()) snprintf(exch, sizeof(exch), "POTA %s SOTA %s", potaRef.c_str(), sotaRef_.c_str());
    else if (potaRef.length()) snprintf(exch, sizeof(exch), "%s", potaRef.c_str());
    else if (sotaRef_.length()) snprintf(exch, sizeof(exch), "%s", sotaRef_.c_str());
    v.exch = exch;
    v.name = name_.c_str(); v.qth = qth_.c_str(); v.rig = rig_.c_str(); v.ant = ant_.c_str(); v.pwr = pwr_.c_str();
    v.potaRef = potaRef.c_str(); v.sotaRef = sotaRef_.c_str();
    char ser[8]; snprintf(ser, sizeof(ser), "%03d", cfg_ ? cfg_->contestSerial : 1);
    v.ser = ser;
    char info[100] = "";
    bool isNormal = !contest && !potaRef.length() && !sotaRef_.length();
    if (macroTpl_[n].indexOf("{INFO}") >= 0 || macroTpl_[n].indexOf("{info}") >= 0) {
      uint8_t have = (name_.length() ? cwactx::IB_NAME : 0) | (qth_.length() ? cwactx::IB_QTH : 0) |
                     (rig_.length() ? cwactx::IB_RIG : 0) | (ant_.length() ? cwactx::IB_ANT : 0) | (pwr_.length() ? cwactx::IB_PWR : 0);
      uint8_t m = cwactx::infoWanted(qc_, isNormal, have);
      int k = 0;
      auto add = [&](uint8_t bit, const char *lab, const String &val) {
        if ((m & bit) && val.length()) k += snprintf(info + k, sizeof(info) - k, "%s%s %s", k ? " " : "", lab, val.c_str());
      };
      add(cwactx::IB_NAME, "NAME", name_); add(cwactx::IB_QTH, "QTH", qth_); add(cwactx::IB_RIG, "RIG", rig_);
      add(cwactx::IB_ANT, "ANT", ant_); add(cwactx::IB_PWR, "PWR", pwr_);
      builtInfoMask_ = m;
    }
    v.info = info;
    char buf[160];
    if (!cwactx::expandMacro(macroTpl_[n].c_str(), v, buf, sizeof(buf), err)) return false;
    out = buf;
    return true;
  }
  // Da chiamare DOPO aver accodato il testo al motore di TX (CwTxEngine::
  // submit()): aggiorna il contesto del QSO e ricorda il testo per "AGN".
  void onSent(int macroNumOrZero, const String &sentText) {
    cwactx::onTx(qc_, macroNumOrZero);
    if (macroNumOrZero) { cwactx::onTxInfo(qc_, builtInfoMask_); lastTxText_ = sentText; }
  }

  // ---- impostazioni QSO (dati per le macro) - persistiti in OlrConfig
  // tranne RIG/ANT (nessun campo gia' esistente adatto: qui restano solo in
  // RAM per ora, si possono aggiungere a config.h in seguito se servono
  // persistenti - *** da verificare se l'utente le vuole salvate ***).
  String &name() { return name_; }
  String &qth() { return qth_; }
  String &rig() { return rig_; }
  String &ant() { return ant_; }
  String &pwr() { return pwr_; }
  String &rst() { return rst_; }
  String &sotaRef() { return sotaRef_; }

  // template delle macro 1..5, modificabili dall'utente (si salvano con saveMacros())
  String &macroTemplate(int n) { return macroTpl_[n]; }
  void saveMacros() {
    if (!SD.exists("/OLR_TAB5")) SD.mkdir("/OLR_TAB5");
    SD.mkdir("/OLR_TAB5/CWASSIST");
    File f = SD.open("/OLR_TAB5/CWASSIST/macros.txt", FILE_WRITE);
    if (!f) return;
    f.print("# Macro di CW Assist. Una riga per macro: numero=testo\n");
    f.print("# Segnaposto: {ME} mio nominativo  {DX} nominativo dell'altro  {RST} rapporto che invio\n");
    f.print("#  {TAG} POTA/SOTA/TEST  {GREET} saluto uguale al suo (GM/GA/GE/GN)  {HIS} suo nome (se sentito)\n");
    f.print("#  {EXCH} riferimento POTA/SOTA o numero di serie del contest  {INFO} NAME/QTH/RIG/ANT/PWR scelti da soli\n");
    f.print("#  {NAME} {QTH} {RIG} {ANT} {PWR} {POTAREF} {SOTAREF} {SER} i dati singoli della scheda Assist\n");
    f.print("# Un segnaposto vuoto non lascia spazi. Cancella il file per ripristinare i modelli predefiniti.\n");
    for (int i = 1; i <= 5; i++) f.printf("%d=%s\n", i, macroTpl_[i].c_str());
    f.close();
  }

private:
  OlrConfig *cfg_ = nullptr;
  cwactx::Ctx qc_ = {};

  // ---- riconoscimento parole/nominativi
  String wordBuf_;
  uint32_t wordStart_ = 0;
  String prevWord_, prev2Word_;
  String dxCall_, prevCall_;
  uint32_t dxMs_ = 0;
  struct CallCand { String call; int score = 0; uint32_t ms = 0; };
  static const int NCAND = 8;
  CallCand cands_[NCAND];
  String infoLabel_;
  int expectVal_ = 0;
  bool proOpen_ = false;

  // ---- macro / proposta
  int propId_ = 0, manualSel_ = 0;
  uint32_t lastCtxVer_ = 0, lastCtxCheckMs_ = 0;
  String lastTxText_;
  uint8_t builtInfoMask_ = 0;
  String macroTpl_[6];

  // ---- dati QSO per le macro (vedi Impostazioni -> "Dati per le macro CW")
  String name_, qth_, rig_, ant_, pwr_, rst_ = "599", sotaRef_;

  static const char *defaultMacro(int i) {
    static const char *const M[6] = {
        "",
        "CQ {TAG} CQ DE {ME} {ME} K",
        "{DX} DE {ME} {ME} K",
        "{DX} {GREET} {HIS} UR RST {RST} {RST} {EXCH} {INFO} K",
        "{DX} TU 73 DE {ME} <SK>",
        "QRZ? DE {ME} {ME} K",
    };
    return (i >= 0 && i <= 5) ? M[i] : "";
  }
  static String cqModeTag(bool contest, const String &potaRef, const String &sotaRef) {
    if (contest) return "TEST";
    String t = "";
    if (potaRef.length()) t += "POTA";
    if (sotaRef.length()) { if (t.length()) t += " "; t += "SOTA"; }
    return t;
  }
  void loadMacros() {
    for (int i = 1; i <= 5; i++) macroTpl_[i] = defaultMacro(i);
    const char *path = "/OLR_TAB5/CWASSIST/macros.txt";
    if (!SD.exists(path)) { saveMacros(); return; }
    File f = SD.open(path, FILE_READ);
    if (!f) return;
    while (f.available()) {
      String l = f.readStringUntil('\n');
      l.trim();
      if (!l.length() || l[0] == '#') continue;
      int eq = l.indexOf('=');
      if (eq != 1) continue;
      int n = l[0] - '0';
      if (n < 1 || n > 5) continue;
      String t = l.substring(2);
      t.trim();
      if (t.length()) macroTpl_[n] = t;
    }
    f.close();
  }

  // ---------------- riconoscimento dei nominativi (PORTATO da cwassist.h) ----------------
  // 04/12/2026: un locatore Maidenhead (JN35AB: 2 lettere A-R, 2 cifre, 2 lettere A-X,
  // oppure la forma corta JN35) ha la stessa "forma" di un nominativo (lettere-cifre-
  // lettere) e veniva votato come nominativo, sostituendo quello vero. Va escluso a monte.
  static bool isLocator(const String &w) {
    int n = w.length();
    if (n != 4 && n != 6 && n != 8) return false;
    auto up = [](char c) { return (c >= 'a' && c <= 'z') ? (char) (c - 32) : c; };
    if (up(w[0]) < 'A' || up(w[0]) > 'R' || up(w[1]) < 'A' || up(w[1]) > 'R') return false;
    if (!isdigit((unsigned char) w[2]) || !isdigit((unsigned char) w[3])) return false;
    if (n >= 6 && (up(w[4]) < 'A' || up(w[4]) > 'X' || up(w[5]) < 'A' || up(w[5]) > 'X')) return false;
    if (n == 8 && (!isdigit((unsigned char) w[6]) || !isdigit((unsigned char) w[7]))) return false;
    return true;
  }
  static bool isCallsign(const String &wIn) {
    if (isLocator(wIn)) return false;
    char b[24];
    strncpy(b, wIn.c_str(), sizeof(b) - 1);
    b[sizeof(b) - 1] = 0;
    char *base = b;
    char *parts[4];
    int np = 0;
    for (char *t = strtok(b, "/"); t && np < 4; t = strtok(nullptr, "/")) parts[np++] = t;
    if (np == 0) return false;
    for (int i = 1; i < np; i++) if (strlen(parts[i]) > strlen(base)) base = parts[i];
    if (np == 1) base = parts[0];
    int n = strlen(base);
    if (n < 3 || n > 8) return false;
    int ld = -1, digits = 0;
    for (int i = 0; i < n; i++) {
      if (!isalnum((unsigned char) base[i])) return false;
      if (isdigit((unsigned char) base[i])) { ld = i; digits++; }
    }
    if (ld < 1 || digits > 2) return false;
    int suf = n - ld - 1;
    if (suf < 1 || suf > 4) return false;
    for (int i = ld + 1; i < n; i++) if (!isalpha((unsigned char) base[i])) return false;
    int letters = 0;
    for (int i = 0; i < ld; i++) if (isalpha((unsigned char) base[i])) letters++;
    if (letters == 0 || ld > 3) return false;
    return true;
  }
  bool isMyCall(const String &w) const {
    if (!cfg_ || !cfg_->callsign.length()) return false;
    String me = cfg_->callsign;
    int sl = me.indexOf('/');
    if (sl >= 0) me = me.substring(0, sl);
    return w.indexOf(me) >= 0;
  }
  static bool callLike(const String &w) {
    int n = w.length(), d = 0, l = 0;
    if (n < 3 || n > 10) return false;
    if (isLocator(w)) return false;   // 04/12/2026: JN35AB non e' un nominativo
    for (int i = 0; i < n; i++) {
      char c = w[i];
      if (isdigit((unsigned char) c)) d++;
      else if (isalpha((unsigned char) c)) l++;
      else if (c != '/') return false;
    }
    if (!d || !l) return false;
    static const char *const no[] = {"5NN", "599", "579", "559", "589", "569", "73", "88", "IC705", "QMX", "5W", "10W", "TU5NN"};
    for (auto x : no) if (w == x) return false;
    return true;
  }
  static bool isRst(const String &w) {
    if (w.length() != 3) return false;
    if (w[0] < '1' || w[0] > '5') return false;
    for (int i = 1; i < 3; i++) if (!isdigit((unsigned char) w[i]) && w[i] != 'N') return false;
    return true;
  }
  static int hamming1(const String &a, const String &b) {
    if (a.length() != b.length()) return 0;
    int d = 0;
    for (size_t i = 0; i < a.length(); i++) if (a[i] != b[i]) d++;
    return d == 1;
  }
  void callVote(const String &c, int pts) {
    if (isMyCall(c)) return;
    uint32_t now = millis();
    int idx = -1;
    for (int i = 0; i < NCAND; i++) if (cands_[i].call.length() && cands_[i].call == c) idx = i;
    if (idx < 0) {
      bool merged = false;
      for (int i = 0; i < NCAND; i++) {
        if (cands_[i].call.length() && hamming1(cands_[i].call, c) && cands_[i].score > pts) {
          cands_[i].score += pts / 2 + 1; cands_[i].ms = now; idx = i; merged = true; break;
        }
      }
      if (!merged) {
        int worst = 0;
        for (int i = 0; i < NCAND; i++) {
          if (!cands_[i].call.length()) { worst = i; break; }
          if (cands_[i].score < cands_[worst].score || (cands_[i].score == cands_[worst].score && cands_[i].ms < cands_[worst].ms)) worst = i;
        }
        idx = worst;
        cands_[idx].call = c;
        cands_[idx].score = 0;
        cands_[idx].score += pts;
        cands_[idx].ms = now;
      }
    } else {
      cands_[idx].score += pts;
      cands_[idx].ms = now;
    }
    int best = -1;
    for (int i = 0; i < NCAND; i++) {
      if (!cands_[i].call.length() || now - cands_[i].ms > 180000) continue;
      if (best < 0 || cands_[i].score > cands_[best].score || (cands_[i].score == cands_[best].score && cands_[i].ms > cands_[best].ms)) best = i;
    }
    if (best >= 0 && dxCall_ != cands_[best].call) {
      prevCall_ = dxCall_;
      dxCall_ = cands_[best].call;
    }
    dxMs_ = now;
  }
  // correzione manuale ("Correggi DX"): vince per 3 minuti.
  void reinforceDx(const String &c) {
    int idx = -1;
    for (int i = 0; i < NCAND; i++) if (cands_[i].call.length() && cands_[i].call == c) idx = i;
    if (idx < 0) {
      int worst = 0;
      for (int i = 0; i < NCAND; i++) {
        if (!cands_[i].call.length()) { worst = i; break; }
        if (cands_[i].score < cands_[worst].score) worst = i;
      }
      idx = worst;
      cands_[idx].call = c;
      cands_[idx].score = 0;
    }
    cands_[idx].score = 50;
    cands_[idx].ms = millis();
    if (dxCall_ != c) prevCall_ = dxCall_;
    dxCall_ = c;
    dxMs_ = millis();
  }
  static void colorSpan(String &attr, uint32_t from, uint32_t to, char code) {
    for (uint32_t p = from; p < to && p < attr.length(); p++) if (attr[p] == '0') attr[p] = code;
  }
  // v2.39: a fine parola si prova prima a dividere le parole attaccate (cw_split.h):
  // se conviene, si inseriscono gli spazi nel testo (e negli attributi) e ogni pezzo viene
  // riconosciuto per conto suo, come se fosse arrivato separato.
  void wordDone(String &text, String &attr) {
    if (wordBuf_.length() == 0) return;
    String w = wordBuf_;
    wordBuf_ = "";
    uint32_t start = wordStart_;
    uint32_t n = w.length();
    // si divide solo se il testo contiene ancora esattamente la parola in fondo
    if (n >= 3 && start + n == text.length() && attr.length() == text.length() && text.substring(start) == w) {
      String me = cfg_ ? cfg_->callsign : String("");
      int sl = me.indexOf('/');
      if (sl >= 0) me = me.substring(0, sl);
      me.toUpperCase();
      int cuts[cwsplit::MAXW];
      int k = cwsplit::split(w.c_str(), me.c_str(), cuts, cwsplit::MAXW - 1);
      if (k > 0) {
        String nt = text.substring(0, start), na = attr.substring(0, start);
        for (int i = 0; i <= k; i++) {
          int a = (i == 0) ? 0 : cuts[i - 1];
          int b = (i == k) ? (int) n : cuts[i];
          if (i > 0) { nt += ' '; na += '0'; }
          nt += w.substring(a, b);
          na += attr.substring(start + a, start + b);
        }
        text = nt; attr = na;
        uint32_t pos = start;
        for (int i = 0; i <= k; i++) {
          int a = (i == 0) ? 0 : cuts[i - 1];
          int b = (i == k) ? (int) n : cuts[i];
          processWord(w.substring(a, b), pos, pos + (b - a), attr);
          pos += (b - a) + 1;
        }
        return;
      }
    }
    processWord(w, start, text.length(), attr);
  }

  // PORTATO da wordDone() di cwassist.h (v2.39: la parola arriva gia' isolata, con
  // posizione di inizio/fine nel testo).
  void processWord(String w, uint32_t start, uint32_t tlen, String &attr) {
    int n = w.length();
    uint32_t cstart = start;
    bool afterDe = (prevWord_ == "DE");
    // "DEIK1ABC": DE attaccato al nominativo
    if (n > 5 && w[0] == 'D' && w[1] == 'E' && callLike(w.substring(2))) {
      w = w.substring(2); n -= 2; afterDe = true; cstart = start + 2;
    }
    // "IK1ABCIK1ABC": nominativo ripetuto senza spazio
    bool doubled = false;
    if (n >= 6 && n % 2 == 0 && w.substring(0, n / 2) == w.substring(n / 2)) {
      String h = w.substring(0, n / 2);
      if (callLike(h)) { w = h; doubled = true; }
    }
    bool repeated = callLike(w) && w == prevWord_;
    bool glued = cstart != start;
    int pts = 0;
    if (afterDe && callLike(w)) {
      pts = 4;
      if (isMyCall(glued ? prevWord_ : prev2Word_)) pts = 6;   // "IU1OLR DE IK1ABC": chiama me
    }
    if (doubled || repeated) pts += 3;
    if (!pts && isCallsign(w)) pts = 1;
    char nwBuf[24];
    cwactx::norm(w.c_str(), nwBuf, sizeof(nwBuf));
    String nw = nwBuf;
    cwactx::Kind kind = cwactx::kindOf(nw.c_str());
    bool mine = isMyCall(w);
    if (pts) {
      colorSpan(attr, cstart, tlen, '4');
      callVote(w, pts);
      if (mine) cwactx::onMyCall(qc_, afterDe); else cwactx::onOtherCall(qc_, afterDe);
    } else if (mine) {
      colorSpan(attr, cstart, tlen, '4');
      cwactx::onMyCall(qc_, afterDe);
    } else if (isRst(w)) {
      colorSpan(attr, cstart, tlen, '5');
      cwactx::onRst(qc_, w.c_str());
      expectVal_ = 0;
    } else if (kind != cwactx::K_NONE) {
      colorSpan(attr, cstart, tlen, kind == cwactx::K_INFO ? '7' : '6');
      cwactx::onKeyword(qc_, kind, nw.c_str());
      expectVal_ = (kind == cwactx::K_INFO) ? 2 : 0;
      if (kind == cwactx::K_INFO) infoLabel_ = nw;
    } else if (expectVal_ > 0) {
      if (nw != "IS" && nw != "=") { colorSpan(attr, cstart, tlen, '7'); expectVal_ = 0; cwactx::onInfoValue(qc_, infoLabel_.c_str(), nw.c_str()); }
      cwactx::onKeyword(qc_, cwactx::K_MISC, nw.c_str());
    } else if (nw.length() >= 2) {
      cwactx::onKeyword(qc_, cwactx::K_MISC, nw.c_str());
    }
    prev2Word_ = prevWord_;
    prevWord_ = w;
  }
};
