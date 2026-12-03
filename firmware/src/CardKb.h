// Buschfunk – optional wired keyboard "CardKB" (M5Stack, I2C address 0x5F)
//
// Small thumb keyboard without battery and without pairing. Detected automatically
// when connected to the pins given in platformio.ini (default: SDA=41, SCL=42).
#pragma once
#include <Arduino.h>
#include <bf_keymap.h>

namespace cardkb {
void begin();
bool present();
// Returns true and fills `ev` when a key was pressed.
bool poll(uint32_t now, bf::KeyEvent& ev);
}
