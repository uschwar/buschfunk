// Buschfunk – recording file in flash (LittleFS) and reading it back over USB
//
// The schedule and bookkeeping live in bf::Recorder (lib/bfcore/bf_record.h); this module owns
// the files. Lines are collected in RAM and written to flash from the main loop every few
// seconds, so a power cut loses at most the last few seconds. Reading a file back ("dump")
// also happens piece by piece in the main loop, so the watchdog never fires.
#pragma once
#include <Arduino.h>
#include <string>
#include <vector>
#include <bf_record.h>
#include "Console.h"

namespace recording {

// Mount the file system (formats it on first use). Call once in setup().
void begin();
bool available();                 // file system mounted

// Start a new file: deletes the oldest recordings first (see bf::Recorder::KEEP_FILES).
// false = not possible; `error` says why (German, for the user).
bool start(uint32_t now_ms, std::string& error);
// Write the remaining buffer and close. The caller writes its closing lines before this.
void stop(bf::Recorder::End why);
bool running();
bf::Recorder& state();

// Add one line (time stamp is put in front). Ignored when not running. When the file is full the
// recording ends by itself (fullPending() turns true; the caller writes the end and calls stop).
void line(const std::string& text);
// One line that must still go in even if the file is nearly full (summary and end)
void lineForced(const std::string& text);
bool fullPending();

// Call every loop: writes buffered lines to flash, continues a running dump.
void loop(uint32_t now_ms);

// List the recordings on the device (number, size)
void list(const console::Reply& out);
// Read a recording back over USB, framed by start/end lines. number 0 = the newest.
// all = every recording, oldest first. false = no such recording (error in `error`).
bool dump(uint16_t number, bool all, std::string& error);
bool dumping();                   // other USB output is held back meanwhile
// Delete all recordings (not while one is running). Returns the number deleted.
int deleteAll();

}  // namespace recording
