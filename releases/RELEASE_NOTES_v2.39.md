## OLR Suite Tab5 — v2.39

Application-only binary: copy `OLR_Suite_Tab5_v2.39.bin` to the SD card and install it with the **Launcher**.

### New and improved
- **CW Assist over USB cable:** the IC-705 audio now goes straight from the USB cable into the CW decoder. You no longer need the 705 WiFi for CW decoding, and the waterfall over USB runs smoothly.
- **Run-together words in the CW decoder:** words received without a gap are split into recognised pieces: CW keywords (CQ, DE, TU, 73, 5NN, POTA, SOTA…), callsigns and RST. Examples: `CQCQDEIU1OLR` → `CQ CQ DE IU1OLR`, `DEF5ROXF5ROX` → `DE F5ROX F5ROX`, `TU73` → `TU 73`. The rules are conservative: names, normal words, locators (JN35TB) and whole callsigns (IK2ABK, DL1ABC) stay intact.
- **Automatic CW Assist source:** microphone with no radio connected, USB when the 705 is connected by cable, WiFi when it is connected over WiFi. A manual choice is kept until the connection changes.
- **CW Assist tone** defaults to **Auto**.
- **Headphones:** the speaker is muted while headphones are plugged in and comes back on when you unplug them.
- **Brightness:** 5 more distinct levels (≈1, 10, 25, 55, 100%) with a much lower minimum, handy at night. The sun icon in the top bar shows the current level.
- **Magnetic Loop auto-tune rewritten:** it first finds resonance on band noise, using the S-meter and without transmitting, then fine-tunes on SWR with a short low-power carrier. It starts from the nearest stored memory and properly waits for the motor.
- **POTA/SOTA activation counter** (valid QSOs /10) in the top bar, Log and Home.
- **Clock from the internal RTC** at boot, so the time is right even without a network.
- On-screen USB diagnostics in CW Assist.
- Now built with **PlatformIO** (config in `platformio/`), needed to raise the USB descriptor limit for the IC-705 audio.

### Bug fixes
- Fixed the misleading "705 not connected" message in CW Assist when CAT over USB was working.
- Fixed USB audio not being detected behind the IC-705 internal USB hub.
- Fixed the USB audio stream delivering empty packets (0 samples).
- Fixed the reboot when unplugging the USB-A cable.
- Fixed CW transmission over the 705 WiFi access point.
- Fixed the brightness levels, which were too similar to each other.

### ⚠️ IC-705 users with a USB cable
Before using the USB connection, set these two items to **OFF** on the radio:
- **SET > Function > Charging (Power ON)**
- **SET > Function > USB Power Input (Phone, Tablet, PC)**

If they are left ON, the IC-705 charges its battery from the Tab5. This raises the receive noise floor so much that signals disappear, and it can also make the Tab5 reboot when the cable is plugged in.

---
YouTube: https://youtube.com/@iu1olr
