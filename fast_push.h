// fast_push.h - 03/12/2026: invio del fotogramma allo schermo con il PPA
// (Pixel Processing Accelerator) dell'ESP32-P4 invece che con la CPU.
//
// Perche': misurato sul Tab5 con i tempi per fase di loop() - canvas.pushSprite()
// impiegava ~750 ms a ogni giro (su ~1100 ms totali). Il pannello del Tab5 e'
// nativamente verticale (720x1280); con lo schermo in orizzontale M5GFX deve
// ruotare via software tutti i 921.600 pixel del canvas mentre li copia nel
// framebuffer in PSRAM, e la scrittura "a colonne" in PSRAM e' lentissima
// (lo stesso problema e la stessa soluzione descritti per il Tab5 da espp,
// PR #675 "use the PPA for faster refresh and display rotation", e dalla
// libreria LGFX_PPA di tobozo per M5GFX).
// Qui il PPA ruota e copia il canvas direttamente nel framebuffer del pannello
// in un'unica operazione hardware. Se qualcosa non va (driver non disponibile,
// framebuffer non trovato, errore del PPA) si torna da soli e per sempre al
// vecchio canvas.pushSprite(), con una riga sul monitor seriale.
//
// *** DA VERIFICARE SUL TAB5 VERO ***: orientamento e colori. Se l'immagine
// esce ruotata/specchiata o con i colori sbagliati, mettere OLR_PPA_PUSH a 0
// nel .ino (torna il comportamento di prima) e segnalarlo.
#pragma once
#include <M5Unified.h>
#include <sdkconfig.h>

#if defined(CONFIG_IDF_TARGET_ESP32P4) && __has_include(<lgfx/v1/platforms/esp32p4/Panel_DSI.hpp>) && __has_include("driver/ppa.h")
  #include <lgfx/v1/platforms/esp32p4/Panel_DSI.hpp>
  extern "C" {
    #include "driver/ppa.h"
    #include "esp_cache.h"
  }
  #define FASTPUSH_AVAILABLE 1
#else
  #define FASTPUSH_AVAILABLE 0
#endif

namespace FastPush {

#if FASTPUSH_AVAILABLE
static ppa_client_handle_t s_client = nullptr;
static bool s_failed = false;
static bool s_logged = false;

static bool fail(const char *why, int code = 0) {
  s_failed = true;
  Serial.printf("[ppa] disattivato (%s, %d): si torna a pushSprite()\n", why, code);
  return false;
}

static ppa_srm_rotation_angle_t angleFromLgfxRotation(uint8_t r) {
  // come LGFX_PPA: le rotazioni del PPA sono antiorarie, quelle di LGFX orarie
  switch ((4 - (r & 3)) & 3) {
    case 1: return PPA_SRM_ROTATION_ANGLE_90;
    case 2: return PPA_SRM_ROTATION_ANGLE_180;
    case 3: return PPA_SRM_ROTATION_ANGLE_270;
    default: return PPA_SRM_ROTATION_ANGLE_0;
  }
}

// true = fotogramma inviato col PPA; false = il chiamante deve fare pushSprite()
static bool push(M5Canvas &c) {
  if (s_failed) return false;
  void *src = c.getBuffer();
  if (!src) return false;
  if ((uint8_t) c.getColorDepth() != 16) return fail("canvas non a 16 bit", (uint8_t) c.getColorDepth());
  if (c.width() != M5.Display.width() || c.height() != M5.Display.height()) return false;   // es. durante un cambio di rotazione

  auto *panel = (m5gfx::Panel_DSI *) M5.Display.getPanel();
  if (!panel) return fail("pannello assente");
  void *fb = panel->config_detail().buffer;
  if (!fb) return fail("framebuffer non trovato");

  int bpp = ((uint8_t) M5.Display.getColorDepth()) / 8;
  if (bpp != 2 && bpp != 3) return fail("profondita' colore schermo", bpp * 8);

  uint8_t r = M5.Display.getRotation() & 3;
  uint32_t W = c.width(), H = c.height();
  uint32_t nW = (r & 1) ? H : W, nH = (r & 1) ? W : H;   // dimensioni native del framebuffer
  uint32_t fbSize = nW * nH * bpp;

  if (!s_client) {
    ppa_client_config_t cc = {};
    cc.oper_type = PPA_OPERATION_SRM;
    cc.max_pending_trans_num = 1;
    cc.data_burst_length = PPA_DATA_BURST_LENGTH_64;   // burst piu' corti: niente "fame" della scansione DSI
    esp_err_t e = ppa_register_client(&cc, &s_client);
    if (e != ESP_OK) { s_client = nullptr; return fail("ppa_register_client", e); }
    // eventuali righe del framebuffer ancora "sporche" in cache (scritte da
    // M5GFX prima, es. la schermata d'avvio) vanno scritte in memoria ora,
    // altrimenti potrebbero sovrascrivere piu' tardi quel che scrive il PPA
    esp_cache_msync(fb, fbSize, ESP_CACHE_MSYNC_FLAG_DIR_C2M | ESP_CACHE_MSYNC_FLAG_UNALIGNED);
  }

  ppa_srm_oper_config_t op = {};
  op.in.buffer = src;
  op.in.pic_w = W;
  op.in.pic_h = H;
  op.in.block_w = W;
  op.in.block_h = H;
  op.in.block_offset_x = 0;
  op.in.block_offset_y = 0;
  op.in.srm_cm = PPA_SRM_COLOR_MODE_RGB565;
  op.out.buffer = fb;
  op.out.buffer_size = fbSize;
  op.out.pic_w = nW;
  op.out.pic_h = nH;
  op.out.block_offset_x = 0;
  op.out.block_offset_y = 0;
  op.out.srm_cm = (bpp == 3) ? PPA_SRM_COLOR_MODE_RGB888 : PPA_SRM_COLOR_MODE_RGB565;
  op.rotation_angle = angleFromLgfxRotation(r);
  op.scale_x = 1.0f;
  op.scale_y = 1.0f;
  op.mirror_x = false;
  op.mirror_y = false;
  op.rgb_swap = false;
  op.byte_swap = true;   // i canvas LGFX a 16 bit tengono i byte invertiti (come LGFX_PPA verso un pannello)
  op.alpha_update_mode = PPA_ALPHA_NO_CHANGE;
  op.mode = PPA_TRANS_MODE_BLOCKING;

  esp_err_t e = ppa_do_scale_rotate_mirror(s_client, &op);
  if (e != ESP_OK) return fail("ppa_do_scale_rotate_mirror", e);
  if (!s_logged) {
    s_logged = true;
    Serial.printf("[ppa] attivo: canvas %ux%u -> framebuffer %ux%u, %d bit, rotazione %u\n",
                  (unsigned) W, (unsigned) H, (unsigned) nW, (unsigned) nH, bpp * 8, (unsigned) r);
  }
  return true;
}
#else
static bool push(M5Canvas &) { return false; }
#endif

} // namespace FastPush
