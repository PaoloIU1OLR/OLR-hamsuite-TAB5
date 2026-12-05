# OLR Suite Tab5 — v2.39

*Versione italiana: [README.md](README.md)*

Ham radio suite by **IU1OLR** for the **M5Stack Tab5** (ESP32-P4, 5" 1280×720
touch screen, 32 MB PSRAM, optional A164 physical keyboard). It is the
touch/large-screen redesign of the OLR Suite QRP born on the Cardputer ADV:
POTA/SOTA logging, DX cluster, CW, waterfall, satellites, magnetic loop and
rotator, with the IC-705 connected over WiFi or USB.

> 🌍 **Multilingual: English / Italiano** — the whole interface is available in
> English and Italian. The language is chosen on first start (when no
> configuration file exists) and can be changed later in Settings →
> *Lingua / Language* (applies after restart).

> **Quick install:** the suite is available **OTA through M5Burner**:
> https://burner.m5stack.com/5CTM9F
> A ready binary is also in the [`releases/`](releases/) folder (application only: install it from the SD card with the Launcher).

> **Videos:** YouTube channel [@iu1olr](https://www.youtube.com/@iu1olr) — on the Tab5:
> [Loop autotune with M5Stack Tab5 and Icom 705](https://youtu.be/znwqM6CqEFM) ·
> [Smart CW: advanced decoding with Icom 705 and Tab5](https://youtu.be/mSuMPE7Tlng)
> (videos in Italian)

The main branch is the **RTOS** fork (`OLR_Suite_Tab5_RTOS.ino`): touch is
sampled by a dedicated FreeRTOS task and the CW decoder runs in its own task.
The old "stable" fork (up to v1.94) is kept in the `stable-legacy` branch.

---

## Modules

| Menu item | What it does |
|---|---|
| **Home** | One coloured tile per function, phone-app style: **Logbook** (today's QSOs, progress to the 10 POTA QSOs, last calls), **Cluster/POTA** (spots on the radio's band), **CW**, **Waterfall** (frequency, mode, S-meter), **Satellites** (next passes), **Loop**, **Rotator**, **Settings** (battery runtime, sunrise/sunset). Tap = open the function |
| **Light QRP Log** | Fast logging for activations: big callsign field with dupe check, pile-up flow (Enter: Callsign → RST TX → RST RX → save), mode buttons (read from the 705 when connected), frequency → band, my POTA/SOTA activation or the worked station's reference, automatic **QRZ.com** lookup, Contest mode (exchange + serial), edit/delete QSOs, ADIF on SD + backup |
| **Cluster / POTA-SOTA** | Telnet DX cluster (auto reconnect, `sh/dx 30`) + **POTA/SOTA spots from the public APIs** in the same list (10 min refresh); band/mode/POTA-SOTA filters; **Go to QRG** sets frequency and mode from the band plan; scrollable list |
| **CW** | **Trainer** (Characters, 5-groups, Callsigns, Koch; Farnsworth, volume, custom characters), **Assist** (CW decoder from 705 WiFi / Tab5 microphone / USB, callsign highlighting, reply macros sent by the radio via CI-V 0x17, free text), **TX paddle** (iambic A/B keyer on Grove, local practice only: Free, Exercise, Phrase, simulated QSO), Settings |
| **Magnetic Loop** | Control over **WiFi/HTTP** (the loop's access point): steps, per-band memories, calibration, **automatic tuning** on the lowest SWR read from the 705 (nearest band memory + fine search at low power) |
| **Az/El Rotator** | Control over **WiFi/HTTP** (the rotator's access point): goto/park, trim, azimuth reverse; from the Satellites panel the **full pass is uploaded** (the rotator follows it on its own) |
| **Satellites** | SGP4/TLE (Celestrak/AMSAT), background pass search with **SD cache**, satellite data, polar view, IC-705 **Doppler** (split/VFO/tones), quick QSO log, DEMO satellite; **Radar** with sky view and pass Gantt chart |
| **Waterfall** | **IC-705**: CI-V scope in 705/JTDX style with a full radio bar (see below). **QMX**: USB I/Q panadapter with our own FFT |
| **Settings** | General (language, callsign, locator, altitude, time zone, brightness, display sleep, QRZ credentials, POTA park), Network (4 home WiFi networks, Cluster, log backup), Radio (IC-705 WiFi AP / network / USB, QMX, RedCorner) |

Also: split view with two panels, slim coloured icon sidebar (with Home, rotation and split view), automatic/locked
rotation, on-screen keyboard when the A164 is missing (the A164 is detected
even if plugged in after power-on) and **full A164 control** (arrows = move the
orange selection box, Enter = tap, Tab = next, Esc = back to Home), display sleep after inactivity with wake
on key or touch, boot splash, SD configuration shared with the Cardputer suite
(`/suite_config.txt`).

### IC-705 Waterfall
- Ring-buffer waterfall, FAST sweep requested from the radio, redraw only when
  new data arrives.
- JTDX-like palette, automatic level (Auto ON/OFF) + gain; filled spectrum
  with grid and MHz scale; **VFO** marker in red, filter **passband**
  highlighted, **split TX** frequency in yellow; Cluster spots on spectrum and
  waterfall (all / no POTA-SOTA / none), optional spot list.
- **Tap to tune** on spectrum or waterfall.
- **Radio bar**: frequency with `<` `>` and step (also A164 arrow keys),
  S-meter, **Mode, Filter, Span, AGC, Preamp/ATT, Power, NB, NR, Split,
  VFO A/B, A=B, other VFO** — read from the radio in rotation and adjustable
  from the Tab.

---

## Status

**Tested on real Tab5 hardware**
- Build and boot, touch (RTOS task), PPA screen push (~49 ms), A164 keyboard
  (also hot-plugged), display sleep.
- IC-705 over **WiFi AP** and **USB** (**USB-A** port only, see limits):
  frequency, mode, scope/waterfall.
- Telnet cluster and POTA/SOTA API spots, "Go to QRG".
- Light QRP Log, CW Trainer, CW Assist decoder.
- Magnetic Loop over HTTP, including WiFi switching Loop ↔ 705.
- Satellites: pass list, SD cache, Home widget.

**To be verified** (written, not yet confirmed in the field)
- Waterfall v2.14–v2.15: new CI-V commands (27 1A sweep speed, 27 15 span,
  16 xx AGC/preamp/NB/NR, 11 ATT, 15 02 S-meter, 0F split, 07 VFO, 25 other
  VFO) and 5-byte span parsing (the red VFO line must sit on the tuned signal).
- Doppler on a real satellite pass; rotator on a real pass.
- QMX / RedCorner (CAT and USB I/Q panadapter).
- HTTP log backup upload, battery indicator.
- Loop automatic tuning on all bands.

### Known hardware limits
- **The Tab5 USB-C port cannot be used as host**: the radio goes on the
  **USB-A** port (High-Speed OTG controller); USB-C is the Full-Speed
  controller shared with flashing/console.
- **No ESP-NOW**: WiFi goes through the ESP32-C6 co-processor (ESP-Hosted),
  which does not implement it. Loop and Rotator are therefore controlled over
  WiFi/HTTP by joining their access point; satellite tracking with the rotator
  goes the same way (v2.22: the full pass is loaded via `/api/passload`).
- There is a single WiFi radio: Loop/Rotator (their AP), IC-705 in AP mode and
  the home network are not simultaneous — the Tab switches between them.
- FT8 was removed from the suite (v2.12): it lives in the separate FT8Tab5
  project.

---

## Build and install
- **No build needed**: **OTA install through M5Burner** —
  https://burner.m5stack.com/5CTM9F
- Arduino IDE 2.3.x, board **M5Tab5** (ESP32 core with ESP32-P4 support).
- Libraries: `M5Unified` ≥ 0.3.1, `M5GFX` ≥ 0.3.1, `M5Unit-KEYBOARD` +
  `M5UnitUnified` + `M5Utility` + `M5HAL` (A164 keyboard).
- From source: open `OLR_Suite_Tab5_RTOS.ino`, build and upload.
- `OLR_PPA_PUSH 0` in the `.ino` falls back to the old `pushSprite()` if the
  PPA gives problems.

### Files on SD
| Path | Content |
|---|---|
| `/suite_config.txt` | Configuration (shared with the Cardputer suite); `LANG=IT` / `LANG=EN` |
| `/OLR_TAB5/LOG/log_YYYYMMDD.adi` | ADIF log of the day |
| `/OLR_TAB5/LOG_BACKUP/` | Log backup copy |
| `/705SAT/radio_restore.txt` | Radio snapshot restored on disconnect |

---

## Versions (summary)
The detailed history is in the comment at the top of the `.ino` and in the
git log (both in Italian).

- **v2.39** (05/12/2026) — Speaker muted when headphones are plugged in. CW decoder: run-together words are split into recognised pieces (CQCQDEIU1OLR → CQ CQ DE IU1OLR, TU73 → TU 73); names, locators and whole callsigns stay intact.
- **v2.38** (05/12/2026) — Much lower first brightness level (~1%), handy at night.
- **v2.37** (05/12/2026) — Brightness with 5 more distinct levels (3/10/25/55/100%, much lower minimum). CW Assist: tone defaults to Auto; source chosen automatically (microphone with no radio, USB when the 705 is connected by cable, WiFi when connected over WiFi).
- **v2.36** (05/12/2026) — CW Assist over USB cable working: IC-705 audio now arrives over the cable (explicit audio stream activation, SET_INTERFACE). Built with PlatformIO (`platformio/` folder) to raise the USB descriptor limit to 2048 bytes. **Note:** on the 705 set *SET > Function > Charging (Power ON)* and *USB Power Input (Phone, Tablet, PC)* to OFF, otherwise the radio charges from the Tab5 and receive noise rises a lot.
- **v2.35** (05/12/2026) — Detailed USB audio streaming diagnostics (packets, bytes, format).
- **v2.34** (05/12/2026) — USB audio codec behind the 705 hub is now attached; no more reboot when unplugging the USB-A cable.
- **v2.33** (04/12/2026) — CW Assist over USB cable: on-screen diagnostics of the USB devices seen on the cable (VID:PID, class, interfaces). On the IC-705 the USB audio is a separate device behind the radio's internal hub, not yet reachable (system limit under investigation): use the 705 WiFi for CW decoding.
- **v2.32** (04/12/2026) — Loop auto-tune rewritten: real wait for the motor, noise scan without transmitting (S-meter) to find resonance, then a short SWR refine in FM at ~1W; starts from the nearest memory. Safer USB shutdown when unplugging the cable. Separate CW Assist messages for USB CAT/audio.
- **v2.31** (04/12/2026) — Brightness button in the top bar (cycles, remembered); POTA/SOTA activation counter (valid QSOs /10) in the bar, Log and Home; time read from the internal clock (RTC) at boot, no network needed.
- **v2.30** (04/12/2026) — Split view: every CW tab now fits half the screen (rows wrap, scrolling).
- **v2.29** (04/12/2026) — Split view: Log, Cluster, Satellites, Loop and Rotator no longer overflow their half; panels taller than the screen now scroll (bar on the right, or keyboard arrows).
- **v2.28** (04/12/2026) — Full navigation from the A164 physical keyboard: arrows/Enter/Tab/Esc on Home, sidebar and every panel.
- **v2.26** (04/12/2026) — Graphic boot screen: the function icons light up as each module starts, with the real boot phase shown.
- **v2.25** (04/12/2026) — **App-style icon home**: one coloured tile per function with live status; inside each function a slim icon sidebar (Home, functions, rotation, split view).
- **v2.24** (04/12/2026) — New home screen with 5 tappable tiles (portrait too).
- **v2.23** (04/12/2026) — Contest panel (WA7BNM calendar) removed. The Log's Contest mode stays.
- **v2.22** (04/12/2026) — **Rotator tracking over WiFi**: from the Satellites panel the full pass is sent to the rotator (/api/passload), with automatic WiFi switching radio ↔ rotator.
- **v2.21** (04/12/2026) — English translation completed: CW, Cluster, Satellites, Radar, Loop, Rotator, Contest, QMX.
- **v2.20** (04/12/2026) — **Italian / English** interface (round 1): language chosen on first start, then Settings → *Lingua / Language*.
- **v2.16** (04/12/2026) — DEMO satellite with data/polar view/track; all Loop memories visible.
- **v2.15** (04/12/2026) — Waterfall: Split, VFO A/B, A=B, other VFO / split TX.
- **v2.14** (04/12/2026) — IC-705 Waterfall rewritten: faster, 705/JTDX style, tap to tune, radio bar.
- **v2.13** (04/12/2026) — CW Assist from WiFi/microphone/USB with dedicated task, stable WiFi switching, PPA screen push, filterable POTA/SOTA spots.
- **v2.12** (03/12/2026) — 14 fixes from field testing; FT8 removed.
- **v2.11** (02/12/2026) — Loop and Rotator over WiFi/HTTP, Loop autotune with the 705 SWR.
- **v2.08-RTOS** (01–02/12/2026) — RTOS fork becomes the main branch.
- **v1.x** (up to 28/11/2026) — written before the Tab5 arrived: all modules ported from the Cardputer.

---

## Links
- Repository: https://github.com/PaoloIU1OLR/OLR-hamsuite-TAB5
- OTA install (M5Burner): https://burner.m5stack.com/5CTM9F
- YouTube channel: https://www.youtube.com/@iu1olr
  - [RIVOLUZIONE PORTATILE: Autotune Loop con M5Stack Tab5 e Icom 705](https://youtu.be/znwqM6CqEFM)
  - [CW INTELLIGENTE: decodifica avanzata con Icom 705, ESP32 e M5Stack Tab5](https://youtu.be/mSuMPE7Tlng)
