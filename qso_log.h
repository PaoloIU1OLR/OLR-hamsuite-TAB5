// qso_log.h - struct QsoEntry e scrittura ADIF, ESTRATTE da panel_log.h in v1.4x
// perche' ora anche il pannello Satelliti deve poter loggare un QSO (il nuovo
// tasto "Log QSO rapido", richiesto esplicitamente dall'utente il 21/11/2026):
// prima la logica era privata dentro LogPanel, qui diventa un piccolo modulo
// condiviso cosi' i due pannelli scrivono lo stesso formato ADIF senza
// duplicare (e rischiare di far divergere) il codice di scrittura.
//
// Funzioni tutte `inline` (non `static`): vanno condivise per davvero tra le
// translation unit che includono questo header (LogPanel e SatPanel), stessa
// regola "static vs inline" documentata altrove nel progetto (vedi
// espnow_loop_rotor.h/activity.h) - non c'e' nessuno stato qui dentro, solo
// funzioni pure e I/O su SD, quindi il problema non si pone comunque, ma la
// convenzione resta la stessa per coerenza.
#pragma once
#include <Arduino.h>
#include <SD.h>

namespace qsolog {

struct QsoEntry {
  String dateUtc;    // YYYYMMDD, "00000000" se orario non sincronizzato (NTP)
  String timeUtc;    // HHMM
  String call;
  String band;
  String mode;
  String rstTx;
  String rstRx;
  String locator;
  String pota;       // codice parco POTA/SOTA, vuoto se non applicabile
  // v2.1x: a chi si riferisce "pota" sopra - true = MIA attivazione (scritto
  // in ADIF come MY_SIG/MY_SIG_INFO), false = riferimento del CORRISPONDENTE
  // che sto lavorando (scritto come SIG/SIG_INFO) - deciso dal tasto
  // "Attivazione POTA/SOTA: SI/NO" del Log al momento del salvataggio, vedi
  // panel_log.h::saveDraft(). Default true per compatibilita' con le entry
  // salvate prima di questo campo (scrivevano sempre e solo MY_SIG_INFO).
  bool potaIsMine = true;
  String notes;
  String exchR;      // scambio ricevuto (solo modo Contest) - ADIF SRX_STRING
  String serial;     // progressivo inviato (solo modo Contest) - ADIF STX
  // v1.4x, QSO via satellite (dal pannello Satelliti):
  String freqTxMHz;  // frequenza di trasmissione corretta (Doppler), MHz - ADIF FREQ
  String freqRxMHz;  // frequenza di ricezione corretta (Doppler), MHz - ADIF FREQ_RX (solo se diversa da freqTxMHz)
  String satName;    // nome satellite - ADIF SAT_NAME (+ PROP_MODE:SAT)
  // v2.1x: frequenza come digitata dall'operatore nel modulo Log, in kHz (es. "7150") -
  // non scritta direttamente nell'ADIF: panel_log.h la usa per derivare band (bandFromHz())
  // e freqTxMHz (ADIF FREQ, in MHz) ad ogni modifica del campo. Ricostruita da freqTxMHz al
  // ricaricamento da SD (loadTodayFromSd()), per i QSO salvati prima che questo campo esistesse.
  String freqKHz;
  String myCall;     // v1.90: nominativo di stazione (Settaggi) - ADIF STATION_CALLSIGN + OPERATOR
  String myGrid;     // v1.90: locatore di stazione (Settaggi) - ADIF MY_GRIDSQUARE
};

inline String pathForDate(const String &dateUtc) {
  if (dateUtc == "00000000" || dateUtc.length() == 0) return "/OLR_TAB5/LOG/log_nosync.adi";
  return "/OLR_TAB5/LOG/log_" + dateUtc + ".adi";
}

// v1.5x: la riga ADIF vera e propria, FATTORIZZATA fuori da appendToFile() perche'
// ora serve anche al backup automatico (log_backup.h) - sia per la copia ridondante
// locale sia per la coda di upload HTTP - senza rischiare che il formato diverga tra
// originale e backup (stesso principio gia' seguito quando QsoEntry/appendToFile
// sono state estratte da LogPanel in v1.4x, vedi intestazione del file). Nessun
// cambiamento al formato: stesso "<TAG:len>valore ... <EOR>" di sempre, qui solo
// costruito come String invece di scritto direttamente su un File aperto.
inline String buildAdifLine(const QsoEntry &e) {
  char hdr[220];
  snprintf(hdr, sizeof(hdr),
           "<CALL:%d>%s <QSO_DATE:8>%s <TIME_ON:4>%s <BAND:%d>%s <MODE:%d>%s "
           "<RST_SENT:%d>%s <RST_RCVD:%d>%s",
           e.call.length(), e.call.c_str(), e.dateUtc.c_str(), e.timeUtc.c_str(),
           e.band.length(), e.band.c_str(), e.mode.length(), e.mode.c_str(),
           e.rstTx.length(), e.rstTx.c_str(), e.rstRx.length(), e.rstRx.c_str());
  String s = hdr;
  if (e.locator.length()) s += " <GRIDSQUARE:" + String(e.locator.length()) + ">" + e.locator;
  // v2.1x: POTA o SOTA (il tag SIG/MY_SIG vuole il nome del programma, non
  // solo il riferimento) - dedotto dal formato del riferimento stesso, senza
  // bisogno di un campo separato: un riferimento SOTA ha sempre una "/"
  // (associazione/vetta, es. "I/PM-123"), un riferimento POTA no (es.
  // "IT-1234"). MY_SIG/MY_SIG_INFO = la mia attivazione, SIG/SIG_INFO = il
  // riferimento del corrispondente che sto lavorando - vedi potaIsMine sopra.
  if (e.pota.length()) {
    String sig = (e.pota.indexOf('/') >= 0) ? "SOTA" : "POTA";
    if (e.potaIsMine) {
      s += " <MY_SIG:" + String(sig.length()) + ">" + sig +
           " <MY_SIG_INFO:" + String(e.pota.length()) + ">" + e.pota;
    } else {
      s += " <SIG:" + String(sig.length()) + ">" + sig +
           " <SIG_INFO:" + String(e.pota.length()) + ">" + e.pota;
    }
  }
  if (e.serial.length()) s += " <STX:" + String(e.serial.length()) + ">" + e.serial;       // progressivo inviato (v0.95)
  if (e.exchR.length()) s += " <SRX_STRING:" + String(e.exchR.length()) + ">" + e.exchR;    // scambio ricevuto (v0.95)
  if (e.freqTxMHz.length()) s += " <FREQ:" + String(e.freqTxMHz.length()) + ">" + e.freqTxMHz;             // v1.4x
  if (e.freqRxMHz.length() && e.freqRxMHz != e.freqTxMHz)
    s += " <FREQ_RX:" + String(e.freqRxMHz.length()) + ">" + e.freqRxMHz;                                   // v1.4x
  if (e.satName.length()) s += " <PROP_MODE:3>SAT <SAT_NAME:" + String(e.satName.length()) + ">" + e.satName; // v1.4x
  if (e.notes.length()) s += " <COMMENT:" + String(e.notes.length()) + ">" + e.notes;
  // v1.90: dati della propria stazione - POTA (e QRZ/LoTW) li usano per
  // attribuire il log; prima mancavano e andavano aggiunti a mano.
  if (e.myCall.length()) s += " <STATION_CALLSIGN:" + String(e.myCall.length()) + ">" + e.myCall +
                              " <OPERATOR:" + String(e.myCall.length()) + ">" + e.myCall;
  if (e.myGrid.length()) s += " <MY_GRIDSQUARE:" + String(e.myGrid.length()) + ">" + e.myGrid;
  s += " <EOR>";
  return s;
}

// Crea la sottocartella "sub" di /OLR_TAB5 se manca (e /OLR_TAB5 stesso, se manca).
// v1.5x: fattorizzata per essere riusata anche da log_backup.h (prima viveva solo,
// in due righe, dentro appendToFile() qui sotto).
inline void ensureLogDir(const char *sub) {
  if (!SD.exists("/OLR_TAB5")) SD.mkdir("/OLR_TAB5");
  String full = String("/OLR_TAB5/") + sub;
  if (!SD.exists(full)) SD.mkdir(full);
}

// Appende una riga ADIF gia' costruita (buildAdifLine()) al file indicato, creando
// la sottocartella "sub" di /OLR_TAB5 se manca. v1.5x: generalizzata da
// appendToFile() per essere riusata dal backup (path/cartella diversi, stessa
// logica di scrittura) - nessun comportamento diverso per il Log originale.
inline bool appendLineToFile(const char *sub, const String &filePath, const String &line) {
  ensureLogDir(sub);
  File f = SD.open(filePath, FILE_APPEND);
  if (!f) return false;
  f.print(line);
  f.print('\n');
  f.close();
  return true;
}

// Scrive una riga ADIF (semplificata, stesso formato "<TAG:len>valore ... <EOR>"
// usato finora dal solo Log) in append nel file del giorno dell'entry.
inline void appendToFile(const QsoEntry &e) {
  appendLineToFile("LOG", pathForDate(e.dateUtc), buildAdifLine(e));
}

} // namespace qsolog
