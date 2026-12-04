// qrz_lookup.h - integrazione QRZ.com XML Lookup API (v2.1x, richiesto
// dall'utente: "scaricare alcuni dati del QSO che sto mettendo a log, ad
// esempio il nome o altri dati salienti"). Richiede un abbonamento "XML
// Data" su QRZ.com - senza, il login risponde con un errore di
// autorizzazione (in chiaro nel campo Result::error restituito, nessuna
// finta compatibilita'/fallback silenzioso).
//
// Chiamata SOLO su tocco esplicito dell'operatore (bottone "Cerca su QRZ"
// nel blocco Nominativo del Log, vedi panel_log.h) - MAI in automatico ad
// ogni carattere digitato: ogni ricerca sono due richieste HTTPS verso
// xmldata.qrz.com (login + lookup), BLOCCANTI per tutta la loro durata
// (tipicamente 1-3s, fino al timeout impostato sotto) - stessa tecnica e
// stesso compromesso gia' accettati per i TLE satellite (vedi
// sat_core.h::fetchLines(), cli.setInsecure()): a rischio zero (nessun nuovo
// task/concorrenza) ma col costo noto di bloccare temporaneamente il touch.
//
// Protocollo (QRZ.com, "XML Interface Specification"):
//   1) login:  GET /xml/current/?username=U&password=P  -> <Key>SESSIONKEY</Key>
//      (la sessione dura circa un'ora: qui se ne richiede una nuova ad ogni
//      lookup per semplicita' - costa una richiesta HTTP in piu' ma evita di
//      dover gestire scadenza/rinnovo della sessione)
//   2) lookup: GET /xml/current/?s=SESSIONKEY&callsign=NOMINATIVO
//      -> <fname>...</fname> <name>...</name> <addr2>...</addr2>
//         <state>...</state> <country>...</country> <grid>...</grid>
//   Un errore (credenziali sbagliate, nominativo non trovato, sessione
//   scaduta...) arriva come <Session><Error>testo</Error></Session> invece
//   del record atteso - qui si cerca semplicemente <Error> ovunque compaia.
#pragma once
#include "i18n.h"   // v2.20
#include <Arduino.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

namespace qrzlookup {

struct Result {
  bool ok = false;
  String name;    // nome (+ cognome, se presente) del corrispondente
  String grid;    // locatore (tag QRZ "grid")
  String qth;     // citta'/stato (tag "addr2"/"state"), solo per l'avviso a schermo
  String error;   // messaggio d'errore QRZ, o motivo locale (rete/timeout/credenziali mancanti)
};

// Estrae il contenuto di <tag>...</tag> dalla risposta XML. QRZ non annida
// mai lo stesso tag dentro se stesso nei campi che leggiamo qui: un parsing
// a sottostringa, senza una libreria XML vera, basta ed e' piu' leggero.
inline String xmlTag(const String &xml, const char *tag) {
  String open = String("<") + tag + ">";
  String close = String("</") + tag + ">";
  int s = xml.indexOf(open);
  if (s < 0) return "";
  s += open.length();
  int e = xml.indexOf(close, s);
  if (e < 0) return "";
  return xml.substring(s, e);
}

inline String httpGet(const String &url) {
  WiFiClientSecure cli;
  cli.setInsecure();     // stesso compromesso gia' accettato per i TLE (sat_core.h)
  HTTPClient http;
  http.setConnectTimeout(6000);
  http.setTimeout(6000);
  http.setUserAgent("OLR-Suite-Tab5/2.08");
  if (!http.begin(cli, url)) return "";
  int code = http.GET();
  String body = (code == 200) ? http.getString() : "";
  http.end();
  return body;
}

inline Result lookup(const String &user, const String &pass, const String &callsign) {
  Result r;
  if (user.length() == 0 || pass.length() == 0) { r.error = T("QRZ non configurato (Settaggi)", "QRZ not configured (Settings)"); return r; }
  if (callsign.length() == 0) { r.error = T("nominativo vuoto", "empty callsign"); return r; }

  String loginUrl = "https://xmldata.qrz.com/xml/current/?username=" + user + "&password=" + pass;
  String loginXml = httpGet(loginUrl);
  if (loginXml.length() == 0) { r.error = T("nessuna risposta da QRZ.com", "no reply from QRZ.com"); return r; }
  String err = xmlTag(loginXml, "Error");
  if (err.length()) { r.error = err; return r; }
  String key = xmlTag(loginXml, "Key");
  if (key.length() == 0) { r.error = T("login QRZ non riuscito", "QRZ login failed"); return r; }

  String lookupUrl = "https://xmldata.qrz.com/xml/current/?s=" + key + "&callsign=" + callsign;
  String xml = httpGet(lookupUrl);
  if (xml.length() == 0) { r.error = T("nessuna risposta da QRZ.com", "no reply from QRZ.com"); return r; }
  err = xmlTag(xml, "Error");
  if (err.length()) { r.error = err; return r; }

  String fname = xmlTag(xml, "fname");
  String name = xmlTag(xml, "name");
  r.name = fname.length() ? (name.length() ? fname + " " + name : fname) : name;
  r.grid = xmlTag(xml, "grid");
  String city = xmlTag(xml, "addr2");
  String state = xmlTag(xml, "state");
  r.qth = city.length() ? (state.length() ? city + ", " + state : city) : state;
  r.ok = (r.name.length() > 0 || r.grid.length() > 0 || r.qth.length() > 0);
  if (!r.ok) r.error = T("nessun dato per questo nominativo", "no data for this callsign");
  return r;
}

} // namespace qrzlookup
