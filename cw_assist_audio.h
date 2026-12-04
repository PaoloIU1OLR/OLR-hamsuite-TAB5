// cw_assist_audio.h - sorgenti audio per CW Assist, PORTATE dalla OLR
// Suite Cardputer v2.8 (cwassist.h, sezione "AUDIO"): un anello comune a
// 8 kHz riempito dall'audio di rete dell'IC-705 (WiFi, 48 kHz), dall'audio
// USB della stessa radio (v2.xx, NUOVO - vedi sotto) o dal microfono del
// Tab5, poi letto dal decoder (cw_decoder.h).
//
// *** Cosa e' stato portato pari pari (indipendente dall'hardware) ***
// - L'anello (ring buffer) e la logica di riduzione a 8 kHz (Decim6, da
//   cw_decoder.h) per l'audio IC-705: identica all'originale, usa
//   icom705::setAudioSink() (vedi radio_icom705.h) esattamente come sul
//   Cardputer.
// - L'auto-selezione del canale stereo del microfono (quello con piu'
//   energia): utile a prescindere dal codec audio reale, quindi portata.
//
// *** Cosa NON e' stato portato (specifico del Cardputer ADV) ***
// Il Cardputer ADV ha un codec ES8311 pilotato a registri via I2C interno
// (indirizzo 0x18) con un piedino GPIO46 dedicato per il microfono: quel
// codice (micGainApply/codecW/micDiag, righe su GPIO46) e' hardware
// specifico e NON ha senso portarlo sul Tab5, che quasi certamente ha un
// codec/microfono diverso. Qui si usa solo l'API generica M5Unified
// (M5.Mic.config/begin/record), senza toccare registri - il guadagno
// resta quello di fabbrica finche' non si verifica sul Tab5 reale se va
// corretto (e con quale API/registro, da scoprire quando arriva).
//
// *** Sorgente USB (v2.xx, NUOVA, richiesta esplicita dell'utente dopo il
// primo collegamento vero) *** Prima l'audio dell'IC-705 arrivava solo
// dalla sessione di rete (WiFi); collegati via cavo restava solo il
// microfono del Tab5. L'interfaccia audio USB (UAC) vera e propria vive in
// radio_icom705.h (blocco "AUDIO USB", streaming isocrono come l'I/Q della
// QMX, vedi qmx.h) - qui si usa esattamente lo stesso sink (g_audioSink)
// gia' condiviso con il WiFi: a valle (anello + decimatore) il trasporto e'
// trasparente. L'unica differenza reale e' la frequenza di campionamento,
// letta dal descrittore USB della radio invece di assunta fissa a 48 kHz
// (vedi icom705::usbAudioSampleRateHz()) - *** DA VERIFICARE AL PRIMO
// COLLEGAMENTO VERO insieme al resto del blocco "AUDIO USB" ***.
#pragma once
#include <M5Unified.h>
#include "cw_decoder.h"
#include "radio_icom705.h"

namespace cwassist {

enum Source { SRC_WIFI = 0, SRC_MIC = 1, SRC_USB = 2 };

// ---------------------------------------------------------------------------
//  Anello a 8 kHz (come sul Cardputer: ~0.5 s di margine)
// ---------------------------------------------------------------------------
// 03/12/2026: da 4096 (0,5 s) a 16384 (2 s) - margine in piu' oltre al task dedicato del pannello
static const int RING = 16384;
static int16_t ring[RING];
static volatile uint32_t ringW = 0;
static uint32_t ringR = 0;
static uint32_t ringOver = 0;
static volatile uint32_t pushedTotal = 0;   // 03/12/2026: campioni a 8 kHz entrati nell'anello (diagnostica)

// 03/12/2026: Demo (come sul Cardputer) - mentre e' attiva l'audio vero
// (mic/WiFi/USB) non entra nell'anello: al decoder arriva solo il CW sintetico.
static volatile bool demoOn = false;
static void ringPushRaw(const int16_t *s, int n);
static void ringPush(const int16_t *s, int n) {
  if (demoOn) return;
  ringPushRaw(s, n);
}
static void ringPushRaw(const int16_t *s, int n) {
  pushedTotal = pushedTotal + n;
  uint32_t w = ringW;
  for (int i = 0; i < n; i++) ring[(w + i) & (RING - 1)] = s[i];
  __sync_synchronize();
  ringW = w + n;
}

static int ringPop(int16_t *d, int maxN) {
  uint32_t w = ringW;
  __sync_synchronize();
  uint32_t avail = w - ringR;
  if (avail > (uint32_t) (RING - 512)) { ringR = w - 2048; avail = 2048; ringOver++; }
  int n = avail < (uint32_t) maxN ? (int) avail : maxN;
  for (int i = 0; i < n; i++) d[i] = ring[(ringR + i) & (RING - 1)];
  ringR += n;
  return n;
}

// ---------------------------------------------------------------------------
//  Sorgente 1: audio di rete dell'IC-705 (WiFi, 48 kHz PCM da icom705::)
// ---------------------------------------------------------------------------
static cwdec::Decim6 dec48;
static volatile bool wifiSinkOn = false;

static void wifiAudioSink(const int16_t *p, int n) { // chiamata dal compito di rete (48 kHz)
  if (!wifiSinkOn) return;
  int16_t o[96];
  while (n > 0) {
    int c = n > 480 ? 480 : n;
    int m = dec48.process(p, c, o);
    ringPush(o, m);
    p += c; n -= c;
  }
}

static void wifiStart() {
  // 03/12/2026: prima si spegne il sink, poi si reinizializza il decimatore:
  // il task di rete potrebbe essere dentro wifiAudioSink() proprio ora.
  wifiSinkOn = false;
  icom705::setAudioSink(wifiAudioSink);
  dec48.begin(6, 48000.0f);
  wifiSinkOn = true;
}
static void wifiStop() { wifiSinkOn = false; }

// ---------------------------------------------------------------------------
//  Sorgente 3: audio USB dell'IC-705 (v2.xx, NUOVO - vedi nota in testa al
//  file). Riusa lo stesso decimatore/sink della sorgente WiFi (il formato a
//  valle, PCM mono, e' lo stesso): cambia solo la frequenza di
//  campionamento, letta dal descrittore USB della radio invece che fissa.
// ---------------------------------------------------------------------------
static cwdec::Decim6 decUsb;
static volatile bool usbSinkOn = false;
static int usbDecFactor = 6;   // impostato da usbStart() in base alla frequenza reale della radio

static void usbAudioSink(const int16_t *p, int n) { // chiamata dal task USB (vedi radio_icom705.h)
  if (!usbSinkOn) return;
  int16_t o[96];
  // a differenza del WiFi (fattore fisso 6, blocco di ingresso fisso 480), qui
  // il fattore di riduzione varia con la frequenza reale della radio: il
  // blocco di ingresso va limitato di conseguenza, altrimenti con un fattore
  // piccolo (frequenza USB vicina a 8 kHz) l'uscita potrebbe superare o[96].
  int maxIn = usbDecFactor * 90;
  if (maxIn > 480) maxIn = 480;
  if (maxIn < usbDecFactor) maxIn = usbDecFactor;
  while (n > 0) {
    int c = n > maxIn ? maxIn : n;
    int m = decUsb.process(p, c, o);
    ringPush(o, m);
    p += c; n -= c;
  }
}

static void usbStart() {
  uint32_t rate = icom705::usbAudioSampleRateHz();
  if (rate < 8000 || rate > 96000) rate = 48000;   // valore di fabbrica se il descrittore non torna nulla di sensato
  int factor = (int) ((rate + 4000) / 8000);
  if (factor < 1) factor = 1;
  if (factor > 8) factor = 8;   // stesso limite gia' usato per il microfono (micStart())
  usbDecFactor = factor;
  decUsb.begin(factor, (float) rate);
  usbSinkOn = true;
  icom705::setAudioSink(usbAudioSink);
  icom705::requestUsbAudio(true);
}
static void usbStop() {
  icom705::requestUsbAudio(false);
  usbSinkOn = false;
}

// true se l'ultima connessione USB ha trovato l'interfaccia audio della
// radio - per mostrare/nascondere l'opzione nel pannello (vedi panel_cw.h).
static bool usbAvailable() { return icom705::usbAudioAvailable(); }

// ---------------------------------------------------------------------------
//  Sorgente 2: microfono del Tab5 (API generica M5Unified - *** DA
//  VERIFICARE sul hardware reale: frequenza/canali supportati e livello
//  di guadagno di fabbrica, vedi nota in alto ***)
// ---------------------------------------------------------------------------
// NOTA SULLE UNITA': qui si segue esattamente la stessa convenzione del
// codice Cardputer gia' verificato (non si ridefinisce da zero): "len" nel
// callback di rilascio e l'"array_size" passato a M5.Mic.record() sono
// conteggiati in CAMPIONI int16 totali nel buffer (se stereo, L+R
// interlacciati assieme), non in byte - esattamente come MIC_N qui sotto,
// usato sia per dimensionare i buffer sia per il primo record().
static const int MIC_N = 512;
static int16_t micBuf[2][MIC_N];
static volatile bool micOn = false;
static bool micStarted = false;
static volatile uint32_t micBlocks = 0;
static cwdec::Decim6 decMic;
static int micRateUsed = 16000;
static bool micStereo = true;
static volatile float micPowL = 0, micPowR = 0;
static volatile int micChan = -1; // -1 non deciso, 0 sinistro, 1 destro (solo se stereo)
// 03/12/2026: scelta canale - 0 auto (il piu' forte, come prima), 1 sinistro, 2 destro.
// Sul Tab5 i due canali del codec non sono due microfoni uguali come sul
// Cardputer: il piu' "forte" puo' essere quello col solo rumore.
static volatile int micChanMode = 0;
static int micMagUsed = 0;

static void micRelease(void *, void *data, size_t len) {
  if (!micOn) return;
  micBlocks = micBlocks + 1;
  const int16_t *d = (const int16_t *) data;
  if (micStereo) {
    int pairs = (int) len / 2; // 2 campioni int16 per coppia L/R
    if (pairs <= 0) { M5.Mic.record((int16_t *) data, len, micRateUsed, true); return; }
    if (pairs > MIC_N / 2) pairs = MIC_N / 2;
    float mL = 0, mR = 0;
    for (int i = 0; i < pairs; i++) { mL += d[2 * i]; mR += d[2 * i + 1]; }
    mL /= pairs; mR /= pairs;
    float pL = 0, pR = 0;
    for (int i = 0; i < pairs; i++) { float a = d[2 * i] - mL, b = d[2 * i + 1] - mR; pL += a * a; pR += b * b; }
    pL /= pairs; pR /= pairs;
    micPowL = micPowL * 0.9f + pL * 0.1f;
    micPowR = micPowR * 0.9f + pR * 0.1f;
    int ch = micChan;
    if (micChanMode == 1) micChan = ch = 0;
    else if (micChanMode == 2) micChan = ch = 1;
    else if (ch < 0 || (ch == 0 && micPowR > 4 * micPowL) || (ch == 1 && micPowL > 4 * micPowR))
      micChan = ch = (micPowR > micPowL ? 1 : 0);
    static int16_t mono[MIC_N / 2];
    for (int i = 0; i < pairs; i++) mono[i] = d[2 * i + ch];
    int16_t o[MIC_N / 2 + 2];
    int m = decMic.process(mono, pairs, o);
    ringPush(o, m);
  } else {
    int n = (int) len;
    if (n > MIC_N) n = MIC_N;
    int16_t o[MIC_N / 2 + 2];
    int m = decMic.process(d, n, o);
    ringPush(o, m);
  }
  M5.Mic.record((int16_t *) data, len, micRateUsed, true);
}

// true se l'avvio e' riuscito (M5.Mic.begin() ha accettato la configurazione).
// *** Da verificare sul Tab5: se il microfono di bordo non e' supportato da
// M5Unified per questa scheda, begin() torna false e si resta su SRC_WIFI. ***
static bool micStart() {
  if (micStarted) return true;
  auto mc = M5.Mic.config();
  // 03/12/2026: come sul Cardputer (cwassist.h micStart()): niente filtro
  // rumore del driver (taglia/arrotonda i fronti dei punti) e guadagno
  // software moderato - col valore di fabbrica il livello arrivava a ~67 dB,
  // a rischio di saturare: punti e pause si confondono col rumore amplificato.
  mc.noise_filter_level = 0;
  if (mc.magnification > 4) mc.magnification = 4;
  M5.Mic.config(mc);
  micMagUsed = mc.magnification;
  micRateUsed = (int) mc.sample_rate; // si parte dal valore di fabbrica del driver
  if (micRateUsed < 8000) micRateUsed = 16000;
  micStereo = (mc.input_channel == m5::input_channel_t::input_stereo);
  // fattore di riduzione verso 8 kHz, dal valore reale (16000->2, 48000->6, altrimenti arrotondato)
  int m = (int) ((micRateUsed + 4000) / 8000);
  if (m < 1) m = 1;
  if (m > 8) m = 8;
  decMic.begin(m, (float) micRateUsed);
  M5.Mic.setBufferReleaseCallback(nullptr, micRelease);
  micChan = -1; micPowL = micPowR = 0; micBlocks = 0;
  // 03/12/2026: PORTATO dal Cardputer (cwassist.h): microfono e altoparlante
  // usano lo stesso bus I2S - con lo Speaker acceso (lo usa il Trainer/TX)
  // M5.Mic.begin() fallisce. Si spegne l'altoparlante prima e lo si
  // riaccende in micStop() (o subito, se il microfono non parte).
  if (M5.Speaker.isEnabled()) { M5.Speaker.stop(); M5.Speaker.end(); }
  if (!M5.Mic.begin()) { M5.Speaker.begin(); return false; }
  micOn = true;
  micStarted = true;
  M5.Mic.record(micBuf[0], MIC_N, micRateUsed, true);
  M5.Mic.record(micBuf[1], MIC_N, micRateUsed, true);
  return true;
}

static void micStop() {
  if (!micStarted) return;
  micOn = false;
  M5.Mic.end();
  micStarted = false;
  M5.Speaker.begin();   // 03/12/2026: si ridà l'I2S all'altoparlante (vedi micStart())
}

// ---------------------------------------------------------------------------
//  Interfaccia per il pannello
// ---------------------------------------------------------------------------
static Source curSource = SRC_WIFI;
static bool running = false;

// Cambia solo la sorgente scelta per il prossimo start(), senza toccare
// l'hardware (mic/WiFi) se il decoder non e' in esecuzione in questo momento.
static void setSource(Source src) { curSource = src; }

static bool start(Source src) {
  curSource = src;
  if (src == SRC_WIFI) { micStop(); usbStop(); wifiStart(); running = true; return true; }
  if (src == SRC_USB)  { micStop(); wifiStop(); usbStart(); running = true; return true; }
  wifiStop(); usbStop();
  running = micStart();
  return running;
}

static void stop() {
  wifiStop();
  usbStop();
  micStop();
  running = false;
}

static bool isRunning() { return running; }
static uint32_t diagPushed() { return pushedTotal; }
static uint32_t diagOverflows() { return ringOver; }
static Source source() { return curSource; }

// Quanti campioni a 8 kHz sono pronti, tirati dall'anello (il chiamante li
// passa subito a cwdec::Decoder::process()).
// ---- Demo: stesso testo e stessi parametri del Cardputer (cwassist.h demoSet())
static cwdec::Synth demo;
static uint32_t demoStartMs = 0, demoDone = 0;
static void demoSet(bool on, const char *myCall, float pitchHz) {
  if (on) {
    static char txt[220];
    const char *me = (myCall && myCall[0]) ? myCall : "IU1OLR";
    snprintf(txt, sizeof(txt), "CQ CQ DE IK1ABC IK1ABC K   IK1ABC DE %s %s K   %s DE IK1ABC GM TNX CALL UR RST 579 579 NAME MARIO QTH TORINO HW? %s DE IK1ABC <KN>", me, me, me, me);
    demo.fs = 8000; demo.hz = pitchHz; demo.wpm = 22; demo.eff = 22; demo.amp = 7000; demo.noiseAmp = 1800;
    demo.jitter = 0.06f; demo.qsbDepth = 0.3f; demo.qsbHz = 0.15f;
    demo.set(txt);
    demoStartMs = millis();
    demoDone = 0;
    ringR = ringW;          // si butta l'audio vero ancora in coda
  }
  demoOn = on;
}
static bool demoActive() { return demoOn; }
static void demoPump() {
  if (!demoOn) return;
  uint32_t want = (millis() - demoStartMs) * 8;
  int guard = 0;
  // 03/12/2026: mai piu' campioni di quanti ne stiano nell'anello (prima un
  // giro lento ne generava 4096 in un colpo -> trabocco -> pezzi persi)
  while (demoDone + 256 <= want && (ringW - ringR) < (uint32_t) (RING - 1024) && guard++ < 64) {
    int16_t b[256];
    demo.render(b, 256);
    ringPushRaw(b, 256);
    demoDone += 256;
  }
  if (want - demoDone > 8000) demoDone = want;   // dopo una pausa lunga non si recupera tutto
  // 03/12/2026: la demo si ferma da sola dopo un giro completo del testo
  // (prima ripartiva all'infinito, come sul Cardputer). Il decoder finisce
  // di svuotare l'anello, poi riprende l'audio vero della sorgente scelta.
  if (demo.passes >= 1) demoOn = false;
}

static int pull(int16_t *out, int maxN) { demoPump(); return ringPop(out, maxN); }

// ---------------------------------------------------------------------------
//  Diagnostica sorgente microfono (v2.08-RTOSexp21, richiesta dopo la prima
//  prova pratica: "non decodifica nulla" ma senza nessun indicatore a
//  schermo per capire SE il problema e' a monte (M5.Mic non consegna mai
//  campioni, es. begin() accettato ma hardware non supportato su Tab5) o a
//  valle (campioni arrivano ma livello troppo basso / canale sbagliato /
//  soglia decoder troppo stretta). Nessun dato nuovo calcolato qui: espone
//  solo le variabili gia' aggiornate da micRelease()/micStart() cosi' il
//  pannello (panel_cw.h) puo' mostrarle invece del placeholder statico.
// ---------------------------------------------------------------------------
static bool micDiagStarted() { return micStarted; }
static uint32_t micDiagBlocks() { return micBlocks; }
static int micDiagChannel() { return micChan; } // -1 non ancora deciso, 0=sin, 1=des
static int micChannelMode() { return micChanMode; }
static void cycleMicChannelMode() { micChanMode = (micChanMode + 1) % 3; micChan = -1; }
static int micDiagMag() { return micMagUsed; }
static float micDiagLevelDbL() { return 20.0f * log10f(sqrtf(micPowL) + 1e-3f); }
static float micDiagLevelDbR() { return 20.0f * log10f(sqrtf(micPowR) + 1e-3f); }
static bool micDiagStereo() { return micStereo; }
static int micDiagRateHz() { return micRateUsed; }
// Livello approssimato in dB (stessa formula di cw_decoder.h: 20*log10(rms)),
// sul canale attualmente scelto (quello che va davvero al decoder).
static float micDiagLevelDb() {
  float p = (micChan == 1) ? micPowR : micPowL;
  return 20.0f * log10f(sqrtf(p) + 1e-3f);
}

} // namespace cwassist
