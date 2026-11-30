// log_backup.h - Backup automatico del log ADIF (NUOVO, v1.5x), su richiesta
// dell'utente - una delle "idee per il futuro" annotate il 20-21/11/2026, scelta il
// 24/11/2026 per essere affrontata prima dell'arrivo del Tab5.
//
// Il Tab5 ha un solo slot SD (come la Cardputer): "un'altra SD" fisica non e'
// possibile qui. La protezione reale che offriamo e' quindi su due livelli,
// indipendenti l'uno dall'altro:
//  1. COPIA RIDONDANTE LOCALE, SEMPRE ATTIVA, nessuna configurazione necessaria:
//     ogni QSO salvato (sia dal Log normale sia dal "Log QSO rapido" dei Satelliti -
//     vedi hook in panel_log.h::appendToFile(), unico punto d'ingresso per entrambi)
//     viene scritto ANCHE in /OLR_TAB5/LOG_BACKUP/ (stesso nome file per data di
//     /OLR_TAB5/LOG/, stesso formato ADIF) - non dipende dal WiFi, protegge dal caso
//     concreto di un file principale troncato/corrotto da una scrittura interrotta o
//     da una SD quasi piena.
//  2. UPLOAD HTTP OPZIONALE (disattivato di default, serve un URL in Settaggi -
//     cfg.logBackupUrl): ogni QSO viene anche accodato per l'invio via POST (corpo =
//     riga ADIF in chiaro) a un endpoint scelto dall'utente - un piccolo servizio
//     casalingo, un webhook, Home Assistant, ecc. Stesso schema HTTPClient gia' usato
//     per TLE/contest (sat_core.h::fetchLines, contest_core.h) - nessuna libreria
//     nuova. L'invio e' VOLUTAMENTE separato dal salvataggio del QSO (accoda solo,
//     non manda nulla sul momento): mandare davvero la richiesta HTTP al tocco di
//     "Salva" bloccherebbe l'interfaccia per la durata della richiesta (fino al
//     timeout se offline) - esattamente il problema gia' evitato altrove nel
//     progetto con WifiMgr (v0.82). pump(), chiamata dal loop principale come gli
//     altri tick(), prova una riga alla volta, non piu' spesso di RETRY_INTERVAL_MS,
//     e la toglie dalla coda solo se il server risponde 2xx - altrimenti riprova al
//     giro successivo. La coda ha un tetto (MAX_QUEUE_LINES): oltre quel numero le
//     righe piu' vecchie non ancora inviate vengono scartate DALLA SOLA CODA (il
//     QSO resta comunque nel backup locale di cui sopra, che e' il backup "vero" e
//     non ha questo limite) - per non far crescere la coda all'infinito durante
//     un'intera giornata di attivazione POTA senza linea.
#pragma once
#include "qso_log.h"
#include "config.h"
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include <SD.h>

namespace logbackup {

#define BACKUP_SUBDIR "LOG_BACKUP"
#define QUEUE_FILE "/OLR_TAB5/LOG_BACKUP/upload_queue.txt"
constexpr int MAX_QUEUE_LINES = 300;              // vedi nota sopra: tetto della sola coda di upload
constexpr unsigned long RETRY_INTERVAL_MS = 30000UL; // un tentativo di upload ogni 30s al massimo

inline String backupPathForDate(const String &dateUtc) {
  if (dateUtc == "00000000" || dateUtc.length() == 0) return "/OLR_TAB5/" BACKUP_SUBDIR "/log_nosync.adi";
  return "/OLR_TAB5/" BACKUP_SUBDIR "/log_" + dateUtc + ".adi";
}

// ---------------- coda di upload (file di testo, una riga ADIF per riga) ----------------
inline int queueLineCount() {
  if (!SD.exists(QUEUE_FILE)) return 0;
  File f = SD.open(QUEUE_FILE, FILE_READ);
  if (!f) return 0;
  int n = 0;
  while (f.available()) if (f.read() == '\n') n++;
  f.close();
  return n;
}

inline void enqueueLine(const String &line) {
  if (queueLineCount() >= MAX_QUEUE_LINES) return;   // coda piena: resta comunque nel backup locale
  qsolog::ensureLogDir(BACKUP_SUBDIR);
  File f = SD.open(QUEUE_FILE, FILE_APPEND);
  if (!f) return;
  f.print(line);
  f.print('\n');
  f.close();
}

// Legge (senza consumare) la prima riga della coda, se c'e'.
inline bool peekQueueFront(String &out) {
  if (!SD.exists(QUEUE_FILE)) return false;
  File f = SD.open(QUEUE_FILE, FILE_READ);
  if (!f) return false;
  out = f.readStringUntil('\n');
  f.close();
  out.trim();
  return out.length() > 0;
}

// Toglie la prima riga (gia' inviata con successo), riscrivendo il resto del file -
// la coda e' tenuta corta da MAX_QUEUE_LINES, quindi il costo O(n) per rimozione
// resta piccolo anche nel caso peggiore (poche centinaia di righe corte).
inline void removeQueueFront() {
  if (!SD.exists(QUEUE_FILE)) return;
  File f = SD.open(QUEUE_FILE, FILE_READ);
  if (!f) return;
  f.readStringUntil('\n');   // scarta la prima riga
  String rest;
  while (f.available()) rest += (char) f.read();
  f.close();
  SD.remove(QUEUE_FILE);
  if (rest.length()) {
    File fw = SD.open(QUEUE_FILE, FILE_WRITE);
    if (fw) { fw.print(rest); fw.close(); }
  }
}

// ---------------- invio HTTP di una riga (bloccante, timeout corto - stesso spirito
// "sincrono, richiede WiFi gia' connesso" gia' dichiarato per TLE/contest) ----------------
inline bool sendLine(const String &url, const String &adifLine) {
  bool https = url.startsWith("https://");
  HTTPClient http;
  http.setConnectTimeout(4000);
  http.setTimeout(4000);
  bool began;
  WiFiClientSecure cliSecure;
  if (https) {
    cliSecure.setInsecure();   // endpoint scelto/fidato dall'utente stesso, come il backup non e' un servizio pubblico noto
    began = http.begin(cliSecure, url);
  } else {
    began = http.begin(url);   // http:// - tipicamente un servizio sulla rete di casa dell'utente
  }
  if (!began) return false;
  http.addHeader("Content-Type", "text/plain");
  int code = http.POST((uint8_t *) adifLine.c_str(), adifLine.length());
  http.end();
  return code >= 200 && code < 300;
}

// ---------------- punto d'ingresso: chiamato subito dopo ogni QSO salvato ----------------
// (vedi hook unico in panel_log.h::appendToFile() - usato sia dal Log normale sia
// dal "Log QSO rapido" dei Satelliti, che passano entrambi di li').
inline void onQsoSaved(const OlrConfig &cfg, const qsolog::QsoEntry &e) {
  String line = qsolog::buildAdifLine(e);
  qsolog::appendLineToFile(BACKUP_SUBDIR, backupPathForDate(e.dateUtc), line);   // sempre, nessun WiFi richiesto
  if (cfg.logBackupUrl.length() > 0) enqueueLine(line);                          // solo se configurato
}

// ---------------- avanzamento della coda: da chiamare dal loop principale, come gli
// altri tick() del progetto (satPanel.tick(), loopPanel.tick(), ecc.) ----------------
inline void pump(const OlrConfig &cfg) {
  if (cfg.logBackupUrl.length() == 0) return;   // upload disattivato: niente da fare
  if (WiFi.status() != WL_CONNECTED) return;    // stesso schema non invasivo di contest_core.h: non chiede la connessione, aspetta che ci sia gia'

  // v1.90: attesa crescente dopo un errore (30 s, 1, 2, 4, 8 min, max 10):
  // sendLine() e' bloccante fino a ~8 s (connessione+risposta) e prima,
  // con il server irraggiungibile (es. URL della rete di casa mentre si e'
  // in portatile sull'hotspot del telefono), bloccava l'interfaccia per
  // qualche secondo ogni 30 s, all'infinito.
  static unsigned long lastAttemptMs = 0;
  static unsigned long waitMs = RETRY_INTERVAL_MS;
  unsigned long now = millis();
  if (now - lastAttemptMs < waitMs) return;
  lastAttemptMs = now;
  String line;
  if (!peekQueueFront(line)) return;   // coda vuota
  if (sendLine(cfg.logBackupUrl, line)) {
    removeQueueFront();
    waitMs = RETRY_INTERVAL_MS;
  } else {
    waitMs = waitMs * 2;
    if (waitMs > 600000UL) waitMs = 600000UL;
  }
  // Se l'invio fallisce la riga resta in testa alla coda: si riprova al prossimo
  // giro, nello stesso ordine (FIFO) - nessuna riga viene persa finche' non supera
  // il tetto MAX_QUEUE_LINES in enqueueLine().
}

} // namespace logbackup
