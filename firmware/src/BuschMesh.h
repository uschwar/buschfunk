// Buschfunk – connection to the MeshCore radio network
//
// We use MeshCore as a library and only derive from the base class mesh::Mesh.
// The device is a silent participant: it sends no "adverts" (so it appears in no
// node list) and uses exactly one encrypted group channel.
#pragma once
#include <Arduino.h>
#include <Mesh.h>
#include <bf_node.h>
#include <bf_diag.h>
#include <bf_probe.h>
#include <bf_freq.h>
#include <array>
#include "Settings.h"   // BF_DEFAULT_PATH_HASH_SIZE

class BuschMesh : public mesh::Mesh {
 public:
  BuschMesh(mesh::Radio& radio, mesh::MillisecondClock& ms, mesh::RNG& rng, mesh::RTCClock& rtc,
            mesh::PacketManager& mgr, mesh::MeshTables& tables);

  void setNode(bf::Node* node) { _node = node; }
  void setChannelKey(const uint8_t key[16]);
  void clearChannel() { _has_channel = false; }
  void setScope(const std::string& region);      // empty = no region
  void setRelay(bool on) { _relay = on; }
  void setPathHashSize(uint8_t n) { _path_hash_size = (n >= 1 && n <= 3) ? n : BF_DEFAULT_PATH_HASH_SIZE; }

  // Radio log ("/log an", recording): every line goes to this function
  typedef void (*LogFn)(const std::string& line);
  void setLog(LogFn fn) { _log = fn; }
  bool logging() const { return _log != nullptr; }
  std::string selfHash() const;    // own ID in the forwarding path, e.g. "3a"

  // Frequency deviation of the packet just received (kHz, sender minus own tuned frequency,
  // see bf_freq.h). Set by main.cpp only for radios that can measure it; false = no value.
  typedef bool (*DeviationFn)(float& dev_khz);
  void setDeviationReader(DeviationFn fn) { _read_dev = fn; }
  bool measuresDeviation() const { return _read_dev != nullptr; }
  const bf::FreqDeviation& deviation() const { return _dev; }
  void clearDeviation() { _dev.clear(); }   // after every change of the tuned frequency

  bool sendText(const bf::TextMsg& msg);
  bool sendCtrl(const bf::CtrlMsg& msg);
  // Echo test: sends a probe of the current round (scoped = with the own region code)
  bool sendProbe(const bf::CtrlMsg& msg, bool scoped);
  bf::ProbeTest& probe() { return _probe; }
  const bf::ProbeTest& probe() const { return _probe; }

  // --- Statistics for the status display ---
  uint32_t packetsHeard() const { return _heard; }          // all MeshCore packets (including foreign ones)
  uint32_t packetsOurs() const { return _ours; }            // packets of our channel
  uint32_t packetsRelayed() const { return _relayed; }
  uint32_t echoes() const { return _echo.count(); }        // own packets that someone forwarded
  const bf::RadioDiag& diag() const { return _diag; }       // for /diagnose and the recording
  int noiseFloor() const { return _radio->getNoiseFloor(); } // 0 = not measured yet
  bool everHeard() const { return _heard > 0; }
  uint32_t lastHeardMs() const { return _last_heard_ms; }
  float lastRssi() const { return _last_rssi; }
  float lastSnr() const { return _last_snr; }

 protected:
  int searchChannelsByHash(const uint8_t* hash, mesh::GroupChannel channels[], int max_matches) override;
  void onGroupDataRecv(mesh::Packet* packet, uint8_t type, const mesh::GroupChannel& channel,
                       uint8_t* data, size_t len) override;
  bool allowPacketForward(const mesh::Packet* packet) override;
  float getAirtimeBudgetFactor() const override { return 9.0f; }   // at most 10 % airtime (EU 869.4–869.65 MHz)
  void logRx(mesh::Packet* packet, int len, float score) override;
  void logTx(mesh::Packet* packet, int len) override;
  void logTxFail(mesh::Packet* packet, int len) override;
  void onAdvertRecv(mesh::Packet* packet, const mesh::Identity& id, uint32_t timestamp, const uint8_t* app_data,
                    size_t app_data_len) override;

 private:
  // use_scope = false: without region code even if one is set; hash_out = packet ID
  // zero_hop: only devices in direct range hear it, nobody forwards it (no region needed)
  bool sendGroup(uint8_t type, const uint8_t* data, size_t len, bool use_scope = true, uint64_t* hash_out = nullptr,
                 bool zero_hop = false);
  static uint64_t packetHash(const mesh::Packet* packet);

  bf::Node* _node = nullptr;
  mesh::GroupChannel _channel;
  bool _has_channel = false;
  bool _has_scope = false;
  uint8_t _scope_key[16] = {0};
  std::string _scope_name;
  // Keys of the known regions (bf::knownRegions()), to name the region of foreign packets
  std::vector<std::array<uint8_t, 16>> _known_keys;
  std::string recogniseRegion(mesh::Packet* packet);
  bool _relay = true;
  uint8_t _path_hash_size = BF_DEFAULT_PATH_HASH_SIZE;
  const mesh::Packet* _relay_candidate = nullptr;
  LogFn _log = nullptr;
  bf::EchoTracker _echo;
  bf::RadioDiag _diag;
  bf::ProbeTest _probe;
  DeviationFn _read_dev = nullptr;
  bf::FreqDeviation _dev;

  uint32_t _heard = 0, _ours = 0, _relayed = 0;
  uint32_t _last_heard_ms = 0;
  float _last_rssi = 0, _last_snr = 0;
};
