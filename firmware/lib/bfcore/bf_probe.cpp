#include "bf_probe.h"
#include "bf_time.h"
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include "bf_diag.h"

namespace bf {

void ProbeTest::start(bool alternate_region, uint32_t now_ms, uint32_t interval_ms, uint16_t max_rounds) {
  *this = ProbeTest();
  _running = true;
  _alternate = alternate_region;
  _interval = interval_ms > 0 ? interval_ms : INTERVAL_MS;
  _max_rounds = max_rounds;
  _start_ms = now_ms;
  _next_ms = now_ms;          // first probe right away
}

void ProbeTest::stop(uint32_t now_ms) {
  if (!_running) return;
  finishCurrent();
  _running = false;
}

uint32_t ProbeTest::msUntilNext(uint32_t now_ms) const {
  if (!_running) return 0;
  int32_t d = (int32_t)(_next_ms - now_ms);
  return d > 0 ? (uint32_t)d : 0;
}

ProbeRound* ProbeTest::current() {
  if (_n == 0) return nullptr;
  ProbeRound* r = &_r[(_next + HISTORY - 1) % HISTORY];
  return r->finished ? nullptr : r;
}

const ProbeRound* ProbeTest::round(size_t i) const {
  if (i >= _n) return nullptr;
  return &_r[(_next + HISTORY - 1 - i) % HISTORY];
}

ProbeRound* ProbeTest::findHash(uint64_t hash) {
  if (hash == 0) return nullptr;
  for (size_t i = 0; i < _n; i++) {
    ProbeRound* r = &_r[(_next + HISTORY - 1 - i) % HISTORY];
    if (r->hash == hash) return r;
  }
  return nullptr;
}

void ProbeTest::finishCurrent() {
  ProbeRound* r = current();
  if (r == nullptr) return;
  r->finished = true;
  _done[r->scoped ? 1 : 0]++;
  _finished = *r;
  _has_finished = true;
}

bool ProbeTest::due(uint32_t now_ms, bool& scoped) {
  if (!_running) return false;
  if (elapsedMs(now_ms, _start_ms) >= DURATION_MS) {
    stop(now_ms);
    _ended = true;
    _events |= EV_ENDED;
    return false;
  }
  if ((int32_t)(now_ms - _next_ms) < 0) return false;
  if (_max_rounds > 0 && _round_no >= _max_rounds) {
    // all probes are out, and the last one had a full interval to come back
    stop(now_ms);
    _ended = true;
    _events |= EV_ENDED;
    return false;
  }
  finishCurrent();
  _next_ms = now_ms + _interval;
  _round_no++;
  ProbeRound r;
  r.no = _round_no;
  // Round 1 with region, round 2 without, ... Once a probe with region has come back, the region
  // works here: probes without one would tell nothing new and only add traffic the repeaters
  // are asked not to carry.
  r.scoped = _alternate && (_echoed[1] > 0 || _round_no % 2 == 1);
  r.queued_ms = now_ms;
  _r[_next] = r;
  _next = (_next + 1) % HISTORY;
  if (_n < HISTORY) _n++;
  scoped = r.scoped;
  return true;
}

void ProbeTest::queued(uint64_t hash, uint32_t now_ms) {
  ProbeRound* r = current();
  if (r == nullptr) return;
  r->hash = hash;
  r->queued_ms = now_ms;
}

void ProbeTest::queueFailed(uint32_t now_ms) {
  ProbeRound* r = current();
  if (r == nullptr || r->state != ProbeRound::QUEUED) return;
  r->state = ProbeRound::FAILED;
  _send_fails++;
}

bool ProbeTest::sent(uint64_t hash, uint32_t now_ms) {
  ProbeRound* r = findHash(hash);
  if (r == nullptr || r->state != ProbeRound::QUEUED) return false;
  r->state = ProbeRound::SENT;
  r->sent_ms = now_ms;
  _sent_ok++;
  uint32_t d = elapsedMs(now_ms, r->queued_ms);
  if (d > _max_tx_delay) _max_tx_delay = d;
  _events |= EV_SENT;
  return true;
}

bool ProbeTest::sendFailed(uint64_t hash, uint32_t now_ms) {
  ProbeRound* r = findHash(hash);
  if (r == nullptr || r->state != ProbeRound::QUEUED) return false;
  r->state = ProbeRound::FAILED;
  _send_fails++;
  return true;
}

bool ProbeTest::heard(uint64_t hash, const uint8_t* path, uint8_t hops, uint8_t hash_size, float snr, int rssi,
                      uint32_t now_ms) {
  ProbeRound* r = findHash(hash);
  if (r == nullptr || r->state == ProbeRound::FAILED) return false;
  if (hash_size < 1 || hash_size > 3) hash_size = 1;
  uint32_t base = r->state == ProbeRound::SENT ? r->sent_ms : r->queued_ms;
  uint32_t delay = elapsedMs(now_ms, base);

  if (r->echoes < 255) r->echoes++;
  if (r->echoes == 1) {
    _echoed[r->scoped ? 1 : 0]++;
    r->echo_delay_ms = delay;
    if (hops > 0 && path != nullptr) memcpy(r->echo_first, path, hash_size);
    r->echo_id_len = hash_size;
    r->echo_hops = hops;
    r->echo_snr = snr;
    r->echo_rssi = rssi;
    if (_min_echo_delay == 0 || delay < _min_echo_delay) _min_echo_delay = delay == 0 ? 1 : delay;
    if (delay > _max_echo_delay) _max_echo_delay = delay;
    _events |= EV_ECHO;
  }

  _last_echo = ProbeEcho();
  _last_echo.valid = true;
  _last_echo.round = r->no;
  _last_echo.at_ms = now_ms;
  _last_echo.delay_ms = delay;
  _last_echo.id_len = hash_size;
  _last_echo.hops = hops;
  _last_echo.snr = snr;
  _last_echo.rssi = rssi;
  if (hops > 0 && path != nullptr) {
    memcpy(_last_echo.first, path, hash_size);
    memcpy(_last_echo.last, path + (size_t)(hops - 1) * hash_size, hash_size);
    noteForwarder(path, hash_size, r->no, hops == 1, snr, now_ms);
  }
  return true;
}

void ProbeTest::noteForwarder(const uint8_t* id, uint8_t id_len, uint16_t round, bool direct, float snr,
                              uint32_t now_ms) {
  Forwarder* f = nullptr;
  for (auto& e : _fwd) {
    if (e.id_len == id_len && memcmp(e.id, id, id_len) == 0) f = &e;
  }
  if (f == nullptr) {
    if (_fwd.size() >= MAX_FORWARDERS) {
      // replace the one with the fewest rounds (oldest among equals)
      f = &*std::min_element(_fwd.begin(), _fwd.end(), [](const Forwarder& a, const Forwarder& b) {
        return a.rounds != b.rounds ? a.rounds < b.rounds : a.last_round < b.last_round;
      });
      *f = Forwarder();
    } else {
      _fwd.push_back(Forwarder());
      f = &_fwd.back();
    }
    memcpy(f->id, id, id_len);
    f->id_len = id_len;
  }
  if (f->last_round != round) {
    f->rounds++;
    f->last_round = round;
  }
  if (direct) {
    f->heard_direct = true;
    f->snr = snr;
  }
  f->last_ms = now_ms;
}

bool ProbeTest::takeFinished(ProbeRound& out) {
  if (!_has_finished) return false;
  out = _finished;
  _has_finished = false;
  return true;
}

uint32_t ProbeTest::rounds(bool scoped) const {
  uint32_t n = _done[scoped ? 1 : 0];
  // the current round counts as soon as it has an echo
  if (_n > 0) {
    const ProbeRound* r = round(0);
    if (!r->finished && r->echoes > 0 && r->scoped == scoped) n++;
  }
  return n;
}

std::vector<Forwarder> ProbeTest::forwarders() const {
  std::vector<Forwarder> v = _fwd;
  std::stable_sort(v.begin(), v.end(), [](const Forwarder& a, const Forwarder& b) {
    return a.rounds != b.rounds ? a.rounds > b.rounds : (int32_t)(a.last_ms - b.last_ms) > 0;
  });
  return v;
}

// ---------------------------------------------------------------------------
static int percent(uint32_t part, uint32_t whole) {
  return whole == 0 ? 0 : (int)((part * 100 + whole / 2) / whole);
}

int probePrimaryPercent(const ProbeTest& t) {
  bool primary = t.alternating();
  return percent(t.echoed(primary), t.rounds(primary));
}

ProbeVerdict probeVerdict(const ProbeTest& t, bool radio_ok, bool has_channel) {
  if (!radio_ok) return ProbeVerdict::NO_RADIO;
  if (!has_channel) return ProbeVerdict::NO_CHANNEL;
  if (t.roundsTotal() == 0) return ProbeVerdict::STARTING;
  if (t.sentOk() == 0 && t.sendFails() > 0) return ProbeVerdict::CANNOT_SEND;

  // The variant the messages use: with region if one is set (then the rounds alternate)
  bool primary = t.alternating();
  uint32_t p_rounds = t.rounds(primary), p_echo = t.echoed(primary);
  uint32_t s_echo = t.alternating() ? t.echoed(false) : 0;

  if (p_echo > 0) return percent(p_echo, p_rounds) >= 75 ? ProbeVerdict::GOOD : ProbeVerdict::WEAK;
  if (s_echo > 0 && p_rounds >= 2) return ProbeVerdict::REGION_BLOCKS;
  if (t.roundsTotal() < 4) return ProbeVerdict::WAITING;
  if (t.heardOtherCount() == 0) return ProbeVerdict::DEAF;
  return ProbeVerdict::NO_REPEATER;
}

std::string verdictLong(ProbeVerdict v, const ProbeTest& t) {
  switch (v) {
    case ProbeVerdict::NO_RADIO:
      return "Das Funkmodul antwortet nicht. Gerät neu starten. Bleibt es so, ist das Board defekt.";
    case ProbeVerdict::NO_CHANNEL:
      return "Kein Kanal eingerichtet. Am PC: /kanal <Passwort>, auf allen Geräten gleich.";
    case ProbeVerdict::STARTING:
      return "Noch keine Runde beendet.";
    case ProbeVerdict::WAITING:
      return "Noch kein Echo, für eine Einschätzung braucht es mindestens 4 Runden.";
    case ProbeVerdict::CANNOT_SEND:
      return "Das Funkmodul sendet nicht. Gerät neu starten und die Antenne prüfen.";
    case ProbeVerdict::GOOD:
      return "Repeater senden unsere Pakete weiter. Geht es zum anderen Haus nicht, dort genauso testen.";
    case ProbeVerdict::WEAK:
      return "Nur ein Teil kommt an. Gerät höher oder ans Fenster stellen, Antenne prüfen.";
    case ProbeVerdict::REGION_BLOCKS:
      return "Nur ohne Region Echo: Die Repeater hier kennen unsere Region nicht. Die Region der Repeater "
             "steht in den Paketzeilen (Region ...); dann auf ALLEN Geräten /region <Name>.";
    case ProbeVerdict::NO_REPEATER:
      return "Wir hören das Netz, aber kein Repeater sendet uns weiter. Höher stellen, Antenne prüfen.";
    case ProbeVerdict::DEAF:
      return "Seit dem Start kein fremdes Paket gehört. Antenne, Funkprofil und Standort prüfen.";
  }
  return "";
}

std::string forwarderLine(const Forwarder& f, const std::string& name) {
  std::string label = name.empty() ? "[" + idHex(f.id, f.id_len) + "]" : name;
  std::string n = std::to_string(f.rounds > 999 ? 999 : f.rounds) + "x";
  return fitCols(label, 12) + " " + rightAlign(n, 4) + " " + (f.heard_direct ? snrShort(f.snr) : std::string(" --"));
}

std::string probeRoundLine(const ProbeRound& r) {
  std::string s = "-- Echo-Test #" + std::to_string(r.no) + (r.scoped ? " mit Region: " : " ohne Region: ");
  if (r.state == ProbeRound::FAILED) return s + "nicht gesendet (Funkfehler)";
  if (r.state == ProbeRound::QUEUED) return s + "noch nicht gesendet (Funk belegt?)";
  if (r.echoes == 0) return s + "kein Echo";
  char buf[96];
  snprintf(buf, sizeof(buf), "%u Echo(s), erstes nach %.1f s von [%s], %u Station(en), %d dBm, SNR %.1f",
           (unsigned)r.echoes, r.echo_delay_ms / 1000.0f, idHex(r.echo_first, r.echo_id_len).c_str(),
           (unsigned)r.echo_hops, r.echo_rssi, r.echo_snr);
  return s + buf;
}

std::string probeSummaryLine(const ProbeTest& t) {
  char buf[128];
  snprintf(buf, sizeof(buf), "-- Echo-Test %s: %lu von %lu Runden mit Echo", t.running() ? "bisher" : "beendet",
           (unsigned long)t.echoedTotal(), (unsigned long)t.roundsTotal());
  std::string s = buf;
  if (t.alternating() && t.rounds(false) == 0) {
    s += " (alle mit Region)";   // the first probe with region came back, none went out without
  } else if (t.alternating()) {
    snprintf(buf, sizeof(buf), " (mit Region %lu/%lu, ohne %lu/%lu)", (unsigned long)t.echoed(true),
             (unsigned long)t.rounds(true), (unsigned long)t.echoed(false), (unsigned long)t.rounds(false));
    s += buf;
  }
  snprintf(buf, sizeof(buf), ", %lu fremde Pakete gehört", (unsigned long)t.heardOtherCount());
  return s + buf;
}

}  // namespace bf
