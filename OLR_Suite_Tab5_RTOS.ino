// OLR Suite Tab5 - v2.40 (fork RTOS, ramo principale del progetto Tab5)
//
// v2.40 (09/12/2026): CW TX (paddle) - segnalazione dell'utente dopo la prova col tasto vero:
//  "si riesce solo a fare la T e la E, tenendo premuto esce una serie lenta di E o T".
//  Causa: il keyer era letto una volta per FRAME (keyerTick() dentro drawTx()), quindi tempi
//  di punto/linea/pausa legati al ritmo di ridisegno e non alla velocita' impostata; ogni
//  pausa tra elementi superava la soglia di fine lettera -> ogni elemento diventava una
//  lettera a se' (E o T). Ora il keyer gira su un task FreeRTOS dedicato (campionamento ogni
//  1 ms con antirimbalzo, tono acceso/spento dal task), la UI riceve solo gli elementi da una
//  coda e chiude lettere/parole quando il keyer e' fermo. Nuovi campi nella scheda TX:
//  velocita' del keyer (WPM, separata da quella d'ascolto del Trainer) e tono (Hz, usato anche
//  dall'ascolto del Trainer e dai bersagli TX), salvati su SD (CWKEYWPM, CWTONE).
//
// v2.39 (05/12/2026): due richieste dell'utente.
//  1) Cuffie: inserendole si sentiva l'audio anche dall'altoparlante (M5Unified accende
//     sempre l'amplificatore NS4150B). Nuovo audio_route.h: legge HP_DET (espansore 0x43,
//     P7) ogni ~200 ms e con le cuffie inserite tiene spento SPK_EN (P1); togliendole si
//     riaccende se l'altoparlante e' in uso.
//  2) Decoder CW, parole attaccate: a fine parola cw_split.h prova a dividerla in pezzi
//     riconosciuti (CQ, DE, TU, 73, 5NN, POTA..., nominativi, RST) con regole prudenti
//     (nomi, parole normali, locatori e nominativi interi restano interi). Esempi:
//     DEF5ROXF5ROX -> DE F5ROX F5ROX, CQCQDEIU1OLR -> CQ CQ DE IU1OLR, TU73 -> TU 73.
//     CwSmart::wordDone() inserisce gli spazi nel testo e riconosce ogni pezzo da solo.
//
// v2.38 (05/12/2026): primo livello di luminosita' (1 raggio di sole) molto piu' basso, ~1%
// (BRIGHT_STEPS[0] = 3 su 255, prima 8) su richiesta dell'utente; minimo da SD sceso a 3.
//
// v2.37 (05/12/2026): tre richieste dell'utente.
//  1) Luminosita': livelli 3/10/25/55/100% (prima 20/40/60/80/100%, poca differenza e minimo
//     troppo alto), condivisi tra tasto "sole" e Settaggi (StatusBar::BRIGHT_STEPS); il sole
//     accende 1/2/4/6/8 raggi. Minimo accettato da SD (BRIGHT) sceso da 10 a 8.
//  2) CW Assist: "Tono" parte su Auto (prima "vicino").
//  3) CW Assist: sorgente automatica - microfono se il 705 non e' collegato, USB se il CAT e'
//     via cavo, WiFi se via WiFi (PanelCw::autoPickSource()). Scatta solo quando cambia lo
//     stato della connessione e ad ascolto fermo, cosi' una scelta manuale resta valida.
//
// v2.36 (05/12/2026): audio USB IC-705 - la diagnostica v2.35 mostrava pacchetti tutti vuoti
// (pkt 0/48464). Causa: usb_host_interface_claim() di ESP-IDF non invia SET_INTERFACE, quindi
// il codec restava sull'alt-setting 0 (banda zero). Ora la richiesta si manda esplicitamente
// dopo il claim (radio_icom705.h usbAudioSetInterface()), prima della frequenza (SET_CUR).
//
// v2.35 (05/12/2026): compilata con PlatformIO (core ricompilato, limite USB 2048) l'audio
// USB del 705 viene agganciato ("streaming attivo 48000") ma al decoder arrivano 0 campioni
// con transfer tutti ok. CW Assist mostra ora il dettaglio dei pacchetti isocroni: quanti con
// dati, byte totali, lunghezza/stato dell'ultimo, chiamate al sink, canali e mps letti.
//
// v2.34 (05/12/2026): log seriale dell'utente.
// (1) Riavvio staccando il cavo dalla USB-A: abort dentro lo stack USB (hub.c,
//     dev_tree_node_dev_gone -> ESP_ERR_NOT_FOUND) causato dalla nostra chiamata a
//     usb_host_device_free_all() quando l'ultimo client si sganciava: tolta.
// (2) Audio USB IC-705 confermato: "ENUM: Configuration descriptor larger than control
//     transfer max length" sulla porta 4 dell'hub interno del 705 (il codec audio).
//     Limite CONFIG_USB_HOST_CONTROL_TRANSFER_MAX_SIZE=256 delle librerie precompilate
//     Arduino-ESP32: non risolvibile dallo sketch.
//
// v2.33 (04/12/2026): prova v2.32 sul campo -> audio USB non trovato, "disp:2 audio:0".
// CW Assist ora mostra l'identikit di ogni dispositivo sul cavo (VID:PID, classe,
// velocita', classi delle interfacce) e la ricerca dell'audio sugli altri
// dispositivi dura 6s invece di 3s. Nessun'altra modifica.
//
// v2.32 (04/12/2026): CW Assist con audio via cavo USB - segnalato che col CAT USB collegato
// CW Assist diceva comunque "IC-705 non collegata". Il messaggio univa due casi diversi
// (radio non collegata / audio USB non trovato): ora separati, e quando manca solo l'audio
// mostra a schermo cosa ha visto sul cavo (dispositivi, interfacce audio, endpoint, bit).
// radio_icom705.h: audio cercato anche su un dispositivo USB separato dietro hub interno
// (schema tipico Icom: seriale + "USB Audio CODEC"), accettati campioni a 24 bit oltre ai
// 16, frequenza fissata con SET_CUR, errori claim/submit e transfer contati e mostrati.
// Sempre in v2.32 (stessa sera, prima del primo flash):
// - staccando il cavo dalla USB-A il Tab5 si riavviava/spegneva: chiusura USB riscritta
//   (endpoint fermati e svuotati, attesa del rientro di tutti i transfer prima di liberarli).
// - Accordo automatico Loop "non trova mai l'accordo": attesa del motore basata su status
//   letto apposta (prima flag vecchio di 1s -> ROS letto a motore in corsa), ROS oltre 3.0
//   non piu' piatto a 9.9, nuova scansione del rumore SENZA trasmettere (S-meter) per
//   trovare la risonanza, poi rifinitura ROS breve a passo fine; partenza dalla memoria
//   piu' vicina in frequenza.
//
// v2.31 (04/12/2026): tre piccole migliorie richieste dall'utente.
//  1) Luminosita' dalla barra in alto: nuovo tasto "sole" a sinistra della batteria (raggi
//     accesi = livello); ogni tocco passa al livello successivo (20->40->60->80->100->20%) e
//     il valore si salva su SD (chiave BRIGHT gia' esistente), quindi resta al riavvio.
//  2) Contatore di attivazione POTA/SOTA: LogPanel::activationCount() conta i QSO di oggi
//     (UTC) fatti come mia attivazione con il riferimento attuale, senza doppioni stesso
//     nominativo/banda/modo. Si vede nella barra in alto al posto del nominativo ("IT-1234
//     7/10", arancio, verde da 10), nella riga informativa del Log e nel riquadro Logbook
//     della Home (prima la Home contava tutti i QSO del giorno, anche non di attivazione).
//     Aggiornato una volta al secondo dal loop(), solo calcolo in memoria.
//  3) Orologio interno (RTC RX8130 del Tab5): oltre al salvataggio ad ogni sync NTP (v1.90),
//     ora all'avvio l'ora di sistema viene presa esplicitamente dall'RTC se non e' ancora
//     valida e se l'RTC contiene una data sensata (anno 2024-2099) - prima ci si affidava
//     solo a M5.begin(). Consumo: nessuno in piu' (il chip RTC e' sempre alimentato comunque).
//
// v2.30 (04/12/2026): CW in doppio pannello - segnalato dall'utente che anche Assist, TX e
// Impostazioni venivano tagliate a destra come la Trainer. Le posizioni delle 4 schede non sono
// piu' costanti ma calcolate in PanelCW::layoutAll(): a schermo intero identiche a prima, sotto
// i 1000 px le righe troppo larghe vanno a capo (Assist: Tono/Demo, Proposta e Alternativa una
// sotto l'altra, macro 3 per riga, Invia/Cancella sotto il testo libero; TX: modalita' 2 per riga;
// Impostazioni: categorie 2 per riga, ogni -/+ su riga propria, campi macro 4 per riga) e la
// scheda scorre (contentHeight() per scheda). Testi lunghi troncati o a capo.
//
// v2.29 (04/12/2026): DOPPIO PANNELLO, correzioni dalle foto dell'utente (meta' larghe ~600 px).
// Log: "Attivazione POTA/SOTA" non esce piu' dalla meta' (etichetta corta, riferimento nella riga
// in alto a destra), Salva/Elimina divisi nello spazio. Cluster: filtri banda/modo e tasto
// POTA/SOTA si dividono la larghezza vera. CW: le 4 schede si dividono la larghezza. Satelliti,
// Loop, Rotore: intestazione su due righe (tasti che coprivano titolo/stato). NUOVO: pannelli
// scorrevoli quando il contenuto e' piu' alto dello spazio (Panel::contentHeight(), barra a destra:
// tocco in alto/in basso = su/giu' di 2/3 di pagina; con la tastiera lo scorrimento segue il
// focus). Usato da Satelliti, Loop (memorie tagliate in fondo) e Rotore (nota tagliata).
//
// v2.28 (04/12/2026): NAVIGAZIONE DA TASTIERA FISICA A164 (frecce/Invio/Tab/Esc), richiesta
// dell'utente. Nuovo key_nav.h: fuori dall'editing di un campo le frecce spostano un riquadro
// arancio tra tutti gli elementi toccabili (riquadri Home, icone barra laterale, bottoni,
// campi e righe di lista dei pannelli, anche tra i due pannelli in doppio pannello); Invio
// "tocca" l'elemento a fuoco con un tocco sintetico nella stessa coda del touch (nessuna
// logica nuova nei pannelli); Tab = elemento successivo; Esc = torna alla Home (chiude prima
// tendina Satelliti / selettore Modo del Log / menu dello Spettro se aperti). Dentro un campo
// in editing frecce/Invio/Esc funzionano come prima. Spettro IC-705: Sinistra/Destra restano
// la sintonia. Il focus compare solo alla prima freccia e sparisce al primo tocco sullo schermo.
//
// v2.27 (04/12/2026): DIAGNOSTICA TEMPORANEA delle pause del waterfall IC-705 (~5 s di
// movimento, 1-2 s fermo, senza disconnessioni): riga gialla in basso a destra nel waterfall
// + monitor seriale (vedi diagTick() in panels/panel_spectrum.h). Corretto anche il riavvio in
// doppio pannello quando si chiude un pannello toccando la sua icona (drawPanelInto()) e,
// nella schermata d.avvio, le righe del waterfall ora cadono sotto i picchi dello spettro.
//
// v2.26 (04/12/2026): schermata d'avvio grafica (drawSplashInto()/bootStep()): titolo, le 8
// icone delle funzioni che si accendono una alla volta durante l'avvio, waterfall decorativo,
// barra con la fase reale (configurazione, radio, Loop/rotore, WiFi, orologio). Nessuna pausa
// aggiunta, nessuna bitmap. Il canvas parte gia' nel verso giusto (computeRotation()).
//
// v2.25 (04/12/2026): Home "tipo app del cellulare" (richiesta dell'utente): 8 riquadri uguali,
// uno per funzione (Logbook, Cluster/POTA, CW, Waterfall, Satelliti, Loop, Rotore, Settaggi),
// ognuno con icona colorata, nome e stato dal vivo; 4x2 in orizzontale, 2x4 in verticale. Sulla
// Home niente barra laterale. Dentro le funzioni la barra e' a sole icone colorate (80 px invece
// di 220): in cima l'icona Home, poi le funzioni, subito sotto (dopo una linea) Rotazione schermo
// e Doppio pannello come icone: Rotazione con la lettera del modo (A = auto, O = orizzontale,
// V = verticale; in inglese A/L/P), ogni tocco cambia modo; Doppio pannello grigio = spento,
// colorato = acceso. Nuovo icons.h: icone disegnate con primitive
// M5GFX, nessuna bitmap. Batteria e alba/tramonto sono ora nel riquadro Settaggi. La maniglia
// apri/chiudi del menu non c'e' piu' (SIDEBAR_COLLAPSED nel config viene ignorato).
//
// v2.24 (04/12/2026): nuova schermata principale a 5 riquadri TOCCABILI (richiesta dell'utente):
// Attivazione di oggi (QSO, barra verso i 10 QSO POTA, ultima ora, ultimi nominativi -> Log),
// Radio (frequenza, modo, banda, S-meter, collegamento -> Waterfall; non collegata -> Settaggi),
// Ora e sole (UTC, locale, alba/tramonto calcolati dal locatore, batteria con autonomia stimata),
// Spot (sulla banda della radio se collegata -> Cluster), Prossimo satellite (-> Satelliti).
// Griglia 3+2 in orizzontale; in verticale 2 colonne (sidebar ridotta) o 1 colonna.
// Nessun accesso a rete/SD in piu': tutti i dati sono gia' in memoria (home_extra.h = solo
// calcoli locali). LogPanel::homeSummary() carica il log del giorno anche senza aprire il Log.
//
// v2.23 (04/12/2026): tolto il pannello "Contest" (calendario WA7BNM) su richiesta dell'utente
// ("poco utile"): via panel_contest.h, contest_core.h, contestcal.h, voce di menu e oggetto.
// Indici in panels[] rinumerati: SPECTRUM705=7, SPECTRUM_QMX=8, RADAR=9, WATERFALL=10.
// Il modo Contest del Light QRP Log (scambio + progressivo) resta, e' indipendente.
//
// v2.22 (04/12/2026): tracking satellitare col rotore via WiFi/HTTP (il Tab5 non ha ESP-NOW).
// Pannello Satelliti -> card Rotore: calibrazione del treppiede (centro-arco, come prima) e
// "Invia passaggio": il Tab5 stacca l'IC-705 se era in WiFi, si aggancia alla rete del rotore,
// manda i 48 punti a /api/passload (firmware ESPNOW_Rotore_HTTP, angoli servo gia' calibrati),
// si stacca e ricollega da solo la radio per il Doppler. Il rotore segue il passaggio da solo.
// Nuovi: sat_core.h::rotorPassBody(), http_loop_rotor.h::rotorhttp::sendPass().
// *** Da verificare sul campo (passaggio DEMO) ***
//
// v2.21 (04/12/2026): italiano/English COMPLETATO (giri 2 e 3) - tradotti CW (Trainer, Assist,
// TX paddle, Impostazioni, errori macro), Cluster/POTA-SOTA, Satelliti (bussola N/NE/E/SE/S/SW/W/NW
// in inglese, messaggi TLE, Doppler) e Radar, Loop (compreso l'accordo automatico), Rotore,
// Contest (date della tabella fissa in inglese), Spettro QMX, stati/errori QMX e HTTP Loop/Rotore.
// Fix: tre variabili locali chiamate "T" (cwactx_core.h, contest_core.h, panel_contest.h)
// avrebbero nascosto la funzione T() di i18n.h - rinominate (kPh/kTab/tbl).
//
// v2.20 (04/12/2026): interfaccia ITALIANO / ENGLISH - giro 1 di 3. Nuovo i18n.h con
// T("italiano","English"); chiave SD LANG=IT/EN (config.lang), letta solo all'avvio.
// Primo avvio senza file di configurazione: schermata Italiano/English prima di tutto
// (askLanguageFirstBoot()), poi il file si salva subito. File presente senza LANG:
// italiano senza chiedere. Settaggi/Generale: riga "Lingua / Language" + "Riavvia ora".
// Cluster host/porta e Backup log spostati nella scheda "Rete" (ex WiFi) per far posto.
// Tradotti in questo giro: splash, Settaggi, sidebar, barra di stato, Home, Light QRP Log,
// QRZ, tastiera touch, Waterfall IC-705 e scelta radio, stati/errori del collegamento 705.
// Da tradurre nei giri 2-3: CW, Cluster, Satelliti/Radar, Loop, Rotore, Contest, QMX.
//
// v2.16 (04/12/2026): (1) satellite DEMO senza "Dati satellite"/"Vista polare"/traccia -
// demoTca() veniva rimesso a 0 subito dopo aver creato il passaggio, quindi demoLook() non
// dava mai una posizione (sat_core.h: ora resta impostato, e findNextPass() usa il passaggio
// DEMO gia' in lista). (2) Loop: memorie 6-7 fuori dal fondo pagina - griglia a 4 colonne
// quando c'e' spazio e passo righe adattato all'altezza disponibile (panels/panel_loop.h).
//
// v2.15 (04/12/2026): barra radio del Waterfall IC-705 + SPLIT on/off (CI-V 0F), VFO A/B
// (07 00/01), A=B (07 A0) e frequenza dell'altro VFO (25 01) - in split e' la TX, segnata
// in giallo sullo spettro. Tasti ora su due righe da 6. *** da verificare sul 705 ***
//
// v2.14 (04/12/2026): pannello Waterfall IC-705 riscritto (panels/panel_spectrum.h) su
// richiesta dell'utente ("aggiornamento lento, piu' grafico come 705/JTDX, sotto i dati
// della radio modificabili dal Tab"): waterfall a buffer circolare + pushImage (niente piu'
// scroll()/drawPixel), sweep FAST richiesto alla radio (27 1A), ridisegno solo quando serve,
// palette stile JTDX con livello automatico, spettro pieno con griglia, marcatore VFO e
// banda passante, tocco-per-sintonizzare; barra radio con frequenza +/- passo, S-meter,
// Modo/Filtro/Span/AGC/Preamp-ATT/NB/NR/Potenza (nuovi comandi CI-V in radio_icom705_link.h).
// radio_icom705.h: span dello scope letto a 5 byte (semi-span), prima 3. *** da verificare ***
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
// Novita' v1.90 (28/11/2026): revisione generale del codice prima
// dell'arrivo del Tab5 - primo controllo di compilazione dal v0.1 (g++/
// clang++ con header reali M5GFX/M5Unified 0.3.0 e USB Host ESP-IDF 5.5).
// Corretti 3 errori che impedivano la compilazione (TOGGLE_BT qui sotto,
// Theme::COL_RX mai definito, cast enum in radio_icom705.h) e diversi bug
// veri: overflow di g_radioName in qmx.h, variabile non inizializzata in
// sat_doppler.h, sezione Radio dei Settaggi fuori schermo (pannello
// riscritto a schede, con password WiFi e luminosita'), testo col Font0
// 6x8 di default (ora Theme::applyFont()), NTP mai avviato se il WiFi
// arrivava dopo il boot (ora + salvataggio nell'RTC del Tab5), DUPE del
// Log mai visibile, selezione del Cluster che scivolava sui nuovi spot,
// sovrapposizioni in Contest/CW Assist, backup log che bloccava la UI.
// Migliorie: widget veri nella home, ricerca passaggi automatica, ADIF con
// STATION_CALLSIGN/OPERATOR/MY_GRIDSQUARE/FREQ, RST di default, sh/dx 30
// all'avvio del Cluster, CI-V transceive 0x00, simboli sulle tastiere,
// canvas dei pannelli persistenti. Dettagli nel README (sezione v1.90).
// Novita' v1.91 (30/11/2026): sbloccato l'errore di LINK "undefined
// reference to esp_now_*" sulla scheda "M5Tab5" (qualsiasi schema di
// partizione - non c'entrava). Causa: il Tab5/ESP32-P4 non ha radio WiFi
// nativo, il WiFi passa dal coprocessore ESP32-C6 via esp-hosted/
// esp_wifi_remote, e ad oggi (confermato su forum Espressif, 2026) quel
// livello "hosted" NON implementa ESP-NOW - gli header compilano (i
// prototipi esp_now_* esistono), ma nulla li implementa per questo target,
// da cui l'errore solo in fase di link. Aggiunto in espnow_loop_rotor.h un
// livello now_init()/now_register_recv_cb()/now_add_peer()/now_send() in
// espnow_shared:: che o chiama le vere esp_now_* (altre schede) o e' un
// no-op che fallisce pulito (solo su target ESP32-P4, via
// CONFIG_IDF_TARGET_ESP32P4) - NESSUNA modifica alle firme pubbliche
// usate dai pannelli (loopnow::/rotornow::), quindi Rotore/Loop restano
// "mute" ma compilano e non bloccano il resto della suite. Stesso
// instradamento applicato alla singola chiamata diretta esp_now_send() in
// sat_core.h (rotorSendPass(), invio RCMD_PASS_LOAD). Pannelli Loop/Rotore:
// pill di stato e bottone pairing segnalano ora esplicitamente "ESP-NOW non
// disponibile su Tab5" invece di restare in "Ricerca..." per 10s senza
// spiegazione. Non e' un bug risolvibile lato nostro codice: quando/se
// Espressif aggiungera' ESP-NOW all'hosted sul P4 bastera' rialzare
// OLR_ESPNOW_SUPPORTED. Nel frattempo il Rotore resta raggiungibile dal
// Tab5 solo passando a WiFi/HTTP (schema gia' pronto lato rotore,
// ESPNOW_Rotore_HTTP.ino / POST /api/passload) - non ancora collegato da
// qui, essendo Rotore l'ultimo modulo nell'ordine di porting concordato.
// Novita' v1.92 (30/11/2026, primi test con hardware in consegna): due
// correzioni segnalate dall'utente. 1) Rotazione "Orizzontale bloccata"
// mostrava lo schermo capovolto di 180 - bug in computeRotation()
// (restituiva lo stesso valore logico "capovolto" usato dall'Automatica
// per ax<0, invece di quello "dritto" per ax>0): corretto restituendo 2
// invece di 0. "Verticale bloccata" era gia' giusta (confermato
// dall'utente), non toccata. 2) Pagina WiFi dei Settaggi, finora solo
// campi di testo liberi (SSID/password) per i 4 slot: aggiunta una riga
// "Cerca reti disponibili" che fa una scansione (WiFi.scanNetworks(),
// bloccante - stessa tecnica gia' usata da WifiMgr::connectBestKnown() al
// boot) e mostra l'elenco delle reti visibili (ordinate per segnale,
// deduplicate) da toccare per compilare l'SSID dello slot su cui si stava
// lavorando (segue l'ultimo campo WiFi toccato, default slot 1) - la
// password resta comunque da digitare a mano (mai trasmessa via scan).
// Novita' v1.93 (30/11/2026): due altre segnalazioni dall'utente.
// 1) Tastiera touch a schermo: i numeri spostati in cima (prima riga, come
// su una tastiera fisica) - richiesta esplicita, prima erano una riga a
// parte sotto QWERTY/ASDF/ZXCV (vedi virtual_keyboard.h). 2) Tastiera
// fisica A164: se non e' agganciata al boot (es. collegata DOPO
// l'accensione del Tab5, come sospettava l'utente) restava non rilevata
// per sempre - Keyboard5.begin() veniva chiamato una volta sola in
// setup(), senza nessun nuovo tentativo in seguito. Aggiunto
// Keyboard5.recheck() (keyboard.h/.cpp), richiamato automaticamente da
// TextInput::update() ad ogni giro di loop() mentre non e' ancora
// presente (rate-limitato a 1 tentativo ogni 2s, smette da solo appena la
// trova): ora basta collegarla in qualunque momento, anche a Tab5 gia'
// acceso, e viene agganciata entro un paio di secondi senza bisogno di
// riavviare.
// Novita' v1.94 (30/11/2026): su richiesta dell'utente, il ritentativo
// A164 della v1.93 non aspetta piu' il prossimo giro automatico (fino a
// 2s) - Keyboard5.recheck(true) viene chiamato SUBITO ogni volta che si
// tocca un campo di testo (TextInput::setTextEntryMode(true)), saltando
// il rate-limit: se la tastiera fisica e' li' la trova ed usa all'istante,
// altrimenti apre quella touch come prima. Se nel frattempo l'A164 viene
// trovata mentre la touch era gia' aperta, la touch si chiude da sola.
// Novita' v1.95 (30/11/2026): risposta del touch segnalata lenta
// dall'utente - causa quasi certa, la v1.94 appena sopra. Senza l'A164
// collegata, ogni tocco su un campo di testo faceva ripartire il motore
// COMPLETO M5UnitUnified (Units.add()/begin()) per scoprire che non c'era
// nulla sul bus I2C - costoso se il dispositivo non risponde (retry/
// timeout interni della libreria). Aggiunto in keyboard.cpp un test di
// presenza rapido (quickProbe(): solo indirizzo I2C + ACK/NACK, poche
// centinaia di us) PRIMA del motore completo: se l'A164 non c'e' (caso
// comune, non ancora collegata) si esce quasi subito, il motore pesante
// parte solo quando c'e' davvero qualcosa a quell'indirizzo da inizializzare.
// Nessun altro comportamento cambiato (stesso indirizzo 0x6D, stessa
// cadenza di ritentativo).
// Novita' v1.96 (30/11/2026): l'utente ha chiarito che la lentezza non era
// nell'immissione testo (gia' affrontata in v1.95) ma generale, in tutto
// l'uso. Due interventi, nessuno dei due e' ancora confermato risolutivo
// in assenza di una misura reale sull'hardware. 1) delay(20) FISSO a fine
// loop() sostituito con un delay ADATTIVO: prima, un giro gia' piu' lento
// di 20ms (pannello pesante da disegnare, scrittura SD, scansione WiFi...)
// si vedeva comunque sommare 20ms fissi IN PIU', invece di limitarsi a non
// rallentare oltre - ora si dorme solo il resto fino al budget di 20ms per
// quel giro (zero se il giro l'ha gia' superato da solo). 2) diagnostica
// via Serial Monitor (115200 baud, nessun hardware aggiuntivo): ogni 3s
// stampa il giro di loop() piu' lento osservato e quale pannello era
// aperto in quel momento - se la lentezza persiste, questo dice ESATTAMENTE
// dove guardare (un pannello specifico spesso sopra la soglia, o sempre
// uniforme = non e' un pannello, e' il frame loop stesso).
// *** NOTA DI PROCESSO: questa v1.96 risulta scritta con un testo diverso
// da quello di una sessione precedente che aveva applicato la stessa
// modifica (stesso effetto, parole diverse) - segno concreto che piu'
// sessioni Claude hanno lavorato in parallelo su questo progetto. Non e'
// un problema per il codice (il risultato e' equivalente), ma e' il
// motivo per cui, da qui in avanti, ogni sessione deve rileggere lo stato
// vero del file prima di scrivere invece di fidarsi del proprio storico. ***
// Novita' v1.97 (30/11/2026): Trainer CW RIALLINEATO alle modalita' e
// impostazioni della Cardputer v2.8, su richiesta esplicita dell'utente.
// Tutto in panels/panel_cw.h, vedi commento in testa al file per i
// dettagli: 4 modalita' (Caratteri/Gruppi-5/Nominativi/Koch, prima solo
// Koch), spaziatura/velocita' effettiva Farnsworth regolabile
// separatamente dalla velocita' caratteri (prima assente), regolazione
// volume 20..255 (il Trainer non chiamava mai M5.Speaker.setVolume(), da
// cui l'audio "molto molto basso" segnalato), categorie di caratteri
// attivabili per le modalita' Caratteri/Gruppi-5.
// Novita' v1.98 (30/11/2026): tre segnalazioni dell'utente dopo altri
// test con l'hardware.
// 1) Rotazione Automatica orizzontale ANCORA capovolta di 180 (la v1.92
//    aveva corretto solo "Orizzontale bloccata", un bug diverso - enum
//    logico sbagliato nel mapping fisso, non nel segno dell'IMU). In
//    computeRotation(), ramo Automatico/IMU: la corrispondenza
//    ax>0/ax<0 -> dritto/capovolto era "la mia miglior ipotesi" mai
//    verificata (vedi commento originale alla funzione) - scambiata.
//    L'asse verticale (ay) NON e' stato toccato: mai segnalato come
//    sbagliato.
// 2) Touch lento/si blocca spesso, a confronto con un altro firmware
//    (OrcSDR) molto piu' reattivo sullo stesso Tab5. handleTouch()/
//    handleKeyboard() spostati in cima a loop(), SUBITO dopo M5.update()
//    e prima di tutto il lavoro di sottofondo (CAT radio, WiFi, pairing/
//    tick Loop-Rotore-Satelliti, salvataggio config, rotazione) che prima
//    li ritardava - nessuno di quei compiti deve finire prima di
//    rispondere al tocco. *** Non confermato quanto risolva da solo: la
//    causa dei blocchi piu' vistosi e' probabilmente updateTleNow() in
//    sat_core.h (bottone "Aggiorna TLE" di Satelliti), sincrona e
//    bloccante per diversi secondi durante lo scaricamento HTTP - NON
//    ancora resa asincrona, da fare se si conferma essere la causa. La
//    diagnostica [perf] della v1.96 qui sopra resta il modo piu' diretto
//    per localizzare dove va il tempo: dati ancora non ricevuti
//    dall'utente. ***
// 3) Settaggi raggiungibile da due posti (menu laterale E scorciatoia
//    nella barra di stato) - tolto dal menu laterale su richiesta,
//    resta solo nella barra di stato.
// Novita' v1.99 (30/11/2026): su richiesta esplicita dell'utente, i TLE dei
// satelliti non devono piu' essere scaricati "a mano" ad ogni accensione -
// solo se obsoleti, altrimenti restano quelli gia' su SD. In panel_sat.h,
// nuovo maybeAutoUpdateTle()/tleIsStale() (soglia 3 giorni, o TLE mai
// scaricato), un solo tentativo per sessione, chiamato SOLO da onEnter()
// (mai in sottofondo da tick(), che gira anche a pannello chiuso) -
// updateTleNow() resta sincrona/bloccante per qualche secondo (vedi nota
// v1.98 sopra), quindi deliberatamente NON fatta scattare mentre l'utente
// usa un altro pannello: un blocco a sorpresa senza causa visibile
// sarebbe peggio del bottone manuale. "Aggiorna TLE" a mano resta
// disponibile come sempre, per forzare un aggiornamento anche se non
// ancora scaduto. *** NOTA DI PROCESSO: questo changelog era andato
// perso dopo il primo commit (il codice in panel_sat.h c'era gia', questo
// file .ino era pero' tornato al testo della v1.98) - ragione non chiara
// (nessun segno di un'altra sessione parallela stavolta, a differenza
// della v1.96/v1.97), aggiunto ora insieme alla v2.00. ***
// Novita' v2.00 (30/11/2026): lista di richieste dell'utente sul menu
// laterale, per accorciarlo e renderlo piu' leggibile.
// 1) Etichette accorciate: "Light QRP Log"->"Logbook", "Cluster/POTA-SOTA"->
//    "Cluster/POTA", "CW Trainer/Assist"->"CW", "Loop Magnetica"->"Loop",
//    "Rotore (manuale)"->"Rotore", "Satelliti" invariato, "Contest"
//    invariato. Testo delle voci ingrandito (nuovo Theme::TXT_SIDEBAR in
//    theme.h, prima TXT_BODY), c'e' piu' spazio con le etichette corte.
// 2) "Spettro IC-705" e "Spettro QMX" diventano UNA voce sola "Waterfall":
//    nuovo panels/panel_waterfall.h, due card grandi "IC-705"/"QMX" che
//    scelgono poi il pannello vero (invariati) tramite PanelNav, stesso
//    schema gia' usato da "Log QSO rapido". I due pannelli di spettro non
//    sono piu' raggiungibili direttamente dal menu, solo passando da qui.
// 3) "Radar Satelliti" non ha piu' una voce propria nel menu: si raggiunge
//    da un nuovo bottone "Radar" dentro il pannello Satelliti (header,
//    accanto a "Solo preferiti"), stesso schema PanelNav. RadarPanel
//    stesso e' INVARIATO (il "tocca una barra" per tornare a Satelliti
//    continua a funzionare come prima).
// 4) Sidebar comprimibile: nuova maniglia "<< Chiudi menu"/">>" in cima
//    alla sidebar (Dashboard::hitTestToggle()/toggleCollapsed() in
//    dashboard.h) - compressa, ogni voce mostra solo le prime lettere
//    dell'etichetta (es. "SAT", "LOO") invece del testo intero, e la
//    sidebar si restringe da Theme::SIDEBAR_W (220px) a
//    Theme::SIDEBAR_W_COLLAPSED (64px), lasciando piu' spazio al
//    pannello aperto. Theme::SIDEBAR_W non e' piu' usato direttamente nel
//    resto del progetto: ogni punto che aveva bisogno della larghezza
//    della sidebar (layout doppio pannello, area toccabile dei pannelli,
//    widget della home) ora chiama dashboard.width(), che sceglie da
//    solo fra le due misure. *** DA VERIFICARE SU HARDWARE VERO: leggibilita'
//    delle abbreviazioni a 3 lettere nella sidebar compressa; se 64px
//    bastano per il dito su schermo touch. ***
// Novita' v2.01 (30/11/2026): schermata Log ridisegnata su richiesta
// dell'utente ("Nominativo deve avere uno spazio piu' grande degli altri
// campi" + "importa il funzionamento dal fw per Cardputer mantenendo la
// logica e le funzionalita'"). Confrontato il vero drawLogExt()/
// checkDupe() della Cardputer (OLR_Suite_v2.8.ino) con panel_log.h del
// Tab5. In panel_log.h:
//  - Nuovo blocco Nominativo "in grande" (Theme::TXT_HUGE, nuova costante
//    in theme.h, stesso fattore gia' usato per i numeri di Loop Magnetica)
//    SEMPRE visibile in cima al modulo QSO, non scorre via con gli altri
//    campi come prima - stesso trattamento del "NOMINATIVO in grande"
//    della Cardputer.
//  - Controllo DUPE portato a due livelli come checkDupe() della Cardputer
//    (1 = DUPE vero: stesso nominativo/banda/modo di oggi; 2 = nominativo
//    gia' lavorato oggi ma su banda/modo diversi, solo informativo),
//    ricalcolato LIVE ad ogni fotogramma mentre si digita (prima: un
//    semplice booleano, controllato solo al termine della digitazione del
//    campo). Nuovo baseCallOf() (porta /P, /QRP, /M, prefissi DX...) per
//    il confronto, come sulla Cardputer - prima confronto testuale esatto.
//  - L'avviso DUPE non e' piu' una riga separata in alto nel pannello: e'
//    accanto all'etichetta "NOMINATIVO" nel blocco grande, come sulla
//    Cardputer.
// INVARIATO (su esplicita richiesta di mantenere "la logica e le
// funzionalita'"): il set di campi del Log Tab5 (Banda, Locatore, Parco
// POTA, Note...) e' piu' ricco di quello della Cardputer e resta cosi';
// modalita' Contest, editing sequenziale campo-per-campo con tastiera
// touch/A164, salvataggio ADIF - tutto invariato, solo lo stile del campo
// Nominativo e del controllo DUPE sono cambiati.
// Novita' v2.02 (30/11/2026): su richiesta dell'utente ("organizza la
// schermata in modo che le voci compaiano piu' grandi, sfruttando meglio
// la dimensione del display") - i campi del Log sotto al Nominativo (Banda,
// Modo, RST TX/RX, Locatore, Parco POTA, Note, + i due campi Contest) non
// sono piu' una lista stretta a una colonna con testo piccolo (pensata per
// un display molto piu' stretto del 5" 1280x720 del Tab5): ora sono una
// griglia di card, 2-4 colonne secondo lo spazio libero (dashboard aperta/
// compressa, pannello singolo/doppio), stesso stile a card del blocco
// Nominativo ma piu' piccole. Testo dei valori piu' grande (nuovo
// Theme::TXT_FIELD in theme.h, tra TXT_BODY e TXT_HUGE). Lo scorrimento
// verticale (se la tastiera touch copre il fondo) ora scorre righe intere
// della griglia invece di singoli campi. Nessun cambiamento a editing,
// dupe-check o salvataggio ADIF - solo la disposizione a schermo.
// Novita' v2.03 (CW Trainer, 30/11/2026): su richiesta dell'utente
// ("nel cw trainer mancano delle funzionalita' di allenamento che avevamo
// sul cardputer, verifica ed integra - ad esempio l'allenamento su un
// elenco di caratteri specifici") - confrontato con la Cardputer
// (OLR_Suite_v2.8.ino, customCharsString/useCustomChars/handleCustomInput(),
// righe ~10286-10366 e ~11034-11036) e trovata la mancanza: "Caratteri
// custom", una lista libera (max 20 caratteri/cifre, maiuscolo) che
// l'utente digita, con un interruttore ON/OFF. In panel_cw.h:
//  - Nuova riga "Caratteri custom" nella schermata Trainer (sotto le
//    categorie, visibile in ogni modalita' tranne Koch, che ha sempre il
//    proprio set fisso): bottone ON/OFF (si accende solo se la lista non
//    e' vuota, come sulla Cardputer) + campo di testo toccabile, stesso
//    editing a riquadro gia' usato per "Cosa hai sentito?" (editing
//    reciprocamente esclusivo fra i due campi).
//  - generateSequence() ora controlla per primo lo stato custom: se ON e
//    la lista non e' vuota, pesca un carattere a caso da li' - stessa
//    priorita' della Cardputer, vince su Caratteri/Gruppi-5/Nominativi,
//    mai su Koch.
//  - Riga info del Trainer: mostra la lista attiva quando il custom e' ON.
// Non persistito su SD in questa versione (si azzerava a un nuovo avvio) -
// DIVENTATO persistito in v2.04, vedi sotto.
//
// Novita' v2.04 (30/11-01/12/2026): su richiesta dell'utente ("ogni valore
// che imposto in qualsiasi schermata deve memorizzarsi e devo ritrovarlo al
// riavvio") - tutte le impostazioni dei pannelli che restavano solo in RAM
// ora si caricano da OlrConfig al primo onEnter() del pannello e si
// salvano su SD (configSave()) subito dopo ogni modifica, stesso schema
// gia' usato da Settaggi/Log/Rotore per i propri campi. Nuovi campi in
// config.h/config.cpp (chiavi SD elencate li'):
//  - CW Trainer (panel_cw.h): modo, livello Koch, velocita' carattere/
//    effettiva, volume, categorie attive, stato e lista "caratteri custom".
//  - Cluster/POTA-SOTA (panel_cluster.h): filtro banda e filtro modo.
//  - Satelliti + Radar Satelliti (panel_sat.h/panel_radar.h): "solo
//    preferiti" - UN SOLO valore condiviso fra i due pannelli (stessa
//    lista satelliti/preferiti), cosi' restano sempre allineati; RadarPanel
//    ha ora bisogno di OlrConfig& nel costruttore (prima non la riceveva).
//  - Loop Magnetica (panel_loop.h): passo di movimento manuale; anche
//    questo pannello ora riceve OlrConfig& (prima costruito senza).
//  - Menu laterale (dashboard.h/.ino): ridotto a icona e modalita' doppio
//    pannello, ripristinati in setup() dopo configLoad() (la dashboard e'
//    sempre visibile, non "si apre" come un pannello, quindi non ha un
//    proprio onEnter() da cui caricare).
// NON toccato (gia' persistito prima, o deliberatamente volatile): tutti i
// campi di Settaggi/Log/Rotore gia' salvati in precedenza; lo stato di
// acquisizione "live" di Spettro IC-705/QMX (scopeOn_/iqOn_) resta volatile
// di proposito - riaccendere da solo l'acquisizione ad ogni avvio, prima
// ancora che la radio sia collegata, non avrebbe senso.
//
// Novita' v2.05 (01/12/2026): primi riscontri dell'utente su hardware vero -
// avvio/interfaccia molto lenti, tocchi che a volte non rispondono (serve
// cliccare piu' volte), frecce della tastiera fisica A164 che non spostano
// il focus tra i campi. Due cause individuate col codice (non ancora con
// diagnostica seriale, non disponibile da questa sessione) e corrette:
//  - sat_core.h, predTick(): budget per giro di loop() ridotto da 15 a 4 ms.
//    La ricerca passaggi automatica (v1.90) gira ad OGNI giro di loop() -
//    qualunque pannello sia aperto, anche la home - per qualche secondo ad
//    ogni avvio e poi ogni 6 ore; sommati al ridisegno completo dello
//    schermo 1280x720 ad ogni giro (gia' il costo maggiore da solo), 15 ms
//    fissi in piu' per giro ne raddoppiavano quasi la durata per tutta la
//    ricerca - probabile causa diretta sia della lentezza "ad ogni avvio"
//    segnalata sia, insieme al costo del ridisegno, dei tocchi persi (il
//    touch GT911 e' letto per campionamento ad ogni M5.update(), non in
//    coda: un tocco breve che inizia e finisce durante un giro di loop()
//    troppo lento puo' non essere mai visto). Il lavoro totale e' lo
//    stesso, solo spalmato su piu' giri (la ricerca finisce in piu' tempo,
//    ma rallenta meno l'interfaccia nel frattempo).
//  - panel_log.h, onKey(): le frecce Su/Giu'/Sinistra/Destra ora spostano il
//    focus tra i campi del modulo QSO (moveFieldFocus()) - PRIMA generavano
//    gia' l'evento giusto (keyboard.h, verificato) ma nessun pannello le
//    usava: l'UNICO modo di cambiare campo da tastiera era Invio, che va
//    sempre e solo avanti in sequenza e sull'ultimo campo salva subito il
//    QSO. Ora Sinistra/Destra vanno al campo precedente/successivo, Su/Giu'
//    si spostano di una riga nella griglia (gridCols_ campi), senza mai
//    salvare il QSO da soli (si fermano al primo/ultimo campo). Stessa
//    funzionalita' NON ancora aggiunta a Settaggi/Contest (schema di editing
//    diverso, un campo alla volta senza avanzamento automatico) - da fare se
//    serve anche li'.
// NON ancora affrontato in questa versione (serve la diagnostica seriale
// v1.96, "[perf] giro piu' lento...", per avere numeri reali invece di
// ipotesi): la causa di fondo piu' probabile della lentezza generale resta
// il ridisegno COMPLETO dello schermo 1280x720 (sidebar + pannello attivo,
// ricalcolato e ridisegnato da zero) ad OGNI giro di loop() anche quando
// nulla e' cambiato - architettura ereditata dalla Cardputer (schermo molto
// piu' piccolo), gia' messa a confronto con OrcSDR (altro firmware Tab5,
// task FreeRTOS separati per radio/UI) in una sessione precedente: una
// correzione strutturale (ridisegno solo se serve, o split su piu' task)
// resta probabilmente necessaria ma e' un intervento piu' grande, rimandato
// finche' non si hanno i numeri della diagnostica seriale per capire quanto
// pesa davvero e dove.
//
// Novita' v2.06 (01/12/2026): monitor seriale vuoto segnalato dall'utente -
// una sola porta COM (giusta), Tab5 acceso e funzionante (non in download
// mode), eppure nessuna riga "[perf]" dopo piu' di 3s. Aggiunta in setup(),
// SUBITO dopo M5.begin(), una Serial.begin(115200) esplicita + 5 righe di
// test ripetute ogni 300ms ("OLR Suite Tab5: test monitor seriale, riga
// N/5") - PRIMA ci si affidava solo a M5.begin() per avviare Serial (come
// sulle altre schede M5, mai verificato esplicitamente su ESP32-P4). Se
// queste righe non compaiono nemmeno loro, il problema e' nell'ambiente
// (IDE/driver/programma di monitor), non nel firmware; se compaiono invece
// solo queste e mai il "[perf]" periodico, il problema e' piu' a valle (nel
// loop() o nella diagnostica stessa). Solo diagnostica, nessun'altra
// modifica funzionale.
//
// Novita' v2.07 (01/12/2026): intervento sulla lentezza generale/tocchi
// persi senza aspettare oltre i numeri della diagnostica seriale (rimasta
// bloccata lato monitor) - identificato nel codice (header di
// panel_radar.h: "satcore::lookAt() per le posizioni correnti... di OGNI
// satellite") che Satelliti e Radar ricalcolano posizione/orbita per ogni
// satellite dentro il loro STESSO draw(), non solo nel tick() di
// sottofondo (quello e' separato e resta invariato) - farlo a schermo
// intero 1280x720 fino a 50 volte/secondo (un giro di loop() pieno) e' il
// sospetto principale sia della lentezza generale sia dei tocchi persi (un
// giro di loop() piu' lungo lascia il touch GT911 non controllato per piu'
// tempo - non e' una coda, un tocco breve durante un giro cosi' lungo puo'
// non essere mai visto, vedi anche la nota su predTick() in sat_core.h).
// .ino, drawPanelInto(): questi due pannelli ora si ridisegnano "solo" a
// ritmo ridotto (~8 volte/secondo, kHeavyPanelIntervalMs=120), riusando il
// contenuto gia' disegnato del canvas persistente per i giri intermedi -
// ancora fluidi da vedere (i dati orbitali cambiano lentamente all'occhio),
// ma liberano moltissimi giri di loop() per leggere subito il prossimo
// tocco. Il cambio di pannello forza sempre un ridisegno immediato, mai il
// contenuto del pannello precedente per un giro. NON toccati i due
// pannelli Spettro (non e' chiaro da qui se il loro draw() guida anche il
// pompaggio dei campioni/FFT oltre al disegno - throttlarli alla cieca
// rischierebbe di rallentare anche l'acquisizione) ne' gli altri pannelli
// (Log/Cluster/CW/Loop/Rotore/Settaggi/Contest - piu' leggeri, nessuna
// segnalazione specifica). Resta comunque valido l'avviso delle versioni
// precedenti: senza i numeri reali della diagnostica seriale questo e' il
// sospetto piu' fondato dal codice, non una certezza - utile confermarlo
// sull'hardware (confronto prima/dopo) non appena possibile.
//
// Novita' v2.08 (01/12/2026): l'utente ha confermato con un confronto reale
// (OrcSDR/BeeSDR, altri firmware Tab5, restano fluidi al tocco pur avendo
// un panadapter altrettanto pesante da disegnare) che il limite vero non e'
// QUANTO costa disegnare, ma che girano su ESP-IDF con touch e rendering su
// task FreeRTOS separati - il nostro loop() Arduino e' un unico flusso:
// finche' un giro sta facendo qualunque lavoro (disegnare un pannello
// incluso), il touch non viene riletto, punto. Replicare lo schema a due
// task richiederebbe proteggere con un mutex lo stato di OGNI pannello
// letto da draw() e scritto da onTouch()/onKey() (circa 12 file) - rischio
// concreto di corruzioni sottili (soprattutto sulle String, non
// thread-safe) difficile da escludere senza l'hardware davanti: rimandato
// in attesa di conferma esplicita dell'utente, spiegato nel codice stesso
// (vedi il commento grande in loop()). Fatto invece, A RISCHIO ZERO (nessun
// nuovo task, nessuna concorrenza - sono le STESSE funzioni di sempre,
// richiamate piu' volte nello stesso giro): nuovo pollInputAgain() in
// loop(), che rilegge touch/tastiera anche subito prima di ciascuna fase
// pesante del giro (disegno sidebar, tra i due pannelli in doppio
// pannello, subito prima di pushSprite). Non risolve un singolo draw()
// internamente lento (non lo si puo' interrompere a meta' senza un vero
// secondo task), ma recupera il tempo perso nelle fasi PRIMA di quel
// draw() - un tocco arrivato nel frattempo non aspetta piu' la fine
// dell'intero giro per essere visto.
//
// *** QUESTO SKETCH (OLR_Suite_Tab5_RTOS) E' UN FORK SPERIMENTALE ***,
// duplicato da v2.08 su richiesta esplicita dell'utente (01/12/2026, "
// duplichiamo il progetto e facciamo una prova in questa strada del task
// FreeRTOS?") per provare il primo passo verso lo schema OrcSDR/BeeSDR
// SENZA rischiare la versione stabile (OLR_Suite_Tab5.ino, rimasta a
// v2.08, intatta). Novita' v2.08-RTOSexp1: un secondo task FreeRTOS
// (core 0, nome "touchPoll") chiama SOLO M5.update()+M5.Touch.getDetail()
// in un giro stretto (~4ms) e mette in coda (FreeRTOS queue, thread-safe
// di suo) i tocchi gia' rilevati (wasPressed(), l'unico usato in questo
// firmware - nessun pannello legge wasReleased()/isHolding()); loop()
// (core 1, come sempre) svuota quella coda in handleTouch() invece di
// rileggere l'hardware. Deliberatamente NON toccata la tastiera
// (Keyboard5/TextInput): il problema frecce era gia' risolto in v2.05, e
// la libreria M5Unit-KEYBOARD non da' garanzie note di sicurezza se
// letta/scritta da due thread - nessun motivo per rischiarlo qui.
// onTouch()/onKey()/draw() dei pannelli restano TUTTI sullo stesso
// thread di sempre: zero nuovo rischio di corruzione su String/campi dei
// pannelli, a differenza della riscrittura completa (ancora rimandata).
// Vedi il commento esteso sopra handleTouch()/inputPollTask() per il
// dettaglio. Da provare sull'hardware vero e confrontare con v2.08 prima
// di decidere se vale la pena estendere lo schema anche ai pannelli.
//
// Novita' v2.08-RTOSexp2 (01/12/2026): portato qui il fix crash SDIO/mempool trovato e corretto
// sul fork stabile (v2.09+v2.10, vedi claude/olr-suite-tab5-v2.09-fix-sdio-mempool.md e
// claude/olr-suite-tab5-v2.10-fix-sdio-leak.md per la diagnosi completa) - questo fork era stato
// duplicato da v2.08, cioe' PRIMA di entrambi quei fix, quindi aveva ancora il bug per intero (e
// piu' evidente: la reattivita' del touch su task separato fa navigare tra i pannelli ancora piu'
// in fretta, esaurendo il pool SDIO ancora prima). Causa riassunta: su Tab5 l'ESP-NOW e' un no-op
// dichiarato (OLR_ESPNOW_SUPPORTED==0), quindi espnow_loop_rotor_init() - chiamata da onEnter() di
// Loop/Rotore/Satelliti - richiamava una vera esp_wifi_set_channel() via SDIO ad ogni ingresso
// pannello, per sempre, a vuoto. Corretto in espnow_loop_rotor.h: wifiBringUp() salta il ciclo
// pesante se il WiFi e' gia' in STA (v2.09), e espnow_loop_rotor_init()/startPairing()/pairTick()
// non toccano proprio WiFi/SDIO quando l'ESP-NOW non e' supportato (v2.10). Nessuna logica del
// task touchPoll/coda tocchi toccata - stesso schema di v2.08-RTOSexp1, solo il bug SDIO corretto.
//
// Novita' v2.08-RTOSexp3 (01/12/2026): richiesta esplicita dell'utente ("continuiamo a lavorare
// in questa direzione" sul fork RTOS) - sistemata la schermata LOGBOOK e il CW Trainer.
// LOGBOOK (panel_log.h):
//  - prima schermata (elenco QSO della sessione, drawList()) INGRANDITA: prima usava testo
//    piccolo (TXT_SMALL) e un massimo fisso di 10 righe, lasciando vuota buona parte dei 664px
//    disponibili ("occupa una porzione minima del display"). Ora testo piu' grande (TXT_FIELD) e
//    numero di righe calcolato per riempire davvero lo spazio verticale.
//  - RST TX e RST RX ora condividono SEMPRE la stessa card/riga della griglia (prima potevano
//    finire su righe diverse secondo il numero di colonne) - vedi buildSlots()/drawFieldCardPair().
//  - il campo "Banda" e' sostituito da "Frequenza (kHz)" (es. "7150", come comunemente scritto in
//    POTA/SOTA): banda ADIF e tag FREQ sono ora DERIVATI dalla frequenza digitata
//    (applyFreqDerived(), qso_log.h: nuovo campo QsoEntry::freqKHz) invece di essere scelti a mano.
// CW (panel_cw.h):
//  - corrette le Y della scheda Trainer: la riga "Caratteri custom" si sovrapponeva ai tasti verdi
//    delle categorie sopra di essa ("alcune righe di descrizione si sovrappongono coi tasti
//    verdi") - tutte le righe ora hanno margine di sicurezza, verificato entro l'altezza disponibile.
//  - l'esercizio ora CONTINUA DA SOLO dopo "Verifica" invece di fermarsi ("quando un esercizio
//    parte non continua, premo Verifica e l'esercizio si ferma") - replica del meccanismo
//    submitAnswer()/runTraining() della Cardputer (OLR_Suite_v2.8.ino, PH_LISTEN/PH_INPUT):
//    dopo il feedback, riparte da sola la prossima sequenza, senza ri-toccare "Ascolta" ogni
//    volta. Implementato SENZA il delay() bloccante della Cardputer (autoNextPending_/
//    autoNextAtMs_, controllato ad ogni frame) per non bloccare il loop() su questo fork RTOS.
//  - confronto con il meccanismo CW reale della Cardputer: il lato RX/training (selectNewTarget(),
//    submitAnswer(), runTraining()) e' quello appena replicato sopra. Il lato TX/keyer
//    (cwassist.h: tasto CW/break-in/invio CAT, paddle keyer keyMode/keySwap/keyDitPin/keyDahPin)
//    resta DELIBERATAMENTE non portato in questa versione - il Tab5 non ha un paddle fisico
//    collegato come la Cardputer, quindi serve prima stabilire con l'utente cosa deve
//    concretamente significare "TX" qui (es. invio CW via CAT a una radio collegata con comandi
//    a schermo, vs. un paddle virtuale touch) prima di scrivere codice che arriva davvero a
//    trasmettere su una radio vera.
//
// Novita' v2.08-RTOSexp4 (01/12/2026): risposta alle richieste dell'utente dopo la prova di
// v2.08-RTOSexp3 - risolto il punto lasciato aperto sul "TX" (risposta dell'utente: paddle
// esterno via Grove, come sulla Cardputer) e aggiunta la parte di allenamento ancora mancante
// rispetto alla Cardputer (durata, focus automatico, auto-velocita'). Le impostazioni CW sono
// state spostate in una scheda dedicata, per non far tornare affollata la Trainer (valutazione
// richiesta esplicitamente dall'utente - vedi sotto).
// CW (panel_cw.h):
//  - NUOVA scheda "TX (paddle)": keyer CW per paddle esterno collegato alla Grove del Tab5 (porta
//    dedicata HY2.0-4P su G53=punto/G54=linea, verificata libera - nessun altro periferico del
//    progetto usa GPIO raw). PORTATO da readPad()/sendEl()/il ciclo iambic di runTxSession() della
//    Cardputer (OLR_Suite_v2.8.ino righe ~10682-10900): iambic A/B + tasto verticale, inversione
//    paddle (keySwap) per mancini - tutto riscritto come macchina a stati avanzata un passo per
//    frame (keyerTick()) invece che con waitUntil()/delay() bloccanti, per non fermare il loop()
//    di questo fork RTOS mentre il paddle resta premuto (vedi commento esteso su keyerTick()).
//    E' un oscillatore di pratica (sidetone + decodifica a schermo del proprio invio): NON invia
//    nulla via CAT/radio, per restare nello scopo "allenamento" - stessa scelta gia' fatta per non
//    portare cwassist.h (tasto CW/break-in via CAT), vedi nota piu' sopra.
//  - CW Trainer: aggiunta la DURATA dell'esercizio (durationSec_, 30-600s, default 60s) - prima
//    completamente assente rispetto alla Cardputer ("rispetto a cardputer manca la durata
//    dell'esercizio"). Il tasto "Ascolta" ora avvia/continua una sessione a tempo con contatore a
//    schermo (OK/errori/velocita'), PORTATO da startTraining()/runTraining() della Cardputer.
//  - CW Trainer: il campo risposta si attiva DA SOLO sia dopo "Ascolta" sia dopo ogni ripresa
//    automatica dell'esercizio, e dopo "Invio" si ri-attiva da solo per la lettera successiva -
//    richiesta esplicita dell'utente ("il cursore deve andare direttamente nell'inserimento della
//    lettera ascoltata... se ogni volta devo cliccare perdo tempo"): niente piu' tocco manuale sul
//    campo risposta durante un esercizio a tempo.
//  - CW Trainer: auto-velocita' (toggle in Impostazioni) - dopo 10 risposte corrette consecutive
//    +2 WPM (tetto 50), dopo 2 errate consecutive -1 WPM (pavimento = velocita' di partenza della
//    sessione) - PORTATO IDENTICO dalla formula di submitAnswer() della Cardputer (righe
//    ~11192-11217), indipendente dal meccanismo di avanzamento di livello Koch (gia' presente,
//    invariato). Richiesto esplicitamente: "guarda il comportamento su cardputer e replicalo".
//  - NUOVA scheda "Impostazioni": su valutazione richiesta dall'utente ("valuta se queste
//    impostazioni cw metterle in impostazioni con una scheda dedicata... o se metterle all'interno
//    della schermata cw d'allenamento"), tutte le impostazioni (tono/velocita'/pausa/volume/
//    categorie/caratteri custom/durata/auto-velocita'/modo keyer/inversione paddle) sono state
//    spostate qui dalla Trainer, che resta cosi' ridotta al solo percorso Ascolta/risposta/
//    Verifica/risultato - per non rischiare di far tornare affollata la schermata appena sistemata
//    in v2.08-RTOSexp3.
//  - config.h/.cpp: 4 nuovi campi persistiti su SD (cwDurationSec/cwAutoSpeed/cwKeyMode/
//    cwKeySwap), stesso schema delle impostazioni CW gia' esistenti.
//
// Decisione (01/12/2026): "questa fork e' nettamente migliore della stabile quindi da ora
// questa e' la principale" - da qui in avanti questo fork RTOS e' il progetto Tab5 principale,
// non piu' un esperimento a parte (il fork stabile OLR_Suite_Tab5.ino resta disponibile, ma non
// e' piu' quello su cui si lavora di default). Su GitHub, il branch "main" del repository
// contiene ora questo fork; il vecchio fork stabile e' stato preservato nel branch
// "stable-legacy".
//
// Novita' v2.08-RTOSexp5 (01/12/2026): richiesta esplicita dell'utente sulla sequenza da
// tastiera del Logbook durante un pile-up ("in un pile up non perdo tempo").
// LOGBOOK (panel_log.h):
//  - commitFieldEdit() (il campo che segue quando si preme Invio dalla tastiera) non avanza piu'
//    in sequenza su TUTTI i campi del modulo (Nominativo->Frequenza->Modo->RST TX->RST RX->
//    Locatore->...). Ora la sequenza INVIO e' solo: Nominativo -> Invio -> RST TX -> Invio ->
//    RST RX -> Invio -> salva il QSO e torna pronto per il Nominativo successivo. Gli altri campi
//    (Frequenza, Modo, Locatore, Parco POTA, Note, ed i due campi Contest) restano raggiungibili
//    SOLO col tocco (gia' cosi' in onTouch(), invariato) - se si lascia uno di questi con Invio
//    dalla tastiera fisica, il modulo resta semplicemente aperto sullo stesso campo, senza
//    avanzare da solo altrove ne' salvare. Frequenza/Modo restano quelli dell'ultimo QSO
//    (prefillFromLast(), gia' presente) o del VFO della radio collegata - in un pile-up si resta
//    quasi sempre sulla stessa banda/modo, si tocca il campo solo quando cambia davvero. Le
//    frecce della tastiera fisica (moveFieldFocus()/moveFieldFocusRow(), v2.05/v2.1x) restano
//    libere su tutti i campi, invariate - servono a correggere un campo precedente, non fanno
//    parte di questa sequenza rapida.
//  - verificato (nessun codice cambiato, gia' corretto): i QSO vengono salvati in formato ADIF
//    standard (qso_log.h: appendToFile()/buildAdifLine(), tag CALL/QSO_DATE/TIME_ON/BAND/MODE/
//    RST_SENT/RST_RCVD + campi opzionali) in /OLR_TAB5/LOG/log_YYYYMMDD.adi; il controllo
//    duplicati (dupeKind(), v2.01) confronta nominativo base (baseCallOf(), ignora /P /QRP /M...)
//    + banda + modo fra tutti i QSO del giorno corrente ricaricati da quel file (loadTodayFromSd())
//    - stesso nominativo/banda/modo = DUPE vero, stesso nominativo ma banda/modo diversi = solo
//    avviso informativo (coerente con la prassi radioamatoriale: banda uguale ma modo diverso non
//    e' un doppione).
//
// Novita' v2.08-RTOSexp6 (01/12/2026): richiesta dell'utente dopo aver notato sulla home
// "Prossimo Satellite - Ricerca passaggi..." lentissimo a finire e ripetuto identico ad ogni
// riavvio ("cosa sta facendo?... ad ogni avvio ricomincia da capo").
// SATELLITI (sat_core.h/panel_sat.h):
//  - spiegazione del comportamento segnalato (nessun codice "rotto": la ricerca passaggi
//    (predTick()) calcola in RAM, un pezzetto alla volta fra un giro di loop() e l'altro (budget
//    4ms, v2.05, apposta per non bloccare il touch durante il calcolo) i prossimi passaggi di
//    tutti i satelliti con TLE validi su una finestra di 24h; il risultato non veniva pero' MAI
//    salvato su SD, quindi un riavvio lo perdeva sempre e la ricerca ripartiva obbligatoriamente
//    da zero al prossimo avvio).
//  - scelta dall'utente fra piu' alternative proposte: salvare su SD l'ultimo risultato, con
//    indicazione di quanto e' vecchio, piu' un modo per forzare il ricalcolo (gia' presente: il
//    tasto "Cerca passaggi" nei pannelli Satelliti/Radar, invariato).
//  - sat_core.h: nuova cache su SD (/705SAT/passes_cache.txt, savePassesCache()/
//    loadPassesCache()) - ogni passaggio salvato per NORAD (non per indice in sats()[], che
//    dipende dall'ordine di sats.txt) insieme all'istante del completamento (predCacheEpoch());
//    predTick() la scrive ad ogni ricerca completata, panel_sat.h::prepare() la rilegge una sola
//    volta all'avvio (prima che parta la prima ricerca automatica).
//  - updateHomeInfo() nel .ino: il widget home "Prossimo Satellite" ora mostra l'elenco gia' noto
//    (dalla cache o da una ricerca completata in questa sessione) con una riga "Passaggi calcolati
//    X min/h fa" - "Ricerca passaggi... X%" si vede SOLO se non c'e' proprio nessun dato (es. il
//    primissimo avvio in assoluto, cache compresa); durante un ricalcolo (automatico ogni 6h o
//    forzato col tasto "Cerca passaggi") si vede "Aggiornamento in corso... X%" invece di un
//    elenco incompleto che cambierebbe a scatti (passes()/nPasses() vengono svuotati e
//    ricostruiti un satellite alla volta durante il calcolo).
//
// Novita' v2.08-RTOSexp7 (01/12/2026): cinque segnalazioni dell'utente dopo la prova pratica
// di v2.08-RTOSexp6 - CW Trainer (spaziatura), CW TX (esercizi col paddle), Log (riferimento
// POTA della propria attivazione, correzione QSO), tastiera fisica (velocita').
// CW TRAINER (panel_cw.h):
//  - richiesta: "diamo piu' spazio tra le righe" - righe della scheda Trainer piu' staccate fra
//    loro (listenY_/answerY_=checkY_/resultY_ spostate piu' in basso, stessa disposizione).
// CW TX / PADDLE (panel_cw.h):
//  - richiesta: "non vedo gli esercizi di tx con il paddle (importa le modalita e le logiche dal
//    progetto cardputer)" - la scheda TX prima era SOLO un oscillatore di pratica libero (si
//    sentiva il proprio invio decodificato, nessun bersaglio, nessuna valutazione): mancava
//    l'"esercizio" vero e proprio che la Cardputer ha in runTxSession()/txMakeTarget()/
//    txRegister() (OLR_Suite_v2.8.ino righe ~10682-10940).
//  - aggiunto un interruttore Libero/Esercizio nella scheda TX: in Esercizio, un bersaglio viene
//    generato con la STESSA logica della scheda Trainer (generateSequence() - rispetta mode_/
//    categorie/caratteri custom della scheda Impostazioni, un solo selettore di contenuto
//    condiviso invece di duplicarne uno apposta per il TX come la pool echoPool() della
//    Cardputer), fatto ascoltare, poi si attende l'invio col paddle (pulsante "Valuta" quando si
//    e' finito, "Riascolta bersaglio"/"Nuovo bersaglio" per riascoltare o saltare) - confronto
//    normalizzato (maiuscolo, senza spazi, come txNorm()), punteggio OK/ER e la stessa
//    auto-velocita' per streak della RX (+2 WPM ogni 10 corrette di fila, tetto 50; -1 WPM ogni 2
//    errate, pavimento alla velocita' di partenza), sessione a tempo con la STESSA durata
//    (durationSec_) della scheda Impostazioni.
//  - NON portata la simulazione QSO completa (txMode==5 sulla Cardputer, scambio CQ/RST/73):
//    fuori scopo per questa richiesta, si puo' aggiungere in seguito se serve davvero.
// LOG (panel_log.h/config.h/.cpp, panel_settings.h):
//  - richiesta: "dove inserisco la referenza della mia eventuale attivazione pota?" - il campo
//    "Parco POTA" esisteva gia' (per QSO, ADIF MY_SIG_INFO) ma andava ridigitato identico per
//    ogni singolo contatto di tutta l'attivazione. Aggiunto un campo "Parco POTA (mia
//    attivazione)" nei Settaggi (pagina Generale, nuova chiave SD MYPOTA) impostabile UNA volta
//    sola prima di uscire in POTA: prefillFromLast() lo ripropone ora in automatico su ogni nuovo
//    QSO (resta comunque modificabile/azzerabile per il singolo contatto).
//  - richiesta: "non c'e' un modo per correggere il logbook" - la lista dei QSO di oggi ora si
//    puo' toccare riga per riga per aprirla in correzione (stesso modulo di inserimento,
//    intestazione "Correzione QSO"): i bottoni Nuovo QSO/Contest diventano Annulla/Salva
//    modifiche/Elimina QSO. Il controllo DUPE non confronta piu' il QSO con se stesso durante la
//    correzione. Dato che il Log scrive in ADIF append-only (nessuna riga si puo' cambiare al
//    volo su SD), Salva/Elimina riscrivono per intero il file del giorno da entries_[] in RAM
//    (rewriteTodayFile(), stesse funzioni di scrittura di qso_log.h - nessun formato nuovo).
// TASTIERA FISICA A164 (keyboard.cpp):
//  - richiesta: "l'immissione da tastiera fisica e' un po' lenta, si puo' velocizzare?" -
//    Units.update() (una transazione I2C) viene gia' chiamato fino a 3 volte per giro di loop()
//    (TextInput::update()/pollInputAgain()) e gli eventi in coda vengono gia' svuotati tutti
//    insieme (handleKeyboard(): "while hasEvent()", non uno a frame) - l'I2C stesso restava pero'
//    al default prudente (100 kHz, Standard Mode): forzato esplicitamente a 400 kHz (Fast Mode,
//    supportato dalla generalita' degli Unit M5Stack) dopo Wire.begin(), per accorciare ogni
//    singola transazione e lasciare piu' budget al resto del giro di loop(). *** DA VERIFICARE
//    sull'hardware vero ***: se risultasse instabile (caratteri persi/ripetuti), si puo' tornare
//    a 100 kHz in keyboard.cpp::begin().
//
// Novita' v2.08-RTOSexp8 (01/12/2026): dopo la prima prova pratica di v2.08-RTOSexp7,
// l'utente ha precisato meglio cosa si aspettava dalla scheda CW TX/paddle (le 4 modalita'
// della Cardputer, QSO simulato incluso - "la piu' divertente") e ha chiesto una revisione
// generale della spaziatura su tutte le schermate.
// CW TX / PADDLE (panel_cw.h):
//  - richiesta: le modalita' erano "Libera (paddle, decodifica a schermo) / il Tab5 manda una
//    nota o una serie da rifare / il Tab5 propone una frase da inviare col paddle / QSO
//    simulato" - v2.08-RTOSexp7 aveva portato solo Libero + un unico "Esercizio" (equivalente
//    alle modalita' eco lettere/gruppi/nominativi della Cardputer, gia' unificate su
//    generateSequence()), omettendo deliberatamente Frase e QSO simulato. Qui si completa il
//    porting di runTxSession() della Cardputer (OLR_Suite_v2.8.ino, righe ~10682-10930):
//    selettore a 4 bottoni (Libero/Esercizio/Frase/QSO sim.) al posto del vecchio interruttore
//    a due stati.
//  - "Frase" (TxMode::Phrase, PORTATO da txMode==4): una frase (lista kTxPhrases[], placeholder
//    MYCALL sostituito dal nominativo di Impostazioni) viene MOSTRATA a schermo (NON suonata,
//    si copia a vista) e va inviata col paddle, poi Valuta - stesso confronto normalizzato
//    dell'Esercizio.
//  - "QSO sim." (TxMode::Qso, PORTATO da txMode==5 - "la piu' divertente"): simulazione di un
//    QSO completo in 3 passi (chiamata CQ, scambio rapporti 5NN, saluti finali "73"): la
//    controparte simulata (nominativo generato a caso) "trasmette" in CW (da copiare ad
//    orecchio, suonata come l'Esercizio) e si invia la risposta col paddle - un testo d'aiuto
//    mostra la risposta attesa (come la Cardputer fa per entrambe Frase/QSO), confronto
//    "contiene" invece che esatto (nominativi/5NN/73 possono comparire in ordine leggermente
//    diverso). Punteggio OK/ER, auto-velocita' e sessione a tempo condivisi con le altre
//    modalita' a bersaglio.
//  - "Riascolta" nascosto in modo Frase (niente da riascoltare, e' testo non suonato); il
//    bottone "Nuovo bersaglio" cambia etichetta per modalita' ("Nuova frase"/"Salta passo").
// SPAZIATURA (tutte le schermate):
//  - richiesta: "controlla dove puoi tutte le schermate e distanziamo tra loro le scritte in
//    modo che non si sovrappongano" - rivista la scheda TX (righe riorganizzate su 4 livelli
//    ben separati, vedi sopra) e ripassate tutte le altre schermate del progetto (Log,
//    Impostazioni, Satelliti, Cluster, Contest, Loop, Radar, Rotore, Spettro IC-705/QMX,
//    Waterfall, dashboard/barra di stato). Trovata e corretta UNA sovrapposizione reale: nel
//    pannello Cluster (panel_cluster.h) l'intestazione della lista spot (listY_-26) cadeva
//    DENTRO il rettangolo del filtro Modo (158..194px) - listY_ spostato da 210 a 240. Il resto
//    delle schermate usa gia' un passo di riga di 20-48px (per via del font FreeMonoBold9pt7b,
//    vedi nota in theme.h) senza sovrapposizioni reali, quindi lasciato invariato per non
//    disordinare layout gia' testati.
//
// Novita' v2.08-RTOSexp9 (01/12/2026): segnalato dall'utente che la tastiera fisica A164 non
// veniva mai riconosciuta se collegata DOPO l'accensione del Tab5 (avviando con tastiera
// staccata, poi collegandola, restava invisibile per sempre) - il meccanismo di ritentativo
// introdotto in v1.93/v1.94 (keyboard.h/.cpp, recheck() ogni 2s o forzato al tocco di un campo
// di testo) sembrava corretto a leggere il codice applicativo, ma non funzionava mai nella
// pratica. Causa individuata leggendo il sorgente della libreria M5UnitUnified (non il nostro
// codice): in M5UnitUnified.cpp, UnitUnified::add(Component&, TwoWire&) marca l'unit come
// "registrato" (campo interno isRegistered()/_manager) SUBITO alla primissima chiamata, A
// PRESCINDERE dal fatto che il dispositivo risponda o meno sull'I2C - la funzione assign()
// chiamata da add() costruisce solo l'oggetto adattatore I2C in RAM, nessuna transazione reale
// verso l'A164; la vera verifica hardware avviene solo nella successiva UnitUnified::begin()
// (che legge la versione firmware dell'A164 come controllo di presenza). Una SECONDA chiamata
// ad add() sullo stesso oggetto unit pero' fallisce SEMPRE con "Already added" e ritorna subito
// false, senza nemmeno provare begin(). Il nostro Tab5Keyboard::begin() (keyboard.cpp) pero'
// richiamava sia add() che begin() in blocco ad ogni tentativo (sia quello di setup() iniziale
// sia ogni retry di recheck()): appena il primo tentativo falliva (tastiera assente
// all'accensione), tutti i successivi fallivano all'istante su add() "Already added", senza mai
// arrivare a begin() - cioe' senza mai controllare di nuovo l'I2C vero, qualunque cosa si
// facesse dopo (collegare la tastiera, toccare un campo di testo...). FIX: aggiunto un flag
// added_ a Tab5Keyboard (keyboard.h) - Units.add() viene ora chiamato una volta sola nella vita
// del programma (al primo begin() riuscito), mentre ogni tentativo successivo (setup() o
// recheck()) richiama solo Units.begin(), che e' pienamente ripetibile e fa la vera verifica
// I2C ad ogni chiamata. Risultato atteso: collegando la A164 dopo l'accensione, il prossimo
// recheck() automatico (entro 2s) o il prossimo tocco di un campo di testo la rileva
// correttamente. *** DA VERIFICARE sull'hardware vero ***, come richiesto dall'utente
// ("la tastiera la provo tra pochi minuti").
//
// Novita' v2.08-RTOSexp10 (01/12/2026): richiesto un filtro "solo spot POTA/SOTA" nel Cluster,
// con un pulsante sulla stessa riga dei filtri Modo. panel_cluster.h: nuovo bottone "Solo
// POTA/SOTA" subito dopo l'ultimo filtro Modo (stessa riga filterY_+48, colore verde Theme::
// COL_OK quando attivo per distinguerlo a colpo d'occhio dai filtri Banda/Modo normali);
// indipendente dai filtri Banda/Modo esistenti, si applicano tutti insieme in filteredSpots()
// (s.isPota/s.isSota, gia' calcolati da parseLine()/parseShDxLine() cercando "POTA"/"SOTA" nel
// commento dello spot). Persistito su SD come gli altri filtri Cluster (config.h/.cpp, nuovo
// campo clusterPotaSotaOnly, chiave CLPOTAF).
// Richiesta anche la connessione automatica al WiFi di casa all'avvio se una rete nota viene
// rilevata: verificato leggendo il codice che questo esiste gia' da tempo (v0.82) -
// WifiMgr::connectBestKnown(config, false) viene chiamata in setup() subito dopo aver caricato
// la configurazione da SD, e prova in ordine di segnale tutte le reti salvate in Impostazioni
// che risultano visibili alla scansione, senza bisogno di alcun intervento manuale. Nessuna
// modifica di codice necessaria per questa parte - se nella pratica NON si collega da sola,
// probabile causa piu' probabile e' che nessuna rete sia ancora stata salvata/corrisponda a
// quella in portata (pagina WiFi di Impostazioni), da verificare con l'utente.
//
// Novita' v2.08-RTOSexp11 (01/12/2026): tre richieste dell'utente sul Light QRP Log.
//
// 1) "il modo non dovrebbe essere da inserire con la tastiera ma da selezionare... se e'
//    collegata una radio il modo deve essere letto da li'". panel_log.h: il campo Modo non apre
//    piu' la tastiera - startFieldEdit() intercetta il campo 2 e apre invece un selettore a
//    bottoni USB/LSB/CW/AM/FM (drawModePicker()/onTouchModePicker(), overlay sotto il blocco
//    Nominativo, un tocco fuori dai 5 bottoni chiude senza scegliere nulla). Con una radio
//    collegata il modo segue automaticamente il suo VFO ad ogni frame (syncModeFromRadio(),
//    chiamata solo per un QSO NUOVO, mai durante una correzione) tramite un nuovo
//    RadioLink::modeName() - implementato per ora SOLO sull'IC-705 (radio_icom705_link.h):
//    nuovo comando CI-V 0x04 (richiesta modo, inviata subito alla connessione) e intercettato
//    anche il comando 0x01 (broadcast "CI-V Transceive" che il 705 invia da solo quando il modo
//    si cambia a mano sulla radio, a connessione gia' stabilita) - stessa tecnica gia' usata per
//    la frequenza spontanea (comando 0x00). QMX/RedCorner NON hanno ancora un comando CAT di
//    lettura modo in questo firmware (radio_qmx_link.h) - RadioLink::modeName() di base torna
//    sempre stringa vuota, quindi con queste due radio resta comunque disponibile solo il
//    selettore manuale (nessun crash/blocco, solo nessuna lettura automatica).
//
// 2) "ho locatore, pota e note, questi campi sono riferiti a me o al contatto?" - chiarito e
//    corretta un'incoerenza trovata leggendo qso_log.h: il Locatore e' SEMPRE stato (e resta)
//    quello del CORRISPONDENTE lavorato (tag ADIF standard GRIDSQUARE, non cambia), ma il campo
//    "Parco POTA" veniva scritto SEMPRE come MY_SIG/MY_SIG_INFO (= la propria attivazione),
//    anche quando in realta' si stava solo "cacciando" (hunting) l'attivazione di qualcun altro -
//    la causa esatta della confusione segnalata. Aggiunto un nuovo tasto "Attivazione POTA/SOTA:
//    SI/NO" sulla schermata principale del Log, stessa riga/stile del gia' esistente "Contest:
//    SI/NO" (config.h/.cpp, nuovo campo logActivation, chiave SD LOGACT): quando SI, il campo si
//    chiama "Mia attivazione POTA/SOTA", si precompila dal riferimento impostato nei Settaggi
//    (cfg_.myPota, ora anche editabile direttamente da qui, subito accanto al tasto) e si scrive
//    in ADIF come MY_SIG/MY_SIG_INFO; quando NO, il campo cambia nome in "POTA/SOTA del
//    corrispondente", parte vuoto per ogni QSO (il riferimento del corrispondente cambia ad ogni
//    contatto) e si scrive come SIG/SIG_INFO - nuovo campo QsoEntry::potaIsMine (qso_log.h),
//    deciso al salvataggio da cfg_.logActivation e riletto dal file ADIF del giorno
//    (loadTodayFromSd() riconosce sia MY_SIG_INFO sia SIG_INFO). POTA o SOTA nel tag SIG/MY_SIG
//    e' dedotto dal formato del riferimento stesso (un rif. SOTA ha sempre una "/", es.
//    "I/PM-123"; un rif. POTA no, es. "IT-1234"), senza bisogno di un selettore separato. I QSO
//    gia' salvati prima di questa modifica restano "mia attivazione" (default potaIsMine=true,
//    compatibile con come venivano scritti finora).
//
// 3) "nelle impostazioni inseriamo la possibilita' di configurare QRZ... per scaricare alcuni
//    dati del QSO, ad esempio il nome". Nuovo modulo qrz_lookup.h: lookup manuale (MAI
//    automatico) contro la QRZ.com XML Data API - due richieste HTTPS bloccanti (login poi
//    ricerca, stesso compromesso gia' accettato per i TLE satellite in sat_core.h,
//    WiFiClientSecure con setInsecure()), richiamate dal nuovo bottone "Cerca su QRZ" nell'angolo
//    del blocco Nominativo del Log (visibile solo a nominativo gia' scritto). L'esito (nome,
//    locatore, QTH, o l'errore restituito da QRZ) appare per qualche secondo accanto al bottone e
//    compila Locatore/Note SOLO se ancora vuoti, per non sovrascrivere correzioni manuali gia'
//    fatte sul QSO in corso. Richiede un abbonamento QRZ.com "XML Data" attivo - senza, la
//    ricerca torna semplicemente l'errore di autorizzazione di QRZ in chiaro, nessun crash o
//    comportamento silenzioso. Credenziali (utente/password) configurabili nella nuova pagina
//    Generale dei Settaggi (panel_settings.h, campi F_QRZUSER/F_QRZPASS, chiavi SD QRZUSER/
//    QRZPASS) - la scheda Generale era gia' al suo limite di 10 righe (MAX_ROWS): alzato a 12 e
//    ridotta l'altezza riga da 48 a 42 px per restare dentro ai 664 px disponibili.
//
// Nota: nessuna delle tre modifiche tocca il pile-up rapido con sequenza INVIO (Nominativo ->
// RST TX -> RST RX -> salva) - il selettore Modo, il tasto Attivazione e il bottone QRZ restano
// tutti raggiungibili solo col touch, come gli altri campi "secondari" del modulo.
//
// Novita' v2.08-RTOSexp12 (01/12/2026): confermato dall'utente che la tastiera fisica A164 ora
// funziona correttamente (velocita' e riconoscimento, v2.08-RTOSexp9) - nessuna modifica di
// codice per questo punto, solo verifica riuscita sull'hardware vero.
//
// Richiesta aggiuntiva sul lookup QRZ (v2.08-RTOSexp11): "se configurato e se presente una
// connessione internet vorrei vedere il nome del corrispondente quando inserisco il
// nominativo" - prima la ricerca partiva solo premendo il bottone "Cerca su QRZ" a mano.
// panel_log.h: nuova autoQrzLookup(), chiamata automaticamente non appena si lascia il campo
// Nominativo (commitFieldEdit() con INVIO, o moveFieldFocus() con le frecce) - PRIMA di aprire
// qualunque connessione verifica in ordine: credenziali QRZ configurate nei Settaggi,
// nominativo non vuoto, WiFi gia' connesso in questo momento (WiFi.status() == WL_CONNECTED,
// controllo locale e istantaneo - se non c'e' rete non tenta nemmeno la richiesta, niente
// attesa di un timeout a vuoto). Non ripete la ricerca per lo stesso nominativo ad ogni
// Invio/freccia (nuovo qrzStatusCall_, confrontato con draft_.call). Il bottone manuale "Cerca
// su QRZ" resta comunque disponibile per ritentare (es. nominativo scritto prima che il WiFi si
// riconnettesse). L'esito (nome - e QTH se disponibile - o l'errore di QRZ) ora resta visibile
// finche' si riferisce al nominativo attuale, non piu' per soli 6 secondi come in v2.08-RTOSexp11
// - richiesto esplicitamente dall'utente di vederlo mentre lavora il QSO, non solo un istante.
// *** Compromesso accettato esplicitamente dall'utente insieme alla richiesta ***: la ricerca
// resta una chiamata HTTPS BLOCCANTE (login + lookup, qrz_lookup.h) di tipicamente 1-3 secondi -
// a differenza del resto del modulo (pensato per il pile-up rapido, mai un'attesa dopo aver
// scritto il nominativo), ora ogni nominativo nuovo introduce una pausa prima di passare a RST
// TX, se QRZ e' configurato. Se risultasse fastidioso in un vero pile-up, la soluzione immediata
// (senza toccare codice) e' lasciare vuote le credenziali QRZ nei Settaggi e usare solo il
// bottone manuale quando serve davvero.
//
// Novita' v2.08-RTOSexp13 (01/12/2026): risparmio batteria - richiesta esplicita dell'utente
// ("che modi abbiamo per risparmiare batteria? possiamo spegnere il display dopo un tot di
// inattivita' e riaccenderlo toccando lo schermo o un tasto della tastiera?"). Aggiunto
// spegnimento automatico del display dopo N secondi senza tocchi/tasti, riacceso dal primo
// tocco o dalla prima pressione tastiera successiva:
//  - Nuova riga "Spegni display dopo" in Settaggi/Generale (Mai/30s/1/2/5/10 min, ciclica come
//    "Luminosita'" - panel_settings.h, nuovo A_DSLEEP). Riusa cfg.standbySeconds, un campo gia'
//    presente nella config (chiave SD SLEEP, ereditato dalla Cardputer) ma MAI collegato a
//    nulla finora su questo progetto Tab5 - nessuna nuova chiave SD, retrocompatibile con un
//    config.txt gia' esistente. Default 120s (2 min), come il valore di default gia' presente
//    in quel campo.
//  - OLR_Suite_Tab5_RTOS.ino: nuovi g_displayAsleep/g_lastActivityMs/wakeDisplay()/
//    sleepDisplayIfIdle(). handleTouch()/handleKeyboard() (in cima a loop(), v1.98) aggiornano
//    g_lastActivityMs ad ogni tocco/tasto quando il display e' acceso; sleepDisplayIfIdle() -
//    chiamata subito dopo, prima della fase di disegno - spegne il display quando il tempo
//    trascorso dall'ultima attivita' supera cfg.standbySeconds (0 = "Mai", disattivato).
//  - Spegnimento: M5.Display.setBrightness(0) (la retroilluminazione, quasi certamente la voce
//    di consumo maggiore del pannello) + M5.Display.sleep() (comando di sleep al controller
//    del pannello, per il risparmio aggiuntivo che offre). *** DA VERIFICARE AL PRIMO
//    COLLEGAMENTO VERO ***: il Tab5 usa un pannello MIPI-DSI, non la SPI delle altre board
//    M5Stack dove sleep()/wakeup() di M5GFX/LovyanGFX sono piu' collaudati - se si rivelasse
//    poco affidabile su questo pannello (es. un wakeup() che non riporta davvero l'immagine),
//    la sola retroilluminazione spenta (setBrightness(0)/setBrightness(cfg.brightness)) resta
//    comunque un risparmio reale, gia' di per se' sufficiente a spegnere visivamente lo
//    schermo: in quel caso si puo' togliere la singola riga sleep()/wakeup() senza perdere il
//    resto della funzione.
//  - Riaccensione: il PRIMO tocco/tasto dopo lo spegnimento (handleTouch()/handleKeyboard())
//    chiama wakeDisplay() e torna subito, SENZA inoltrare quel tocco/tasto a sidebar/pannello
//    sottostante (come su un telefono) - altrimenti si rischierebbe di premere per sbaglio
//    quel che si trovava sotto il dito, o di scrivere alla cieca il primo carattere digitato,
//    quando lo schermo era spento.
//  - Mentre il display e' spento si salta anche l'intera fase di composizione/disegno del
//    fotogramma (dashboard, pannello attivo, barra di stato, pushSprite) - risparmio CPU oltre
//    al solo schermo, visto che ridisegnare 1280x720 ad ogni giro di loop() non e' gratis. Il
//    resto del lavoro di sottofondo (radio CAT, WiFi, ESP-NOW Loop/Rotore/Satelliti, backup
//    log, orologio/NTP) continua invariato durante lo spegnimento: e' solo la UI a fermarsi,
//    non la suite - un QSO ricevuto via CAT o un passaggio satellite non vengono persi.
//  - Risparmio batteria NON ancora affrontati in questa versione (possibili sviluppi futuri, se
//    richiesti): spegnimento del WiFi quando non necessario (va in conflitto con CAT via
//    rete/QRZ lookup/NTP, da ripensare con un timeout proprio piu' lungo), riduzione della
//    frequenza CPU dell'ESP32-P4 in idle, spegnimento vero e proprio (deep sleep) - quest'ultimo
//    perderebbe lo stato RTOS in RAM (coda touch, task, connessioni radio/WiFi) e richiederebbe
//    un riavvio completo al risveglio, piu' invasivo di un semplice spegnimento display.
//
// Novita' v2.08-RTOSexp14 (01/12/2026): tre correzioni dopo la prova pratica di v2.08-RTOSexp13
// sull'hardware vero:
//  1. Risveglio dallo standby SOLO da tastiera, mai dal touch (segnalato dall'utente). Causa
//     confermata: M5.Display.sleep() sul pannello MIPI-DSI del Tab5 mette in low-power anche il
//     controller touch (condivide alimentazione/reset col pannello), quindi inputPollTask() non
//     riceve piu' nulla da M5.Touch.getDetail() mentre il display e' "sleep" e handleTouch() non
//     vede mai un tocco da cui richiamare wakeDisplay(). Gia' previsto nel commento di exp13: si
//     toglie la riga M5.Display.sleep()/wakeup() e si spegne/riaccende SOLO la retroilluminazione
//     (setBrightness), che non tocca il controller touch - il grosso del risparmio energetico era
//     comunque il backlight, non il refresh del pannello.
//  2. Pannello Satelliti, "Prossimo passaggio" ricalcolato sempre invece di usare la cache SD
//     (segnalato dall'utente). Causa: lastAutoPred_ (panel_sat.h) e' una variabile in RAM, riparte
//     sempre da 0 ad ogni boot - la condizione "lastAutoPred_ == 0" in tick() faceva scattare una
//     ricerca completa subito dopo l'avvio anche quando loadPassesCache() aveva appena caricato
//     una cache ancora fresca (< 6h). Fix: prepare() inizializza ora lastAutoPred_ con
//     satcore::predCacheEpoch() quando la cache viene letta con successo, cosi' la ricerca
//     automatica riparte solo se la cache manca o ha davvero piu' di 6 ore.
//  3. Cluster: non si collegava da solo quando il WiFi risultava disponibile, serviva sempre
//     toccare "Connetti" a mano (segnalato dall'utente). Fix: pump() ora ritenta da sola la
//     connessione (throttle 10s, come connectCluster() stesso) se c'e' rete e l'utente non ha
//     disconnesso a mano in questa apertura del pannello (nuovo userDisconnected_, azzerato ad
//     ogni onEnter()).
// File verificati byte-per-byte sul PC dopo il commit (OLR_Suite_Tab5_RTOS.ino,
// panels/panel_sat.h, panels/panel_cluster.h). *** Tutto da verificare sull'hardware vero ***.
//
// Novita' v2.08-RTOSexp15 (01/12/2026): dopo il primo collegamento vero IC-705 confermato
// dall'utente (WiFi AP e USB funzionano entrambi, frequenza e waterfall letti), tre richieste:
//  1. Audio USB per CW Assist (NUOVO). Prima l'audio dell'IC-705 arrivava solo dalla sessione
//     di rete (WiFi, UDP 50003); via cavo restava solo il microfono del Tab5. Aggiunta una terza
//     sorgente "USB" (cwassist::SRC_USB, panels/panel_cw.h/cw_assist_audio.h) che legge l'audio
//     dalla seconda interfaccia USB della radio (classe Audio USB standard, UAC, accanto a quella
//     CDC-ACM gia' usata per il CI-V) con streaming isocrono scritto da zero in radio_icom705.h
//     (blocco "AUDIO USB"), stesso principio dell'I/Q USB gia' scritto per la QMX (qmx.h, v1.26) -
//     a differenza di quello, qui canali/bit/frequenza vengono letti dal descrittore USB della
//     radio (Format Type, UAC) invece di assunti. Il pulsante "Sorgente" in CW Assist ora cicla
//     WiFi -> USB (solo se trovata) -> Microfono. *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO ***:
//     se l'interfaccia audio e' davvero esposta collegati solo per CI-V, quale formato/frequenza
//     reale, e se il livello e' comparabile a quello WiFi (vedi commenti nei file citati).
//  2. Guadagno regolabile su Spettro/Waterfall IC-705 (panels/panel_spectrum.h), segnalato
//     dall'utente come "troppo basso di livello" dopo averlo visto dal vivo: nuovo controllo +/-
//     (default 2.0x, range 0.5-6.0x) applicato al byte 0-255 della radio prima di disegnare sia la
//     traccia che il waterfall - nessuna modifica al protocollo, solo visualizzazione.
//  3. Bug Cluster "Vai in QRG" (segnalato dall'utente): cambiava la frequenza ma mai il modo, cosi'
//     uno spot CW a 14025 con la radio su 14250 USB restava in USB. Aggiunto a RadioLink un nuovo
//     metodo generico setModeFromBandplan(modoDedotto, freqKHz) (radio_link.h, no-op di default),
//     implementato per l'IC-705 (radio_icom705_link.h): CW resta CW, FT8/DATA vanno in USB
//     (convenzione universale dei modi digitali), SSB va in LSB sotto i 10 MHz e USB sopra (bandplan
//     IARU) - *** semplificazione dichiarata ***: non viene acceso il DATA MODE separato della
//     radio, solo il modo base. panel_cluster.h chiama il nuovo metodo subito dopo la frequenza.
// Nota (richiesta esplicita dell'utente, stessa conversazione): tutte le interazioni Tab5<->IC-705
// devono restare possibili sia via WiFi sia via USB. Verificato che Doppler satellitare (sat_doppler.h)
// e i comandi CAT di Cluster/Log/Spettro usano gia' solo RadioLink::sendCiv()/isConnected(), lo stesso
// identico meccanismo qualunque sia il trasporto - nessuna modifica necessaria li', l'unica funzione
// che davvero dipendeva dal trasporto era l'audio (punto 1 sopra). Segnalato anche che il satellite
// DEMO non compare nella lista Satelliti: il motore (sat_core.h::refreshDemoPassEntry()) lo richiede
// solo se l'orologio e' sincronizzato (NTP) E il locatore e' impostato e valido in Settaggi (stesso
// prerequisito del passaggio "Locatore non impostato o non valido" gia' mostrato dal pannello) - non
// e' un bug di questa sessione, da verificare su hardware vero con locatore/ora effettivamente pronti.
//
// v2.08-RTOSexp16 (panels/panel_spectrum.h) - richiesta utente: "migliorare graficamente il
// waterfall", estenderlo alla larghezza disponibile e mostrarci sopra gli spot Cluster:
//  1. Lo sprite del waterfall non ha piu' una risoluzione interna fissa (prima 480x220, ritagliata
//     su schermi piu' larghi) ma si (ri)crea dinamicamente (ensureWaterfall()) alla larghezza/altezza
//     effettive dell'area disponibile sul canvas (fino a 1280px sul Tab5) - niente piu' spazio vuoto
//     sprecato a destra. Si ridimensiona solo quando la dimensione cambia davvero (rotazione/doppio-
//     pannello), non ad ogni frame.
//  2. La colonna con l'elenco testuale degli spot (v1.80) resta a destra ma solo se avanzano almeno
//     260px dopo aver dato la priorita' al grafico/waterfall; altrimenti si nasconde e il grafico usa
//     tutta la pagina (gli spot restano comunque visibili come overlay grafico, vedi punto 3).
//  3. Nuovo: gli spot Cluster dentro lo span corrente vengono ora marcati anche sul waterfall stesso
//     (prima solo sulla linea spettro sopra), come piccola freccia in cima, ridisegnata ogni frame
//     sopra allo sprite (non dentro, altrimenti lo scroll() la trascinerebbe via in una riga) cosi'
//     resta un riferimento di frequenza fisso anche se cambia lo span della radio.
//
// v2.08-RTOSexp17 (panels/panel_cluster.h) - richiesta utente: con la riconnessione
// automatica al Cluster (gia' presente, v2.1x/pump()) la lista spot a volte restava
// vuota - "probabilmente invia il comando troppo presto". La pausa tra login e invio
// di "sh/dx 30" (storico spot) e' passata da 3 a 4 secondi, e se dopo altri 5 secondi
// non e' ancora arrivato nessuno spot si ritenta UNA sola volta a mandare il comando,
// invece di lasciare la lista vuota per tutta la sessione finche' non arriva uno spot
// live. *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO ***: tempi scelti a occhio.
//
// v2.08-RTOSexp18 (nuovo potasota_core.h + panels/panel_cluster.h) - richiesta utente:
// sulla Cardputer (OLR_Suite_v2.8.ino) gli spot POTA/SOTA arrivano anche da un'API
// dedicata (api.pota.app, api2.sota.org.uk), non solo dal testo dei commenti del Cluster
// telnet come faceva finora il Tab5. Portato lo stesso schema (fetch sincrono HTTPClient/
// WiFiClientSecure, parsing JSON "a mano" copiato quasi verbatim da jsonGet()/
// pHandleObject() della Cardputer) in un nuovo file potasota_core.h (namespace
// potasota::), e gli spot risultanti vengono aggiunti alla STESSA lista spots_ del
// Cluster telnet (ClusterPanel::ingestApiSpot()), invece che in una lista separata come
// sulla Cardputer - richiesta esplicita dell'utente: "venisse scaricato sia il cluster
// dal telnet che dall'api e comparissero tutti insieme a meno che non seleziono solo
// POTA/SOTA" (il filtro "solo POTA/SOTA" gia' esistente, v2.1x, si applica cosi' in modo
// naturale anche a questi). Fetch ogni 10 minuti mentre il pannello Cluster e' aperto e
// c'e' rete, indipendentemente dallo stato della connessione telnet - bloccante per
// qualche secondo (stessa semplificazione gia' accettata per TLE/Contest, vedi
// contest_core.h/sat_core.h). Il tetto della lista spots_ (ClusterPanel::kMaxSpots_) e'
// stato alzato da 60 a 400 per fare posto, visto che il Tab5 ha RAM ampia (32MB PSRAM)
// a differenza del Cardputer (dove serviva una quota per fonte). *** DA VERIFICARE AL
// PRIMO COLLEGAMENTO VERO ***: formato JSON delle due API non ritestato da questa
// sessione (nessun accesso di rete qui), vedi note in potasota_core.h.
//
// v2.08-RTOSexp19 (02/12/2026) - richiesta esplicita dell'utente: "implementiamo...
// la decodifica con evidenza dei nominativi, e tutto il sistema di macro di risposta,
// comprese le macro intelligenti" per il CW Assist, con "trasmettere dal tab5 tramite
// macro (come su cardputer) o tramite immissione da tastiera (testo libero)" - confermato
// che il tasto/paddle Grove (G53/G54, gia' presente dalla v2.08-RTOSexp3) resta SOLO per
// allenarsi, mai per trasmettere davvero (CI-V non supporta un keying in tempo reale).
//   - nuovo cwactx_core.h: motore di contesto QSO e proposta macro, PORTATO quasi alla
//     lettera da cwactx.h della Cardputer (dipendente da nulla tranne stdint/string/ctype).
//   - nuovo cw_smart.h (classe CwSmart): riconoscimento nominativi/RST/parole chiave nel
//     testo decodificato (isCallsign/isMyCall/callLike/isRst/callVote/wordDone, PORTATI da
//     cwassist.h), con un secondo buffer "assistAttr_" parallelo al testo (un carattere di
//     attributo per carattere di testo, invece del buffer circolare fisso ta[]/tl[] della
//     Cardputer - qui una String va benissimo, 32MB PSRAM) + le 5 macro di risposta
//     (modelli persistiti su SD in /OLR_TAB5/CWASSIST/macros.txt, stessi segnaposto/stesso
//     formato della Cardputer) con proposta "intelligente" di quale mandare.
//   - nuovo cw_tx.h (classe CwTxEngine): trasmissione CW VERA sul 705 via CI-V 0x17 "Send
//     CW Message" (la radio genera il CW col suo keyer interno), arma/disarma con verifica
//     che la radio sia in modo CW, velocita' keyer (0x14), gestione break-in (0x16,
//     attivato automaticamente in semi se spento e ripristinato al disarmo) - PORTATO da
//     civSend()/txArm()/txSubmit()/txPump() di cwassist.h.
//   - radio_icom705_link.h: nuovi metodi sendCwChunk()/abortCwTx()/setCwSpeedWpm()/
//     setCwBreakIn()/requestCwBreakIn()/cwBreakInState() (comandi CI-V veri), piu' il
//     parsing della risposta 0x16/0x47 in update().
//   - panels/panel_cw.h (scheda "Assist"): testo decodificato ora colorato (nominativi in
//     azzurro, RST in verde, parole chiave in giallo, info NAME/QTH/... in arancio), nuova
//     sezione TX sotto (Arma/Disarma, velocita', DX votato + correzione manuale, 5 pulsanti
//     macro con quella proposta/attiva evidenziata e anteprima del testo, campo di testo
//     libero + Invia); scheda "Impostazioni": nuova riga "Dati per le macro CW" (Nome/QTH/
//     RIG/ANT/PWR/RST/rif. SOTA - il riferimento POTA e il modo Contest riusano le
//     impostazioni generali gia' esistenti, myPota/logContest, niente doppioni).
//   - config.h/.cpp: 7 nuovi campi persistiti su SD (cwaName/cwaQth/cwaRig/cwaAnt/cwaPwr/
//     cwaRst/cwaSotaRef/cwaTxWpm), chiavi CWA_* identiche a quelle della Cardputer dove il
//     campo coincide (compatibilita' SD condivisa).
// *** DA VERIFICARE AL PRIMO COLLEGAMENTO VERO *** (nessun accesso radio in questa
// sessione): se il 705 accetta davvero 0x17 mentre il CW Assist ascolta dalla stessa radio
// via WiFi/USB (rischio di decodificare il proprio sidetone - mitigato spegnendo il
// decoder durante la TX e per 400ms dopo, CwTxEngine::muted(), ma da confermare); se il
// controllo "radio in modo CW" (modeName()=="CW") basta da solo per evitare un invio su
// un modo sbagliato; tempi di invio a pezzi stimati via formula PARIS, mai cronometrati
// contro una vera trasmissione.
//
// v2.08-RTOSexp20 (02/12/2026, panels/panel_cw.h) - richiesta esplicita dell'utente dopo
// la v19: "avendo piu' spazio che sul cardputer vorrei che a schermo comparissero sia la
// macro proposta che un testo alternativo e/o un tasto libero da digitare con la
// tastiera". Prima un tocco su una delle 5 macro la rendeva "attiva" al posto della
// proposta automatica (le due si escludevano a vicenda, come sul Cardputer per forza di
// spazio); ora, avendo il Tab5 schermo da vendere, restano SEMPRE visibili insieme due
// riquadri distinti, ciascuno col testo COMPLETO gia' espanso e il proprio pulsante
// Invia: "Proposta" (segue sempre da sola il contesto del QSO, cwactx::propose()) e
// "Alternativa" (scelta a mano dai 5 chip sotto, indipendente dalla proposta - CwPanel::
// altMacro_, nuovo). Il campo di testo libero per la tastiera era gia' presente dalla
// v19 ed era gia' sempre visibile insieme alle macro: solo allargato (220->400px) visto
// lo spazio liberato dai chip (ora piccoli, senza piu' l'anteprima di testo dentro ogni
// pulsante, spostata nei due riquadri grandi).
//
// v2.08-RTOSexp21 (02/12/2026, cw_assist_audio.h + panels/panel_cw.h) - l'utente ha
// provato CW Assist con la sorgente Microfono del Tab5 e segnala "praticamente non
// decodifica nulla". Prima di correggere alla cieca (il microfono del Tab5 e il suo
// guadagno di fabbrica erano gia' segnati come "da verificare sul hardware reale" fin
// dalla sua introduzione) manca qualsiasi diagnostica a schermo per capire DOVE si
// ferma il segnale - la riga sotto "Sorgente: microfono" era un placeholder statico, e
// nessuna sorgente (nemmeno WiFi/USB) mostrava mai il livello audio che il decoder vede
// davvero. Aggiunto: (1) nuovi getter diagnostici in cw_assist_audio.h
// (micDiagStarted/Blocks/Channel/Stereo/RateHz/LevelDb) che espongono solo variabili
// gia' aggiornate da micRelease()/micStart(), nessun calcolo nuovo; (2) in panel_cw.h,
// riga "WPM/Tono" ora include anche "Liv: NN dB" da decoder_.levelDb() (gia' esistente
// in cw_decoder.h ma mai letto da nessun pannello), valida per tutte e tre le sorgenti;
// (3) la riga sotto "Sorgente: microfono" ora mostra blocchi audio ricevuti, canale
// scelto (sin/des) e livello dB di quel canale, con colore di avviso se il microfono
// non si e' avviato o se e' avviato ma i blocchi restano a zero. Questo isola il
// problema prima di cambiare altro: blocchi fermi a 0 = M5.Mic non consegna mai
// campioni su questo hardware (driver/begin()); blocchi che crescono ma livello molto
// basso = guadagno/distanza dalla radio, non firmware; livello normale ma decoder
// comunque muto = soglia "Sensibilita'"/tono atteso da rivedere. *** Tutto da leggere
// sull'hardware vero per sapere quale caso e' il nostro - nessuna modifica al
// comportamento del microfono stesso in questa versione, solo visibilita' ***.
//
// v2.08-RTOSexp22 (02/12/2026, panels/panel_cw.h) - prima prova pratica degli
// indicatori di exp21: il microfono Tab5 CATTURA davvero (blocchi che crescono nel
// tempo, canale "sin" scelto, livello che varia con l'audio) ma CW Assist decodifica
// lettere che non corrispondono al Morse ascoltato - probabile tono/soglia del
// decoder non allineati al tono reale captato dal microfono (via altoparlante/
// YouTube, percorso acustico con eco/colorazione diversi dal collegamento diretto
// WiFi/USB), da verificare con gli indicatori "Tono"/"Liv" aggiunti in exp21 (non
// ancora toccato in questa versione). Segnalato anche un problema di layout, non
// legato al microfono: con l'altezza vera del pannello (720 - TOPBAR_H(56) = 664 px,
// vedi sotto) il fondo della scheda TX usciva dallo schermo - aFreeY_(648)+aFreeH_(44)
// = 692 px, 696 con la riga "In trasmissione...", contro i 664 disponibili. Corretto
// riducendo da 4 a 2 le righe del testo decodificato (drawAssist()) e spostando in
// alto di 50 px tutte le Y della scheda TX (aTxY_/aPropY_/aChipY_/aFreeY_) - nuovo
// fondo 646 px, 18 px di margine. Verificato leggendo M5Unified.inl
// (_microphone_enabled_cb_tab5): il Tab5 usa davvero ENTRAMBI i microfoni di bordo
// (registri ES7210 MIC12_PDN=0x00 "non spenti" per mic1+mic2, MIC34_PDN=0xFF per
// mic3+mic4 "spenti") portati come i due canali L/R dello stream stereo - la
// selezione automatica del canale piu' forte in cw_assist_audio.h li sta gia'
// sfruttando entrambi correttamente, nessuna modifica necessaria su questo punto.
//
// v2.08-RTOSexp23 (02/12/2026, panels/panel_cw.h) - seconda prova pratica: confermato
// che il tono si aggancia bene (750 Hz stabile, "auto") e il livello e' presente
// (~46 dB), ma a qualunque Sensibilita' provata (1,2,5,8,9) la decodifica resta
// "totalmente sballata" e la maggior parte dei caratteri sono "E" (un solo punto).
// Sensibilita' sbagliata e' stata cosi' esclusa (il problema non e' la soglia
// assoluta). Sospetto principale: la stima automatica di velocita'/pause del
// decoder (dit/letterGap/wordGap, updateSpeed()/pushGap() in cw_decoder.h) si
// "sporca" se un tratto lungo viene spezzato da un buco/eco nel percorso acustico
// (altoparlante -> aria -> microfono, molto piu' soggetto a multipath/nulli di
// stanza di un collegamento diretto WiFi/USB): pezzi piu' corti del vero segno
// trascinano la velocita' stimata verso l'alto, e una volta storta la stima NON SI
// RESETTAVA MAI da sola per tutta la sessione (il decoder_ veniva inizializzato una
// sola volta, decoderInit_, alla primissima pressione di "Avvia" dall'accensione del
// Tab5) - da cui raffiche di singoli punti isolati ("E") invece dei caratteri veri,
// un sintomo compatibile con una velocita' stimata ormai scappata verso l'alto.
// Corretto: decoder_.begin() ora viene richiamato sia ad ogni "Avvia" (non solo la
// prima volta) sia dal bottone "Pulisci testo" (prima azzerava solo il testo a
// schermo), cosi' si puo' ripartire con una stima pulita senza riavviare il
// firmware. *** Da verificare sull'hardware vero: questo e' un sospetto ragionato
// dalla lettura del codice, non confermato da un log di campo - se "E" a raffica
// continua anche subito dopo un "Pulisci testo"/riavvio dell'ascolto, il problema e'
// altrove (es. inviluppo che sale e scende piu' volte dentro un singolo tratto per
// via di nulli acustici, non solo la stima di velocita') ***.
//
// v2.11 (02/12/2026, http_loop_rotor.h + radio_icom705_link.h + panels/panel_loop.h)
// - Accordo automatico della Loop Magnetica: legge il ROS dall'IC-705 via CI-V
// (comando 15 12) e sposta il motore della Loop (via loophttp::, HTTP sulla rete AP
// della Loop) per trovare il punto di minimo ROS alla frequenza attuale. Prima un
// salto grezzo (interpolazione lineare fra le due memorie piu' vicine alla frequenza,
// le 8 memorie della Loop sono nominate con la frequenza stessa, es. "7.100"), poi
// una ricerca fine a bassa potenza (~1W, CI-V 14 0A, salvata e ripristinata sempre a
// fine accordo) tastando il PTT via CI-V (1C 00) per letture brevi - budget massimo 9
// letture, tetto di sicurezza di 25s di trasmissione cumulativa dalla prima tastata.
// Richiede l'IC-705 collegato via USB (non in WiFi/AP): il Tab5 ha un solo WiFi e
// quello serve per restare agganciato alla rete della Loop durante l'accordo - vedi
// la guardia in panel_loop.h (bottone "Accorda" disabilitato finche' non e' cosi').
// Il modo della radio (es. USB/LSB) viene letto, forzato a FM (CI-V 26 00/26,
// serve una portante costante per un ROS affidabile - su SSB senza modulare il
// meter non direbbe nulla di utile) e rimesso IDENTICO a fine accordo, come gia'
// fatto per la potenza - l'utente non deve piu' cambiarlo a mano prima di accordare
// (corretto lo stesso giorno: la prima versione si limitava ad avvisare l'utente
// di mettere lui FM/RTTY, insufficiente se si parte da USB/LSB come segnalato).
//
// v2.12 (03/12/2026): quattordici segnalazioni dell'utente dopo la prova sul campo del
// fork RTOS (soprattutto Satelliti, Cluster, CW Trainer/Assist, Loop, Rotore, Spettro).
// - sat_core.h: budget di ricerca passaggi (predTick()) ora parametrico - 15ms quando
//   Satelliti/Radar non sono la vista attiva (prima sempre 4ms fissi), per velocizzare
//   "Prossimo satellite" in Home senza rallentare il touch quando quei due pannelli
//   sono davvero a schermo (li' restano throttlati come prima, vedi isHeavyPanel()).
// - sat_core.h: corretto refreshDemoPassEntry() - all'array passaggi pieno (50, con 13+
//   satelliti reali puo' capitare) lo slot del satellite Demo veniva scartato per
//   sempre invece di riusare lo slot piu' vecchio (come gia' fa addPass() per i
//   satelliti veri): root cause del Demo "non lo vedo mai" segnalato dall'utente.
// - panel_sat.h: dropdown satelliti ora scorrevole (era fissa a 8 righe) con barra
//   Su/Giu e contatore, stesso schema gia' usato in panel_contest.h/panel_cluster.h -
//   prima oltre il 7°-8° satellite in elenco non si vedevano piu' (serviva anche a
//   mostrare il Demo, che finiva sempre fuori). drawRotorCard()/drawDopplerCard()/
//   drawLogCard() ora usano Theme::drawFit() invece di drawString() senza limite di
//   larghezza per le scritte di stato grigie, che uscivano dal bordo dei 3 riquadri in
//   basso quando il pannello e' nel layout stretto a 3 colonne affiancate.
// - panel_cluster.h: elenco spot ora scorrevole (stessa barra Su/Giu) - prima fisso ai
//   soli ultimi 12 spot. Aggiunto tick() pubblico che avanza pump() (telnet+POTA/SOTA)
//   da OLR_Suite_Tab5_RTOS.ino ad ogni giro invece che solo dentro draw(): il widget
//   home "Ultimi spot Cluster" restava vuoto all'avvio finche' non si visitava il
//   pannello Cluster e si tornava indietro.
// - panel_cw.h: tre sovrapposizioni di testo corrette (Trainer: etichetta "Modo:"
//   troppo vicina alla barra schede; Assist: etichetta "Sensibilita'" spostata sulla
//   riga dei bottoni -/+ invece che sopra al bottone "Avvia"; Settaggi: righe
//   rialzate per non finire sotto la barra schede all'altezza di "Modo esercizio").
//   La sorgente "sempre solo Microfono/705" (USB non selezionabile) resta IN STUDIO:
//   gia' strumentata con log diagnostici (vedi radio_icom705.h, usbFindAudio()) da una
//   segnalazione precedente, serve un log seriale reale da USB collegato per capire
//   cosa manca nell'enumerazione - nessuna modifica di codice senza quel dato.
// - panel_loop.h: corretto un bug reale nell'Accordo automatico (ROS) - atTxStartMs_
//   non veniva mai azzerato in atStart(), quindi dal secondo tentativo in poi (oltre
//   25s dal primo) il tetto di sicurezza TUNE_WALL_MS scattava subito, bloccando la
//   vera lettura ROS: esattamente il sintomo "il motore gira ma non controlla piu' il
//   ROS, va in TX" segnalato dall'utente. Aggiunto anche un riquadro con la frequenza
//   letta dalla radio via USB accanto al bottone "Accorda" (richiesta esplicita), e
//   corrette le due righe di stato che si sovrapponevano al bottone.
// - panel_loop.h: la WiFi.disconnect() di onExit() (uscita dal pannello) e' ora
//   rimandata al giro di tick() successivo invece di essere chiamata a meta' del
//   cambio schermata - tentativo di correggere la "schermata azzurra con ridisegno
//   dell'interfaccia" segnalata ad ogni ingresso/uscita dal pannello Loop.
//   *** DA VERIFICARE SU HARDWARE REALE ***, nessun modo di riprodurre un glitch
//   grafico legato al bus WiFi/SDIO senza il Tab5 vero davanti.
// - panel_rotor.h: i valori AZ/EL di "Comando manuale" e il trim di "Calibrazione
//   meccanica" sono ora nel titolo della card invece che su una riga a parte che
//   finiva dietro ai bottoni +/- (card troppo strette nel layout affiancato per
//   aggiungere una riga senza far traboccare le card sotto).
// - panel_spectrum.h: il controllo "Guadagno" (e il bottone "Accendi/Spegni scope")
//   usavano coordinate assolute pensate per lo schermo intero a 1280px, mentre il
//   resto del pannello (grafico, waterfall, elenco spot) si adatta gia' da tempo alla
//   larghezza vera del canvas (v2.08-RTOSexp16) - nel layout a doppio pannello/piu'
//   stretto finivano disegnati oltre il bordo destro visibile. Ora si allineano a
//   destra rispetto alla larghezza reale del canvas.
//
// Librerie richieste (Arduino IDE, scheda "M5Tab5"):
//   - M5Unified  >= 0.3.0
//   - M5GFX      >= 0.3.0
//   - M5Unit-KEYBOARD + M5UnitUnified + M5Utility + M5HAL (driver tastiera A164)
// La SD condivisa con OLR Suite Cardputer / 705-Sat usa lo stesso formato
// di config.txt (vedi config.h/.cpp).

#include <M5Unified.h>
// 03/12/2026: 1 = invio del fotogramma con il PPA hardware (fast_push.h), 0 = vecchio pushSprite()
#define OLR_PPA_PUSH 1
#include "fast_push.h"
#include <SD.h>
#include <math.h>
#include <string.h>
#include "theme.h"
#include "config.h"
#include "wifi_mgr.h"
#include "text_input.h"
#include "dashboard.h"   // v2.25: include anche icons.h
#include "status_bar.h"
#include "audio_route.h"   // v2.39: cuffie inserite = altoparlante spento
#include "panel_base.h"
#include "key_nav.h"   // v2.28: navigazione frecce/Invio/Tab/Esc dalla tastiera fisica
#include "radio_link.h"
#include "radio_icom705.h"
#include "radio_icom705_link.h"
#include "qmx.h"
#include "radio_qmx_link.h"
#include "espnow_loop_rotor.h"
#include "home_extra.h"   // v2.24: alba/tramonto e stima batteria per la home (solo calcolo locale)
#include "http_loop_rotor.h"   // v2.09: trasporto HTTP per i pannelli manuali Loop/Rotore (vedi quel file)
#include "esp_sntp.h"   // v1.90: notifica di sincronizzazione NTP avvenuta (per salvare l'ora nell'RTC del Tab5)
#include "freertos/FreeRTOS.h"   // v2.00-RTOS (esperimento)
#include "freertos/task.h"
#include "freertos/queue.h"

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
#include "panels/panel_spectrum.h"
#include "panels/panel_spectrum_qmx.h"
#include "panels/panel_waterfall.h"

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
constexpr int PANEL_SPECTRUM705 = 7;    // v2.00: usato dal nuovo WaterfallPanel (voce unica "Waterfall")
constexpr int PANEL_SPECTRUM_QMX = 8;   // v2.00: idem
constexpr int PANEL_RADAR = 9;         // v2.00: usato dal bottone "Radar" dentro SatPanel (ex voce propria nel menu)

SettingsPanel settingsPanel(config, &radioLink, &qmxRadioLink);
LogPanel logPanel(config, &g_activeRadio);   // v1.90: + radio attiva, per precompilare frequenza/banda dal VFO
ClusterPanel clusterPanel(config, &g_activeRadio);
CwPanel cwPanel(config, &radioLink);   // v2.04: + config, per ritrovare le impostazioni del Trainer al riavvio
LoopPanel loopPanel(config, radioLink);   // v2.11: + radioLink (Icom705Link&), per l'accordo automatico ROS via CI-V
RotorPanel rotorPanel(config);         // v2.09: + config, per SSID/pass AP e trim salvati
SatPanel satPanel(config, &radioLink, &logPanel, PANEL_LOG, PANEL_RADAR);   // v1.4x: stesso radioLink condiviso di Cluster/CW Assist, + puntatore al Log per "Log QSO rapido"; v2.00: + indice di RadarPanel per il bottone "Radar"
SpectrumPanel spectrumPanel(&radioLink, &clusterPanel);   // novità v1.06: scope CI-V solo IC-705 (legato concretamente, come CwPanel/SatPanel), overlay spot dal Cluster condiviso
SpectrumQmxPanel spectrumQmxPanel(&qmxRadioLink, &clusterPanel);   // novità v1.26: panadapter I/Q USB solo QMX/RedCorner, FFT nostra
RadarPanel radarPanel(config, &satPanel, PANEL_SAT);   // novità v1.5x: vista d'insieme su tutti i satelliti/passaggi, "tocca una barra" rimanda a Satelliti; v2.04: + config, "solo preferiti" condiviso con Satelliti
WaterfallPanel waterfallPanel(PANEL_SPECTRUM705, PANEL_SPECTRUM_QMX);   // v2.00: voce unica "Waterfall" nel menu, sceglie poi 705/QMX

Panel *panels[] = {
  &logPanel, &clusterPanel, &cwPanel, &loopPanel, &rotorPanel, &satPanel, &settingsPanel, &spectrumPanel, &spectrumQmxPanel, &radarPanel, &waterfallPanel
};
constexpr int PANEL_SETTINGS = 6;   // indice in panels[]/sidebarItems - scorciatoia dalla barra di stato (v0.83)
constexpr int PANEL_WATERFALL = 10; // v2.00: indice del nuovo WaterfallPanel

// v2.00: etichette accorciate ("Logbook", "CW", ...) e menu ridotto da 9 a 8
// voci, su richiesta esplicita dell'utente (30/11/2026): "Spettro IC-705" e
// "Spettro QMX" diventano un'unica voce "Waterfall" (sceglie la radio dopo),
// "Radar Satelliti" non ha piu' una voce propria (si raggiunge da un bottone
// dentro Satelliti, vedi panel_sat.h) - nella sidebar piu' corta c'e' spazio
// per etichette piu' grandi (Theme::TXT_SIDEBAR in dashboard.h).
const SidebarItem sidebarItems[] = {
  // v2.25: stesso ordine e stessi colori della Home a riquadri; quarto campo = colore (icons.h)
  {"Logbook",      PANEL_LOG,       Icons::LOG,       Icons::C_LOG},
  {"Cluster/POTA", 1,               Icons::CLUSTER,   Icons::C_CLUSTER},
  {"CW",           2,               Icons::CW,        Icons::C_CW},
  {"Waterfall",    PANEL_WATERFALL, Icons::WATERFALL, Icons::C_WF},
  {"Satelliti",    PANEL_SAT,       Icons::SAT,       Icons::C_SAT, "Satellites"},
  {"Loop",         3,               Icons::LOOP,      Icons::C_LOOP},
  {"Rotore",       4,               Icons::ROTOR,     Icons::C_ROTOR, "Rotator"},
  // Settaggi: dalla Home (riquadro) o dalla scorciatoia nella barra di stato (v1.98).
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
  Theme::applyFont(canvas);   // v1.90: font leggibile (vedi theme.h) - prima restava il Font0 6x8 di default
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
  // v1.92: "Orizzontale bloccata" dava lo schermo capovolto (180°) - il
  // commento della stessa Automatica qui sotto chiarisce perche': tra le
  // due varianti orizzontali possibili, 0 e' quella "capovolta" (ax<0) e 2
  // e' quella "dritta" (ax>0) - il blocco usava per errore 0 invece di 2.
  // Verticale bloccata (1) restava giusta, confermata dall'utente.
  if (config.rotationMode == 1) return 2; // Orizzontale bloccata
  if (config.rotationMode == 2) return 1; // Verticale bloccata

  if (!M5.Imu.isEnabled()) return current; // nessun IMU: resta dov'e'

  M5.Imu.update();
  auto d = M5.Imu.getImuData();
  float ax = d.accel.x, ay = d.accel.y;

  const float kThreshold = 0.5f; // evita scatti quando il tablet e' quasi piatto
  if (fabs(ax) < kThreshold && fabs(ay) < kThreshold) return current;

  if (fabs(ax) > fabs(ay)) {
    // v1.98: l'utente conferma che "Orizzontale bloccata" (v1.92, enum
    // fisso 2="dritto"/0="capovolto") e' corretta, ma la modalita'
    // Automatica restava capovolta di 180 - il bug non era piu' nell'enum
    // ma nel segno ax->orientamento qui sotto, rimasto "la mia miglior
    // ipotesi" mai verificata (vedi commento in testa alla funzione):
    // scambiati i due casi.
    return (ax > 0) ? 0 : 2; // orizzontale, capovolto o dritto
  }
  return (ay > 0) ? 1 : 3;   // verticale, un lato o l'altro - mai segnalata come sbagliata, non toccata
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
// v2.31: contatore attivazione POTA/SOTA per la barra (aggiornato 1 volta/s in loop()).
static int g_activationCount = -1;

void drawTopBar() {
  StatusBar::draw(canvas, config, *activeRadioLink(), g_activationCount);   // v0.90: IC-705 o QMX/RedCorner, qualunque sia attiva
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

// ---------------------------------------------------------------------------
// v2.00-RTOS (ESPERIMENTO, fork separato da v2.08 - non tocca
// OLR_Suite_Tab5.ino "stabile"): primo passo verso lo schema a task separati
// di OrcSDR/BeeSDR (vedi il confronto dell'utente, 01/12/2026). Si sposta
// SOLO la lettura hardware del touch (M5.update() + M5.Touch.getDetail(),
// la transazione I2C col GT911) su un secondo task FreeRTOS dedicato
// (core 0, il loop() Arduino resta sul core 1 come sempre) - cosi' il
// campionamento touch avviene a cadenza fissa (~4ms) SEMPRE, anche durante
// un giro di loop() lungo (disegno pesante), invece di dipendere da quanto
// spesso loop() arriva a ripassare di li'.
//
// Perche' SOLO il touch e non anche tastiera/pannelli: analizzando il
// codice, le frecce/Invio della tastiera fisica NON erano il problema
// segnalato in questa sessione (gia' risolto in v2.05, vedi
// moveFieldFocus() in panel_log.h) - il touch e' l'unico punto per cui
// l'utente ha segnalato tocchi persi ("spesso se clicco... non accade
// nulla"). Spostare ANCHE Keyboard5/VKeyboard avrebbe richiesto che la
// libreria M5Unit-KEYBOARD (Units.update()/hasEvent()/nextEvent(), vedi
// keyboard.cpp) fosse sicura da usare da un thread diverso da
// TextInput::setTextEntryMode() (chiamata dai pannelli sul loop()) - non
// verificabile dal codice sorgente con certezza, quindi lasciata cosi'
// com'era per non introdurre un rischio concreto (corruzione bus I2C/stato
// interno) a fronte di un beneficio che l'utente non ha chiesto.
//
// Perche' e' una coda e non un mutex attorno a M5.Touch: wasPressed() di
// M5Unified confronta lo stato "corrente" con quello dell'ULTIMA chiamata a
// M5.update() - se il nuovo task la richiama ogni 4ms ma loop() (occupato a
// disegnare) rilegge wasPressed() solo ogni 100ms, un tocco rapido
// avvenuto in mezzo sparirebbe comunque (il confronto si farebbe tra due
// letture sbagliate). Il task quindi rileva LUI STESSO il fronte di
// pressione (wasPressed(), l'unico usato in questo firmware: nessun
// pannello legge wasReleased()/isHolding(), verificato con una ricerca nel
// codice) e lo mette in coda come evento gia' pronto (x,y) - una coda
// FreeRTOS e' thread-safe di per se' (xQueueSend/Receive), quindi loop()
// la svuota quando puo', senza perdere nessun tocco nel frattempo, invece
// di dover rileggere l'hardware in tempo utile.
//
// Cosa NON cambia: onTouch()/onKey()/draw() dei pannelli restano TUTTI
// sullo stesso thread di sempre (loop(), core 1) - nessuna String, nessun
// editingField_/draft_ ecc. e' mai letto o scritto da due thread: zero
// rischio nuovo li', a differenza di una riscrittura completa a due task
// (quella vera, piu' grande, ancora rimandata - vedi nota in cima a
// loop()). Se questo esperimento aiuta la fluidita' del touch, i pannelli
// restano un possibile secondo passo futuro, da valutare solo dopo aver
// verificato questo primo passo sull'hardware vero.
struct TouchTapEvt { int16_t x, y; };
static QueueHandle_t g_touchQueue = nullptr;
static TaskHandle_t g_inputTaskHandle = nullptr;

// ---------------------------------------------------------------------------
// v2.1x: risparmio batteria - spegnimento automatico del display dopo un
// periodo di inattivita', riacceso toccando lo schermo o premendo un tasto
// qualsiasi della tastiera (richiesta esplicita dell'utente, 01/12/2026:
// "possiamo spegnere il display dopo un tot di inattivita' e riaccenderlo
// toccando lo schermo o un tasto della tastiera?"). Timeout configurabile in
// Settaggi/Generale ("Spegni display dopo": Mai/30s/1-2-5-10min), riusa
// cfg_.standbySeconds - un campo gia' presente (chiave SD SLEEP, portato
// dalla Cardputer) ma mai collegato a nulla su questo progetto Tab5 prima
// d'ora.
//
// Cosa fa davvero lo spegnimento: M5.Display.setBrightness(0) (sicuramente
// efficace: la retroilluminazione e' quasi certamente la voce di consumo
// maggiore del pannello) + M5.Display.sleep() (comando "sleep" al
// controller del pannello stesso, per il risparmio ulteriore che offre -
// *** DA VERIFICARE sull'hardware vero: il Tab5 usa un pannello MIPI-DSI,
// non la SPI delle altre board M5Stack dove sleep()/wakeup() sono piu'
// collaudati - se si rivelasse poco affidabile su questo pannello, la sola
// retroilluminazione spenta resta comunque un risparmio reale e gia' functioning
// di per se' ***). In piu', mentre il display e' spento si salta l'intera
// fase di composizione/disegno del fotogramma (vedi loop()) - CPU risparmiata
// oltre al solo schermo, visto che ridisegnare 1280x720 e mandarlo via
// pushSprite() non e' gratis. Tutto il resto (radio CAT, WiFi, ESP-NOW
// Loop/Rotore/Satelliti, backup log) continua a girare invariato durante lo
// spegnimento - e' solo il display/la UI a fermarsi, non la suite.
//
// Il PRIMO tocco/tasto dopo lo spegnimento serve SOLO a riaccendere (come su
// un telefono): non viene inoltrato al pannello/sidebar sotto, per non far
// scattare per sbaglio un bottone che si trovava li' sotto il dito.
static bool g_displayAsleep = false;
static unsigned long g_lastActivityMs = 0;

static void wakeDisplay() {
  g_lastActivityMs = millis();
  if (!g_displayAsleep) return;
  // v2.1x fix (01/12/2026, segnalato dall'utente su hardware vero): lo standby
  // funzionava, ma il risveglio avveniva SOLO da tastiera, mai dal touch. Causa:
  // M5.Display.sleep() sul pannello MIPI-DSI del Tab5 mette in low-power anche il
  // controller touch (che condivide alimentazione/reset col pannello), quindi
  // inputPollTask() non riceve piu' nessun evento da M5.Touch.getDetail() mentre
  // il display e' "sleep" - il tocco non arriva mai fino al controllo
  // g_displayAsleep in handleTouch(), che quindi non scatta mai. Gia' previsto nel
  // commento di exp13 ("se poco affidabile, la sola retroilluminazione spenta
  // resta comunque un risparmio funzionante"): si toglie Display.sleep()/wakeup()
  // e si spegne/riaccende SOLO la retroilluminazione (setBrightness), che non
  // tocca il controller touch - il grosso del risparmio energetico era comunque
  // il backlight, non il refresh del pannello.
  M5.Display.setBrightness(config.brightness);
  g_displayAsleep = false;
}

static void sleepDisplayIfIdle() {
  if (g_displayAsleep) return;
  if (config.standbySeconds == 0) return;   // "Mai"
  if (millis() - g_lastActivityMs < (unsigned long) config.standbySeconds * 1000UL) return;
  M5.Display.setBrightness(0);   // v2.1x: solo backlight, vedi commento in wakeDisplay()
  g_displayAsleep = true;
}

static void inputPollTask(void *) {
  for (;;) {
    M5.update();
    auto t = M5.Touch.getDetail();
    if (t.wasPressed()) {
      TouchTapEvt e{ (int16_t) t.x, (int16_t) t.y };
      xQueueSend(g_touchQueue, &e, 0);   // non bloccante: se la coda e' piena si scarta (non dovrebbe mai capitare, coda da 8 tocchi)
    }
    vTaskDelay(pdMS_TO_TICKS(4));
  }
}

static void updateHomeInfo();               // v2.24: definita piu' sotto

// ---------------------------------------------------------------------------
// v2.28: navigazione da tastiera fisica (vedi key_nav.h). Fuori dall'editing:
//   frecce = sposta il focus sull'elemento vicino in quella direzione (Home,
//            barra laterale, bottoni/campi/righe dei pannelli, anche tra i due
//            pannelli in doppio pannello)
//   Invio  = "tocca" l'elemento a fuoco (tocco sintetico nella coda del touch)
//   Tab    = elemento successivo in ordine di lettura
//   Esc    = torna alla Home (come l'icona Home); sulla Home nasconde il focus
// La prima freccia/Tab/Invio rende solo visibile il focus, senza agire.
// v2.29: scorrimento verticale dei pannelli piu' alti dello spazio visibile (doppio pannello,
// verticale). Uno stato per slot di disegno (0 = canvas A / pannello singolo, 1 = canvas B).
struct SlotScroll { int panel = -1, scroll = 0, maxScroll = 0, x = 0, y = 0, w = 0, h = 0; };
static SlotScroll g_scroll[2];
static constexpr int SCROLLBAR_W = 26;

// Sposta lo slot di d pixel (positivo = contenuto verso l'alto) e tiene allineato il focus.
static void scrollSlotBy(int s, int d) {
  SlotScroll &ss = g_scroll[s];
  int ns = ss.scroll + d;
  if (ns > ss.maxScroll) ns = ss.maxScroll;
  if (ns < 0) ns = 0;
  int real = ns - ss.scroll;
  if (real == 0) return;
  ss.scroll = ns;
  KeyNav::shiftSlot(s, -real);
  if (KeyNav::fx >= ss.x && KeyNav::fx < ss.x + ss.w) KeyNav::fy -= real;
}

// Dopo uno spostamento del focus: se l'elemento e' fuori dalla parte visibile, scorre.
static void keyNavEnsureVisible() {
  int i = KeyNav::current(); if (i < 0) return;
  const KeyNav::R &r = KeyNav::at(i);
  for (int s = 0; s < 2; s++) {
    SlotScroll &ss = g_scroll[s];
    if (ss.panel < 0 || ss.maxScroll <= 0 || KeyNav::fx < ss.x || KeyNav::fx >= ss.x + ss.w) continue;
    if (r.y < ss.y + 6) scrollSlotBy(s, r.y - (ss.y + 12));
    else if (r.y + r.h > ss.y + ss.h - 6) scrollSlotBy(s, (r.y + r.h) - (ss.y + ss.h - 12));
  }
}

static int g_keyNavInjected = 0;            // tocchi sintetici ancora in coda (non nascondono il focus)
static int g_keyNavPrevA = -2, g_keyNavPrevB = -2;

static void keyNavGoHome() {
  if (activePanel[0] >= 0) panels[activePanel[0]]->onExit();
  if (activePanel[1] >= 0) panels[activePanel[1]]->onExit();
  activePanel[0] = activePanel[1] = -1;
  focusedSlot = 0;
  dashboard.setHome(true);
  updateHomeInfo();
}

static void keyNavHandle(const KeyEvent &ev) {
  bool home = activePanel[0] < 0 && activePanel[1] < 0;
  if (ev.action == KeyAction::Esc) {
    if (home) KeyNav::visible = false;
    else keyNavGoHome();   // il focus passa da solo al primo riquadro (keyNavFrame)
    return;
  }
  bool nav = ev.action == KeyAction::Up || ev.action == KeyAction::Down || ev.action == KeyAction::Left ||
             ev.action == KeyAction::Right || ev.action == KeyAction::Tab || ev.action == KeyAction::Enter;
  if (!nav) return;
  if (!KeyNav::visible) { KeyNav::show(focusedSlot); return; }   // prima pressione: mostra dove si e'
  switch (ev.action) {
    case KeyAction::Up:    KeyNav::move(0); break;
    case KeyAction::Down:  KeyNav::move(1); break;
    case KeyAction::Left:  KeyNav::move(2); break;
    case KeyAction::Right: KeyNav::move(3); break;
    case KeyAction::Tab:   KeyNav::next(); break;
    case KeyAction::Enter: {
      int i = KeyNav::current();
      if (i < 0 || !g_touchQueue) break;
      const KeyNav::R &r = KeyNav::at(i);
      TouchTapEvt e{ (int16_t) (r.x + r.w / 2), (int16_t) (r.y + r.h / 2) };
      if (xQueueSend(g_touchQueue, &e, 0) == pdTRUE) g_keyNavInjected++;
      break;
    }
    default: break;
  }
  if (ev.action != KeyAction::Enter) keyNavEnsureVisible();   // v2.29: segue il focus se il pannello scorre
  // in doppio pannello lo slot "a fuoco" (quello che riceve i tasti) segue il focus
  if (dashboard.splitMode() && activePanel[0] >= 0 && activePanel[1] >= 0 && KeyNav::fx >= 0) {
    int halfX = dashboard.width() + (Theme::screenW() - dashboard.width()) / 2;
    if (KeyNav::fx > dashboard.width()) focusedSlot = (KeyNav::fx >= halfX) ? 1 : 0;
  }
}

// Una volta per fotogramma, dopo aver disegnato pannelli e barra: dopo un cambio
// di pannello porta il focus sul primo elemento del pannello nuovo (o della Home),
// poi disegna il riquadro arancio.
static void keyNavFrame() {
  if (activePanel[0] != g_keyNavPrevA || activePanel[1] != g_keyNavPrevB) {
    bool home = activePanel[0] < 0 && activePanel[1] < 0;
    if (KeyNav::visible && g_keyNavPrevA != -2) {
      if (home) KeyNav::focusOn(KeyNav::firstOf(0, KeyNav::shellN));
      else {
        bool split = dashboard.splitMode() && activePanel[0] >= 0 && activePanel[1] >= 0;
        KeyNav::pendingPanelSlot = split ? focusedSlot : 0;   // a pannello singolo si disegna sempre nello slot 0
      }
    }
    g_keyNavPrevA = activePanel[0]; g_keyNavPrevB = activePanel[1];
  }
  KeyNav::drawOverlay(canvas, focusedSlot);
}

void handleTouch() {
  TouchTapEvt t;
  if (xQueueReceive(g_touchQueue, &t, 0) != pdTRUE) return;   // v2.00-RTOS: niente di nuovo in coda

  // v2.1x: display spento -> questo tocco serve SOLO a riaccenderlo, non va
  // inoltrato a sidebar/pannelli (altrimenti si rischia di premere per sbaglio
  // quel che si trovava sotto il dito quando lo schermo era spento).
  if (g_displayAsleep) { wakeDisplay(); return; }
  g_lastActivityMs = millis();
  // v2.28: un tocco vero nasconde il focus della tastiera; quello sintetico di INVIO no
  if (g_keyNavInjected > 0) g_keyNavInjected--; else KeyNav::visible = false;

  int sw = Theme::screenW();
  int sh = Theme::screenH();

  // La tastiera virtuale (se visibile) ha priorita' su tutto il resto.
  if (TextInput::onTouch(t.x, t.y, sw, sh)) return;
  dashboard.setHome(activePanel[0] < 0 && activePanel[1] < 0);   // v2.25: sulla Home niente barra laterale

  // Barra di stato in alto (v0.83): priorita' su sidebar/pannelli, sta
  // sopra a tutto. Usa coordinate schermo RAW (non spostate), perche' la
  // barra occupa y=[0, TOPBAR_H) prima di qualunque spostamento.
  StatusBar::Action barAction = StatusBar::onTouch(t.x, t.y, config);
  if (barAction == StatusBar::Action::OPEN_SETTINGS) { selectPanel(PANEL_SETTINGS); return; }
  if (barAction == StatusBar::Action::CYCLE_BRIGHTNESS) {   // v2.31: tasto "sole" della barra
    config.brightness = StatusBar::nextBrightness(config.brightness);
    M5.Display.setBrightness(config.brightness);
    configSave(config);
    return;
  }

  // v2.25: icona Home in cima alla barra laterale -> chiude il/i pannelli e torna alla Home.
  if (dashboard.hitTestHomeBtn(t.x, t.y, sidebarCount)) {
    if (activePanel[0] >= 0) panels[activePanel[0]]->onExit();
    if (activePanel[1] >= 0) panels[activePanel[1]]->onExit();
    activePanel[0] = activePanel[1] = -1;
    focusedSlot = 0;
    dashboard.setHome(true);
    updateHomeInfo();
    return;
  }

  int footerHit = dashboard.hitTestFooter(t.x, t.y);
  if (footerHit == 0) { // Rotazione: Auto -> Orizzontale -> Verticale -> Auto
    config.rotationMode = (config.rotationMode + 1) % 3;
    configSave(config);
    return; // l'applicazione vera (IMU/resize canvas) avviene in loop()
  }
  if (footerHit == 1) { // Doppio pannello on/off
    dashboard.setSplitMode(!dashboard.splitMode());
    config.splitPanelOn = dashboard.splitMode(); configSave(config);   // v2.04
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

  if (activePanel[0] < 0 && activePanel[1] < 0) {   // v2.24: home a riquadri toccabili
    int ti = dashboard.hitTestHome(t.x, t.y);
    if (ti >= 0) {
      int tg = dashboard.tileTarget(ti);
      if (tg >= 0) selectPanel(tg);
    }
    return;
  }
  if (t.y < Theme::TOPBAR_H) return; // sotto la barra di stato, non sopra (v0.83, già gestita sopra)

  int localX = t.x - dashboard.width();   // v2.00: prima Theme::SIDEBAR_W fisso, ora dinamico (sidebar comprimibile)
  int localY = t.y - Theme::TOPBAR_H;   // v0.83: i pannelli iniziano sotto la barra di stato
  // v2.29: pannello scorrevole - tocco sulla barra a destra = scorre di 2/3 di pagina
  // (meta' alta su, meta' bassa giu'); altrove la y si sposta dello scorrimento attuale.
  auto scrolled = [&](int rs, int lx, int &ly) -> bool {
    SlotScroll &ss = g_scroll[rs];
    if (ss.maxScroll <= 0) return false;
    if (lx >= ss.w - SCROLLBAR_W) {
      int step = ss.h * 2 / 3;
      scrollSlotBy(rs, (ly < ss.h / 2) ? -step : step);
      return true;
    }
    ly += ss.scroll;
    return false;
  };
  if (dashboard.splitMode() && activePanel[0] >= 0 && activePanel[1] >= 0) {
    int halfW = (sw - dashboard.width()) / 2;
    if (localX < halfW) {
      focusedSlot = 0;
      if (scrolled(0, localX, localY)) return;
      panels[activePanel[0]]->onTouch(localX, localY);
    } else {
      focusedSlot = 1;
      if (scrolled(1, localX - halfW, localY)) return;
      panels[activePanel[1]]->onTouch(localX - halfW, localY);
    }
  } else if (activePanel[0] >= 0) {
    focusedSlot = 0;
    if (scrolled(0, localX, localY)) return;
    panels[activePanel[0]]->onTouch(localX, localY);
  } else if (activePanel[1] >= 0) {
    focusedSlot = 1;
    if (scrolled(0, localX, localY)) return;   // a pannello singolo si disegna sempre nello slot 0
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
  // v2.1x: display spento -> un tasto qualsiasi (frecce, Invio, lettere...)
  // serve SOLO a riaccendere, gli eventi in coda vengono scartati senza
  // raggiungere onKey() del pannello attivo (stessa logica del tocco sopra -
  // niente inserito "alla cieca" in un campo mentre lo schermo era spento).
  if (g_displayAsleep) {
    if (TextInput::hasEvent()) {
      while (TextInput::hasEvent()) TextInput::nextEvent();   // svuota la coda: serviva solo a svegliare
      wakeDisplay();
    }
    return;
  }
  while (TextInput::hasEvent()) {
    g_lastActivityMs = millis();
    KeyEvent ev = TextInput::nextEvent();
    int target = activePanel[focusedSlot];
    // v2.28: campo di testo in editing (o tasto voluto dal pannello, es. sintonia
    // nello Spettro) -> al pannello come sempre; altrimenti navigazione col focus.
    if (target >= 0 && (TextInput::editing() || ev.action == KeyAction::Char ||
                        ev.action == KeyAction::Backspace || panels[target]->wantsKey(ev))) {
      panels[target]->onKey(ev);
      continue;
    }
    keyNavHandle(ev);
  }
}

// ---------------------------------------------------------------------------
// v1.90: orologio. Fino alla v1.80 configTime() (NTP) veniva chiamato SOLO
// in setup() e solo se il WiFi si collegava gia' all'avvio: se il Tab5
// partiva senza rete e la trovava dopo (riconnessione in background di
// WifiMgr), l'ora non veniva MAI sincronizzata - con effetto su Log
// (QSO_DATE/TIME_ON vuoti), Satelliti/Radar (nessun passaggio) e barra di
// stato. Ora NTP si avvia la prima volta che il WiFi risulta collegato,
// in qualunque momento. Inoltre, ad ogni sincronizzazione NTP riuscita,
// l'ora UTC viene scritta nell'RTC del Tab5 (RX8130, gestito da
// M5Unified): M5.begin() la rilegge da solo all'avvio successivo
// (setSystemTimeFromRtc), quindi in portatile/POTA senza rete l'orologio
// e' gia' giusto da subito. *** DA VERIFICARE ***: che M5.Rtc risulti
// abilitato sul Tab5 vero (se no, isEnabled() e' falso e si salta).
static volatile bool g_ntpSynced = false;
static void onNtpSync(struct timeval *) { g_ntpSynced = true; }

static void clockTick() {
  static bool ntpStarted = false;
  if (!ntpStarted && WifiMgr::isConnected()) {
    sntp_set_time_sync_notification_cb(onNtpSync);
    configTime(0, 0, "pool.ntp.org", "time.google.com"); // UTC puro: il fuso locale lo applica solo la barra di stato
    ntpStarted = true;
  }
  if (g_ntpSynced) {
    g_ntpSynced = false;
    time_t now = time(nullptr);
    if (now > StatusBar::NTP_SANE_EPOCH && M5.Rtc.isEnabled()) {
      struct tm t;
      gmtime_r(&now, &t);
      M5.Rtc.setDateTime(&t);
    }
  }
}

// v2.24: Home a 5 riquadri toccabili (richiesta dell'utente, 04/12/2026): Attivazione di
// oggi, Radio, Ora e sole, Spot, Prossimo satellite. Aggiornata una volta al secondo, solo
// quando la home e' visibile. Tutti i dati sono gia' in memoria (nessun accesso a rete).
static String homeBandOf(double khz) {   // stesse stringhe di ClusterPanel::bandFromFreq (spot.band)
  if (khz >= 1810 && khz <= 2000) return "160m";
  if (khz >= 3500 && khz <= 4000) return "80m";
  if (khz >= 5300 && khz <= 5410) return "60m";
  if (khz >= 7000 && khz <= 7300) return "40m";
  if (khz >= 10100 && khz <= 10150) return "30m";
  if (khz >= 14000 && khz <= 14350) return "20m";
  if (khz >= 18068 && khz <= 18168) return "17m";
  if (khz >= 21000 && khz <= 21450) return "15m";
  if (khz >= 24890 && khz <= 24990) return "12m";
  if (khz >= 28000 && khz <= 29700) return "10m";
  if (khz >= 50000 && khz <= 54000) return "6m";
  if (khz >= 144000 && khz <= 148000) return "2m";
  if (khz >= 430000 && khz <= 440000) return "70cm";
  return "";
}
static String homeFreqTxt(double hz) {
  uint32_t h = (uint32_t) (hz + 0.5);
  char b[24];
  snprintf(b, sizeof(b), "%lu.%03lu.%03lu", (unsigned long) (h / 1000000), (unsigned long) (h / 1000 % 1000), (unsigned long) (h % 1000));
  return String(b);
}

static void updateHomeInfo() {
  // v2.25: Home "tipo app" - 8 riquadri uguali, uno per funzione, nello stesso ordine e con gli
  // stessi colori della barra laterale. Stessi dati (gia' in memoria) della v2.24, ridistribuiti.
  HomeTile t[8];
  time_t nowT = time(nullptr);
  bool clockOk = nowT > StatusBar::NTP_SANE_EPOCH;
  struct tm u; gmtime_r(&nowT, &u);
  for (int i = 0; i < sidebarCount && i < 7; i++) {
    t[i].title = sidebarItems[i].text();
    t[i].icon = sidebarItems[i].icon;
    t[i].color = sidebarItems[i].color;
    t[i].target = sidebarItems[i].panelIndex;
  }

  // ---- 1) Logbook (attivazione di oggi)
  {
    HomeTile &k = t[0];
    int total = 0, lastHour = 0, nCalls = 0;
    String first, last, calls[3];
    logPanel.homeSummary(total, first, last, lastHour, calls, nCalls, 3);
    int actN = logPanel.activationCount();   // v2.31: QSO validi dell'attivazione, non tutti quelli di oggi
    bool act = actN >= 0;
    if (act) {
      k.big = String(actN) + " / 10 QSO";
      k.bar = actN / 10.0f;
      k.barCol = actN >= 10 ? Theme::COL_OK : Theme::COL_WARN;
      k.bigCol = actN >= 10 ? Theme::COL_OK : Theme::COL_TEXT;
      k.add(config.myPota + (actN >= 10 ? String(T("  valida!", "  valid!")) : String("")), actN >= 10 ? Theme::COL_OK : Theme::COL_ACCENT2);
    } else {
      k.big = String(total) + T(" QSO oggi", " QSOs today");
    }
    if (total > 0) {
      k.add(String(T("Ultima ora: ", "Last hour: ")) + lastHour, Theme::COL_TEXT);
      String c;
      for (int i = 0; i < nCalls; i++) { if (i) c += "  "; c += calls[i]; }
      k.add(c, Theme::COL_ACCENT);
    } else {
      k.add(T("Nessun QSO ancora", "No QSOs yet"));
    }
  }

  // ---- 4) Waterfall / radio (calcolato prima: la banda serve agli spot)
  RadioLink *rl = activeRadioLink();
  bool radioOn = rl && rl->isConnected();
  double radioHz = radioOn ? rl->frequencyHz() : 0;
  {
    HomeTile &k = t[3];
    if (radioOn) {
      k.target = (config.radioType == 0) ? PANEL_SPECTRUM705 : PANEL_SPECTRUM_QMX;
      k.big = radioHz > 0 ? homeFreqTxt(radioHz) : String("---.---.---");
      k.bigCol = Theme::COL_ACCENT;
      String band = homeBandOf(radioHz / 1000.0);
      String m = rl->modeName();
      k.add((m.length() ? m : String("?")) + (band.length() ? String(String("  ") + band) : String("")), Theme::COL_TEXT);
      if (config.radioType == 0) {
        int sm = radioLink.sMeterRaw();
        if (sm >= 0) k.add(String("S-meter ") + (sm <= 120 ? String("S") + (sm * 9 / 120) : String("S9+") + ((sm - 120) * 60 / 121)), Theme::COL_OK);
      }
      k.add(String(config.radioType == 0 ? "IC-705" : (config.radioType == 1 ? "QMX" : "RedCorner")) + "  " + rl->transportName());
    } else {
      k.add(T("Radio non collegata", "Radio not connected"), Theme::COL_WARN);
    }
  }

  // ---- 2) Cluster / POTA (spot sulla banda della radio, se collegata)
  {
    HomeTile &k = t[1];
    String band = homeBandOf(radioHz / 1000.0);
    const auto &sp = clusterPanel.spots();
    int cnt = 0;
    String ln[4]; uint32_t lc[4]; int nl = 0;
    for (size_t i = 0; i < sp.size(); i++) {
      const ClusterSpot &c = sp[i];
      if (!spotViewVisible(c)) continue;
      if (band.length() && c.band != band) continue;
      cnt++;
      if (nl < 4) {
        ln[nl] = c.call + "  " + String(c.freqKHz, 1) + (c.isPota ? " POTA" : (c.isSota ? " SOTA" : ""));
        lc[nl++] = c.isPota ? Theme::COL_OK : (c.isSota ? Theme::COL_WARN : Theme::COL_TEXT);
      }
    }
    if (sp.empty()) k.add(T("Cluster non collegato", "Cluster not connected"));
    else {
      k.big = String(cnt) + " spot" + (band.length() ? String(String(T(" su ", " on ")) + band) : String(""));
      k.bigCol = Theme::COL_TEXT;
      for (int i = 0; i < nl; i++) k.add(ln[i], lc[i]);
    }
  }

  // ---- 3) CW
  {
    HomeTile &k = t[2];
    k.add(T("Trainer, CW Assist", "Trainer, CW Assist"), Theme::COL_TEXT);
    k.add(T("Decoder e TX dal Tab", "Decoder and TX from the Tab"));
  }

  // ---- 5) Satelliti
  {
    HomeTile &k = t[4];
    if (!satcore::clockSet()) {
      k.add(T("Orologio non sincronizzato", "Clock not synchronized"), Theme::COL_WARN);
    } else if (satcore::predRunning()) {
      k.add(String(T("Calcolo passaggi... ", "Computing passes... ")) + satcore::predProgress() + "%");
    } else {
      static int idx[satcore::MAX_PASSES];
      int n = satcore::passBuildView(idx, false);
      uint32_t now = satcore::nowEpoch();
      for (int i = 0; i < n && k.n < 4; i++) {
        const satcore::Pass &p = satcore::passes()[idx[i]];
        const satcore::Sat &sa = satcore::sats()[p.sat];
        long toAos = (long) p.aos - (long) now;
        String when;
        if (toAos <= 0) when = T("IN CORSO", "NOW");
        else if (toAos >= 3600) when = String(T("tra ", "in ")) + (toAos / 3600) + "h" + ((toAos % 3600) / 60) + "m";
        else when = String(T("tra ", "in ")) + (toAos / 60) + "m";
        if (k.n == 0 && k.big.length() == 0) {
          k.big = String(sa.name) + "  " + when;
          k.bigCol = toAos <= 0 ? Theme::COL_OK : Theme::COL_WARN;
          k.add(String(T("Elevazione max ", "Max elevation ")) + String((int) (p.maxEl + 0.5f)), Theme::COL_TEXT);
        } else {
          k.add(String(sa.name) + "  " + when + "  el " + String((int) (p.maxEl + 0.5f)));
        }
      }
      if (k.big.length() == 0 && k.n == 0)
        k.add(satcore::qthOk() ? T("Nessun passaggio", "No passes") : T("Locatore non impostato", "Locator not set"));
    }
  }

  // ---- 6) Loop
  {
    HomeTile &k = t[5];
    if (loophttp::isLinked()) {
      k.big = String(T("Pos ", "Pos ")) + loophttp::remotePos();
      k.bigCol = Theme::COL_OK;
      k.add(loophttp::remoteMoving() ? T("In movimento", "Moving") : T("Collegata", "Connected"), Theme::COL_TEXT);
    } else if (loophttp::isConnecting()) {
      k.add(T("Collegamento...", "Connecting..."), Theme::COL_WARN);
    } else {
      k.add(T("Non collegata", "Not connected"));
    }
  }

  // ---- 7) Rotore
  {
    HomeTile &k = t[6];
    if (rotorhttp::isLinked()) {
      k.big = String("Az ") + (rotorhttp::remoteAz() / 10) + "  El " + (rotorhttp::remoteEl() / 10);
      k.bigCol = Theme::COL_OK;
      k.add(rotorhttp::passActive() ? T("Passaggio in corso", "Pass in progress")
                                    : (rotorhttp::remoteParked() ? T("Parcheggiato", "Parked") : T("Collegato", "Connected")),
            Theme::COL_TEXT);
    } else if (rotorhttp::isConnecting()) {
      k.add(T("Collegamento...", "Connecting..."), Theme::COL_WARN);
    } else {
      k.add(T("Non collegato", "Not connected"));
    }
  }

  // ---- 8) Settaggi (+ batteria, alba/tramonto: erano nel riquadro "Ora e sole" della v2.24)
  {
    HomeTile &k = t[7];
    k.title = T("Settaggi", "Settings");
    k.icon = Icons::SETTINGS;
    k.color = Icons::C_SETTINGS;
    k.target = PANEL_SETTINGS;
    k.add(T("Radio, rete, lingua", "Radio, network, language"), Theme::COL_TEXT);
    int lvl = M5.Power.getBatteryLevel();
    bool chg = (M5.Power.isCharging() == m5::Power_Class::is_charging);
    int left = batt::minutesLeft(lvl, chg);
    if (lvl >= 0) {
      String bt = String(T("Batteria ", "Battery ")) + lvl + "%";
      if (chg) bt += T(" (in carica)", " (charging)");
      else if (left >= 0) bt += String("  ~") + (left / 60) + "h" + (left % 60 < 10 ? "0" : "") + (left % 60);
      k.add(bt, lvl <= 20 && !chg ? Theme::COL_ERR : Theme::COL_TEXT_DIM);
    }
    double lat = 0, lon = 0, riseH = -1, setH = -1;
    bool locOk = satcore::locToLatLon(config.locator.c_str(), lat, lon);
    if (clockOk && locOk && sunTimes(u.tm_year + 1900, u.tm_mon + 1, u.tm_mday, lat, lon, riseH, setH)) {
      double off = config.utcOffsetMin / 60.0;
      k.add(String(T("Alba ", "Sunrise ")) + fmtHourMin(fmod(riseH + off + 24.0, 24.0)) + T("  Tram. ", "  Sunset ") +
                fmtHourMin(fmod(setH + off + 24.0, 24.0)),
            Theme::COL_WARN);
    }
  }

  dashboard.setHomeTiles(t, 8);
}

// v1.90: canvas dei pannelli tenuti in vita tra un frame e l'altro. Prima
// venivano creati e distrutti ad OGNI giro di loop() (ogni 20 ms): fino a
// ~1,5 MB di PSRAM allocati/liberati 50 volte al secondo, con rischio di
// frammentazione e lavoro inutile. createSprite() di M5GFX non rialloca se
// la dimensione non cambia (si limita ad azzerare), quindi basta non
// chiamare deleteSprite() ogni volta.
static M5Canvas g_panelCanvasA(&canvas);
static M5Canvas g_panelCanvasB(&canvas);

// v2.06: Satelliti e Radar ricalcolano posizione/orbita (satcore::lookAt(),
// liste di passaggi) per OGNI satellite dentro il loro stesso draw(), non
// solo nel tick() di sottofondo (quello resta a parte, mai toccato qui) -
// farlo a schermo intero 1280x720 fino a 50 volte al secondo (un giro di
// loop() senza throttling) e' il sospetto principale sia della lentezza
// generale segnalata dall'utente sia dei tocchi persi (un giro di loop()
// lungo lascia il touch GT911 non controllato per piu' tempo, vedi nota su
// predTick() in sat_core.h). Qui si ridisegnano "solo" a ritmo ridotto
// (kHeavyPanelIntervalMs), riusando il contenuto gia' disegnato del canvas
// persistente per i giri intermedi - ancora fluidi da vedere (i dati
// orbitali cambiano lentamente all'occhio umano), ma liberano moltissimi
// giri di loop() per leggere subito il prossimo tocco. NON applicato (per
// ora) ai due pannelli Spettro: non e' chiaro da qui se il loro draw()
// guida anche il pompaggio dei campioni/FFT, oltre al disegno - throttlarlo
// alla cieca rischierebbe di rallentare anche l'acquisizione, non solo la
// grafica. Il cambio di pannello forza sempre un ridisegno immediato
// (lastPanelIdx), cosi' non si vede mai il contenuto del pannello
// precedente per un giro.
static bool isHeavyPanel(int idx) {
  return idx == PANEL_SAT || idx == PANEL_RADAR;
}
static constexpr unsigned long kHeavyPanelIntervalMs = 120;   // ~8 ridisegni/secondo

static void drawPanelInto(M5Canvas &pc, int panelIdx, int w, int h, int x, int y,
                           int &lastPanelIdx, unsigned long &lastDrawMs, int navSlot = 0) {
  // v2.27 fix crash (segnalato dall'utente): in doppio pannello, un tocco letto da
  // pollInputAgain() TRA il disegno del pannello A e del B puo' chiudere un pannello
  // (selectPanel() -> activePanel[1] = -1). Prima si chiamava panels[-1]->draw() -> reboot.
  if (panelIdx < 0 || panelIdx >= (int) (sizeof(panels) / sizeof(panels[0]))) return;
  // v2.29: pannello piu' alto dello spazio -> canvas alto quanto il contenuto (largo w meno la
  // barra di scorrimento) e si mostra solo la finestra [scroll, scroll+h).
  SlotScroll &ss = g_scroll[navSlot];
  if (ss.panel != panelIdx) { ss.panel = panelIdx; ss.scroll = 0; }
  int pw = w, ch = h;
  if (panels[panelIdx]->contentHeight(w, h) > h) {
    pw = w - SCROLLBAR_W;
    ch = panels[panelIdx]->contentHeight(pw, h);
    if (ch < h) ch = h;
  }
  ss.maxScroll = ch - h; ss.x = x; ss.y = y; ss.w = w; ss.h = h;
  if (ss.scroll > ss.maxScroll) ss.scroll = ss.maxScroll;
  if (ss.scroll < 0) ss.scroll = 0;
  bool needResize = (pc.width() != pw || pc.height() != ch || !pc.getBuffer());
  if (needResize) {
    pc.createSprite(pw, ch);
    Theme::applyFont(pc);
  }
  bool panelChanged = (panelIdx != lastPanelIdx);
  bool throttle = isHeavyPanel(panelIdx) && !needResize && !panelChanged &&
                  (millis() - lastDrawMs < kHeavyPanelIntervalMs);
  KeyNav::beginPanel(navSlot, panelIdx, x, y - ss.scroll, pw, ch);   // v2.28: raccoglie i bottoni disegnati da draw()
  if (!throttle) {
    panels[panelIdx]->draw(pc);
    lastDrawMs = millis();
    lastPanelIdx = panelIdx;
  }
  KeyNav::endPanel(!throttle);
  if (ss.maxScroll <= 0) { pc.pushSprite(x, y); return; }
  canvas.setClipRect(x, y, w, h);
  pc.pushSprite(x, y - ss.scroll);
  // barra di scorrimento: binario, cursore proporzionale, frecce su/giu' (tocco: meta' alta/bassa)
  int bx = x + w - SCROLLBAR_W;
  canvas.fillRect(bx, y, SCROLLBAR_W, h, Theme::COL_SIDEBAR_BG);
  int th = h * h / ch; if (th > h - 70) th = h - 70; if (th < 40) th = 40;
  int ty = y + 30 + (int) ((long) (h - 60 - th) * ss.scroll / ss.maxScroll);
  canvas.fillRoundRect(bx + 6, ty, SCROLLBAR_W - 12, th, 6, Theme::COL_ACCENT_DIM);
  int cx = bx + SCROLLBAR_W / 2;
  canvas.fillTriangle(cx, y + 8, cx - 8, y + 22, cx + 8, y + 22, ss.scroll > 0 ? Theme::COL_ACCENT : Theme::COL_BORDER);
  canvas.fillTriangle(cx, y + h - 8, cx - 8, y + h - 22, cx + 8, y + h - 22, ss.scroll < ss.maxScroll ? Theme::COL_ACCENT : Theme::COL_BORDER);
  canvas.clearClipRect();
}

static int g_lastPanelIdxA = -1;
static unsigned long g_lastDrawMsA = 0;
static int g_lastPanelIdxB = -1;
static unsigned long g_lastDrawMsB = 0;

// 03/12/2026: segnalato dall'utente che l'avvio sembra molto lungo - finora
// lo schermo restava come l'aveva lasciato M5.begin() (nero/indefinito) per
// tutta la durata di SD.begin()+configLoad()+WifiMgr::connectBestKnown()
// (quest'ultima bloccante, puo' da sola richiedere diversi secondi) prima
// del primissimo pushSprite() in loop(). Questa schermata va scritta
// DIRETTAMENTE su M5.Display (lo sprite "canvas" non esiste ancora: viene
// creato solo dopo, da applyRotation() in setup()) cosi' compare subito
// dopo l'accensione hardware, e resta visibile fino a quando loop() non fa
// il primo canvas.pushSprite(0,0), che la sovrascrive da solo - nessun
// flag o "nascondi splash" esplicito necessario.
// 04/12/2026: lo splash compariva in verticale (rotazione nativa del pannello) mentre
// l'uso normale e' orizzontale. Ora usa la stessa rotazione che applichera' il resto
// dell'app (computeRotation(): IMU in Automatica; la modalita' bloccata salvata su SD non
// e' ancora letta a questo punto, quindi parte dall'orizzontale "dritta" = 2).
//
// IMMAGINE AL POSTO DELLA SCRITTA (predisposto): se nella cartella dello sketch esiste
// "splash_image.h" con
//     static const uint8_t kSplashPng[] = { ...byte del PNG... };
//     static const uint32_t kSplashPngLen = sizeof(kSplashPng);
// viene disegnata (centrata, ridotta se piu' grande dello schermo) al posto del testo.
// Senza il file, resta la scritta. Il file si genera con un PNG qualunque (es. xxd -i).
#if defined(__has_include)
#if __has_include("splash_image.h")
#include "splash_image.h"
#define OLR_HAS_SPLASH_IMAGE 1
#endif
#endif
// v2.26 (richiesta utente): schermata d'avvio grafica nello stile della Home a icone - titolo,
// le 8 icone delle funzioni con i loro colori (si "accendono" una alla volta man mano che i
// moduli partono), un pezzo di waterfall con la traccia dello spettro in basso e una barra con la
// fase reale dell'avvio. Solo primitive grafiche (nessuna bitmap). Il primo disegno va diretto
// su M5.Display (lo sprite canvas non esiste ancora), i successivi nel canvas + pushSprite, per
// non sfarfallare. Nessuna pausa aggiunta: resta a video solo il tempo dell'avvio vero.
#define OLR_FW_VERSION "v2.40"
static void drawSplashInto(lgfx::LGFXBase &g, int lit, int stepNum, int stepTot, const char *label) {
  int sw = g.width(), sh = g.height();
  bool portrait = sh > sw;
  g.fillScreen(Theme::COL_BG);
  // --- waterfall in basso (bande fisse, niente rumore casuale: identico ad ogni avvio)
  int wfH = sh * 22 / 100, wfY = sh - wfH;
  g.fillRect(0, wfY, sw, wfH, 0x0B1A2E);
  for (int r = 0; r < wfH; r += 6) {
    uint32_t c = ((r / 6) % 3 == 0) ? 0x123A63 : ((r / 6) % 3 == 1 ? 0x0F2E52 : 0x0D2845);
    g.fillRect(0, wfY + r, sw, 3, c);
  }
  // segnali: stesse x dei picchi della traccia qui sotto (v2.27: prima non coincidevano)
  struct Sig { uint8_t xPct; uint8_t wPx; uint32_t col; uint32_t core; };
  static const Sig sig[] = {{22, 10, 0x1E4A66, 0}, {44, 44, 0x2D6FD6, 0xFFB020}, {69, 14, 0x1E4A66, 0}, {77, 8, 0x6A3C14, 0}};
  for (const Sig &q : sig) {
    int sx = sw * q.xPct / 100;
    g.fillRect(sx - q.wPx / 2, wfY, q.wPx, wfH, q.col);
    if (q.core) g.fillRect(sx - 4, wfY, 8, wfH, q.core);
  }
  // --- traccia dello spettro appena sopra (picchi a 22, 44, 69, 77 %)
  static const int8_t px[] = {0, 9, 15, 20, 22, 24, 34, 41, 43, 44, 45, 47, 56, 65, 67, 69, 71, 75, 77, 79, 88, 100};
  static const int8_t py[] = {2, 4, 3, 5, 18, 4, 6, 2, 30, 68, 30, 4, 7, 3, 5, 22, 5, 4, 13, 4, 6, 3};
  for (int i = 0; i + 1 < (int) sizeof(px); i++) {
    int x0 = sw * px[i] / 100, x1 = sw * px[i + 1] / 100;
    int y0 = wfY - 2 - py[i] * wfH / 140, y1 = wfY - 2 - py[i + 1] * wfH / 140;
    Icons::tline(g, x0, y0, x1, y1, 3, Theme::COL_ACCENT);
  }
  // --- titolo
  int ty = portrait ? sh * 18 / 100 : sh * 12 / 100;
  g.setFont(&fonts::FreeMonoBold24pt7b);
  g.setTextSize(portrait ? 1.0f : 1.3f);
  int w1 = g.textWidth("OLR Suite "), w2 = g.textWidth("Tab5");
  int tx = (sw - w1 - w2) / 2;
  g.setTextColor(Theme::COL_TEXT);
  g.drawString("OLR Suite ", tx, ty);
  g.setTextColor(Theme::COL_ACCENT2);
  g.drawString("Tab5", tx + w1, ty);
  int y = ty + g.fontHeight() + 14;
  Theme::applyFont(g);
  g.setTextSize(Theme::TXT_BODY);
  g.setTextColor(Theme::COL_TEXT_DIM);
  String sub = config.callsign.length() ? String(config.callsign + "  -  ") : String("");
  sub += "QRP  -  POTA  -  Sat  -  CW";
  g.drawString(sub, (sw - g.textWidth(sub)) / 2, y);
  y += g.fontHeight() + (portrait ? 60 : 36);
  // --- le 8 icone (stesso ordine e colori della Home); spente = grigie
  static const uint8_t ic[8] = {Icons::LOG, Icons::CLUSTER, Icons::CW, Icons::WATERFALL, Icons::SAT, Icons::LOOP, Icons::ROTOR, Icons::SETTINGS};
  static const uint32_t col[8] = {Icons::C_LOG, Icons::C_CLUSTER, Icons::C_CW, Icons::C_WF, Icons::C_SAT, Icons::C_LOOP, Icons::C_ROTOR, Icons::C_SETTINGS};
  int perRow = portrait ? 4 : 8;
  int isz = portrait ? 120 : 96, gap = portrait ? 30 : 28;
  for (int i = 0; i < 8; i++) {
    int r = i / perRow, c = i % perRow;
    int x = (sw - (perRow * isz + (perRow - 1) * gap)) / 2 + c * (isz + gap);
    Icons::badge(g, ic[i], x, y + r * (isz + gap), isz, i < lit ? col[i] : 0x2A3038);
  }
  y += (portrait ? 2 : 1) * (isz + gap) + 4;
  g.setTextSize(Theme::TXT_SMALL);
  const char *rad = "IC-705  -  QMX  -  Loop  -  Rotore az/el";
  g.drawString(rad, (sw - g.textWidth(rad)) / 2, y);
  // --- barra di avanzamento + fase + versione
  int bw = portrait ? sw * 70 / 100 : sw * 44 / 100, bx = (sw - bw) / 2;
  int by = wfY - (portrait ? 230 : 150);
  if (by < y + 50) by = y + 50;
  g.fillRoundRect(bx, by, bw, 14, 7, Theme::COL_PANEL2);
  int fw = stepTot > 0 ? bw * stepNum / stepTot : 0;
  if (fw > 0) g.fillRoundRect(bx, by, fw, 14, 7, Theme::COL_ACCENT2);
  g.setTextSize(Theme::TXT_BODY);
  g.setTextColor(Theme::COL_TEXT);
  g.drawString(label, bx, by + 26);
  g.setTextColor(Theme::COL_TEXT_DIM);
  g.drawString(OLR_FW_VERSION, bx + bw - g.textWidth(OLR_FW_VERSION), by + 26);
}

void drawBootSplash() {
  M5.Display.setRotation((computeRotation(0) + 3) % 4);   // 04/12 (2a prova): con 2 usciva capovolto di 180
  M5.Display.fillScreen(Theme::COL_BG);
#ifdef OLR_HAS_SPLASH_IMAGE
  {
    int sw = M5.Display.width(), sh = M5.Display.height();
    M5.Display.drawPng(kSplashPng, kSplashPngLen, sw / 2, sh / 2, sw, sh, 0, 0, 1.0f, 0.0f, lgfx::middle_center);
    return;
  }
#endif
  drawSplashInto(M5.Display, 0, 0, 6, "Avvio / Starting...");   // v2.20: neutro, la lingua non e' ancora letta
}

// v2.26: passo successivo dell'avvio (dopo applyRotation(), quindi nel canvas + pushSprite).
static void bootStep(int stepNum, const char *label) {
#ifdef OLR_HAS_SPLASH_IMAGE
  return;   // con l'immagine personalizzata resta quella
#endif
  static const int litBy[7] = {0, 2, 3, 5, 6, 7, 8};
  drawSplashInto(canvas, litBy[stepNum > 6 ? 6 : stepNum], stepNum, 6, label);
  canvas.pushSprite(0, 0);
}

// v2.20: scelta della lingua al PRIMO avvio (nessun file di configurazione sulla SD) -
// richiesta dell'utente: "alla prima installazione la prima cosa da scegliere e' la
// lingua". Schermata a due bottoni grandi, bloccante (siamo in setup(), il task del touch
// non e' ancora partito: si legge M5.Touch direttamente). Se la SD manca il file non si
// puo' salvare, quindi la domanda si ripete al prossimo avvio (voluto: si capisce subito
// che manca qualcosa). Con un file gia' presente ma senza chiave LANG si resta in
// italiano senza chiedere nulla (vedi config.lang).
static uint8_t askLanguageFirstBoot() {
  int sw = M5.Display.width(), sh = M5.Display.height();
  M5.Display.fillScreen(Theme::COL_BG);
  M5.Display.setTextColor(Theme::COL_ACCENT2, Theme::COL_BG);
  M5.Display.setFont(&fonts::FreeMonoBold18pt7b);
  M5.Display.drawCenterString("OLR Suite Tab5", sw / 2, sh / 6);
  M5.Display.setFont(&fonts::FreeMonoBold12pt7b);
  M5.Display.setTextColor(Theme::COL_TEXT, Theme::COL_BG);
  M5.Display.drawCenterString("Scegli la lingua / Choose your language", sw / 2, sh / 6 + 60);

  int bw = sw * 36 / 100, bh = sh * 30 / 100;
  int by = sh / 2 - bh / 2 + 40;
  int bx1 = sw / 2 - bw - sw / 30, bx2 = sw / 2 + sw / 30;
  const char *lbl[2] = {"Italiano", "English"};
  int bx[2] = {bx1, bx2};
  for (int i = 0; i < 2; i++) {
    M5.Display.fillRoundRect(bx[i], by, bw, bh, 18, Theme::COL_ACCENT_DIM);
    M5.Display.drawRoundRect(bx[i], by, bw, bh, 18, Theme::COL_ACCENT);
    M5.Display.setTextColor(Theme::COL_TEXT, Theme::COL_ACCENT_DIM);
    M5.Display.setFont(&fonts::FreeMonoBold18pt7b);
    M5.Display.drawCenterString(lbl[i], bx[i] + bw / 2, by + bh / 2 - 16);
  }
  Theme::applyFont(M5.Display);
  M5.Display.setTextColor(Theme::COL_TEXT_DIM, Theme::COL_BG);
  M5.Display.drawCenterString("Si puo' cambiare in Settaggi / Can be changed in Settings", sw / 2, sh - 50);

  for (;;) {
    M5.update();
    auto t = M5.Touch.getDetail();
    if (t.wasPressed()) {
      for (int i = 0; i < 2; i++)
        if (t.x >= bx[i] && t.x < bx[i] + bw && t.y >= by && t.y < by + bh) {
          M5.Display.fillRoundRect(bx[i], by, bw, bh, 18, Theme::COL_OK);   // conferma visiva del tocco
          delay(150);
          return (uint8_t) i;   // 0 = IT, 1 = EN
        }
    }
    delay(10);
  }
}

void setup() {
  auto cfgM5 = M5.config();
  M5.begin(cfgM5);
  drawBootSplash();   // 03/12/2026: vedi commento sopra - prima cosa visibile dopo l'accensione

  // v2.06: stampa di test FORZATA e ripetuta, per capire se il problema del
  // monitor seriale vuoto (segnalato dall'utente, 01/12/2026) e' nel
  // firmware (Serial non inizializzato da M5.begin() su questa combinazione
  // M5Unified/ESP32-P4) o nell'ambiente (IDE/driver/monitor sbagliato) - fin
  // qui ci si affidava solo a M5.begin() per avviare Serial, come sulle
  // altre schede M5; qui lo facciamo esplicitamente e ripetiamo il
  // messaggio piu' volte appena dopo il boot, cosi' c'e' qualcosa da
  // vedere anche aprendo il monitor con qualche secondo di ritardo (non
  // serve aspettare i 3s del normale "[perf]" in loop()).
  // 03/12/2026: il problema della seriale vuota e' risolto da tempo (Serial
  // funziona) - ridotto da 5 ripetizioni a 1 per non aggiungere 1.5s pieni
  // di delay() puro ad ogni avvio (segnalato dall'utente come "avvio molto
  // lungo"); la singola riga resta utile come conferma rapida che la
  // seriale e' viva.
  Serial.begin(115200);
  delay(300);
  Serial.println("OLR Suite Tab5: monitor seriale attivo");

  if (!SD.begin()) {
    // Niente SD: andiamo avanti comunque con config di default
  }
  bool cfgFound = configLoad(config);
  M5.Display.setBrightness(config.brightness);
  // v2.31: ora dall'RTC del Tab5 (RX8130) se l'orologio di sistema non e' ancora valido - utile
  // in portatile/POTA senza rete: Log, Satelliti e barra hanno l'ora giusta da subito. Si
  // accetta solo una data sensata (RTC mai impostato o batteria tampone scarica = anno strano).
  if (time(nullptr) < StatusBar::NTP_SANE_EPOCH && M5.Rtc.isEnabled()) {
    auto dt = M5.Rtc.getDateTime();
    if (dt.date.year >= 2024 && dt.date.year < 2100) {
      M5.Rtc.setSystemTimeFromRtc();
      Serial.printf("[rtc] ora di sistema dall'RTC: %04d-%02d-%02d %02d:%02d:%02d UTC\n",
                    dt.date.year, dt.date.month, dt.date.date, dt.time.hours, dt.time.minutes, dt.time.seconds);
    } else {
      Serial.printf("[rtc] RTC presente ma data non valida (anno %d): si aspetta l'NTP\n", dt.date.year);
    }
  } else if (!M5.Rtc.isEnabled()) {
    Serial.println("[rtc] RTC non abilitato da M5Unified su questa board");
  }
  g_lastActivityMs = millis();   // v2.1x: il conteggio per lo spegnimento display parte da qui, non da zero
  applyRotation(computeRotation(0)); // v2.26: subito nel verso giusto (config gia' letto), cosi' la schermata d'avvio non si gira a meta'
  // v2.20: lingua - al primo avvio (nessun file di config) la si chiede e si salva
  // subito il file; altrimenti vale quella salvata (default italiano).
  if (!cfgFound) {
    config.lang = askLanguageFirstBoot();
    configSave(config);
  }
  I18n::en() = (config.lang == 1);
  bootStep(1, T("Configurazione letta", "Configuration loaded"));   // v2.26
  radioLink.setCivAddr(config.radioCivAddr);
  setActiveRadioType(config.radioType);   // v0.90: IC-705 o QMX/RedCorner, da SD
  bootStep(2, T("Radio", "Radio"));   // v2.26

  // Pairing Loop/Rotore salvato su SD (novità v0.81): solo lo stato in memoria,
  // nessun accesso WiFi/ESP-NOW qui (lo fa espnow_loop_rotor_init(), chiamato
  // quando si apre uno dei pannelli Loop/Rotore/Satelliti - vedi quei file).
  if (config.loopPaired) { memcpy(loopnow::mac(), config.loopMac, 6); loopnow::paired() = true; }
  if (config.rotorPaired) { memcpy(rotornow::mac(), config.rotorMac, 6); rotornow::paired() = true; }
  rotornow::trimDeciDeg() = config.rotorTrimDeciDeg;
  rotornow::elTrimDeciDeg() = config.rotorElTrimDeciDeg;
  // v2.09: stessa calibrazione (trim meccanico) anche per il pannello Rotore via HTTP -
  // vedi http_loop_rotor.h, condivide le stesse chiavi SD di rotornow:: qui sopra.
  rotorhttp::trimDeciDeg() = config.rotorTrimDeciDeg;
  rotorhttp::elTrimDeciDeg() = config.rotorElTrimDeciDeg;

  // v2.04: stato del menu laterale (ridotto a icona / doppio pannello)
  // ritrovato da SD, su richiesta dell'utente di ritrovare ogni
  // impostazione al riavvio - gli altri pannelli caricano le proprie dal
  // loro primo onEnter() (vedi panel_cw.h/panel_cluster.h/panel_loop.h/
  // panel_sat.h/panel_radar.h), la dashboard invece va impostata qui perche'
  // e' sempre visibile, non "si apre" come un pannello.
  dashboard.setCollapsed(config.sidebarCollapsed);
  dashboard.setSplitMode(config.splitPanelOn);
  rotornow::azReverse() = config.rotorAzReverse;
  rotorhttp::azReverse() = config.rotorAzReverse;   // v2.09

  bootStep(3, T("Loop e rotore", "Loop and rotator"));   // v2.26
  bool kbdOk = Keyboard5.begin();
  (void) kbdOk; // se assente, TextInput mostra in automatico la tastiera touch

  // radioLink e' appena costruito (radioMode di default, non ancora
  // collegato): radioBusy e' comunque falso qui, non serve calcolarlo.
  bootStep(4, T("Collegamento WiFi...", "Connecting WiFi..."));   // v2.26: la fase piu' lunga
  WifiMgr::connectBestKnown(config, false);
  bootStep(5, T("Orologio", "Clock"));   // v2.26
  clockTick();   // v1.90: avvia NTP se il WiFi e' gia' su (altrimenti lo fara' loop() appena c'e')

  // v2.00-RTOS (esperimento): avvia il task dedicato alla lettura touch -
  // vedi il commento esteso sopra handleTouch()/inputPollTask() per il
  // perche'. Coda da 8 posti: un margine ampio (un tocco reale dura
  // decine di ms, 8 "tap" in coda vorrebbe dire 8 tocchi distinti non
  // ancora smaltiti da loop(), gia' di per se' un sintomo di blocco ben
  // oltre quello che questo esperimento puo' risolvere). Task sul core 0
  // (loop() Arduino resta sul core 1, comportamento di default): stack
  // piccolo (3072 word = 12KB), non disegna né alloca nulla di pesante,
  // solo M5.update() + un confronto + un xQueueSend.
  g_touchQueue = xQueueCreate(8, sizeof(TouchTapEvt));
  xTaskCreatePinnedToCore(inputPollTask, "touchPoll", 3072, nullptr, 2, &g_inputTaskHandle, 0);
  bootStep(6, T("Pronto", "Ready"));   // v2.26: tutte le icone accese, poi loop() disegna la Home
}

// 03/12/2026: tempi per fase del giro di loop() (diagnostica del "giro schermo
// max" ~1,2 s visto in CW Assist): stampati sul seriale insieme a [perf].
static uint32_t g_ph[9];
static inline void phMark(int i, uint32_t &t) { uint32_t n = millis(); g_ph[i] = n - t; t = n; }

void loop() {
  unsigned long loopStartMs = millis();   // v1.96: vedi delay() adattivo in fondo a loop()
  uint32_t phT = loopStartMs;
  memset(g_ph, 0, sizeof(g_ph));
  AudioRoute::poll();   // v2.39: con le cuffie inserite spegne l'amplificatore dell'altoparlante (ogni ~200 ms)

  // v2.00-RTOS (esperimento): M5.update() NON si chiama piu' qui - lo fa
  // in continuazione il task inputPollTask() (vedi sopra handleTouch()),
  // cosi' il touch (GT911) viene campionato a cadenza fissa anche durante
  // un giro di loop() lungo. M5.update() aggiorna anche M5.Power (batteria,
  // letta in status_bar.h) - resta aggiornata lo stesso, anzi piu' spesso
  // di prima, solo da un thread diverso (lettura di un intero, rischio
  // di "torn read" trascurabile). M5.Imu ha una sua chiamata update()
  // separata ed esplicita piu' sotto (computeRotation()), non tocca.
  //
  // v1.98: touch e tastiera letti SUBITO, prima di tutto il lavoro di
  // sottofondo qui sotto (CAT radio, WiFi, pairing/tick Loop-Rotore-
  // Satelliti, salvataggio config, rotazione) - su segnalazione
  // dell'utente che il touch e' lento/si blocca spesso, a confronto con
  // un altro firmware (OrcSDR) molto piu' reattivo. Nessuno di questi
  // compiti deve essere finito prima di leggere/rispondere al tocco (non
  // dipendono l'uno dall'altro), quindi spostarli dopo accorcia la
  // distanza tra "tocco" e "reazione" di quella quota di tempo, qualunque
  // essa sia - non confermato quanto risolva senza la diagnostica v1.96
  // su hardware vero (vedi anche nota su updateTleNow(), bloccante per
  // qualche secondo quando si preme "Aggiorna TLE" in Satelliti: non
  // ancora reso asincrono, possibile causa dei blocchi piu' vistosi).
  handleTouch();
  handleKeyboard();
  phMark(8, phT);   // tocco + tastiera fisica (Tab5 Keyboard, I2C)

  // v2.1x: se il display e' acceso e nessuno lo tocca/preme da troppo
  // tempo, lo spegne (vedi sleepDisplayIfIdle()/wakeDisplay() in cima al
  // file). Va fatta qui, DOPO handleTouch()/handleKeyboard() (altrimenti un
  // tocco/tasto arrivato in questo stesso giro aggiornerebbe
  // g_lastActivityMs troppo tardi) e PRIMA della fase di disegno piu' sotto,
  // che va saltata quando il display e' spento.
  sleepDisplayIfIdle();

  // v2.08: come il resto di questa nota in cima a loop() gia' spiega, il
  // vero limite non e' QUANTO costa disegnare un pannello, ma che il nostro
  // loop() Arduino e' un unico flusso: finche' un giro sta disegnando (o
  // facendo qualunque altro lavoro), il touch non viene riletto, punto - a
  // differenza di altri firmware Tab5 (OrcSDR, BeeSDR) che restano fluidi
  // al tocco pur avendo un panadapter altrettanto pesante da disegnare,
  // perche' girano su ESP-IDF con touch e rendering su task FreeRTOS
  // separati (confermato dall'utente, 01/12/2026, confrontando l'uso reale
  // di quei firmware). Replicare quello schema qui richiederebbe proteggere
  // con un mutex lo stato di OGNI pannello letto da draw() e scritto da
  // onTouch()/onKey() (editingField_, buf_, draft_... su circa 12 file) -
  // intervento piu' grande, rimandato in attesa di conferma esplicita
  // dell'utente, visto il rischio di introdurre corruzioni sottili
  // (soprattutto sulle String, non thread-safe) difficili da verificare
  // senza l'hardware davanti. Come passo intermedio, A RISCHIO ZERO (nessun
  // nuovo task, nessuna concorrenza: sono le STESSE funzioni di sopra,
  // richiamate piu' volte nello stesso giro) si rilegge il touch/tastiera
  // anche subito prima di ciascuna fase pesante del giro - vedi
  // pollInputAgain() piu' sotto, prima del ridisegno di ogni pannello e
  // prima di pushSprite(). Non risolve un singolo draw() internamente
  // lento (non si puo' interromperlo a meta' senza un vero secondo task),
  // ma recupera il tempo perso nelle fasi PRIMA di quel draw() (lavoro di
  // sottofondo qui sotto, composizione, ecc.), cosi' un tocco arrivato nel
  // frattempo non aspetta la fine dell'intero giro per essere visto.
  auto pollInputAgain = []() { handleTouch(); handleKeyboard(); };   // v2.00-RTOS: M5.update() ora e' sul task dedicato

  // Da v0.90 si aggiorna sempre radioLink (IC-705), anche quando QMX/
  // RedCorner e' il tipo attivo: CW Assist/Doppler restano legati solo
  // all'IC-705 (vedi commento sopra g_activeRadio) e potrebbero comunque
  // essere stati collegati in precedenza - update() e' comunque un
  // no-op/svuota-coda economico se icom705:: non e' stato avviato.
  radioLink.update(); // non bloccante: svuota la coda CI-V in arrivo (WiFi o USB)
  activeRadioLink()->update(); // per QmxLink (v1.16): rileva la connessione e fotografa la frequenza
  phMark(0, phT);   // input + radio

  // WiFi di casa: riconnessione automatica in background (novità v0.82),
  // non bloccante - vedi wifi_mgr.h per il perche' non e' la stessa
  // macchina a stati della Cardputer. poll() avanza un tentativo in
  // corso; ogni ~20s, se staccati, ne avvia uno nuovo (requestReconnect()
  // non fa nulla se il WiFi e' occupato altrove o gia' connesso).
  // v2.09: mentre il Tab5 e' agganciato alla rete AP di Loop o Rotore (pannelli manuali via
  // HTTP, vedi http_loop_rotor.h) il WiFi e' "occupato" esattamente come quando la radio usa
  // la propria rete - WifiMgr non deve provare a riportarlo sulla rete di casa nel frattempo
  // (altrimenti stacca Loop/Rotore da solo). isActive() resta vero sia durante l'aggancio sia
  // da collegati, finche' l'utente non preme "Disconnetti".
  bool radioUsesOwnWifi = activeRadioLink()->usesOwnWifiNetwork() ||
                           loophttp::isActive() || rotorhttp::isActive();
  // 03/12/2026 (riavvio Loop -> esci -> Waterfall -> tocco): appena Loop/
  // Rotore/radio rilasciavano il WiFi, al giro dopo WifiMgr partiva subito
  // con WiFi.mode()+scansione asincrona e poi WiFi.begin() verso casa, a
  // ridosso della disconnessione - sul Tab5 (WiFi nel C6 via ESP-Hosted/SDIO)
  // e' la stessa famiglia di crash gia' vista in v2.09/v2.10. Ora dopo ogni
  // rilascio si lascia il WiFi fermo per 4 s prima di riagganciare casa.
  static bool prevWifiBusy = false;
  static unsigned long wifiQuietUntil = 0;
  if (prevWifiBusy && !radioUsesOwnWifi) wifiQuietUntil = millis() + 4000;
  if (millis() - htrx_detail::releasedMs() < 4000 && htrx_detail::releasedMs() != 0)
    wifiQuietUntil = max(wifiQuietUntil, htrx_detail::releasedMs() + 4000);
  prevWifiBusy = radioUsesOwnWifi;
  bool wifiQuiet = (long) (wifiQuietUntil - millis()) > 0;
  WifiMgr::poll(config, radioUsesOwnWifi || wifiQuiet);
  static unsigned long lastWifiRetryMs = 0;
  if (!wifiQuiet && !WifiMgr::isConnected() && millis() - lastWifiRetryMs > 20000) {
    lastWifiRetryMs = millis();
    WifiMgr::requestReconnect(config, radioUsesOwnWifi);
  }

  // Pairing/heartbeat di Loop e Rotore (ESP-NOW, muto su Tab5 - solo per il tracciamento
  // automatico di panel_sat.h) vanno avanti comunque; i pannelli manuali Loop/Rotore avanzano
  // invece l'aggancio WiFi/polling HTTP in loopPanel.tick()/rotorPanel.tick() (vedi quei file).
  phMark(1, phT);   // WiFi di casa
  loopPanel.tick();
  rotorPanel.tick();
  // v2.12: budget di ricerca satelliti piu' alto (15ms) quando Satelliti/Radar
  // non sono la vista attiva - quei due pannelli sono gia' throttlati a parte
  // (isHeavyPanel()/kHeavyPanelIntervalMs qui sotto), quindi il rischio di
  // rallentare il touch che aveva motivato il budget ridotto (vedi predTick()
  // in sat_core.h) riguarda solo quando sono davvero a schermo.
  bool satOrRadarOpen = activePanel[0] == PANEL_SAT || activePanel[0] == PANEL_RADAR ||
                        activePanel[1] == PANEL_SAT || activePanel[1] == PANEL_RADAR;
  satPanel.tick(satOrRadarOpen ? 4 : 15);   // ricerca passaggi in background + inseguimento rotore durante un passaggio
  // v2.12 fix: pump() del Cluster (telnet + fetch POTA/SOTA) veniva chiamato
  // SOLO dentro ClusterPanel::draw(), quindi solo quando quel pannello era
  // davvero a schermo - segnalato dall'utente: il widget home "Ultimi spot
  // Cluster/POTA" restava vuoto all'avvio finche' non si visitava il
  // pannello Cluster e si tornava in Home. Ora avanza sempre in sottofondo,
  // come gli altri pannelli sopra - pump() si auto-limita gia' di suo
  // (un tentativo di connessione telnet ogni 10s al massimo, fetch API
  // POTA/SOTA ogni 10 minuti), quindi chiamarlo ad ogni giro di loop() e'
  // economico quanto le altre tick() qui sopra.
  clusterPanel.tick();
  phMark(2, phT);   // tick Loop/Rotore/Satelliti/Cluster
  logbackup::pump(config);   // v1.5x: avanza la coda di upload del backup log (non bloccante, max 1 tentativo/30s)

  // Persistenza pairing Loop/Rotore su SD (novità v0.81): cfgDirty() scatta su
  // pair/unpair (e sull'inversione azimut, vedi panel_sat.h) - controllato ogni
  // tanto, non ad ogni giro di loop(), per non scrivere sulla SD di continuo.
  static unsigned long lastCfgCheckMs = 0;
  if (millis() - lastCfgCheckMs > 1000) {
    lastCfgCheckMs = millis();
    if (loopnow::cfgDirty() || rotornow::cfgDirty() || rotorhttp::cfgDirty()) {
      config.loopPaired = loopnow::paired();
      memcpy(config.loopMac, loopnow::mac(), 6);
      config.rotorPaired = rotornow::paired();
      memcpy(config.rotorMac, rotornow::mac(), 6);
      // v2.09: il trim/inversione puo' essere cambiato dal vecchio pannello ESP-NOW (muto,
      // panel_sat.h) o dal nuovo pannello HTTP (panel_rotor.h) - si prende quello
      // effettivamente toccato e si riallinea l'altro, cosi' restano sempre d'accordo.
      if (rotorhttp::cfgDirty()) {
        config.rotorTrimDeciDeg = rotorhttp::trimDeciDeg();
        config.rotorElTrimDeciDeg = rotorhttp::elTrimDeciDeg();
        config.rotorAzReverse = rotorhttp::azReverse();
        rotornow::trimDeciDeg() = rotorhttp::trimDeciDeg();
        rotornow::elTrimDeciDeg() = rotorhttp::elTrimDeciDeg();
        rotornow::azReverse() = rotorhttp::azReverse();
      } else {
        config.rotorTrimDeciDeg = rotornow::trimDeciDeg();
        config.rotorElTrimDeciDeg = rotornow::elTrimDeciDeg();
        config.rotorAzReverse = rotornow::azReverse();
        rotorhttp::trimDeciDeg() = rotornow::trimDeciDeg();
        rotorhttp::elTrimDeciDeg() = rotornow::elTrimDeciDeg();
        rotorhttp::azReverse() = rotornow::azReverse();
      }
      configSave(config);
      loopnow::cfgDirty() = false;
      rotornow::cfgDirty() = false;
      rotorhttp::cfgDirty() = false;
    }
  }

  uint8_t desiredRotation = computeRotation(lastRotation);
  uint8_t toApply = stableRotation(desiredRotation, lastRotation);
  if (toApply != lastRotation) applyRotation(toApply);

  clockTick();   // v1.90: NTP anche se il WiFi arriva dopo l'avvio + salvataggio ora nell'RTC

  // v2.31: contatore attivazione per la barra in alto - una volta al secondo, solo calcolo sui
  // QSO in memoria (ensureLoaded() legge la SD solo al cambio di giorno UTC o al primo giro).
  {
    static unsigned long lastActMs = 0;
    if (millis() - lastActMs > 1000) {
      lastActMs = millis();
      logPanel.ensureLoaded();
      g_activationCount = logPanel.activationCount();
    }
  }

  // v1.98: handleTouch()/handleKeyboard() spostati in cima a loop(), vedi li'.

  if (activePanel[0] < 0 && activePanel[1] < 0) {   // v1.90: home visibile -> aggiorna i widget (1 volta/s)
    static unsigned long lastHomeMs = 0;
    if (millis() - lastHomeMs > 1000) { lastHomeMs = millis(); updateHomeInfo(); }
    // v2.24: S-meter del 705 per il riquadro Radio (2 letture/s, solo con la home visibile)
    static unsigned long lastSmMs = 0;
    if (config.radioType == 0 && radioLink.isConnected() && millis() - lastSmMs > 500) { lastSmMs = millis(); radioLink.requestSMeter(); }
  }

  // v2.1x: con il display spento si salta l'intera composizione/disegno del
  // fotogramma (dashboard, pannelli, barra di stato, pushSprite) - oltre al
  // consumo della retroilluminazione/pannello (gia' spenti da
  // sleepDisplayIfIdle()), ridisegnare 1280x720 e mandarlo via pushSprite()
  // ha un costo CPU reale che qui non serve a nulla, visto che non c'e'
  // nulla da vedere. Il resto del giro (radio CAT, WiFi, ESP-NOW, log,
  // rotazione/orologio sopra) continua comunque, invariato.
  if (!g_displayAsleep) {
    int sw = Theme::screenW();
    int sh = Theme::screenH();

    int selA = -1, selB = -1;
    // v2.25: gli spettri 705/QMX si accendono sull'icona Waterfall, il Radar su Satelliti
    auto navOf = [](int p) { return (p == PANEL_SPECTRUM705 || p == PANEL_SPECTRUM_QMX) ? PANEL_WATERFALL : (p == PANEL_RADAR ? PANEL_SAT : p); };
    for (int i = 0; i < sidebarCount; i++) {
      if (activePanel[0] >= 0 && sidebarItems[i].panelIndex == navOf(activePanel[0])) selA = i;
      if (activePanel[1] >= 0 && sidebarItems[i].panelIndex == navOf(activePanel[1])) selB = i;
    }
    pollInputAgain();   // v2.08: appena prima della fase di disegno vera e propria
    dashboard.setHome(activePanel[0] < 0 && activePanel[1] < 0);   // v2.25
    phMark(3, phT);   // backup log, config, rotazione, orologio
    dashboard.draw(canvas, sidebarItems, sidebarCount, selA, selB, config.rotationMode);
    dashboard.registerKeyNav(sidebarCount);   // v2.28: riquadri Home / icone barra per la navigazione da tastiera
    phMark(4, phT);   // barra laterale

    int sbw = dashboard.width();   // v2.00: prima Theme::SIDEBAR_W fisso, ora dinamico (sidebar comprimibile)
    if (dashboard.splitMode() && activePanel[0] >= 0 && activePanel[1] >= 0) {
      int halfW = (sw - sbw) / 2;
      int panelH = sh - Theme::TOPBAR_H;

      // v1.90: canvas persistenti (vedi drawPanelInto()), non piu' creati/distrutti ad ogni frame
      drawPanelInto(g_panelCanvasA, activePanel[0], halfW, panelH, sbw, Theme::TOPBAR_H, g_lastPanelIdxA, g_lastDrawMsA);
      pollInputAgain();   // v2.08: tra i due pannelli in doppio pannello, il piu' lento non ritarda la lettura dell'altro tocco
      // v2.27: il tocco appena letto puo' aver chiuso un pannello o spento il doppio pannello:
      // in quel caso il B non si disegna, il giro dopo ridisegna tutto nel layout nuovo.
      if (dashboard.splitMode() && activePanel[0] >= 0 && activePanel[1] >= 0)
      drawPanelInto(g_panelCanvasB, activePanel[1], sw - sbw - halfW, panelH, sbw + halfW, Theme::TOPBAR_H, g_lastPanelIdxB, g_lastDrawMsB, 1);

      canvas.drawFastVLine(sbw + halfW, Theme::TOPBAR_H, panelH, Theme::COL_ACCENT_DIM);
    } else if (activePanel[0] >= 0 || activePanel[1] >= 0) {
      int idx = (activePanel[0] >= 0) ? activePanel[0] : activePanel[1];
      drawPanelInto(g_panelCanvasA, idx, sw - sbw, sh - Theme::TOPBAR_H, sbw, Theme::TOPBAR_H, g_lastPanelIdxA, g_lastDrawMsA);   // v1.90
      KeyNav::clearSlot(1);
      g_scroll[1].panel = -1; g_scroll[1].maxScroll = 0;   // v2.29
    } else {
      KeyNav::clearSlot(0); KeyNav::clearSlot(1);   // v2.28: Home, nessun pannello
      g_scroll[0].panel = g_scroll[1].panel = -1; g_scroll[0].maxScroll = g_scroll[1].maxScroll = 0;
    }
    keyNavFrame();   // v2.28: riquadro di focus della navigazione da tastiera

    phMark(5, phT);   // pannello/i
    pollInputAgain();   // v2.08: subito prima di comporre/mandare il fotogramma a schermo
    drawTopBar();
    TextInput::draw(canvas, sw, sh);
    phMark(6, phT);   // barra in alto + tastiera a schermo
    if (!(OLR_PPA_PUSH && FastPush::push(canvas))) canvas.pushSprite(0, 0);
    phMark(7, phT);   // invio allo schermo
  }

  // v1.96: delay ADATTIVO invece di un fisso delay(20) ad ogni giro - segnalato
  // dall'utente come lentezza generale nell'uso, non solo nell'immissione testo.
  // Prima, un giro di loop() che aveva gia' impiegato piu' di 20ms (pannelli piu'
  // pesanti da disegnare - Spettro/Radar/Satelliti, una scrittura SD, una
  // scansione WiFi, ecc.) si vedeva comunque aggiungere 20ms fissi IN PIU' in
  // coda, sommando ritardo a ritardo invece di limitarsi a non rallentare oltre.
  // Ora si dorme solo per il tempo che resta fino al budget di 20ms per questo
  // giro (zero se il giro ha gia' superato il budget da solo).
  unsigned long loopElapsedMs = millis() - loopStartMs;

  // v1.96: diagnostica opzionale via Serial Monitor (115200 baud, gia' avviato
  // da M5.begin()) - a costo quasi zero se nessuno lo apre, aiuta a capire
  // DOVE va il tempo se la lentezza generale segnalata dall'utente persiste
  // anche dopo il delay adattivo qui sopra: ogni 3s stampa il giro di loop()
  // piu' lento osservato in quella finestra e quale pannello era aperto.
  static unsigned long diagWindowStartMs = 0, diagMaxMs = 0;
  static int diagMaxPanel = -1;   // -1 = home (nessun pannello aperto)
  static uint32_t diagPh[9];
  if (loopElapsedMs > diagMaxMs) {
    memcpy(diagPh, g_ph, sizeof(diagPh));
    diagMaxMs = loopElapsedMs;
    diagMaxPanel = (activePanel[0] >= 0) ? activePanel[0] : activePanel[1];
  }
  if (millis() - diagWindowStartMs > 3000) {
    const char *pname = (diagMaxPanel >= 0) ? panels[diagMaxPanel]->name() : "Home";
    Serial.printf("[perf] giro piu' lento negli ultimi 3s: %lums (pannello: %s)\n", diagMaxMs, pname);
    Serial.printf("[perf]   tastiera %lu | radio %lu | wifi %lu | tick Loop/Rot/Sat/Cluster %lu | altro %lu | sidebar %lu | pannello %lu | topbar %lu | push %lu ms\n",
                  (unsigned long) diagPh[8], (unsigned long) diagPh[0], (unsigned long) diagPh[1], (unsigned long) diagPh[2], (unsigned long) diagPh[3],
                  (unsigned long) diagPh[4], (unsigned long) diagPh[5], (unsigned long) diagPh[6], (unsigned long) diagPh[7]);
    diagWindowStartMs = millis();
    diagMaxMs = 0;
    diagMaxPanel = -1;
  }

  if (loopElapsedMs < 20) delay(20 - loopElapsedMs);
}
