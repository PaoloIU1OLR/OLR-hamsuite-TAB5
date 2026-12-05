# OLR Suite Tab5 — v2.39

*English version: [README_EN.md](README_EN.md)*

> 🌍 **Multilingua: Italiano / English** — l'interfaccia è disponibile in italiano e in inglese.
> Al primo avvio si sceglie la lingua; poi si cambia in Settaggi → *Lingua / Language*.

Suite radioamatoriale di **IU1OLR** per **M5Stack Tab5** (ESP32-P4, touch 5"
1280×720, 32 MB PSRAM, tastiera fisica A164 opzionale). È il porting/redesign
pensato per il touch e lo schermo grande della OLR Suite QRP nata sul
Cardputer ADV: log POTA/SOTA, cluster, CW, waterfall, satelliti, loop
magnetica e rotore, con IC-705 collegato via WiFi o USB.

> **Installazione rapida:** la suite è disponibile in **OTA tramite M5Burner**:
> https://burner.m5stack.com/5CTM9F
> Binario pronto anche nella cartella [`releases/`](releases/) (solo applicazione: si installa dalla SD con il Launcher).

> **Video:** canale YouTube [@iu1olr](https://www.youtube.com/@iu1olr) — sul Tab5:
> [Autotune Loop con M5Stack Tab5 e Icom 705](https://youtu.be/znwqM6CqEFM) ·
> [CW intelligente: decodifica avanzata con Icom 705 e Tab5](https://youtu.be/mSuMPE7Tlng)

Il Tab5 è arrivato e la suite **gira e viene usata sul campo**. Il ramo
principale è il fork **RTOS** (`OLR_Suite_Tab5_RTOS.ino`): touch campionato da
un task FreeRTOS dedicato, decoder CW in un task proprio. Il vecchio fork
"stabile" (fino alla v1.94) è conservato nel branch `stable-legacy`.

---

## Moduli

| Voce menu | Cosa fa |
|---|---|
| **Home** | Un riquadro colorato per ogni funzione, tipo app del telefono: **Logbook** (QSO di oggi, barra verso i 10 QSO POTA, ultimi nominativi), **Cluster/POTA** (spot sulla banda della radio), **CW**, **Waterfall** (frequenza, modo, S-meter), **Satelliti** (prossimi passaggi), **Loop**, **Rotore**, **Settaggi** (batteria con autonomia, alba/tramonto). Tocco = apre la funzione |
| **Light QRP Log** | Log veloce per attivazioni: nominativo grande con dupe-check, RST in pile-up (Invio: Nominativo → RST TX → RST RX → salva), modo a bottoni (letto dal 705 se collegato), frequenza → banda automatica, attivazione POTA/SOTA mia o del corrispondente, lookup **QRZ.com** automatico, modo Contest (scambio + progressivo), correzione/cancellazione QSO, ADIF su SD + backup |
| **Cluster / POTA-SOTA** | Telnet DX cluster (riconnessione automatica, `sh/dx 30`) + spot **POTA/SOTA dalle API** pubbliche nella stessa lista (refresh 10 min); filtri banda/modo/solo POTA-SOTA; **Vai in QRG** imposta frequenza e modo da bandplan; lista scorrevole |
| **CW** | **Trainer** (Caratteri, Gruppi da 5, Nominativi, Koch; Farnsworth, volume, caratteri custom), **Assist** (decoder CW da WiFi 705 / microfono Tab5 / USB, evidenzia nominativi, macro di risposta trasmesse dalla radio via CI-V 0x17, testo libero), **TX paddle** (keyer iambic A/B su Grove, solo allenamento locale: Libero, Esercizio, Frase, QSO simulato), Impostazioni |
| **Loop Magnetica** | Comando via **WiFi/HTTP** (AP della loop): passi, memorie per banda, calibrazione, **accordo automatico** sul minimo ROS letto dal 705 (memoria di banda più vicina + ricerca fine a bassa potenza) |
| **Rotore az/el** | Comando via **WiFi/HTTP** (AP del rotore): goto/park, trim, inversione azimut; dal pannello Satelliti **invio del passaggio completo** (il rotore lo segue da solo) |
| **Satelliti** | SGP4/TLE (Celestrak/AMSAT), passaggi in background con **cache su SD**, dati satellite, vista polare, **Doppler** sull'IC-705 (split/VFO/toni), "Log QSO rapido", satellite DEMO; **Radar** con vista cielo e Gantt dei passaggi |
| **Waterfall** | **IC-705**: scope CI-V stile 705/JTDX con barra radio completa (vedi sotto). **QMX**: panadapter I/Q USB con FFT nostra |
| **Settaggi** | Generale (lingua, nominativo, locatore, quota, fuso, luminosità, spegnimento display, credenziali QRZ, parco POTA), Rete (4 reti WiFi di casa, Cluster, backup log), Radio (IC-705 WiFi AP / rete / USB, QMX, RedCorner) |

**Lingua**: italiano o inglese (*Lingua / Language* in Settaggi, vale dal riavvio; al primo avvio senza configurazione la si sceglie subito).

Altre comodità: doppio pannello affiancato, barra laterale a icone colorate (con Home, rotazione e doppio pannello), rotazione
automatica/bloccata, tastiera touch se la A164 non c'è (la A164 viene
riconosciuta anche se collegata dopo l'accensione) e **uso completo dalla A164**
(frecce = sposta il riquadro arancio di selezione, Invio = tocca, Tab = successivo,
Esc = torna alla Home), spegnimento display
dopo inattività con risveglio da tasto o tocco, splash di avvio, config su SD
condivisa con la suite del Cardputer (`/suite_config.txt`).

### Waterfall IC-705 (v2.14–v2.15)
- Waterfall a buffer circolare, sweep FAST chiesto alla radio, ridisegno solo
  quando arrivano dati nuovi.
- Palette stile JTDX, livello automatico (Auto ON/OFF) + guadagno; spettro
  pieno con griglia e scala in MHz; **VFO** in rosso, **banda passante** del
  filtro evidenziata, frequenza **TX in split** in giallo; spot Cluster su
  spettro e waterfall (filtro tutti / senza POTA-SOTA / nessuno), elenco spot
  opzionale.
- **Tocco per sintonizzare** su spettro o waterfall.
- **Barra radio**: frequenza con `<` `>` e passo (anche frecce A164), S-meter,
  **Modo, Filtro, Span, AGC, Preamp/ATT, Potenza, NB, NR, Split, VFO A/B,
  A=B, altro VFO** — letti dalla radio a rotazione e modificabili dal Tab.

---

## Stato

**Provato sul Tab5 con l'hardware vero**
- Compilazione e avvio, touch (task RTOS), push schermo via PPA (~49 ms),
  tastiera A164 (anche collegata a caldo), standby display.
- IC-705 via **WiFi AP** e via **USB** (solo porta **USB-A**: vedi limiti):
  frequenza, modo, scope/waterfall.
- Cluster telnet e spot POTA/SOTA dalle API, "Vai in QRG".
- Light QRP Log, CW Trainer, decoder CW Assist.
- Loop Magnetica via HTTP, incluso il cambio WiFi Loop ↔ 705.
- Satelliti: lista passaggi, cache SD, widget Home.

**Da verificare** (scritto, non ancora confermato sul campo)
- Waterfall v2.14–v2.15: comandi CI-V nuovi (27 1A velocità sweep, 27 15 span,
  16 xx AGC/preamp/NB/NR, 11 ATT, 15 02 S-meter, 0F split, 07 VFO, 25 altro
  VFO) e lettura dello span a 5 byte (la linea rossa del VFO deve cadere sul
  segnale sintonizzato).
- Doppler su un passaggio satellitare vero; rotore con un passaggio vero.
- QMX / RedCorner (CAT e panadapter I/Q USB).
- Upload HTTP del backup log, indicatore batteria.
- Accordo automatico della Loop su tutte le bande.

### Limiti noti dell'hardware
- **USB-C del Tab5 non usabile come host**: la radio va sulla **USB-A**
  (controller High-Speed OTG); la USB-C è il controller Full-Speed condiviso
  con flashing/console.
- **Niente ESP-NOW**: il WiFi passa dal coprocessore ESP32-C6 (ESP-Hosted),
  che non lo implementa. Loop e Rotore si comandano quindi via WiFi/HTTP,
  agganciandosi al loro access point; anche il tracking satellitare col rotore
  passa da lì (v2.22: il passaggio completo viene caricato via `/api/passload`).
- Il WiFi è uno solo: Loop/Rotore (loro AP), IC-705 in modo AP e rete di casa
  non sono contemporanei — il Tab passa dall'uno all'altro da solo.
- FT8 è stato tolto dalla suite (v2.12): resta nel progetto separato FT8Tab5.

---

## Compilazione e installazione
- Arduino IDE 2.3.x, scheda **M5Tab5** (core ESP32 con supporto ESP32-P4).
- Librerie: `M5Unified` ≥ 0.3.1, `M5GFX` ≥ 0.3.1, `M5Unit-KEYBOARD` +
  `M5UnitUnified` + `M5Utility` + `M5HAL` (tastiera A164).
- **Senza compilare**: installazione **OTA tramite M5Burner** —
  https://burner.m5stack.com/5CTM9F
- Da sorgente: aprire `OLR_Suite_Tab5_RTOS.ino`, compilare e caricare.
- `OLR_PPA_PUSH 0` nel `.ino` torna al vecchio `pushSprite()` se il PPA desse
  problemi.

### File su SD
| Percorso | Contenuto |
|---|---|
| `/suite_config.txt` | Configurazione (condivisa con la suite Cardputer) |
| `/OLR_TAB5/LOG/log_YYYYMMDD.adi` | Log ADIF del giorno |
| `/OLR_TAB5/LOG_BACKUP/` | Copia di backup del log |
| `/705SAT/radio_restore.txt` | Fotografia della radio da ripristinare alla disconnessione |

---

## Versioni (sintesi)
Lo storico dettagliato di ogni modifica è nel commento in testa al `.ino` e
nella cronologia git.

- **v2.39** (05/12/2026) — Con le cuffie inserite l'altoparlante si spegne. Decoder CW: le parole attaccate vengono divise in pezzi riconosciuti (CQCQDEIU1OLR → CQ CQ DE IU1OLR, TU73 → TU 73); nomi, locatori e nominativi interi restano interi.
- **v2.38** (05/12/2026) — Primo livello di luminosità molto più basso (~1%), utile di notte.
- **v2.37** (05/12/2026) — Luminosità a 5 livelli più distinti (3/10/25/55/100%, minimo molto più basso). CW Assist: tono di default su Auto; sorgente scelta in automatico (microfono senza radio, USB se il 705 è collegato via cavo, WiFi se via WiFi).
- **v2.36** (05/12/2026) — CW Assist via cavo USB funzionante: l'audio dell'IC-705 arriva dal cavo (attivazione esplicita dello stream audio, SET_INTERFACE). Compilazione con PlatformIO (cartella `platformio/`) per poter alzare il limite dei descrittori USB a 2048 byte. **Nota:** sul 705 mettere OFF *SET > Function > Charging (Power ON)* e *USB Power Input (Phone, Tablet, PC)*, altrimenti la radio si ricarica dal Tab5 e il rumore in ricezione sale molto.
- **v2.35** (05/12/2026) — Diagnostica dettagliata dello streaming audio USB (pacchetti, byte, formato).
- **v2.34** (05/12/2026) — Agganciato il codec audio dietro l'hub del 705; niente più riavvio allo stacco del cavo USB-A.
- **v2.33** (04/12/2026) — CW Assist via cavo USB: diagnostica a schermo dei dispositivi USB visti sul cavo (VID:PID, classe, interfacce). Con l'IC-705 l'audio USB risulta un dispositivo separato dietro l'hub interno della radio, non ancora agganciabile (limite di sistema in fase di verifica): per la decodifica CW usare il WiFi del 705.
- **v2.32** (04/12/2026) — Accordo automatico Loop riscritto: attesa vera del motore, scansione del rumore senza trasmettere (S-meter) per trovare la risonanza, poi rifinitura ROS breve in FM a ~1W; partenza dalla memoria più vicina. Chiusura USB più sicura allo stacco del cavo. Messaggi CW Assist distinti per CAT/audio USB.
- **v2.31** (04/12/2026) — Tasto luminosità nella barra in alto (ciclico, memorizzato); contatore attivazione POTA/SOTA (QSO validi /10) nella barra, nel Log e nella Home; ora letta dall'orologio interno (RTC) all'avvio, senza rete.
- **v2.30** (04/12/2026) — Doppio pannello: tutte le schede del CW si adattano alla metà schermo (righe a capo, scorrimento).
- **v2.29** (04/12/2026) — Doppio pannello: Log, Cluster, Satelliti, Loop e Rotore non escono più dalla metà; pannelli troppo alti ora scorrono (barra a destra, o frecce della tastiera).
- **v2.28** (04/12/2026) — Navigazione completa dalla tastiera fisica A164: frecce/Invio/Tab/Esc su Home, barra laterale e tutti i pannelli.
- **v2.26** (04/12/2026) — Schermata d'avvio grafica: le icone delle funzioni si accendono man mano che i moduli partono, con la fase reale dell'avvio.
- **v2.25** (04/12/2026) — Home **a icone** tipo app: un riquadro colorato per ogni funzione con lo stato dal vivo; dentro le funzioni barra laterale a sole icone (Home, funzioni, rotazione, doppio pannello).
- **v2.24** (04/12/2026) — Nuova schermata principale a 5 riquadri toccabili (anche in verticale).
- **v2.23** (04/12/2026) — Tolto il pannello Contest (calendario WA7BNM). Il modo Contest del Log resta.
- **v2.22** (04/12/2026) — **Tracking col rotore via WiFi**: dal pannello Satelliti il passaggio completo viene inviato al rotore (/api/passload), con scambio automatico del WiFi radio ↔ rotore.
- **v2.21** (04/12/2026) — Traduzione inglese completata: CW, Cluster, Satelliti, Radar, Loop, Rotore, Contest, QMX.
- **v2.20** (04/12/2026) — Interfaccia **italiano / English** (giro 1: Settaggi, Home, menu, barra di stato, Log, Waterfall): lingua scelta al primo avvio, poi in Settaggi → *Lingua / Language*.
- **v2.16** (04/12/2026) — Satellite DEMO con Dati/Vista polare/traccia; memorie Loop tutte visibili.
- **v2.15** (04/12/2026) — Waterfall: Split, VFO A/B, A=B, altro VFO / TX in split.
- **v2.14** (04/12/2026) — Waterfall IC-705 rifatto: più veloce, stile 705/JTDX, tocco per sintonizzare, barra radio con Modo/Filtro/Span/AGC/Preamp-ATT/NB/NR/Potenza.
- **v2.13** (04/12/2026) — CW Assist funzionante da WiFi/microfono/USB con task dedicato, WiFi stabile nei cambi di rete, push schermo via PPA, spot POTA/SOTA filtrabili.
- **v2.12** (03/12/2026) — 14 correzioni dal collaudo sul campo (liste scorrevoli, widget Home in sottofondo, accordo Loop, satellite DEMO, sovrapposizioni); FT8 rimosso.
- **v2.11** (02/12/2026) — Loop e Rotore via WiFi/HTTP, accordo automatico Loop col ROS del 705.
- **v2.08-RTOS** (01–02/12/2026) — fork RTOS diventato principale: task touch, Log rifatto (RST in pile-up, modo a bottoni, QRZ, correzione QSO), CW TX paddle, cache passaggi, standby display, spot POTA/SOTA API, Vai in QRG con modo.
- **v1.x** (fino al 28/11/2026) — scritta prima dell'arrivo del Tab5: tutti i moduli portati dal Cardputer, grafica a card, waterfall 705 e QMX, radar satelliti, backup log.

---

## Prossimi passi
1. Collaudo del Waterfall v2.14–v2.15 sul 705 (comandi CI-V nuovi, span).
2. Collaudo del tracking col rotore via WiFi (v2.22) con il passaggio DEMO.
3. Primo passaggio satellitare vero con Doppler.
4. Collaudo QMX/RedCorner e panadapter I/Q.

## Link
- Repository: https://github.com/PaoloIU1OLR/OLR-hamsuite-TAB5
- Installazione OTA (M5Burner): https://burner.m5stack.com/5CTM9F
- Canale YouTube: https://www.youtube.com/@iu1olr
  - [RIVOLUZIONE PORTATILE: Autotune Loop con M5Stack Tab5 e Icom 705](https://youtu.be/znwqM6CqEFM)
  - [CW INTELLIGENTE: decodifica avanzata con Icom 705, ESP32 e M5Stack Tab5](https://youtu.be/mSuMPE7Tlng)
