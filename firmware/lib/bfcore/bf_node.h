// Buschfunk – message logic (platform independent, testable on the PC)
//
// This class knows neither radio nor display. It only decides:
//  - Is a received message new or a retry?
//  - When is a receipt ("delivered"/"read") sent?
//  - When is an own message retried because receipts are missing?
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>
#include "bf_proto.h"

namespace bf {

struct InMsg {
  uint32_t id = 0;
  std::string from;
  std::string text;
  uint32_t rx_uptime_s = 0;   // Node::uptimeS() at reception (only valid if !from_prev_boot)
  uint32_t rx_unix = 0;       // wall-clock time at reception (0 = clock was not set)
  uint8_t hops = 0;           // number of repeaters it came through
  bool acked = false;         // acknowledged with the button
  bool from_prev_boot = false;
};

enum : uint8_t { PEER_DELIVERED = 1, PEER_READ = 2 };

struct PeerState {
  std::string name;
  uint8_t state = 0;
};

struct OutMsg {
  uint32_t id = 0;
  uint32_t timestamp = 0;
  std::string text;
  uint8_t attempts = 0;        // attempts sent so far
  bool retrying = false;       // still waiting for receipts
  uint32_t next_retry_ms = 0;
  uint32_t sent_uptime_s = 0;  // Node::uptimeS() when first sent
  std::vector<PeerState> peers;

  int deliveredCount() const { return (int)peers.size(); }
  int readCount() const {
    int n = 0;
    for (const auto& p : peers) if (p.state >= PEER_READ) n++;
    return n;
  }
};

// Interface to the "outside world" – implemented by the firmware (or by the test).
class NodeHost {
 public:
  virtual ~NodeHost() {}
  virtual bool radioSendText(const TextMsg& msg) = 0;
  virtual bool radioSendCtrl(const CtrlMsg& msg) = 0;
  virtual uint32_t uniqueTimestamp() = 0;                  // strictly monotonically increasing
  virtual uint32_t unixTime() = 0;                         // 0 = clock not set
  virtual uint32_t randomRange(uint32_t lo, uint32_t hi) = 0;   // lo <= x < hi

  virtual void onIncoming(const InMsg& msg) {}             // new message -> alarm
  virtual void onReceipt(const OutMsg& msg, const std::string& peer, uint8_t state) {}
  virtual void onGaveUp(const OutMsg& msg) {}              // all retries without success
  virtual void onPong(const std::string& peer, uint8_t hops, float snr) {}
  virtual void onInboxChanged() {}                         // save the inbox
};

class Node {
 public:
  static const size_t INBOX_CAPACITY = 12;
  static const size_t OUTBOX_CAPACITY = 4;
  static const uint8_t MAX_ATTEMPTS = 4;      // 1 transmission + 3 retries

  Node(NodeHost& host, const std::string& name, uint8_t expected_peers);

  void setName(const std::string& name) { _name = name; }
  void setExpectedPeers(uint8_t n) { _expected_peers = n; }
  const std::string& name() const { return _name; }

  // --- Sending ---
  // Returns the message ID, or 0 on error (empty / too long / radio busy).
  uint32_t send(const std::string& text, uint32_t now_ms);
  // Range test. direct = zero-hop ping (continuous test): only houses in direct range answer,
  // and their answer is zero-hop too. Returns the ping reference, 0 = not sent.
  uint32_t ping(uint32_t now_ms, bool direct = false);

  // --- Receiving (called by the radio) ---
  void handleText(const TextMsg& msg, uint8_t hops, uint32_t now_ms);
  void handleCtrl(const CtrlMsg& msg, uint8_t hops, float snr, uint32_t now_ms);

  // --- Acknowledging (button) ---
  bool ack(uint32_t id, uint32_t now_ms);

  // Clear history: all read received messages and all completed sent messages.
  // Unread messages stay (they still need to be acknowledged), as do transmissions still
  // waiting for confirmation. Returns the number of removed entries.
  int clearHistory();

  // Call regularly (retries, delayed receipts).
  void tick(uint32_t now_ms);

  // --- State for the display ---
  const std::vector<InMsg>& inbox() const { return _inbox; }       // oldest first
  const std::vector<OutMsg>& outbox() const { return _outbox; }    // oldest first
  const InMsg* firstUnread() const;
  int unreadCount() const;
  const OutMsg* lastSent() const { return _outbox.empty() ? nullptr : &_outbox.back(); }

  // Age of a received message in seconds; false = unknown (before reboot, clock not set)
  bool ageOf(const InMsg& msg, uint32_t now_ms, uint32_t& age_s) const;
  // Age of a sent message in seconds
  uint32_t sentAgeS(const OutMsg& msg, uint32_t now_ms) const;

  // Seconds since start. Unlike millis()/1000 it keeps counting past the millis() overflow
  // after 49.7 days, provided the node sees `now_ms` at least once every 24 days (tick()).
  uint32_t uptimeS(uint32_t now_ms) const;

  // --- Saving/loading the inbox (survives power loss) ---
  void serializeInbox(std::vector<uint8_t>& out) const;
  bool deserializeInbox(const uint8_t* data, size_t len);

  // Delay before retry no. `attempt` (1..3), in seconds.
  static uint32_t retryDelaySeconds(uint8_t attempt);

 private:
  struct PendingCtrl {
    Ctrl type;
    uint32_t ref;
    uint32_t due_ms;
  };

  void scheduleCtrl(Ctrl type, uint32_t ref, uint32_t due_ms);
  InMsg* findInbox(uint32_t id);
  OutMsg* findOutbox(uint32_t id);

  NodeHost& _host;
  std::string _name;
  uint8_t _expected_peers;
  std::vector<InMsg> _inbox;
  std::vector<OutMsg> _outbox;
  std::vector<PendingCtrl> _pending;

  // IDs of cleared messages: if a retry arrives later, it must not show up as a new
  // message. (own = sent by us)
  struct Cleared {
    uint32_t id;
    bool own;
  };
  std::vector<Cleared> _cleared;
  uint32_t _ping_ref = 0;

  // millis() overflow tracking for uptimeS()
  mutable uint32_t _last_now_ms = 0;
  mutable uint32_t _wraps = 0;
  mutable bool _uptime_started = false;
};

}  // namespace bf
