#include "bf_proto.h"
#include "bf_text.h"
#include <string.h>

namespace bf {

static void putU32(uint8_t* p, uint32_t v) {
  p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}

static uint32_t getU32(const uint8_t* p) {
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

size_t encodeText(uint8_t* out, size_t max_len, const TextMsg& msg) {
  if (msg.sender.empty() || msg.sender.size() > MAX_NAME_BYTES) return 0;
  if (msg.text.empty() || msg.text.size() > MAX_TEXT_BYTES) return 0;
  size_t total = 5 + msg.sender.size() + 2 + msg.text.size();
  if (total > max_len) return 0;
  putU32(out, msg.timestamp);
  out[4] = msg.attempt & 0x03;   // upper 6 bits = text type 0 (plain text), lower 2 = attempt
  size_t pos = 5;
  memcpy(&out[pos], msg.sender.data(), msg.sender.size()); pos += msg.sender.size();
  out[pos++] = ':';
  out[pos++] = ' ';
  memcpy(&out[pos], msg.text.data(), msg.text.size()); pos += msg.text.size();
  return pos;
}

bool decodeText(const uint8_t* data, size_t len, TextMsg& out) {
  if (data == nullptr || len < 6) return false;
  if ((data[4] >> 2) != 0) return false;   // unknown text type
  out.timestamp = getU32(data);
  out.attempt = data[4] & 0x03;

  // The plaintext is zero-padded to the AES block size -> cut at the first zero byte
  size_t text_len = 0;
  while (5 + text_len < len && data[5 + text_len] != 0) text_len++;
  std::string body((const char*)&data[5], text_len);

  size_t sep = body.find(": ");
  if (sep != std::string::npos && sep > 0 && sep <= 32) {
    out.sender = sanitize(body.substr(0, sep));
    out.text = sanitize(body.substr(sep + 2));
  } else {
    out.sender = "?";
    out.text = sanitize(body);
  }
  if (out.sender.empty()) out.sender = "?";
  out.sender = utf8Truncate(out.sender, MAX_NAME_BYTES);
  return !out.text.empty();
}

uint32_t messageId(uint32_t timestamp, const std::string& sender, const std::string& text) {
  // FNV-1a (32 bit). Not a security function – authenticity comes from the channel encryption.
  uint32_t h = 2166136261u;
  auto mix = [&h](uint8_t b) { h ^= b; h *= 16777619u; };
  for (int i = 0; i < 4; i++) mix((uint8_t)(timestamp >> (8 * i)));
  for (char c : sender) mix((uint8_t)c);
  mix(0);
  for (char c : text) mix((uint8_t)c);
  if (h == 0) h = 1;   // 0 is reserved for "no ID"
  return h;
}

size_t encodeCtrl(uint8_t* out, size_t max_len, const CtrlMsg& msg) {
  if (msg.sender.empty() || msg.sender.size() > MAX_NAME_BYTES) return 0;
  size_t blob_len = 1 + 4 + msg.sender.size();
  if (3 + blob_len + 2 > max_len) return 0;
  out[0] = (uint8_t)(CTRL_DATA_TYPE & 0xFF);
  out[1] = (uint8_t)(CTRL_DATA_TYPE >> 8);
  out[2] = (uint8_t)blob_len;
  out[3] = (uint8_t)msg.type;
  putU32(&out[4], msg.ref);
  memcpy(&out[8], msg.sender.data(), msg.sender.size());
  out[3 + blob_len] = (uint8_t)msg.nonce;
  out[3 + blob_len + 1] = (uint8_t)(msg.nonce >> 8);
  return 3 + blob_len + 2;
}

bool decodeCtrl(const uint8_t* data, size_t len, CtrlMsg& out) {
  if (data == nullptr || len < 3) return false;
  uint16_t type = (uint16_t)data[0] | ((uint16_t)data[1] << 8);
  if (type != CTRL_DATA_TYPE) return false;
  size_t blob_len = data[2];
  if (blob_len < 6 || 3 + blob_len > len) return false;
  uint8_t kind = data[3];
  if (kind < (uint8_t)Ctrl::DELIVERED || kind > (uint8_t)Ctrl::PONG_DIRECT) return false;
  out.type = (Ctrl)kind;
  out.ref = getU32(&data[4]);
  out.sender = sanitize(std::string((const char*)&data[8], blob_len - 5));
  out.sender = utf8Truncate(out.sender, MAX_NAME_BYTES);
  return !out.sender.empty();
}

}  // namespace bf
