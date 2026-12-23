// Buschfunk – echo test (platform independent, testable on the PC)
//
// Question: do our packets get into the community network at all?
// The device sends a small test packet ("probe") on our channel. A repeater that hears it sends
// it on – and we hear it again: an echo. Per round we note whether the probe was actually
// transmitted, whether an echo came back, after how long, via which station and with which
// signal. If a region is set, the rounds alternate between "with region" and "without region";
// this shows directly whether the region blocks the repeaters. As soon as a probe with region
// has come back, the region evidently works and all further probes carry it.
//
// Every probe is a flood packet that each repeater in reach sends on. Operators block channels
// that send automatically at a fixed beat, so the test is short: "/echotest" sends MANUAL_ROUNDS
// probes 30 seconds apart and ends by itself; the recording (bf_record.h) sends one probe every
// five minutes.
//
// Other Buschfunk devices neither answer nor forward probes, so an echo always comes from a
// station outside the family (or from a device with old firmware).
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>

namespace bf {

struct ProbeRound {
  enum State : uint8_t { QUEUED = 0, SENT = 1, FAILED = 2 };
  uint16_t no = 0;               // 1, 2, 3 ...
  bool scoped = false;           // sent with region code
  State state = QUEUED;
  bool finished = false;         // the next round has started (or the test ended)
  uint64_t hash = 0;             // packet ID (0 = not queued)
  uint32_t queued_ms = 0;
  uint32_t sent_ms = 0;          // end of transmission
  uint8_t echoes = 0;            // echo packets heard for this round
  // first echo of this round
  uint32_t echo_delay_ms = 0;    // from end of transmission
  uint8_t echo_first[3] = {0, 0, 0};   // station that heard us (first hop in the path)
  uint8_t echo_id_len = 1;
  uint8_t echo_hops = 0;
  float echo_snr = 0;
  int echo_rssi = 0;
};

struct ProbeEcho {
  bool valid = false;
  uint16_t round = 0;
  uint32_t at_ms = 0;
  uint32_t delay_ms = 0;
  uint8_t first[3] = {0, 0, 0};  // station that heard us
  uint8_t last[3] = {0, 0, 0};   // station we heard (last hop)
  uint8_t id_len = 1;
  uint8_t hops = 0;
  float snr = 0;
  int rssi = 0;
};

// A station that heard our probe and sent it on (first hop in the echo's path)
struct Forwarder {
  uint8_t id[3] = {0, 0, 0};
  uint8_t id_len = 1;
  uint16_t rounds = 0;           // in how many rounds
  uint16_t last_round = 0;
  bool heard_direct = false;     // we heard this station itself (echo with 1 station)
  float snr = 0;                 // of the last direct echo
  uint32_t last_ms = 0;
};

class ProbeTest {
 public:
  static const uint32_t INTERVAL_MS = 30000;              // default: one probe every 30 s
  static const uint16_t MANUAL_ROUNDS = 10;               // "/echotest": this many probes, then it ends
  static const uint32_t DURATION_MS = 60UL * 60 * 1000;   // ends by itself after 60 minutes at the latest
  static const size_t HISTORY = 21;                       // rounds kept (= bar on the display)
  static const size_t MAX_FORWARDERS = 8;

  enum Event : uint8_t { EV_SENT = 1, EV_ECHO = 2, EV_ENDED = 4 };

  // alternate_region: rounds alternate with/without region (only makes sense if one is set)
  // max_rounds: the test ends by itself one interval after this many probes (0 = no limit)
  void start(bool alternate_region, uint32_t now_ms, uint32_t interval_ms = INTERVAL_MS, uint16_t max_rounds = 0);
  void stop(uint32_t now_ms);
  bool running() const { return _running; }
  bool ended() const { return _ended; }              // stopped by itself (all rounds done, or DURATION_MS)
  bool alternating() const { return _alternate; }
  uint32_t intervalMs() const { return _interval; }
  uint16_t maxRounds() const { return _max_rounds; } // 0 = no limit
  uint32_t startMs() const { return _start_ms; }
  uint32_t msUntilNext(uint32_t now_ms) const;
  uint16_t roundNo() const { return _round_no; }     // current round, 0 = none yet

  // --- Called by the firmware ---
  // Regularly: true = send a probe now (scoped = with region code). Starts a new round.
  bool due(uint32_t now_ms, bool& scoped);
  void queued(uint64_t hash, uint32_t now_ms);       // probe of the current round is queued
  void queueFailed(uint32_t now_ms);                 // could not even be queued
  bool sent(uint64_t hash, uint32_t now_ms);         // transmitted (MeshCore logTx)
  bool sendFailed(uint64_t hash, uint32_t now_ms);   // transmission failed (logTxFail)
  // A flood packet was heard. true = echo of a probe; path = its forwarding path.
  bool heard(uint64_t hash, const uint8_t* path, uint8_t hops, uint8_t hash_size, float snr, int rssi,
             uint32_t now_ms);
  void heardOther() { _heard_other++; }              // any other packet (not ours, not an echo)

  uint8_t takeEvents() { uint8_t e = _events; _events = 0; return e; }
  bool takeFinished(ProbeRound& out);                // a round just finished (for USB/phone)

  // --- State ---
  size_t historySize() const { return _n; }
  const ProbeRound* round(size_t i) const;           // 0 = newest; nullptr if not there
  uint32_t rounds(bool scoped) const;                // counted rounds (finished, or with echo)
  uint32_t echoed(bool scoped) const { return _echoed[scoped ? 1 : 0]; }
  uint32_t roundsTotal() const { return rounds(false) + rounds(true); }
  uint32_t echoedTotal() const { return _echoed[0] + _echoed[1]; }
  uint32_t sentOk() const { return _sent_ok; }
  uint32_t sendFails() const { return _send_fails; }
  uint32_t heardOtherCount() const { return _heard_other; }
  uint32_t maxTxDelayMs() const { return _max_tx_delay; }
  uint32_t minEchoDelayMs() const { return _min_echo_delay; }
  uint32_t maxEchoDelayMs() const { return _max_echo_delay; }
  const ProbeEcho& lastEcho() const { return _last_echo; }
  std::vector<Forwarder> forwarders() const;         // most rounds first

 private:
  ProbeRound* current();
  ProbeRound* findHash(uint64_t hash);
  void finishCurrent();
  void noteForwarder(const uint8_t* id, uint8_t id_len, uint16_t round, bool direct, float snr, uint32_t now_ms);

  bool _running = false, _ended = false, _alternate = false;
  uint32_t _start_ms = 0, _next_ms = 0, _interval = INTERVAL_MS;
  uint16_t _round_no = 0, _max_rounds = 0;
  ProbeRound _r[HISTORY];
  size_t _next = 0, _n = 0;
  uint32_t _done[2] = {0, 0}, _echoed[2] = {0, 0};
  uint32_t _sent_ok = 0, _send_fails = 0, _heard_other = 0;
  uint32_t _max_tx_delay = 0, _min_echo_delay = 0, _max_echo_delay = 0;
  ProbeEcho _last_echo;
  std::vector<Forwarder> _fwd;
  uint8_t _events = 0;
  bool _has_finished = false;
  ProbeRound _finished;
};

// What the numbers mean – shown on the display as a recommendation
enum class ProbeVerdict : uint8_t {
  NO_RADIO,        // radio module does not respond
  NO_CHANNEL,      // not set up
  STARTING,        // no round finished yet
  WAITING,         // no echo yet, too early to judge
  CANNOT_SEND,     // nothing was transmitted
  GOOD,            // most probes come back
  WEAK,            // some probes come back
  REGION_BLOCKS,   // echoes only without region
  NO_REPEATER,     // we hear the network, but nobody forwards us
  DEAF,            // we hear nothing at all
};

ProbeVerdict probeVerdict(const ProbeTest& t, bool radio_ok, bool has_channel);
// Echo rate of the variant the device uses for messages (with region if one is set), in percent
int probePrimaryPercent(const ProbeTest& t);
std::string verdictLong(ProbeVerdict v, const ProbeTest& t);    // one or two sentences

//   "Musterdorf-N  12x  +6"   station, rounds, SNR if heard directly (otherwise " --")
std::string forwarderLine(const Forwarder& f, const std::string& name);

// Text lines for USB/phone
std::string probeRoundLine(const ProbeRound& r);
std::string probeSummaryLine(const ProbeTest& t);   // "bisher" while running, then "beendet"

}  // namespace bf
