#include "bf_diag.h"
#include "bf_time.h"
#include <stdio.h>
#include <string.h>
#include <algorithm>
#include "bf_text.h"
#include "bf_freq.h"

namespace bf {

void EchoTracker::remember(uint64_t hash, uint32_t now_ms) {
  _e[_next].hash = hash;
  _e[_next].sent_ms = now_ms;
  _e[_next].used = true;
  _next = (_next + 1) % SIZE;
}

bool EchoTracker::isEcho(uint64_t hash, uint32_t now_ms, uint32_t& age_ms) const {
  for (const auto& e : _e) {
    if (!e.used || e.hash != hash) continue;
    uint32_t age = elapsedMs(now_ms, e.sent_ms);
    if (age > WINDOW_MS) continue;
    age_ms = age;
    return true;
  }
  return false;
}

// ---------------------------------------------------------------------------
void RadioDiag::peerHeard(const std::string& name, uint8_t hops, float snr, uint32_t now_ms) {
  if (name.empty()) return;
  HeardPeer* p = nullptr;
  for (auto& e : _peers) if (e.name == name) p = &e;
  if (p == nullptr) {
    if (_peers.size() >= MAX_PEERS) {
      // replace the one not heard for the longest time
      auto oldest = std::min_element(_peers.begin(), _peers.end(), [now_ms](const HeardPeer& a, const HeardPeer& b) {
        return elapsedMs(now_ms, a.last_ms) > elapsedMs(now_ms, b.last_ms);
      });
      *oldest = HeardPeer();
      p = &*oldest;
    } else {
      _peers.push_back(HeardPeer());
      p = &_peers.back();
    }
    p->name = name;
  }
  p->last_ms = now_ms;
  p->hops = hops;
  p->snr = snr;
  p->count++;
}

void RadioDiag::neighbourHeard(const uint8_t* id, uint8_t id_len, float snr, uint32_t now_ms) {
  if (id_len < 1 || id_len > 3) return;
  Neighbour* n = nullptr;
  for (auto& e : _neigh) {
    if (e.id_len == id_len && memcmp(e.id, id, id_len) == 0) n = &e;
  }
  if (n == nullptr) {
    if (_neigh.size() >= MAX_NEIGHBOURS) {
      auto oldest = std::min_element(_neigh.begin(), _neigh.end(), [now_ms](const Neighbour& a, const Neighbour& b) {
        return elapsedMs(now_ms, a.last_ms) > elapsedMs(now_ms, b.last_ms);
      });
      *oldest = Neighbour();
      n = &*oldest;
    } else {
      _neigh.push_back(Neighbour());
      n = &_neigh.back();
    }
    memcpy(n->id, id, id_len);
    n->id_len = id_len;
  }
  n->last_ms = now_ms;
  n->snr = snr;
  n->count++;
}

void RadioDiag::learnName(const uint8_t* pub_key, const std::string& name) {
  if (name.empty()) return;
  std::string nm = name.size() > 32 ? utf8Truncate(name, 32) : name;
  for (auto& e : _names) {
    if (memcmp(e.prefix, pub_key, 3) == 0) {
      e.name = nm;
      e.seq = ++_name_seq;
      return;
    }
  }
  Name e;
  memcpy(e.prefix, pub_key, 3);
  e.name = nm;
  e.seq = ++_name_seq;
  if (_names.size() >= MAX_NAMES) {
    auto oldest = std::min_element(_names.begin(), _names.end(), [](const Name& a, const Name& b) { return a.seq < b.seq; });
    *oldest = e;
  } else {
    _names.push_back(e);
  }
}

std::string RadioDiag::nameFor(const uint8_t* id, uint8_t id_len) const {
  // With 1-byte IDs collisions are possible; the most recently learned name wins.
  const Name* best = nullptr;
  for (const auto& e : _names) {
    if (memcmp(e.prefix, id, id_len) == 0 && (best == nullptr || e.seq > best->seq)) best = &e;
  }
  return best ? best->name : std::string();
}

void RadioDiag::echoHeard(const uint8_t* from, uint8_t from_len, uint8_t hops, uint32_t now_ms) {
  _echo.valid = true;
  if (from_len < 1 || from_len > 3) from_len = 1;
  memset(_echo.from, 0, sizeof(_echo.from));
  if (from != nullptr) memcpy(_echo.from, from, from_len);
  _echo.from_len = from_len;
  _echo.hops = hops;
  _echo.at_ms = now_ms;
}

void RadioDiag::packetScope(ScopeMatch m) {
  int i = (int)m;
  if (i >= 0 && i < 3) _scope[i]++;
}

void RadioDiag::otherRegion(const std::string& name) {
  for (auto& e : _regions) {
    if (e.first == name) {
      e.second++;
      return;
    }
  }
  if (_regions.size() >= MAX_REGIONS) {
    // keep the list small: the unknown entry "" absorbs what does not fit
    for (auto& e : _regions) {
      if (e.first.empty()) {
        e.second++;
        return;
      }
    }
    _regions.back() = std::make_pair(std::string(), _regions.back().second + 1);
    return;
  }
  _regions.push_back(std::make_pair(name, 1u));
}

std::vector<std::pair<std::string, uint32_t>> RadioDiag::otherRegions() const {
  auto v = _regions;
  std::stable_sort(v.begin(), v.end(), [](const std::pair<std::string, uint32_t>& a,
                                          const std::pair<std::string, uint32_t>& b) { return a.second > b.second; });
  return v;
}

std::string otherRegionsText(const std::vector<std::pair<std::string, uint32_t>>& v) {
  std::string s;
  for (const auto& e : v) {
    if (!s.empty()) s += ", ";
    s += (e.first.empty() ? std::string("?") : e.first) + " " + std::to_string(e.second);
  }
  return s;
}

std::vector<HeardPeer> RadioDiag::peers() const {
  std::vector<HeardPeer> v = _peers;
  std::stable_sort(v.begin(), v.end(), [](const HeardPeer& a, const HeardPeer& b) { return (int32_t)(a.last_ms - b.last_ms) > 0; });
  return v;
}

std::vector<Neighbour> RadioDiag::neighbours() const {
  std::vector<Neighbour> v = _neigh;
  for (auto& n : v) n.name = nameFor(n.id, n.id_len);
  std::stable_sort(v.begin(), v.end(), [](const Neighbour& a, const Neighbour& b) { return (int32_t)(a.last_ms - b.last_ms) > 0; });
  return v;
}

// ---------------------------------------------------------------------------
std::string shortAge(uint32_t s) {
  char buf[8];
  if (s < 60) snprintf(buf, sizeof(buf), "%lus", (unsigned long)s);
  else if (s < 3600) snprintf(buf, sizeof(buf), "%lum", (unsigned long)(s / 60));
  else if (s < 86400) snprintf(buf, sizeof(buf), "%luh", (unsigned long)(s / 3600));
  else snprintf(buf, sizeof(buf), "%lud", (unsigned long)(s / 86400 > 99 ? 99 : s / 86400));
  return buf;
}

std::string idHex(const uint8_t* id, uint8_t len) {
  std::string s;
  char buf[4];
  for (uint8_t i = 0; i < len && i < 3; i++) {
    snprintf(buf, sizeof(buf), "%02x", id[i]);
    s += buf;
  }
  return s;
}

std::string fitCols(const std::string& raw, size_t cols) {
  std::string d = toDisplay(raw);
  std::string out;
  size_t i = 0, n = 0;
  while (i < d.size() && n < cols) {
    uint8_t c = (uint8_t)d[i];
    size_t len = (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
    out.append(d, i, len);
    i += len;
    n++;
  }
  while (n < cols) { out += ' '; n++; }
  return out;
}

std::string rightAlign(const std::string& s, size_t cols) {
  return s.size() >= cols ? s : std::string(cols - s.size(), ' ') + s;
}

std::string peerLine(const HeardPeer& p, uint32_t now_ms) {
  char link[12];
  if (p.hops == 0) snprintf(link, sizeof(link), "dir%+d", (int)(p.snr < 0 ? p.snr - 0.5f : p.snr + 0.5f));
  else if (p.hops < 10) snprintf(link, sizeof(link), "%u Stat", (unsigned)p.hops);
  else snprintf(link, sizeof(link), "%uStat", (unsigned)p.hops);
  return fitCols(p.name, 10) + " " + rightAlign(shortAge(elapsedMs(now_ms, p.last_ms) / 1000), 3) + " " + link;
}

std::string neighbourLine(const Neighbour& n, uint32_t now_ms) {
  std::string label = n.name.empty() ? "[" + idHex(n.id, n.id_len) + "]" : n.name;
  char snr[8];
  snprintf(snr, sizeof(snr), "%+d", (int)(n.snr < 0 ? n.snr - 0.5f : n.snr + 0.5f));
  return fitCols(label, 12) + " " + rightAlign(shortAge(elapsedMs(now_ms, n.last_ms) / 1000), 3) + " " + rightAlign(snr, 3);
}

std::string hopsShort(uint8_t hops) {
  if (hops == 0) return "dir";
  char buf[8];
  if (hops < 10) snprintf(buf, sizeof(buf), "%uSt", (unsigned)hops);
  else snprintf(buf, sizeof(buf), "%uS", (unsigned)(hops > 99 ? 99 : hops));
  return buf;
}

std::string snrShort(float snr) {
  char buf[8];
  snprintf(buf, sizeof(buf), "%+d", (int)(snr < 0 ? snr - 0.5f : snr + 0.5f));
  std::string s = buf;
  return s.size() >= 3 ? s : std::string(3 - s.size(), ' ') + s;
}

std::string payloadTypeName(uint8_t type) {
  switch (type) {
    case 0x00: return "Anfrage";
    case 0x01: return "Antwort";
    case 0x02: return "Direkttext";
    case 0x03: return "Quittung";
    case 0x04: return "Advert";
    case 0x05: return "Kanaltext";
    case 0x06: return "Kanaldaten";
    case 0x07: return "Anmeldung";
    case 0x08: return "Pfad";
    case 0x09: return "Trace";
    case 0x0A: return "Mehrteilig";
    case 0x0B: return "Steuerung";
    default: {
      char buf[12];
      snprintf(buf, sizeof(buf), "Typ %u", (unsigned)type);
      return buf;
    }
  }
}

std::string formatPath(const std::vector<uint8_t>& path, uint8_t hash_size) {
  if (path.empty()) return "direkt gehört";
  if (hash_size < 1) hash_size = 1;
  std::string s = "[";
  char buf[4];
  for (size_t i = 0; i < path.size(); i++) {
    if (i > 0 && i % hash_size == 0) s += ' ';
    snprintf(buf, sizeof(buf), "%02x", path[i]);
    s += buf;
  }
  return s + "]";
}

static std::string routeText(uint8_t route_type, ScopeMatch scope, uint16_t code, const std::string& region,
                             const std::string& other) {
  bool flood = route_type == 0 || route_type == 1;
  std::string s = flood ? "Flut" : "direkt";
  if (route_type == 1 || route_type == 2) return s + ", ohne Region";
  if (scope == ScopeMatch::OURS) return s + ", Region " + region;
  if (!other.empty()) return s + ", fremde Region " + other;
  char buf[40];
  snprintf(buf, sizeof(buf), ", fremde Region (%04x)", (unsigned)code);
  return s + buf;
}

std::string describeRx(const RxInfo& rx, const std::string& region) {
  uint8_t hs = rx.hash_size < 1 ? 1 : rx.hash_size;
  size_t hops = rx.path.size() / hs;
  char sig[40];
  snprintf(sig, sizeof(sig), "%d dBm, SNR %.1f", rx.rssi, rx.snr);
  std::string dev = rx.has_dev ? ", Abw. " + formatKhz(rx.dev_khz) + " kHz" : std::string();

  if (rx.echo) {
    // The last hop in the path is the station that sent it last
    std::string last;
    if (hops > 0) {
      std::vector<uint8_t> tail(rx.path.end() - hs, rx.path.end());
      last = formatPath(tail, hs);
    }
    char age[24];
    snprintf(age, sizeof(age), "%.1f s", rx.echo_age_ms / 1000.0f);
    return "Funk << ECHO: eigenes Paket nach " + std::string(age) + " von " + last + " weitergesendet, " +
           std::to_string(hops) + " Station(en) " + formatPath(rx.path, hs) + ", " + sig + dev;
  }

  std::string s = "Funk << " + payloadTypeName(rx.payload_type) + ", " +
                  routeText(rx.route_type, rx.scope, rx.transport_code, region, rx.other_region) + ", ";
  if (hops == 0) s += "direkt gehört";
  else s += std::to_string(hops) + " Station(en) " + formatPath(rx.path, hs);
  s += ", ";
  s += sig;
  s += dev;
  if (rx.our_channel) s += ", eigener Kanal";
  return s;
}

std::string describeTx(uint8_t payload_type, uint8_t route_type, const std::string& region, int bytes) {
  std::string s = "Funk >> " + payloadTypeName(payload_type) + ", ";
  if (route_type == 2 || route_type == 3) s += "direkt, ";   // zero hop: nobody forwards it
  if (route_type == 0 || route_type == 3) s += "Region " + region;
  else s += "ohne Region";
  return s + ", " + std::to_string(bytes) + " Byte";
}

}  // namespace bf
