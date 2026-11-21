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
  String pota;       // codice parco POTA (es. IT-1234), vuoto se non attivazione
  String notes;
  String exchR;      // scambio ricevuto (solo modo Contest) - ADIF SRX_STRING
  String serial;     // progressivo inviato (solo modo Contest) - ADIF STX
  // v1.4x, QSO via satellite (dal pannello Satelliti):
  String freqTxMHz;  // frequenza di trasmissione corretta (Doppler), MHz - ADIF FREQ
  String freqRxMHz;  // frequenza di ricezione corretta (Doppler), MHz - ADIF FREQ_RX (solo se diversa da freqTxMHz)
  String satName;    // nome satellite - ADIF SAT_NAME (+ PROP_MODE:SAT)
};

inline String pathForDate(const String &dateUtc) {
  if (dateUtc == "00000000" || dateUtc.length() == 0) return "/OLR_TAB5/LOG/log_nosync.adi";
  return "/OLR_TAB5/LOG/log_" + dateUtc + ".adi";
}

// Scrive una riga ADIF (semplificata, stesso formato "<TAG:len>valore ... <EOR>"
// usato finora dal solo Log) in append nel file del giorno dell'entry.
inline void appendToFile(const QsoEntry &e) {
  if (!SD.exists("/OLR_TAB5")) SD.mkdir("/OLR_TAB5");
  if (!SD.exists("/OLR_TAB5/LOG")) SD.mkdir("/OLR_TAB5/LOG");
  File f = SD.open(pathForDate(e.dateUtc), FILE_APPEND);
  if (!f) return;
  f.printf("<CALL:%d>%s <QSO_DATE:8>%s <TIME_ON:4>%s <BAND:%d>%s <MODE:%d>%s "
           "<RST_SENT:%d>%s <RST_RCVD:%d>%s",
           e.call.length(), e.call.c_str(), e.dateUtc.c_str(), e.timeUtc.c_str(),
           e.band.length(), e.band.c_str(), e.mode.length(), e.mode.c_str(),
           e.rstTx.length(), e.rstTx.c_str(), e.rstRx.length(), e.rstRx.c_str());
  if (e.locator.length()) f.printf(" <GRIDSQUARE:%d>%s", e.locator.length(), e.locator.c_str());
  if (e.pota.length()) f.printf(" <MY_SIG:4>POTA <MY_SIG_INFO:%d>%s", e.pota.length(), e.pota.c_str());
  if (e.serial.length()) f.printf(" <STX:%d>%s", e.serial.length(), e.serial.c_str());       // progressivo inviato (v0.95)
  if (e.exchR.length()) f.printf(" <SRX_STRING:%d>%s", e.exchR.length(), e.exchR.c_str());    // scambio ricevuto (v0.95)
  if (e.freqTxMHz.length()) f.printf(" <FREQ:%d>%s", e.freqTxMHz.length(), e.freqTxMHz.c_str());             // v1.4x
  if (e.freqRxMHz.length() && e.freqRxMHz != e.freqTxMHz)
    f.printf(" <FREQ_RX:%d>%s", e.freqRxMHz.length(), e.freqRxMHz.c_str());                                   // v1.4x
  if (e.satName.length()) f.printf(" <PROP_MODE:3>SAT <SAT_NAME:%d>%s", e.satName.length(), e.satName.c_str()); // v1.4x
  if (e.notes.length()) f.printf(" <COMMENT:%d>%s", e.notes.length(), e.notes.c_str());
  f.printf(" <EOR>\n");
  f.close();
}

} // namespace qsolog
