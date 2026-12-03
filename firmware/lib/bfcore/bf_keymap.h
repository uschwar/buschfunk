// Buschfunk – keyboard: HID key codes -> text (platform independent, testable on the PC)
//
// A Bluetooth keyboard only reports "key no. X is pressed" (USB HID usage codes).
// Which character that produces depends on the keyboard layout – the firmware has to know it.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <vector>

namespace bf {

enum class Layout : uint8_t { DE = 0, US = 1, CH = 2 };   // CH = Swiss German (QWERTZ)

enum class Key : uint8_t {
  NONE = 0,
  TEXT,       // printable character, stored in KeyEvent::utf8
  ENTER,
  BACKSPACE,
  ESCAPE,
  UP,
  DOWN,
  LEFT,
  RIGHT,
  DEL,
  TAB,
  F1,         // help
};

struct KeyEvent {
  Key key = Key::NONE;
  char utf8[5] = {0};   // only for Key::TEXT (null-terminated)
};

// HID modifier bits (byte 0 of the boot keyboard report)
enum : uint8_t {
  MOD_LCTRL = 0x01, MOD_LSHIFT = 0x02, MOD_LALT = 0x04, MOD_LGUI = 0x08,
  MOD_RCTRL = 0x10, MOD_RSHIFT = 0x20, MOD_RALT = 0x40, MOD_RGUI = 0x80,
};

// Translates a single key code. caps = caps lock active.
KeyEvent translateKey(uint8_t usage, uint8_t mods, bool caps, Layout layout);

// Tracks the keyboard state across reports:
// detects newly pressed keys, caps lock and key repeat.
class HidKeyboard {
 public:
  explicit HidKeyboard(Layout layout = Layout::DE) : _layout(layout) {}

  void setLayout(Layout layout) { _layout = layout; }
  Layout layout() const { return _layout; }

  // Processes an 8-byte report [mods, reserved, key1..key6].
  // New key presses are appended to `out`.
  void onReport(const uint8_t* data, size_t len, uint32_t now_ms, std::vector<KeyEvent>& out);

  // Call regularly: generates repeats for held keys.
  void tick(uint32_t now_ms, std::vector<KeyEvent>& out);

  // Call on disconnect (otherwise a key gets "stuck").
  void reset();

  static const uint32_t REPEAT_DELAY_MS = 500;
  static const uint32_t REPEAT_RATE_MS = 70;

 private:
  Layout _layout;
  uint8_t _prev[6] = {0};
  uint8_t _mods = 0;
  bool _caps = false;
  uint8_t _repeat_key = 0;
  uint32_t _repeat_at = 0;
};

}  // namespace bf
