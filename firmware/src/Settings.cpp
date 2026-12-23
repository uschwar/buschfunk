#include "Settings.h"
#include <Preferences.h>
#include <Utils.h>          // MeshCore: mesh::Utils::sha256
#include <bf_text.h>
#include <bf_proto.h>
#include <bf_freq.h>
#include <esp_random.h>

#if __has_include("household.h")
  #include "household.h"
#elif __has_include("haushalt.h")
  #include "haushalt.h"         // former file name, still accepted
#endif

// --- Former (German) setting names, still accepted so existing config files keep working ---
#if !defined(BF_CHANNEL_PASSWORD) && defined(BF_KANAL_PASSWORT)
  #define BF_CHANNEL_PASSWORD BF_KANAL_PASSWORT
#endif
#if !defined(BF_PARTNERS) && defined(BF_PARTNER)
  #define BF_PARTNERS BF_PARTNER
#endif
#if !defined(BF_KEYBOARD_LAYOUT) && defined(BF_TASTATUR)
  #define BF_KEYBOARD_LAYOUT BF_TASTATUR
#endif
#if !defined(BF_QUICK_1) && defined(BF_SCHNELL_1)
  #define BF_QUICK_1 BF_SCHNELL_1
#endif
#if !defined(BF_QUICK_2) && defined(BF_SCHNELL_2)
  #define BF_QUICK_2 BF_SCHNELL_2
#endif
#if !defined(BF_QUICK_3) && defined(BF_SCHNELL_3)
  #define BF_QUICK_3 BF_SCHNELL_3
#endif
#if !defined(BF_QUICK_4) && defined(BF_SCHNELL_4)
  #define BF_QUICK_4 BF_SCHNELL_4
#endif

// --- Defaults, in case household.h is missing or something is not defined ---
#ifndef BF_DEVICE
  #define BF_DEVICE 0
#endif
#ifndef BF_PARTNERS
  #define BF_PARTNERS 2
#endif
#ifndef BF_REGION
  #define BF_REGION "ch"
#endif
#ifndef BF_KEYBOARD_LAYOUT
  #define BF_KEYBOARD_LAYOUT "ch"   // "ch", "de" or "us"
#endif
#ifndef BF_QUICK_1
  #define BF_QUICK_1 "Alles in Ordnung bei uns"
#endif
#ifndef BF_QUICK_2
  #define BF_QUICK_2 "Bitte meldet euch!"
#endif
#ifndef BF_QUICK_3
  #define BF_QUICK_3 "Wir brauchen Hilfe!"
#endif
#ifndef BF_QUICK_4
  #define BF_QUICK_4 "Wir kommen vorbei"
#endif
#ifndef LORA_CR
  #define LORA_CR 8
#endif

// Frequency correction of this board's crystal in kHz (household.h), chosen per device like the
// names; BF_FREQ_CORRECTION_KHZ applies to every device without its own value.
#if BF_DEVICE == 1 && defined(BF_FREQ_CORRECTION_KHZ_1)
  #define BF_FREQ_CORRECTION_DEFAULT_KHZ (BF_FREQ_CORRECTION_KHZ_1)
#elif BF_DEVICE == 2 && defined(BF_FREQ_CORRECTION_KHZ_2)
  #define BF_FREQ_CORRECTION_DEFAULT_KHZ (BF_FREQ_CORRECTION_KHZ_2)
#elif BF_DEVICE == 3 && defined(BF_FREQ_CORRECTION_KHZ_3)
  #define BF_FREQ_CORRECTION_DEFAULT_KHZ (BF_FREQ_CORRECTION_KHZ_3)
#elif defined(BF_FREQ_CORRECTION_KHZ)
  #define BF_FREQ_CORRECTION_DEFAULT_KHZ (BF_FREQ_CORRECTION_KHZ)
#else
  #define BF_FREQ_CORRECTION_DEFAULT_KHZ 0
#endif
static_assert(BF_FREQ_CORRECTION_DEFAULT_KHZ >= -30 && BF_FREQ_CORRECTION_DEFAULT_KHZ <= 30,
              "BF_FREQ_CORRECTION_KHZ_*: correction must be between -30 and +30 kHz");

Settings settings;

static Preferences prefs;
static const char* NVS_NAMESPACE = "buschfunk";

static void openPrefs() {
  static bool opened = false;
  if (!opened) {
    prefs.begin(NVS_NAMESPACE, false);
    opened = true;
  }
}

static std::string getStr(const char* key, const std::string& fallback) {
  if (!prefs.isKey(key)) return fallback;
  return std::string(prefs.getString(key, fallback.c_str()).c_str());
}

static std::string defaultName() {
#if BF_DEVICE == 1 && defined(BF_NAME_1)
  return BF_NAME_1;
#elif BF_DEVICE == 2 && defined(BF_NAME_2)
  return BF_NAME_2;
#elif BF_DEVICE == 3 && defined(BF_NAME_3)
  return BF_NAME_3;
#else
  // unique name from the chip's serial number, e.g. "Haus-3FA2"
  uint64_t mac = ESP.getEfuseMac();
  char buf[16];
  snprintf(buf, sizeof(buf), "Haus-%04X", (unsigned)((mac >> 32) & 0xFFFF));
  return buf;
#endif
}

// The template password from household.example.h (or the former German template) was not replaced
[[maybe_unused]] static bool isPlaceholder(const std::string& pw) {
  return pw.find("REPLACE-WITH") != std::string::npos || pw.find("HIER-EINEN") != std::string::npos;
}

static bool validName(const std::string& v) {
  if (v.empty() || v.size() > bf::MAX_NAME_BYTES) return false;
  if (v.find(':') != std::string::npos) return false;   // ':' separates name and text
  return true;
}

// password/hex/#hashtag -> 16-byte key
static bool deriveKey(const std::string& text_in, uint8_t key[16]) {
  std::string text = bf::trim(text_in);
  if (text.size() == 32 && bf::hexToBytes(text, key, 16)) return true;   // ready-made key
  if (text.size() < 8 && !(text.size() >= 2 && text[0] == '#')) return false;
  // As with MeshCore "hashtag" channels: the first 16 bytes of SHA-256(text)
  mesh::Utils::sha256(key, 16, (const uint8_t*)text.data(), (int)text.size());
  return true;
}

int8_t Settings::maxTxPower() {
#ifdef LORA_TX_POWER
  return LORA_TX_POWER;   // board dependent (Heltec V4 has an additional amplifier!)
#else
  return 22;
#endif
}

void Settings::load() {
  openPrefs();

  name = getStr("name", defaultName());
  if (!validName(name)) name = defaultName();

  has_channel = false;
  if (prefs.isKey("key") && prefs.getBytesLength("key") == 16) {
    prefs.getBytes("key", channel_key, 16);
    has_channel = true;
  }
#ifdef BF_CHANNEL_PASSWORD
  else if (!isPlaceholder(BF_CHANNEL_PASSWORD)) {
    has_channel = deriveKey(BF_CHANNEL_PASSWORD, channel_key);
  }
#endif

  scope = getStr("scope", BF_REGION);
  freq = prefs.isKey("freq") ? prefs.getFloat("freq") : (float)LORA_FREQ;
  freq_corr_hz = prefs.isKey("fcorr") ? prefs.getInt("fcorr") : defaultFreqCorrectionHz();
  if (!bf::tunedInBand(freq, freq_corr_hz)) freq_corr_hz = 0;   // never leave the band
  bw = prefs.isKey("bw") ? prefs.getFloat("bw") : (float)LORA_BW;
  sf = prefs.isKey("sf") ? prefs.getUChar("sf") : (uint8_t)LORA_SF;
  cr = prefs.isKey("cr") ? prefs.getUChar("cr") : (uint8_t)LORA_CR;
  tx_power = prefs.isKey("pwr") ? prefs.getChar("pwr") : maxTxPower();
  if (tx_power > maxTxPower()) tx_power = maxTxPower();
  partners = prefs.isKey("partners") ? prefs.getUChar("partners") : (uint8_t)BF_PARTNERS;
  if (prefs.isKey("layout")) {
    uint8_t v = prefs.getUChar("layout");
    layout = (v == 1) ? bf::Layout::US : (v == 2) ? bf::Layout::CH : bf::Layout::DE;
  } else {
    const std::string preset = BF_KEYBOARD_LAYOUT;
    layout = (preset == "us") ? bf::Layout::US : (preset == "de") ? bf::Layout::DE : bf::Layout::CH;
  }
  sound = prefs.isKey("sound") ? prefs.getUChar("sound") : 2;
  relay = prefs.isKey("relay") ? prefs.getBool("relay") : true;
  rotate = prefs.isKey("rotate") ? prefs.getBool("rotate") : false;
  path_hash_size = prefs.isKey("phs") ? prefs.getUChar("phs") : BF_DEFAULT_PATH_HASH_SIZE;
  if (path_hash_size < 1 || path_hash_size > 3) path_hash_size = BF_DEFAULT_PATH_HASH_SIZE;

  const char* quick_defaults[BF_NUM_QUICK] = {BF_QUICK_1, BF_QUICK_2, BF_QUICK_3, BF_QUICK_4};
  for (int i = 0; i < BF_NUM_QUICK; i++) {
    char key[4] = {'q', (char)('0' + i), 0, 0};
    quick[i] = getStr(key, quick_defaults[i]);
  }
}

void Settings::factoryReset() {
  openPrefs();
  // Keep the highest used message timestamp: otherwise the same quick message sent after the
  // reset could be dropped by the other houses as a duplicate of an old one (see main.cpp).
  uint32_t lastts = 0;
  bool had_lastts = loadBlob("lastts", (uint8_t*)&lastts, sizeof(lastts)) == sizeof(lastts);
  prefs.clear();
  if (had_lastts) saveBlob("lastts", (const uint8_t*)&lastts, sizeof(lastts));
  load();
}

bool Settings::setName(const std::string& v_in) {
  std::string v = bf::trim(bf::sanitize(v_in));
  if (!validName(v)) return false;
  name = v;
  prefs.putString("name", v.c_str());
  return true;
}

bool Settings::setChannelFromText(const std::string& v) {
  uint8_t key[16];
  if (!deriveKey(v, key)) return false;
  memcpy(channel_key, key, 16);
  has_channel = true;
  prefs.putBytes("key", channel_key, 16);
  return true;
}

void Settings::setChannelRandom() {
  esp_fill_random(channel_key, 16);   // hardware random number generator
  has_channel = true;
  prefs.putBytes("key", channel_key, 16);
}

const char* Settings::defaultScope() {
  return (BF_REGION[0] != 0) ? BF_REGION : "ch";
}

bool Settings::setScope(const std::string& v_in) {
  std::string v = bf::trim(v_in);
  while (!v.empty() && v[0] == '#') v.erase(0, 1);
  if (v.size() > 30) return false;
  for (char c : v) {
    bool ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '_' || c == '.';
    if (!ok) return false;
  }
  scope = v;
  prefs.putString("scope", v.c_str());
  return true;
}

bool Settings::setRadio(float f, float b, uint8_t s, uint8_t c) {
  // Only allow the European 868 MHz band (protection against typos)
  // (also with this board's frequency correction added)
  if (!bf::tunedInBand(f, freq_corr_hz)) return false;
  if (b < 7.0f || b > 500.0f) return false;
  if (s < 5 || s > 12) return false;
  if (c < 5 || c > 8) return false;
  freq = f; bw = b; sf = s; cr = c;
  prefs.putFloat("freq", f);
  prefs.putFloat("bw", b);
  prefs.putUChar("sf", s);
  prefs.putUChar("cr", c);
  return true;
}

void Settings::resetRadio() {
  // The frequency correction stays: it belongs to the board, not to the network profile.
  prefs.remove("freq"); prefs.remove("bw"); prefs.remove("sf"); prefs.remove("cr");
  freq = (float)LORA_FREQ; bw = (float)LORA_BW; sf = (uint8_t)LORA_SF; cr = (uint8_t)LORA_CR;
}

int32_t Settings::defaultFreqCorrectionHz() {
  return bf::khzToHz(BF_FREQ_CORRECTION_DEFAULT_KHZ);
}

bool Settings::setFreqCorrection(int32_t hz) {
  if (!bf::tunedInBand(freq, hz)) return false;
  freq_corr_hz = hz;
  prefs.putInt("fcorr", hz);
  return true;
}

void Settings::resetFreqCorrection() {
  prefs.remove("fcorr");
  freq_corr_hz = defaultFreqCorrectionHz();
  if (!bf::tunedInBand(freq, freq_corr_hz)) freq_corr_hz = 0;
}

bool Settings::freqCorrectionStored() const {
  return prefs.isKey("fcorr");
}

float Settings::tunedFreq() const {
  return (float)bf::tunedFreqMHz(freq, freq_corr_hz);
}

bool Settings::setTxPower(int dbm) {
  if (dbm < -9 || dbm > maxTxPower()) return false;
  tx_power = (int8_t)dbm;
  prefs.putChar("pwr", tx_power);
  return true;
}

bool Settings::setPartners(int n) {
  if (n < 0 || n > 8) return false;
  partners = (uint8_t)n;
  prefs.putUChar("partners", partners);
  return true;
}

void Settings::setLayout(bf::Layout l) {
  layout = l;
  prefs.putUChar("layout", (uint8_t)l);   // 0 = de, 1 = us, 2 = ch
}

bool Settings::setSound(int mode) {
  if (mode < 0 || mode > 2) return false;
  sound = (uint8_t)mode;
  prefs.putUChar("sound", sound);
  return true;
}

void Settings::setRelay(bool on) {
  relay = on;
  prefs.putBool("relay", on);
}

void Settings::setRotate(bool on) {
  rotate = on;
  prefs.putBool("rotate", on);
}

bool Settings::setPathHashSize(int n) {
  if (n < 1 || n > 3) return false;
  path_hash_size = (uint8_t)n;
  prefs.putUChar("phs", path_hash_size);
  return true;
}

bool Settings::setQuick(int index, const std::string& text_in) {
  std::string text = bf::trim(bf::sanitize(text_in));
  if (index < 0 || index >= BF_NUM_QUICK || text.empty() || text.size() > bf::MAX_TEXT_BYTES) return false;
  quick[index] = text;
  char key[4] = {'q', (char)('0' + index), 0, 0};
  prefs.putString(key, text.c_str());
  return true;
}

std::string Settings::channelCheckCode() const {
  if (!has_channel) return "----";
  uint8_t h[2];
  mesh::Utils::sha256(h, 2, channel_key, 16);
  std::string code = bf::bytesToHex(h, 2);
  for (auto& c : code) if (c >= 'a' && c <= 'f') c = (char)(c - 32);
  return code;
}

std::string Settings::channelKeyHex() const {
  return has_channel ? bf::bytesToHex(channel_key, 16) : std::string();
}

size_t Settings::loadBlob(const char* key, uint8_t* buf, size_t max_len) {
  openPrefs();
  if (!prefs.isKey(key)) return 0;
  size_t len = prefs.getBytesLength(key);
  if (len == 0 || len > max_len) return 0;
  return prefs.getBytes(key, buf, len);
}

void Settings::saveBlob(const char* key, const uint8_t* buf, size_t len) {
  openPrefs();
  prefs.putBytes(key, buf, len);
}
