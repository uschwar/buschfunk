#include "BleLink.h"
#include <bf_time.h>
#include <NimBLEDevice.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include <deque>
#include <esp_random.h>
#include <stdarg.h>
#include "Settings.h"

// Only accept new (not yet paired) keyboards when they are close by.
#ifndef BF_KBD_MIN_RSSI
  #define BF_KBD_MIN_RSSI -80
#endif

namespace blelink {

// Nordic UART Service – understood by many "BLE terminal" apps and by Web Bluetooth
static const char* NUS_SERVICE_UUID = "6E400001-B5A3-F393-E0A9-E50E24DCCA9E";
static const char* NUS_RX_UUID = "6E400002-B5A3-F393-E0A9-E50E24DCCA9E";   // phone -> device
static const char* NUS_TX_UUID = "6E400003-B5A3-F393-E0A9-E50E24DCCA9E";   // device -> phone

static const NimBLEUUID HID_SERVICE((uint16_t)0x1812);
static const NimBLEUUID HID_REPORT((uint16_t)0x2A4D);
static const NimBLEUUID HID_BOOT_KEYBOARD_INPUT((uint16_t)0x2A22);

#define APPEARANCE_GENERIC_HID 960
#define APPEARANCE_KEYBOARD 961
#define PAIRING_DISPLAY_DELAY_MS 1200     // paired devices connect faster -> no code needed
#define PHONE_AUTH_TIMEOUT_MS 60000
#define MAX_KNOWN_KEYBOARDS 3
#define NO_CONNECTION 0xFFFF

struct KeyReport { uint8_t data[8]; };
struct KnownKeyboard { uint8_t addr[6]; uint8_t type; };
struct Ignored { uint8_t addr[6]; uint32_t until_ms; };

static QueueHandle_t q_reports = nullptr;   // KeyReport
static QueueHandle_t q_lines = nullptr;     // char* (allocated with strdup)
static QueueHandle_t q_debug = nullptr;     // char* (strdup): keyboard search lines for USB/phone

// "/tastatur suchen": report every Bluetooth device seen once, for this long
#define KBD_SEARCH_MS 60000
static volatile bool search_active = false;
static volatile uint32_t search_until = 0;
static uint8_t search_seen[48][6];          // only touched by the NimBLE scan callback
static int search_seen_n = 0;
static volatile uint32_t search_others = 0; // devices without name and without keyboard features
static uint8_t search_others_bits[32];      // rough de-duplication of those (hash of the address)

static void debugLine(const char* fmt, ...) {
  if (q_debug == nullptr) return;
  char buf[160];
  va_list ap;
  va_start(ap, fmt);
  vsnprintf(buf, sizeof(buf), fmt, ap);
  va_end(ap);
  char* s = strdup(buf);
  if (s != nullptr && xQueueSend(q_debug, &s, 0) != pdTRUE) free(s);
}
static QueueHandle_t q_events = nullptr;    // uint8_t (Event)

static uint32_t passkey = 0;

// --- Keyboard (we are central) ---
static NimBLEClient* kb_client = nullptr;
static volatile bool kb_connected = false;
static volatile bool kb_pairing = false;
static volatile uint32_t kb_pair_since = 0;
static volatile bool kb_have_candidate = false;
static volatile bool kb_forget_request = false;
static uint8_t kb_candidate_addr[6];
static uint8_t kb_candidate_type = 0;
static char kb_candidate_name[24];          // written by the scan callback before kb_have_candidate
// Changed by bf_kbd, read by the NimBLE scan callback -> guarded by known_mux.
// Saved to flash by the main loop only (known_dirty), so that NVS is written from one task.
static KnownKeyboard known[MAX_KNOWN_KEYBOARDS];
static int known_count = 0;
static portMUX_TYPE known_mux = portMUX_INITIALIZER_UNLOCKED;
static volatile bool known_dirty = false;
static Ignored ignored[4];

// --- Phone (we are peripheral) ---
static NimBLECharacteristic* tx_char = nullptr;
static volatile uint16_t phone_conn = NO_CONNECTION;
static volatile bool phone_auth = false;
static volatile uint32_t phone_since = 0;
static std::string rx_buffer;               // only used in the BLE task
static std::deque<std::string> tx_queue;    // only used in the main loop
static uint32_t last_tx_ms = 0;

static void pushEvent(Event e) {
  uint8_t v = (uint8_t)e;
  if (q_events != nullptr) xQueueSend(q_events, &v, 0);
}

// ---------------------------------------------------------------------------
// List of known keyboards (so a paired keyboard reconnects by itself)
// ---------------------------------------------------------------------------
static void loadKnown() {
  uint8_t buf[sizeof(known)];
  size_t len = Settings::loadBlob("kbds", buf, sizeof(buf));
  known_count = (int)(len / sizeof(KnownKeyboard));
  if (known_count > MAX_KNOWN_KEYBOARDS) known_count = 0;
  memcpy(known, buf, known_count * sizeof(KnownKeyboard));
}

// Main loop only: writes the list to flash if it changed.
static void saveKnownIfDirty() {
  if (!known_dirty) return;
  KnownKeyboard copy[MAX_KNOWN_KEYBOARDS];
  int n;
  portENTER_CRITICAL(&known_mux);
  n = known_count;
  memcpy(copy, known, sizeof(copy));
  known_dirty = false;
  portEXIT_CRITICAL(&known_mux);
  uint8_t dummy = 0;
  if (n == 0) Settings::saveBlob("kbds", &dummy, 1);   // length 1 = empty list
  else Settings::saveBlob("kbds", (const uint8_t*)copy, n * sizeof(KnownKeyboard));
}

static int findKnownLocked(const uint8_t addr[6]) {
  for (int i = 0; i < known_count; i++) {
    if (memcmp(known[i].addr, addr, 6) == 0) return i;
  }
  return -1;
}

static bool isKnown(const uint8_t addr[6]) {
  portENTER_CRITICAL(&known_mux);
  bool found = findKnownLocked(addr) >= 0;
  portEXIT_CRITICAL(&known_mux);
  return found;
}

static void addKnown(const uint8_t addr[6], uint8_t type) {
  portENTER_CRITICAL(&known_mux);
  if (findKnownLocked(addr) < 0) {
    if (known_count >= MAX_KNOWN_KEYBOARDS) {   // evict the oldest
      memmove(&known[0], &known[1], (MAX_KNOWN_KEYBOARDS - 1) * sizeof(KnownKeyboard));
      known_count = MAX_KNOWN_KEYBOARDS - 1;
    }
    memcpy(known[known_count].addr, addr, 6);
    known[known_count].type = type;
    known_count++;
    known_dirty = true;
  }
  portEXIT_CRITICAL(&known_mux);
}

static void removeKnown(const uint8_t addr[6]) {
  portENTER_CRITICAL(&known_mux);
  int i = findKnownLocked(addr);
  if (i >= 0) {
    memmove(&known[i], &known[i + 1], (known_count - i - 1) * sizeof(KnownKeyboard));
    known_count--;
    known_dirty = true;
  }
  portEXIT_CRITICAL(&known_mux);
}

static bool isIgnored(const uint8_t addr[6], uint32_t now) {
  for (auto& ig : ignored) {
    if (ig.until_ms != 0 && memcmp(ig.addr, addr, 6) == 0) {
      if ((int32_t)(now - ig.until_ms) < 0) return true;
      ig.until_ms = 0;
    }
  }
  return false;
}

static void ignoreFor(const uint8_t addr[6], uint32_t ms) {
  static int next = 0;
  memcpy(ignored[next].addr, addr, 6);
  ignored[next].until_ms = millis() + ms;
  if (ignored[next].until_ms == 0) ignored[next].until_ms = 1;
  next = (next + 1) % 4;
}

// ---------------------------------------------------------------------------
// Keyboard: scanning
// ---------------------------------------------------------------------------
class ScanCallbacks : public NimBLEAdvertisedDeviceCallbacks {
  void onResult(NimBLEAdvertisedDevice* dev) override {
    if (search_active) report(dev);
    if (kb_connected || kb_have_candidate) return;
    NimBLEAddress addr = dev->getAddress();
    const uint8_t* native = addr.getNative();

    bool is_known = isKnown(native);
    if (!is_known) {
      bool looks_like_keyboard = dev->isAdvertisingService(HID_SERVICE) ||
          (dev->haveAppearance() &&
           (dev->getAppearance() == APPEARANCE_KEYBOARD || dev->getAppearance() == APPEARANCE_GENERIC_HID));
      if (!looks_like_keyboard || dev->getRSSI() < BF_KBD_MIN_RSSI) return;
    }
    if (isIgnored(native, millis())) return;

    memcpy(kb_candidate_addr, native, 6);
    kb_candidate_type = addr.getType();
    std::string nm = dev->haveName() ? dev->getName() : std::string();
    strncpy(kb_candidate_name, nm.c_str(), sizeof(kb_candidate_name) - 1);
    kb_candidate_name[sizeof(kb_candidate_name) - 1] = 0;
    kb_have_candidate = true;
    // The scan is NOT stopped here but right afterwards in the keyboard task: stopping it in the
    // middle of the callback would pull the just-reported device out from under the library.
  }

  // "/tastatur suchen": one line per device and why it would (not) be used
  void report(NimBLEAdvertisedDevice* dev) {
    if ((int32_t)(millis() - search_until) >= 0) {
      search_active = false;
      debugLine("-- Suche beendet. Dazu etwa %lu Geräte ohne Namen und ohne Tastatur-Merkmal (Handys, Uhren ...).",
                (unsigned long)search_others);
      return;
    }
    const uint8_t* a = dev->getAddress().getNative();
    bool hid = dev->isAdvertisingService(HID_SERVICE);
    int app = dev->haveAppearance() ? dev->getAppearance() : -1;
    bool kbd = hid || app == APPEARANCE_KEYBOARD || app == APPEARANCE_GENERIC_HID;
    // unnamed non-keyboards (phones, watches with random addresses) are only counted, so the list
    // keeps room for the keyboard
    if (!kbd && !dev->haveName() && !isKnown(a)) {
      uint8_t h = (uint8_t)(a[0] * 31 + a[1] * 7 + a[5]);
      if (!(search_others_bits[h >> 3] & (1 << (h & 7)))) {
        search_others_bits[h >> 3] |= (uint8_t)(1 << (h & 7));
        search_others++;
      }
      return;
    }
    for (int i = 0; i < search_seen_n; i++) if (memcmp(search_seen[i], a, 6) == 0) return;
    if (search_seen_n >= 48) return;
    memcpy(search_seen[search_seen_n++], a, 6);
    const char* verdict = isKnown(a) ? "gekoppelt, verbindet von selbst"
                          : !kbd ? "keine Tastatur (meldet weder HID-Dienst noch Tastatur-Erscheinung)"
                          : dev->getRSSI() < BF_KBD_MIN_RSSI ? "Tastatur, aber zu weit weg (näher ran)"
                          : "Tastatur -> wird gekoppelt";
    std::string name = dev->haveName() ? dev->getName() : std::string("(ohne Namen)");
    debugLine("-- BT %s %d dBm \"%s\" HID:%s Erscheinung:%d -> %s", dev->getAddress().toString().c_str(),
              dev->getRSSI(), name.c_str(), hid ? "ja" : "nein", app, verdict);
  }
};

static void onHidNotify(NimBLERemoteCharacteristic* chr, uint8_t* data, size_t len, bool is_notify) {
  // Standard keyboard report: [modifiers, reserved, 6 key codes]. Other reports
  // (volume keys, mouse data …) have a different length and are ignored.
  if (len != 8 || q_reports == nullptr) return;
  KeyReport r;
  memcpy(r.data, data, 8);
  xQueueSend(q_reports, &r, 0);
}

static bool setupHid(NimBLEClient* client) {
  NimBLERemoteService* hid = client->getService(HID_SERVICE);
  if (hid == nullptr) return false;
  std::vector<NimBLERemoteCharacteristic*>* chars = hid->getCharacteristics(true);
  if (chars == nullptr) return false;
  int subscribed = 0;
  for (NimBLERemoteCharacteristic* chr : *chars) {
    NimBLEUUID uuid = chr->getUUID();
    if ((uuid == HID_REPORT || uuid == HID_BOOT_KEYBOARD_INPUT) && chr->canNotify()) {
      if (chr->subscribe(true, onHidNotify, true)) subscribed++;
    }
  }
  return subscribed > 0;
}

// The address bytes we keep come from NimBLEAddress::getNative() (internal byte order). The
// NimBLEAddress(uint8_t[6], type) constructor expects the reverse (display) order and would turn
// them around -> build the address from ble_addr_t, which takes the internal order as it is.
static NimBLEAddress toAddress(const uint8_t native[6], uint8_t type) {
  ble_addr_t a;
  a.type = type;
  memcpy(a.val, native, 6);
  return NimBLEAddress(a);
}

static void startScan() {
  NimBLEScan* scan = NimBLEDevice::getScan();
  // Only scan for 30 seconds at a time and then start over: on restart the library frees its
  // list of seen devices. With an endless scan this list would grow over weeks (other people's
  // phones keep changing their address) and eventually fill the memory.
  if (!scan->isScanning()) scan->start(30, nullptr, false);
}

static void doForgetKeyboards() {
  if (kb_client != nullptr && kb_client->isConnected()) kb_client->disconnect();
  KnownKeyboard copy[MAX_KNOWN_KEYBOARDS];
  int n;
  portENTER_CRITICAL(&known_mux);
  n = known_count;
  memcpy(copy, known, sizeof(copy));
  known_count = 0;
  known_dirty = true;
  portEXIT_CRITICAL(&known_mux);
  for (int i = 0; i < n; i++) {
    NimBLEDevice::deleteBond(toAddress(copy[i].addr, copy[i].type));
  }
  memset(ignored, 0, sizeof(ignored));
}

// ---------------------------------------------------------------------------
// Keyboard: own task (connecting/pairing blocks for seconds)
// ---------------------------------------------------------------------------
static void keyboardTask(void* arg) {
  for (;;) {
    if (kb_forget_request) {
      kb_forget_request = false;
      doForgetKeyboards();
    }
    if (!kb_have_candidate) {
      startScan();
      vTaskDelay(pdMS_TO_TICKS(250));
      continue;
    }

    NimBLEDevice::getScan()->stop();
    NimBLEAddress addr = toAddress(kb_candidate_addr, kb_candidate_type);
    bool was_known = isKnown(kb_candidate_addr);

    if (kb_client == nullptr) {
      kb_client = NimBLEDevice::createClient();
      kb_client->setConnectTimeout(6);
      // interval 15–30 ms, supervision timeout 4 s (keyboards usually request their own values afterwards)
      kb_client->setConnectionParams(12, 24, 0, 400);
    }

    debugLine("-- Tastatur %s: verbinde ...", addr.toString().c_str());
    bool ok = kb_client->connect(addr, true);
    if (!ok) debugLine("-- Tastatur: Verbindung fehlgeschlagen");
    bool new_pairing = false;
    if (ok) {
      new_pairing = !NimBLEDevice::isBonded(kb_client->getConnInfo().getIdAddress());
      kb_pair_since = millis();
      kb_pairing = new_pairing;
      if (new_pairing) debugLine("-- Tastatur: neue Kopplung, Code auf dem Display eintippen + Enter");
      ok = kb_client->secureConnection();
      kb_pairing = false;
      if (!ok) debugLine("-- Tastatur: Kopplung/Verschlüsselung fehlgeschlagen");
      if (!ok && was_known) {
        // the keyboard has "forgotten" us (e.g. paired with another device) -> pair again next time
        NimBLEDevice::deleteBond(addr);
        removeKnown(kb_candidate_addr);
      }
    }
    if (ok) {
      ok = setupHid(kb_client);
      if (!ok) debugLine("-- Tastatur: kein Tastatur-Dienst (HID) gefunden");
    }

    if (!ok) {
      if (kb_client->isConnected()) kb_client->disconnect();
      if (new_pairing) pushEvent(Event::KEYBOARD_PAIR_FAILED);
      ignoreFor(kb_candidate_addr, new_pairing ? 20000 : 8000);
      kb_have_candidate = false;
      vTaskDelay(pdMS_TO_TICKS(500));
      continue;
    }

    addKnown(kb_candidate_addr, kb_candidate_type);
    kb_connected = true;
    pushEvent(Event::KEYBOARD_CONNECTED);

    while (kb_client->isConnected()) {
      if (kb_forget_request) break;
      vTaskDelay(pdMS_TO_TICKS(200));
    }

    kb_connected = false;
    kb_have_candidate = false;
    pushEvent(Event::KEYBOARD_DISCONNECTED);
  }
}

// ---------------------------------------------------------------------------
// Phone: server
// ---------------------------------------------------------------------------
class ServerCallbacks : public NimBLEServerCallbacks {
  void onConnect(NimBLEServer* server, ble_gap_conn_desc* desc) override {
    if (phone_conn != NO_CONNECTION) {     // only one phone may be connected at a time
      server->disconnect(desc->conn_handle);
      return;
    }
    phone_auth = false;
    phone_since = millis();
    phone_conn = desc->conn_handle;
    rx_buffer.clear();
    // Require encryption. For unknown phones this starts pairing with a code.
    NimBLEDevice::startSecurity(desc->conn_handle);
  }

  void onDisconnect(NimBLEServer* server, ble_gap_conn_desc* desc) override {
    if (desc->conn_handle != phone_conn) return;
    bool was_auth = phone_auth;
    phone_auth = false;
    phone_conn = NO_CONNECTION;
    if (was_auth) pushEvent(Event::PHONE_DISCONNECTED);
  }

  void onAuthenticationComplete(ble_gap_conn_desc* desc) override {
    if (desc->conn_handle != phone_conn) return;
    if (desc->sec_state.encrypted && desc->sec_state.authenticated) {
      phone_auth = true;
      pushEvent(Event::PHONE_CONNECTED);
    } else {
      NimBLEDevice::getServer()->disconnect(desc->conn_handle);
    }
  }
};

class RxCallbacks : public NimBLECharacteristicCallbacks {
  void onWrite(NimBLECharacteristic* chr, ble_gap_conn_desc* desc) override {
    if (!phone_auth || desc->conn_handle != phone_conn) return;
    std::string value = chr->getValue();
    for (char c : value) {
      if (c == '\r') continue;
      if (c == '\n') {
        if (!rx_buffer.empty()) {
          char* copy = strdup(rx_buffer.c_str());
          if (copy != nullptr && xQueueSend(q_lines, &copy, 0) != pdTRUE) free(copy);
        }
        rx_buffer.clear();
      } else if (rx_buffer.size() < 400) {
        rx_buffer += c;
      }
    }
  }
};

// ---------------------------------------------------------------------------
// Public functions
// ---------------------------------------------------------------------------
void begin(const std::string& device_name) {
  q_reports = xQueueCreate(32, sizeof(KeyReport));
  q_lines = xQueueCreate(8, sizeof(char*));
  q_debug = xQueueCreate(16, sizeof(char*));
  q_events = xQueueCreate(8, sizeof(uint8_t));
  loadKnown();

  NimBLEDevice::init(device_name);
  NimBLEDevice::setPower(ESP_PWR_LVL_P9);

  // Pairing: with bonding, protection against eavesdroppers (MITM), LE Secure Connections.
  // We have a display but no keyboard on the device -> "display only": the code is shown here
  // and typed in on the other side (keyboard or phone).
  NimBLEDevice::setSecurityAuth(true, true, true);
  NimBLEDevice::setSecurityIOCap(BLE_HS_IO_DISPLAY_ONLY);
  do {
    passkey = 100000 + (esp_random() % 900000);
  } while (passkey == 123456);   // 123456 is reserved by the library as "no code set"
  NimBLEDevice::setSecurityPasskey(passkey);

  // --- Service for the phone ---
  NimBLEServer* server = NimBLEDevice::createServer();
  server->setCallbacks(new ServerCallbacks());
  server->advertiseOnDisconnect(true);
  NimBLEService* service = server->createService(NUS_SERVICE_UUID);
  NimBLECharacteristic* rx_char = service->createCharacteristic(
      NUS_RX_UUID, NIMBLE_PROPERTY::WRITE | NIMBLE_PROPERTY::WRITE_NR |
                       NIMBLE_PROPERTY::WRITE_ENC | NIMBLE_PROPERTY::WRITE_AUTHEN);
  rx_char->setCallbacks(new RxCallbacks());
  tx_char = service->createCharacteristic(NUS_TX_UUID, NIMBLE_PROPERTY::NOTIFY);
  service->start();

  NimBLEAdvertising* adv = NimBLEDevice::getAdvertising();
  adv->addServiceUUID(NUS_SERVICE_UUID);
  adv->setScanResponse(true);    // next to the long service UUID the name only fits into the scan response
  adv->start();

  // --- Scanning for keyboards ---
  NimBLEScan* scan = NimBLEDevice::getScan();
  scan->setAdvertisedDeviceCallbacks(new ScanCallbacks(), true);   // true: report devices again and again
  scan->setActiveScan(true);
  scan->setInterval(160);        // listen for 40 ms every 160 ms (saves power and airtime)
  scan->setWindow(40);

  xTaskCreate(keyboardTask, "bf_kbd", 8192, nullptr, 1, nullptr);
}

void loop(uint32_t now) {
  saveKnownIfDirty();

  // disconnect a phone that does not pair
  if (phone_conn != NO_CONNECTION && !phone_auth && bf::elapsedMs(now, phone_since) > PHONE_AUTH_TIMEOUT_MS) {
    NimBLEDevice::getServer()->disconnect(phone_conn);
    phone_since = now;
  }

  // output to the phone in small chunks (one packet every 12 ms)
  if (!phone_auth) {
    tx_queue.clear();
    return;
  }
  if (tx_queue.empty() || bf::elapsedMs(now, last_tx_ms) < 12 || tx_char == nullptr) return;
  last_tx_ms = now;
  uint16_t mtu = NimBLEDevice::getServer()->getPeerMTU(phone_conn);
  size_t chunk = (mtu > 23) ? (size_t)(mtu - 3) : 20;
  if (chunk > 180) chunk = 180;
  std::string& front = tx_queue.front();
  size_t n = front.size() < chunk ? front.size() : chunk;
  tx_char->notify((const uint8_t*)front.data(), n, true);
  front.erase(0, n);
  if (front.empty()) tx_queue.pop_front();
}

void startKeyboardSearch() {
  search_seen_n = 0;   // the callback only appends; a race here at worst repeats a line
  search_others = 0;
  memset(search_others_bits, 0, sizeof(search_others_bits));
  search_until = millis() + KBD_SEARCH_MS;
  search_active = true;
}

bool pollDebugLine(std::string& line) {
  char* s = nullptr;
  if (q_debug == nullptr || xQueueReceive(q_debug, &s, 0) != pdTRUE) return false;
  line = s;
  free(s);
  return true;
}

bool keyboardConnected() { return kb_connected; }
bool keyboardKnown() { return kb_connected || known_count > 0; }   // a plain read of the counter is enough here

KeyboardState keyboardState(std::string& name) {
  if (kb_connected) return KeyboardState::CONNECTED;
  if (!kb_have_candidate) return KeyboardState::SEARCHING;
  char buf[sizeof(kb_candidate_name)];
  memcpy(buf, kb_candidate_name, sizeof(buf));
  buf[sizeof(buf) - 1] = 0;
  name = buf;
  return KeyboardState::CONNECTING;
}
bool phoneConnected() { return phone_auth; }

bool pairingActive(uint32_t& code, bool& is_keyboard) {
  uint32_t now = millis();
  if (kb_pairing && bf::elapsedMs(now, kb_pair_since) > PAIRING_DISPLAY_DELAY_MS) {
    code = passkey;
    is_keyboard = true;
    return true;
  }
  if (phone_conn != NO_CONNECTION && !phone_auth && bf::elapsedMs(now, phone_since) > PAIRING_DISPLAY_DELAY_MS) {
    code = passkey;
    is_keyboard = false;
    return true;
  }
  return false;
}

Event pollEvent() {
  uint8_t v;
  if (q_events != nullptr && xQueueReceive(q_events, &v, 0) == pdTRUE) return (Event)v;
  return Event::NONE;
}

bool pollKeyReport(uint8_t report[8]) {
  KeyReport r;
  if (q_reports == nullptr || xQueueReceive(q_reports, &r, 0) != pdTRUE) return false;
  memcpy(report, r.data, 8);
  return true;
}

bool pollPhoneLine(std::string& line) {
  char* raw = nullptr;
  if (q_lines == nullptr || xQueueReceive(q_lines, &raw, 0) != pdTRUE || raw == nullptr) return false;
  line.assign(raw);
  free(raw);
  return true;
}

void phoneSend(const std::string& line) {
  if (!phone_auth) return;
  if (tx_queue.size() >= 80) return;   // phone does not take anything -> do not queue forever
  tx_queue.push_back(line + "\n");
}

void forgetKeyboards() {
  kb_forget_request = true;
}

void forgetAll() {
  kb_forget_request = true;
  if (phone_conn != NO_CONNECTION) NimBLEDevice::getServer()->disconnect(phone_conn);
  NimBLEDevice::deleteAllBonds();
}

}  // namespace blelink
