// Buschfunk – radio log for troubleshooting (platform independent, testable on the PC)
//
// With "/log an" (and during a recording) the device writes every heard and sent radio packet
// as a line to USB and phone (or to the recording file). The most important part is echo detection: when a repeater forwards our own
// packet, we hear it a second time. This shows without a second device whether the
// community network carries our packets at all.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>
#include <utility>

namespace bf {

// Remembers the IDs (packet hash) of the most recently sent own packets.
class EchoTracker {
 public:
  static const size_t SIZE = 8;                  // number of own packets to remember
  static const uint32_t WINDOW_MS = 120000;      // echoes after more than 2 minutes do not count

  void remember(uint64_t hash, uint32_t now_ms);
  // true = the packet is an echo of an own packet; age_ms = time since sending
  bool isEcho(uint64_t hash, uint32_t now_ms, uint32_t& age_ms) const;
  uint32_t count() const { return _count; }     // echoes detected since start
  void countEcho() { _count++; }
  void resetCount() { _count = 0; }

 private:
  struct Entry { uint64_t hash = 0; uint32_t sent_ms = 0; bool used = false; };
  Entry _e[SIZE];
  size_t _next = 0;
  uint32_t _count = 0;
};

// Region of a heard packet, relative to our configured region
enum class ScopeMatch : uint8_t {
  NONE = 0,     // packet without region code
  OURS = 1,     // code matches our region
  OTHER = 2,    // code of another region (or we have none configured)
};

struct RxInfo {
  uint8_t payload_type = 0;   // MeshCore PAYLOAD_TYPE_*
  uint8_t route_type = 0;     // MeshCore ROUTE_TYPE_* (0 flood+region, 1 flood, 2 direct, 3 direct+region)
  ScopeMatch scope = ScopeMatch::NONE;
  uint16_t transport_code = 0;
  std::string other_region;            // OTHER: recognised region name ("" = unknown)
  uint8_t hash_size = 1;               // bytes per station in the path
  std::vector<uint8_t> path;           // path bytes (hops * hash_size)
  bool our_channel = false;            // first payload byte = our channel hash
  bool echo = false;
  uint32_t echo_age_ms = 0;
  int rssi = 0;
  float snr = 0;
  bool has_dev = false;                // frequency deviation measured (SX127x only)
  float dev_khz = 0;                   // sender minus own tuned frequency, kHz (see bf_freq.h)
};

// ---------------------------------------------------------------------------
// Radio diagnostics: whom does the device hear? (for /diagnose and the recording)
// ---------------------------------------------------------------------------

// Another Buschfunk device (house), recognised by its name in channel packets
struct HeardPeer {
  std::string name;
  uint32_t last_ms = 0;
  uint8_t hops = 0;          // 0 = heard directly
  float snr = 0;
  uint32_t count = 0;
};

// A station we hear directly (last hop in the path, or sender of an advert)
struct Neighbour {
  uint8_t id[3] = {0, 0, 0};
  uint8_t id_len = 1;
  uint32_t last_ms = 0;
  float snr = 0;
  uint32_t count = 0;
  std::string name;          // learned from adverts, otherwise empty
};

struct EchoInfo {
  bool valid = false;
  uint8_t from[3] = {0, 0, 0};
  uint8_t from_len = 1;
  uint8_t hops = 0;
  uint32_t at_ms = 0;
};

class RadioDiag {
 public:
  static const size_t MAX_PEERS = 8;
  static const size_t MAX_NEIGHBOURS = 16;
  static const size_t MAX_NAMES = 24;

  void peerHeard(const std::string& name, uint8_t hops, float snr, uint32_t now_ms);
  void neighbourHeard(const uint8_t* id, uint8_t id_len, float snr, uint32_t now_ms);
  // Name of a station from its advert (pub_key: at least 3 bytes)
  void learnName(const uint8_t* pub_key, const std::string& name);
  void echoHeard(const uint8_t* from, uint8_t from_len, uint8_t hops, uint32_t now_ms);
  void packetScope(ScopeMatch m);
  // A packet with a foreign region: name if recognised, "" = unknown
  void otherRegion(const std::string& name);

  std::vector<HeardPeer> peers() const;          // most recently heard first
  std::vector<Neighbour> neighbours() const;     // most recently heard first, with names
  std::string nameFor(const uint8_t* id, uint8_t id_len) const;   // learned from adverts, "" = unknown
  const EchoInfo& lastEcho() const { return _echo; }
  uint32_t scopeCount(ScopeMatch m) const { return _scope[(int)m]; }
  // Foreign regions heard, most packets first; "" = unknown region. At most MAX_REGIONS.
  static const size_t MAX_REGIONS = 8;
  std::vector<std::pair<std::string, uint32_t>> otherRegions() const;

 private:
  struct Name { uint8_t prefix[3]; std::string name; uint32_t seq; };

  std::vector<HeardPeer> _peers;
  std::vector<Neighbour> _neigh;
  std::vector<Name> _names;
  uint32_t _name_seq = 0;
  EchoInfo _echo;
  uint32_t _scope[3] = {0, 0, 0};
  std::vector<std::pair<std::string, uint32_t>> _regions;
};

// "at-vbg 12, ch 3, ? 2" (foreign regions for /diagnose; "?" = not recognised)
std::string otherRegionsText(const std::vector<std::pair<std::string, uint32_t>>& v);

// Short age in at most 3 characters: "5s", "12m", "3h", "9d"
std::string shortAge(uint32_t seconds);

// Station ID as hex, e.g. "c2"
std::string idHex(const uint8_t* id, uint8_t len);

// Helpers for fixed-width text lines
std::string fitCols(const std::string& s, size_t cols);      // exactly `cols` characters (cut or padded)
std::string rightAlign(const std::string& s, size_t cols);   // padded on the left
std::string hopsShort(uint8_t hops);                         // "dir", "3St", "12S"
std::string snrShort(float snr);                             // " +6", "-12" (at least 3 characters)

// Fixed-width lines for /diagnose
//   "Elternhaus  2m dir+6"   or  "Bruderhaus 15m 3 Stat"
std::string peerLine(const HeardPeer& p, uint32_t now_ms);
//   "Musterdorf-N  2m  +6"   or  "[c2]          5m  -3"
std::string neighbourLine(const Neighbour& n, uint32_t now_ms);

// Short German name of a MeshCore packet type, e.g. "Kanaltext"
std::string payloadTypeName(uint8_t type);

// Path as hex IDs, e.g. "[a3 7f]"; empty = "direkt gehört" (heard directly)
std::string formatPath(const std::vector<uint8_t>& path, uint8_t hash_size);

// One log line for a heard packet
std::string describeRx(const RxInfo& rx, const std::string& region);

// One log line for a sent packet
std::string describeTx(uint8_t payload_type, uint8_t route_type, const std::string& region, int bytes);

}  // namespace bf
