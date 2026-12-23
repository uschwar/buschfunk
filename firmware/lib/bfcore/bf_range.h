// Buschfunk – repeated ping to the other houses (platform independent, testable on the PC)
//
// Question: does this device reach the other houses, and how reliably over time? The device
// sends a ping at a fixed interval and notes per house whether it answered in that round, with
// which signal. Used by the recording (bf_record.h).
//
// direct: the ping is sent zero-hop. No repeater forwards it, and the houses answer zero-hop
// too. Measures the direct radio link only. Otherwise the ping is a normal flood packet that
// repeaters forward ("reachable via the network").
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>

namespace bf {

struct RangePeer {
  std::string name;
  uint16_t ok_rounds = 0;     // finished rounds in which this house answered
  uint16_t last_round = 0;    // round of the last answer (0 = none)
  uint32_t last_ms = 0;
  float snr = 0;              // of the last answer (last hop)
  uint8_t hops = 0;           // stations in between of the last answer
};

class RangeTest {
 public:
  // A round stopped early only counts if the houses had this long to answer
  static const uint32_t DIRECT_REPLY_WINDOW_MS = 4000;
  static const uint32_t NET_REPLY_WINDOW_MS = 15000;
  static const size_t MAX_PEERS = 8;

  // The first ping goes out first_delay_ms after the start, then one every interval_ms;
  // ends by itself after duration_ms.
  void start(bool direct, uint32_t now_ms, uint32_t interval_ms, uint32_t duration_ms, uint32_t first_delay_ms = 0);
  void stop(uint32_t now_ms);
  bool running() const { return _running; }
  bool ended() const { return _ended; }        // stopped by itself after the duration
  bool direct() const { return _direct; }
  uint32_t intervalMs() const { return _interval; }
  uint32_t msUntilNext(uint32_t now_ms) const;
  uint16_t roundNo() const { return _round_no; }       // current round, 0 = none yet
  uint16_t roundsDone() const { return _rounds_done; } // finished rounds that were sent
  uint16_t sendFails() const { return _send_fails; }

  // --- Called by the firmware ---
  // Regularly: true = send a ping now (starts a new round, finishes the previous one).
  bool due(uint32_t now_ms);
  void sent(bool ok);                                  // result of sending this round's ping
  void reply(const std::string& peer, uint8_t hops, float snr, uint32_t now_ms);

  // A round was just finished (for the USB/phone line). false = none.
  bool takeFinished() { bool f = _has_finished; _has_finished = false; return f; }
  uint16_t finishedNo() const { return _finished_no; }
  // The houses as they stood when that round finished (answered in it: last_round == finishedNo())
  const std::vector<RangePeer>& finishedPeers() const { return _finished_peers; }

  // --- State ---
  const std::vector<RangePeer>& peers() const { return _peers; }
  int peerPercent(const RangePeer& p) const;

 private:
  void finishCurrent(uint32_t now_ms, bool forced);

  bool _running = false, _ended = false, _direct = true;
  uint32_t _start_ms = 0, _next_ms = 0, _round_ms = 0, _interval = 60000, _duration = 0;
  uint16_t _round_no = 0, _rounds_done = 0, _send_fails = 0;
  bool _round_sent = false, _round_open = false;
  std::vector<RangePeer> _peers;
  bool _has_finished = false;
  uint16_t _finished_no = 0;
  std::vector<RangePeer> _finished_peers;
};

// For the round just finished: "-- Ping #3: Elternhaus ✓ SNR 11.5, Bruderhaus ✗"
std::string rangeRoundLine(const RangeTest& t);
// "-- Ping direkt beendet: 30 Runden, Elternhaus 28/30 (93 %), Bruderhaus 30/30 (100 %)" ("bisher" while running)
std::string rangeSummaryLine(const RangeTest& t);

}  // namespace bf
