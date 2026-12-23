#include "bf_text.h"
#include <stdio.h>

namespace bf {

// Decodes one UTF-8 character at position i. Returns its length in bytes (0 = invalid).
static size_t decodeAt(const std::string& s, size_t i, uint32_t& cp) {
  const size_t n = s.size();
  uint8_t c = (uint8_t)s[i];
  size_t len;
  uint32_t min;
  if (c < 0x80) { cp = c; return 1; }
  else if ((c & 0xE0) == 0xC0) { len = 2; cp = c & 0x1F; min = 0x80; }
  else if ((c & 0xF0) == 0xE0) { len = 3; cp = c & 0x0F; min = 0x800; }
  else if ((c & 0xF8) == 0xF0) { len = 4; cp = c & 0x07; min = 0x10000; }
  else return 0;
  if (i + len > n) return 0;
  for (size_t k = 1; k < len; k++) {
    uint8_t cc = (uint8_t)s[i + k];
    if ((cc & 0xC0) != 0x80) return 0;
    cp = (cp << 6) | (cc & 0x3F);
  }
  if (cp < min || cp > 0x10FFFF || (cp >= 0xD800 && cp <= 0xDFFF)) return 0;
  return len;
}

static void appendCp(std::string& out, uint32_t cp) {
  if (cp < 0x80) {
    out += (char)cp;
  } else if (cp < 0x800) {
    out += (char)(0xC0 | (cp >> 6));
    out += (char)(0x80 | (cp & 0x3F));
  } else if (cp < 0x10000) {
    out += (char)(0xE0 | (cp >> 12));
    out += (char)(0x80 | ((cp >> 6) & 0x3F));
    out += (char)(0x80 | (cp & 0x3F));
  } else {
    out += (char)(0xF0 | (cp >> 18));
    out += (char)(0x80 | ((cp >> 12) & 0x3F));
    out += (char)(0x80 | ((cp >> 6) & 0x3F));
    out += (char)(0x80 | (cp & 0x3F));
  }
}

size_t utf8Length(const std::string& s) {
  size_t count = 0;
  for (size_t i = 0; i < s.size(); i++) {
    if (((uint8_t)s[i] & 0xC0) != 0x80) count++;
  }
  return count;
}

void utf8PopBack(std::string& s) {
  while (!s.empty()) {
    uint8_t c = (uint8_t)s.back();
    s.pop_back();
    if ((c & 0xC0) != 0x80) break;  // reached the lead byte
  }
}

std::string utf8Truncate(const std::string& s, size_t max_bytes) {
  if (s.size() <= max_bytes) return s;
  size_t end = max_bytes;
  while (end > 0 && ((uint8_t)s[end] & 0xC0) == 0x80) end--;  // do not cut in the middle of a character
  return s.substr(0, end);
}

std::string sanitize(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  size_t i = 0;
  while (i < s.size()) {
    uint32_t cp;
    size_t len = decodeAt(s, i, cp);
    if (len == 0) { i++; continue; }  // skip invalid byte
    i += len;
    if (cp == '\n' || cp == '\r' || cp == '\t') cp = ' ';
    if (cp < 0x20 || cp == 0x7F || (cp >= 0x80 && cp < 0xA0)) continue;
    appendCp(out, cp);
  }
  return out;
}

std::string toDisplay(const std::string& s) {
  std::string out;
  out.reserve(s.size());
  size_t i = 0;
  bool last_unknown = false;
  while (i < s.size()) {
    uint32_t cp;
    size_t len = decodeAt(s, i, cp);
    if (len == 0) { i++; continue; }
    i += len;
    bool unknown = false;
    if (cp < 0x20 || cp == 0x7F) {
      out += ' ';
    } else if (cp <= 0xFF) {
      if (cp >= 0x80 && cp < 0xA0) out += ' ';
      else appendCp(out, cp);
    } else {
      switch (cp) {
        case 0x20AC: out += "EUR"; break;                       // €
        case 0x201E: case 0x201C: case 0x201D: out += '"'; break;  // „ “ ”
        case 0x2018: case 0x2019: case 0x201A: out += '\''; break; // ‘ ’ ‚
        case 0x2013: case 0x2014: out += '-'; break;             // – —
        case 0x2026: out += "..."; break;                        // …
        case 0x1E9E: appendCp(out, 0xDF); break;                 // ẞ -> ß
        case 0x200B: case 0x200C: case 0x200D: case 0xFE0F: break;  // invisible characters
        default: unknown = true; break;
      }
    }
    if (unknown && !last_unknown) out += '?';  // several emoji in a row -> a single "?"
    last_unknown = unknown;
  }
  return out;
}

std::vector<std::string> wrap(const std::string& s, size_t cols) {
  std::vector<std::string> lines;
  if (cols == 0) return lines;
  std::string line;       // current line
  size_t line_cols = 0;
  std::string word;       // current word
  size_t word_cols = 0;

  auto flushWord = [&]() {
    if (word.empty()) return;
    if (line_cols > 0 && line_cols + 1 + word_cols <= cols) {
      line += ' '; line += word; line_cols += 1 + word_cols;
    } else if (line_cols == 0 && word_cols <= cols) {
      line = word; line_cols = word_cols;
    } else {
      if (line_cols > 0) { lines.push_back(line); line.clear(); line_cols = 0; }
      // word may not fit on one line -> hard break
      size_t i = 0;
      while (i < word.size()) {
        uint32_t cp;
        size_t len = decodeAt(word, i, cp);
        if (len == 0) len = 1;
        if (line_cols == cols) { lines.push_back(line); line.clear(); line_cols = 0; }
        line.append(word, i, len);
        line_cols++;
        i += len;
      }
    }
    word.clear(); word_cols = 0;
  };

  size_t i = 0;
  while (i < s.size()) {
    uint32_t cp;
    size_t len = decodeAt(s, i, cp);
    if (len == 0) { i++; continue; }
    if (cp == ' ') {
      flushWord();
    } else {
      word.append(s, i, len);
      word_cols++;
    }
    i += len;
  }
  flushWord();
  if (!line.empty()) lines.push_back(line);
  return lines;
}

std::string formatAge(uint32_t seconds) {
  char buf[24];
  if (seconds < 60) return "gerade eben";
  if (seconds < 3600) { snprintf(buf, sizeof(buf), "vor %u Min", (unsigned)(seconds / 60)); return buf; }
  if (seconds < 86400) { snprintf(buf, sizeof(buf), "vor %u Std", (unsigned)(seconds / 3600)); return buf; }
  snprintf(buf, sizeof(buf), "vor %u Tg", (unsigned)(seconds / 86400));
  return buf;
}

std::vector<std::vector<std::string>> paginate(const std::string& s, size_t cols, size_t rows, size_t marker_cols) {
  std::vector<std::vector<std::string>> pages;
  if (cols == 0 || rows == 0) return pages;
  if (marker_cols >= cols) marker_cols = 0;

  // Single spaces only and none at the ends: then the first line wrap() returns is literally
  // the beginning of the text and can be cut off it.
  std::string rest;
  for (char c : s) {
    if (c != ' ') rest += c;
    else if (!rest.empty() && rest.back() != ' ') rest += c;
  }
  while (!rest.empty() && rest.back() == ' ') rest.pop_back();

  auto take = [&rest](const std::string& line) {
    rest.erase(0, line.size());
    if (!rest.empty() && rest[0] == ' ') rest.erase(0, 1);
  };
  while (!rest.empty()) {
    std::vector<std::string> page;
    while (page.size() < rows && !rest.empty()) {
      std::vector<std::string> lines = wrap(rest, cols);
      // last line of the page and more follows: narrower, to make room for the marker
      if (page.size() + 1 == rows && lines.size() > 1) lines = wrap(rest, cols - marker_cols);
      if (lines.empty() || lines[0].empty()) return pages;   // cannot happen; never loop forever
      page.push_back(lines[0]);
      take(lines[0]);
    }
    pages.push_back(page);
  }
  return pages;
}

std::string screenRowHex(const uint8_t* buf, size_t width, size_t y) {
  static const char* digits = "0123456789abcdef";
  const uint8_t* band = buf + (y / 8) * width;
  const uint8_t mask = (uint8_t)(1u << (y % 8));
  std::string out;
  out.reserve(width / 4);
  for (size_t x = 0; x + 3 < width; x += 4) {
    int v = 0;
    for (size_t k = 0; k < 4; k++) v = (v << 1) | ((band[x + k] & mask) ? 1 : 0);
    out += digits[v];
  }
  return out;
}

bool equalsIgnoreCase(const std::string& a, const std::string& b) {
  if (a.size() != b.size()) return false;
  for (size_t i = 0; i < a.size(); i++) {
    char x = a[i], y = b[i];
    if (x >= 'A' && x <= 'Z') x += 32;
    if (y >= 'A' && y <= 'Z') y += 32;
    if (x != y) return false;
  }
  return true;
}

std::string trim(const std::string& s) {
  size_t a = 0, b = s.size();
  while (a < b && (s[a] == ' ' || s[a] == '\t' || s[a] == '\r' || s[a] == '\n')) a++;
  while (b > a && (s[b - 1] == ' ' || s[b - 1] == '\t' || s[b - 1] == '\r' || s[b - 1] == '\n')) b--;
  return s.substr(a, b - a);
}

static int hexVal(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return -1;
}

bool hexToBytes(const std::string& hex, uint8_t* out, size_t out_len) {
  if (hex.size() != out_len * 2) return false;
  for (size_t i = 0; i < out_len; i++) {
    int hi = hexVal(hex[2 * i]), lo = hexVal(hex[2 * i + 1]);
    if (hi < 0 || lo < 0) return false;
    out[i] = (uint8_t)((hi << 4) | lo);
  }
  return true;
}

std::string bytesToHex(const uint8_t* data, size_t len) {
  static const char* digits = "0123456789abcdef";
  std::string out;
  out.reserve(len * 2);
  for (size_t i = 0; i < len; i++) {
    out += digits[data[i] >> 4];
    out += digits[data[i] & 0x0F];
  }
  return out;
}

}  // namespace bf
