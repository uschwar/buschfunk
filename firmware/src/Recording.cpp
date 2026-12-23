#include "Recording.h"
#include <LittleFS.h>
#include <algorithm>
#include <bf_time.h>

namespace recording {

static const uint32_t FLUSH_INTERVAL_MS = 5000;   // write buffered lines at least this often
static const size_t FLUSH_BYTES = 2048;           // ... or when this much has piled up
static const size_t END_RESERVE = 8192;           // room kept for the summary at the end
static const size_t FREE_MARGIN = 32 * 1024;      // file system needs some free blocks

static bool mounted = false;
static bf::Recorder rec;
static std::string path;
static std::string buffer;
static uint32_t last_flush = 0;
static bool full_pending = false;

// dump state
static bool dump_active = false;
static std::vector<uint16_t> dump_queue;
static File dump_file;
static uint16_t dump_no = 0;
static bool dump_at_line_start = true;

void begin() {
  // "spiffs" is the data partition of the default partition tables; LittleFS uses it as well.
  mounted = LittleFS.begin(true);
}

bool available() { return mounted; }
bool running() { return rec.running(); }
bf::Recorder& state() { return rec; }
bool fullPending() { return full_pending; }
bool dumping() { return dump_active; }

static std::vector<uint16_t> existing() {
  std::vector<uint16_t> v;
  if (!mounted) return v;
  File root = LittleFS.open("/");
  if (!root) return v;
  for (File f = root.openNextFile(); f; f = root.openNextFile()) {
    uint16_t n = bf::recordFileNumber(f.name());
    if (n != 0) v.push_back(n);
  }
  std::sort(v.begin(), v.end());
  return v;
}

static size_t fileSize(uint16_t n) {
  File f = LittleFS.open(bf::recordFileName(n).c_str(), "r");
  size_t s = f ? f.size() : 0;
  if (f) f.close();
  return s;
}

static size_t freeBytes() {
  size_t total = LittleFS.totalBytes(), used = LittleFS.usedBytes();
  return used >= total ? 0 : total - used;
}

static bool flush() {
  if (buffer.empty()) return true;
  File f = LittleFS.open(path.c_str(), FILE_APPEND);
  if (!f) return false;
  size_t n = f.write((const uint8_t*)buffer.data(), buffer.size());
  f.close();   // close commits the data: a power cut afterwards loses nothing
  bool ok = n == buffer.size();
  buffer.clear();
  return ok;
}

bool start(uint32_t now_ms, std::string& error) {
  if (rec.running()) { error = "Es läuft schon eine Aufzeichnung."; return false; }
  if (dump_active) { error = "Zuerst das Auslesen abwarten."; return false; }
  if (!mounted) { error = "Dateispeicher nicht verfügbar."; return false; }

  std::vector<uint16_t> files = existing();
  uint16_t number = bf::recordNextNumber(files);
  // keep at most KEEP_FILES (with the new one), and enough room for a full file
  for (uint16_t old : bf::recordFilesToDelete(files, bf::Recorder::KEEP_FILES)) {
    LittleFS.remove(bf::recordFileName(old).c_str());
    files.erase(std::find(files.begin(), files.end(), old));
  }
  while (!files.empty() && freeBytes() < bf::Recorder::MAX_FILE_BYTES + FREE_MARGIN) {
    LittleFS.remove(bf::recordFileName(files.front()).c_str());
    files.erase(files.begin());
  }
  if (freeBytes() < bf::Recorder::MAX_FILE_BYTES + FREE_MARGIN) {
    error = "Dateispeicher voll.";
    return false;
  }

  path = bf::recordFileName(number);
  File f = LittleFS.open(path.c_str(), FILE_WRITE);
  if (!f) { error = "Datei lässt sich nicht anlegen."; return false; }
  f.close();
  buffer.clear();
  full_pending = false;
  rec.start(number, now_ms);
  last_flush = now_ms;
  return true;
}

static void add(const std::string& text, bool forced) {
  if (!rec.running()) return;
  std::string l = bf::recordStamp(rec.elapsedMs(millis())) + text + "\n";
  if (full_pending && !forced) return;
  // normal lines leave END_RESERVE free for the summary at the end
  if (!rec.account(l.size(), forced ? 0 : END_RESERVE)) {
    if (!forced) full_pending = true;
    return;
  }
  buffer += l;
}

void line(const std::string& text) { add(text, false); }
void lineForced(const std::string& text) { add(text, true); }

void stop(bf::Recorder::End why) {
  if (!rec.running()) return;
  flush();
  rec.stop(why);
  full_pending = false;
}

// ---------------------------------------------------------------------------
void list(const console::Reply& out) {
  if (!mounted) { out("-- Dateispeicher nicht verfügbar."); return; }
  std::vector<uint16_t> files = existing();
  if (files.empty()) out("-- Keine Aufzeichnungen auf dem Gerät.");
  for (uint16_t n : files) {
    std::string mark = (rec.running() && n == rec.number()) ? "  (läuft)" : "";
    out("-- Aufzeichnung " + std::to_string(n) + ": " + std::to_string(fileSize(n) / 1024) + " kB" + mark);
  }
  out("-- Speicher frei: " + std::to_string(freeBytes() / 1024) + " kB");
}

static bool openNextDump() {
  while (!dump_queue.empty()) {
    dump_no = dump_queue.front();
    dump_queue.erase(dump_queue.begin());
    dump_file = LittleFS.open(bf::recordFileName(dump_no).c_str(), "r");
    if (!dump_file) continue;
    Serial.printf("-- Aufzeichnung %u Anfang (%u Byte)\n", (unsigned)dump_no, (unsigned)dump_file.size());
    dump_at_line_start = true;
    return true;
  }
  return false;
}

bool dump(uint16_t number, bool all, std::string& error) {
  if (rec.running()) { error = "Zuerst die Aufzeichnung beenden."; return false; }
  if (dump_active) { error = "Das Auslesen läuft schon."; return false; }
  std::vector<uint16_t> files = existing();
  if (files.empty()) { error = "Keine Aufzeichnungen auf dem Gerät."; return false; }
  dump_queue.clear();
  if (all) {
    dump_queue = files;
  } else {
    if (number == 0) number = files.back();
    if (std::find(files.begin(), files.end(), number) == files.end()) {
      error = "Aufzeichnung " + std::to_string(number) + " gibt es nicht. /aufzeichnung liste";
      return false;
    }
    dump_queue.push_back(number);
  }
  dump_active = openNextDump();
  if (!dump_active) error = "Datei lässt sich nicht lesen.";
  return dump_active;
}

static void dumpLoop() {
  // Only as much as the USB serial buffer takes right now: never blocks the main loop.
  int room = Serial.availableForWrite();
  if (room <= 0) return;
  uint8_t chunk[256];
  size_t want = std::min((size_t)room, sizeof(chunk));
  size_t n = dump_file.read(chunk, want);
  if (n > 0) {
    Serial.write(chunk, n);
    dump_at_line_start = chunk[n - 1] == '\n';
    return;
  }
  dump_file.close();
  if (!dump_at_line_start) Serial.println();
  Serial.printf("-- Aufzeichnung %u Ende\n", (unsigned)dump_no);
  dump_active = openNextDump();
}

int deleteAll() {
  if (rec.running() || dump_active || !mounted) return 0;
  int n = 0;
  for (uint16_t f : existing()) {
    if (LittleFS.remove(bf::recordFileName(f).c_str())) n++;
  }
  return n;
}

void loop(uint32_t now_ms) {
  if (dump_active) dumpLoop();
  if (!rec.running()) return;
  if (buffer.size() >= FLUSH_BYTES || (!buffer.empty() && bf::elapsedMs(now_ms, last_flush) >= FLUSH_INTERVAL_MS)) {
    last_flush = now_ms;
    if (!flush()) rec.stop(bf::Recorder::End::WRITE_ERROR);
  }
}

}  // namespace recording
