// Buschfunk – Bluetooth Low Energy
//
// Two roles at the same time:
//  1. "Central": connects to a BLE keyboard (HID over GATT) and reads key presses.
//  2. "Peripheral": offers the phone a serial text channel (Nordic UART Service, NUS).
//
// All Bluetooth procedures run in their own tasks. The main loop only collects results
// through the poll…() functions and is never blocked.
#pragma once
#include <Arduino.h>
#include <string>

namespace blelink {

enum class Event : uint8_t {
  NONE = 0,
  KEYBOARD_CONNECTED,
  KEYBOARD_DISCONNECTED,
  KEYBOARD_PAIR_FAILED,
  PHONE_CONNECTED,
  PHONE_DISCONNECTED,
};

void begin(const std::string& device_name);
void loop(uint32_t now);

bool keyboardConnected();
// A keyboard is connected or at least paired (it reconnects by itself when switched on).
bool keyboardKnown();

// For the pairing screen: is a keyboard being connected right now, and its advertised name
enum class KeyboardState : uint8_t { SEARCHING, CONNECTING, CONNECTED };
KeyboardState keyboardState(std::string& name);
bool phoneConnected();

// Is a pairing in progress for which a code must be shown?
bool pairingActive(uint32_t& code, bool& is_keyboard);

Event pollEvent();
bool pollKeyReport(uint8_t report[8]);
bool pollPhoneLine(std::string& line);

void phoneSend(const std::string& line);

void forgetKeyboards();   // delete keyboard pairings (to pair a new keyboard)

// "/tastatur suchen": for 60 s every Bluetooth device seen is reported once (pollDebugLine),
// with the reason why it would or would not be paired. Steps of a keyboard connection
// (connect, pairing, HID) are always reported.
void startKeyboardSearch();
bool pollDebugLine(std::string& line);
void forgetAll();         // delete all pairings (keyboards and phones)

}  // namespace blelink
