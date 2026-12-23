// =============================================================================
//  Buschfunk – off-grid message pager for several households
//
//  Hardware:  Heltec WiFi LoRa 32 V2 (ESP32 + SX1276 + OLED); also V3 and V4
//  Network:   MeshCore (https://github.com/meshcore-dev/MeshCore), private group channel
//
//  This file wires the building blocks together:
//    Settings   – settings in flash
//    BuschMesh  – radio (MeshCore)
//    bf::Node   – message logic (receipts, retries)
//    Ui         – display, button, alarm
//    BleLink    – Bluetooth keyboard and phone
//    Console    – text commands via USB and phone
//    Recording  – one-hour recording into a file (bf::Recorder), read back over USB
// =============================================================================
#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <esp_random.h>
#include <Mesh.h>
#include <helpers/ArduinoHelpers.h>
#include <helpers/StaticPoolPacketManager.h>
#include <helpers/SimpleMeshTables.h>
#include <target.h>          // MeshCore board definition: board, radio_driver, rtc_clock, radio_init()

#include <bf_text.h>
#include <bf_time.h>
#include <bf_keymap.h>
#include <bf_node.h>
#include <bf_probe.h>
#include <bf_range.h>
#include <bf_record.h>
#include <bf_freq.h>
#include <time.h>
#include <type_traits>

#include "App.h"
#include "Settings.h"
#include "BuschMesh.h"
#include "Ui.h"
#include "Buzzer.h"
#include "BleLink.h"
#include "CardKb.h"
#include "Console.h"
#include "Recording.h"

#ifndef BF_BUZZER_PIN
  #define BF_BUZZER_PIN 17
#endif
#ifndef BF_BUZZER_PIN2
  #define BF_BUZZER_PIN2 -1   // second buzzer wire in antiphase (louder); -1 = on GND
#endif
#ifndef BF_BATTERY_SENSE
  #define BF_BATTERY_SENSE 0
#endif

// From this point in time on (Sept. 2026) the clock counts as "set". Without a phone it runs
// from a fixed start value and is only good for numbering the messages.
#define BF_MIN_VALID_EPOCH 1790000000UL

// Pause at the end of every loop() pass. A loop that never rests keeps the ESP32 fetching code
// from the external flash without a break; on the Heltec V2 this raised the noise at the SX1276
// by 6 dB (-107 instead of -113 dBm) and the board heard none of the weak repeater packets that
// MeshCore's own firmware received on the same board. Measured: 1 ms -> -111 dBm, 2 ms and
// 5 ms -> -113 dBm. 5 ms still reads 115200 baud and fills the display at 25 frames/s.
#define BF_LOOP_PAUSE_MS 5

bf::Node* node = nullptr;
BuschMesh* the_mesh = nullptr;

static StdRNG fast_rng;
static SimpleMeshTables tables;
static ArduinoMillis ms_clock;
static bf::HidKeyboard keyboard;
static bool radio_ok = false;
static bool inbox_dirty = false;
static uint32_t inbox_dirty_since = 0;
static uint32_t last_timestamp = 0;       // highest message timestamp ever used (saved in flash)
static uint16_t batt_mv = 0;
static uint32_t restart_at = 0;           // 0 = no restart requested
static bool factory_reset_done = false;   // storage was wiped, the restart is pending
static uint32_t next_batt_read = 0;

static const console::Reply serialReply = [](const std::string& s) { Serial.println(s.c_str()); };
static const console::Reply phoneReply = [](const std::string& s) { blelink::phoneSend(s); };

mesh::RTCClock* appClock() { return &rtc_clock; }

// ---------------------------------------------------------------------------
// Glue between message logic and device
// ---------------------------------------------------------------------------
static bf::RangeTest range_test;   // direct ping to the other houses during a recording

class Host : public bf::NodeHost {
 public:
  bool radioSendText(const bf::TextMsg& msg) override { return radio_ok && the_mesh->sendText(msg); }
  bool radioSendCtrl(const bf::CtrlMsg& msg) override { return radio_ok && the_mesh->sendCtrl(msg); }

  uint32_t uniqueTimestamp() override {
    // Every message needs a timestamp that never existed before – even after a power loss,
    // when the clock starts again from its start value. Otherwise e.g. the quick message
    // "Wir brauchen Hilfe!" would be discarded as a retry of an old message.
    uint32_t t = rtc_clock.getCurrentTimeUnique();
    if (t <= last_timestamp) {
      t = last_timestamp + 1;
      rtc_clock.setCurrentTime(t);
    }
    last_timestamp = t;
    Settings::saveBlob("lastts", (const uint8_t*)&last_timestamp, sizeof(last_timestamp));
    return t;
  }

  uint32_t unixTime() override {
    uint32_t t = rtc_clock.getCurrentTime();
    return t >= BF_MIN_VALID_EPOCH ? t : 0;
  }

  uint32_t randomRange(uint32_t lo, uint32_t hi) override { return (uint32_t)random((long)lo, (long)hi); }

  void onIncoming(const bf::InMsg& msg) override {
    ui.onIncoming(msg);
    appBroadcast("<< " + msg.from + ": " + msg.text);
  }

  void onReceipt(const bf::OutMsg& msg, const std::string& peer, uint8_t state) override {
    ui.onReceipt(peer, state);
    appBroadcast("** " + peer + (state >= bf::PEER_READ ? ": gelesen" : ": zugestellt"));
  }

  void onGaveUp(const bf::OutMsg& msg) override {
    ui.onGaveUp();
    appBroadcast("** Keine (vollständige) Empfangsbestätigung für: " + msg.text);
  }

  void onPong(const std::string& peer, uint8_t hops, float snr) override {
    if (range_test.running() && hops == 0) {   // recording: one line per round instead of one per answer
      range_test.reply(peer, hops, snr, millis());
      return;
    }
    ui.onPong(peer, hops, snr);
    char buf[64];
    if (hops == 0) snprintf(buf, sizeof(buf), ": antwortet direkt (SNR %.1f dB)", snr);
    else snprintf(buf, sizeof(buf), ": antwortet über %d Zwischenstation(en)", hops);
    appBroadcast("** Test – " + peer + buf);
  }

  void onInboxChanged() override {
    inbox_dirty = true;
    inbox_dirty_since = millis();
  }
};

static Host host;

// ---------------------------------------------------------------------------
// App functions (see App.h)
// ---------------------------------------------------------------------------
void appBroadcast(const std::string& line) {
  if (!recording::dumping()) Serial.println(line.c_str());   // never mixed into a file being read out
  blelink::phoneSend(line);
  recording::line(line);
}

bool appRadioOk() { return radio_ok; }
uint32_t appRecvErrors() { return radio_driver.getPacketsRecvErrors(); }

bool appSend(const std::string& text) {
  if (!radio_ok || !settings.has_channel || node == nullptr) return false;
  uint32_t id = node->send(text, millis());
  if (id == 0) return false;
  const bf::OutMsg* om = node->lastSent();
  appBroadcast(">> " + (om ? om->text : text));
  return true;
}

bool appAck(uint32_t id) {
  if (node == nullptr || !node->ack(id, millis())) return false;
  // lets the web app update its "quittieren" bar
  appBroadcast("-- Am Gerät quittiert, noch " + std::to_string(node->unreadCount()) + " ungelesen.");
  return true;
}

int appAckAll() {
  int n = 0;
  while (node != nullptr) {
    const bf::InMsg* m = node->firstUnread();
    if (m == nullptr || !node->ack(m->id, millis())) break;
    n++;
  }
  return n;
}

bool appPing() {
  if (!radio_ok || !settings.has_channel || node == nullptr) return false;
  return node->ping(millis()) != 0;
}

static bool serial_log = false;   // "/log an": radio lines also to USB and phone

static void radioLogLine(const std::string& line) {
  if (serial_log) appBroadcast(line);   // also goes into a running recording
  else recording::line(line);
}

// The radio log is needed for "/log an" and for a recording
static void updateRadioLog() {
  if (the_mesh != nullptr) the_mesh->setLog(serial_log || recording::running() ? &radioLogLine : nullptr);
}

// Changing radio parameters puts the SX127x into standby, but MeshCore's wrapper still thinks it
// is receiving and never calls startReceive() again: the board stays deaf until it transmits.
// resetAGC() marks the wrapper idle, so the next recvRaw() restarts reception.
static void setRadioParams(float freq, float bw, uint8_t sf, uint8_t cr) {
  radio_driver.setParams(freq, bw, sf, cr);
  radio_driver.resetAGC();
}

// ---------------------------------------------------------------------------
// Frequency deviation of received packets (see bf_freq.h, "/diagnose", "/log an")
// ---------------------------------------------------------------------------
extern RADIO_CLASS radio;   // the RadioLib object from MeshCore's variants/<board>/target.cpp

// SX127x (Heltec V2): RadioLib reads the LoRa FEI registers 0x28-0x2A of the packet just received
// (SX127x::getFrequencyError, plain SPI register reads, no mode change, so reception goes on
// undisturbed; autoCorrect = false writes nothing). Sign conversion: bf::deviationFromSx127xFeiHz.
// SX126x (V3/V4): RadioLib reads an undocumented register there (SX126x::getFrequencyError); its
// sign and scale are not given in the Semtech datasheet and were never checked on a board, so
// no value is shown rather than a possibly wrong one. Those boards have a TCXO anyway.
template <typename R>
static bool readDeviation(R& r, float& dev_khz) {
  if constexpr (std::is_base_of<SX127x, R>::value) {
    dev_khz = bf::deviationFromSx127xFeiHz(r.getFrequencyError(false));
    return true;
  } else {
    return false;
  }
}
static constexpr bool RADIO_MEASURES_DEVIATION = std::is_base_of<SX127x, RADIO_CLASS>::value;
#if defined(HELTEC_LORA_V2)
// The earlier attempt hid this behind #ifdef USE_SX1276 and was never compiled: make sure the V2
// really takes the SX127x path.
static_assert(RADIO_MEASURES_DEVIATION, "Heltec V2: frequency deviation must use the SX127x registers");
#endif

static bool deviationReader(float& dev_khz) { return readDeviation(radio, dev_khz); }

bool appProbeStart() {
  if (the_mesh == nullptr || recording::running()) return false;
  the_mesh->probe().start(!settings.scope.empty(), millis(), bf::ProbeTest::INTERVAL_MS,
                          bf::ProbeTest::MANUAL_ROUNDS);
  appBroadcast("-- Echo-Test läuft: " + std::to_string(bf::ProbeTest::MANUAL_ROUNDS) +
               " Testpakete im Abstand von 30 s" +
               std::string(settings.scope.empty() ? "" : ", abwechselnd mit und ohne Region (bis eines mit Region zurückkommt)") +
               "; endet nach 5 Minuten von selbst. Eigene Kennung: " + the_mesh->selfHash());
  return true;
}

void appProbeStop() {
  if (the_mesh != nullptr && !recording::running()) the_mesh->probe().stop(millis());
}

bool appProbeRunning() { return the_mesh != nullptr && the_mesh->probe().running(); }

// Reports finished rounds and the end of echo test and ping rounds (USB, phone, recording)
static bool probe_was_running = false, range_was_running = false;

static void reportTests() {
  bf::ProbeTest& t = the_mesh->probe();
  bf::ProbeRound r;
  if (t.takeFinished(r)) appBroadcast(bf::probeRoundLine(r));
  if (probe_was_running && !t.running()) {
    appBroadcast(bf::probeSummaryLine(t));
    appBroadcast("-- Einschätzung: " + bf::verdictLong(bf::probeVerdict(t, radio_ok, settings.has_channel), t));
  }
  probe_was_running = t.running();
  if (range_test.takeFinished()) appBroadcast(bf::rangeRoundLine(range_test));
  if (range_was_running && !range_test.running()) appBroadcast(bf::rangeSummaryLine(range_test));
  range_was_running = range_test.running();
}

// Sends the probe or ping of a new round when it is due
static void testsLoop(uint32_t now) {
  bf::ProbeTest& t = the_mesh->probe();
  bool scoped = false;
  if (t.due(now, scoped)) {
    bf::CtrlMsg m;
    m.type = bf::Ctrl::PROBE;
    m.ref = (uint32_t)random(1, 0x7FFFFFFF);   // makes every probe unique (repeaters drop duplicates)
    m.sender = settings.name;
    m.nonce = (uint16_t)random(0, 0x10000);
    if (!(radio_ok && settings.has_channel && the_mesh->sendProbe(m, scoped))) t.queueFailed(now);
  }
  if (range_test.due(now)) {
    range_test.sent(radio_ok && settings.has_channel && node->ping(now, range_test.direct()) != 0);
  }
  reportTests();
}

void appSetRadioLog(bool on) {
  serial_log = on;
  updateRadioLog();
}

bool appRadioLogOn() { return serial_log; }

// ---------------------------------------------------------------------------
// Recording (see bf_record.h)
// ---------------------------------------------------------------------------
static uint32_t rec_base_heard = 0, rec_base_echoes = 0;
static bool rec_was_running = false;      // recordLoop(): notices an end it did not cause
static bool rec_ended = false;            // for the display: a recording just ended
static bf::Recorder::End rec_end_reason = bf::Recorder::End::NONE;

// Writes a block of lines into the recording, also when the file is nearly full
static const console::Reply recordReply = [](const std::string& s) { recording::lineForced(s); };

static std::string clockText() {
  uint32_t t = rtc_clock.getCurrentTime();
  if (t < BF_MIN_VALID_EPOCH) return "Uhr nicht gestellt";   // without phone or /zeit
  time_t tt = (time_t)t;
  struct tm tm;
  gmtime_r(&tt, &tm);
  char buf[40];
  strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S UTC", &tm);
  return buf;
}

// tests_so_far: interim counts of echo test and pings (at the end, reportTests() has already
// written their final summaries)
static void recordSummary(const char* title, bool tests_so_far) {
  recording::lineForced(std::string("== ") + title + " (" + clockText() + ") ==");
  console::status(recordReply);
  console::diagnose(recordReply);
  bf::ProbeTest& t = the_mesh->probe();
  if (tests_so_far) {
    recording::lineForced(bf::probeSummaryLine(t));
    if (range_test.running()) recording::lineForced(bf::rangeSummaryLine(range_test));
  }
  for (const auto& f : t.forwarders()) {
    recording::lineForced("--   Echo-Test weitergesendet von " +
                          bf::forwarderLine(f, the_mesh->diag().nameFor(f.id, f.id_len)));
  }
}

bool appRecordStart(std::string& error) {
  uint32_t now = millis();
  if (!radio_ok) { error = "Funkmodul-Fehler."; return false; }
  if (!recording::start(now, error)) return false;
  rec_base_heard = the_mesh->packetsHeard();
  rec_base_echoes = the_mesh->echoes();
  rec_ended = false;
  // an echo test started by hand gives way to the one of the recording
  if (the_mesh->probe().running()) the_mesh->probe().stop(now);
  reportTests();
  updateRadioLog();

  const bf::Recorder& r = recording::state();
  recording::lineForced("== Buschfunk-Aufzeichnung " + std::to_string(r.number()) + ", Gerät " + settings.name +
                        ", Firmware " BF_VERSION ", " +
                        (rtc_clock.getCurrentTime() >= BF_MIN_VALID_EPOCH ? "Start " : "") + clockText() + " ==");
  recording::lineForced("-- Ablauf: 60 Minuten; alle 5 Minuten ein Echo-Testpaket" +
                        std::string(settings.scope.empty() ? "" : " (abwechselnd mit und ohne Region, bis eines mit Region zurückkommt)") +
                        ", jede Minute ein Direkt-Ping an die anderen Häuser; alle 10 Minuten ein Zwischenstand.");
  console::status(recordReply);

  the_mesh->probe().start(!settings.scope.empty(), now, bf::Recorder::PROBE_INTERVAL_MS);
  probe_was_running = true;
  if (settings.has_channel) {
    range_test.start(true, now, bf::Recorder::PING_INTERVAL_MS, bf::Recorder::DURATION_MS,
                     bf::Recorder::PING_DELAY_MS);
    range_was_running = true;
  }
  return true;
}

static void finishRecording(bf::Recorder::End why) {
  uint32_t now = millis();
  the_mesh->probe().stop(now);
  range_test.stop(now);
  reportTests();                           // last rounds and summaries into the file
  recordSummary("Ende", false);
  recording::lineForced("== Aufzeichnung beendet: " + bf::recordEndText(why) + " ==");
  uint16_t no = recording::state().number();
  recording::stop(why);
  rec_was_running = false;                 // ended on purpose, not by a write error
  updateRadioLog();
  rec_ended = true;
  rec_end_reason = why;
  appBroadcast("-- Aufzeichnung " + std::to_string(no) + " beendet (" + bf::recordEndText(why) +
               "). Auslesen: /aufzeichnung lesen");
}

void appRecordStop() {
  if (recording::running()) finishRecording(bf::Recorder::End::STOPPED);
}

bool appRecordRunning() { return recording::running(); }

bool appRecordTakeEnded(std::string& reason) {
  if (!rec_ended) return false;
  rec_ended = false;
  reason = bf::recordEndText(rec_end_reason);
  return true;
}

static void recordLoop(uint32_t now) {
  if (recording::running()) {
    bf::Recorder& r = recording::state();
    r.packets = the_mesh->packetsHeard() - rec_base_heard;
    r.echoes = the_mesh->echoes() - rec_base_echoes;
    if (r.expired(now)) finishRecording(bf::Recorder::End::TIME);
    else if (recording::fullPending()) finishRecording(bf::Recorder::End::FULL);
    else if (r.summaryDue(now)) recordSummary("Zwischenstand", true);
  } else if (rec_was_running) {
    // stopped by a write error: the file cannot take a closing block any more
    the_mesh->probe().stop(now);
    range_test.stop(now);
    reportTests();
    updateRadioLog();
    rec_ended = true;
    rec_end_reason = recording::state().endReason();
    appBroadcast("-- Aufzeichnung abgebrochen: " + bf::recordEndText(rec_end_reason));
  }
  // before recording::loop(): a write error there must be noticed in the next round
  rec_was_running = recording::running();
  recording::loop(now);
}

void appApplySettings() {
  if (node != nullptr) {
    node->setName(settings.name);
    node->setExpectedPeers(settings.partners);
  }
  keyboard.setLayout(settings.layout);
  buzzer.setMuted(settings.sound == 0);
  if (the_mesh == nullptr) return;
  if (settings.has_channel) the_mesh->setChannelKey(settings.channel_key);
  else the_mesh->clearChannel();
  the_mesh->setScope(settings.scope);
  the_mesh->setRelay(settings.relay);
  the_mesh->setPathHashSize(settings.path_hash_size);
  if (radio_ok) {
    radio_driver.setTxPower(settings.tx_power);
    // the nominal network frequency plus this board's crystal correction (/korrektur)
    float tuned = settings.tunedFreq();
    static float last_tuned = 0;
    if (tuned != last_tuned) the_mesh->clearDeviation();   // old values refer to the old frequency
    last_tuned = tuned;
    setRadioParams(tuned, settings.bw, settings.sf, settings.cr);
  }
}

uint16_t appBatteryMilliVolts() { return batt_mv; }

void appRequestRestart() {
  restart_at = millis() + 1000;
  if (restart_at == 0) restart_at = 1;
}

void appFactoryReset() {
  if (recording::running()) finishRecording(bf::Recorder::End::STOPPED);
  recording::deleteAll();
  blelink::forgetAll();
  settings.factoryReset();          // clears the whole NVS namespace: settings, messages, identity
  factory_reset_done = true;
  appRequestRestart();
}

int appBatteryPercent() {
  if (batt_mv < 2500) return -1;            // no battery / no measurement
  int pct = ((int)batt_mv - 3300) * 100 / (4150 - 3300);
  if (pct < 0) pct = 0;
  if (pct > 100) pct = 100;
  return pct;
}

// ---------------------------------------------------------------------------
static void loadOrCreateIdentity() {
  // MeshCore device identity (key pair). We only need it as the sender ID in the
  // forwarding path; the messages themselves are secured by the channel key.
  uint8_t buf[PRV_KEY_SIZE + PUB_KEY_SIZE];
  if (Settings::loadBlob("ident", buf, sizeof(buf)) == sizeof(buf)) {
    the_mesh->self_id.readFrom(buf, sizeof(buf));
    return;
  }
  int tries = 0;
  do {
    the_mesh->self_id = radio_ok ? radio_new_identity() : mesh::LocalIdentity(&fast_rng);
  } while ((the_mesh->self_id.pub_key[0] == 0x00 || the_mesh->self_id.pub_key[0] == 0xFF) && ++tries < 10);
  size_t n = the_mesh->self_id.writeTo(buf, sizeof(buf));
  Settings::saveBlob("ident", buf, n);
}

static void loadInbox() {
  static uint8_t buf[4096];
  size_t n = Settings::loadBlob("inbox", buf, sizeof(buf));
  if (n > 1) node->deserializeInbox(buf, n);
}

static void saveInboxIfNeeded(uint32_t now) {
  if (factory_reset_done) return;   // nothing may be written back before the restart
  if (!inbox_dirty || bf::elapsedMs(now, inbox_dirty_since) < 500) return;
  inbox_dirty = false;
  std::vector<uint8_t> blob;
  node->serializeInbox(blob);
  Settings::saveBlob("inbox", blob.data(), blob.size());
}

static void handleKeyEvents(std::vector<bf::KeyEvent>& events) {
  for (const auto& ev : events) ui.onKey(ev);
  events.clear();
}

// ---------------------------------------------------------------------------
void setup() {
  Serial.begin(115200);
  board.begin();               // MeshCore board start (I2C, peripheral power supply, CPU clock)
  settings.load();
  buzzer.begin(BF_BUZZER_PIN, BF_BUZZER_PIN2);
  ui.begin();                  // shows the splash screen

  radio_ok = radio_init();
  fast_rng.begin(radio_ok ? radio_driver.getRngSeed() : esp_random());

  the_mesh = new BuschMesh(radio_driver, ms_clock, fast_rng, rtc_clock, *new StaticPoolPacketManager(24), tables);
  loadOrCreateIdentity();

  // timestamps must never go backwards (see Host::uniqueTimestamp)
  if (Settings::loadBlob("lastts", (uint8_t*)&last_timestamp, sizeof(last_timestamp)) != sizeof(last_timestamp)) {
    last_timestamp = 0;
  }
  if (rtc_clock.getCurrentTime() <= last_timestamp) rtc_clock.setCurrentTime(last_timestamp + 1);

  node = new bf::Node(host, settings.name, settings.partners);
  loadInbox();
  the_mesh->setNode(node);

  if (radio_ok) the_mesh->begin();
  if (radio_ok && RADIO_MEASURES_DEVIATION) the_mesh->setDeviationReader(&deviationReader);
  appApplySettings();

  recording::begin();
  blelink::begin("Buschfunk-" + settings.name);
  cardkb::begin();

  console::printWelcome(serialReply);
  if (!radio_ok) Serial.println("-- FEHLER: Funkmodul antwortet nicht!");

  // short start beep: shows right away during assembly whether the buzzer is wired correctly
  if (settings.sound >= 1 && !buzzer.busy()) buzzer.playSent();

  enableLoopWDT();             // if the main loop hangs for more than a few seconds, the device restarts
}

void loop() {
  uint32_t now = millis();

  // --- Radio ---
  if (radio_ok) the_mesh->loop();
  testsLoop(now);
  recordLoop(now);
  rtc_clock.tick();
  node->tick(now);

  // --- Keyboards ---
  static std::vector<bf::KeyEvent> events;
  uint8_t report[8];
  while (blelink::pollKeyReport(report)) {
    keyboard.onReport(report, sizeof(report), now, events);
  }
  keyboard.tick(now, events);
  bf::KeyEvent card_ev;
  if (cardkb::poll(now, card_ev)) events.push_back(card_ev);
  if (!events.empty()) handleKeyEvents(events);

  // --- Bluetooth events ---
  switch (blelink::pollEvent()) {
    case blelink::Event::KEYBOARD_CONNECTED:
      keyboard.reset();
      ui.onKeyboardConnected();
      break;
    case blelink::Event::KEYBOARD_DISCONNECTED:
      keyboard.reset();
      break;
    case blelink::Event::KEYBOARD_PAIR_FAILED:
      ui.onKeyboardPairFailed();
      break;
    case blelink::Event::PHONE_CONNECTED:
      ui.toast("Handy verbunden");
      console::printWelcome(phoneReply);
      break;
    case blelink::Event::PHONE_DISCONNECTED:
    case blelink::Event::NONE:
      break;
  }
  blelink::loop(now);
  std::string bt_line;
  while (blelink::pollDebugLine(bt_line)) appBroadcast(bt_line);

  // --- Input from phone and USB ---
  std::string line;
  if (blelink::pollPhoneLine(line)) console::handleLine(line, phoneReply);
  console::pollSerial();

  // --- Display, sound ---
  ui.loop(now);
  buzzer.loop(now);

  // --- Housekeeping ---
  saveInboxIfNeeded(now);
  if (restart_at != 0 && bf::reached(now, restart_at)) ESP.restart();
  if (bf::reached(now, next_batt_read)) {
    next_batt_read = now + 30000;
#if BF_BATTERY_SENSE
    batt_mv = board.getBattMilliVolts();
#endif
  }

  delay(BF_LOOP_PAUSE_MS);   // lets the CPU idle: quiet radio reception, see BF_LOOP_PAUSE_MS
}
