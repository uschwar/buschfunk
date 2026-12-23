// Buschfunk – message format (platform independent, testable on the PC)
//
// Text messages use exactly the MeshCore format for group channels
// (PAYLOAD_TYPE_GRP_TXT): [timestamp:4][flags:1]["Name: Text"]. This lets the regular
// MeshCore app read and write along as well, provided it knows the channel key.
//
// Receipts ("delivered", "read") and the range test use PAYLOAD_TYPE_GRP_DATA with a
// data type from the MeshCore test range (FF00–FFFF). Other MeshCore programs ignore
// these packets.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>

namespace bf {

const size_t MAX_NAME_BYTES = 16;    // device name, e.g. "Elternhaus"
const size_t MAX_TEXT_BYTES = 140;   // message text (UTF-8 bytes)
const size_t MAX_PLAIN_BYTES = 5 + MAX_NAME_BYTES + 2 + MAX_TEXT_BYTES;  // = 163

const uint16_t CTRL_DATA_TYPE = 0xFFB5;   // "BuschFunk" control packets (MeshCore dev/test range)
const size_t MAX_CTRL_BYTES = 3 + 5 + MAX_NAME_BYTES + 2;   // plaintext of a control packet

enum class Ctrl : uint8_t {
  DELIVERED = 1,   // message has arrived at the device
  READ = 2,        // message was acknowledged with the button
  PING = 3,        // range test: "who can hear me?"
  PONG = 4,        // answer to PING
  PROBE = 5,       // echo test: not answered and not forwarded by other Buschfunk devices
  PING_DIRECT = 6, // continuous range test: like PING, but sent zero-hop (nobody forwards it)
  PONG_DIRECT = 7, // answer to PING_DIRECT, also zero-hop
};

// Sent "zero hop": only devices in direct range hear it; no repeater and no Buschfunk relay
// forwards it. Older firmware does not know these kinds and ignores them (never floods a reply).
inline bool isZeroHop(Ctrl t) { return t == Ctrl::PING_DIRECT || t == Ctrl::PONG_DIRECT; }

struct TextMsg {
  uint32_t timestamp = 0;
  uint8_t attempt = 0;      // 0 = first transmission, 1..3 = retry
  std::string sender;
  std::string text;
};

struct CtrlMsg {
  Ctrl type = Ctrl::DELIVERED;
  uint32_t ref = 0;         // message ID, or random number for PING
  std::string sender;
  // Random, only there to make every transmission unique: MeshCore encrypts deterministically
  // and repeaters drop a packet whose hash they have seen. Without it, a receipt sent again
  // (because the sender retried) would be identical to the first and never pass a repeater.
  uint16_t nonce = 0;
};

// Writes the plaintext of a GRP_TXT packet. Returns its length (0 = error).
size_t encodeText(uint8_t* out, size_t max_len, const TextMsg& msg);

// Reads the (decrypted) plaintext of a GRP_TXT packet. `len` may include zero padding bytes.
bool decodeText(const uint8_t* data, size_t len, TextMsg& out);

// Unique ID of a message – identical at sender and receiver,
// independent of the retry number.
uint32_t messageId(uint32_t timestamp, const std::string& sender, const std::string& text);

// Plaintext of a GRP_DATA packet: [data type:2][length:1][kind:1][ref:4][name][nonce:2]
// `length` covers kind, ref and name only. The nonce lies behind that block, where every decoder
// (also older Buschfunk firmware) ignores it like the AES padding.
size_t encodeCtrl(uint8_t* out, size_t max_len, const CtrlMsg& msg);
bool decodeCtrl(const uint8_t* data, size_t len, CtrlMsg& out);

}  // namespace bf
