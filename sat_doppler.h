// sat_doppler.h - aggancia il tracking satellitare (sat_core.h) alla radio
// IC-705 condivisa (radioLink), per correggere automaticamente la
// frequenza per effetto Doppler durante un passaggio - ADATTATO da
// dopplerStep()/engState della OLR Suite Cardputer v2.8 (righe ~7033-7160
// del .ino: engageStart/dopplerStep/restoreStart).
//
// Perche' "adattato" e non "portato identico" come gli altri moduli:
// sulla Cardputer questo motore parla direttamente con una coda di
// comandi CI-V asincrona scritta su misura (cq[]/civSend/civReply/
// civMarker, con conferme e letture di stato per ogni passo). Sul Tab5
// l'interfaccia comune e' RadioLink/Icom705Link (vedi radio_link.h),
// pensata per restare semplice per tutti i moduli (Cluster, Log, ora
// Satelliti) - un solo motore CAT condiviso, non uno per modulo (nota
// esplicita dell'utente, 20/11/2026). Ho quindi aggiunto a
// Icom705Link (radio_icom705_link.h) i pochi comandi CI-V in piu' che
// servono (split, VFO selezionato/non selezionato, scambio A/B, toni) e
// ricostruito qui la stessa LOGICA della Cardputer (stessa soglia di
// aggiornamento, stessa distinzione FM/lineare, stessa ricerca+blocco per
// i transponder lineari), ma senza la coda asincrona con conferma passo
// per passo.
//
// v1.16 (21/11/2026): IL PUNTO DI RIPRISTINO NON VIVE PIU' QUI. Richiesta
// esplicita dell'utente: salvataggio e ripristino devono essere
// automatici alla CONNESSIONE/DISCONNESSIONE della radio, a prescindere
// dall'uso del Doppler o di funzioni piu' leggere (Cluster, CW Assist) -
// quindi ora la fotografia/ripristino COMPLETI (non solo la frequenza:
// anche VFO B, filtro, toni, split) vivono in radio_icom705_link.h
// (namespace icomsnap::), agganciati al ciclo di vita della connessione
// stessa (onConnected()/requestDisconnect()), non a questo modulo. La
// vecchia ENG_SETUP (pausa per leggere la frequenza di partenza) e il
// vecchio ripristino "approssimato" di disengage() (solo frequenza
// selezionata, toni spenti a prescindere, "controlla prima di
// trasmettere") sono quindi SUPERATI e rimossi: ora qualunque cosa sia
// stata fatta con la radio (anche piu' satelliti agganciati in sequenza,
// o altre funzioni nel frattempo) viene ripristinata a piena fedelta'
// alla disconnessione vera, non al semplice sgancio dal passaggio. Per
// questo satdop:: torna semplice: engageStart() manda subito i comandi
// di aggancio (fire-and-forget, come nella v0.80 originale di questo
// porting, senza piu' bisogno di una pausa SETUP per leggere il punto di
// ripristino - non serve piu' a questo modulo); disengage() si limita a
// fermare la correzione periodica, SENZA toccare la radio.
#pragma once
#include <Arduino.h>
#include <math.h>
#include "sat_core.h"
#include "radio_icom705_link.h"

namespace satdop {

enum EngState : uint8_t { ENG_OFF = 0, ENG_ON = 1 };

inline uint8_t &engState()     { static uint8_t v = ENG_OFF; return v; }
inline bool    &linLocked()    { static bool v = false; return v; }
inline double  &trkDnSat()     { static double v = 0; return v; }   // riferimento nel transponder lineare (ricerca/blocco)
inline double  &lastSetRx()    { static double v = 0; return v; }
inline double  &lastSetTx()    { static double v = 0; return v; }
inline double  &trkRxNow()     { static double v = 0; return v; }
inline double  &trkTxNow()     { static double v = 0; return v; }
inline int     &engagedXi()    { static int v = -1; return v; }     // indice in satcore::xps() agganciato
inline unsigned long &dopLastMs()    { static unsigned long v = 0; return v; }
inline String  &msg()          { static String v = ""; return v; }

inline void linModes(const satcore::Xpdr &x, uint8_t &rxM, uint8_t &txM) {
    if (x.type == satcore::XP_FM) { rxM = txM = 0x05; return; }    // FM
    rxM = 0x01;                                                     // ricezione in USB
    txM = (x.type == satcore::XP_LIN) ? 0x00 : 0x01;                // invertente: trasmette in LSB, non invertente in USB
}

// Avvia l'aggancio per il transponder xi (indice in satcore::xps()):
// comandi diretti/fire-and-forget (v1.16 - non serve piu' una pausa per
// leggere il punto di ripristino: ci pensa icomsnap:: alla connessione).
inline bool engageStart(Icom705Link &radio, int xi) {
    if (engState() != ENG_OFF || xi < 0 || !radio.isConnected()) return false;
    double k;
    if (!satcore::trkDopK(k)) { msg() = T("Nessun satellite in vista: Doppler non disponibile", "No satellite in view: Doppler not available"); return false; }
    engagedXi() = xi;
    const satcore::Xpdr &x = satcore::xps()[xi];
    if (x.type != satcore::XP_FM) { trkDnSat() = (x.dnLo + x.dnHi) / 2.0; linLocked() = false; }
    double dn = (x.type == satcore::XP_FM) ? (double)x.dnLo : trkDnSat();
    double rx = dn * k, tx = satcore::trkUpFor(x, dn) / k;
    uint8_t rxM, txM;
    linModes(x, rxM, txM);
    radio.setSplitMode(0x10);                 // niente DUP-/DUP+
    radio.setSplitMode(0x00);                 // split spento mentre si prepara
    radio.setModeVfo(true, rxM, 0, 1);  radio.setFrequencyHzVfo(true, rx);   // VFO selezionato = ricezione
    radio.setModeVfo(false, txM, 0, 1); radio.setFrequencyHzVfo(false, tx); // l'altro VFO = trasmissione
    lastSetRx() = rx; lastSetTx() = tx; trkRxNow() = rx; trkTxNow() = tx;
    if (x.type == satcore::XP_FM) {
        radio.swapVfoAB();                               // va sul VFO di TX per impostare il tono
        radio.setToneOnOff(false, x.tone10 != 0);
        if (x.tone10) radio.setToneFreq(false, x.tone10);
        radio.setToneOnOff(true, false);                 // niente tone squelch in trasmissione
        radio.swapVfoAB();                               // torna al VFO di RX (resta quello selezionato)
    }
    radio.setSplitMode(0x01);                            // split acceso
    engState() = ENG_ON;
    dopLastMs() = 0;
    msg() = T("Radio agganciata al passaggio", "Radio engaged on the pass");
    return true;
}

// Sgancia: ferma solo la correzione periodica, SENZA toccare la radio
// (v1.16 - il ripristino al punto di origine avviene comunque, ma solo
// alla disconnessione vera: vedi commento in testa al file).
inline void disengage(Icom705Link & /*radio*/) {
    if (engState() == ENG_OFF) return;
    engState() = ENG_OFF;
    engagedXi() = -1;
    msg() = T("Sganciato dal passaggio", "Released from the pass");
}

// Da richiamare spesso dal tick() del pannello Satelliti.
inline void step(Icom705Link &radio) {
    if (engState() != ENG_ON) return;
    if (!radio.isConnected()) { engState() = ENG_OFF; engagedXi() = -1; msg() = T("Radio persa: aggancio interrotto", "Radio lost: engagement stopped"); return; }
    if (millis() - dopLastMs() < 250) return;   // 4 volte al secondo, come l'originale
    dopLastMs() = millis();
    int xi = engagedXi();
    double k;
    if (xi < 0 || !satcore::trkDopK(k)) return;
    const satcore::Xpdr &x = satcore::xps()[xi];
    bool fm = x.type == satcore::XP_FM;
    double rx, tx; bool sendRx = true;
    if (fm) {
        rx = x.dnLo * k; tx = x.upLo / k;
    } else if (linLocked()) {
        rx = trkDnSat() * k; tx = satcore::trkUpFor(x, trkDnSat()) / k;
    } else {
        // Ricerca: non comandiamo il VFO di ricezione (l'utente lo sta
        // sintonizzando a mano in cerca del segnale), solo quello di
        // trasmissione, agganciato al punto dove si trova in ascolto ora.
        radio.requestFrequency();
        double rxRead = radio.frequencyHz();
        if (rxRead <= 0) return;
        sendRx = false;
        rx = rxRead;   // v1.90: prima "rx" restava non inizializzato in questo ramo e finiva in trkRxNow() (RX mostrato a caso in modo Ricerca)
        double scanDnSat = rxRead / k;
        bool inBand = scanDnSat >= x.dnLo && scanDnSat <= x.dnHi;
        trkRxNow() = rxRead;
        if (!inBand) return;
        trkDnSat() = scanDnSat;   // ultimo punto valido: e' quello che si blocca con "Blocca"
        tx = satcore::trkUpFor(x, scanDnSat) / k;
    }
    trkRxNow() = rx; trkTxNow() = tx;
    double thr = fm ? 50.0 : 10.0;   // Hz - non inondare la radio di comandi per variazioni minime
    if (sendRx && fabs(rx - lastSetRx()) >= thr) { radio.setFrequencyHzVfo(true, rx); lastSetRx() = rx; }
    if (fabs(tx - lastSetTx()) >= thr) { radio.setFrequencyHzVfo(false, tx); lastSetTx() = tx; }
}

} // namespace satdop
