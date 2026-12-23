// Buschfunk – shared functions ("what the device can do"), used by display, keyboard,
// USB console and phone. Implemented in main.cpp.
#pragma once
#include <Arduino.h>
#include <string>
#include <bf_node.h>
#include "BuschMesh.h"

extern bf::Node* node;
extern BuschMesh* the_mesh;

// Send a message to everyone. false = not possible (not set up, empty, too long).
bool appSend(const std::string& text);

// Acknowledge a message ("read").
bool appAck(uint32_t id);
int appAckAll();

// Start the range test.
bool appPing();

// Radio log to USB and phone ("/log an", not saved)
void appSetRadioLog(bool on);
bool appRadioLogOn();

// Echo test ("/echotest"): ten probes 30 s apart, alternating with and without region if one is
// set. Ends by itself after five minutes. Each round is reported to USB/phone.
// false = not possible (a recording is running; it contains its own echo test).
bool appProbeStart();
void appProbeStop();
bool appProbeRunning();

// Recording for later analysis (see bf_record.h): one hour into a file on the device.
// false = not possible, `error` says why (German, for the user).
bool appRecordStart(std::string& error);
void appRecordStop();
bool appRecordRunning();
// true once after a recording ended (for the display); reason = why, in German
bool appRecordTakeEnded(std::string& reason);

// Settings were changed -> apply them to radio/logic.
void appApplySettings();

// Message to all connected screens (USB console, phone).
void appBroadcast(const std::string& line);

uint16_t appBatteryMilliVolts();
int appBatteryPercent();          // -1 = unknown
bool appRadioOk();
uint32_t appRecvErrors();         // packets the radio received with a wrong checksum since start

// Restart in about one second, so that a last reply still reaches USB and phone.
void appRequestRestart();

// Back to the state right after flashing: deletes messages, Bluetooth pairings (keyboards and
// phones), recordings and every setting made at runtime, then restarts. What household.h
// compiled in (name, password, frequency correction) applies again. Only the highest used
// message timestamp is kept (see Settings::factoryReset). Menu "Zurücksetzen", "/werkseinstellung ja".
void appFactoryReset();

// Device clock (seconds since 1970; set via /zeit or adopted from other houses)
mesh::RTCClock* appClock();
