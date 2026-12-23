// Buschfunk – debounced push button with short and long press (platform independent)
//
// update() is called on every pass of the main loop with the raw state of the button
// (true = pressed). It reports SHORT when a press ends before LONG_PRESS_MS, and LONG once
// while the button is held that long (the release that follows reports nothing).
#pragma once
#include <stdint.h>
#include "bf_time.h"

namespace bf {

enum class Press { NONE, SHORT, LONG };

class Button {
 public:
  static const uint32_t DEBOUNCE_MS = 30;
  static const uint32_t LONG_PRESS_MS = 800;

  Press update(bool raw, uint32_t now) {
    if (raw != _raw_last) {
      _raw_last = raw;
      _last_change = now;
    }
    if (elapsedMs(now, _last_change) < DEBOUNCE_MS) return Press::NONE;

    if (raw && !_down) {              // pressed
      _down = true;
      _long_fired = false;
      _since = now;
    } else if (raw && _down) {        // being held
      if (!_long_fired && elapsedMs(now, _since) >= LONG_PRESS_MS) {
        _long_fired = true;
        return Press::LONG;
      }
    } else if (!raw && _down) {       // released
      _down = false;
      if (!_long_fired) return Press::SHORT;
    }
    return Press::NONE;
  }

  bool down() const { return _down; }

 private:
  bool _down = false;
  bool _long_fired = false;
  bool _raw_last = false;
  uint32_t _since = 0;
  uint32_t _last_change = 0;
};

}  // namespace bf
