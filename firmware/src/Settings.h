// Buschfunk – settings (stored permanently in flash)
//
// Precedence: whatever was set at runtime via /command wins. Everything else comes from
// household.h (compiled in when flashing) or from the defaults.
#pragma once
#include <Arduino.h>
#include <string>
#include <bf_keymap.h>

#define BF_VERSION "1.8.0"
#define BF_NUM_QUICK 4
// Path hash size in bytes; the Swiss community asks for multi-byte, so 2
#define BF_DEFAULT_PATH_HASH_SIZE 2

struct Settings {
  std::string name;              // device name = sender
  bool has_channel = false;      // channel key present?
  uint8_t channel_key[16] = {0};
  std::string scope;             // MeshCore region without '#', empty = none
  float freq = 0;                // MHz, nominal network frequency (/funk)
  int32_t freq_corr_hz = 0;      // correction of THIS board's crystal, added to freq (/korrektur)
  float bw = 0;                  // kHz
  uint8_t sf = 0;
  uint8_t cr = 0;
  int8_t tx_power = 0;           // dBm (chip output)
  uint8_t partners = 2;          // expected delivery receipts
  bf::Layout layout = bf::Layout::CH;
  uint8_t sound = 2;             // 0 = off, 1 = on arrival only, 2 = arrival + reminder
  bool relay = true;             // forward packets of our own channel
  bool rotate = false;           // rotate the display by 180°
  uint8_t path_hash_size = BF_DEFAULT_PATH_HASH_SIZE;  // MeshCore path hash size (1..3 bytes)
  std::string quick[BF_NUM_QUICK];

  void load();
  void factoryReset();

  // Setters save immediately. Returns false = invalid value.
  bool setName(const std::string& v);
  bool setChannelFromText(const std::string& v);   // password, 32 hex characters or "#name"
  void setChannelRandom();
  bool setScope(const std::string& v);
  static const char* defaultScope();               // region from household.h (default "ch")
  bool setRadio(float freq, float bw, uint8_t sf, uint8_t cr);   // also checks freq + correction
  void resetRadio();                               // keeps the frequency correction
  // Frequency correction in Hz (+/-30 kHz; nominal + correction must stay in 863-870 MHz)
  bool setFreqCorrection(int32_t hz);
  void resetFreqCorrection();                      // back to the value from household.h (or 0)
  bool freqCorrectionStored() const;               // true = set with /korrektur (NVS)
  static int32_t defaultFreqCorrectionHz();        // from household.h, per device
  float tunedFreq() const;                         // MHz the radio is programmed to
  bool setTxPower(int dbm);
  bool setPartners(int n);
  void setLayout(bf::Layout l);
  bool setSound(int mode);
  void setRelay(bool on);
  void setRotate(bool on);
  bool setPathHashSize(int n);
  bool setQuick(int index, const std::string& text);

  // Short check code of the channel key – must be identical on all devices.
  std::string channelCheckCode() const;
  std::string channelKeyHex() const;

  static int8_t maxTxPower();

  // Small binary blobs (inbox, identity, keyboard list)
  static size_t loadBlob(const char* key, uint8_t* buf, size_t max_len);
  static void saveBlob(const char* key, const uint8_t* buf, size_t len);
};

extern Settings settings;
