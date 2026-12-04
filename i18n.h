// i18n.h - v2.20: interfaccia in italiano o inglese (richiesta dell'utente,
// 04/12/2026). Solo due lingue, scelte UNA volta: al primo avvio senza file di
// configurazione (schermata Italiano/English) oppure in Settaggi ->
// "Lingua / Language" (vale dal riavvio successivo). Chiave SD: LANG=IT / LANG=EN.
//
// Uso: T("testo italiano", "English text") restituisce la frase nella lingua
// attiva. Le due versioni stanno affiancate nel punto del codice dove servono,
// cosi' chi aggiunge una scritta scrive subito entrambe.
//
// NON si traducono: messaggi Serial (debug), tag ADIF, chiavi del file di
// configurazione, nominativi/testo CW/spot, termini radio internazionali.
#pragma once

namespace I18n {
  // false = italiano (default), true = inglese. Impostata in setup() da
  // config.lang e poi mai piu' cambiata fino al riavvio.
  inline bool &en() { static bool v = false; return v; }
}

inline const char *T(const char *it, const char *en) { return I18n::en() ? en : it; }
