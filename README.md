# OLR Suite Tab5 — v2.13

Porting/redesign della OLR Suite QRP (nata per il Cardputer ADV) sul
**M5Stack Tab5** (ESP32-P4, schermo touch 5" 1280×720, 32MB PSRAM, tastiera
fisica A164 via I2C). Il Tab5 non e' ancora arrivato (previsto ~10 giorni
dal 20/11/2026): tutto da v0.20 in poi e' scritto "alla cieca", senza test
su hardware reale — solo la v0.1 era stata compilata live sul PC.

## Novità v2.13 (04/12/2026) — CW Assist, WiFi stabile, UI veloce

**CW Assist (decoder CW)**
- Decodifica funzionante da **WiFi AP del 705** (audio UDP), **microfono del Tab5** e **USB**; frequenza del tono e modo (CW/CW-R) letti dalla radio via CI-V (0x14 0x09, 0x04).
- Decodifica in un **task FreeRTOS dedicato** (indipendente dai tempi del disegno): niente più audio perso e testo spazzatura quando lo schermo è lento.
- **Demo** integrata (CW sintetico con nominativi) per provare il decoder; si ferma dopo un giro.
- Microfono: conflitto I2S Speaker/Mic risolto, scelta del canale (auto/sin/des) toccando la riga diagnostica, diagnostica a schermo per WiFi/USB/mic.
- A capo del testo decodificato calcolato sulla larghezza reale del font.
- Un **locatore** (es. JN35AB) non viene più scambiato per un nominativo.
- La sorgente **USB** è sempre selezionabile; se la radio non è collegata via cavo il pannello spiega cosa fare.

**Stabilità WiFi**
- Eliminati i riavvii legati a connessione/disconnessione (Loop, Rotore, sessione WiFi del 705): il WiFi non viene più spento e riacceso (ESP-Hosted/SDIO), con 4 s di quiete prima della riconnessione alla rete di casa.

**Interfaccia**
- Push dello schermo con **PPA** (rotazione hardware): ~49 ms invece di ~750 ms; touch molto più reattivo. Disattivabile con `OLR_PPA_PUSH 0`.
- Tastiera fisica: riprova ogni 3 s con test I2C leggero (niente più rallentamenti a tastiera assente).
- Splash di avvio in **orizzontale**; immagine opzionale con `splash_image.h` (PNG).
- **Spot POTA/SOTA** meno invasivi: pulsante a 3 stati (tutti / senza POTA-SOTA / nessuno) su Spettro e Home, etichette sul grafico senza sovrapposizioni.

## Novità v1.90 (28/11/2026) — revisione generale del codice prima dell'arrivo del Tab5

Prima prova di compilazione dal v0.1 (sul PC di Claude, non ancora con
Arduino IDE: controllo di sintassi/tipi con g++ e clang++, header reali di
M5GFX/M5Unified 0.3.0 e USB Host di ESP-IDF 5.5 per le firme, simulazioni
per il resto) + rilettura di tutti i pannelli. Trovato e corretto:

**Errori che impedivano la compilazione** (il .ino non sarebbe compilato):
- `OLR_Suite_Tab5.ino`: usava ancora `StatusBar::Action::TOGGLE_BT`,
  tolto in v1.17.
- `panels/panel_cw.h`: usava `Theme::COL_RX`, mai definito (aggiunto in
  `theme.h`).
- `radio_icom705.h`: `mode()` restituiva un `uint8_t` come `enum Mode`
  senza cast.

**Bug veri (a runtime)**:
- `qmx.h`: `g_radioName[17]` ma ci veniva copiato
  "QMX/RedCorner (CDC generico)" (29 byte) → scrittura fuori dal buffer
  (corruzione di memoria) collegando un RedCorner. Ora 32 byte + snprintf.
- `sat_doppler.h`: in modo "Ricerca" sui lineari la variabile `rx` non
  era inizializzata e finiva nel valore RX mostrato.
- **Settaggi**: le righe superavano l'altezza dello schermo — tutta la
  sezione Radio, compreso **[ COLLEGA ]**, era fuori schermo e
  irraggiungibile. Pannello riscritto a **3 schede** (Generale / WiFi /
  Radio); aggiunte le **password WiFi** (prima c'era solo lo SSID) e la
  **luminosità** (passi 20-100%).
- **Font**: nessun canvas impostava un font, quindi tutto il testo usava il
  Font0 6x8 di M5GFX: a TXT_BODY sarebbe stato alto ~10 px (≈1 mm sul 5").
  Ora `Theme::applyFont()` (FreeMonoBold9pt7b, monospazio, ~13x22 px a
  TXT_BODY, la misura per cui i layout erano pensati) — un solo punto da
  cambiare dopo la prova su schermo. Tolti i caratteri non ASCII che il
  font non ha (simbolo di grado, punto centrale).
- **Orologio**: l'NTP partiva solo se il WiFi c'era già all'avvio; se
  arrivava dopo, l'ora non si sincronizzava mai. Ora parte appena il WiFi
  è collegato e, ad ogni sincronizzazione, l'ora viene salvata nell'**RTC
  del Tab5** → in portatile/POTA senza rete l'orologio è giusto dal boot.
- **Light QRP Log**: l'avviso DUPE non compariva mai (azzerato subito dopo
  il calcolo) — ora appare appena confermato il nominativo; niente più
  QSO salvati con nominativo vuoto; ricarica del file del giorno se cambia
  la data UTC o arriva l'NTP; con la tastiera touch aperta il modulo
  scorre per tenere visibile il campo in modifica.
- **Cluster**: la selezione era per posizione e i nuovi spot la facevano
  scivolare → "Vai in QRG" poteva mandare la radio sullo spot sbagliato;
  login anche con prompt "login: " e una volta sola; "Vai in QRG" fuori dal
  pannello in doppio pannello.
- **Contest / CW Assist**: elementi sovrapposti (riga di stato sopra il
  bottone "Aggiorna"; bottone "Pulisci testo" sopra la riga WPM/Tono).
- **Radar Satelliti** aperto per primo: diceva "Locatore non impostato"
  anche col locatore in Settaggi.
- **Backup log**: con l'URL irraggiungibile bloccava l'interfaccia qualche
  secondo ogni 30 s; ora attesa crescente fino a 10 minuti.
- **Card "Dati satellite"**: il contenuto usciva di ~50 px dalla card.
- **Barra di stato in verticale**: i 5 box finivano sopra l'orologio; ora
  versione compatta sotto i 1000 px di larghezza.

**Migliorie**:
- Home: i widget "Prossimo satellite" e "Ultimi spot Cluster/POTA" ora
  mostrano dati veri (erano "(da portare)").
- Ricerca passaggi **automatica** (all'avvio e ogni 6 ore) e passaggio al
  satellite successivo quando quello selezionato è finito.
- Log: **STATION_CALLSIGN / OPERATOR / MY_GRIDSQUARE** nell'ADIF (utili per
  POTA), **FREQ** e banda dal VFO se una radio è collegata, **RST**
  proposto in base al modo (599 CW, 59 fonia).
- Cluster: all'avvio chiede gli ultimi 30 spot (`sh/dx 30`, come la
  Cardputer); filtro modo che usa anche le frequenze FT8 e i segmenti CW
  (prima cercava la parola solo nel commento).
- IC-705: la frequenza si aggiorna anche girando la manopola (CI-V
  Transceive, comando 0x00).
- Tastiera touch: nuova riga di simboli `/ - . , ? : ' +` (servono per
  nominativi /P, parchi POTA, URL e per il CW Trainer dal livello 13 in
  poi); tastiera A164: punteggiatura e Maiusc+cifre.
- Canvas dei pannelli tenuti in vita invece di creare/distruggere ~1,5 MB
  di PSRAM ogni 20 ms.
- Etichette della sidebar allineate ai pannelli ("Light QRP Log",
  "Cluster/POTA-SOTA").

**Da verificare sul Tab5 vero**: dimensione del font (se piccolo:
FreeMonoBold12pt7b in `theme.h`), `M5.Rtc` abilitato sul Tab5, layout delle
3 schede Settaggi, nuova riga simboli della tastiera, punteggiatura della
A164 (layout US ipotizzato), `sh/dx 30` sul cluster usato.

## Cosa c'è già
- Inizializzazione display/touch via M5Unified + M5GFX (doppio buffer con
  `M5Canvas`).
- Dashboard con **sidebar sempre visibile** + area pannello, dimensioni
  sempre calcolate a runtime (`Theme::screenW()/screenH()`).
- **Barra di stato in alto, su ogni schermata** (novità v0.83, stile
  telefono): ora UTC + ora locale (fuso impostabile in Settaggi, offset
  fisso senza cambio automatico ora legale/solare), iconina "scambio dati"
  che si accende davvero quando CAT/Cluster/ESP-NOW scambiano qualcosa,
  WiFi (barre di segnale + SSID/stato, tocca per andare ai Settaggi),
  Bluetooth (stato acceso/spento persistito - **non ancora una radio BT
  vera**: il Tab5/ESP32-P4 passa dal coprocessore ESP32-C6, da verificare
  se/come esporla), scorciatoia "Impostazioni".
- **Tastiera A164 fisica** (libreria M5Unit-KEYBOARD, confermata e
  compilata con successo in v0.1) in modalita' HID.
- **Tastiera virtuale touch** (`virtual_keyboard.h` + `text_input.h`): si
  apre da sola quando entri in un campo di testo e la A164 NON e'
  collegata.
- **Rotazione schermo**: Automatica (IMU/BMI270, con isteresi — *segno/asse
  da verificare sul hardware reale*, vedi `computeRotation()`), Orizzontale
  bloccata, Verticale bloccata. Pulsante "Rotazione" in fondo alla
  sidebar o campo in Settaggi.
- **Doppio pannello**: pulsante "Doppio: ON/OFF" in fondo alla sidebar,
  due moduli affiancati (es. Log + Cluster), tastiera indirizzata al
  pannello toccato per ultimo.
- Config su SD **condivisa** con OLR Suite Cardputer / 705-Sat: da v0.40
  usa le stesse chiavi (`CALL`, `LOC`, `RMODE/RSSID/RWPASS/RIP/RUSER/
  RPASS/RCIV`, `CLHOST/CLPORT`, `BRIGHT`, `SLEEP`, `WIFIn_SSID/PASS`) e lo
  stesso file `/suite_config.txt` in radice SD — la stessa SD scheda puo'
  passare da un dispositivo all'altro senza reimpostare nulla in comune
  (fallback di lettura su `/OLR_TAB5/config.txt` per le versioni Tab5
  precedenti alla v0.40).
- Pannello **Settaggi**: nominativo, locatore, rotazione schermo, 4 SSID
  WiFi, host/porta DX Cluster, **sezione Radio IC-705** (modo di
  collegamento, rete/IP, utente/password, pulsante Collega/Scollega).
- **Riconnessione WiFi di casa robusta** (novità v0.82): tutte le 4 reti
  note vengono provate in ordine di segnale (non solo la più forte), e
  se ci si stacca si ritenta da sola - all'apertura di Cluster o del
  pannello Radio (modo "Rete di casa"), e comunque ogni ~20s - senza
  bloccare l'interfaccia e senza toccare il WiFi mentre e' impegnato
  altrove (Loop/Rotore/Satelliti a schermo, o radio collegata alla
  propria rete AP).
- **Light QRP Log**: inserimento QSO (nominativo, banda, modo, RST TX/RX,
  locatore, parco POTA, note), dupe-check in sessione, contatore QSO
  POTA, salvataggio ADIF semplificato su
  `/OLR_TAB5/LOG/log_YYYYMMDD.adi`. Da v0.50: **rilegge l'ADIF del giorno
  da SD** all'ingresso nel pannello (i QSO di oggi restano visibili anche
  dopo un riavvio) e **precompila banda/modo** dall'ultimo QSO loggato
  (comodo per il logging rapido in sequenza durante un'attivazione POTA).
- **Cluster DX / POTA-SOTA**: client telnet, lista spot filtrabile per
  banda/modo, evidenziazione spot con "POTA"/"SOTA" nel commento,
  pulsante "Vai in QRG" (attivo solo se la radio e' collegata via
  `RadioLink`). *Login automatico e parsing scritti per il formato
  DXSpider/AR-Cluster più comune — da verificare/aggiustare al primo
  collegamento vero, vedi note in `panel_cluster.h`.*
- **CW Trainer** (metodo Koch): genera e suona (via `M5.Speaker`)
  sequenze di caratteri CW a velocità regolabile (WPM), l'utente scrive
  cosa ha sentito, il livello sale dopo risposte corrette consecutive.
- **CW Assist** (novità v0.50) — `cw_decoder.h` + `cw_assist_audio.h`,
  **PORTATO dalla OLR Suite Cardputer v2.8** (il motore `cwdecoder.h` è
  identico, nessuna dipendenza hardware: filtro Goertzel + soglia
  adattiva + stima automatica del WPM): decodifica il CW in testo da due
  sorgenti audio scelte a schermo, con avvia/ferma, modo tono (fisso/
  vicino/automatico) e sensibilità regolabili:
  - **Audio IC-705 via WiFi** (48 kHz, dalla sessione audio del
    collegamento di rete — si attiva da sola quando la radio è connessa
    in modo WiFi).
  - **Microfono del Tab5** (API generica M5Unified, *** guadagno e
    livelli NON ancora tarati: specifici del Cardputer ADV (codec
    ES8311) non portati, da verificare/calibrare sul Tab5 reale ***).
  - Non portati da `cwassist.h`: tasto CW/break-in via CI-V (keyer, non
    "assistenza all'ascolto"), riconoscimento del contesto QSO
    (`cwactx.h`) — lasciati per un secondo passo.
- **Collegamento IC-705 reale** (novità v0.40) — `radio_icom705.h` +
  `radio_icom705_link.h`, **PORTATO dal codice già funzionante della OLR
  Suite Cardputer v2.8** dell'utente (file `icom705.h`), non riscritto da
  zero:
  - **WiFi** (modo AP del 705, o rete di casa/hotspot con IP + utente +
    password "Network" impostati nei Remote Settings del 705): protocollo
    di rete Icom completo — handshake, login, token, apertura canale
    CI-V (porte UDP 50001/50002, più 50003 per l'audio se richiesto in
    futuro per CW Assist).
  - **USB** (cavo, nessun login): Host USB nativo via `usb/usb_host.h`
    (ESP-IDF), ricerca automatica della porta seriale CDC-ACM del 705 e
    frame CI-V diretti. Usa lo stesso stack USB Host confermato
    funzionante sul Tab5/ESP32-P4 da altri progetti (es. OrcSDR, che lo
    usa per un dongle RTL-SDR) — *non ancora testato con l'IC-705 vero*.
    La sola parte NON portata è la diagnostica USB a basso livello sui
    registri hardware (specifica dell'ESP32-S3 del Cardputer): resta
    disattivata sul Tab5 finché non si verifica il nome/contenuto della
    struct registri per il P4 (non serve per parlare con la radio, solo
    per un eventuale schermo diagnostico).
  - Un solo `Icom705Link` condiviso (in `OLR_Suite_Tab5.ino`), passato a
    Cluster e ai futuri moduli (Log, Rotore) tramite l'interfaccia comune
    `RadioLink`. Si collega/scollega dal pannello Settaggi.
- **Collegamento QRP Labs QMX e RedCorner/uSDX+** (novità v0.90) —
  `qmx.h`, **PORTATO identico dal file omonimo della Cardputer** (CAT
  ASCII stile Kenwood TS-480 via USB, stessa infrastruttura USB Host di
  `radio_icom705.h`) + `radio_qmx_link.h` (adattatore `RadioLink`, come
  per l'IC-705). Nuovo campo "Tipo radio" in Settaggi (`config.radioType`)
  sceglie quale radio è attiva — IC-705, QMX o RedCorner (stesso
  protocollo della QMX, cambia solo il nome mostrato) — una alla volta,
  come sulla Cardputer; Cluster ("Vai in QRG") funziona con qualunque
  delle due sia attiva. Il Doppler dei satelliti e l'audio WiFi del CW
  Assist restano legati solo all'IC-705 (nessun equivalente Kenwood dei
  comandi CI-V per split/VFO/toni — stessa limitazione della Cardputer,
  non un gap introdotto qui). Gli Xiegu G90/X6100 della Cardputer **non**
  sono stati portati: l'utente non li possiede.
  - **Etichetta diagnostica per VID/PID** (novità v0.96): `qmx.h` distingue
    ora "QMX" (VID 0x0483/PID 0xA34C, dal manuale CAT QRP Labs) da
    "QMX/RedCorner (CDC generico)" quando il dispositivo USB trovato ha
    un'identità diversa — solo per il log/Settaggi, non cambia a quale
    radio ci si collega (resta la scelta dell'utente in `radioType`).
    Verifica incrociata (non copia di codice, quel progetto è GPLv3) col
    progetto open-source "QMX+ Panadapter" di Steffen Lav OZ1LAV
    (github.com/SteffenLav/qmx-panadapter) e col manuale CAT QRP Labs:
    confermano anche che la QMX espone due interfacce CDC sulla stessa USB
    (nota ora in `qmx.h`, non ancora usata) e che il comando `Q9 1;`
    abilita l'uscita I/Q grezza a 48kHz sulla scheda audio USB — utile se
    in futuro vorremo un panadapter nostro, non implementato ora. Baud CAT
    attuale (115200) da riverificare al primo collegamento vero contro il
    38400 indicato dal manuale/da quel progetto (vedi commento in `qmx.h`).
- **Calendario contest WA7BNM** (novità v0.95) — nuovo pannello
  "Contest": lista/dettaglio dei prossimi contest (mode dedotto dal
  titolo, finestra oraria, periodicità, link alla pagina WA7BNM) con
  aggiornamento manuale dal feed RSS di contestcalendar.com e cache su SD
  (`/OLR_TAB5/CONTEST/cache.txt`). `contestcal.h` **PORTATO identico**
  dal file omonimo della Cardputer (parsing del feed, puro C++ senza
  Arduino); `contest_core.h` nuovo, **ADATTATO**: stesso schema
  HTTPClient/WiFiClientSecure già usato per i TLE dei satelliti
  (`sat_core.h`) al posto del download auto-contenuto della Cardputer, e
  WifiMgr (non bloccante) al posto del suo connetti/scollega interno.
  Tabella "tipica" hardcoded (19 contest principali, scambio compreso —
  il feed RSS non lo dà) usata come fallback finché non si è mai
  scaricato nulla, esattamente come sulla Cardputer. Modo **"Contest"**
  nel Light QRP Log (pulsante dedicato): aggiunge scambio ricevuto e
  progressivo inviato, salvati in ADIF come `SRX_STRING`/`STX` (stessi
  tag della Cardputer) — il progressivo si autoincrementa e persiste su
  SD tra un riavvio e l'altro.
- **Loop Magnetica** (novità v0.60) e **Rotore az/el, controllo manuale**
  (novità v0.60) — `espnow_loop_rotor.h` + `OLR_LoopProto.h` +
  `RotorProto.h`, **PORTATI dal client ESP-NOW della OLR Suite Cardputer
  v2.8** (protocolli identici, motore di pairing/heartbeat portato senza
  modifiche concettuali):
  - **Loop**: pairing, muovi a passi relativi (±1/10/50/200/1000),
    azzera (calibrazione), STOP, le 8 memorie banda→posizione (vai/salva),
    limiti min/max letti dalla ESP32 della Loop.
  - **Rotore**: pairing, comando manuale AZ/EL in gradi SERVO (±5° per
    tocco), VAI, PARK (centro 135°/135°), STOP, e da **v0.84** trim
    meccanico AZ/EL (bussola/zero elevazione) con tasti ±1.0° - persistito
    su SD, prima modificabile solo da codice.
  - **Grafica ridisegnata a card (v1.37)**: stesso stile scuro con card a
    bordo sottile, badge "pill" di stato (verde/ambra/grigio) e bottoni
    colorati per funzione, voluto a somiglianza della web app del rotore
    (`http://192.168.4.1/app`, vedi `ESPNOW_Rotore_HTTP.ino`) — nuovo file
    condiviso `ui_widgets.h` (`UI::card/pill/button`), pensato come punto
    di partenza per lo stesso stile sui prossimi pannelli. Nessuna
    funzione nuova, solo il disegno; tutto resta su un'unica schermata,
    senza scrolling.
  - *** ATTENZIONE (ereditata dal Cardputer, non un bug del porting) ***:
    Loop/Rotore via ESP-NOW condividono la radio WiFi con IC-705-WiFi e
    Cluster — agganciarsi all'uno o all'altro stacca da qualunque rete
    di casa, perché il canale ESP-NOW deve restare fisso. Non si possono
    usare contemporaneamente.
  - Pairing **persistente su SD** (novità v0.81): chiavi `LOOPMAC`/
    `ROTORMAC`/`ROTORTRIM`/`ROTORELTRIM`/`ROTORAZREV` in `config.txt`,
    stesse della Cardputer. Aprire il pannello Loop, Rotore o Satelliti
    riaggancia da solo un pairing già salvato (porta su ESP-NOW, nessun
    "Cerca ricevitore" da ripetere) — non serve più ripetere il pairing
    ad ogni riavvio.
  - *** Bug corretto in v0.70 ***: `mac()` (MAC del peer abbinato)
    restituiva un riferimento a `uint8_t` invece di un puntatore
    `uint8_t*` — usato in `memcpy`/`esp_now_send`/assegnazioni a
    `const uint8_t*`, non avrebbe compilato. Corretto prima di scrivere
    il motore Satelliti, che si appoggia allo stesso `rotornow::mac()`.
- **Satelliti** (novità v0.70) — `sat_core.h`, **PORTATO dal motore
  satellitare della OLR Suite Cardputer v2.8** (sezione `FEAT_SAT` del
  `.ino`: SGP4/TLE, ricerca passaggi, satellite DEMO, Doppler, glue col
  Rotore). Pannello "Satelliti" con due schede:
  - **Passaggi**: ricerca in background i prossimi passaggi (24h),
    "Aggiorna TLE" scarica da Celestrak (fallback AMSAT, come
    sull'originale), filtro "Solo preferiti", lista con AOS/durata/El.max,
    tocca una riga per entrare nel tracking.
  - **Tracking**: AZ/EL/range correnti, conto alla rovescia AOS/LOS,
    El.max, selettore transponder (◀/▶). Se il Rotore è agganciato: calcola
    il centro-arco del passaggio (stesso algoritmo dell'app web del
    rotore), e se la base non è orientata per questo passaggio chiede di
    ruotare il TREPPIEDE (non i servi) e di confermare — poi manda
    l'intero passaggio in un colpo solo (`RCMD_PASS_LOAD`, come
    l'originale): da lì il rotore lo segue da solo. Riutilizza `rotornow::`
    (stesso motore del pairing manuale) con calibrazione (inversione
    azimut, trim) persistente tra un passaggio e l'altro.
  - Satellite **DEMO** (nessun TLE necessario, passaggio sintetico ogni
    volta che serve, ~8 minuti dopo ~12s): per provare Rotore/tracking a
    comando, identico all'originale.
  - **Doppler agganciato alla radio** (novità v0.80) — `sat_doppler.h`,
    **ADATTATO** da `dopplerStep()`/`engState` della Cardputer (non
    identico: vedi il file per il perché). "Aggancia radio (Doppler)" nel
    pannello Satelliti porta la radio in split RX/TX sul transponder
    scelto e la segue 4 volte/secondo; sui lineari parte in **ricerca**
    (si segue a mano l'RX, il TX viene agganciato di conseguenza) e si
    passa a **Blocca** una volta trovato il segnale. Usa lo stesso
    `radioLink`/`Icom705Link` condiviso con Cluster — nuovi comandi CI-V
    aggiunti in `radio_icom705_link.h` (split, VFO selezionato/non
    selezionato, scambio A/B per i toni, tono/tone-squelch). "Sgancia
    radio" ferma solo la correzione periodica, **senza ripristinare
    nulla**: da v1.16 il ripristino (a piena fedeltà) non è più legato
    allo sgancio dal passaggio, ma alla disconnessione vera della radio —
    vedi sotto.
    Se si cambia satellite mentre la radio è agganciata, viene sganciata
    automaticamente prima (altrimenti continuerebbe a correggere sul
    satellite sbagliato).
  - Quota stazione (altitudine) **impostabile in Settaggi da v0.85**
    (usata davvero nel calcolo AOS/LOS/elevazione, prima fissa a 0 m).
  - Download TLE sincrono e bloccante: richiede WiFi già connesso (non
    coordinato automaticamente con Cluster/ESP-NOW come sulla Cardputer).
  - **Pannello RIDISEGNATO a card in v1.47** (stesso stile di Loop/Rotore,
    v1.37), su richiesta esplicita dell'utente: non più due schede
    "Passaggi"/"Tracking" separate, ma un'unica schermata. In cima un
    **selettore a tendina** dei prossimi passaggi (già ordinati per AOS
    crescente dal motore, qui solo presentati), con **selezione
    automatica del più vicino**. Sotto, card "Dati satellite" con tutti i
    dati di entrambe le vecchie schede insieme (AZ/EL, direzione/range/
    range-rate, fase AOS/LOS, punto sotto il satellite, AOS/MAX/LOS con
    azimut e durata, NORAD + età del TLE — nuovo `satcore::tleAgeDays()`
    — transponder e RX/TX corretti per Doppler) e card "Vista polare"
    (stessa vista della Cardputer, ridisegnata con la palette del
    progetto). In fondo tre card: **Rotore** (invio/calibrazione del
    passaggio, e — novità assoluta, il dato arrivava già dal heartbeat
    ESP-NOW ma non veniva mai mostrato qui — la **posizione live del
    rotore** e il suo stato di collegamento), **Radio/Doppler**
    (aggancia/sgancia/blocca, come prima) e **"Log QSO rapido"**: apre il
    pannello Log già precompilato con banda, modo, frequenze TX/RX
    corrette per Doppler e nome satellite, pronto per digitare solo il
    nominativo. Nuovo file condiviso `qso_log.h` (struct `QsoEntry` e
    scrittura ADIF, prima dentro `panel_log.h`, ora usata anche da
    `SatPanel` — nuovi tag ADIF `FREQ`/`FREQ_RX`/`SAT_NAME`/
    `PROP_MODE:SAT`) e `PanelNav::requestSwitch()` in `panel_base.h` (un
    pannello può chiedere di passare a un altro, consumato in
    `handleTouch()` del `.ino`) per portare davvero in primo piano il Log
    dopo aver premuto quel tasto. Nessuna logica di pairing/Doppler/
    calibrazione toccata, solo il disegno e il nuovo collegamento al Log.

- **Spettro / Waterfall per l'IC-705** (novità v1.06) — nuovo pannello
  "Spettro IC-705": spettro live + waterfall scorrevole dai comandi CI-V
  `27 xx` (scope waveform data) — **la radio stessa calcola la FFT**,
  nessuna libreria nuova né carico DSP sul Tab5. Sovrapposti gli spot
  Cluster/POTA/SOTA alla loro frequenza, quando cadono nello span
  mostrato (nessun feed nuovo: sono gli stessi spot già letti dal
  pannello Cluster, condivisi tramite un nuovo metodo di sola lettura).
  Fonte: CI-V Reference Guide ufficiale dell'IC-705 (Icom Inc.), stessa
  famiglia di comandi documentata anche per IC-7300/IC-9700/IC-7610/
  IC-905/IC-7850 (letti solo per confronto). La **QMX non ha un suo
  scope interno** da leggere via CAT: resta l'idea futura, deliberatamente
  non implementata qui, di un panadapter nostro via I/Q USB (vedi nota
  v0.96 su `qmx.h` più sopra).
  - **Enable**: pulsante "Accendi scope" nel pannello manda `27 10`
    (scope ON) + `27 11` (scope data output ON) insieme — senza entrambi
    la radio non manda `27 00` per niente, secondo il manuale.
  - **Parsing**: nuovo blocco in `radio_icom705.h` (vedi commento in testa
    a quella sezione) ricompone il frame `27 00`, che via WLAN arriva
    tutto in un pacchetto e via USB seriale a pezzi (fino a 11, "division"
    nel comando). Buffer di ricezione CI-V allargati di conseguenza
    (`CIV_MAX` 40→64, `rx[]` di `netTask()` 256→800 byte) per non
    troncare un pacchetto scope grande come se fosse un comando normale.
  - *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO *** (nessun hardware
    disponibile finché non arriva il Tab5): il numero esatto di byte dei
    campi frequenza/span nel comando `27 00` (qui si ipotizzano 5 byte BCD
    per le frequenze e 3 per lo span — non confermato dalla documentazione
    pubblica consultata), il significato esatto del byte di livello di
    ogni punto della forma d'onda (qui: 0-255 grezzo), se la radio
    richieda condizioni particolari (porta/baud) per mandare lo scope
    data anche sul canale CI-V via WiFi usato qui, e il verso di
    `LGFX_Sprite::scroll()` usato per far scorrere il waterfall. Vedi i
    commenti in `radio_icom705.h` e `panels/panel_spectrum.h` per i
    dettagli completi.
  - *** Bug corretto in questo stesso giro *** (trovato rileggendo
    `radio_icom705_link.h` per aggiungere i comandi scope):
    `Icom705Link::update()` controllava `f[2]` (l'indirizzo "to", sempre
    il nostro) invece di `f[4]` (il comando vero) per riconoscere l'eco
    della frequenza — `frequencyHz()` non si aggiornava mai da una
    risposta CI-V 0x03/0x05. Corretto a costo/rischio zero.
  - La sidebar ora ha 9 voci invece di 8: il passo verticale di ogni riga
    in `dashboard.h` è diventato dinamico (si restringe solo se le voci
    non entrano più a 64px ciascuna) invece di fisso, per non sovrapporre
    l'ultima voce ai pulsanti "Rotazione"/"Doppio pannello" in fondo.
- **Pannello "Spettro QMX" (v1.26)**: panadapter via I/Q USB per la QRP
  Labs QMX — passo successivo esplicitamente concordato con l'utente dopo
  lo Spettro IC-705, visto come il più interessante dei due perché la QMX
  non ha un panadapter proprio.
  - A DIFFERENZA del 705, qui la radio non calcola nulla: manda solo
    campioni I/Q grezzi sulla sua interfaccia USB Audio Class (UAC)
    standard, abilitata dal comando CAT `Q9 1;` (manuale CAT QRP Labs
    ufficiale, pubblico) invece dell'audio demodulato. La FFT la facciamo
    noi: `fft_lite.h` (nuovo file, radice-2 Cooley-Tukey scritta da zero —
    prima vera FFT del progetto; per il 705 non serviva, la radio manda
    già lo spettro pronto).
  - Nuovo blocco "I/Q USB" in `qmx.h`: trova la seconda interfaccia USB
    (Audio Streaming) sullo stesso dispositivo già apera per il CAT,
    la reclama e avvia un piccolo streaming isocrono con l'API raw
    ESP-IDF `usb_host.h` già usata per il CDC-ACM — nessuna libreria o
    componente di terzi aggiunta (niente `usb_host_uac`: quel componente
    richiede un progetto ESP-IDF con component manager, non compatibile
    con una build Arduino come questa). Finestra FFT a 256 campioni,
    Hann, fftshift (centro = frequenza VFO), scala relativa al picco del
    blocco corrente (nessuna calibrazione assoluta in dB/S-unit).
  - `radio_qmx_link.h`: `setIqMode()`/`iqAvailable()`/`iqConfirmed()`/
    `iqSeq()`/`iqData()`/`iqSampleRateHz()`, stesso schema dei metodi
    scope di `Icom705Link` (v1.06).
  - `panels/panel_spectrum_qmx.h` (nuovo): stesso disegno (spettro,
    waterfall, overlay Cluster/POTA/SOTA) di `panels/panel_spectrum.h`,
    riusato quasi parola per parola — qui lo span mostrato è fisso (il
    sample rate I/Q) e il centro è la frequenza VFO corrente, invece del
    centro/span mandato dal 705 via CI-V.
  - La sidebar passa da 9 a 10 voci: nessuna modifica necessaria a
    `dashboard.h`, il passo verticale dinamico introdotto in v1.06 si
    stringe già da solo.
  - *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO *** — il punto più
    incerto del progetto finora, più ancora dello scope CI-V del 705:
    quale alt-setting dell'interfaccia Audio Streaming sia quella giusta
    (si prende la prima a banda non nulla), se il canale sinistro sia
    davvero I e il destro Q (assunto dalle convenzioni SDR generiche, non
    confermato per la QMX), se 48 kHz sia davvero il sample rate attivo
    di default, e l'assenza totale di gestione del feedback endpoint per
    la sincronizzazione del clock campioni (nessuna correzione di deriva
    — potrebbe non essere un problema su sessioni brevi, da verificare).
    Vedi i commenti in `qmx.h` (blocco "I/Q USB") per l'elenco completo.

- **Fotografia/ripristino completo della radio alla connessione/
  disconnessione** (novità v1.16) — richiesta esplicita dell'utente:
  salvataggio e ripristino devono essere automatici alla connessione e
  disconnessione della radio (IC-705 in primis), a prescindere dall'uso
  del Doppler satellitare o di funzioni più leggere (Cluster, CW Assist).
  - **IC-705**: alla connessione si fotografano VFO selezionato E l'altro
    (frequenza, modo, filtro), toni (tone/tone-squelch, on/off e
    frequenza) e split, con una coda di letture CI-V asincrona (timeout +
    3 tentativi per campo, mai bloccante) in `radio_icom705_link.h`
    (namespace `icomsnap::`). Alla richiesta di disconnessione
    (`Icom705Link::requestDisconnect()`, chiamata dal pannello Settaggi
    invece di `disconnect()`) si ripristina tutto con una sequenza di
    scritture dirette, e SOLO DOPO si chiude davvero la connessione — con
    un timeout di sicurezza di 4s se la radio non risponde più. Qualunque
    cosa sia stata fatta nel frattempo (anche più satelliti agganciati in
    sequenza) non conta: alla disconnessione la radio torna sempre al
    punto di origine. Persistita su SD (`/705SAT/radio_restore.txt`,
    stesso formato della Cardputer): se il Tab5 si riavvia/crasha con una
    fotografia non ancora ripristinata, la connessione successiva la
    trova e non ne fa una nuova (nessuna UI dedicata necessaria — si
    risolve da solo alla disconnessione successiva).
  - **QMX/RedCorner**: molto più semplice — solo la frequenza (unico
    parametro che il CAT Kenwood e l'interfaccia `RadioLink` comune
    espongono), fotografata/ripristinata in modo sincrono in
    `radio_qmx_link.h` (nessuna coda/persistenza necessaria per un solo
    valore).
  - `sat_doppler.h` (Doppler satellitare) torna quindi semplice:
    aggancia/sgancia il satellite senza preoccuparsi più di fotografia/
    ripristino, che non gli competono più (vedi commento nel file per la
    storia: prima del v1.16 il ripristino "approssimato" — solo la
    frequenza del VFO selezionato — viveva qui, legato allo sgancio dal
    passaggio, non alla disconnessione).
  - Pannello Settaggi: mostra "Ripristino in corso..." mentre si aspetta
    la fine del ripristino dell'IC-705 prima di disconnettere davvero.
- **Pallino "CAT" nella barra di stato, al posto del Bluetooth (v1.27)**:
  l'utente ha chiesto di togliere il Bluetooth dalla barra (mai una radio
  vera dietro l'icona, solo stato persistito dalla v0.83) e di sostituirlo
  con un indicatore della radio CAT collegata.
  - Tolti `status_bar.h` (box/icona BT, `Action::TOGGLE_BT`) e
    `config.btEnabled`/chiave SD `BTENABLED` (una SD scritta da una
    versione precedente con quella riga la conserva comunque intatta).
  - Nuovo pallino verde (connessa)/rosso (errore recente)/grigio (inattiva
    o in corso), indipendente dal trasporto USB/WiFi — nuovo metodo comune
    `RadioLink::lastErrorCode()` (default 0, override in `Icom705Link`/
    `QmxLink` che richiamano il loro `lastError()` già esistente). Quando
    connessa, la scritta diventa "CAT (USB)"/"CAT (WiFi)"
    (`RadioLink::transportName()`, già esistente).
  - **Nota di processo**: questa funzionalità è stata scritta
    ORIGINARIAMENTE in una terza sessione Claude, in parallelo a questa e
    a quella della fotografia/ripristino (v1.16) — salvata sul PC ma mai
    pushata su GitHub (bloccata da un classificatore). Questa sessione,
    dovendo unire il proprio pannello Spettro QMX con la v1.16 già su
    GitHub, ha sovrascritto `radio_qmx_link.h`/`OLR_Suite_Tab5.ino`/
    `README.md` sul PC senza inizialmente accorgersi che contenevano
    anche queste modifiche v1.17 non ancora su GitHub. Il pezzo perso
    (override `lastErrorCode()` in `QmxLink` + il metodo comune in
    `radio_link.h`) è stato **ricostruito qui dalla descrizione nel piano
    di progetto**, non da una copia byte-per-byte dell'originale —
    funzionalmente equivalente, ma possono esserci piccole differenze di
    commento/stile. `status_bar.h`/`config.h`/`config.cpp`/
    `radio_icom705_link.h` non sono mai stati toccati da questa sessione
    e dovrebbero avere intatte le modifiche v1.17 originali sul PC.
- **Indicatore batteria nella barra di stato (v1.48)**: richiesta esplicita
  dell'utente (21/11/2026) — "cosa importantissima!". Icona stile telefono
  (corpo + "polo" + riempimento proporzionale) più percentuale, sempre
  visibile su tutte le schermate perché vive nella barra di stato comune
  (`status_bar.h`), non nei singoli pannelli.
  - Dati da `M5.Power.getBatteryLevel()` (0-100%) e `M5.Power.isCharging()`
    (M5Unified, già gestiti per il Tab5 senza aggiungere nulla all'hardware).
  - Colore verde (>35%), arancio (≤35%), rosso (≤15%); blu + piccolo fulmine
    stilizzato quando in carica (sovrascrive la soglia di colore).
  - Se `getBatteryLevel()` ritorna -1 (fuel gauge non leggibile su questa
    board/variante) l'icona resta grigia e mostra "--%" invece di un dato
    inventato.
  - *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO *** — mai renderizzato su
    schermo reale: percentuale/colori plausibili ma solo la posizione e la
    leggibilità contano davvero, e lo stato "in carica" va controllato USB-C
    collegato/scollegato.
- **Aggiornamento librerie M5GFX/M5Unified a 0.3.0 (v1.49)**: richiesto
  dall'utente (21/11/2026). Letti i changelog ufficiali di entrambe le
  librerie prima di toccare codice.
  - **M5GFX 0.3.0 rinumera le rotazioni** (rotazione 0 è ora "dritta" su
    ogni board, dove prima lo era la rotazione 1 — un vecchio
    `setRotation(n)` diventa `setRotation((n+3)%4)`). Tocca in pieno la
    nostra Automatica/Orizzontale/Verticale (v0.21/v0.83): compensato in
    `applyRotation()` con lo stesso shift, così la mappatura segno/asse
    IMU→rotazione resta quella già annotata (e ancora da verificare su
    hardware) in `computeRotation()`, invece di somme a un secondo
    spostamento ignoto.
  - Gli altri cambi "breaking" della 0.3.0 (DMA asincrono per sprite in
    PSRAM su ESP32-S3/C5/C61/P4, rimozione di `autodetect()`) **non ci
    toccano**: nessun `pushSprite()` del progetto è racchiuso in un
    `startWrite()`/`endWrite()` manuale (verificato con una ricerca nel
    codice — nessuna occorrenza), quindi resta "semplice" e si blocca da
    solo fino a fine DMA prima di tornare al chiamante; nessun nostro
    codice chiama `M5GFX::autodetect()`.
  - M5Unified 0.3.0 non introduce rotture per le API usate qui
    (`M5.Power`/`M5.Imu`/`M5.Display`) — richiede solo di essere abbinata
    a M5GFX 0.3.0, cosa già fatta.
  - *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO *** — la compensazione
    di rotazione è una traduzione meccanica della formula pubblicata nel
    changelog, ma non è mai stata provata su schermo vero: va confermato
    che Orizzontale/Verticale bloccata diano davvero l'orientamento
    giusto (si aggiunge così al punto già aperto sul segno/asse IMU, non
    lo sostituisce).
  - Pushato su GitHub: commit `6d34ec7`.
- **Aggiornamento librerie M5GFX/M5Unified a 0.3.1 (v1.94)**: rilasciate il
  29/11/2026 dagli stessi autori. Letto il changelog ufficiale di entrambe
  prima di decidere: **nessun cambio "breaking"** per questo progetto —
  solo bugfix interni e nuove board.
  - Clock I2C di default dei driver touch sceso da 1 MHz a 400 kHz (fix di
    affidabilità lato libreria, nessuna nostra chiamata lo configura).
  - Fix del power-on sequence sulla StickS3 e nuove board riconosciute
    (M5UnitPoEP4X, M5StamP4XHub) — nessuna delle due è il Tab5.
  - `M5.Speaker.end()` non accende più per un istante l'amplificatore se
    chiamato senza aver mai suonato nulla: il progetto non chiama mai
    `Speaker.end()`/`begin()`/`config()` esplicitamente (il CW Trainer usa
    solo `M5.Speaker.tone()` in `panel_cw.h`), quindi il fix non cambia
    nulla qui.
  - Nessuna riga di codice toccata oltre al requisito di versione nella
    sezione Compilazione qui sotto — `applyRotation()`/`computeRotation()`
    (v0.21/v1.49/v1.92) restano invariate.
- **Pannello "Radar Satelliti" (v1.59)**: NUOVO, scelto dall'utente il
  24/11/2026 tra le idee annotate in precedenza, per portarsi avanti prima
  che arrivi il Tab5. Vista d'insieme su TUTTI i satelliti/passaggi, non
  solo quello tracciato dal pannello Satelliti — riusa esclusivamente dati
  già calcolati da `sat_core.h` (nessuna nuova logica di predizione).
  - **"Vista radar (adesso)"**: stessa vista polare N/E/S/O del pannello
    Satelliti, ma mostra la posizione ATTUALE di ogni satellite sopra
    l'orizzonte in questo momento (puntino verde se preferito, azzurro
    altrimenti, etichetta col nominativo) invece della sola traccia di un
    satellite scelto.
  - **"Prossimi passaggi"**: diagramma a barre orizzontali (Gantt) nel
    tempo — una riga per passaggio (da `satcore::passBuildView()`, già
    ordinata per AOS crescente), barra da AOS a LOS colorata per
    elevazione massima (verde ≥40°, arancio ≥15°, rosso sotto). Tocco su
    una barra → passa al pannello Satelliti con quel passaggio già
    selezionato (nuovo `SatPanel::focusPass()`, stessa indirezione
    `PanelNav` già usata dal "Log QSO rapido", qui nel verso opposto).
  - Stessi tre bottoni header del pannello Satelliti (Cerca passaggi/
    Aggiorna TLE/Solo preferiti): il motore di ricerca è condiviso via
    `satcore::`, quindi un tocco qui ha lo stesso effetto di un tocco là.
  - Nuovo file `panels/panel_radar.h`; indice 10 in `panels[]`/
    `sidebarItems` nel `.ino`.
- **Backup log automatico (v1.69)**: NUOVO, seconda idea scelta il
  24/11/2026. Il Tab5 ha un solo slot SD (come la Cardputer): "un'altra
  SD" fisica non è possibile, quindi la protezione è su due livelli
  indipendenti (vedi `log_backup.h`):
  1. **Copia ridondante locale, sempre attiva**, nessuna configurazione:
     ogni QSO salvato (dal Log normale o dal "Log QSO rapido" dei
     Satelliti — stesso unico punto d'ingresso, `LogPanel::appendToFile()`)
     viene scritto anche in `/OLR_TAB5/LOG_BACKUP/` (stesso formato/nome
     file per data del log principale). Protegge da un file principale
     troncato/corrotto, senza bisogno di WiFi.
  2. **Upload HTTP opzionale** (disattivato di default — serve un URL in
     Settaggi, nuovo campo "Backup log (URL, vuoto=OFF)"): ogni QSO viene
     accodato (non inviato subito, per non bloccare l'interfaccia) e
     mandato via POST (corpo = riga ADIF) a un endpoint scelto
     dall'utente — un servizio casalingo, un webhook, Home Assistant...
     Stesso schema HTTPClient già usato per TLE/contest. Un tentativo
     ogni 30s al massimo (`logbackup::pump()`, chiamato dal loop
     principale come gli altri `tick()`), FIFO, righe non ancora inviate
     restano in coda (tetto di 300 righe sulla sola coda — il backup
     locale di cui sopra non ha questo limite ed è il backup "vero").
  - La riga ADIF è ora costruita da una funzione condivisa
    (`qsolog::buildAdifLine()`, estratta da `appendToFile()`) per evitare
    che il formato diverga tra log principale, backup locale e upload.
  - Nuova chiave SD `LOGBACKURL` in `config.h`/`config.cpp`.
- **Accento arancio in stile "Smart Desk Display" (v1.79)**: l'utente ha
  mostrato (25/11/2026) uno screenshot di un progetto LCD Wizard/
  VolosProjects il cui stile gli piace (card scure, titoli/cifre in
  risalto arancio, slider a gradiente) — chiesto esplicitamente di
  portare SOLO lo stile nel codice attuale (M5GFX diretto), non di
  passare a LVGL/LCD Wizard come strumento.
  - **`theme.h`**: nuovo `COL_ACCENT2` (arancio, `0xFF8C3C`) e
    `COL_ACCENT2_DIM` — accento "di richiamo" per titoli/cifre
    importanti, separato da `COL_ACCENT` (azzurro, resta per link/stato/
    radio) e dai colori semantici ok/warn/err (invariati).
  - **`ui_widgets.h`**: due nuovi helper condivisi, pensati per i
    prossimi pannelli — `UI::header()` (titolo in risalto + barra
    colorata sotto, con sottotitolo opzionale) e `UI::slider()` +
    `UI::sliderValueFromX()` (slider a gradiente con manopola, per
    controlli continui come luminosità/volume — nessun campo del
    progetto lo usa ancora, non esiste oggi un controllo di luminosità
    da convertire).
  - **Applicato subito, solo ricolorando testo già esistente** (nessun
    layout cambiato, nessuna logica toccata): titoli dei pannelli già a
    card in `COL_ACCENT2` (Loop `panel_loop.h`, Rotore `panel_rotor.h`,
    Satelliti `panel_sat.h`, stile v1.37/v1.47) e orario UTC della barra
    di stato (`status_bar.h`) in `COL_ACCENT2`.
  - *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO *** (nessun hardware/
    compilatore disponibile): leggibilità del nuovo arancio su schermo
    reale rispetto all'azzurro/bianco già in uso.
- **Elenco Cluster accanto allo Spettro (v1.80)**: l'utente, dopo aver
  visto un mockup del pannello Spettro, ha chiesto di vedere lì anche
  l'elenco testuale degli spot Cluster, non solo i triangolini overlay sul
  grafico.
  - **`panels/panel_spectrum.h`**: nuovo `drawSpotList()`, chiamato subito
    dopo spettro+waterfall — colonna a destra, stessa altezza di
    plot+waterfall, stessa codifica colore della lista nel pannello
    Cluster (verde POTA, arancio-avviso SOTA, testo normale altrimenti).
  - Sola lettura di `ClusterPanel::spots()` (stesso accesso read-only già
    usato da `drawOverlaySpots()` dalla v1.06) — nessuna modifica al
    Cluster, nessuna nuova dipendenza.
  - Sfrutta lo spazio che restava vuoto a destra: plot e waterfall sono
    limitati a `WF_W=480px` anche su schermo pieno (limite interno del
    buffer, non uno stiramento voluto — vedi nota a inizio file).
  - *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO ***: leggibilità/
    lunghezza delle righe su schermo reale (il troncamento del commento è
    una stima a 7px/carattere, non calcolata sul font vero).

## Cosa NON c'è ancora
- Collegamento IC-705 **verificato su hardware vero** (il codice è lo
  stesso già funzionante sul Cardputer, ma va comunque riconfermato sul
  Tab5: USB Host reale, timing, eventuali differenze di stack WiFi).
- CW Assist **verificato su un segnale CW vero** (il decoder è lo stesso
  del Cardputer, ma il guadagno/livello del microfono del Tab5 non è
  ancora tarato - vedi sopra).
- Tasto CW/break-in via CI-V e riconoscimento del contesto QSO (presenti
  nel CW Assist della Cardputer, non portati in questo passo).
- Loop/Rotore **verificati con le ESP32 vere** (protocollo identico e già
  funzionante sul Cardputer, ma il pairing/ESP-NOW va comunque riconfermato
  sul Tab5/ESP32-P4).
- Satelliti **verificati** (nessun TLE/SGP4/pass-search testato su
  hardware vero — stesso motore della Cardputer, ma mai compilato qui).
- Doppler sulla radio **verificato** (comandi CI-V nuovi, mai provati su
  un IC-705 vero — vedi `sat_doppler.h`).
- Fotografia/ripristino alla connessione/disconnessione **verificato su
  hardware vero** (novità v1.16): la coda di letture CI-V della
  fotografia, la sequenza di scritture del ripristino e il timeout di
  sicurezza (4s) non sono mai stati provati su un IC-705 reale — vedi
  `icomsnap::` in `radio_icom705_link.h`.
- Collegamento QRP Labs QMX/RedCorner **verificato su hardware vero**:
  fatto in v0.90 con la stessa infrastruttura USB Host dell'IC-705, ma
  mai provato con la QMX/il RedCorner reali.
- Calendario contest WA7BNM **verificato su hardware vero**: fatto in
  v0.95 (feed RSS, cache SD, modo Contest nel Log), ma il download HTTP
  vero e il parsing del feed reale non sono mai stati provati su un
  Tab5 fisico.
- Bluetooth **vero** (novità v0.83: solo uno stato persistito/mostrato in
  barra, nessuna radio BT realmente accesa - da capire se/come il Tab5 lo
  espone tramite il coprocessore ESP32-C6 prima di collegare un controllo
  reale).
- Layout della barra di stato **verificato su schermo vero** (posizioni e
  larghezze delle zone calcolate a occhio, mai viste su un display 1280×720
  reale - probabile necessità di piccoli aggiustamenti, specie in
  orizzontale/verticale dopo la rotazione).
- Spettro/Waterfall IC-705 **verificato su hardware vero** (novità v1.06):
  comandi CI-V `27 xx` mai provati su una radio reale — formato esatto dei
  campi frequenza/span e del byte di livello, verso dello scroll del
  waterfall, tutto da confermare/correggere al primo collegamento (vedi
  elenco dettagliato più sopra).
- Panadapter I/Q USB per la QMX **verificato su hardware vero** (novità
  v1.26): implementato, ma streaming isocrono/FFT nostra mai provati su
  una QMX reale — tutti i punti elencati più sopra restano da confermare.
- Pannello Satelliti a card **verificato su schermo vero** (novità
  v1.47): mai renderizzato prima dell'hardware — da controllare in
  particolare che il budget verticale scelto a occhio basti davvero per
  tutte le righe della card "Dati satellite" senza sovrapporsi al bordo
  della card (nessun compilatore/schermo disponibile per verificarlo),
  la leggibilità della vista polare alle dimensioni reali, e il layout
  in modalità doppio pannello (soglia <760px, mai vista renderizzata).
  Il "Log QSO rapido" è anch'esso da provare end-to-end (apertura del
  Log, campi precompilati, salvataggio ADIF con i nuovi tag FREQ/
  FREQ_RX/SAT_NAME).
- Indicatore batteria nella barra di stato **verificato su hardware
  vero** (novità v1.48): `M5.Power.getBatteryLevel()`/`isCharging()` mai
  chiamati su un Tab5 reale — da confermare che il fuel gauge risponda
  (altrimenti resta sempre su "--%" grigio), che la percentuale sia
  plausibile, e che lo stato "in carica" cambi davvero collegando/
  staccando il cavo USB-C.
- Radar Satelliti **verificato su schermo vero** (novità v1.59): mai
  renderizzato prima dell'hardware — leggibilità delle etichette quando
  più satelliti sono vicini nella vista radar, numero di righe del Gantt
  che entra davvero nella card senza scrolling, leggibilità della
  percentuale di elevazione nelle barre strette.
- Backup log automatico **verificato su hardware vero** (novità v1.69):
  mai provato — che la copia locale in `/OLR_TAB5/LOG_BACKUP/` si scriva
  correttamente insieme al log principale, e (se configurato un URL) che
  l'upload HTTP/HTTPS arrivi davvero a un endpoint reale, con WiFi
  casalingo vero e un server di prova.

## Compilazione
- Arduino IDE 2.3.x, scheda **M5Tab5**
- Librerie: `M5Unified` ≥ 0.3.1, `M5GFX` ≥ 0.3.1 (v1.49: aggiornate da
  0.2.x, vedi nota dedicata più sopra per il breaking change di
  rotazione già compensato; v1.94: da 0.3.0 a 0.3.1, solo bugfix/nuove
  board, nessun impatto — vedi nota dedicata), `M5Unit-KEYBOARD` +
  `M5UnitUnified` + `M5Utility` + `M5HAL` (driver tastiera A164)
- **Non ancora compilata con Arduino IDE** da v0.20 in poi. Dalla v1.90 il
  codice passa un controllo di sintassi/tipi su PC (g++/clang++ con header
  reali di M5GFX/M5Unified 0.3.0 e USB Host ESP-IDF 5.5, il resto
  simulato): non sostituisce la compilazione vera, ma gli errori "ovvi"
  (nomi inesistenti, tipi sbagliati) sono stati tolti.

## Prossimi passi proposti
1. Quando arriva il Tab5: compilare tutto, poi affrontare gli
   immancabili aggiustamenti (verso rotazione IMU, geometrie touch,
   parsing cluster, USB Host, microfono) con un ciclo rapido errore→fix.
2. Primo collegamento vero con l'IC-705 (WiFi e USB) e verifica che il
   frame CI-V/frequenza arrivi correttamente a Cluster ("Vai in QRG") e
   che l'audio WiFi arrivi al CW Assist.
3. Taratura del microfono del Tab5 per CW Assist (guadagno, frequenza,
   canale) una volta ascoltato un segnale CW vero.
4. Primo pairing vero con le ESP32 di Loop e Rotore, poi un passaggio
   satellitare vero (anche solo col satellite DEMO per cominciare).
5. Primo aggancio Doppler vero con l'IC-705 (SO-50/AO-91 FM sono un buon
   inizio): verificare che split/VFO/toni arrivino come previsto.
6. Fotografia/ripristino alla connessione/disconnessione (v1.16): primo
   collegamento vero, verificare che la coda di letture CI-V della
   fotografia risponda nei tempi previsti (timeout/retry per campo) e che
   il ripristino alla disconnessione riporti davvero la radio al punto di
   partenza (VFO B, modo/filtro, toni, split) — provare anche il caso
   limite di un riavvio del Tab5 a metà sessione, per verificare che la
   connessione successiva non sovrascriva la fotografia ancora da
   ripristinare.
7. Quota stazione in Settaggi: fatto in v0.85, da verificare col calcolo
   satellitare una volta che c'è un GPS/una quota vera da confrontare.
8. Trim AZ/EL del Rotore (v0.84): verificare su hardware vero che il
   passo di 1.0° per tasto sia pratico in calibrazione, non solo corretto
   a calcolo.
9. Collegamento QMX/RedCorner (v0.90): primo collegamento USB vero,
   verifica che FA;/MD; arrivino e che "Vai in QRG" dal Cluster funzioni
   con queste radio come con l'IC-705.
10. Calendario contest WA7BNM (v0.95): primo download vero del feed RSS
    (contestcalendar.com), verificare che il parsing delle finestre
    orarie regga sul formato reale (non solo sugli esempi della
    Cardputer) e che la cache SD funzioni tra un riavvio e l'altro.
11. Modo Contest del Log (v0.95): primo QSO vero in gara, verificare che
    scambio+progressivo si salvino bene in ADIF (SRX_STRING/STX) e che
    il progressivo riparta giusto dopo un riavvio a metà gara.
12. QMX/RedCorner (v0.96): al primo collegamento vero, se FA;/MD; non
    arrivano provare il baud 38400 invece di 115200 (vedi commento in
    `qmx.h`); verificare anche che l'etichetta diagnostica VID/PID
    distingua davvero QMX da RedCorner con l'hardware reale.
13. Spettro/Waterfall IC-705 (v1.06): al primo collegamento vero,
    verificare/correggere il formato dei campi frequenza/span e del byte
    di livello nel comando CI-V `27 00` (ipotesi non confermate - vedi
    sezione dedicata più sopra), e il verso dello scroll del waterfall.
    Se la radio non manda mai `27 00` sul canale WiFi, controllare se
    serve la porta USB fisica con "CI-V USB Port" impostata su "Unlink
    from [REMOTE]" (condizione che il manuale lega esplicitamente alla
    porta USB per alcuni modelli).
14. Panadapter QMX via I/Q USB (v1.26): al primo collegamento vero,
    verificare in quest'ordine — (a) che `usbFindIq()` trovi davvero
    l'interfaccia Audio Streaming e scelga l'alt-setting giusta; (b) che
    i campioni arrivino affatto (contatore `iqSeq()` che cresce); (c) se
    lo spettro appare "specchiato" rispetto alla frequenza sintonizzata,
    scambiare i canali I/Q in `qmx.h::iqXferDone()`; (d) se il sample
    rate non è 48 kHz, correggere `g_iqSampleRateHz`; (e) su sessioni
    lunghe, controllare se la mancanza di gestione del feedback endpoint
    produce una deriva visibile della frequenza mostrata.
15. Fotografia/ripristino completo (v1.16): primo collegamento vero,
    verificare che VFO A/B/modo/filtro/split/toni si ripristinino
    davvero alla disconnessione, incluso il caso limite di riavvio/crash
    con una fotografia a metà (file `/705SAT/radio_restore.txt`).
16. Pallino "CAT" nella barra di stato (v1.27): verificare su schermo
    vero posizione/larghezza del box e leggibilità di "CAT (WiFi)" nello
    spazio disponibile; verificare che l'override `lastErrorCode()` di
    `QmxLink`, ricostruito in questa sessione (vedi nota di processo più
    sopra), sia equivalente a quello scritto originariamente — se chi ha
    lavorato alla v1.17 ha ancora accesso alla sessione originale,
    confrontare e pushare quella versione su GitHub al posto di questa.
17. Grafica a card di Loop/Rotore (v1.37): primo collegamento vero,
    verificare su schermo reale che le card/pill/bottoni siano leggibili
    e ben proporzionati (specie in modalità doppio pannello, dove la
    larghezza del canvas è minore e il layout passa da due card
    affiancate a due card in colonna - mai provato finché non arriva il
    Tab5), e che nessun testo tocchi o superi il bordo di una card.
18. Pannello Satelliti a card (v1.47): primo collegamento vero,
    verificare budget verticale della card "Dati satellite", leggibilità
    della vista polare, layout in doppio pannello, e il flusso completo
    del "Log QSO rapido" (vedi sezione dedicata più sopra).
19. Indicatore batteria nella barra di stato (v1.48): primo
    collegamento vero, verificare che `M5.Power.getBatteryLevel()`/
    `isCharging()` rispondano davvero su questo Tab5 (altrimenti resta
    "--%" grigio permanente), la leggibilità dell'icona/percentuale
    nello spazio disponibile della barra, e che lo stato "in carica"
    cambi collegando/staccando il cavo USB-C.
20. Aggiornamento M5GFX/M5Unified a 0.3.0 (v1.49): primo collegamento
    vero, verificare che la compensazione di rotazione in
    `applyRotation()` ((rot+3)%4) dia davvero l'orientamento corretto in
    Orizzontale/Verticale bloccata e in Automatica (si somma, non
    sostituisce, al punto già aperto sul segno/asse IMU in
    `computeRotation()`); controllare anche che la compilazione con le
    nuove versioni delle librerie non segnali altri avvisi/errori non
    previsti qui.
21. Radar Satelliti (v1.59): primo collegamento vero, verificare
    leggibilità della vista radar con più satelliti sopra l'orizzonte
    insieme, quante righe entrano davvero nel Gantt "Prossimi passaggi"
    senza scrolling (nessuno implementato), e che il tocco su una barra
    passi correttamente al pannello Satelliti col passaggio giusto
    selezionato (`SatPanel::focusPass()`).
22. Backup log automatico (v1.69): primo collegamento vero, verificare
    che la copia locale in `/OLR_TAB5/LOG_BACKUP/` si scriva ad ogni QSO
    (Log normale e "Log QSO rapido" dei Satelliti), e — se si configura
    un URL di test in Settaggi — che l'upload HTTP arrivi davvero, che la
    coda si svuoti quando il server risponde 2xx e che una riga non
    inviata resti in coda e venga ritentata al giro successivo.
23. Accento arancio in stile "Smart Desk Display" (v1.79): primo
    collegamento vero, verificare la leggibilità di `COL_ACCENT2` sui
    titoli dei pannelli a card e sull'orario UTC della barra di stato; se
    l'utente vuole, estendere lo stesso stile (header con barra colorata,
    eventuale slider) ad altri pannelli non ancora a card (Log, Cluster,
    CW, Contest, Spettri) e/o collegare `UI::slider()` a un vero controllo
    di luminosità in Settaggi (oggi non esiste ancora).
24. Elenco Cluster nel pannello Spettro (v1.80): primo collegamento vero,
    verificare che le righe non siano troppo lunghe/corte per la colonna
    reale (il troncamento è una stima, non calcolata sul font vero) e che
    l'elenco resti leggibile insieme a spettro+waterfall sullo stesso
    schermo. Se utile, si potrebbe filtrare l'elenco alla sola banda/span
    corrente invece di mostrare sempre gli ultimi spot di qualsiasi banda.
