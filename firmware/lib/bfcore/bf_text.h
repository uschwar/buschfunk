// Buschfunk – text helpers (platform independent, testable on the PC)
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>
#include <vector>

namespace bf {

// Number of Unicode characters (not bytes) in a UTF-8 string.
size_t utf8Length(const std::string& s);

// Removes the last (complete) UTF-8 character. Used for backspace.
void utf8PopBack(std::string& s);

// Truncates to at most max_bytes bytes without cutting a character in half.
std::string utf8Truncate(const std::string& s, size_t max_bytes);

// Removes control characters and invalid UTF-8 sequences; line breaks -> spaces.
std::string sanitize(const std::string& s);

// Converts to a form the OLED font (Latin-1) can display.
// Characters outside Latin-1 are replaced (e.g. "€" -> "EUR", emoji -> "?").
std::string toDisplay(const std::string& s);

// Word wrap for a fixed-width font with `cols` characters per line.
std::vector<std::string> wrap(const std::string& s, size_t cols);

// Age as shown to the user (German): "gerade eben", "vor 5 Min", "vor 2 Std", "vor 3 Tg"
std::string formatAge(uint32_t seconds);

// Case-insensitive comparison (ASCII only).
bool equalsIgnoreCase(const std::string& a, const std::string& b);

std::string trim(const std::string& s);

// Hex helpers (for channel keys)
bool hexToBytes(const std::string& hex, uint8_t* out, size_t out_len);
std::string bytesToHex(const uint8_t* data, size_t len);

}  // namespace bf
