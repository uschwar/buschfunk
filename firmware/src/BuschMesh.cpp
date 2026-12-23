#include "BuschMesh.h"
#include <helpers/TransportKeyStore.h>   // TransportKey::calcTransportCode (region/scope)
#include <helpers/AdvertDataHelpers.h>   // names of other stations from their adverts
#include <bf_proto.h>
#include <bf_text.h>
#include <bf_regions.h>

// Forward our own packets over at most this many stations
#define BF_RELAY_MAX_HOPS 8

BuschMesh::BuschMesh(mesh::Radio& radio, mesh::MillisecondClock& ms, mesh::RNG& rng, mesh::RTCClock& rtc,
                     mesh::PacketManager& mgr, mesh::MeshTables& tables)
    : mesh::Mesh(radio, ms, rng, rtc, mgr, tables) {
  memset(&_channel, 0, sizeof(_channel));
}

void BuschMesh::setChannelKey(const uint8_t key[16]) {
  // As with MeshCore channels with a 128-bit key: key in the first 16 bytes, rest zero.
  memset(_channel.secret, 0, sizeof(_channel.secret));
  memcpy(_channel.secret, key, 16);
  mesh::Utils::sha256(_channel.hash, sizeof(_channel.hash), _channel.secret, 16);
  _has_channel = true;
}

// MeshCore "hashtag region": key = SHA-256("#name"), first 16 bytes
static void regionKey(const std::string& region, uint8_t key[16]) {
  std::string tag = (region[0] == '#') ? region : ("#" + region);
  mesh::Utils::sha256(key, 16, (const uint8_t*)tag.data(), (int)tag.size());
}

void BuschMesh::setScope(const std::string& region) {
  _scope_name = region;
  if (region.empty()) {
    _has_scope = false;
    return;
  }
  regionKey(region, _scope_key);
  _has_scope = true;
}

std::string BuschMesh::recogniseRegion(mesh::Packet* packet) {
  if (_known_keys.empty()) {
    for (const auto& r : bf::knownRegions()) {
      std::array<uint8_t, 16> k;
      regionKey(r, k.data());
      _known_keys.push_back(k);
    }
  }
  for (size_t i = 0; i < _known_keys.size(); i++) {
    TransportKey key;
    memcpy(key.key, _known_keys[i].data(), sizeof(key.key));
    if (key.calcTransportCode(packet) == packet->transport_codes[0]) return bf::knownRegions()[i];
  }
  return "";
}

int BuschMesh::searchChannelsByHash(const uint8_t* hash, mesh::GroupChannel channels[], int max_matches) {
  if (!_has_channel || max_matches < 1) return 0;
  if (memcmp(hash, _channel.hash, PATH_HASH_SIZE) != 0) return 0;
  channels[0] = _channel;
  return 1;
}

void BuschMesh::onGroupDataRecv(mesh::Packet* packet, uint8_t type, const mesh::GroupChannel& channel,
                                uint8_t* data, size_t len) {
  // Only packets that could be decrypted with OUR key arrive here.
  _ours++;
  // may be forwarded (once), see allowPacketForward(). Only floods are ever forwarded; a zero-hop
  // packet must not leave a pointer behind that a later packet from the pool could match.
  _relay_candidate = packet->isRouteFlood() ? packet : nullptr;
  if (_node == nullptr) return;

  uint8_t hops = packet->isRouteFlood() ? packet->getPathHashCount() : 0;
  uint32_t now = millis();

  if (type == PAYLOAD_TYPE_GRP_TXT) {
    bf::TextMsg msg;
    if (!bf::decodeText(data, len, msg)) return;

    // Follow the clock: if another device has a later (= presumably set) time, we adopt it.
    uint32_t ours = getRTCClock()->getCurrentTime();
    if (msg.timestamp > ours && msg.timestamp - ours < 20UL * 365 * 86400) {
      getRTCClock()->setCurrentTime(msg.timestamp);
    }
    _diag.peerHeard(msg.sender, hops, packet->getSNR(), now);
    _node->handleText(msg, hops, now);
  } else if (type == PAYLOAD_TYPE_GRP_DATA) {
    bf::CtrlMsg msg;
    if (!bf::decodeCtrl(data, len, msg)) return;
    // Echo test of another house: never forward it. Its echo must come from a station
    // outside the family, otherwise the test would claim a network that is not there.
    if (msg.type == bf::Ctrl::PROBE) _relay_candidate = nullptr;
    _diag.peerHeard(msg.sender, hops, packet->getSNR(), now);
    _node->handleCtrl(msg, hops, packet->getSNR(), now);
  }
}

bool BuschMesh::allowPacketForward(const mesh::Packet* packet) {
  // We are NOT a general repeater. We only forward packets of our own channel,
  // so that the three houses can act as relay stations for each other.
  bool ours = (packet == _relay_candidate);
  _relay_candidate = nullptr;
  if (!_relay || !ours || !_has_channel || !packet->isRouteFlood()) return false;
  // Second safeguard against a stale pointer: packet type and channel hash must match.
  uint8_t type = packet->getPayloadType();
  if (type != PAYLOAD_TYPE_GRP_TXT && type != PAYLOAD_TYPE_GRP_DATA) return false;
  if (packet->payload_len < 1 || packet->payload[0] != _channel.hash[0]) return false;
  if (packet->getPathHashCount() >= BF_RELAY_MAX_HOPS) return false;
  _relayed++;
  return true;
}

uint64_t BuschMesh::packetHash(const mesh::Packet* packet) {
  // Same ID as MeshCore uses for duplicate detection: over type and payload, without path.
  // A forwarded packet therefore has the same ID as the original.
  uint8_t h[MAX_HASH_SIZE];
  packet->calculatePacketHash(h);
  uint64_t v = 0;
  memcpy(&v, h, sizeof(v) < sizeof(h) ? sizeof(v) : sizeof(h));
  return v;
}

std::string BuschMesh::selfHash() const {
  std::string s;
  char buf[4];
  for (int i = 0; i < _path_hash_size; i++) {
    snprintf(buf, sizeof(buf), "%02x", self_id.pub_key[i]);
    s += buf;
  }
  return s;
}

void BuschMesh::logRx(mesh::Packet* packet, int len, float score) {
  uint32_t now = millis();
  _heard++;
  _last_heard_ms = now;
  _last_rssi = _radio->getLastRSSI();
  _last_snr = _radio->getLastSNR();
  // Like RSSI and SNR, the radio still holds the frequency error of exactly this packet: logRx()
  // runs in the same Dispatcher::checkRecv() call right after recvRaw(), long before the next
  // packet's preamble could have arrived (16 symbols, about 65 ms at SF8/62.5 kHz).
  float dev_khz = 0;
  bool has_dev = _read_dev != nullptr && _read_dev(dev_khz);

  // Region of the packet from our point of view
  bf::ScopeMatch scope;
  if (!packet->hasTransportCodes()) {
    scope = bf::ScopeMatch::NONE;
  } else if (_has_scope) {
    TransportKey key;
    memcpy(key.key, _scope_key, sizeof(key.key));
    scope = key.calcTransportCode(packet) == packet->transport_codes[0] ? bf::ScopeMatch::OURS : bf::ScopeMatch::OTHER;
  } else {
    scope = bf::ScopeMatch::OTHER;
  }
  _diag.packetScope(scope);
  std::string other_region;
  if (scope == bf::ScopeMatch::OTHER) {
    other_region = recogniseRegion(packet);
    _diag.otherRegion(other_region);
  }

  // Who sent this packet? For flood packets the last sender is at the end of the path.
  uint8_t hs = packet->getPathHashSize();
  uint8_t hop_count = packet->getPathHashCount();
  const uint8_t* last_hop = nullptr;
  if (packet->isRouteFlood() && hop_count > 0 && hs <= 3) {
    last_hop = &packet->path[(hop_count - 1) * hs];
    _diag.neighbourHeard(last_hop, hs, packet->getSNR(), now);
  } else if (packet->isRouteFlood() && packet->getPayloadType() == PAYLOAD_TYPE_ADVERT && packet->payload_len >= 3) {
    _diag.neighbourHeard(packet->payload, hs <= 3 ? hs : 1, packet->getSNR(), now);   // advert: sender = key
  }

  // Echo of an own packet? (Always counted, even without the log – see /status.)
  uint32_t age = 0;
  uint64_t hash = packet->isRouteFlood() ? packetHash(packet) : 0;
  bool echo = packet->isRouteFlood() && _echo.isEcho(hash, now, age);
  if (echo) {
    _echo.countEcho();
    _diag.echoHeard(last_hop, hs, hop_count, now);
  }
  bool our_channel = _has_channel &&
                     (packet->getPayloadType() == PAYLOAD_TYPE_GRP_TXT || packet->getPayloadType() == PAYLOAD_TYPE_GRP_DATA) &&
                     packet->payload_len > 0 && packet->payload[0] == _channel.hash[0];
  if (has_dev) {
    // Only packets whose sender is certain count: foreign packets come from the network (houses
    // never forward them); our channel heard directly comes from a house. Our channel via a
    // station may have been relayed by a house or a repeater, so it is left out.
    bf::DevSource src = !our_channel ? bf::DevSource::NETWORK
                        : hop_count == 0 ? bf::DevSource::HOUSE : bf::DevSource::UNKNOWN;
    _dev.add(dev_khz, src);
  }
  if (_probe.running() || _probe.roundNo() > 0) {
    bool probe_echo = echo && hs <= 3 &&
                      _probe.heard(hash, packet->path, hop_count, hs, packet->getSNR(), (int)_last_rssi, now);
    if (!probe_echo && !echo && !our_channel && _probe.running()) _probe.heardOther();
  }

  if (_log == nullptr) return;

  bf::RxInfo rx;
  rx.payload_type = packet->getPayloadType();
  rx.route_type = packet->getRouteType();
  rx.transport_code = packet->transport_codes[0];
  rx.other_region = other_region;
  rx.scope = scope;
  rx.hash_size = hs;
  if (packet->isRouteFlood()) rx.path.assign(packet->path, packet->path + packet->getPathByteLen());
  rx.our_channel = our_channel;
  rx.echo = echo;
  rx.echo_age_ms = age;
  rx.rssi = (int)_last_rssi;
  rx.snr = packet->getSNR();
  rx.has_dev = has_dev;
  rx.dev_khz = dev_khz;
  _log(bf::describeRx(rx, _scope_name));
}

void BuschMesh::onAdvertRecv(mesh::Packet* packet, const mesh::Identity& id, uint32_t timestamp,
                             const uint8_t* app_data, size_t app_data_len) {
  // Only remember names (for diagnostics). We keep no contact list and do not reply.
  if (app_data_len < 1) return;
  AdvertDataParser parser(app_data, (uint8_t)(app_data_len > 255 ? 255 : app_data_len));
  if (!parser.isValid() || !parser.hasName()) return;
  std::string name = bf::sanitize(parser.getName());
  _diag.learnName(id.pub_key, name);
  if (_log != nullptr) _log("Funk -- Advert: [" + bf::idHex(id.pub_key, 3) + "] " + name);
}

void BuschMesh::logTx(mesh::Packet* packet, int len) {
  // Only remember own flood packets (forwarded foreign packets say nothing about us)
  if (packet->isRouteFlood() && packet->getPathHashCount() == 0) {
    uint64_t hash = packetHash(packet);
    _echo.remember(hash, millis());
    _probe.sent(hash, millis());
  }
  if (_log == nullptr) return;
  std::string region = packet->hasTransportCodes() ? _scope_name : std::string();
  std::string line = bf::describeTx(packet->getPayloadType(), packet->getRouteType(), region, len);
  if (packet->getPathHashCount() > 0) line += " (weitergereicht)";
  _log(line);
}

void BuschMesh::logTxFail(mesh::Packet* packet, int len) {
  if (packet->isRouteFlood() && packet->getPathHashCount() == 0) _probe.sendFailed(packetHash(packet), millis());
  if (_log == nullptr) return;
  _log("Funk !! Senden fehlgeschlagen: " + bf::payloadTypeName(packet->getPayloadType()) + ", " +
       std::to_string(len) + " Byte");
}

bool BuschMesh::sendGroup(uint8_t type, const uint8_t* data, size_t len, bool use_scope, uint64_t* hash_out,
                          bool zero_hop) {
  if (!_has_channel) return false;
  mesh::Packet* pkt = createGroupDatagram(type, _channel, data, len);
  if (pkt == nullptr) return false;   // packet pool full
  // The ID covers type and payload only, so it is already final here (see packetHash)
  if (hash_out != nullptr) *hash_out = packetHash(pkt);

  if (zero_hop) {
    sendZeroHop(pkt);
    return true;
  }

  if (_has_scope && use_scope) {
    TransportKey key;
    memcpy(key.key, _scope_key, sizeof(key.key));
    uint16_t codes[2];
    codes[0] = key.calcTransportCode(pkt);
    codes[1] = 0;
    sendFlood(pkt, codes, 0, _path_hash_size);
  } else {
    sendFlood(pkt, (uint32_t)0, _path_hash_size);
  }
  return true;
}

bool BuschMesh::sendText(const bf::TextMsg& msg) {
  uint8_t buf[bf::MAX_PLAIN_BYTES + 1];
  size_t len = bf::encodeText(buf, sizeof(buf), msg);
  if (len == 0) return false;
  return sendGroup(PAYLOAD_TYPE_GRP_TXT, buf, len);
}

bool BuschMesh::sendCtrl(const bf::CtrlMsg& msg) {
  uint8_t buf[bf::MAX_CTRL_BYTES];
  size_t len = bf::encodeCtrl(buf, sizeof(buf), msg);
  if (len == 0) return false;
  // direct ping (recording): ping and answers stay in direct range (see bf::isZeroHop)
  return sendGroup(PAYLOAD_TYPE_GRP_DATA, buf, len, true, nullptr, bf::isZeroHop(msg.type));
}

bool BuschMesh::sendProbe(const bf::CtrlMsg& msg, bool scoped) {
  uint8_t buf[bf::MAX_CTRL_BYTES];
  size_t len = bf::encodeCtrl(buf, sizeof(buf), msg);
  if (len == 0) return false;
  uint64_t hash = 0;
  if (!sendGroup(PAYLOAD_TYPE_GRP_DATA, buf, len, scoped, &hash)) return false;
  _probe.queued(hash, millis());
  return true;
}
