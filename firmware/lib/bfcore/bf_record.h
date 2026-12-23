// Buschfunk – recording for later analysis (platform independent, testable on the PC)
//
// Started from the menu (or with /aufzeichnung start), the device writes everything worth
// knowing about the radio situation into a text file for one hour, e.g. while it stands on the
// roof without a PC: every heard and sent packet, an echo test (one probe every five minutes,
// alternating with and without region, see bf_probe.h) and a direct ping to the other houses
// once a minute. The probes are flood packets that every repeater sends on, hence the long
// interval; the ping is zero-hop and stays in direct range.
// Every 10 minutes and at the end a summary (/status, /diagnose) follows. Afterwards the device
// is plugged into the PC and the file is read with "/aufzeichnung lesen" (tools/bfcmd.py --fetch).
//
// This class only keeps the schedule and the bookkeeping; the firmware owns file and radio.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>

namespace bf {

class Recorder {
 public:
  static const uint32_t DURATION_MS = 60UL * 60 * 1000;   // ends by itself after one hour
  static const uint32_t SUMMARY_MS = 10UL * 60 * 1000;    // summary every 10 minutes
  static const uint32_t PROBE_INTERVAL_MS = 5UL * 60 * 1000;   // echo probe every five minutes (12 per hour)
  static const uint32_t PING_INTERVAL_MS = 60000;         // direct ping every minute
  static const uint32_t PING_DELAY_MS = 30000;            // first ping; keeps pings and probes 30 s apart
  static const uint32_t MAX_FILE_BYTES = 400UL * 1024;    // a file never grows beyond this
  static const size_t KEEP_FILES = 5;                     // recordings kept on the device (at most)

  enum class End : uint8_t { NONE = 0, TIME, STOPPED, FULL, WRITE_ERROR };

  void start(uint16_t number, uint32_t now_ms);
  void stop(End why);
  bool running() const { return _running; }
  uint16_t number() const { return _number; }
  End endReason() const { return _end; }

  uint32_t elapsedMs(uint32_t now_ms) const;
  uint32_t remainingMs(uint32_t now_ms) const;
  // The hour is over (call regularly; the caller then writes the end and calls stop(TIME))
  bool expired(uint32_t now_ms) const;
  // true once every SUMMARY_MS (not at the start)
  bool summaryDue(uint32_t now_ms);

  // Account for `bytes` more in the file. false = the file would exceed MAX_FILE_BYTES; the line
  // is not counted and the caller ends the recording with FULL. `reserve` keeps room for the end.
  bool account(size_t bytes, size_t reserve = 0);
  uint32_t bytes() const { return _bytes; }

  // Counters for the display, set by the firmware
  uint32_t packets = 0;      // packets heard since the start
  uint32_t echoes = 0;       // echoes of own packets since the start

 private:
  bool _running = false;
  uint16_t _number = 0;
  End _end = End::NONE;
  uint32_t _start_ms = 0, _next_summary_ms = 0, _bytes = 0;
};

// Time stamp at the beginning of each line, minutes:seconds since the start: "[07:05] "
std::string recordStamp(uint32_t elapsed_ms);

// File name of recording no. n on the device: "/rec-0007.txt"
std::string recordFileName(uint16_t number);
// Number from a file name ("rec-0007.txt" or "/rec-0007.txt"), 0 = not a recording
uint16_t recordFileNumber(const std::string& name);
// Number for the next recording: one more than the highest (1 if there is none)
uint16_t recordNextNumber(const std::vector<uint16_t>& existing);
// The oldest recordings (lowest numbers) to delete so that, with the new one, at most `keep` remain
std::vector<uint16_t> recordFilesToDelete(std::vector<uint16_t> existing, size_t keep);

// Line for the home screen, at most 24 characters (font 5x7 -> 120 px): "Aufz 42:10  P123  E4"
// (time left, packets heard, echoes)
std::string recordStatusLine(const Recorder& r, uint32_t now_ms);

// Why the recording ended, for the last line of the file
std::string recordEndText(Recorder::End why);

}  // namespace bf
