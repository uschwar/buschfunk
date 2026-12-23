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

// Splits a text into pages of at most `rows` lines of `cols` characters. On every page but the
// last, the last line is at most `cols - marker_cols` characters long, so that a "more follows"
// marker fits behind it. An empty text gives no page.
std::vector<std::vector<std::string>> paginate(const std::string& s, size_t cols, size_t rows, size_t marker_cols);

// Age as shown to the user (German): "gerade eben", "vor 5 Min", "vor 2 Std", "vor 3 Tg"
std::string formatAge(uint32_t seconds);

// Case-insensitive comparison (ASCII only).
bool equalsIgnoreCase(const std::string& a, const std::string& b);

std::string trim(const std::string& s);

// Hex helpers (for channel keys)
bool hexToBytes(const std::string& hex, uint8_t* out, size_t out_len);
std::string bytesToHex(const uint8_t* data, size_t len);

// One pixel row of a monochrome display buffer as hex text, leftmost pixel = highest bit of the
// first byte. Buffer layout as U8g2 keeps it for the SSD1306: bands of 8 rows, one byte per
// column, bit 0 = top row of the band; pixel (x, y) is bit y % 8 of byte (y / 8) * width + x.
// `width` must be a multiple of 8.
std::string screenRowHex(const uint8_t* buf, size_t width, size_t y);

}  // namespace bf
