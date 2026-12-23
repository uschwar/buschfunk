#include "CardKb.h"
#include <Wire.h>

#ifndef BF_CARDKB_SDA
  #define BF_CARDKB_SDA 41
#endif
#ifndef BF_CARDKB_SCL
  #define BF_CARDKB_SCL 42
#endif
#define CARDKB_ADDR 0x5F

namespace cardkb {

static bool enabled = false;
static bool found = false;
static uint32_t next_probe = 0;
static uint32_t next_poll = 0;

void begin() {
  if (BF_CARDKB_SDA < 0 || BF_CARDKB_SCL < 0) return;
  // Second I2C bus so that a fault on the keyboard does not affect the display.
  enabled = Wire1.begin(BF_CARDKB_SDA, BF_CARDKB_SCL, 100000U);
  if (enabled) Wire1.setTimeOut(20);
}

bool present() { return found; }

static bool probe() {
  Wire1.beginTransmission(CARDKB_ADDR);
  return Wire1.endTransmission() == 0;
}

bool poll(uint32_t now, bf::KeyEvent& ev) {
  if (!enabled) return false;
  if (!found) {
    if ((int32_t)(now - next_probe) < 0) return false;
    next_probe = now + 5000;         // check every 5 s whether a keyboard was plugged in
    found = probe();
    return false;
  }
  if ((int32_t)(now - next_poll) < 0) return false;
  next_poll = now + 25;

  if (Wire1.requestFrom(CARDKB_ADDR, 1) != 1) {
    found = false;                   // unplugged
    next_probe = now + 2000;
    return false;
  }
  int c = Wire1.read();
  if (c <= 0) return false;

  ev = bf::KeyEvent();
  switch (c) {
    case 0x0D: ev.key = bf::Key::ENTER; return true;
    case 0x08: ev.key = bf::Key::BACKSPACE; return true;
    case 0x1B: ev.key = bf::Key::ESCAPE; return true;
    case 0x09: ev.key = bf::Key::TAB; return true;
    case 0xB4: ev.key = bf::Key::LEFT; return true;
    case 0xB5: ev.key = bf::Key::UP; return true;
    case 0xB6: ev.key = bf::Key::DOWN; return true;
    case 0xB7: ev.key = bf::Key::RIGHT; return true;
    default: break;
  }
  if (c >= 0x20 && c <= 0x7E) {
    ev.key = bf::Key::TEXT;
    ev.utf8[0] = (char)c;
    ev.utf8[1] = 0;
    return true;
  }
  return false;
}

}  // namespace cardkb
