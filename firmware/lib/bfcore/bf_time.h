// Buschfunk – millisecond time helpers (platform independent, testable on the PC)
//
// The main loop reads millis() once per pass and hands that `now` to every module. Event
// handlers (key press, BLE callback, radio receive) may stamp their own, slightly LATER
// millis(). A plain `now - stamp` then wraps around to ~4·10⁹ and every timeout fires at once.
// These helpers treat a stamp from the "future" as "just now" and also work across the
// millis() overflow after 49.7 days.
#pragma once
#include <stdint.h>

namespace bf {

// A stamp at most this far after `now` counts as "just now".
const uint32_t FUTURE_TOLERANCE_MS = 60000;

// Milliseconds since `since` (up to 49.7 days); 0 if `since` lies slightly after `now`.
inline uint32_t elapsedMs(uint32_t now_ms, uint32_t since_ms) {
  uint32_t d = now_ms - since_ms;
  return d > 0xFFFFFFFFu - FUTURE_TOLERANCE_MS ? 0 : d;
}

// true once `due_ms` has been reached.
inline bool reached(uint32_t now_ms, uint32_t due_ms) {
  return (int32_t)(now_ms - due_ms) >= 0;
}

}  // namespace bf
