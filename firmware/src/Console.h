// Buschfunk – text console (USB cable and phone use the same commands)
//
// A normal line is sent as a message. Lines starting with "/" are commands.
#pragma once
#include <Arduino.h>
#include <string>
#include <functional>

namespace console {

typedef std::function<void(const std::string&)> Reply;

// Processes one input line; replies go to `reply`.
void handleLine(const std::string& line, const Reply& reply);

// Reads characters from the USB port (with echo, so any terminal program works). Called on every
// pass of the main loop; also continues a "/bild" output that is in progress.
void pollSerial();

void printWelcome(const Reply& reply);

// Settings and radio state (/status) and who the device hears (/diagnose); also used by the recording
void status(const Reply& out);
void diagnose(const Reply& out);

}  // namespace console
