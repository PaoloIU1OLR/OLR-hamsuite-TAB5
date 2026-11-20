#include "keyboard.h"
#include <M5Unified.h>
#include <M5UnitUnified.h>
#include <M5UnitUnifiedKEYBOARD.h>
#include <M5HAL.hpp>
#include <M5Utility.h>

// Modalita' HID: la tastiera riporta i keycode USB HID standard (Usage ID),
// documentati universalmente - a differenza delle coordinate riga/colonna
// di modalita' Normal, specifiche del layout fisico dell'A164.
namespace HidUsage {
  constexpr uint8_t ENTER     = 0x28;
  constexpr uint8_t ESC       = 0x29;
  constexpr uint8_t BACKSPACE = 0x2A;
  constexpr uint8_t TAB       = 0x2B;
  constexpr uint8_t RIGHT     = 0x4F;
  constexpr uint8_t LEFT      = 0x50;
  constexpr uint8_t DOWN      = 0x51;
  constexpr uint8_t UP        = 0x52;
  constexpr uint8_t A = 0x04; // A..Z = 0x04..0x1D
  constexpr uint8_t Z = 0x1D;
  constexpr uint8_t K1 = 0x1E; // 1..9,0 = 0x1E..0x27
  constexpr uint8_t K0 = 0x27;
  constexpr uint8_t SPACE = 0x2C;
}

static char hidToChar(uint8_t keycode, uint8_t modifier) {
  bool shift = modifier & 0x22; // left/right shift nel byte modifier standard HID
  if (keycode >= HidUsage::A && keycode <= HidUsage::Z) {
    char c = 'a' + (keycode - HidUsage::A);
    return shift ? toupper(c) : c;
  }
  if (keycode >= HidUsage::K1 && keycode < HidUsage::K0) {
    return '1' + (keycode - HidUsage::K1);
  }
  if (keycode == HidUsage::K0) return '0';
  if (keycode == HidUsage::SPACE) return ' ';
  return 0; // simboli/punteggiatura: da completare quando servira' (TODO)
}

Tab5Keyboard Keyboard5;

static m5::unit::UnitUnified Units;
static m5::unit::UnitTab5Keyboard unit;

bool Tab5Keyboard::begin() {
  Wire.end();
  Wire.begin(0 /*SDA G0*/, 1 /*SCL G1*/, unit.component_config().clock);

  auto cfg = unit.config();
  cfg.mode = m5::unit::tab5_keyboard::Mode::HID;
  unit.config(cfg);

  if (!Units.add(unit, Wire) || !Units.begin()) {
    present_ = false;
    return false;
  }

  present_ = true;
  return true;
}

void Tab5Keyboard::update() {
  if (!present_) return;
  Units.update();
}

bool Tab5Keyboard::hasEvent() {
  if (!present_) return false;
  return !unit.empty();
}

KeyEvent Tab5Keyboard::nextEvent() {
  KeyEvent out;
  if (!present_ || unit.empty()) return out;

  auto evt = unit.oldest();
  unit.discard();

  if (evt.type != m5::unit::tab5_keyboard::EventType::Hid) return out;
  uint8_t kc = evt.hid.keycode;

  switch (kc) {
    case HidUsage::UP:        out.action = KeyAction::Up; return out;
    case HidUsage::DOWN:      out.action = KeyAction::Down; return out;
    case HidUsage::LEFT:      out.action = KeyAction::Left; return out;
    case HidUsage::RIGHT:     out.action = KeyAction::Right; return out;
    case HidUsage::ENTER:     out.action = KeyAction::Enter; return out;
    case HidUsage::BACKSPACE: out.action = KeyAction::Backspace; return out;
    case HidUsage::ESC:       out.action = KeyAction::Esc; return out;
    case HidUsage::TAB:       out.action = KeyAction::Tab; return out;
    default: break;
  }

  if (textMode_) {
    char c = hidToChar(kc, evt.modifier);
    if (c) {
      out.action = KeyAction::Char;
      out.ch = c;
    }
  }
  return out;
}

void Tab5Keyboard::setTextEntryMode(bool enabled) {
  textMode_ = enabled;
}
