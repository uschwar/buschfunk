#include "bf_record.h"
#include <stdio.h>
#include <stdlib.h>
#include <algorithm>
#include "bf_time.h"

namespace bf {

void Recorder::start(uint16_t number, uint32_t now_ms) {
  *this = Recorder();
  _running = true;
  _number = number;
  _start_ms = now_ms;
  _next_summary_ms = now_ms + SUMMARY_MS;
}

void Recorder::stop(End why) {
  if (!_running) return;
  _running = false;
  _end = why;
}

uint32_t Recorder::elapsedMs(uint32_t now_ms) const {
  return _running ? bf::elapsedMs(now_ms, _start_ms) : 0;
}

uint32_t Recorder::remainingMs(uint32_t now_ms) const {
  if (!_running) return 0;
  uint32_t used = bf::elapsedMs(now_ms, _start_ms);
  return used >= DURATION_MS ? 0 : DURATION_MS - used;
}

bool Recorder::expired(uint32_t now_ms) const {
  return _running && bf::elapsedMs(now_ms, _start_ms) >= DURATION_MS;
}

bool Recorder::summaryDue(uint32_t now_ms) {
  if (!_running || !reached(now_ms, _next_summary_ms)) return false;
  _next_summary_ms += SUMMARY_MS;
  return true;
}

bool Recorder::account(size_t bytes, size_t reserve) {
  if ((uint64_t)_bytes + bytes + reserve > MAX_FILE_BYTES) return false;
  _bytes += (uint32_t)bytes;
  return true;
}

// ---------------------------------------------------------------------------
std::string recordStamp(uint32_t elapsed_ms) {
  uint32_t s = elapsed_ms / 1000;
  char buf[16];
  snprintf(buf, sizeof(buf), "[%02lu:%02lu] ", (unsigned long)(s / 60), (unsigned long)(s % 60));
  return buf;
}

std::string recordFileName(uint16_t number) {
  char buf[20];
  snprintf(buf, sizeof(buf), "/rec-%04u.txt", (unsigned)number);
  return buf;
}

uint16_t recordFileNumber(const std::string& name) {
  std::string n = (!name.empty() && name[0] == '/') ? name.substr(1) : name;
  if (n.size() < 9 || n.compare(0, 4, "rec-") != 0 || n.compare(n.size() - 4, 4, ".txt") != 0) return 0;
  std::string digits = n.substr(4, n.size() - 8);
  if (digits.empty() || digits.size() > 5) return 0;
  for (char c : digits) if (c < '0' || c > '9') return 0;
  unsigned long v = strtoul(digits.c_str(), nullptr, 10);
  return (v == 0 || v > 65535) ? 0 : (uint16_t)v;
}

uint16_t recordNextNumber(const std::vector<uint16_t>& existing) {
  uint16_t hi = 0;
  for (uint16_t n : existing) hi = std::max(hi, n);
  return hi == 65535 ? 65535 : (uint16_t)(hi + 1);
}

std::vector<uint16_t> recordFilesToDelete(std::vector<uint16_t> existing, size_t keep) {
  std::sort(existing.begin(), existing.end());
  std::vector<uint16_t> out;
  size_t remain = existing.size();
  for (uint16_t n : existing) {
    if (remain + 1 <= keep) break;   // +1: the new recording
    out.push_back(n);
    remain--;
  }
  return out;
}

std::string recordStatusLine(const Recorder& r, uint32_t now_ms) {
  uint32_t s = (r.remainingMs(now_ms) + 999) / 1000;
  char buf[40];
  snprintf(buf, sizeof(buf), "Aufz %02lu:%02lu  P%lu  E%lu", (unsigned long)(s / 60), (unsigned long)(s % 60),
           (unsigned long)(r.packets > 99999 ? 99999 : r.packets), (unsigned long)(r.echoes > 999 ? 999 : r.echoes));
  return buf;
}

std::string recordEndText(Recorder::End why) {
  switch (why) {
    case Recorder::End::TIME: return "nach 60 Minuten";
    case Recorder::End::STOPPED: return "von Hand beendet";
    case Recorder::End::FULL: return "Datei voll";
    case Recorder::End::WRITE_ERROR: return "Schreibfehler";
    case Recorder::End::NONE: break;
  }
  return "";
}

}  // namespace bf
