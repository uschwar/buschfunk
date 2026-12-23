// Buschfunk – tests of the platform-independent logic. Run on the PC:
//     bash firmware/test/host/run.sh
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <string>
#include <vector>
#include <map>
#include <set>
#include <functional>

#include "bf_text.h"
#include "bf_keymap.h"
#include "bf_proto.h"
#include "bf_node.h"
#include "bf_diag.h"
#include "bf_probe.h"
#include "bf_time.h"
#include "bf_regions.h"
#include "bf_range.h"
#include "bf_record.h"
#include "bf_button.h"
#include "bf_freq.h"
#include "bf_timeline.h"

static int g_checks = 0, g_failed = 0;
#define CHECK(cond) do { g_checks++; if (!(cond)) { g_failed++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); } } while (0)
#define CHECK_EQ(a, b) do { g_checks++; if (!((a) == (b))) { g_failed++; printf("FAIL %s:%d: %s == %s\n", __FILE__, __LINE__, #a, #b); } } while (0)
#define CHECK_STR(a, b) do { g_checks++; std::string _x = (a), _y = (b); if (_x != _y) { g_failed++; printf("FAIL %s:%d: \"%s\" != \"%s\"\n", __FILE__, __LINE__, _x.c_str(), _y.c_str()); } } while (0)

using namespace bf;

// ---------------------------------------------------------------------------
static void testText() {
  CHECK_EQ(utf8Length("Grüße"), (size_t)5);
  std::string s = "Tür";
  utf8PopBack(s); CHECK_STR(s, "Tü");
  utf8PopBack(s); CHECK_STR(s, "T");
  utf8PopBack(s); utf8PopBack(s); CHECK_STR(s, "");

  CHECK_STR(utf8Truncate("aäb", 2), "a");          // do not cut in the middle of the ä
  CHECK_STR(utf8Truncate("aäb", 3), "aä");
  CHECK_STR(sanitize("a\nb\tc\x01" "d"), "a b cd");
  CHECK_STR(sanitize("ok\xFF\xFE!"), "ok!");       // invalid UTF-8 is dropped
  CHECK_STR(sanitize("\xC3"), "");                 // truncated character
  CHECK_STR(toDisplay("5 € – „Hallo“ 😀😀 ok…"), "5 EUR - \"Hallo\" ? ok...");
  CHECK_STR(toDisplay("Größe"), "Größe");

  std::vector<std::string> w = wrap("Hallo zusammen, alles gut?", 10);
  CHECK_EQ(w.size(), (size_t)3);
  CHECK_STR(w[0], "Hallo");
  CHECK_STR(w[1], "zusammen,");
  CHECK_STR(w[2], "alles gut?");
  w = wrap("Donaudampfschifffahrt", 8);
  CHECK_EQ(w.size(), (size_t)3);
  CHECK_STR(w[0], "Donaudam");
  w = wrap("äöüäöüäöü", 4);                        // wrapping counts characters, not bytes
  CHECK_EQ(w.size(), (size_t)3);
  CHECK_STR(w[0], "äöüä");
  CHECK_EQ(wrap("", 10).size(), (size_t)0);

  CHECK_STR(formatAge(5), "gerade eben");
  CHECK_STR(formatAge(125), "vor 2 Min");
  CHECK_STR(formatAge(7300), "vor 2 Std");
  CHECK_STR(formatAge(200000), "vor 2 Tg");
  CHECK(equalsIgnoreCase("NEU", "neu"));
  CHECK_STR(trim("  a b \r\n"), "a b");

  uint8_t key[2];
  CHECK(hexToBytes("a1FF", key, 2));
  CHECK_EQ(key[0], 0xA1); CHECK_EQ(key[1], 0xFF);
  CHECK(!hexToBytes("a1F", key, 2));
  CHECK(!hexToBytes("zzzz", key, 2));
  CHECK_STR(bytesToHex(key, 2), "a1ff");
}

// ---------------------------------------------------------------------------
static std::string typed(const std::vector<KeyEvent>& evs) {
  std::string s;
  for (const auto& e : evs) {
    if (e.key == Key::TEXT) s += e.utf8;
    else if (e.key == Key::ENTER) s += "<ENTER>";
    else if (e.key == Key::BACKSPACE) s += "<BS>";
    else if (e.key == Key::ESCAPE) s += "<ESC>";
  }
  return s;
}

static void press(HidKeyboard& kb, uint8_t mods, uint8_t key, std::vector<KeyEvent>& out, uint32_t t = 0) {
  uint8_t down[8] = {mods, 0, key, 0, 0, 0, 0, 0};
  uint8_t up[8] = {0};
  kb.onReport(down, 8, t, out);
  kb.onReport(up, 8, t + 10, out);
}

static void testKeymap() {
  // German layout
  CHECK_STR(translateKey(0x04, 0, false, Layout::DE).utf8, "a");
  CHECK_STR(translateKey(0x04, MOD_LSHIFT, false, Layout::DE).utf8, "A");
  CHECK_STR(translateKey(0x1C, 0, false, Layout::DE).utf8, "z");     // Y/Z swapped
  CHECK_STR(translateKey(0x1D, 0, false, Layout::DE).utf8, "y");
  CHECK_STR(translateKey(0x2F, 0, false, Layout::DE).utf8, "ü");
  CHECK_STR(translateKey(0x33, MOD_RSHIFT, false, Layout::DE).utf8, "Ö");
  CHECK_STR(translateKey(0x34, 0, true, Layout::DE).utf8, "Ä");      // caps lock
  CHECK_STR(translateKey(0x2D, 0, false, Layout::DE).utf8, "ß");
  CHECK_STR(translateKey(0x2D, MOD_LSHIFT, false, Layout::DE).utf8, "?");
  CHECK_STR(translateKey(0x1E, MOD_LSHIFT, false, Layout::DE).utf8, "!");
  CHECK_STR(translateKey(0x24, MOD_LSHIFT, false, Layout::DE).utf8, "/");
  CHECK_STR(translateKey(0x14, MOD_RALT, false, Layout::DE).utf8, "@");  // AltGr+Q
  CHECK_STR(translateKey(0x08, MOD_RALT, false, Layout::DE).utf8, "€");
  CHECK_STR(translateKey(0x14, MOD_LCTRL | MOD_LALT, false, Layout::DE).utf8, "@");
  CHECK_STR(translateKey(0x38, 0, false, Layout::DE).utf8, "-");
  CHECK_STR(translateKey(0x37, MOD_LSHIFT, false, Layout::DE).utf8, ":");
  CHECK_STR(translateKey(0x64, 0, false, Layout::DE).utf8, "<");
  CHECK_STR(translateKey(0x2C, 0, false, Layout::DE).utf8, " ");
  CHECK(translateKey(0x28, 0, false, Layout::DE).key == Key::ENTER);
  CHECK(translateKey(0x2A, 0, false, Layout::DE).key == Key::BACKSPACE);
  CHECK(translateKey(0x04, MOD_LCTRL, false, Layout::DE).key == Key::NONE);   // Ctrl+A = nothing
  CHECK(translateKey(0x04, MOD_LSHIFT, true, Layout::DE).utf8[0] == 'a');     // Caps + Shift

  // US layout
  CHECK_STR(translateKey(0x1C, 0, false, Layout::US).utf8, "y");
  CHECK_STR(translateKey(0x1F, MOD_LSHIFT, false, Layout::US).utf8, "@");
  CHECK_STR(translateKey(0x38, MOD_LSHIFT, false, Layout::US).utf8, "?");

  // Swiss layout
  CHECK_STR(translateKey(0x1C, 0, false, Layout::CH).utf8, "z");
  CHECK_STR(translateKey(0x1D, 0, false, Layout::CH).utf8, "y");
  CHECK_STR(translateKey(0x2F, 0, false, Layout::CH).utf8, "ü");
  CHECK_STR(translateKey(0x2F, MOD_LSHIFT, false, Layout::CH).utf8, "è");
  CHECK_STR(translateKey(0x2F, 0, true, Layout::CH).utf8, "Ü");               // caps lock
  CHECK_STR(translateKey(0x33, 0, false, Layout::CH).utf8, "ö");
  CHECK_STR(translateKey(0x33, MOD_LSHIFT, false, Layout::CH).utf8, "é");
  CHECK_STR(translateKey(0x34, 0, false, Layout::CH).utf8, "ä");
  CHECK_STR(translateKey(0x34, MOD_LSHIFT, true, Layout::CH).utf8, "À");
  CHECK_STR(translateKey(0x2D, 0, false, Layout::CH).utf8, "'");
  CHECK_STR(translateKey(0x2D, MOD_LSHIFT, false, Layout::CH).utf8, "?");
  CHECK_STR(translateKey(0x30, MOD_LSHIFT, false, Layout::CH).utf8, "!");
  CHECK(translateKey(0x30, 0, false, Layout::CH).key == Key::NONE);           // umlaut dead key
  CHECK_STR(translateKey(0x1E, MOD_LSHIFT, false, Layout::CH).utf8, "+");
  CHECK_STR(translateKey(0x1F, MOD_LSHIFT, false, Layout::CH).utf8, "\"");
  CHECK_STR(translateKey(0x1F, MOD_RALT, false, Layout::CH).utf8, "@");       // AltGr+2
  CHECK_STR(translateKey(0x20, MOD_LSHIFT, false, Layout::CH).utf8, "*");
  CHECK_STR(translateKey(0x21, MOD_LSHIFT, false, Layout::CH).utf8, "ç");
  CHECK_STR(translateKey(0x24, MOD_LSHIFT, false, Layout::CH).utf8, "/");
  CHECK_STR(translateKey(0x27, MOD_LSHIFT, false, Layout::CH).utf8, "=");
  CHECK_STR(translateKey(0x08, MOD_RALT, false, Layout::CH).utf8, "€");
  CHECK(translateKey(0x14, MOD_RALT, false, Layout::CH).key == Key::NONE);    // AltGr+Q: nothing in CH
  CHECK_STR(translateKey(0x31, 0, false, Layout::CH).utf8, "$");
  CHECK_STR(translateKey(0x36, MOD_LSHIFT, false, Layout::CH).utf8, ";");
  CHECK_STR(translateKey(0x38, MOD_LSHIFT, false, Layout::CH).utf8, "_");
  CHECK_STR(translateKey(0x64, MOD_LSHIFT, false, Layout::CH).utf8, ">");
  CHECK_STR(translateKey(0x64, MOD_RALT, false, Layout::CH).utf8, "\\");
  CHECK_STR(translateKey(0x63, 0, false, Layout::CH).utf8, ".");
  CHECK_STR(translateKey(0x04, MOD_LSHIFT, false, Layout::CH).utf8, "A");

  // Reports: "Hallo" + Enter
  HidKeyboard kb(Layout::DE);
  std::vector<KeyEvent> out;
  press(kb, MOD_LSHIFT, 0x0B, out);
  press(kb, 0, 0x04, out);
  press(kb, 0, 0x0F, out);
  press(kb, 0, 0x0F, out);
  press(kb, 0, 0x12, out);
  press(kb, 0, 0x28, out);
  CHECK_STR(typed(out), "Hallo<ENTER>");

  // Two overlapping keys (fast typing): each only once
  out.clear();
  uint8_t r1[8] = {0, 0, 0x04, 0, 0, 0, 0, 0};
  uint8_t r2[8] = {0, 0, 0x04, 0x05, 0, 0, 0, 0};
  uint8_t r3[8] = {0, 0, 0x05, 0, 0, 0, 0, 0};
  uint8_t r0[8] = {0};
  kb.onReport(r1, 8, 0, out); kb.onReport(r2, 8, 5, out); kb.onReport(r3, 8, 10, out); kb.onReport(r0, 8, 15, out);
  CHECK_STR(typed(out), "ab");

  // Key repeat: holding backspace
  out.clear();
  uint8_t bs[8] = {0, 0, 0x2A, 0, 0, 0, 0, 0};
  kb.onReport(bs, 8, 1000, out);
  kb.tick(1100, out);
  CHECK_EQ(out.size(), (size_t)1);
  kb.tick(1000 + HidKeyboard::REPEAT_DELAY_MS, out);
  kb.tick(1000 + HidKeyboard::REPEAT_DELAY_MS + HidKeyboard::REPEAT_RATE_MS, out);
  CHECK_EQ(out.size(), (size_t)3);
  kb.onReport(r0, 8, 2000, out);
  kb.tick(5000, out);
  CHECK_EQ(out.size(), (size_t)3);

  // Enter is never repeated
  out.clear();
  uint8_t en[8] = {0, 0, 0x28, 0, 0, 0, 0, 0};
  kb.onReport(en, 8, 0, out);
  kb.tick(5000, out); kb.tick(6000, out);
  CHECK_EQ(out.size(), (size_t)1);
  kb.onReport(r0, 8, 7000, out);

  // caps lock
  out.clear();
  press(kb, 0, 0x39, out);
  press(kb, 0, 0x04, out);
  press(kb, 0, 0x39, out);
  press(kb, 0, 0x04, out);
  CHECK_STR(typed(out), "Aa");

  // Too short report and rollover error are ignored
  out.clear();
  uint8_t shortr[3] = {0, 0, 0x04};
  kb.onReport(shortr, 3, 0, out);
  uint8_t roll[8] = {0, 0, 1, 1, 1, 1, 1, 1};
  kb.onReport(roll, 8, 0, out);
  CHECK_EQ(out.size(), (size_t)0);
}

// ---------------------------------------------------------------------------
static void testProto() {
  TextMsg m;
  m.timestamp = 0x12345678;
  m.attempt = 2;
  m.sender = "Elternhaus";
  m.text = "Bei uns ist der Strom weg: alles ok";
  uint8_t buf[200];
  memset(buf, 0, sizeof(buf));
  size_t len = encodeText(buf, sizeof(buf), m);
  CHECK_EQ(len, 5 + m.sender.size() + 2 + m.text.size());
  CHECK_EQ(buf[0], 0x78); CHECK_EQ(buf[3], 0x12);
  CHECK_EQ(buf[4], 2);                      // text type 0, attempt 2
  CHECK(memcmp(&buf[5], "Elternhaus: Bei uns", 19) == 0);

  TextMsg d;
  // The receiver gets the plaintext zero-padded to 16 bytes
  CHECK(decodeText(buf, ((len + 15) / 16) * 16, d));
  CHECK_EQ(d.timestamp, m.timestamp);
  CHECK_EQ(d.attempt, 2);
  CHECK_STR(d.sender, "Elternhaus");
  CHECK_STR(d.text, m.text);                // the second ": " belongs to the text

  // The message ID does not depend on the retry number
  CHECK_EQ(messageId(d.timestamp, d.sender, d.text), messageId(m.timestamp, m.sender, m.text));
  CHECK(messageId(1, "A", "x") != messageId(2, "A", "x"));
  CHECK(messageId(1, "A", "x") != messageId(1, "B", "x"));
  CHECK(messageId(1, "AB", "x") != messageId(1, "A", "Bx"));

  // Foreign format without "Name: "
  uint8_t raw[32] = {1, 0, 0, 0, 0, 'h', 'i'};
  CHECK(decodeText(raw, 16, d));
  CHECK_STR(d.sender, "?");
  CHECK_STR(d.text, "hi");
  raw[4] = 0x04;                            // other text type -> reject
  CHECK(!decodeText(raw, 16, d));
  CHECK(!decodeText(raw, 3, d));

  // Limits
  m.text = std::string(MAX_TEXT_BYTES, 'x');
  m.sender = std::string(MAX_NAME_BYTES, 'n');
  CHECK_EQ(encodeText(buf, sizeof(buf), m), MAX_PLAIN_BYTES);
  m.text += "x";
  CHECK_EQ(encodeText(buf, sizeof(buf), m), (size_t)0);

  // Control packets
  CtrlMsg c;
  c.type = Ctrl::READ;
  c.ref = 0xCAFEBABE;
  c.sender = "Bruderhaus";
  memset(buf, 0, sizeof(buf));
  c.nonce = 0x1234;
  len = encodeCtrl(buf, sizeof(buf), c);
  CHECK_EQ(len, (size_t)(3 + 5 + 10 + 2));
  CHECK_EQ(buf[0], 0xB5); CHECK_EQ(buf[1], 0xFF);
  CHECK_EQ(buf[2], 15);                     // length field without the nonce (old decoders)
  CHECK_EQ(buf[18], 0x34); CHECK_EQ(buf[19], 0x12);
  CHECK_EQ(encodeCtrl(buf, 19, c), (size_t)0);   // no room for the nonce
  CtrlMsg cd;
  CHECK(decodeCtrl(buf, 32, cd));           // again with padding bytes
  CHECK(cd.type == Ctrl::READ);
  CHECK_EQ(cd.ref, 0xCAFEBABE);
  CHECK_STR(cd.sender, "Bruderhaus");
  len = encodeCtrl(buf, sizeof(buf), c);
  buf[0] = 0x00;                            // foreign data type
  CHECK(!decodeCtrl(buf, 32, cd));
  buf[0] = 0xB5; buf[3] = 9;                // unknown kind
  CHECK(!decodeCtrl(buf, 32, cd));
  buf[3] = 2; buf[2] = 200;                 // length does not match
  CHECK(!decodeCtrl(buf, 32, cd));

  c.type = Ctrl::PROBE;                     // echo test
  len = encodeCtrl(buf, sizeof(buf), c);
  CHECK(decodeCtrl(buf, len, cd));
  CHECK(cd.type == Ctrl::PROBE);
}

// ---------------------------------------------------------------------------
// Mini radio network for the logic tests: every packet reaches all other devices,
// unless the link is "disturbed".
// ---------------------------------------------------------------------------
struct SimNet;

struct SimHost : public NodeHost {
  SimNet* net = nullptr;
  int index = 0;
  Node* node = nullptr;
  uint32_t ts = 1000;
  uint32_t unix_now = 0;
  uint32_t rnd = 12345;
  int tx_text = 0, tx_ctrl = 0;
  std::vector<Ctrl> ctrl_sent;   // kinds of the control packets sent, in order
  std::vector<std::string> incoming;
  std::vector<std::string> receipts;
  std::vector<std::string> pongs;
  int gave_up = 0, inbox_saves = 0;

  bool radioSendText(const TextMsg& m) override;
  bool radioSendCtrl(const CtrlMsg& m) override;
  uint32_t uniqueTimestamp() override { return ++ts; }
  uint32_t unixTime() override { return unix_now; }
  uint32_t randomRange(uint32_t lo, uint32_t hi) override {
    rnd = rnd * 1103515245u + 12345u;
    return lo + (rnd >> 8) % (hi - lo);
  }
  void onIncoming(const InMsg& m) override { incoming.push_back(m.from + ": " + m.text); }
  void onReceipt(const OutMsg& m, const std::string& peer, uint8_t state) override {
    receipts.push_back(peer + (state == PEER_READ ? " gelesen" : " zugestellt"));
  }
  void onGaveUp(const OutMsg&) override { gave_up++; }
  void onPong(const std::string& peer, uint8_t hops, float) override { pongs.push_back(peer); }
  void onInboxChanged() override { inbox_saves++; }
};

struct SimNet {
  std::vector<SimHost*> hosts;
  uint32_t now = 0;
  // blocked[a][b] = true: packets from a do not reach b
  std::map<int, std::map<int, bool>> blocked;

  void deliverText(int from, const TextMsg& m) {
    // send through the real encoding (as over the air)
    uint8_t buf[256] = {0};
    size_t len = encodeText(buf, sizeof(buf), m);
    if (repeaterDrops(buf, len)) return;
    for (auto* h : hosts) {
      if (h->index == from || blocked[from][h->index]) continue;
      TextMsg d;
      if (len > 0 && decodeText(buf, ((len + 15) / 16) * 16, d)) h->node->handleText(d, 1, now);
    }
  }
  // Repeater mode: all packets travel through one MeshCore repeater. It hears every packet (also
  // when the link to a house is disturbed) and, like MeshCore, drops one it has seen before.
  bool via_repeater = false;
  std::set<std::string> repeater_seen;
  int repeater_dropped = 0;
  bool repeaterDrops(const uint8_t* buf, size_t len) {
    if (!via_repeater) return false;
    std::string key((const char*)buf, len);
    if (repeater_seen.count(key)) { repeater_dropped++; return true; }
    repeater_seen.insert(key);
    return false;
  }
  void deliverCtrl(int from, const CtrlMsg& m) {
    uint8_t buf[64] = {0};
    size_t len = encodeCtrl(buf, sizeof(buf), m);
    if (repeaterDrops(buf, len)) return;
    for (auto* h : hosts) {
      if (h->index == from || blocked[from][h->index]) continue;
      CtrlMsg d;
      if (len > 0 && decodeCtrl(buf, ((len + 15) / 16) * 16, d)) h->node->handleCtrl(d, 1, 5.0f, now);
    }
  }
  void run(uint32_t ms, uint32_t step = 100) {
    for (uint32_t t = 0; t < ms; t += step) {
      now += step;
      for (auto* h : hosts) h->node->tick(now);
    }
  }
};

bool SimHost::radioSendText(const TextMsg& m) { tx_text++; net->deliverText(index, m); return true; }
bool SimHost::radioSendCtrl(const CtrlMsg& m) { tx_ctrl++; ctrl_sent.push_back(m.type); net->deliverCtrl(index, m); return true; }

struct Sim {
  SimNet net;
  SimHost hosts[3];
  Node* nodes[3];
  Sim() {
    const char* names[3] = {"Eigenhaus", "Elternhaus", "Bruderhaus"};
    for (int i = 0; i < 3; i++) {
      hosts[i].net = &net;
      hosts[i].index = i;
      hosts[i].rnd = 1000 + i * 7919;
      hosts[i].ts = 1000 + i * 100000;
      nodes[i] = new Node(hosts[i], names[i], 2);
      hosts[i].node = nodes[i];
      net.hosts.push_back(&hosts[i]);
    }
  }
  ~Sim() { for (auto* n : nodes) delete n; }
};

static void testNodeHappyPath() {
  Sim s;
  uint32_t id = s.nodes[0]->send("  Hallo zusammen  ", s.net.now);
  CHECK(id != 0);
  CHECK_EQ(s.hosts[1].incoming.size(), (size_t)1);
  CHECK_STR(s.hosts[1].incoming[0], "Eigenhaus: Hallo zusammen");
  CHECK_EQ(s.hosts[2].incoming.size(), (size_t)1);
  CHECK_EQ(s.nodes[1]->unreadCount(), 1);

  s.net.run(6000);                               // receipts arrive delayed
  CHECK_EQ(s.hosts[0].receipts.size(), (size_t)2);
  const OutMsg* om = s.nodes[0]->lastSent();
  CHECK(om != nullptr && om->deliveredCount() == 2 && om->readCount() == 0);
  CHECK(om != nullptr && !om->retrying);

  // Elternhaus presses the button
  CHECK(s.nodes[1]->ack(s.nodes[1]->firstUnread()->id, s.net.now));
  s.net.run(500);
  CHECK_EQ(s.nodes[1]->unreadCount(), 0);
  CHECK_EQ(s.nodes[0]->lastSent()->readCount(), 1);
  CHECK_STR(s.hosts[0].receipts.back(), "Elternhaus gelesen");
  CHECK(!s.nodes[1]->ack(id, s.net.now));        // acknowledging twice is not possible

  // No retries once everyone has confirmed
  s.net.run(10 * 60 * 1000, 1000);
  CHECK_EQ(s.hosts[0].tx_text, 1);
  CHECK_EQ(s.hosts[0].gave_up, 0);
  // The other houses see the foreign receipts but do not react to them
  CHECK_EQ(s.hosts[1].receipts.size(), (size_t)0);
  CHECK_EQ(s.hosts[1].tx_text, 0);
}

static void testNodeRetry() {
  Sim s;
  // Bruderhaus (2) cannot hear Eigenhaus (0) at first
  s.net.blocked[0][2] = true;
  s.nodes[0]->send("Bitte melden", s.net.now);
  CHECK_EQ(s.hosts[2].incoming.size(), (size_t)0);
  s.net.run(30000);
  CHECK_EQ(s.nodes[0]->lastSent()->deliveredCount(), 1);
  CHECK(s.nodes[0]->lastSent()->retrying);
  CHECK_EQ(s.hosts[0].tx_text, 1);

  s.net.run(31000);                              // after 60 s: first retry
  CHECK_EQ(s.hosts[0].tx_text, 2);
  CHECK_EQ(s.hosts[1].incoming.size(), (size_t)1);   // Elternhaus does NOT alarm twice
  CHECK_EQ(s.nodes[1]->inbox().size(), (size_t)1);

  s.net.blocked[0][2] = false;                   // link is back
  s.net.run(125000);                             // second retry after another 120 s
  CHECK_EQ(s.hosts[0].tx_text, 3);
  CHECK_EQ(s.hosts[2].incoming.size(), (size_t)1);
  s.net.run(6000);
  CHECK_EQ(s.nodes[0]->lastSent()->deliveredCount(), 2);
  CHECK(!s.nodes[0]->lastSent()->retrying);
  s.net.run(20 * 60 * 1000, 1000);
  CHECK_EQ(s.hosts[0].tx_text, 3);               // quiet afterwards
  CHECK_EQ(s.hosts[0].gave_up, 0);
}

static void testNodeGiveUp() {
  Sim s;
  s.net.blocked[0][1] = true;
  s.net.blocked[0][2] = true;
  s.nodes[0]->send("Hört mich jemand?", s.net.now);
  s.net.run(30 * 60 * 1000, 1000);
  CHECK_EQ(s.hosts[0].tx_text, (int)Node::MAX_ATTEMPTS);   // 1 + 3 retries, then stop
  CHECK_EQ(s.hosts[0].gave_up, 1);
  CHECK(!s.nodes[0]->lastSent()->retrying);
}

static void testNodeLostReceipt() {
  Sim s;
  // The message arrives, but the receipt from Elternhaus gets lost
  s.net.blocked[1][0] = true;
  s.nodes[0]->send("Test", s.net.now);
  s.net.run(10000);
  CHECK_EQ(s.nodes[0]->lastSent()->deliveredCount(), 1);
  s.nodes[1]->ack(s.nodes[1]->firstUnread()->id, s.net.now);   // "read" gets lost too
  s.net.run(1000);
  s.net.blocked[1][0] = false;
  s.net.run(60000);                              // retry -> Elternhaus answers "read" right away
  CHECK_EQ(s.hosts[1].incoming.size(), (size_t)1);
  CHECK_EQ(s.nodes[0]->lastSent()->deliveredCount(), 2);
  CHECK_EQ(s.nodes[0]->lastSent()->readCount(), 1);
}

static void testNodeLostReceiptViaRepeater() {
  // Same as above, but everything goes through a repeater that drops duplicates. The receipts
  // sent again after the retry must differ from the lost ones, or the repeater swallows them.
  Sim s;
  s.net.via_repeater = true;
  s.net.blocked[1][0] = true;                    // repeater -> Eigenhaus disturbed for Elternhaus' packets
  s.nodes[0]->send("Test", s.net.now);
  s.net.run(10000);
  s.nodes[1]->ack(s.nodes[1]->firstUnread()->id, s.net.now);
  s.net.run(1000);
  CHECK_EQ(s.nodes[0]->lastSent()->deliveredCount(), 1);
  s.net.blocked[1][0] = false;
  s.net.run(60000);                              // retry -> Elternhaus sends "read" again
  CHECK_EQ(s.nodes[0]->lastSent()->deliveredCount(), 2);
  CHECK_EQ(s.nodes[0]->lastSent()->readCount(), 1);
  CHECK_EQ(s.net.repeater_dropped, 0);
}

static void testNodeMisc() {
  Sim s;
  // empty and too long messages
  CHECK_EQ(s.nodes[0]->send("   ", 0), (uint32_t)0);
  CHECK_EQ(s.nodes[0]->send(std::string(MAX_TEXT_BYTES + 1, 'x'), 0), (uint32_t)0);
  CHECK(s.nodes[0]->send(std::string(MAX_TEXT_BYTES, 'x'), 0) != 0);

  // Same text twice = two messages (e.g. quick message "Alles in Ordnung")
  s.nodes[0]->send("Alles in Ordnung", s.net.now);
  s.nodes[0]->send("Alles in Ordnung", s.net.now);
  CHECK_EQ(s.hosts[1].incoming.size(), (size_t)3);
  CHECK_EQ(s.nodes[1]->unreadCount(), 3);

  // Range test
  CHECK(s.nodes[0]->ping(s.net.now) != 0);
  s.net.run(8000);
  CHECK_EQ(s.hosts[0].pongs.size(), (size_t)2);
  CHECK_EQ(s.hosts[1].pongs.size(), (size_t)0);  // answers are meant only for the asker

  // Inbox does not overflow; unread messages are preferably kept
  for (int i = 0; i < 20; i++) {
    s.nodes[0]->send("Nr " + std::to_string(i), s.net.now);
    if (i % 2 == 0) s.nodes[1]->ack(s.nodes[1]->inbox().back().id, s.net.now);
    s.net.run(200);
  }
  CHECK_EQ(s.nodes[1]->inbox().size(), Node::INBOX_CAPACITY);
  CHECK_STR(s.nodes[1]->inbox().back().text, "Nr 19");

  // Saving and loading (power loss)
  std::vector<uint8_t> blob;
  s.nodes[1]->serializeInbox(blob);
  SimHost h2;
  Node restored(h2, "Elternhaus", 2);
  CHECK(restored.deserializeInbox(blob.data(), blob.size()));
  CHECK_EQ(restored.inbox().size(), s.nodes[1]->inbox().size());
  CHECK_EQ(restored.unreadCount(), s.nodes[1]->unreadCount());
  CHECK_STR(restored.inbox().back().text, "Nr 19");
  CHECK(restored.inbox().back().from_prev_boot);
  uint32_t age;
  CHECK(!restored.ageOf(restored.inbox().back(), 5000, age));   // age unknown after a restart
  // broken data is rejected without crashing
  for (size_t cut = 0; cut < blob.size(); cut += 7) {
    Node tmp(h2, "X", 2);
    tmp.deserializeInbox(blob.data(), cut);
  }
  CHECK(!restored.deserializeInbox(blob.data(), 1));

  // Age of a fresh message
  const InMsg& last = s.nodes[1]->inbox().back();
  CHECK(s.nodes[1]->ageOf(last, s.net.now + 120000, age));
  CHECK(age >= 120 && age < 130);
}

static void testNodeClearHistory() {
  Sim s;
  // Two messages to Elternhaus: the first is read, the second stays unread
  s.nodes[0]->send("Erste", s.net.now);
  s.net.run(10000);
  s.nodes[1]->ack(s.nodes[1]->firstUnread()->id, s.net.now);
  s.nodes[2]->ack(s.nodes[2]->firstUnread()->id, s.net.now);
  s.net.run(10000);
  s.nodes[2]->send("Zweite", s.net.now);
  s.net.run(10000);
  CHECK_EQ(s.nodes[1]->inbox().size(), (size_t)2);
  CHECK_EQ(s.nodes[1]->unreadCount(), 1);

  int saves = s.hosts[1].inbox_saves;
  CHECK_EQ(s.nodes[1]->clearHistory(), 1);                 // only the read one disappears
  CHECK_EQ(s.nodes[1]->inbox().size(), (size_t)1);
  CHECK_STR(s.nodes[1]->inbox()[0].text.c_str(), "Zweite");
  CHECK_EQ(s.nodes[1]->unreadCount(), 1);                  // unread stays and keeps beeping
  CHECK(s.hosts[1].inbox_saves > saves);                   // gets saved
  CHECK_EQ(s.nodes[1]->clearHistory(), 0);                 // nothing left to clear

  // Sender: a completed transmission disappears from the outbox
  CHECK(s.nodes[0]->lastSent() != nullptr);
  CHECK_EQ(s.nodes[0]->clearHistory(), 1);
  CHECK(s.nodes[0]->lastSent() == nullptr);
  CHECK_EQ(s.nodes[0]->inbox().size(), (size_t)1);         // "Zweite" is still unread there

  // A transmission still waiting for confirmation stays
  s.net.blocked[0][1] = true;
  s.net.blocked[0][2] = true;
  s.nodes[0]->send("Unterwegs", s.net.now);
  s.net.run(5000);
  CHECK_EQ(s.nodes[0]->clearHistory(), 0);
  CHECK(s.nodes[0]->lastSent() != nullptr);
}

static void testNodeClearThenRetry() {
  Sim s;
  // Elternhaus' receipts get lost -> the sender retries later
  s.net.blocked[1][0] = true;
  s.nodes[0]->send("Test", s.net.now);
  s.net.run(10000);
  s.nodes[1]->ack(s.nodes[1]->firstUnread()->id, s.net.now);
  s.net.run(1000);
  CHECK_EQ(s.nodes[1]->clearHistory(), 1);                 // Elternhaus clears its history
  s.net.blocked[1][0] = false;
  s.net.run(60000);                                        // retry arrives
  CHECK_EQ(s.hosts[1].incoming.size(), (size_t)1);         // no second alarm
  CHECK_EQ(s.nodes[1]->inbox().size(), (size_t)0);         // and no new entry
  CHECK_EQ(s.nodes[0]->lastSent()->readCount(), 1);        // the sender still learns "read"
}

// ---------------------------------------------------------------------------
static void testDiag() {
  EchoTracker et;
  uint32_t age = 0;
  CHECK(!et.isEcho(42, 1000, age));
  et.remember(42, 1000);
  CHECK(et.isEcho(42, 2500, age));
  CHECK_EQ(age, (uint32_t)1500);
  CHECK(!et.isEcho(43, 2500, age));
  CHECK(!et.isEcho(42, 1000 + EchoTracker::WINDOW_MS + 1, age));   // too old
  for (uint64_t h = 100; h < 100 + EchoTracker::SIZE; h++) et.remember(h, 3000);
  CHECK(!et.isEcho(42, 3000, age));                                  // evicted from the ring
  CHECK(et.isEcho(100, 3000, age));
  et.remember(7, 0xFFFFFF00u);
  CHECK(et.isEcho(7, 0x00000100u, age));                             // millis() overflow
  CHECK_EQ(age, (uint32_t)0x200);

  CHECK_STR(payloadTypeName(5), "Kanaltext");
  CHECK_STR(payloadTypeName(6), "Kanaldaten");
  CHECK_STR(payloadTypeName(15), "Typ 15");
  CHECK_STR(formatPath({}, 1), "direkt gehört");
  CHECK_STR(formatPath({0xa3, 0x07}, 1), "[a3 07]");
  CHECK_STR(formatPath({0xa3, 0x07, 0x11, 0x22}, 2), "[a307 1122]");

  RxInfo rx;
  rx.payload_type = 6;
  rx.route_type = 0;
  rx.scope = ScopeMatch::OURS;
  rx.path = {0xa3, 0x7f};
  rx.rssi = -97;
  rx.snr = 4.25f;
  rx.our_channel = true;
  CHECK_STR(describeRx(rx, "ch"), "Funk << Kanaldaten, Flut, Region ch, 2 Station(en) [a3 7f], -97 dBm, SNR 4.2, eigener Kanal");
  rx.scope = ScopeMatch::OTHER;
  rx.transport_code = 0x3fa2;
  rx.our_channel = false;
  rx.path.clear();
  CHECK_STR(describeRx(rx, "ch"), "Funk << Kanaldaten, Flut, fremde Region (3fa2), direkt gehört, -97 dBm, SNR 4.2");
  rx.route_type = 1;
  rx.payload_type = 4;
  CHECK_STR(describeRx(rx, "ch"), "Funk << Advert, Flut, ohne Region, direkt gehört, -97 dBm, SNR 4.2");
  rx.echo = true;
  rx.echo_age_ms = 1400;
  rx.path = {0x11, 0xa3};
  CHECK_STR(describeRx(rx, "ch"), "Funk << ECHO: eigenes Paket nach 1.4 s von [a3] weitergesendet, 2 Station(en) [11 a3], -97 dBm, SNR 4.2");

  CHECK_STR(describeTx(6, 0, "ch", 31), "Funk >> Kanaldaten, Region ch, 31 Byte");
  CHECK_STR(describeTx(5, 1, "", 50), "Funk >> Kanaltext, ohne Region, 50 Byte");
  CHECK_STR(describeTx(6, 2, "ch", 21), "Funk >> Kanaldaten, direkt, ohne Region, 21 Byte");
}

// ---------------------------------------------------------------------------
static void testRadioDiag() {
  CHECK_STR(shortAge(5), "5s");
  CHECK_STR(shortAge(59), "59s");
  CHECK_STR(shortAge(125), "2m");
  CHECK_STR(shortAge(7300), "2h");
  CHECK_STR(shortAge(200000), "2d");
  CHECK_STR(shortAge(500u * 86400), "99d");
  const uint8_t id3[3] = {0xa1, 0xb2, 0xc3};
  CHECK_STR(idHex(id3, 1), "a1");
  CHECK_STR(idHex(id3, 3), "a1b2c3");

  RadioDiag d;
  CHECK(d.peers().empty());
  CHECK(d.neighbours().empty());
  CHECK(!d.lastEcho().valid);

  // Houses: most recently heard first, same name gets updated
  d.peerHeard("Elternhaus", 0, 6.4f, 1000);
  d.peerHeard("Bruderhaus", 3, -2.0f, 2000);
  d.peerHeard("", 0, 0, 2500);                       // without a name: ignored
  auto p = d.peers();
  CHECK_EQ(p.size(), (size_t)2);
  CHECK_STR(p[0].name, "Bruderhaus");
  d.peerHeard("Elternhaus", 0, 7.0f, 3000);
  p = d.peers();
  CHECK_EQ(p.size(), (size_t)2);
  CHECK_STR(p[0].name, "Elternhaus");
  CHECK_EQ(p[0].count, (uint32_t)2);
  CHECK_STR(peerLine(p[0], 3000 + 125000), "Elternhaus  2m dir+7");
  CHECK_STR(peerLine(p[1], 2000 + 15 * 60000), "Bruderhaus 15m 3 Stat");
  HeardPeer far;
  far.name = "Grossmutterhaus";
  far.hops = 12;
  far.snr = -11.6f;
  CHECK_STR(peerLine(far, 0), "Grossmutte  0s 12Stat");
  far.hops = 0;
  CHECK_STR(peerLine(far, 0), "Grossmutte  0s dir-12");
  CHECK(bf::utf8Length(peerLine(far, 0)) <= 21);
  HeardPeer uml;
  uml.name = "Hüsli";
  CHECK_STR(peerLine(uml, 0), "Hüsli       0s dir+0");   // an umlaut counts as one character

  // Limited list: the one silent the longest is dropped
  RadioDiag full;
  for (size_t i = 0; i < RadioDiag::MAX_PEERS; i++) full.peerHeard("H" + std::to_string(i), 0, 0, 100 + (uint32_t)i);
  full.peerHeard("Neu", 0, 0, 1000);
  p = full.peers();
  CHECK_EQ(p.size(), RadioDiag::MAX_PEERS);
  CHECK_STR(p[0].name, "Neu");
  bool has_h0 = false;
  for (const auto& e : p) if (e.name == "H0") has_h0 = true;
  CHECK(!has_h0);

  // Neighbours with learned names
  const uint8_t c2[1] = {0xc2};
  const uint8_t a3[1] = {0xa3};
  d.neighbourHeard(c2, 1, -3.4f, 5000);
  d.neighbourHeard(a3, 1, 6.6f, 6000);
  d.neighbourHeard(c2, 1, -2.6f, 7000);
  auto n = d.neighbours();
  CHECK_EQ(n.size(), (size_t)2);
  CHECK_EQ(n[0].id[0], 0xc2);
  CHECK_EQ(n[0].count, (uint32_t)2);
  CHECK_STR(neighbourLine(n[0], 7000), "[c2]          0s  -3");
  const uint8_t key_c2[4] = {0xc2, 0x10, 0x20, 0x30};
  d.learnName(key_c2, "Musterdorf-Nord-Rep");
  n = d.neighbours();
  CHECK_STR(n[0].name, "Musterdorf-Nord-Rep");
  CHECK_STR(neighbourLine(n[0], 7000 + 120000), "Musterdorf-N  2m  -3");
  CHECK_STR(neighbourLine(n[1], 7000), "[a3]          1s  +7");
  d.learnName(key_c2, "Neuer Name");             // same station, new name
  CHECK_STR(d.neighbours()[0].name, "Neuer Name");
  const uint8_t ab[2] = {0xab, 0xcd};
  d.neighbourHeard(ab, 2, 1.0f, 8000);
  CHECK_STR(neighbourLine(d.neighbours()[0], 8000), "[abcd]        0s  +1");
  d.neighbourHeard(ab, 4, 1.0f, 8000);           // invalid length: ignored
  CHECK_EQ(d.neighbours().size(), (size_t)3);

  RadioDiag fn;
  for (size_t i = 0; i < RadioDiag::MAX_NEIGHBOURS + 3; i++) {
    uint8_t id = (uint8_t)i;
    fn.neighbourHeard(&id, 1, 0, 100 + (uint32_t)i);
  }
  CHECK_EQ(fn.neighbours().size(), RadioDiag::MAX_NEIGHBOURS);
  CHECK_EQ(fn.neighbours()[0].id[0], (uint8_t)(RadioDiag::MAX_NEIGHBOURS + 2));

  // Echo and regions
  d.echoHeard(a3, 1, 2, 9000);
  CHECK(d.lastEcho().valid);
  CHECK_EQ(d.lastEcho().from[0], 0xa3);
  CHECK_EQ(d.lastEcho().hops, 2);
  d.packetScope(ScopeMatch::OURS);
  d.packetScope(ScopeMatch::OURS);
  d.packetScope(ScopeMatch::NONE);
  CHECK_EQ(d.scopeCount(ScopeMatch::OURS), (uint32_t)2);
  CHECK_EQ(d.scopeCount(ScopeMatch::NONE), (uint32_t)1);
  CHECK_EQ(d.scopeCount(ScopeMatch::OTHER), (uint32_t)0);
}

// ---------------------------------------------------------------------------
static void testEchoCount() {
  EchoTracker et;
  et.countEcho();
  et.resetCount();
  CHECK_EQ(et.count(), (uint32_t)0);
}

// ---------------------------------------------------------------------------
static void testProbeNotAnswered() {
  // Other houses neither answer nor store a probe
  Sim sim;
  CtrlMsg p;
  p.type = Ctrl::PROBE;
  p.ref = 4711;
  p.sender = "Eigenhaus";
  sim.net.deliverCtrl(0, p);
  sim.net.run(10000);
  CHECK_EQ(sim.hosts[1].tx_ctrl + sim.hosts[2].tx_ctrl, 0);
  CHECK(sim.nodes[1]->inbox().empty());
  CHECK(sim.hosts[0].pongs.empty());
}

static void testProbeRounds() {
  const uint8_t c2[1] = {0xc2};
  const uint8_t c2a7[2] = {0xc2, 0xa7};
  const uint8_t a7[1] = {0xa7};
  ProbeTest t;
  bool scoped = false;
  CHECK(!t.due(0, scoped));                          // not started
  CHECK(probeVerdict(t, false, true) == ProbeVerdict::NO_RADIO);
  CHECK(probeVerdict(t, true, false) == ProbeVerdict::NO_CHANNEL);

  t.start(true, 1000);
  CHECK(t.running());
  CHECK(probeVerdict(t, true, true) == ProbeVerdict::STARTING);
  CHECK(t.due(1000, scoped));                        // first probe right away, with region
  CHECK(scoped);
  CHECK_EQ(t.roundNo(), (uint16_t)1);
  CHECK(!t.due(1001, scoped));
  t.queued(101, 1000);
  CHECK(!t.sent(999, 1300));                         // foreign packet
  CHECK(t.sent(101, 1300));
  CHECK(!t.sent(101, 1301));                         // only once
  CHECK_EQ(t.maxTxDelayMs(), (uint32_t)300);
  CHECK(!t.heard(555, c2, 1, 1, 6.0f, -90, 2000));  // not an echo
  CHECK(t.heard(101, c2, 1, 1, 6.0f, -90, 2500));
  CHECK_EQ(t.takeEvents(), (uint8_t)(ProbeTest::EV_SENT | ProbeTest::EV_ECHO));
  CHECK_EQ(t.takeEvents(), (uint8_t)0);
  CHECK(t.heard(101, c2a7, 2, 1, -3.0f, -110, 4000));  // second echo, one station further
  CHECK_EQ(t.takeEvents(), (uint8_t)0);              // only the first echo of a round beeps
  CHECK_EQ(t.rounds(true), (uint32_t)1);             // current round counts as soon as it has an echo
  CHECK_EQ(t.echoed(true), (uint32_t)1);
  CHECK(probeVerdict(t, true, true) == ProbeVerdict::GOOD);
  CHECK_EQ(t.lastEcho().hops, (uint8_t)2);
  CHECK_EQ(t.lastEcho().last[0], 0xa7);
  CHECK_EQ(t.lastEcho().first[0], 0xc2);
  CHECK_EQ(t.minEchoDelayMs(), (uint32_t)1200);
  ProbeRound r;
  CHECK(!t.takeFinished(r));

  // round 2: no echo. With region again, because round 1 showed that the region works.
  CHECK(!t.due(30999, scoped));
  CHECK_EQ(t.msUntilNext(30000), (uint32_t)1000);
  CHECK(t.due(31000, scoped));
  CHECK(scoped);
  CHECK(t.takeFinished(r));
  CHECK_EQ(r.no, (uint16_t)1);
  CHECK_EQ(r.echoes, (uint8_t)2);
  CHECK_EQ(r.echo_delay_ms, (uint32_t)1200);
  CHECK_EQ(r.echo_first[0], 0xc2);
  CHECK_STR(probeRoundLine(r), "-- Echo-Test #1 mit Region: 2 Echo(s), erstes nach 1.2 s von [c2], "
                               "1 Station(en), -90 dBm, SNR 6.0");
  CHECK_EQ(t.rounds(true), (uint32_t)1);
  t.queued(102, 31000);
  t.sent(102, 31400);
  CHECK(t.due(61000, scoped));                       // round 3
  CHECK(scoped);
  CHECK(t.takeFinished(r));
  CHECK_STR(probeRoundLine(r), "-- Echo-Test #2 mit Region: kein Echo");
  CHECK_EQ(t.rounds(true), (uint32_t)2);
  CHECK_EQ(t.rounds(false), (uint32_t)0);
  CHECK_EQ(t.echoed(true), (uint32_t)1);
  CHECK_EQ(t.roundsTotal(), (uint32_t)2);

  // late echo for round 2 still counts for round 2
  t.queued(103, 61000);
  CHECK(t.heard(102, a7, 1, 1, 2.0f, -100, 62000));
  CHECK_EQ(t.echoed(true), (uint32_t)2);
  CHECK_EQ(t.round(1)->echoes, (uint8_t)1);
  CHECK_EQ(t.round(0)->echoes, (uint8_t)0);

  // forwarders: c2 in round 1 (twice heard, counted once), a7 in round 2
  std::vector<Forwarder> f = t.forwarders();
  CHECK_EQ(f.size(), (size_t)2);
  CHECK_EQ(f[0].id[0], 0xa7);                        // equal rounds: most recent first
  CHECK_EQ(f[1].id[0], 0xc2);
  CHECK_EQ(f[1].rounds, (uint16_t)1);
  CHECK(f[1].heard_direct);
  CHECK(f[1].snr == 6.0f);
  CHECK_STR(forwarderLine(f[1], ""), "[c2]           1x  +6");
  Forwarder big = f[1];
  big.rounds = 12;
  CHECK_STR(forwarderLine(big, "Musterdorf-Nord"), "Musterdorf-N  12x  +6");
  big.heard_direct = false;
  CHECK_STR(forwarderLine(big, "Rep"), "Rep           12x  --");

  // stop finishes the current round
  t.stop(70000);
  CHECK(!t.running());
  CHECK(!t.ended());
  CHECK(t.takeFinished(r));
  CHECK_EQ(r.no, (uint16_t)3);
  CHECK(!t.due(100000, scoped));
  // no round went out without region, so the summary does not mention any
  CHECK_STR(probeSummaryLine(t),
            "-- Echo-Test beendet: 2 von 3 Runden mit Echo (alle mit Region), 0 fremde Pakete gehört");
}

static void testProbeVerdicts() {
  const uint8_t c2[1] = {0xc2};
  bool scoped;
  uint32_t now = 0;
  uint64_t hash = 1;
  // Region blocks: only rounds without region come back
  ProbeTest t;
  t.start(true, now);
  for (int i = 0; i < 4; i++) {
    CHECK(t.due(now, scoped));
    t.queued(hash, now);
    t.sent(hash, now + 200);
    if (!scoped) t.heard(hash, c2, 1, 1, 1.0f, -100, now + 2000);
    hash++;
    now += ProbeTest::INTERVAL_MS;
  }
  t.due(now, scoped);                                // finishes round 4
  CHECK_EQ(t.rounds(true), (uint32_t)2);
  CHECK_EQ(t.echoed(false), (uint32_t)2);
  CHECK(probeVerdict(t, true, true) == ProbeVerdict::REGION_BLOCKS);

  // Without region: nothing comes back, nothing heard -> deaf; something heard -> no repeater
  t.start(false, 0);
  now = 0;
  for (int i = 0; i < 3; i++) {
    CHECK(t.due(now, scoped));
    CHECK(!scoped);
    t.queued(hash, now);
    t.sent(hash++, now + 200);
    now += ProbeTest::INTERVAL_MS;
  }
  t.due(now, scoped);
  CHECK_EQ(t.roundsTotal(), (uint32_t)3);
  CHECK(probeVerdict(t, true, true) == ProbeVerdict::WAITING);
  t.queued(hash, now);
  t.sent(hash++, now + 200);
  now += ProbeTest::INTERVAL_MS;
  t.due(now, scoped);
  CHECK(probeVerdict(t, true, true) == ProbeVerdict::DEAF);
  t.heardOther();
  CHECK(probeVerdict(t, true, true) == ProbeVerdict::NO_REPEATER);
  // one echo out of six rounds -> weak
  t.queued(hash, now);
  t.sent(hash, now + 200);
  t.heard(hash++, c2, 1, 1, 1.0f, -100, now + 1000);
  now += ProbeTest::INTERVAL_MS;
  t.due(now, scoped);
  CHECK_EQ(probePrimaryPercent(t), 20);              // 1 of 5
  CHECK(probeVerdict(t, true, true) == ProbeVerdict::WEAK);

  // Nothing could be sent
  t.start(false, 0);
  CHECK(t.due(0, scoped));
  t.queueFailed(0);
  CHECK(t.due(ProbeTest::INTERVAL_MS, scoped));
  CHECK(t.round(1)->state == ProbeRound::FAILED);
  CHECK(probeVerdict(t, true, true) == ProbeVerdict::CANNOT_SEND);
  t.queued(77, ProbeTest::INTERVAL_MS);
  CHECK(t.sendFailed(77, ProbeTest::INTERVAL_MS + 10));
  CHECK_EQ(t.sendFails(), (uint32_t)2);
  CHECK(!t.heard(77, c2, 1, 1, 0, 0, ProbeTest::INTERVAL_MS + 500));   // failed rounds have no echo
  ProbeRound r;
  t.takeFinished(r);
  t.due(2 * ProbeTest::INTERVAL_MS, scoped);
  CHECK(t.takeFinished(r));
  CHECK_STR(probeRoundLine(r), "-- Echo-Test #2 ohne Region: nicht gesendet (Funkfehler)");

  // Every verdict has an explanation
  for (int v = (int)ProbeVerdict::NO_RADIO; v <= (int)ProbeVerdict::DEAF; v++) {
    CHECK(!verdictLong((ProbeVerdict)v, t).empty());
  }

  // Once a probe with region has come back, the region works: no more probes without it
  t.start(true, 0);
  CHECK(t.due(0, scoped));
  CHECK(scoped);                                     // #1 with region, no echo
  t.queued(301, 0);
  t.sent(301, 100);
  CHECK(t.due(ProbeTest::INTERVAL_MS, scoped));
  CHECK(!scoped);                                    // #2 without
  t.queued(302, ProbeTest::INTERVAL_MS);
  t.sent(302, ProbeTest::INTERVAL_MS + 100);
  CHECK(t.heard(302, c2, 1, 1, 2.0f, -100, ProbeTest::INTERVAL_MS + 900));   // echo without region only
  CHECK(t.due(2 * ProbeTest::INTERVAL_MS, scoped));
  CHECK(scoped);                                     // #3 with region
  t.queued(303, 2 * ProbeTest::INTERVAL_MS);
  t.sent(303, 2 * ProbeTest::INTERVAL_MS + 100);
  CHECK(t.due(3 * ProbeTest::INTERVAL_MS, scoped));
  CHECK(!scoped);                                    // #4 without: still alternating
  CHECK(t.heard(303, c2, 1, 1, 2.0f, -100, 3 * ProbeTest::INTERVAL_MS + 500));   // late echo of #3
  for (uint32_t i = 4; i < 9; i++) {
    CHECK(t.due(i * ProbeTest::INTERVAL_MS, scoped));
    CHECK(scoped);                                   // #5 to #9: all with region
  }
  t.stop(9 * ProbeTest::INTERVAL_MS);
  CHECK_EQ(t.rounds(true), (uint32_t)7);
  CHECK_EQ(t.rounds(false), (uint32_t)2);
  CHECK_EQ(t.echoed(true), (uint32_t)1);
  // without a region there is nothing to alternate
  t.start(false, 0);
  CHECK(t.due(0, scoped));
  CHECK(!scoped);
  t.queued(311, 0);
  t.sent(311, 100);
  CHECK(t.heard(311, c2, 1, 1, 2.0f, -100, 900));
  CHECK(t.due(ProbeTest::INTERVAL_MS, scoped));
  CHECK(!scoped);

  // "/echotest": ten probes 30 s apart, then the test ends by itself – one interval after the
  // last probe, so that its echo still counts
  t.start(true, 1000, ProbeTest::INTERVAL_MS, ProbeTest::MANUAL_ROUNDS);
  CHECK_EQ(t.maxRounds(), (uint16_t)10);
  t.takeEvents();
  uint32_t probes = 0, last_probe = 0, ended_at = 0;
  for (uint32_t ms = 1000; ms <= 1000 + 20 * ProbeTest::INTERVAL_MS; ms += 500) {
    if (t.due(ms, scoped)) {
      probes++;
      last_probe = ms;
      t.queued(400 + probes, ms);
      t.sent(400 + probes, ms + 100);
    }
    if (ended_at == 0 && !t.running()) ended_at = ms;
    if (probes == 10 && ms == last_probe + 20000) {
      CHECK(t.running());                            // still waiting for the last echo
      CHECK(t.heard(410, c2, 1, 1, 1.0f, -105, ms));
    }
  }
  CHECK_EQ(probes, (uint32_t)10);
  CHECK_EQ(last_probe, (uint32_t)(1000 + 9 * ProbeTest::INTERVAL_MS));
  CHECK_EQ(ended_at, (uint32_t)(1000 + 10 * ProbeTest::INTERVAL_MS));
  CHECK(t.ended());
  CHECK(t.takeEvents() & ProbeTest::EV_ENDED);
  CHECK_EQ(t.roundsTotal(), (uint32_t)10);
  CHECK_EQ(t.echoedTotal(), (uint32_t)1);
  CHECK_STR(probeSummaryLine(t),
            "-- Echo-Test beendet: 1 von 10 Runden mit Echo (mit Region 0/5, ohne 1/5), 0 fremde Pakete gehört");
  CHECK(!t.due(1000 + 30 * ProbeTest::INTERVAL_MS, scoped));   // stays ended

  // As in the recording: one probe every five minutes for an hour = 12 flood packets, no limit
  // of its own (the recording stops the test)
  CHECK_EQ(Recorder::PROBE_INTERVAL_MS, (uint32_t)300000);
  t.start(true, 2000, Recorder::PROBE_INTERVAL_MS);
  probes = 0;
  for (uint32_t ms = 2000; ms <= 2000 + Recorder::DURATION_MS + 5000; ms += 500) {
    if (t.due(ms, scoped)) {
      probes++;
      CHECK_EQ((ms - 2000) % Recorder::PROBE_INTERVAL_MS, (uint32_t)0);
      // never in the same second as a direct ping (first after 30 s, then every minute)
      CHECK((ms - 2000) % Recorder::PING_INTERVAL_MS != Recorder::PING_DELAY_MS % Recorder::PING_INTERVAL_MS);
    }
  }
  CHECK_EQ(probes, (uint32_t)12);
  CHECK(t.ended());
  CHECK_EQ(t.roundsTotal(), (uint32_t)12);

  // Interval chosen at the start
  t.start(true, 0, 60000);
  CHECK_EQ(t.intervalMs(), (uint32_t)60000);
  CHECK(t.due(0, scoped));
  CHECK(scoped);
  CHECK(!t.due(30000, scoped));
  CHECK(t.due(60000, scoped));
  CHECK(!scoped);
  CHECK_EQ(t.msUntilNext(70000), (uint32_t)50000);

  // History keeps the last 21 rounds; the test ends by itself after 60 minutes
  t.start(false, 5000);
  for (uint32_t ms = 5000; ms < 5000 + 25 * ProbeTest::INTERVAL_MS; ms += 1000) t.due(ms, scoped);
  CHECK_EQ(t.historySize(), ProbeTest::HISTORY);
  CHECK_EQ(t.round(0)->no, (uint16_t)25);
  CHECK(t.round(ProbeTest::HISTORY) == nullptr);
  t.takeEvents();
  CHECK(!t.due(5000 + ProbeTest::DURATION_MS, scoped));
  CHECK(!t.running());
  CHECK(t.ended());
  CHECK_EQ(t.takeEvents(), (uint8_t)ProbeTest::EV_ENDED);
  CHECK_EQ(t.msUntilNext(5000 + ProbeTest::DURATION_MS), (uint32_t)0);
}

static void testNodeUptime() {
  struct NullHost : NodeHost {
    bool radioSendText(const TextMsg&) override { return true; }
    bool radioSendCtrl(const CtrlMsg&) override { return true; }
    uint32_t uniqueTimestamp() override { return ++ts; }
    uint32_t unixTime() override { return 0; }
    uint32_t randomRange(uint32_t lo, uint32_t) override { return lo; }
    uint32_t ts = 1000;
  } host;
  Node n(host, "A", 1);
  uint32_t t = 0xFFFFFFFFu - 10 * 1000;   // 10 s before the millis() overflow
  n.tick(t);
  CHECK(n.send("Hallo", t) != 0);
  const OutMsg* om = n.lastSent();
  CHECK(om != nullptr);
  // stale `now` slightly in the past must not count as an overflow
  n.tick(t - 5);
  CHECK_EQ(n.sentAgeS(*om, t), 0u);
  // 70 s later, across the overflow
  uint32_t later = t + 70 * 1000;
  n.tick(later);
  CHECK_EQ(n.sentAgeS(*om, later), 70u);
  CHECK(n.uptimeS(later) > 4294967u);
  // received messages keep a correct age across the overflow, too
  TextMsg tm; tm.timestamp = 5; tm.sender = "B"; tm.text = "x";
  n.handleText(tm, 0, later);
  uint32_t later2 = later + 0x80000000u - 1;   // ~24.8 days later
  n.tick(later2);
  uint32_t later3 = later2 + 0x7FFFFFFFu;      // crosses the overflow again
  n.tick(later3);
  uint32_t age = 0;
  CHECK(n.ageOf(n.inbox().back(), later3, age));
  CHECK_EQ(age, (uint32_t)(((uint64_t)0x80000000u - 1 + 0x7FFFFFFFu) / 1000));
}

static void testTime() {
  using bf::elapsedMs;
  using bf::reached;
  CHECK_EQ(elapsedMs(5000, 2000), 3000u);
  CHECK_EQ(elapsedMs(2000, 2000), 0u);
  // stamp slightly after `now` (event handler read millis() later than the main loop)
  CHECK_EQ(elapsedMs(2000, 2001), 0u);
  CHECK_EQ(elapsedMs(2000, 2000 + 59999), 0u);
  // across the millis() overflow
  CHECK_EQ(elapsedMs(100, 0xFFFFFF00u), 356u);
  // long ages stay correct (40 days)
  CHECK_EQ(elapsedMs(40u * 86400 * 1000, 0), 40u * 86400 * 1000);
  CHECK(reached(1000, 1000));
  CHECK(!reached(999, 1000));
  CHECK(reached(5, 0xFFFFFFF0u));
}

static void testRegionNames() {
  CHECK_STR(regionLabel(""), "ohne Region");
  CHECK_STR(regionLabel("at"), "Region at");
  CHECK(!knownRegions().empty());
  CHECK_STR(knownRegions()[0], "ch");
}

static void testOtherRegions() {
  RadioDiag d;
  d.otherRegion("at-vbg");
  d.otherRegion("");
  d.otherRegion("at-vbg");
  auto v = d.otherRegions();
  CHECK_EQ(v.size(), (size_t)2);
  CHECK_STR(v[0].first, "at-vbg");
  CHECK_EQ(v[0].second, (uint32_t)2);
  CHECK_STR(otherRegionsText(v), "at-vbg 2, ? 1");
  for (int i = 0; i < 20; i++) d.otherRegion("r" + std::to_string(i));
  CHECK(d.otherRegions().size() <= RadioDiag::MAX_REGIONS);
  uint32_t sum = 0;
  for (const auto& e : d.otherRegions()) sum += e.second;
  CHECK_EQ(sum, (uint32_t)23);   // nothing lost, overflow goes to "?"

  RxInfo rx;
  rx.route_type = 0;
  rx.scope = ScopeMatch::OTHER;
  rx.transport_code = 0x80f4;
  CHECK(describeRx(rx, "ch").find("fremde Region (80f4)") != std::string::npos);
  rx.other_region = "at-vbg";
  CHECK(describeRx(rx, "ch").find("fremde Region at-vbg,") != std::string::npos);
}

static void testDirectPingProto() {
  // New kinds survive the encoding; older firmware only knew up to PROBE
  for (Ctrl k : {Ctrl::PING_DIRECT, Ctrl::PONG_DIRECT}) {
    CtrlMsg m, d;
    m.type = k;
    m.ref = 0x12345678;
    m.sender = "Elternhaus";
    m.nonce = 0xBEEF;
    uint8_t buf[64] = {0};
    size_t len = encodeCtrl(buf, sizeof(buf), m);
    CHECK(len > 0);
    CHECK(decodeCtrl(buf, 32, d));
    CHECK(d.type == k);
    CHECK_EQ(d.ref, (uint32_t)0x12345678);
    buf[3] = 8;                                      // unknown kind -> rejected
    CHECK(!decodeCtrl(buf, 32, d));
  }
  CHECK(isZeroHop(Ctrl::PING_DIRECT));
  CHECK(isZeroHop(Ctrl::PONG_DIRECT));
  CHECK(!isZeroHop(Ctrl::PING));
  CHECK(!isZeroHop(Ctrl::PONG));
  CHECK(!isZeroHop(Ctrl::DELIVERED));
}

static void testNodeDirectPing() {
  Sim s;
  CHECK(s.nodes[0]->ping(s.net.now, true) != 0);
  CHECK(s.hosts[0].ctrl_sent.back() == Ctrl::PING_DIRECT);
  s.net.run(3100);                                   // answers come within 0.3-3 s
  CHECK_EQ(s.hosts[0].pongs.size(), (size_t)2);
  CHECK(s.hosts[1].pongs.empty());
  // the answers are zero-hop as well (otherwise repeaters would carry them through the region)
  for (int i = 1; i < 3; i++) {
    CHECK_EQ(s.hosts[i].ctrl_sent.size(), (size_t)1);
    CHECK(s.hosts[i].ctrl_sent[0] == Ctrl::PONG_DIRECT);
  }
  // a normal ping still gets a normal (flood) answer
  CHECK(s.nodes[0]->ping(s.net.now) != 0);
  s.net.run(7000);
  CHECK_EQ(s.hosts[0].pongs.size(), (size_t)4);
  CHECK(s.hosts[1].ctrl_sent.back() == Ctrl::PONG);
  // a late answer to an older ping is not counted for the new one
  uint32_t first = s.nodes[0]->ping(s.net.now, true);
  CHECK(first != 0);
  CHECK(s.nodes[0]->ping(s.net.now, true) != 0);     // next round before any answer
  CtrlMsg late;
  late.type = Ctrl::PONG_DIRECT;
  late.ref = first;
  late.sender = "Elternhaus";
  size_t before = s.hosts[0].pongs.size();
  s.nodes[0]->handleCtrl(late, 0, 3.0f, s.net.now);
  CHECK_EQ(s.hosts[0].pongs.size(), before);
}

static void testRangeTest() {
  RangeTest t;
  CHECK(!t.running());
  CHECK(!t.due(0));

  // --- direct, one round every 10 s, first one right away ---
  uint32_t t0 = 0xFFFFF000u;                         // runs across the millis() overflow
  t.start(true, t0, 10000, 30UL * 60 * 1000);
  CHECK(t.running());
  CHECK(t.direct());
  CHECK_EQ(t.intervalMs(), (uint32_t)10000);
  CHECK(t.due(t0));
  CHECK_EQ(t.roundNo(), (uint16_t)1);
  t.sent(true);
  t.reply("Elternhaus", 0, 11.5f, t0 + 1000);
  t.reply("Elternhaus", 0, 9.0f, t0 + 1500);         // second answer in the same round: ignored
  CHECK_EQ(t.peers().size(), (size_t)1);
  CHECK(t.peers()[0].snr == 11.5f);
  CHECK(!t.due(t0 + 5000));
  CHECK_EQ(t.msUntilNext(t0 + 5000), (uint32_t)5000);

  CHECK(t.due(t0 + 10000));                          // round 2 starts, round 1 is finished
  CHECK(t.takeFinished());
  CHECK_EQ(t.finishedNo(), (uint16_t)1);
  CHECK_STR(rangeRoundLine(t), "-- Ping #1: Elternhaus ✓ SNR 11.5");
  CHECK(!t.takeFinished());
  t.sent(true);
  t.reply("Bruderhaus", 0, -3.0f, t0 + 12000);

  CHECK(t.due(t0 + 20000));
  CHECK(t.takeFinished());
  CHECK_STR(rangeRoundLine(t), "-- Ping #2: Elternhaus ✗, Bruderhaus ✓ SNR -3.0");
  CHECK_STR(rangeSummaryLine(t), "-- Ping direkt bisher: 2 Runden, Elternhaus 1/2 (50 %), Bruderhaus 1/2 (50 %)");
  CHECK_EQ(t.roundsDone(), (uint16_t)2);
  CHECK_EQ(t.peerPercent(t.peers()[0]), 50);
  CHECK_EQ(t.peerPercent(t.peers()[1]), 50);

  // round 3 could not be sent (radio busy): counts for nobody
  t.sent(false);
  t.reply("Elternhaus", 0, 5.0f, t0 + 21000);        // cannot be an answer to an unsent ping
  CHECK(t.due(t0 + 30000));
  CHECK(!t.takeFinished());
  CHECK_EQ(t.roundsDone(), (uint16_t)2);
  CHECK_EQ(t.sendFails(), (uint16_t)1);

  // stopped right after the ping: not counted
  t.sent(true);
  t.stop(t0 + 31000);
  CHECK(!t.running());
  CHECK(!t.ended());
  CHECK_EQ(t.roundsDone(), (uint16_t)2);
  CHECK_STR(rangeSummaryLine(t),
            "-- Ping direkt beendet: 2 Runden, Elternhaus 1/2 (50 %), Bruderhaus 1/2 (50 %), 1 nicht gesendet");
  t.reply("Elternhaus", 0, 5.0f, t0 + 32000);        // after the end: ignored
  CHECK_EQ(t.peers()[0].ok_rounds, (uint16_t)1);

  // --- as in the recording: first ping after 30 s, then every minute, ends after one hour ---
  t.start(true, 1000, Recorder::PING_INTERVAL_MS, Recorder::DURATION_MS, Recorder::PING_DELAY_MS);
  CHECK(t.peers().empty());
  CHECK(!t.due(1000));
  CHECK(!t.due(1000 + 29999));
  uint32_t now = 1000, pings = 0, first = 0;
  for (; now <= 1000 + Recorder::DURATION_MS + Recorder::PING_INTERVAL_MS; now += 500) {
    if (t.due(now)) {
      if (pings == 0) first = now;
      pings++;
      t.sent(true);
      t.reply("Elternhaus", 0, 4.0f, now + 800);
    }
  }
  CHECK_EQ(first, (uint32_t)31000);
  CHECK(!t.running());
  CHECK(t.ended());
  CHECK_EQ(pings, (uint32_t)60);
  CHECK_EQ(t.roundsDone(), (uint16_t)60);
  CHECK_EQ(t.peerPercent(t.peers()[0]), 100);
  CHECK_STR(rangeSummaryLine(t), "-- Ping direkt beendet: 60 Runden, Elternhaus 60/60 (100 %)");

  // --- via the network ---
  t.start(false, 0, 60000, 30UL * 60 * 1000);
  CHECK(t.due(0));
  t.sent(true);
  t.reply("Elternhaus", 2, 1.0f, 8000);
  CHECK(!t.due(30000));
  CHECK(t.due(60000));
  CHECK(t.takeFinished());
  CHECK_STR(rangeRoundLine(t), "-- Ping #1: Elternhaus ✓ über 2 Station(en)");
  t.sent(true);
  t.stop(75000);                                     // 15 s after the ping: counts, as a miss
  CHECK_EQ(t.roundsDone(), (uint16_t)2);
  CHECK_STR(rangeSummaryLine(t), "-- Ping übers Netz beendet: 2 Runden, Elternhaus 1/2 (50 %)");

  // nobody answered at all
  t.start(true, 0, 10000, 30UL * 60 * 1000);
  CHECK(t.due(0));
  t.sent(true);
  CHECK(t.due(10000));
  CHECK(t.takeFinished());
  CHECK_STR(rangeRoundLine(t), "-- Ping #1: keine Antwort");
  t.stop(10500);
  CHECK_STR(rangeSummaryLine(t), "-- Ping direkt beendet: 1 Runde, keine Antwort");
}

static void testRecorder() {
  Recorder r;
  CHECK(!r.running());
  CHECK_EQ(r.remainingMs(0), (uint32_t)0);
  CHECK(!r.summaryDue(0));
  CHECK(!r.expired(0));

  uint32_t t0 = 0xFFFFF000u;                         // across the millis() overflow
  r.start(7, t0);
  CHECK(r.running());
  CHECK_EQ(r.number(), (uint16_t)7);
  CHECK(r.endReason() == Recorder::End::NONE);
  CHECK_EQ(r.remainingMs(t0), Recorder::DURATION_MS);
  CHECK_EQ(r.elapsedMs(t0 + 5000), (uint32_t)5000);
  CHECK(!r.summaryDue(t0));                          // no summary at the start
  CHECK(!r.summaryDue(t0 + Recorder::SUMMARY_MS - 1));
  CHECK(r.summaryDue(t0 + Recorder::SUMMARY_MS));
  CHECK(!r.summaryDue(t0 + Recorder::SUMMARY_MS + 1000));   // once per 10 minutes
  int summaries = 1;
  for (uint32_t ms = Recorder::SUMMARY_MS; ms < Recorder::DURATION_MS; ms += 1000) {
    if (r.summaryDue(t0 + ms)) summaries++;
  }
  CHECK_EQ(summaries, 5);                            // after 10..50 min; the end writes the 6th
  CHECK(!r.expired(t0 + Recorder::DURATION_MS - 1));
  CHECK(r.expired(t0 + Recorder::DURATION_MS));
  CHECK_EQ(r.remainingMs(t0 + Recorder::DURATION_MS + 5), (uint32_t)0);

  // status line: time left (rounded up), packets, echoes; fits 24 columns of 5 px
  r.packets = 123;
  r.echoes = 4;
  CHECK_STR(recordStatusLine(r, t0 + 1000), "Aufz 59:59  P123  E4");
  CHECK_STR(recordStatusLine(r, t0), "Aufz 60:00  P123  E4");
  r.packets = 1234567;
  r.echoes = 5000;
  CHECK(recordStatusLine(r, t0).size() <= 24);

  // file size limit; `reserve` keeps room for the closing lines
  CHECK(r.account(1000));
  CHECK_EQ(r.bytes(), (uint32_t)1000);
  CHECK(!r.account(Recorder::MAX_FILE_BYTES));
  CHECK_EQ(r.bytes(), (uint32_t)1000);
  CHECK(r.account(Recorder::MAX_FILE_BYTES - 1000 - 500, 500));
  CHECK(!r.account(1, 500));
  CHECK(r.account(500));

  r.stop(Recorder::End::FULL);
  CHECK(!r.running());
  CHECK(r.endReason() == Recorder::End::FULL);
  r.stop(Recorder::End::STOPPED);                    // already stopped: the reason stays
  CHECK(r.endReason() == Recorder::End::FULL);
  CHECK_STR(recordEndText(Recorder::End::TIME), "nach 60 Minuten");
  CHECK(!recordEndText(Recorder::End::WRITE_ERROR).empty());

  CHECK_STR(recordStamp(0), "[00:00] ");
  CHECK_STR(recordStamp(425999), "[07:05] ");
  CHECK_STR(recordStamp(Recorder::DURATION_MS), "[60:00] ");

  // file names
  CHECK_STR(recordFileName(7), "/rec-0007.txt");
  CHECK_STR(recordFileName(12345), "/rec-12345.txt");
  CHECK_EQ(recordFileNumber("/rec-0007.txt"), (uint16_t)7);
  CHECK_EQ(recordFileNumber("rec-0042.txt"), (uint16_t)42);
  CHECK_EQ(recordFileNumber("rec-12345.txt"), (uint16_t)12345);
  CHECK_EQ(recordFileNumber("rec-0000.txt"), (uint16_t)0);
  CHECK_EQ(recordFileNumber("rec-00x7.txt"), (uint16_t)0);
  CHECK_EQ(recordFileNumber("rec-.txt"), (uint16_t)0);
  CHECK_EQ(recordFileNumber("rec-0007.log"), (uint16_t)0);
  CHECK_EQ(recordFileNumber("other.txt"), (uint16_t)0);
  CHECK_EQ(recordFileNumber("rec-99999.txt"), (uint16_t)0);

  // numbering and which old ones go
  CHECK_EQ(recordNextNumber({}), (uint16_t)1);
  CHECK_EQ(recordNextNumber({3, 9, 4}), (uint16_t)10);
  CHECK(recordFilesToDelete({}, 5).empty());
  CHECK(recordFilesToDelete({1, 2, 3, 4}, 5).empty());
  std::vector<uint16_t> del = recordFilesToDelete({9, 5, 7, 6, 8}, 5);
  CHECK_EQ(del.size(), (size_t)1);
  CHECK_EQ(del[0], (uint16_t)5);
  del = recordFilesToDelete({12, 3, 10, 11, 4, 5, 6}, 5);
  CHECK_EQ(del.size(), (size_t)3);
  CHECK_EQ(del[0], (uint16_t)3);
  CHECK_EQ(del[2], (uint16_t)5);
}

// Debounced button: short and long presses, bounce, millis() overflow, two independent buttons
static void testButton() {
  using bf::Press;
  // feeds `raw` from t0 to t1 in 5 ms steps, returns the presses seen
  auto run = [](bf::Button& b, bool raw, uint32_t t0, uint32_t t1, std::vector<Press>& out) {
    for (uint32_t t = t0; t != t1; t += 5) {
      Press p = b.update(raw, t);
      if (p != Press::NONE) out.push_back(p);
    }
  };
  {
    bf::Button b;
    std::vector<Press> seen;
    run(b, false, 1000, 1100, seen);
    run(b, true, 1100, 1300, seen);       // 200 ms
    run(b, false, 1300, 1400, seen);
    CHECK(seen.size() == 1 && seen[0] == Press::SHORT);
  }
  {
    bf::Button b;
    std::vector<Press> seen;
    run(b, true, 1000, 2500, seen);       // held 1.5 s: one LONG, nothing on release
    CHECK(seen.size() == 1 && seen[0] == Press::LONG);
    run(b, false, 2500, 2600, seen);
    CHECK(seen.size() == 1);
  }
  {
    bf::Button b;                         // contact bounce shorter than the debounce time
    std::vector<Press> seen;
    for (uint32_t t = 1000; t < 1020; t += 5) {
      Press p = b.update((t / 5) % 2 == 0, t);
      if (p != Press::NONE) seen.push_back(p);
    }
    run(b, false, 1020, 1200, seen);
    CHECK(seen.empty());
  }
  {
    bf::Button b;                         // across the millis() overflow
    std::vector<Press> seen;
    run(b, false, 0xFFFFFF38u, 0xFFFFFF9Cu, seen);
    run(b, true, 0xFFFFFF9Cu, 0x00000064u, seen);   // 200 ms across the overflow
    run(b, false, 0x00000064u, 0x000000C8u, seen);
    CHECK(seen.size() == 1 && seen[0] == Press::SHORT);
  }
  {
    bf::Button ok, menu;                  // two buttons do not influence each other
    std::vector<Press> a, m;
    for (uint32_t t = 1000; t < 3000; t += 5) {
      Press p = ok.update(t >= 1100 && t < 1300, t);
      if (p != Press::NONE) a.push_back(p);
      p = menu.update(t >= 1200 && t < 2300, t);
      if (p != Press::NONE) m.push_back(p);
    }
    CHECK(a.size() == 1 && a[0] == Press::SHORT);
    CHECK(m.size() == 1 && m[0] == Press::LONG);
  }
}

// ---------------------------------------------------------------------------
static void testFreqCorrection() {
  int32_t hz = 12345;
  CHECK(parseCorrectionKhz("+10.5", hz) && hz == 10500);
  CHECK(parseCorrectionKhz("-3", hz) && hz == -3000);
  CHECK(parseCorrectionKhz("0", hz) && hz == 0);
  CHECK(parseCorrectionKhz("10,5", hz) && hz == 10500);        // Swiss/German decimal comma
  CHECK(parseCorrectionKhz(" 7.25 kHz", hz) && hz == 7250);
  CHECK(parseCorrectionKhz("-0.1KHZ", hz) && hz == -100);
  CHECK(parseCorrectionKhz("30", hz) && hz == 30000);
  CHECK(parseCorrectionKhz("-30.0", hz) && hz == -30000);
  hz = 77;
  CHECK(!parseCorrectionKhz("30.1", hz));                      // outside +/-30 kHz
  CHECK(!parseCorrectionKhz("-31", hz));
  CHECK(!parseCorrectionKhz("", hz));
  CHECK(!parseCorrectionKhz("+", hz));
  CHECK(!parseCorrectionKhz("abc", hz));
  CHECK(!parseCorrectionKhz("1.2.3", hz));
  CHECK(!parseCorrectionKhz("5 MHz", hz));
  CHECK(!parseCorrectionKhz("12345678901", hz));
  CHECK_EQ(hz, 77);                                            // unchanged on error

  CHECK_EQ(khzToHz(10.5), 10500);
  CHECK_EQ(khzToHz(-2.0004), -2000);
  CHECK(correctionInRange(30000) && correctionInRange(-30000) && !correctionInRange(30001));

  CHECK_STR(formatKhz(10.5), "+10.5");
  CHECK_STR(formatKhz(-3), "-3.0");
  CHECK_STR(formatKhz(0), "0.0");
  CHECK_STR(formatKhz(-0.04), "0.0");                          // no "-0.0"
  CHECK_STR(formatKhz(1.25), "+1.3");
  CHECK_STR(formatCorrection(-11200), "-11.2");
  CHECK_STR(formatCorrection(10000), "+10.0");

  // corrected frequency and band limits (863-870 MHz)
  CHECK(fabs(tunedFreqMHz(869.618, 10500) - 869.6285) < 1e-9);
  CHECK(fabs(tunedFreqMHz(869.618, -3000) - 869.615) < 1e-9);
  CHECK(tunedInBand(869.618, 30000));
  CHECK(tunedInBand(869.618, -30000));
  CHECK(!tunedInBand(869.99, 20000));                          // 870.01 MHz: outside
  CHECK(tunedInBand(869.97, 30000));                           // exactly 870.000 MHz
  CHECK(!tunedInBand(863.01, -20000));                         // 862.99 MHz
  CHECK(!tunedInBand(862.0, 0));                               // nominal itself outside
  CHECK(!tunedInBand(869.0, 40000));                           // correction outside +/-30 kHz
  CHECK(freqInBand(863.0) && freqInBand(870.0) && !freqInBand(870.0001));
}

static void testFreqDeviation() {
  // sign: SX127x FEI = receiver - sender (datasheet AFC step FRF_new = FRF - FErr)
  CHECK(fabs(deviationFromSx127xFeiHz(-10000.0f) - 10.0f) < 1e-4);   // sender 10 kHz above us
  CHECK(fabs(deviationFromSx127xFeiHz(2500.0f) + 2.5f) < 1e-4);

  FreqDeviation d;
  int32_t v = 0;
  CHECK_EQ(d.count(DevSource::NETWORK), (size_t)0);
  CHECK(d.mean(DevSource::NETWORK) == 0);
  CHECK(!d.suggestion(0, v));
  CHECK_STR(deviationLine(d, 0), "-- Frequenzabweichung (Sender minus eigene Frequenz, Mittel der letzten 16, "
                                 "Korrektur 0.0 kHz): Netz noch keine Pakete, eigene Häuser direkt noch keine Pakete");
  CHECK_STR(suggestionLine(d, 0), "");

  d.add(10.0f, DevSource::NETWORK);
  d.add(11.0f, DevSource::NETWORK);
  CHECK(!d.suggestion(0, v));                                  // only 2 packets
  d.add(12.6f, DevSource::NETWORK);
  d.add(0.5f, DevSource::HOUSE);
  d.add(99.0f, DevSource::UNKNOWN);                            // ignored
  CHECK_EQ(d.count(DevSource::NETWORK), (size_t)3);
  CHECK_EQ(d.count(DevSource::HOUSE), (size_t)1);
  CHECK_EQ(d.count(DevSource::UNKNOWN), (size_t)0);
  CHECK(fabs(d.mean(DevSource::NETWORK) - 11.2f) < 1e-4);
  CHECK(d.suggestion(0, v) && v == 11200);
  CHECK(d.suggestion(-1000, v) && v == 10200);                 // relative to the current correction
  CHECK_STR(suggestionLine(d, 0), "-- Vorschlag: /korrektur +11.2");
  CHECK_STR(deviationLine(d, 0), "-- Frequenzabweichung (Sender minus eigene Frequenz, Mittel der letzten 16, "
                                 "Korrektur 0.0 kHz): Netz +11.2 kHz (3 Pakete), eigene Häuser direkt +0.5 kHz (1 Paket)");
  CHECK(!d.suggestion(25000, v));                              // 36.2 kHz would leave +/-30 kHz

  // the ring keeps only the last 16 packets
  for (int i = 0; i < 16; i++) d.add(1.0f, DevSource::NETWORK);
  CHECK_EQ(d.count(DevSource::NETWORK), (size_t)16);
  CHECK(fabs(d.mean(DevSource::NETWORK) - 1.0f) < 1e-4);
  CHECK(!d.suggestion(10000, v));                              // below 1.5 kHz: correction is fine
  d.add(-30.0f, DevSource::NETWORK);                           // replaces the oldest ones
  d.add(-30.0f, DevSource::NETWORK);
  CHECK_EQ(d.count(DevSource::NETWORK), (size_t)16);
  CHECK(fabs(d.mean(DevSource::NETWORK) - (14.0f - 60.0f) / 16) < 1e-4);
  CHECK(d.suggestion(10000, v) && v == 7100);                  // 10.0 - 2.875 = 7.125 -> 7.1
  CHECK_STR(suggestionLine(d, 10000), "-- Vorschlag: /korrektur +7.1");

  d.clear();
  CHECK_EQ(d.count(DevSource::NETWORK), (size_t)0);
  CHECK_EQ(d.count(DevSource::HOUSE), (size_t)0);

  // log line shows the deviation if the radio measured it
  RxInfo rx;
  rx.payload_type = 5;   // GRP_TXT
  rx.route_type = 1;
  rx.rssi = -100;
  rx.snr = 7.5f;
  std::string plain = describeRx(rx, "ch");
  CHECK(plain.find("Abw.") == std::string::npos);
  rx.has_dev = true;
  rx.dev_khz = 1.24f;
  std::string with = describeRx(rx, "ch");
  CHECK(with.find("SNR 7.5, Abw. +1.2 kHz") != std::string::npos);
}

// Conversation for the display: inbox and outbox merged, newest first
static void testTimeline() {
  auto in = [](uint32_t up, bool prev = false) {
    InMsg m;
    m.rx_uptime_s = up;
    m.from_prev_boot = prev;
    return m;
  };
  auto out = [](uint32_t up) {
    OutMsg m;
    m.sent_uptime_s = up;
    return m;
  };
  auto show = [](const std::vector<TimelineEntry>& tl) {
    std::string s;
    for (const auto& e : tl) s += (e.sent ? "S" : "R") + std::to_string(e.index) + " ";
    return s;
  };
  std::vector<InMsg> inbox;
  std::vector<OutMsg> outbox;
  CHECK(buildTimeline(inbox, outbox).empty());

  outbox = {out(10)};
  CHECK_STR(show(buildTimeline(inbox, outbox)), "S0 ");            // a device that only ever sent
  inbox = {in(5)};
  outbox.clear();
  CHECK_STR(show(buildTimeline(inbox, outbox)), "R0 ");            // ... or only ever received

  // interleaved: received 5, sent 10, received 20, sent 30, received 40
  inbox = {in(5), in(20), in(40)};
  outbox = {out(10), out(30)};
  CHECK_STR(show(buildTimeline(inbox, outbox)), "R2 S1 R1 S0 R0 ");

  // the latest is the sent one
  outbox.push_back(out(50));
  CHECK_STR(show(buildTimeline(inbox, outbox)), "S2 R2 S1 R1 S0 R0 ");

  // messages from before the restart are older than everything from this run, whatever their
  // (meaningless) stamp says, and keep their own order
  inbox = {in(9999, true), in(0, true), in(7)};
  outbox = {out(3), out(8)};
  CHECK_STR(show(buildTimeline(inbox, outbox)), "S1 R2 S0 R1 R0 ");

  // same second: the sent message counts as the newer one
  inbox = {in(12)};
  outbox = {out(12)};
  CHECK_STR(show(buildTimeline(inbox, outbox)), "S0 R0 ");

  // with real nodes: house 1 receives, answers, receives again
  Sim sim;
  CHECK(sim.nodes[0]->send("Hallo", sim.net.now) != 0);
  CHECK_STR(show(buildTimeline(sim.nodes[1]->inbox(), sim.nodes[1]->outbox())), "R0 ");
  sim.net.run(20000);
  CHECK(sim.nodes[1]->send("Antwort", sim.net.now) != 0);
  CHECK_STR(show(buildTimeline(sim.nodes[1]->inbox(), sim.nodes[1]->outbox())), "S0 R0 ");
  sim.net.run(20000);
  CHECK(sim.nodes[0]->send("Danke", sim.net.now) != 0);
  CHECK_STR(show(buildTimeline(sim.nodes[1]->inbox(), sim.nodes[1]->outbox())), "R1 S0 R0 ");
}

// Pages of a long text on the display, with room for the "more follows" marker
static void testPaginate() {
  CHECK(paginate("", 21, 3, 3).empty());
  auto p = paginate("Hallo zusammen", 21, 3, 3);
  CHECK_EQ(p.size(), (size_t)1);
  CHECK_EQ(p[0].size(), (size_t)1);
  CHECK_STR(p[0][0], "Hallo zusammen");

  // exactly three full rows: one page, nothing is shortened
  p = paginate("aaaaaaaaaaaaaaaaaaaaa bbbbbbbbbbbbbbbbbbbbb ccccccccccccccccccccc", 21, 3, 3);
  CHECK_EQ(p.size(), (size_t)1);
  CHECK_STR(p[0][2], "ccccccccccccccccccccc");

  // more text: the last row of the first page leaves three columns free
  std::string text = "eins zwei drei vier fünf sechs sieben acht neun zehn elf zwölf dreizehn vierzehn "
                     "fünfzehn sechzehn siebzehn achtzehn neunzehn zwanzig";
  p = paginate(text, 21, 3, 3);
  CHECK(p.size() >= 2);
  std::string joined;
  for (size_t i = 0; i < p.size(); i++) {
    CHECK(p[i].size() <= 3);
    if (i + 1 < p.size()) {
      CHECK_EQ(p[i].size(), (size_t)3);
      CHECK(utf8Length(p[i][2]) <= 18);
    }
    for (const auto& l : p[i]) {
      CHECK(utf8Length(l) <= 21);
      joined += (joined.empty() ? "" : " ") + l;
    }
  }
  CHECK_STR(joined, text);                                  // nothing lost, nothing doubled

  // a word longer than a row still ends
  p = paginate(std::string(200, 'x'), 21, 3, 3);
  size_t total = 0;
  for (const auto& page : p) for (const auto& l : page) total += l.size();
  CHECK_EQ(total, (size_t)200);
  CHECK_EQ(paginate("abc", 0, 3, 3).size(), (size_t)0);
  CHECK_EQ(paginate("abc", 21, 0, 3).size(), (size_t)0);
  CHECK_EQ(paginate("a b c", 1, 1, 3).size(), (size_t)3);   // marker wider than the row: ignored
}

// "/bild": one pixel row of the display buffer as hex
static void testScreenRowHex() {
  uint8_t buf[128 * 8];
  memset(buf, 0, sizeof(buf));
  CHECK_STR(screenRowHex(buf, 128, 0), std::string(32, '0'));
  buf[0] = 0x01;                 // pixel (0, 0)
  buf[127] = 0x01;               // pixel (127, 0)
  buf[5] = 0x80;                 // pixel (5, 7)
  buf[128 * 7 + 4] = 0x80;       // pixel (4, 63)
  buf[128 + 9] = 0x02;           // pixel (9, 9)
  CHECK_STR(screenRowHex(buf, 128, 0), "8" + std::string(30, '0') + "1");
  CHECK_STR(screenRowHex(buf, 128, 7), "04" + std::string(30, '0'));
  CHECK_STR(screenRowHex(buf, 128, 9), "004" + std::string(29, '0'));
  CHECK_STR(screenRowHex(buf, 128, 63), "08" + std::string(30, '0'));
  CHECK_STR(screenRowHex(buf, 128, 1), std::string(32, '0'));
}

int main() {
  testTime();
  testNodeUptime();
  testText();
  testKeymap();
  testProto();
  testNodeHappyPath();
  testNodeRetry();
  testNodeGiveUp();
  testNodeLostReceipt();
  testNodeLostReceiptViaRepeater();
  testNodeMisc();
  testNodeClearHistory();
  testNodeClearThenRetry();
  testDiag();
  testRadioDiag();
  testEchoCount();
  testProbeNotAnswered();
  testProbeRounds();
  testProbeVerdicts();
  testRegionNames();
  testOtherRegions();
  testDirectPingProto();
  testNodeDirectPing();
  testRangeTest();
  testRecorder();
  testButton();
  testFreqCorrection();
  testFreqDeviation();
  testTimeline();
  testPaginate();
  testScreenRowHex();
  printf("%d checks, %d failed\n", g_checks, g_failed);
  return g_failed == 0 ? 0 : 1;
}
