#include "bf_keymap.h"
#include <string.h>

namespace bf {

namespace {

struct KeyDef {
  const char* normal;
  const char* shift;
  const char* altgr;
};

// Keys 0x2D..0x38 (punctuation block on the right) – index = usage - 0x2D
const KeyDef DE_PUNCT[] = {
  /* 0x2D */ {"ß", "?", "\\"},
  /* 0x2E */ {"'", "`", nullptr},      // dead key ´ ` -> plain characters
  /* 0x2F */ {"ü", "Ü", nullptr},
  /* 0x30 */ {"+", "*", "~"},
  /* 0x31 */ {"#", "'", nullptr},
  /* 0x32 */ {"#", "'", nullptr},
  /* 0x33 */ {"ö", "Ö", nullptr},
  /* 0x34 */ {"ä", "Ä", nullptr},
  /* 0x35 */ {"^", "°", nullptr},
  /* 0x36 */ {",", ";", nullptr},
  /* 0x37 */ {".", ":", nullptr},
  /* 0x38 */ {"-", "_", nullptr},
};

const KeyDef US_PUNCT[] = {
  /* 0x2D */ {"-", "_", nullptr},
  /* 0x2E */ {"=", "+", nullptr},
  /* 0x2F */ {"[", "{", nullptr},
  /* 0x30 */ {"]", "}", nullptr},
  /* 0x31 */ {"\\", "|", nullptr},
  /* 0x32 */ {"#", "~", nullptr},
  /* 0x33 */ {";", ":", nullptr},
  /* 0x34 */ {"'", "\"", nullptr},
  /* 0x35 */ {"`", "~", nullptr},
  /* 0x36 */ {",", "<", nullptr},
  /* 0x37 */ {".", ">", nullptr},
  /* 0x38 */ {"/", "?", nullptr},
};

// Swiss German keyboard. Dead keys (^ ` ´ ~) produce the character directly; the umlaut dead key (¨)
// is dropped because ä/ö/ü have their own keys. Capital umlauts: caps lock + umlaut (as on a PC).
const KeyDef CH_PUNCT[] = {
  /* 0x2D */ {"'", "?", "'"},
  /* 0x2E */ {"^", "`", "~"},
  /* 0x2F */ {"ü", "è", "["},
  /* 0x30 */ {nullptr, "!", "]"},
  /* 0x31 */ {"$", "£", "}"},
  /* 0x32 */ {"$", "£", "}"},
  /* 0x33 */ {"ö", "é", nullptr},
  /* 0x34 */ {"ä", "à", "{"},
  /* 0x35 */ {"§", "°", nullptr},
  /* 0x36 */ {",", ";", nullptr},
  /* 0x37 */ {".", ":", nullptr},
  /* 0x38 */ {"-", "_", nullptr},
};

// Digit keys 1..9,0 – index = usage - 0x1E
const KeyDef CH_DIGITS[] = {
  {"1", "+", "|"}, {"2", "\"", "@"}, {"3", "*", "#"}, {"4", "ç", "°"}, {"5", "%", "§"},
  {"6", "&", nullptr}, {"7", "/", "|"}, {"8", "(", nullptr}, {"9", ")", nullptr}, {"0", "=", nullptr},
};

const KeyDef DE_DIGITS[] = {
  {"1", "!", nullptr}, {"2", "\"", "²"}, {"3", "§", "³"}, {"4", "$", nullptr}, {"5", "%", nullptr},
  {"6", "&", nullptr}, {"7", "/", "{"},  {"8", "(", "["}, {"9", ")", "]"},     {"0", "=", "}"},
};

const KeyDef US_DIGITS[] = {
  {"1", "!", nullptr}, {"2", "@", nullptr}, {"3", "#", nullptr}, {"4", "$", nullptr}, {"5", "%", nullptr},
  {"6", "^", nullptr}, {"7", "&", nullptr}, {"8", "*", nullptr}, {"9", "(", nullptr}, {"0", ")", nullptr},
};

KeyEvent text(const char* s) {
  KeyEvent ev;
  if (s == nullptr || *s == 0) return ev;  // Key::NONE
  ev.key = Key::TEXT;
  strncpy(ev.utf8, s, sizeof(ev.utf8) - 1);
  return ev;
}

KeyEvent special(Key k) {
  KeyEvent ev;
  ev.key = k;
  return ev;
}

}  // namespace

KeyEvent translateKey(uint8_t usage, uint8_t mods, bool caps, Layout layout) {
  const bool shift = (mods & (MOD_LSHIFT | MOD_RSHIFT)) != 0;
  const bool ctrl = (mods & (MOD_LCTRL | MOD_RCTRL)) != 0;
  const bool lalt = (mods & MOD_LALT) != 0;
  // AltGr = right Alt key; equivalent on Windows: Ctrl+Alt
  const bool altgr = (mods & MOD_RALT) != 0 || (ctrl && lalt);
  const bool de = (layout == Layout::DE);
  const bool ch = (layout == Layout::CH);
  const bool qwertz = de || ch;

  // --- control keys (layout independent) ---
  switch (usage) {
    case 0x28: case 0x58: return special(Key::ENTER);
    case 0x29: return special(Key::ESCAPE);
    case 0x2A: return special(Key::BACKSPACE);
    case 0x2B: return special(Key::TAB);
    case 0x2C: return text(" ");
    case 0x3A: return special(Key::F1);
    case 0x4C: return special(Key::DEL);
    case 0x4F: return special(Key::RIGHT);
    case 0x50: return special(Key::LEFT);
    case 0x51: return special(Key::DOWN);
    case 0x52: return special(Key::UP);
    default: break;
  }

  // Ctrl/Alt/Windows combinations (except AltGr) produce no text
  if (!altgr && (ctrl || lalt || (mods & (MOD_LGUI | MOD_RGUI)))) return KeyEvent();

  // --- letters ---
  if (usage >= 0x04 && usage <= 0x1D) {
    char c = (char)('a' + (usage - 0x04));
    if (qwertz) {
      if (c == 'y') c = 'z'; else if (c == 'z') c = 'y';
      if (altgr) {
        if (c == 'q' && de) return text("@");
        if (c == 'e') return text("€");
        if (c == 'm' && de) return text("µ");
        return KeyEvent();
      }
    } else if (altgr) {
      return KeyEvent();
    }
    if (shift != caps) c = (char)(c - 32);  // upper case
    char buf[2] = {c, 0};
    return text(buf);
  }

  // --- digit row ---
  if (usage >= 0x1E && usage <= 0x27) {
    const KeyDef& d = (ch ? CH_DIGITS : de ? DE_DIGITS : US_DIGITS)[usage - 0x1E];
    if (altgr) return text(d.altgr);
    return text(shift ? d.shift : d.normal);
  }

  // --- punctuation ---
  if (usage >= 0x2D && usage <= 0x38) {
    const KeyDef& d = (ch ? CH_PUNCT : de ? DE_PUNCT : US_PUNCT)[usage - 0x2D];
    if (altgr) return text(d.altgr);
    const bool umlaut_key = (usage == 0x2F || usage == 0x33 || usage == 0x34);
    if (ch && caps && umlaut_key) {
      // Swiss peculiarity: caps lock + ü = Ü, with Shift as well È
      static const char* const UPPER[] = {"Ü", "Ö", "Ä"};
      static const char* const UPPER_SHIFT[] = {"È", "É", "À"};
      int i = (usage == 0x2F) ? 0 : (usage == 0x33) ? 1 : 2;
      return text(shift ? UPPER_SHIFT[i] : UPPER[i]);
    }
    // on German umlauts caps lock acts like Shift
    bool upper = shift;
    if (de && caps && umlaut_key) upper = !shift;
    return text(upper ? d.shift : d.normal);
  }

  // --- key left of Y (ISO keyboards only): < > | ---
  if (usage == 0x64) {
    if (qwertz) {
      if (altgr) return text(ch ? "\\" : "|");
      return text(shift ? ">" : "<");
    }
    return text(shift ? "|" : "\\");
  }

  // --- numeric keypad ---
  switch (usage) {
    case 0x54: return text("/");
    case 0x55: return text("*");
    case 0x56: return text("-");
    case 0x57: return text("+");
    case 0x59: return text("1");
    case 0x5A: return text("2");
    case 0x5B: return text("3");
    case 0x5C: return text("4");
    case 0x5D: return text("5");
    case 0x5E: return text("6");
    case 0x5F: return text("7");
    case 0x60: return text("8");
    case 0x61: return text("9");
    case 0x62: return text("0");
    case 0x63: return text(de ? "," : ".");   // Switzerland and US: period
    default: break;
  }
  return KeyEvent();
}

void HidKeyboard::onReport(const uint8_t* data, size_t len, uint32_t now_ms, std::vector<KeyEvent>& out) {
  if (data == nullptr || len < 8) return;
  _mods = data[0];
  const uint8_t* keys = &data[2];

  // 0x01 = "too many keys at once" (rollover error) -> ignore report
  if (keys[0] == 0x01) return;

  for (int i = 0; i < 6; i++) {
    uint8_t k = keys[i];
    if (k < 0x04) continue;
    bool was_down = false;
    for (int j = 0; j < 6; j++) {
      if (_prev[j] == k) { was_down = true; break; }
    }
    if (was_down) continue;

    if (k == 0x39) {  // caps lock
      _caps = !_caps;
      continue;
    }
    KeyEvent ev = translateKey(k, _mods, _caps, _layout);
    if (ev.key != Key::NONE) {
      out.push_back(ev);
      _repeat_key = k;
      _repeat_at = now_ms + REPEAT_DELAY_MS;
    }
  }

  // stop repeating as soon as the key is released
  if (_repeat_key != 0) {
    bool still_down = false;
    for (int i = 0; i < 6; i++) {
      if (keys[i] == _repeat_key) { still_down = true; break; }
    }
    if (!still_down) _repeat_key = 0;
  }
  memcpy(_prev, keys, 6);
}

void HidKeyboard::tick(uint32_t now_ms, std::vector<KeyEvent>& out) {
  if (_repeat_key == 0) return;
  if ((int32_t)(now_ms - _repeat_at) < 0) return;
  KeyEvent ev = translateKey(_repeat_key, _mods, _caps, _layout);
  // Enter and Escape are deliberately not repeated (no accidental multiple sends)
  if (ev.key == Key::NONE || ev.key == Key::ENTER || ev.key == Key::ESCAPE) {
    _repeat_key = 0;
    return;
  }
  out.push_back(ev);
  _repeat_at = now_ms + REPEAT_RATE_MS;
}

void HidKeyboard::reset() {
  memset(_prev, 0, sizeof(_prev));
  _mods = 0;
  _repeat_key = 0;
}

}  // namespace bf
