#include "bf_range.h"
#include <stdio.h>
#include "bf_diag.h"
#include "bf_time.h"

namespace bf {

void RangeTest::start(bool direct, uint32_t now_ms, uint32_t interval_ms, uint32_t duration_ms,
                      uint32_t first_delay_ms) {
  *this = RangeTest();
  _running = true;
  _direct = direct;
  _interval = interval_ms > 0 ? interval_ms : 60000;
  _duration = duration_ms;
  _start_ms = now_ms;
  _next_ms = now_ms + first_delay_ms;
}

void RangeTest::stop(uint32_t now_ms) {
  if (!_running) return;
  finishCurrent(now_ms, true);
  _running = false;
}

uint32_t RangeTest::msUntilNext(uint32_t now_ms) const {
  if (!_running || reached(now_ms, _next_ms)) return 0;
  return _next_ms - now_ms;
}

bool RangeTest::due(uint32_t now_ms) {
  if (!_running || !reached(now_ms, _next_ms)) return false;
  finishCurrent(now_ms, false);
  if (elapsedMs(now_ms, _start_ms) >= _duration) {
    _running = false;
    _ended = true;
    return false;
  }
  _round_no++;
  _round_open = true;
  _round_sent = false;
  _round_ms = now_ms;
  _next_ms = now_ms + _interval;
  return true;
}

void RangeTest::sent(bool ok) {
  if (!_round_open) return;
  _round_sent = ok;
  if (!ok) _send_fails++;
}

void RangeTest::reply(const std::string& peer, uint8_t hops, float snr, uint32_t now_ms) {
  if (!_running || !_round_open || !_round_sent || peer.empty()) return;
  RangePeer* p = nullptr;
  for (auto& x : _peers) if (x.name == peer) p = &x;
  if (p == nullptr) {
    if (_peers.size() >= MAX_PEERS) return;
    _peers.push_back(RangePeer());
    p = &_peers.back();
    p->name = peer;
  }
  if (p->last_round == _round_no) return;   // one answer per round counts
  p->last_round = _round_no;
  p->last_ms = now_ms;
  p->snr = snr;
  p->hops = hops;
}

void RangeTest::finishCurrent(uint32_t now_ms, bool forced) {
  if (!_round_open) return;
  _round_open = false;
  if (!_round_sent) return;   // not transmitted: counts for nobody
  bool answered = false;
  for (const auto& p : _peers) if (p.last_round == _round_no) answered = true;
  uint32_t window = _direct ? DIRECT_REPLY_WINDOW_MS : NET_REPLY_WINDOW_MS;
  // Stopped right after the ping: the houses had no chance to answer -> do not count it
  if (forced && !answered && elapsedMs(now_ms, _round_ms) < window) return;
  _rounds_done++;
  for (auto& p : _peers) if (p.last_round == _round_no) p.ok_rounds++;
  _has_finished = true;
  _finished_no = _round_no;
  _finished_peers = _peers;
}

int RangeTest::peerPercent(const RangePeer& p) const {
  if (_rounds_done == 0) return 0;
  return (int)((p.ok_rounds * 100u + _rounds_done / 2) / _rounds_done);
}

// ---------------------------------------------------------------------------
static std::string modeWord(const RangeTest& t) {
  return t.direct() ? "direkt" : "übers Netz";
}

std::string rangeRoundLine(const RangeTest& t) {
  std::string s = "-- Ping #" + std::to_string(t.finishedNo()) + ": ";
  bool any = false;
  for (const auto& p : t.finishedPeers()) {
    if (any) s += ", ";
    any = true;
    s += p.name;
    if (p.last_round != t.finishedNo()) {
      s += " ✗";
      continue;
    }
    char buf[32];
    if (p.hops == 0) snprintf(buf, sizeof(buf), " ✓ SNR %.1f", p.snr);
    else snprintf(buf, sizeof(buf), " ✓ über %u Station(en)", (unsigned)p.hops);
    s += buf;
  }
  if (!any) s += "keine Antwort";
  return s;
}

std::string rangeSummaryLine(const RangeTest& t) {
  std::string s = "-- Ping " + modeWord(t) + (t.running() ? " bisher: " : " beendet: ");
  uint16_t n = t.roundsDone();
  s += std::to_string(n) + (n == 1 ? " Runde" : " Runden");
  for (const auto& p : t.peers()) {
    s += ", " + p.name + " " + std::to_string(p.ok_rounds) + "/" + std::to_string(n) + " (" +
         std::to_string(t.peerPercent(p)) + " %)";
  }
  if (n > 0 && t.peers().empty()) s += ", keine Antwort";
  if (t.sendFails() > 0) s += ", " + std::to_string(t.sendFails()) + " nicht gesendet";
  return s;
}

}  // namespace bf
