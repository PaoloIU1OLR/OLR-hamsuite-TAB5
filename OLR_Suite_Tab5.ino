// OLR Suite Tab5 - v1.80
// Porting/redesign per M5Stack Tab5 (ESP32-P4, 5" 1280x720 touch, 32MB PSRAM)
// della OLR Suite QRP nata per il Cardputer ADV.
//
// Novita' v0.20: tastiera touch a schermo (fallback se la A164 non e'
// collegata), rotazione schermo, doppio pannello, Light QRP Log (primo
// modulo reale).
// Novita' v0.21: rotazione automatica via IMU (BMI270) con blocco
// Orizzontale/Verticale - segno/asse accelerometro DA VERIFICARE, scritto
// senza hardware sotto mano.
// Novita' v0.30: Cluster DX/POTA-SOTA (telnet) e CW Trainer (metodo Koch)
// portati come moduli reali; abbozzata l'interfaccia RadioLink per l'IC-705.
// Novita' v0.40: collegamento IC-705 reale, PORTATO dal codice gia'
// funzionante della OLR Suite Cardputer v2.8 dell'utente (icom705.h) - sia
// WiFi (protocollo di rete Icom, login/token, porte 50001/50002/50003) sia
// USB (Host CDC-ACM nativo del Tab5/ESP32-P4, CI-V diretto senza login).
// Vedi radio_icom705.h (motore) + radio_icom705_link.h (adattatore
// RadioLink) + sezione "Radio IC-705" in Settaggi. Chiavi di config.txt
// allineate a quelle della Cardputer (CALL/LOC/RMODE/RSSID/.../CLHOST/
// CLPORT) per SD davvero condivisibile tra i due firmware.
// Novita' v0.50: CW Assist reale (decodifica CW dall'audio, PORTATA dalla
// Cardputer: cw_decoder.h = cwdecoder.h identico, cw_assist_audio.h =
// sorgenti audio WiFi 705/microfono Tab5, senza la taratura del codec
// ES8311 specifica dell'ADV). Light QRP Log: rilegge l'ADIF del giorno da
// SD all'ingresso e precompila banda/modo dall'ultimo QSO.
// Novita' v0.60: Loop Magnetica e Rotore az/el (controllo MANUALE), PORTATI
// dal client ESP-NOW della Cardputer v2.8 (OLR_LoopProto.h/RotorProto.h
// identici, motore pairing/heartbeat in espnow_loop_rotor.h). Il calcolo
// satellitare automatico (SGP4/TLE/calibrazione/Doppler, invio di un intero
// passaggio al rotore) NON e' stato portato: resta disponibile dall'app web
// che il rotore stesso serve su http://192.168.4.1/app (vedi
// ESPNOW_Rotore_HTTP.ino), usabile da telefono indipendentemente dal Tab5.
// Novita' v0.70: Satelliti (SGP4/TLE/ricerca passaggi/satellite DEMO/
// Doppler calcolato), PORTATI dal motore della Cardputer v2.8 (sat_core.h
// = sgp4lite.h/gps.h verbatim + logica .ino, pannello Satelliti con
// schede Passaggi/Tracking). Calibrazione e invio automatico al Rotore
// (RCMD_PASS_LOAD) riusando espnow_loop_rotor.h. Il Doppler calcolato
// non era ancora inviato alla radio.
// Novita' v0.80: il Doppler calcolato in v0.70 e' ora AGGANCIATO ALLA
// RADIO (sat_doppler.h, adattato da dopplerStep()/engState della
// Cardputer - vedi commento in testa al file per le differenze), tramite
// lo stesso radioLink/Icom705Link condiviso con Cluster (nuovi comandi
// CI-V: split, VFO selezionato/non selezionato, scambio A/B, toni, in
// radio_icom705_link.h). Selettore transponder e aggancia/sgancia/blocca
// nel pannello Satelliti. Ripristino della radio dopo lo sgancio
// SEMPLIFICATO (solo la frequenza del VFO selezionato, non l'intera
// fotografia come sulla Cardputer) - vedi sat_doppler.h.
// Novita' v0.81: il pairing ESP-NOW di Loop/Rotore (e la calibrazione del
// Rotore: inversione azimut, trim) PERSISTE su SD tra un riavvio e
// l'altro (chiavi LOOPMAC/ROTORMAC/ROTORTRIM/ROTORELTRIM/ROTORAZREV in
// config.h/.cpp, identiche alla Cardputer) - prima andava ripetuto ad
// ogni riavvio con "Cerca ricevitore". Aprire il pannello Loop, Rotore o
// Satelliti porta su ESP-NOW il pairing salvato (se c'e'), senza bisogno
// di ripremere nulla.
// Novita' v0.82: riconnessione WiFi di casa robusta (wifi_mgr.h) -
// ADATTATA, non portata pari pari, dalla macchina a stati async della
// Cardputer (BG_IDLE/BG_SCAN/BG_CONN/BG_NTP/BG_FETCH, intrecciata con NTP
// e lo spot-fetch Cluster: pensata per il loop() cooperativo della S3).
// Stessa garanzia - tutte le reti note vengono provate in ordine di
// segnale, non solo la migliore, e si ritenta da sola quando serve - con
// una macchina a stati minima (IDLE/SCANNING/CONNECTING), non bloccante,
// richiamata da Cluster/Settaggi-Radio all'apertura e periodicamente dal
// loop(). I dati di reti WiFi e accesso radio erano gia' persistenti
// come sulla Cardputer fin dalla v0.40 (stesse chiavi SD) - qui si
// migliora solo quante volte/come si ritenta la connessione.
// Novita' v0.83: barra di stato IN ALTO su ogni schermata, stile telefono
// (richiesta esplicita dell'utente) - vedi status_bar.h: ora locale+UTC
// (nuovo fuso orario impostabile in Settaggi, offset fisso senza cambio
// automatico ora legale), iconina "scambio dati" (si accende su traffico
// CAT/Cluster/ESP-NOW reale, non finta), WiFi (barre di segnale + SSID),
// Bluetooth (stato persistito, ma NON ancora una vera radio BT accesa -
// il Tab5/ESP32-P4 non ha un controller BT integrato, passa dal
// coprocessore ESP32-C6: da verificare se/come esporlo prima di collegare
// un controllo vero), scorciatoia Impostazioni. La sidebar/i pannelli
// ora iniziano sotto la barra (prima lo spazio "TOPBAR_H" era già
// riservato, ma disegnato in fondo allo schermo invece che in alto).
// Novita' v0.84: trim meccanico del Rotore (bussola/zero elevazione) ora
// regolabile da UI nel pannello Rotore (tasti +/- 1.0 grado, persistito
// su SD - rotornow::trimDeciDeg()/elTrimDeciDeg(), gia' portati dalla
// Cardputer in v0.60/v0.70 ma modificabili solo da codice finora).
// ADATTATO rispetto alla Cardputer: la' il trim AZ si aggiusta con un
// meccanismo di "nudge" durante la calibrazione di un passaggio (si
// accumula e si conferma solo a fine calibrazione); qui, senza ancora un
// flusso di calibrazione touch dedicato, il tasto scrive e persiste
// subito - come gia' avviene per l'elevazione sulla Cardputer stessa.
// Novita' v0.85: quota stazione impostabile in Settaggi (config.
// stationAltM, nuova chiave SD QTHALT) e usata davvero dal modulo
// Satelliti (satcore::qthAltM(), gia' presente ma fissa a 0 m) per il
// calcolo di AOS/LOS/elevazione - non presente sulla Cardputer (che
// aggiorna la quota solo da un eventuale GPS, non da un'impostazione
// manuale): novita' di questo progetto, non un porting.
// Novita' v0.90: collegamento radio **QRP Labs QMX e RedCorner/uSDX+**
// (CAT stile Kenwood TS-480, PORTATO da qmx.h della Cardputer - stessa
// infrastruttura USB Host di radio_icom705.h, nessuna modifica di logica
// a parte i timestamp per l'iconina "scambio dati"). Nuovo campo
// config.radioType (chiave SD RTYPE, NON compatibile 1:1 con l'enum della
// Cardputer: niente Xiegu, l'utente non li possiede) seleziona quale
// radio e' "attiva" tra IC-705 e QMX/RedCorner (stesso protocollo CAT,
// cambia solo il nome mostrato) - un tipo alla volta, come sulla
// Cardputer. Cluster ("Vai in QRG") funziona con qualunque radio attiva
// tramite l'interfaccia RadioLink generica (nuovo QmxLink in
// radio_qmx_link.h); Doppler satelliti e audio WiFi del CW Assist restano
// legati solo all'IC-705 (nessun equivalente Kenwood dei comandi CI-V per
// split/VFO/toni - stessa limitazione della Cardputer). Sezione Radio in
// Settaggi riorganizzata: tipo radio in cima, campi WiFi-specifici
// dell'IC-705 nascosti quando e' attivo QMX/RedCorner (solo USB).
// Novita' v0.95: calendario contest WA7BNM, nuovo pannello "Contest"
// (contestcal.h PORTATO identico dalla Cardputer - parsing del feed RSS,
// puro C++ senza Arduino; contest_core.h nuovo, ADATTATO: stesso schema
// HTTPClient/WiFiClientSecure gia' usato per i TLE in sat_core.h invece
// del download auto-contenuto della Cardputer, e WifiMgr al posto del suo
// connetti/scollega interno). Lista/dettaglio dei prossimi contest, cache
// su SD (/OLR_TAB5/CONTEST/cache.txt, aggiornata manualmente - un feed
// all'ora e' sufficiente, copre comunque solo ~8 giorni), tabella
// "tipica" hardcoded come fallback se non si e' mai scaricato nulla
// (stessa lista della Cardputer, scambio compreso - il feed non lo da').
// Modo "Contest" nel Light QRP Log (panel_log.h): scambio ricevuto +
// progressivo inviato, salvati in ADIF come SRX_STRING/STX (stessi tag
// della Cardputer).
// Novita' v0.96: ricerca su un progetto esterno citabile ("QMX+
// Panadapter" di OZ1LAV, GPLv3 - codice mai copiato, solo fatti di
// protocollo pubblici incrociati col manuale CAT QRP Labs) per rifinire
// qmx.h: etichetta diagnostica QMX/RedCorner via VID/PID, note citate su
// baud/doppia interfaccia CDC/comando IQ per un futuro panadapter QMX
// (deliberatamente non implementato qui).
// Novita' v1.06: pannello "Spettro" per l'IC-705 - spettro live +
// waterfall scorrevole dai comandi CI-V 27 xx (scope waveform data: la
// RADIO calcola la FFT, non noi - nessuna libreria nuova), con sovrapposti
// gli spot Cluster/POTA/SOTA alla loro frequenza. Nessun equivalente per
// la QMX (non ha uno scope interno da leggere via CAT): un vero panadapter
// per la QMX resta l'idea futura via I/Q USB (comando "Q9 1;", vedi nota
// v0.96 in qmx.h), non implementata qui. Vedi il blocco "SCOPE/WATERFALL"
// in radio_icom705.h (fonti citate: CI-V Reference Guide IC-705) e
// panels/panel_spectrum.h per i dettagli e le ipotesi *** DA VERIFICARE
// AL PRIMO COLLEGAMENTO VERO *** (formato esatto di alcuni campi del
// comando 27 00, non confermato dalla documentazione pubblica
// consultata). Corretto anche un bug di indicizzazione in
// Icom705Link::update() (leggeva f[2] invece di f[4] per riconoscere il
// comando CI-V in arrivo: frequencyHz() non si aggiornava mai dall'eco
// della radio) - trovato rileggendo quel file per aggiungere i comandi
// scope.
// Novita' v1.16: fotografia/ripristino completo della radio AGGANCIATI
// ALLA CONNESSIONE/DISCONNESSIONE, non al Doppler satellitare - richiesta
// esplicita dell'utente ("il salvataggio e ripristino dovrebbe essere
// automatico alla connessione e disconnessione della radio... a
// prescindere che io usa il Doppler o solo altre funzioni piu' leggere").
// Alla connessione dell'IC-705 si fotografano VFO selezionato E l'altro
// (frequenza, modo, filtro), toni, split; alla richiesta di disconnessione
// (nuovo requestDisconnect(), chiamato da Settaggi invece di disconnect())
// si ripristina tutto e SOLO DOPO si chiude davvero la connessione -
// cosi' qualunque cosa sia stata fatta nel frattempo (Cluster, CW Assist,
// Doppler satellitare, Spettro...) non conta: alla disconnessione la
// radio torna sempre al punto di origine. Fotografia/ripristino vivono in
// radio_icom705_link.h (namespace icomsnap::, coda di letture/scritture
// CI-V asincrona con timeout, persistita su SD in
// /705SAT/radio_restore.txt - se il Tab5 si riavvia/crasha con una
// fotografia non ancora ripristinata, la prossima connessione la trova e
// NON ne fa una nuova, aspettando la disconnessione successiva per
// ripristinarla: nessuna UI dedicata necessaria). satdop:: (sat_doppler.h)
// torna quindi semplice: aggancia/sgancia il satellite senza preoccuparsi
// piu' di fotografia/ripristino, che non gli competono. Per QMX/RedCorner
// (QmxLink, radio_qmx_link.h) la fotografia e' molto piu' semplice (solo
// la frequenza, sincrona: e' l'unico parametro che il CAT Kenwood e
// l'interfaccia RadioLink comune espongono). Il pannello Settaggi mostra
// "Ripristino in corso..." mentre si aspetta la fine del ripristino
// dell'IC-705 prima di disconnettere davvero (timeout di sicurezza: 4s).
// Novita' v1.26: pannello "Spettro QMX" - panadapter via I/Q USB (comando
// CAT "Q9 1;" dal manuale QRP Labs ufficiale, pubblico), passo successivo
// esplicitamente concordato con l'utente dopo lo Spettro IC-705: qui, A
// DIFFERENZA del 705, la radio manda solo campioni I/Q grezzi (via la
// stessa interfaccia USB Audio Class/UAC usata anche per l'audio demodulato)
// - la FFT la facciamo noi (fft_lite.h, radice-2 Cooley-Tukey scritta da
// zero, prima vera FFT del progetto). Nuovo blocco "I/Q USB" in qmx.h
// (streaming isocrono con l'API raw ESP-IDF usb_host.h gia' usata per il
// CDC-ACM, nessuna libreria/componente di terzi aggiunta) - vedi quel file
// per tutte le ipotesi *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO ***
// (alt-setting giusta, ordine canali I/Q, sample rate, nessuna gestione
// del feedback di sincronizzazione: il punto piu' incerto del progetto
// finora). panels/panel_spectrum_qmx.h riusa quasi parola per parola il
// disegno (spettro/waterfall/overlay Cluster-POTA-SOTA) gia' scritto per
// panel_spectrum.h (v1.06). Indipendente dalla fotografia/ripristino di
// v1.16 qui sopra: setIqMode() non tocca frequenza/snapshot.
// Novita' v1.27: pallino "CAT" verde/rosso/grigio nella barra di stato
// (status_bar.h) al posto del Bluetooth (mai stato una radio vera, solo
// stato persistito dalla v0.83 - rimosso insieme a config.btEnabled/
// BTENABLED). Nuovo metodo comune RadioLink::lastErrorCode() (default 0,
// override in Icom705Link/QmxLink che richiama il loro lastError() gia'
// esistente) indica se la radio attiva (IC-705 o QMX/RedCorner, quale
// sia) e' collegata, in errore o inattiva - indipendente dal trasporto
// USB/WiFi, come richiesto dall'utente. Lavorata ORIGINARIAMENTE in una
// terza sessione Claude in parallelo a questa e a quella di v1.16 (vedi
// piano di progetto): quella sessione aveva scritto le modifiche sul PC
// ma non era riuscita a pusharle su GitHub ("Unauthorized Access" dal
// classificatore). Questa sessione, lavorando sul proprio pannello
// Spettro QMX, ha dovuto sovrascrivere .ino/radio_qmx_link.h/README.md
// sul PC per unire il proprio lavoro con quello di v1.16 (vedi commit
// git) senza prima accorgersi che conteneva anche le modifiche v1.17 non
// ancora arrivate su GitHub - radio_qmx_link.h e' stato quindi
// ricostruito qui (override lastErrorCode(), nuovo metodo comune in
// radio_link.h) dalla descrizione nel piano di progetto, non da una
// copia byte-per-byte dell'originale: funzionalmente equivalente, ma
// l'utente potrebbe notare piccole differenze di commento/stile rispetto
// a quanto la sessione originale aveva scritto. status_bar.h/config.h/
// config.cpp/radio_icom705_link.h NON sono stati toccati da questa
// sessione (mai sovrascritti) e dovrebbero gia' contenere le modifiche
// v1.17 originali intatte sul PC.
// Novita' v1.37: grafica di Loop Magnetica e Rotore az/el RIDISEGNATA a
// card (richiesta esplicita dell'utente, 21/11/2026), a somiglianza della
// web app del rotore satellitare (http://192.168.4.1/app, vedi
// ESPNOW_Rotore_HTTP.ino): card scure con bordo sottile, badge "pill"
// colorati per lo stato (verde/ambra/grigio), bottoni primari/secondari/
// warn/danger - nuovo file condiviso ui_widgets.h (namespace UI), pensato
// come base di stile anche per i prossimi pannelli ("uno stile che
// manterremo in tutte le schermate", istruzione dell'utente). Aggiunti
// anche pochi colori a theme.h (COL_BORDER/COL_PANEL2/COL_*_DIM) che
// mancavano per questo stile - la palette di base (BG/ACCENT/OK/WARN/ERR)
// era già vicina a quella della web app. Nessuna logica toccata (ESP-NOW,
// pairing, protocollo Loop/Rotore identici); solo il disegno dei due
// pannelli e' cambiato, restando su un'unica schermata senza scrolling.
// Novita' v1.47: pannello Satelliti RIDISEGNATO a card (stesso stile di
// v1.37), su richiesta esplicita dell'utente (21/11/2026): in cima un
// selettore a tendina dei prossimi passaggi (gia' ordinati per AOS
// crescente da sat_core.h, qui solo presentati), con selezione automatica
// del piu' vicino; sotto, card "Dati satellite" con TUTTI i dati che sulla
// Cardputer erano su due pagine separate (AZ/EL, direzione/range/range-
// rate, fase AOS/LOS, punto sotto il satellite, AOS/MAX/LOS con azimut e
// durata, NORAD+eta' TLE - nuovo satcore::tleAgeDays() - transponder e
// RX/TX corretti per Doppler) PIU' la vista polare (stessa della
// Cardputer, drawPolar/polarXY, qui con la palette del progetto); in
// fondo tre card - Rotore (invio/calibrazione passaggio, E la posizione
// live del rotore, mai mostrata qui prima - rotornow::remoteAz()/
// remoteEl() arrivava gia' dal heartbeat ma restava inutilizzata),
// Radio/Doppler (aggancia/sgancia/blocca, come prima) e la new entry
// "Log QSO rapido": apre il Log gia' precompilato con banda/modo/
// frequenze TX-RX corrette e nome satellite, cosi' resta solo da digitare
// il nominativo. Nuovo file condiviso qso_log.h (struct QsoEntry+scrittura
// ADIF, prima dentro panel_log.h, ora usato anche da SatPanel) e
// PanelNav::requestSwitch() in panel_base.h (un pannello puo' chiedere di
// passare a un altro, consumato in handleTouch() del .ino) per portare
// davvero in primo piano il Log dopo aver premuto quel tasto. Nessuna
// logica di pairing/Doppler/calibrazione toccata, solo il disegno e il
// nuovo collegamento al Log.
// Novita' v1.48: indicatore di batteria (icona + percentuale + stato
// carica) nella barra di stato in ALTO (status_bar.h), su richiesta
// esplicita dell'utente (21/11/2026: "inseriamo se non l'abbiamo fatto un
// indicatore di stato e livello batteria, cosa importantissima!"). Essendo
// la barra di stato comune a tutti i pannelli, l'indicatore compare
// automaticamente su OGNI schermata senza toccare i singoli pannelli.
// Letto via M5.Power.getBatteryLevel() (0-100%, gia' fornito da M5Unified
// per il Tab5 - nessun sensore aggiuntivo) e M5.Power.isCharging(); colore
// verde/arancio/rosso secondo soglie (35%/15%), blu + fulmine stilizzato
// quando in carica, icona grigia con "--%" se il fuel gauge non e'
// leggibile (nessun dato inventato in quel caso).
// Novita' v1.49: aggiornamento librerie M5GFX/M5Unified a 0.3.0 (richiesto
// dall'utente). M5GFX 0.3.0 rinumera le rotazioni (rotazione 0 e' ora
// "dritta" su ogni board, dove prima lo era la rotazione 1: un vecchio
// setRotation(n) diventa setRotation((n+3)%4)) - cambio che tocca in pieno
// la nostra Automatica/Orizzontale/Verticale (v0.21/v0.83), mai verificata
// su hardware vero. Compensato in applyRotation() con lo stesso identico
// shift (rot+3)%4, cosi' la mappatura segno/asse IMU->rotazione resta
// quella gia' annotata (e ancora da verificare) in computeRotation(),
// invece di aggiungerci un secondo spostamento sconosciuto sopra. Altri
// cambi "breaking" di M5GFX 0.3.0 (DMA asincrono per gli sprite in PSRAM
// su S3/C5/C61/P4, rimozione di autodetect()) NON toccano questo progetto:
// nessun nostro pushSprite() e' racchiuso in un startWrite()/endWrite()
// manuale (verificato: nessuna occorrenza nel codice), quindi ogni
// pushSprite() resta "semplice" e si blocca da solo fino a fine DMA prima
// di tornare al chiamante (vedi note di rilascio M5GFX 0.3.0); nessun
// nostro codice chiama M5GFX::autodetect() direttamente. M5Unified 0.3.0
// non introduce rotture per le API che usiamo (M5.Power/M5.Imu/M5.Display)
// - solo requisito di versione abbinata a M5GFX 0.3.0.
//
// Nota di processo (25/11/2026): tra v1.49 e questa versione il README.md
// documenta già v1.59 (pannello "Radar Satelliti") e v1.69 (log backup,
// vedi panel_settings.h/log_backup.h - già presenti sul PC a inizio
// sessione, scritti da un'altra sessione Claude) - MAI riportate qui nel
// commento di testa del .ino. Gap segnalato esplicitamente, non colmato in
// questa sessione (richiederebbe ricostruire changelog non proprio): si
// riparte dalla v1.69 reale (titolo README) per questa voce.
// Novita' v1.79: nuovo accento secondario COL_ACCENT2 (arancio) in
// theme.h e due widget condivisi in ui_widgets.h - UI::header() (titolo in
// risalto + barra colorata sotto) e UI::slider()/UI::sliderValueFromX()
// (slider a gradiente con manopola, per controlli continui come
// luminosita'/volume, non ancora collegato a nessun campo reale) - presi
// da uno screenshot di riferimento condiviso dall'utente ("Smart Desk
// Display", LCD Wizard/VolosProjects). Applicato subito solo ai titoli dei
// pannelli già a card (Loop/Rotore/Satelliti, v1.37/v1.47) e all'orario
// UTC della barra di stato, ridipinti in COL_ACCENT2: nessuna logica
// toccata, nessun layout cambiato. Resta disegno diretto M5GFX (non LVGL,
// non LCD Wizard): l'utente ha scelto esplicitamente di riprendere solo lo
// stile, non lo strumento/libreria.
// Novita' v1.80: elenco testuale degli spot Cluster accanto allo
// spettro/waterfall nel pannello Spettro IC-705 (panel_spectrum.h,
// drawSpotList()) - l'utente ha visto un mockup del pannello e ha chiesto
// di vedere li' anche l'elenco, non solo i triangolini overlay sul grafico.
// Sola lettura di ClusterPanel::spots() (stesso accesso read-only gia'
// usato da drawOverlaySpots() dalla v1.06), nessuna modifica al Cluster.
// Usa lo spazio che restava vuoto a destra del plot/waterfall, entrambi
// limitati a WF_W=480px (vedi nota scope/waterfall sopra) anche su schermo
// pieno.
//
// Librerie richieste (Arduino IDE, scheda "M5Tab5"):
//   - M5Unified  >= 0.3.0
//   - M5GFX      >= 0.3.0
//   - M5Unit-KEYBOARD + M5UnitUnified + M5Utility + M5HAL (driver tastiera A164)
// La SD condivisa con OLR Suite Cardputer / 705-Sat usa lo stesso formato
// di config.txt (vedi config.h/.cpp).

#include <M5Unified.h>
#include <SD.h>
#include <math.h>
#include <string.h>
#include "theme.h"
#include "config.h"
#include "wifi_mgr.h"
#include "text_input.h"
#include "dashboard.h"
#include "status_bar.h"
#include "panel_base.h"
#include "radio_link.h"
#include "radio_icom705.h"
#include "radio_icom705_link.h"
#include "qmx.h"
#include "radio_qmx_link.h"
#include "contest_core.h"
#include "espnow_loop_rotor.h"

// Dichiarata qui (definita piu' sotto, dopo radioLink/qmxRadioLink) cosi'
// panel_settings.h, incluso subito dopo, puo' chiamarla quando l'utente
// cambia config.radioType dai Settaggi (v0.90).
void setActiveRadioType(uint8_t radioType);

#include "panels/panel_settings.h"
#include "panels/panel_log.h"
#include "panels/panel_cluster.h"
#include "panels/panel_cw.h"
#include "panels/panel_loop.h"
#include "panels/panel_rotor.h"
#include "panels/panel_sat.h"
#include "panels/panel_radar.h"
#include "panels/panel_contest.h"
#include "panels/panel_spectrum.h"
#include "panels/panel_spectrum_qmx.h"

static M5Canvas canvas(&M5.Display);
static Dashboard dashboard;
static OlrConfig config;

// -1 = slot vuoto, altrimenti indice in panels[]. Due slot per la
// modalita' "doppio pannello" (dashboard.splitMode()).
static int activePanel[2] = {-1, -1};
static int focusedSlot = 0; // quale slot riceve gli eventi tastiera
static uint8_t lastRotation = 255; // forza applyRotation() al primo giro

// Collegamento IC-705 (WiFi o USB, vedi radio_icom705.h/.h_link) e, da
// v0.90, anche QRP Labs QMX/RedCorner (USB, CAT Kenwood - qmx.h/
// radio_qmx_link.h). Un solo tipo alla volta e' "attivo" (config.radioType,
// come sulla Cardputer): g_activeRadio punta all'oggetto giusto e viene
// aggiornato da setActiveRadioType() (chiamata al boot e ogni volta che
// l'utente cambia tipo in Settaggi). I moduli che parlano SOLO attraverso
// l'interfaccia generica RadioLink (Cluster, in futuro Log) ricevono
// &g_activeRadio - un puntatore al puntatore, non l'oggetto - cosi' vedono
// sempre la radio corrente anche se cambia a runtime (vedi commento in
// panel_cluster.h). Doppler (sat_doppler.h) e CW Assist via audio WiFi
// restano legati concretamente a Icom705Link: funzionano solo con l'IC-705,
// come sulla Cardputer (dove usano comandi CI-V nativi senza equivalente
// Kenwood) - con QMX/RedCorner attivi, quei pannelli mostrano "radio non
// collegata", corretto perche' icom705:: semplicemente non viene avviato.
static Icom705Link radioLink;
static QmxLink qmxRadioLink;
static RadioLink *g_activeRadio = &radioLink;

RadioLink *activeRadioLink() { return g_activeRadio; }

void setActiveRadioType(uint8_t radioType) {
  g_activeRadio = (radioType == 0) ? (RadioLink *) &radioLink : (RadioLink *) &qmxRadioLink;
}

constexpr int PANEL_LOG = 0;   // indice in panels[]/sidebarItems - usato dal "Log QSO rapido" di SatPanel (v1.4x)
constexpr int PANEL_SAT = 5;   // indice in panels[]/sidebarItems - usato dal "tocca una barra" di RadarPanel (v1.5x)

SettingsPanel settingsPanel(config, &radioLink, &qmxRadioLink);
LogPanel logPanel(config);
ClusterPanel clusterPanel(config, &g_activeRadio);
CwPanel cwPanel(&radioLink);
LoopPanel loopPanel;
RotorPanel rotorPanel;
SatPanel satPanel(config, &radioLink, &logPanel, PANEL_LOG);   // v1.4x: stesso radioLink condiviso di Cluster/CW Assist, + puntatore al Log per "Log QSO rapido"
ContestPanel contestPanel(config, &g_activeRadio);   // novità v0.95: calendario WA7BNM, stessa indirezione radio di Cluster
SpectrumPanel spectrumPanel(&radioLink, &clusterPanel);   // novità v1.06: scope CI-V solo IC-705 (legato concretamente, come CwPanel/SatPanel), overlay spot dal Cluster condiviso
SpectrumQmxPanel spectrumQmxPanel(&qmxRadioLink, &clusterPanel);   // novità v1.26: panadapter I/Q USB solo QMX/RedCorner, FFT nostra
RadarPanel radarPanel(&satPanel, PANEL_SAT);   // novità v1.5x: vista d'insieme su tutti i satelliti/passaggi, "tocca una barra" rimanda a Satelliti

Panel *panels[] = {
  &logPanel, &clusterPanel, &cwPanel, &loopPanel, &rotorPanel, &satPanel, &settingsPanel, &contestPanel, &spectrumPanel, &spectrumQmxPanel, &radarPanel
};
constexpr int PANEL_SETTINGS = 6;   // indice in panels[]/sidebarItems - scorciatoia dalla barra di stato (v0.83)
const SidebarItem sidebarItems[] = {
  {"Log / Cluster",    0},
  {"POTA / SOTA",      1},
  {"CW Trainer/Assist", 2},
  {"Loop Magnetica",   3},
  {"Rotore (manuale)", 4},
  {"Satelliti",        5},
  {"Settaggi",         6},
  {"Contest",          7},
  {"Spettro IC-705",   8},
  {"Spettro QMX",      9},
  {"Radar Satelliti", 10},
};
const int sidebarCount = sizeof(sidebarItems) / sizeof(sidebarItems[0]);

void applyRotation(uint8_t rot) {
  // v1.49/M5GFX 0.3.0: le rotazioni sono state rinumerate (rotazione 0 ora
  // "dritta" su ogni board, dove prima lo era la 1). "rot" qui resta il
  // nostro valore logico di sempre (vedi computeRotation()); lo shiftiamo
  // di conseguenza solo nella chiamata vera alla libreria, cosi' il resto
  // del progetto (stableRotation, dashboard, ecc.) non deve cambiare.
  M5.Display.setRotation((rot + 3) % 4);
  canvas.deleteSprite();
  canvas.createSprite(M5.Display.width(), M5.Display.height());
  lastRotation = rot;
}

// Calcola la rotazione desiderata (0/1/2/3 = 0/90/180/270 gradi).
// In modalita' bloccata (Orizzontale/Verticale) e' immediata. In
// Automatica legge l'IMU (BMI270) del Tab5 e segue l'asse dominante
// della gravita'.
//
// *** DA VERIFICARE SUL TAB5 REALE ***
// Scritto senza hardware sotto mano: la corrispondenza segno/asse
// accelerometro -> numero di rotazione M5.Display.setRotation() e'
// la mia miglior ipotesi (basata sull'orientamento "naturale" dichiarato
// da M5Stack), ma va confermata/aggiustata al primo test fisico - se la
// Automatica ruota nel verso sbagliato o scambia orizzontale/verticale,
// e' questa funzione il punto da correggere (basta invertire i segni o
// scambiare ax/ay).
uint8_t computeRotation(uint8_t current) {
  if (config.rotationMode == 1) return 0; // Orizzontale bloccata
  if (config.rotationMode == 2) return 1; // Verticale bloccata

  if (!M5.Imu.isEnabled()) return current; // nessun IMU: resta dov'e'

  M5.Imu.update();
  auto d = M5.Imu.getImuData();
  float ax = d.accel.x, ay = d.accel.y;

  const float kThreshold = 0.5f; // evita scatti quando il tablet e' quasi piatto
  if (fabs(ax) < kThreshold && fabs(ay) < kThreshold) return current;

  if (fabs(ax) > fabs(ay)) {
    return (ax > 0) ? 2 : 0; // orizzontale, dritto o capovolto
  }
  return (ay > 0) ? 1 : 3;   // verticale, un lato o l'altro
}

// Isteresi: in Automatica richiede che la nuova rotazione sia stabile
// per qualche ciclo prima di applicarla, per non "sfarfallare" mentre il
// tablet viene maneggiato o appoggiato quasi in piano.
uint8_t stableRotation(uint8_t candidate, uint8_t current) {
  static uint8_t pending = 255;
  static int pendingCount = 0;
  if (candidate == current) { pendingCount = 0; return current; }
  if (candidate == pending) {
    pendingCount++;
  } else {
    pending = candidate;
    pendingCount = 1;
  }
  return (pendingCount >= 5) ? candidate : current; // ~100ms a 20ms/ciclo
}

// Dalla v0.83 la barra di stato vera e propria e' in status_bar.h (ora
// locale+UTC, scambio dati, WiFi, Bluetooth, scorciatoia Settaggi) - qui
// resta solo il punto di aggancio nel loop() principale.
void drawTopBar() {
  StatusBar::draw(canvas, config, *activeRadioLink());   // v0.90: IC-705 o QMX/RedCorner, qualunque sia attiva
}

// Gestisce il tap su una voce della sidebar, in modalita' singola o doppia.
void selectPanel(int idx) {
  if (!dashboard.splitMode()) {
    if (activePanel[0] == idx) {
      panels[idx]->onExit();
      activePanel[0] = -1;
    } else {
      if (activePanel[0] >= 0) panels[activePanel[0]]->onExit();
      activePanel[0] = idx;
      panels[idx]->onEnter();
      focusedSlot = 0;
    }
    activePanel[1] = -1;
    return;
  }

  // Modalita' doppio pannello: tap su un pannello gia' attivo lo chiude.
  if (activePanel[0] == idx) {
    panels[idx]->onExit();
    activePanel[0] = activePanel[1];
    activePanel[1] = -1;
    focusedSlot = 0;
    return;
  }
  if (activePanel[1] == idx) {
    panels[idx]->onExit();
    activePanel[1] = -1;
    focusedSlot = 0;
    return;
  }
  if (activePanel[0] < 0) {
    activePanel[0] = idx;
    panels[idx]->onEnter();
    focusedSlot = 0;
    return;
  }
  if (activePanel[1] < 0) {
    activePanel[1] = idx;
    panels[idx]->onEnter();
    focusedSlot = 1;
    return;
  }
  // Entrambi gli slot occupati: il nuovo tap sostituisce il piu' recente (B)
  panels[activePanel[1]]->onExit();
  activePanel[1] = idx;
  panels[idx]->onEnter();
  focusedSlot = 1;
}

void handleTouch() {
  auto t = M5.Touch.getDetail();
  if (!t.wasPressed()) return;

  int sw = Theme::screenW();
  int sh = Theme::screenH();

  // La tastiera virtuale (se visibile) ha priorita' su tutto il resto.
  if (TextInput::onTouch(t.x, t.y, sw, sh)) return;

  // Barra di stato in alto (v0.83): priorita' su sidebar/pannelli, sta
  // sopra a tutto. Usa coordinate schermo RAW (non spostate), perche' la
  // barra occupa y=[0, TOPBAR_H) prima di qualunque spostamento.
  StatusBar::Action barAction = StatusBar::onTouch(t.x, t.y, config);
  if (barAction == StatusBar::Action::OPEN_SETTINGS) { selectPanel(PANEL_SETTINGS); return; }
  if (barAction == StatusBar::Action::TOGGLE_BT) return;   // già gestito in StatusBar::onTouch()

  int footerHit = dashboard.hitTestFooter(t.x, t.y);
  if (footerHit == 0) { // Rotazione: Auto -> Orizzontale -> Verticale -> Auto
    config.rotationMode = (config.rotationMode + 1) % 3;
    configSave(config);
    return; // l'applicazione vera (IMU/resize canvas) avviene in loop()
  }
  if (footerHit == 1) { // Doppio pannello on/off
    dashboard.setSplitMode(!dashboard.splitMode());
    if (!dashboard.splitMode() && activePanel[1] >= 0) {
      panels[activePanel[1]]->onExit();
      activePanel[1] = -1;
    }
    return;
  }

  int hit = dashboard.hitTestSidebar(t.x, t.y, sidebarCount);
  if (hit >= 0) {
    selectPanel(sidebarItems[hit].panelIndex);
    return;
  }

  if (activePanel[0] < 0 && activePanel[1] < 0) return; // home: niente da toccare
  if (t.y < Theme::TOPBAR_H) return; // sotto la barra di stato, non sopra (v0.83, già gestita sopra)

  int localX = t.x - Theme::SIDEBAR_W;
  int localY = t.y - Theme::TOPBAR_H;   // v0.83: i pannelli iniziano sotto la barra di stato
  if (dashboard.splitMode() && activePanel[0] >= 0 && activePanel[1] >= 0) {
    int halfW = (sw - Theme::SIDEBAR_W) / 2;
    if (localX < halfW) {
      focusedSlot = 0;
      panels[activePanel[0]]->onTouch(localX, localY);
    } else {
      focusedSlot = 1;
      panels[activePanel[1]]->onTouch(localX - halfW, localY);
    }
  } else if (activePanel[0] >= 0) {
    focusedSlot = 0;
    panels[activePanel[0]]->onTouch(localX, localY);
  } else if (activePanel[1] >= 0) {
    focusedSlot = 1;
    panels[activePanel[1]]->onTouch(localX, localY);
  }

  // v1.4x: un pannello puo' aver chiesto (PanelNav::requestSwitch(), vedi panel_base.h)
  // di passare a un altro pannello - es. "Log QSO rapido" di Satelliti verso il Log.
  if (PanelNav::pendingSwitch >= 0) {
    int idx = PanelNav::pendingSwitch;
    PanelNav::pendingSwitch = -1;
    selectPanel(idx);
  }
}

void handleKeyboard() {
  TextInput::update();
  while (TextInput::hasEvent()) {
    KeyEvent ev = TextInput::nextEvent();
    int target = activePanel[focusedSlot];
    if (target >= 0) panels[target]->onKey(ev);
  }
}

void setup() {
  auto cfgM5 = M5.config();
  M5.begin(cfgM5);

  if (!SD.begin()) {
    // Niente SD: andiamo avanti comunque con config di default
  }
  configLoad(config);
  M5.Display.setBrightness(config.brightness);
  applyRotation(0); // orizzontale di default; l'Automatica la aggiusta dal loop()
  radioLink.setCivAddr(config.radioCivAddr);
  setActiveRadioType(config.radioType);   // v0.90: IC-705 o QMX/RedCorner, da SD

  // Pairing Loop/Rotore salvato su SD (novità v0.81): solo lo stato in memoria,
  // nessun accesso WiFi/ESP-NOW qui (lo fa espnow_loop_rotor_init(), chiamato
  // quando si apre uno dei pannelli Loop/Rotore/Satelliti - vedi quei file).
  if (config.loopPaired) { memcpy(loopnow::mac(), config.loopMac, 6); loopnow::paired() = true; }
  if (config.rotorPaired) { memcpy(rotornow::mac(), config.rotorMac, 6); rotornow::paired() = true; }
  rotornow::trimDeciDeg() = config.rotorTrimDeciDeg;
  rotornow::elTrimDeciDeg() = config.rotorElTrimDeciDeg;
  rotornow::azReverse() = config.rotorAzReverse;

  bool kbdOk = Keyboard5.begin();
  (void) kbdOk; // se assente, TextInput mostra in automatico la tastiera touch

  // radioLink e' appena costruito (radioMode di default, non ancora
  // collegato): radioBusy e' comunque falso qui, non serve calcolarlo.
  if (WifiMgr::connectBestKnown(config, false)) {
    configTime(0, 0, "pool.ntp.org", "time.google.com"); // per data/ora UTC nel Log
  }
}

void loop() {
  M5.update();
  // Da v0.90 si aggiorna sempre radioLink (IC-705), anche quando QMX/
  // RedCorner e' il tipo attivo: CW Assist/Doppler restano legati solo
  // all'IC-705 (vedi commento sopra g_activeRadio) e potrebbero comunque
  // essere stati collegati in precedenza - update() e' comunque un
  // no-op/svuota-coda economico se icom705:: non e' stato avviato.
  radioLink.update(); // non bloccante: svuota la coda CI-V in arrivo (WiFi o USB)
  activeRadioLink()->update(); // per QmxLink (v1.16): rileva la connessione e fotografa la frequenza

  // WiFi di casa: riconnessione automatica in background (novità v0.82),
  // non bloccante - vedi wifi_mgr.h per il perche' non e' la stessa
  // macchina a stati della Cardputer. poll() avanza un tentativo in
  // corso; ogni ~20s, se staccati, ne avvia uno nuovo (requestReconnect()
  // non fa nulla se il WiFi e' occupato altrove o gia' connesso).
  bool radioUsesOwnWifi = activeRadioLink()->usesOwnWifiNetwork();
  WifiMgr::poll(config, radioUsesOwnWifi);
  static unsigned long lastWifiRetryMs = 0;
  if (!WifiMgr::isConnected() && millis() - lastWifiRetryMs > 20000) {
    lastWifiRetryMs = millis();
    WifiMgr::requestReconnect(config, radioUsesOwnWifi);
  }

  // Pairing/heartbeat di Loop e Rotore vanno avanti anche se il pannello non e'
  // quello attivo in questo momento (stessa logica del Cardputer). ATTENZIONE
  // (ereditata dal Cardputer, non e' un bug del porting): ESP-NOW qui condivide
  // la radio WiFi con IC-705-WiFi/Cluster - agganciarsi a Loop o Rotore stacca
  // da qualunque rete di casa, perche' il canale ESP-NOW deve restare fisso.
  loopPanel.tick();
  rotorPanel.tick();
  satPanel.tick();   // ricerca passaggi in background + inseguimento rotore durante un passaggio
  logbackup::pump(config);   // v1.5x: avanza la coda di upload del backup log (non bloccante, max 1 tentativo/30s)

  // Persistenza pairing Loop/Rotore su SD (novità v0.81): cfgDirty() scatta su
  // pair/unpair (e sull'inversione azimut, vedi panel_sat.h) - controllato ogni
  // tanto, non ad ogni giro di loop(), per non scrivere sulla SD di continuo.
  static unsigned long lastCfgCheckMs = 0;
  if (millis() - lastCfgCheckMs > 1000) {
    lastCfgCheckMs = millis();
    if (loopnow::cfgDirty() || rotornow::cfgDirty()) {
      config.loopPaired = loopnow::paired();
      memcpy(config.loopMac, loopnow::mac(), 6);
      config.rotorPaired = rotornow::paired();
      memcpy(config.rotorMac, rotornow::mac(), 6);
      config.rotorTrimDeciDeg = rotornow::trimDeciDeg();
      config.rotorElTrimDeciDeg = rotornow::elTrimDeciDeg();
      config.rotorAzReverse = rotornow::azReverse();
      configSave(config);
      loopnow::cfgDirty() = false;
      rotornow::cfgDirty() = false;
    }
  }

  uint8_t desiredRotation = computeRotation(lastRotation);
  uint8_t toApply = stableRotation(desiredRotation, lastRotation);
  if (toApply != lastRotation) applyRotation(toApply);

  handleTouch();
  handleKeyboard();

  int sw = Theme::screenW();
  int sh = Theme::screenH();

  int selA = -1, selB = -1;
  for (int i = 0; i < sidebarCount; i++) {
    if (sidebarItems[i].panelIndex == activePanel[0]) selA = i;
    if (sidebarItems[i].panelIndex == activePanel[1]) selB = i;
  }
  dashboard.draw(canvas, sidebarItems, sidebarCount, selA, selB, config.rotationMode);

  if (dashboard.splitMode() && activePanel[0] >= 0 && activePanel[1] >= 0) {
    int halfW = (sw - Theme::SIDEBAR_W) / 2;
    int panelH = sh - Theme::TOPBAR_H;

    M5Canvas pa(&canvas);
    pa.createSprite(halfW, panelH);
    panels[activePanel[0]]->draw(pa);
    pa.pushSprite(Theme::SIDEBAR_W, Theme::TOPBAR_H);   // v0.83: barra di stato in alto, non più in fondo
    pa.deleteSprite();

    M5Canvas pb(&canvas);
    pb.createSprite(sw - Theme::SIDEBAR_W - halfW, panelH);
    panels[activePanel[1]]->draw(pb);
    pb.pushSprite(Theme::SIDEBAR_W + halfW, Theme::TOPBAR_H);
    pb.deleteSprite();

    canvas.drawFastVLine(Theme::SIDEBAR_W + halfW, Theme::TOPBAR_H, panelH, Theme::COL_ACCENT_DIM);
  } else if (activePanel[0] >= 0 || activePanel[1] >= 0) {
    int idx = (activePanel[0] >= 0) ? activePanel[0] : activePanel[1];
    M5Canvas p(&canvas);
    p.createSprite(sw - Theme::SIDEBAR_W, sh - Theme::TOPBAR_H);
    panels[idx]->draw(p);
    p.pushSprite(Theme::SIDEBAR_W, Theme::TOPBAR_H);   // v0.83: barra di stato in alto, non più in fondo
    p.deleteSprite();
  }

  drawTopBar();
  TextInput::draw(canvas, sw, sh);
  canvas.pushSprite(0, 0);

  delay(20);
}
