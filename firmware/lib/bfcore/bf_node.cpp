#include "bf_node.h"
#include "bf_text.h"

namespace bf {

static bool isDue(uint32_t now_ms, uint32_t due_ms) {
  return (int32_t)(now_ms - due_ms) >= 0;   // also works across millis() overflow
}

Node::Node(NodeHost& host, const std::string& name, uint8_t expected_peers)
    : _host(host), _name(name), _expected_peers(expected_peers) {}

int Node::clearHistory() {
  static const size_t CLEARED_CAPACITY = INBOX_CAPACITY + OUTBOX_CAPACITY;
  int removed = 0;
  bool inbox_changed = false;
  for (size_t i = 0; i < _inbox.size();) {
    if (!_inbox[i].acked) { i++; continue; }
    _cleared.push_back({_inbox[i].id, false});
    _inbox.erase(_inbox.begin() + i);
    removed++;
    inbox_changed = true;
  }
  for (size_t i = 0; i < _outbox.size();) {
    if (_outbox[i].retrying) { i++; continue; }
    _cleared.push_back({_outbox[i].id, true});
    _outbox.erase(_outbox.begin() + i);
    removed++;
  }
  if (_cleared.size() > CLEARED_CAPACITY) _cleared.erase(_cleared.begin(), _cleared.end() - CLEARED_CAPACITY);
  if (inbox_changed) _host.onInboxChanged();
  return removed;
}

uint32_t Node::retryDelaySeconds(uint8_t attempt) {
  switch (attempt) {
    case 1: return 60;
    case 2: return 120;
    default: return 240;
  }
}

InMsg* Node::findInbox(uint32_t id) {
  for (auto& m : _inbox) if (m.id == id) return &m;
  return nullptr;
}

OutMsg* Node::findOutbox(uint32_t id) {
  for (auto& m : _outbox) if (m.id == id) return &m;
  return nullptr;
}

const InMsg* Node::firstUnread() const {
  for (const auto& m : _inbox) if (!m.acked) return &m;
  return nullptr;
}

int Node::unreadCount() const {
  int n = 0;
  for (const auto& m : _inbox) if (!m.acked) n++;
  return n;
}

uint32_t Node::uptimeS(uint32_t now_ms) const {
  uint32_t step = now_ms - _last_now_ms;   // forward distance, also across the overflow
  if (!_uptime_started) {
    _uptime_started = true;
    _last_now_ms = now_ms;
  } else if (step < 0x80000000u) {                // moved forward (a stale, slightly older `now` is ignored)
    if (now_ms < _last_now_ms) _wraps++;
    _last_now_ms = now_ms;
  }
  uint64_t ms = ((uint64_t)_wraps << 32) | now_ms;
  return (uint32_t)(ms / 1000);
}

uint32_t Node::sentAgeS(const OutMsg& msg, uint32_t now_ms) const {
  uint32_t up = uptimeS(now_ms);
  return up >= msg.sent_uptime_s ? up - msg.sent_uptime_s : 0;
}

bool Node::ageOf(const InMsg& msg, uint32_t now_ms, uint32_t& age_s) const {
  if (!msg.from_prev_boot) {
    uint32_t up = uptimeS(now_ms);
    age_s = (up >= msg.rx_uptime_s) ? (up - msg.rx_uptime_s) : 0;
    return true;
  }
  uint32_t now_unix = _host.unixTime();
  if (msg.rx_unix != 0 && now_unix >= msg.rx_unix) {
    age_s = now_unix - msg.rx_unix;
    return true;
  }
  return false;
}

uint32_t Node::send(const std::string& raw_text, uint32_t now_ms) {
  std::string text = trim(sanitize(raw_text));
  if (text.empty() || text.size() > MAX_TEXT_BYTES) return 0;

  TextMsg tm;
  tm.timestamp = _host.uniqueTimestamp();
  tm.attempt = 0;
  tm.sender = _name;
  tm.text = text;
  if (!_host.radioSendText(tm)) return 0;

  OutMsg om;
  om.id = messageId(tm.timestamp, tm.sender, tm.text);
  om.timestamp = tm.timestamp;
  om.text = text;
  om.attempts = 1;
  om.retrying = _expected_peers > 0;
  om.next_retry_ms = now_ms + retryDelaySeconds(1) * 1000;
  om.sent_uptime_s = uptimeS(now_ms);
  if (_outbox.size() >= OUTBOX_CAPACITY) _outbox.erase(_outbox.begin());
  _outbox.push_back(om);
  return om.id;
}

uint32_t Node::ping(uint32_t now_ms, bool direct) {
  (void)now_ms;
  _ping_ref = _host.randomRange(1, 0x7FFFFFFF);
  CtrlMsg cm;
  cm.type = direct ? Ctrl::PING_DIRECT : Ctrl::PING;
  cm.ref = _ping_ref;
  cm.sender = _name;
  cm.nonce = (uint16_t)_host.randomRange(0, 0x10000);
  if (!_host.radioSendCtrl(cm)) { _ping_ref = 0; return 0; }
  return _ping_ref;
}

void Node::scheduleCtrl(Ctrl type, uint32_t ref, uint32_t due_ms) {
  for (auto& p : _pending) {
    if (p.ref == ref && (p.type == type || (type == Ctrl::READ && p.type == Ctrl::DELIVERED))) {
      // already scheduled; "read" replaces a pending "delivered"
      p.type = type;
      return;
    }
    if (p.ref == ref && type == Ctrl::DELIVERED && p.type == Ctrl::READ) return;
  }
  _pending.push_back({type, ref, due_ms});
}

void Node::handleText(const TextMsg& msg, uint8_t hops, uint32_t now_ms) {
  if (msg.text.empty()) return;
  uint32_t id = messageId(msg.timestamp, msg.sender, msg.text);

  // own message coming back via a detour -> ignore
  if (findOutbox(id) != nullptr) return;

  // Random delay: the receipt must not collide with the repeaters still forwarding the
  // message (nor with the other house's receipt).
  uint32_t receipt_due = now_ms + _host.randomRange(1500, 5000);

  // cleared from history, but the sender is still retrying -> confirm again only, no alarm
  for (const auto& c : _cleared) {
    if (c.id != id) continue;
    if (!c.own) scheduleCtrl(Ctrl::READ, id, receipt_due);
    return;
  }

  InMsg* known = findInbox(id);
  if (known != nullptr) {
    // retry: the sender apparently missed our receipt -> send it again
    scheduleCtrl(known->acked ? Ctrl::READ : Ctrl::DELIVERED, id, receipt_due);
    return;
  }

  InMsg im;
  im.id = id;
  im.from = msg.sender;
  im.text = msg.text;
  im.rx_uptime_s = uptimeS(now_ms);
  im.rx_unix = _host.unixTime();
  im.hops = hops;

  if (_inbox.size() >= INBOX_CAPACITY) {
    // make room: oldest acknowledged message, otherwise the oldest of all
    size_t victim = 0;
    for (size_t i = 0; i < _inbox.size(); i++) {
      if (_inbox[i].acked) { victim = i; break; }
    }
    _inbox.erase(_inbox.begin() + victim);
  }
  _inbox.push_back(im);

  scheduleCtrl(Ctrl::DELIVERED, id, receipt_due);
  _host.onInboxChanged();
  _host.onIncoming(_inbox.back());
}

void Node::handleCtrl(const CtrlMsg& msg, uint8_t hops, float snr, uint32_t now_ms) {
  switch (msg.type) {
    case Ctrl::DELIVERED:
    case Ctrl::READ: {
      OutMsg* om = findOutbox(msg.ref);
      if (om == nullptr) return;
      uint8_t state = (msg.type == Ctrl::READ) ? PEER_READ : PEER_DELIVERED;
      for (auto& p : om->peers) {
        if (p.name == msg.sender) {
          if (state > p.state) {
            p.state = state;
            _host.onReceipt(*om, msg.sender, state);
          }
          return;
        }
      }
      if (om->peers.size() >= 8) return;
      om->peers.push_back({msg.sender, state});
      if (om->deliveredCount() >= _expected_peers) om->retrying = false;
      _host.onReceipt(*om, msg.sender, state);
      return;
    }
    case Ctrl::PING:
      if (msg.sender == _name) return;
      scheduleCtrl(Ctrl::PONG, msg.ref, now_ms + _host.randomRange(1000, 6000));
      return;
    case Ctrl::PING_DIRECT:
      // Continuous test, one round every 10 s: answer quickly, but spread over 0.3-3 s so that
      // the two houses rarely collide. The answer is zero-hop as well.
      if (msg.sender == _name) return;
      scheduleCtrl(Ctrl::PONG_DIRECT, msg.ref, now_ms + _host.randomRange(300, 3000));
      return;
    case Ctrl::PONG:
    case Ctrl::PONG_DIRECT:
      if (_ping_ref != 0 && msg.ref == _ping_ref) _host.onPong(msg.sender, hops, snr);
      return;
    case Ctrl::PROBE:
      return;   // echo test of another house: only the sender cares about the echo
  }
}

bool Node::ack(uint32_t id, uint32_t now_ms) {
  InMsg* m = findInbox(id);
  if (m == nullptr || m->acked) return false;
  m->acked = true;
  scheduleCtrl(Ctrl::READ, id, now_ms);
  _host.onInboxChanged();
  return true;
}

void Node::tick(uint32_t now_ms) {
  uptimeS(now_ms);   // keep the millis() overflow tracking current

  // 1) send due receipts / pongs
  for (size_t i = 0; i < _pending.size();) {
    if (isDue(now_ms, _pending[i].due_ms)) {
      CtrlMsg cm;
      cm.type = _pending[i].type;
      cm.ref = _pending[i].ref;
      cm.sender = _name;
      cm.nonce = (uint16_t)_host.randomRange(0, 0x10000);
      if (_host.radioSendCtrl(cm)) {
        _pending.erase(_pending.begin() + i);
        continue;
      }
      _pending[i].due_ms = now_ms + 2000;   // radio busy right now -> try again shortly
    }
    i++;
  }

  // 2) retry own messages while receipts are missing
  for (auto& om : _outbox) {
    if (!om.retrying || !isDue(now_ms, om.next_retry_ms)) continue;
    if (om.deliveredCount() >= _expected_peers) { om.retrying = false; continue; }
    if (om.attempts >= MAX_ATTEMPTS) {
      om.retrying = false;
      _host.onGaveUp(om);
      continue;
    }
    TextMsg tm;
    tm.timestamp = om.timestamp;
    tm.attempt = om.attempts;       // 1, 2, 3
    tm.sender = _name;
    tm.text = om.text;
    if (_host.radioSendText(tm)) {
      om.attempts++;
      om.next_retry_ms = now_ms + retryDelaySeconds(om.attempts) * 1000;
    } else {
      om.next_retry_ms = now_ms + 5000;
    }
  }
}

// --- Persistence ------------------------------------------------------------

static const uint8_t INBOX_FORMAT_VERSION = 1;

static void putU32v(std::vector<uint8_t>& out, uint32_t v) {
  for (int i = 0; i < 4; i++) out.push_back((uint8_t)(v >> (8 * i)));
}

void Node::serializeInbox(std::vector<uint8_t>& out) const {
  out.clear();
  out.push_back(INBOX_FORMAT_VERSION);
  out.push_back((uint8_t)_inbox.size());
  for (const auto& m : _inbox) {
    putU32v(out, m.id);
    putU32v(out, m.rx_unix);
    out.push_back(m.hops);
    out.push_back(m.acked ? 1 : 0);
    out.push_back((uint8_t)m.from.size());
    out.insert(out.end(), m.from.begin(), m.from.end());
    out.push_back((uint8_t)m.text.size());
    out.insert(out.end(), m.text.begin(), m.text.end());
  }
}

bool Node::deserializeInbox(const uint8_t* data, size_t len) {
  if (data == nullptr || len < 2 || data[0] != INBOX_FORMAT_VERSION) return false;
  size_t count = data[1];
  size_t pos = 2;
  std::vector<InMsg> loaded;
  for (size_t i = 0; i < count; i++) {
    if (pos + 11 > len) return false;
    InMsg m;
    m.id = (uint32_t)data[pos] | ((uint32_t)data[pos + 1] << 8) | ((uint32_t)data[pos + 2] << 16) | ((uint32_t)data[pos + 3] << 24);
    m.rx_unix = (uint32_t)data[pos + 4] | ((uint32_t)data[pos + 5] << 8) | ((uint32_t)data[pos + 6] << 16) | ((uint32_t)data[pos + 7] << 24);
    m.hops = data[pos + 8];
    m.acked = data[pos + 9] != 0;
    size_t from_len = data[pos + 10];
    pos += 11;
    if (pos + from_len + 1 > len) return false;
    m.from.assign((const char*)&data[pos], from_len);
    pos += from_len;
    size_t text_len = data[pos++];
    if (pos + text_len > len) return false;
    m.text.assign((const char*)&data[pos], text_len);
    pos += text_len;
    m.from_prev_boot = true;
    loaded.push_back(m);
  }
  if (loaded.size() > INBOX_CAPACITY) loaded.erase(loaded.begin(), loaded.end() - INBOX_CAPACITY);
  _inbox = loaded;
  return true;
}

}  // namespace bf
