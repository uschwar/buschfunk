#include "Ui.h"
#include <U8g2lib.h>
#include <bf_text.h>
#include <bf_time.h>
#include <bf_diag.h>
#include "App.h"
#include "Settings.h"
#include "Buzzer.h"
#include "BleLink.h"
#include "Recording.h"

#ifndef PIN_OLED_RESET
  #define PIN_OLED_RESET 21
#endif
#ifndef BF_EXT_BUTTON_PIN
  #define BF_EXT_BUTTON_PIN -1
#endif
#ifndef BF_LED_PIN
  #define BF_LED_PIN -1
#endif

#define FONT_TINY   u8g2_font_5x7_tf
#define FONT_SMALL  u8g2_font_6x10_tf
#define FONT_MED    u8g2_font_helvB12_tf
#define FONT_BIG    u8g2_font_helvB18_tf

#define COLS_SMALL 21                 // 128 px / 6 px
#define TICKER_FRAME_MS 40            // 25 frames per second
#define TICKER_STEP_PX 4              // -> 100 pixels per second
#define TICKER_GAP_PX 56
#define LONG_PRESS_MS 800
#define DEBOUNCE_MS 30
#define SAVER_AFTER_MS (3UL * 60 * 1000)
#define MENU_TIMEOUT_MS (25UL * 1000)
#define SENT_SCREEN_MS (12UL * 1000)
#define KBD_PAIR_TIMEOUT_MS (3UL * 60 * 1000)   // pairing screen gives up after 3 minutes
#define COMPOSE_TIMEOUT_MS (10UL * 60 * 1000)
#define CONTRAST_NORMAL 200
#define CONTRAST_DIM 1

enum {
  ACT_PING = -1, ACT_STATUS = -2, ACT_REPAIR = -3, ACT_BACK = -4, ACT_CLEAR = -5, ACT_RECORD = -6,
};

static const char* const LABEL_CLEAR = "Verlauf löschen";
static const char* const LABEL_CLEAR_CONFIRM = "Wirklich löschen?";

Ui ui;

static U8G2_SSD1306_128X64_NONAME_F_HW_I2C oled(U8G2_R0, PIN_OLED_RESET, PIN_BOARD_SCL, PIN_BOARD_SDA);

// ---------------------------------------------------------------------------
// small drawing helpers
// ---------------------------------------------------------------------------
static void text(int x, int y, const std::string& s) {
  oled.drawUTF8(x, y, bf::toDisplay(s).c_str());
}

static int textWidth(const std::string& s) {
  return oled.getUTF8Width(bf::toDisplay(s).c_str());
}

static void textCentered(int y, const std::string& s) {
  int w = textWidth(s);
  text(w >= 128 ? 0 : (128 - w) / 2, y, s);
}

// Truncates to `cols` characters (not bytes); truncated texts end with "."
static std::string cut(const std::string& s, size_t cols) {
  std::string d = bf::toDisplay(s);
  if (cols == 0 || bf::utf8Length(d) <= cols) return d;
  std::string out;
  size_t i = 0, n = 0;
  while (i < d.size() && n + 1 < cols) {
    uint8_t c = (uint8_t)d[i];
    size_t len = (c & 0xE0) == 0xC0 ? 2 : (c & 0xF0) == 0xE0 ? 3 : (c & 0xF8) == 0xF0 ? 4 : 1;
    out.append(d, i, len);
    i += len;
    n++;
  }
  return out + ".";
}

// Columns left for a left-hand text when `right` takes the rest of a `total`-column line
// (one space in between, at least 4 columns for the left text).
static size_t colsBeside(const std::string& right, size_t total = COLS_SMALL) {
  size_t used = bf::utf8Length(bf::toDisplay(right)) + 1;
  return used + 4 > total ? 4 : total - used;
}

static std::string ageText(const bf::InMsg& m, uint32_t now) {
  uint32_t age;
  if (node != nullptr && node->ageOf(m, now, age)) return bf::formatAge(age);
  return "früher";
}

// ---------------------------------------------------------------------------
void Ui::begin() {
  pinMode(PIN_USER_BTN, INPUT_PULLUP);
  if (BF_EXT_BUTTON_PIN >= 0) pinMode(BF_EXT_BUTTON_PIN, INPUT_PULLUP);
  if (BF_LED_PIN >= 0) pinMode(BF_LED_PIN, OUTPUT);

  oled.setBusClock(400000);
  oled.begin();
  oled.enableUTF8Print();
  oled.setFontMode(1);
  oled.setContrast(CONTRAST_NORMAL);
  applyRotation();

  _screen = Screen::SPLASH;
  _screen_since = millis();
  _last_activity = _screen_since;
  drawSplash();
  oled.sendBuffer();
}

void Ui::applyRotation() {
  oled.setFlipMode(settings.rotate ? 1 : 0);
  _dirty = true;
}

void Ui::wake(uint32_t now) {
  _last_activity = now;
  if (_dimmed) {
    oled.setContrast(CONTRAST_NORMAL);
    _dimmed = false;
  }
  if (_screen == Screen::SAVER) setScreen(Screen::HOME, now);
}

void Ui::setScreen(Screen s, uint32_t now) {
  _screen = s;
  _screen_since = now;
  _dirty = true;
}

void Ui::goHome(uint32_t now) {
  if (node != nullptr && node->firstUnread() != nullptr) {
    setScreen(Screen::ALARM, now);
  } else {
    setScreen(Screen::HOME, now);
  }
}

void Ui::toast(const std::string& t, uint32_t ms) {
  _toast = t;
  _toast_until = millis() + ms;
  _dirty = true;
  wake(millis());
}

// ---------------------------------------------------------------------------
// Events
// ---------------------------------------------------------------------------
void Ui::onIncoming(const bf::InMsg& msg) {
  uint32_t now = millis();
  wake(now);
  _alarm_since = now;
  _next_reminder = now + 30000;
  if (settings.sound >= 1) buzzer.playAlarm();
  // Someone who is typing is not interrupted – the alarm appears afterwards.
  if (_screen != Screen::COMPOSE) setScreen(Screen::ALARM, now);
  _dirty = true;
}

void Ui::onReceipt(const std::string& peer, uint8_t state) {
  if (settings.sound >= 1 && !buzzer.busy()) buzzer.playDelivered();
  _dirty = true;
}

void Ui::onGaveUp() {
  toast("Keine Bestätigung erhalten", 6000);
  if (settings.sound >= 1) buzzer.playError();
}

void Ui::onPong(const std::string& peer, uint8_t hops, float snr) {
  for (auto& p : _pongs) {
    if (p.peer == peer) return;
  }
  if (_pongs.size() < 5) _pongs.push_back({peer, hops, snr});
  if (settings.sound >= 1) buzzer.playDelivered();
  _dirty = true;
}

void Ui::onRecordingStarted() {
  if (settings.sound >= 1 && !buzzer.busy()) buzzer.playSent();
  toast("Aufzeichnung läuft 60 Min.", 3000);
  _dirty = true;
}

void Ui::startKeyboardPairing() {
  uint32_t now = millis();
  blelink::forgetKeyboards();
  _kbd_failed = false;
  wake(now);
  setScreen(Screen::KBD_PAIR, now);
}

void Ui::onKeyboardConnected() {
  if (settings.sound >= 1 && !buzzer.busy()) buzzer.playSent();
  if (_screen == Screen::KBD_PAIR) {
    goHome(millis());
    toast("Tastatur verbunden - einfach lostippen", 4000);
  } else {
    toast("Tastatur verbunden");
  }
}

void Ui::onKeyboardPairFailed() {
  buzzer.playError();
  if (_screen == Screen::KBD_PAIR) {
    _kbd_failed = true;              // stays on the screen; the search goes on
    _dirty = true;
  } else {
    toast("Tastatur-Kopplung fehlgeschlagen", 4000);
  }
}

void Ui::onSentFromElsewhere() {
  uint32_t now = millis();
  wake(now);
  const bf::OutMsg* om = node ? node->lastSent() : nullptr;
  _sent_id = om ? om->id : 0;
  if (_screen != Screen::COMPOSE) setScreen(Screen::SENT, now);
}

void Ui::onAckedElsewhere() {
  uint32_t now = millis();
  if (_screen == Screen::ALARM) goHome(now);
  _dirty = true;
}

void Ui::onHistoryCleared() {
  // History was cleared by command (USB/phone): an open history view would now be empty
  if (_screen == Screen::HISTORY || _screen == Screen::SENT) goHome(millis());
  _history_index = 0;
  _history_page = 0;
  _dirty = true;
}

void Ui::startSend(const std::string& t, uint32_t now) {
  if (appSend(t)) {
    const bf::OutMsg* om = node->lastSent();
    _sent_id = om ? om->id : 0;
    buzzer.playSent();
    setScreen(Screen::SENT, now);
  } else {
    buzzer.playError();
    toast(settings.has_channel ? "Senden nicht möglich" : "Erst einrichten (/kanal)", 3500);
  }
}

void Ui::sendComposed(uint32_t now) {
  std::string t = bf::trim(_compose);
  if (t.empty()) return;
  _compose.clear();
  startSend(t, now);
  if (_screen == Screen::COMPOSE) goHome(now);   // sending failed
}

void Ui::ackCurrent(uint32_t now) {
  if (node == nullptr) return;
  const bf::InMsg* m = node->firstUnread();
  if (m == nullptr) return;
  appAck(m->id);
  buzzer.stop();
  buzzer.playClick();
  _alarm_id = 0;
  goHome(now);
}

void Ui::onKey(const bf::KeyEvent& ev) {
  uint32_t now = millis();
  wake(now);
  _dirty = true;

  switch (_screen) {
    case Screen::COMPOSE:
      switch (ev.key) {
        case bf::Key::TEXT:
          if (_compose.size() + strlen(ev.utf8) <= bf::MAX_TEXT_BYTES) {
            _compose += ev.utf8;
          } else if (!buzzer.busy()) {
            buzzer.playError();   // message full
          }
          break;
        case bf::Key::BACKSPACE: bf::utf8PopBack(_compose); break;
        case bf::Key::ENTER: sendComposed(now); break;
        case bf::Key::ESCAPE: _compose.clear(); goHome(now); break;
        default: break;
      }
      return;

    case Screen::MENU:
      switch (ev.key) {
        case bf::Key::DOWN: case bf::Key::TAB: menuMove(1); break;
        case bf::Key::UP: menuMove(-1); break;
        case bf::Key::ENTER: menuSelect(now); break;
        case bf::Key::ESCAPE: goHome(now); break;
        default: break;
      }
      _screen_since = now;
      return;

    default:
      break;
  }

  // All other screens: typing starts a new message.
  switch (ev.key) {
    case bf::Key::TEXT:
      if (ev.utf8[0] == ' ' && _compose.empty()) break;
      setScreen(Screen::COMPOSE, now);
      if (_compose.size() + strlen(ev.utf8) <= bf::MAX_TEXT_BYTES) _compose += ev.utf8;
      break;
    case bf::Key::ENTER:
      if (_screen == Screen::ALARM) ackCurrent(now);
      else if (!_compose.empty()) setScreen(Screen::COMPOSE, now);
      break;
    case bf::Key::ESCAPE:
      goHome(now);
      break;
    case bf::Key::UP: case bf::Key::DOWN:
      if (_screen == Screen::HOME || _screen == Screen::HISTORY) {
        handlePress(Press::SHORT, now);
      }
      break;
    case bf::Key::F1:
      handlePress(Press::LONG, now);
      break;
    default:
      break;
  }
}

// ---------------------------------------------------------------------------
// Button on the device
// ---------------------------------------------------------------------------
Ui::Press Ui::pollButton(uint32_t now) {
  bool raw = digitalRead(PIN_USER_BTN) == LOW;
  if (BF_EXT_BUTTON_PIN >= 0 && digitalRead(BF_EXT_BUTTON_PIN) == LOW) raw = true;

  if (raw != _btn_raw_last) {
    _btn_raw_last = raw;
    _btn_last_change = now;
  }
  if (bf::elapsedMs(now, _btn_last_change) < DEBOUNCE_MS) return Press::NONE;

  if (raw && !_btn_down) {            // pressed
    _btn_down = true;
    _btn_long_fired = false;
    _btn_since = now;
  } else if (raw && _btn_down) {      // being held
    if (!_btn_long_fired && bf::elapsedMs(now, _btn_since) >= LONG_PRESS_MS) {
      _btn_long_fired = true;
      return Press::LONG;
    }
  } else if (!raw && _btn_down) {     // released
    _btn_down = false;
    if (!_btn_long_fired) return Press::SHORT;
  }
  return Press::NONE;
}

void Ui::buildMenu() {
  _menu.clear();
  for (int i = 0; i < BF_NUM_QUICK; i++) {
    if (!settings.quick[i].empty()) _menu.push_back({settings.quick[i], i});
  }
  _menu.push_back({"Reichweitentest", ACT_PING});
  _menu.push_back({"Status anzeigen", ACT_STATUS});
  _menu.push_back({LABEL_CLEAR, ACT_CLEAR});
  _menu.push_back({"Tastatur neu koppeln", ACT_REPAIR});
  _menu.push_back({appRecordRunning() ? "Aufzeichnung beenden" : "Aufzeichnung 60 Min.", ACT_RECORD});
  _menu.push_back({"Zurück", ACT_BACK});
  _menu_index = 0;
  _confirm_clear = false;
}

// Move within the menu. An open confirmation ("Wirklich löschen?") is cancelled by this.
void Ui::menuMove(int delta) {
  if (_menu.empty()) return;
  if (_confirm_clear) {
    _confirm_clear = false;
    for (auto& item : _menu) if (item.action == ACT_CLEAR) item.label = LABEL_CLEAR;
  }
  int n = (int)_menu.size();
  _menu_index = (_menu_index + delta + n) % n;
}

void Ui::menuSelect(uint32_t now) {
  if (_menu.empty()) { goHome(now); return; }
  const MenuItem item = _menu[_menu_index];
  if (item.action >= 0) {
    startSend(item.label, now);
    if (_screen == Screen::MENU) goHome(now);
    return;
  }
  switch (item.action) {
    case ACT_PING:
      _pongs.clear();
      if (appPing()) {
        setScreen(Screen::PING, now);
      } else {
        buzzer.playError();
        toast("Erst einrichten (/kanal)", 3500);
        goHome(now);
      }
      break;
    case ACT_STATUS:
      _status_page = 0;
      setScreen(Screen::STATUS, now);
      break;
    case ACT_RECORD:
      if (appRecordRunning()) {
        appRecordStop();             // the end is reported by loop() (toast and tone)
      } else {
        std::string error;
        if (appRecordStart(error)) {
          onRecordingStarted();
        } else {
          buzzer.playError();
          toast(error, 4000);
        }
      }
      goHome(now);
      break;
    case ACT_CLEAR:
      if (!_confirm_clear) {
        // Ask first: an accidental long press must not delete anything
        _confirm_clear = true;
        _menu[_menu_index].label = LABEL_CLEAR_CONFIRM;
        _screen_since = now;
      } else {
        int n = (node != nullptr) ? node->clearHistory() : 0;
        _history_index = 0;
        _history_page = 0;
        toast(n > 0 ? "Verlauf gelöscht" : "Verlauf war schon leer", 3000);
        goHome(now);
      }
      break;
    case ACT_REPAIR:
      startKeyboardPairing();
      break;
    default:
      goHome(now);
      break;
  }
}

void Ui::handlePress(Press p, uint32_t now) {
  if (p == Press::NONE) return;
  bool was_saver = (_screen == Screen::SAVER);
  wake(now);
  _dirty = true;
  if (was_saver) return;   // first press only wakes the display

  switch (_screen) {
    case Screen::SPLASH:
      goHome(now);
      break;

    case Screen::ALARM:
      if (p == Press::SHORT) {
        ackCurrent(now);
      } else {
        buildMenu();
        setScreen(Screen::MENU, now);
      }
      break;

    case Screen::HOME:
      if (p == Press::SHORT) {
        if (node != nullptr && !node->inbox().empty()) {
          _history_index = 0;
          _history_page = 0;
          setScreen(Screen::HISTORY, now);
        } else {
          toast("Noch keine Nachrichten", 2000);
        }
      } else {
        buildMenu();
        setScreen(Screen::MENU, now);
      }
      break;

    case Screen::HISTORY:
      if (p == Press::SHORT) {
        const auto& box = node->inbox();
        int count = (int)box.size();
        if (_history_index < count) {
          const bf::InMsg& m = box[count - 1 - _history_index];
          int pages = ((int)bf::wrap(bf::toDisplay(m.text), COLS_SMALL).size() + 4) / 5;
          if (_history_page + 1 < pages) {
            _history_page++;
            break;
          }
        }
        _history_page = 0;
        _history_index++;
        if (_history_index >= count) goHome(now);
      } else {
        goHome(now);
      }
      break;

    case Screen::MENU:
      if (p == Press::SHORT) {
        menuMove(1);
        _screen_since = now;
      } else {
        menuSelect(now);
      }
      break;

    case Screen::STATUS:
      if (p == Press::SHORT && _status_page < 2) _status_page++;
      else goHome(now);
      break;

    case Screen::COMPOSE:
      if (p == Press::LONG) { _compose.clear(); goHome(now); }
      break;

    case Screen::KBD_PAIR:
      goHome(now);
      toast("Koppeln abgebrochen", 2000);
      break;

    case Screen::SENT:
    case Screen::PING:
    default:
      goHome(now);
      break;
  }
}

// ---------------------------------------------------------------------------
// Alarm sound and LED
// ---------------------------------------------------------------------------
void Ui::handleAlarmSound(uint32_t now) {
  bool unread = node != nullptr && node->firstUnread() != nullptr;

  if (BF_LED_PIN >= 0 && unread) {
    digitalWrite(BF_LED_PIN, (now % 1000) < 120 ? HIGH : LOW);
  }
  if (!unread) return;

  if (_alarm_since == 0) {            // e.g. after a restart with an unacknowledged message
    _alarm_since = now;
    _next_reminder = now + 3000;
  }
  if (settings.sound >= 2 && (int32_t)(now - _next_reminder) >= 0) {
    if (!buzzer.busy()) buzzer.playReminder();
    // Every 30 s at first, after 5 minutes only every 2 minutes
    uint32_t interval = (bf::elapsedMs(now, _alarm_since) < 5UL * 60 * 1000) ? 30000 : 120000;
    _next_reminder = now + interval;
  }
}

// ---------------------------------------------------------------------------
// Main loop of the display
// ---------------------------------------------------------------------------
void Ui::loop(uint32_t now) {
  handlePress(pollButton(now), now);
  handleAlarmSound(now);

  // Recording ended (after 60 minutes, by hand or because the file is full)
  std::string reason;
  if (appRecordTakeEnded(reason)) {
    if (settings.sound >= 1) buzzer.playDelivered();
    toast("Aufzeichnung beendet", 5000);
    _dirty = true;
  }

  bool unread = node != nullptr && node->firstUnread() != nullptr;

  // automatic screen changes
  switch (_screen) {
    case Screen::SPLASH:
      if (bf::elapsedMs(now, _screen_since) > 3000) goHome(now);
      break;
    case Screen::HOME:
      if (unread) setScreen(Screen::ALARM, now);
      else if (bf::elapsedMs(now, _last_activity) > SAVER_AFTER_MS) {
        setScreen(Screen::SAVER, now);
        oled.setContrast(CONTRAST_DIM);
        _dimmed = true;
      }
      break;
    case Screen::SAVER:
      if (unread) { wake(now); setScreen(Screen::ALARM, now); }
      break;
    case Screen::ALARM:
      if (!unread) goHome(now);
      break;
    case Screen::SENT:
      if (bf::elapsedMs(now, _screen_since) > SENT_SCREEN_MS) goHome(now);
      break;
    case Screen::MENU:
      if (bf::elapsedMs(now, _screen_since) > MENU_TIMEOUT_MS) goHome(now);
      break;
    case Screen::HISTORY:
    case Screen::STATUS:
      if (bf::elapsedMs(now, _last_activity) > 60000) goHome(now);
      break;
    case Screen::PING:
      if (bf::elapsedMs(now, _screen_since) > 90000) goHome(now);
      break;
    case Screen::KBD_PAIR:
      if (bf::elapsedMs(now, _screen_since) > KBD_PAIR_TIMEOUT_MS) {
        goHome(now);
        toast("Keine Tastatur gefunden", 5000);
      }
      break;
    case Screen::COMPOSE:
      if (bf::elapsedMs(now, _last_activity) > COMPOSE_TIMEOUT_MS) { _compose.clear(); goHome(now); }
      break;
  }

  if (_toast_until != 0 && (int32_t)(now - _toast_until) >= 0) {
    _toast_until = 0;
    _dirty = true;
  }

  draw(now);
}

void Ui::draw(uint32_t now) {
  uint32_t code;
  bool is_kbd;
  if (blelink::pairingActive(code, is_kbd)) {
    if (_dimmed) { oled.setContrast(CONTRAST_NORMAL); _dimmed = false; }
    _last_activity = now;
    if (bf::elapsedMs(now, _last_draw) < 500) return;
    _last_draw = now;
    oled.clearBuffer();
    drawPairing(code, is_kbd);
    oled.sendBuffer();
    _dirty = true;
    return;
  }

  // Ticker: only refresh the middle band quickly
  if (_screen == Screen::ALARM && _toast_until == 0) {
    if (bf::elapsedMs(now, _last_draw) < TICKER_FRAME_MS) return;
    _last_draw = now;
    bool full = _dirty || (bf::elapsedMs(now, _last_full_draw) >= 1000);
    oled.clearBuffer();
    drawAlarm(now);
    if (full) {
      oled.sendBuffer();
      _last_full_draw = now;
      _dirty = false;
    } else {
      oled.updateDisplayArea(0, 2, 16, 4);   // tiles of 8 px: rows 16..47
    }
    return;
  }

  // all other screens: on change, otherwise once per second
  uint32_t interval = (_screen == Screen::SAVER) ? 5000 : 1000;
  if (!_dirty && bf::elapsedMs(now, _last_draw) < interval) return;
  if (_dirty && bf::elapsedMs(now, _last_draw) < 50) return;
  _last_draw = now;
  _dirty = false;

  oled.clearBuffer();
  switch (_screen) {
    case Screen::SPLASH: drawSplash(); break;
    case Screen::HOME: drawHome(now); break;
    case Screen::ALARM: drawAlarm(now); break;
    case Screen::COMPOSE: drawCompose(); break;
    case Screen::SENT: drawSent(now); break;
    case Screen::MENU: drawMenu(); break;
    case Screen::HISTORY: drawHistory(now); break;
    case Screen::STATUS: drawStatus(now); break;
    case Screen::PING: drawPing(now); break;
    case Screen::KBD_PAIR: drawKeyboardPairing(now); break;
    case Screen::SAVER: drawSaver(now); break;
  }
  if (_toast_until != 0) drawToast();
  oled.sendBuffer();
}

// ---------------------------------------------------------------------------
// Screens
// ---------------------------------------------------------------------------
void Ui::drawHeader(const std::string& left, const std::string& right) {
  oled.setFont(FONT_SMALL);
  text(0, 8, left);
  if (!right.empty()) text(128 - textWidth(right), 8, right);
  oled.drawHLine(0, 11, 128);
}

void Ui::drawCheck(int x, int y) {
  // small check mark, 7x6 pixels, y = baseline
  oled.drawLine(x, y - 3, x + 2, y - 1);
  oled.drawLine(x + 2, y - 1, x + 6, y - 6);
  oled.drawLine(x, y - 4, x + 2, y - 2);
}

void Ui::drawCross(int x, int y) {
  // small cross, 6x6 pixels, y = baseline
  oled.drawLine(x, y - 6, x + 5, y - 1);
  oled.drawLine(x + 5, y - 6, x, y - 1);
}

void Ui::drawPeers(const bf::OutMsg& om, int y, int max_lines) {
  oled.setFont(FONT_SMALL);
  if (om.peers.empty()) {
    if (om.retrying) text(0, y, "warte auf Bestätigung");
    else text(0, y, "keine Bestätigung!");
    return;
  }
  int line = 0;
  for (const auto& p : om.peers) {
    if (line >= max_lines) break;
    // at most 10 + 9 characters = 114 px, then two check marks up to x = 127
    std::string label = cut(p.name, 10) + (p.state >= bf::PEER_READ ? ": gelesen" : ": da");
    text(0, y + line * 10, label);
    int x = textWidth(label) + 2;
    drawCheck(x, y + line * 10);
    if (p.state >= bf::PEER_READ) drawCheck(x + 5, y + line * 10);
    line++;
  }
  // If not every house has answered yet, this is stated explicitly
  int missing = (int)settings.partners - (int)om.peers.size();
  if (missing > 0 && line < max_lines) {
    std::string houses = std::to_string(missing) + (missing == 1 ? " Haus" : " Häuser");
    text(0, y + line * 10, om.retrying ? "noch offen: " + houses : houses + " ohne Antwort");
  }
}

void Ui::drawSplash() {
  oled.setFont(FONT_BIG);
  textCentered(26, "Buschfunk");
  oled.setFont(FONT_SMALL);
  textCentered(42, settings.name);
  std::string info = std::string("v") + BF_VERSION + "  Kanal " + settings.channelCheckCode();
  textCentered(58, info);
}

// Small box with a letter in the header (T = Tastatur/keyboard, H = Handy/phone), 8 pixels wide
static void drawBadge(int x, char letter) {
  const char s[2] = {letter, 0};
  oled.drawBox(x, 0, 8, 10);
  oled.setDrawColor(0);
  oled.drawStr(x + 1, 8, s);
  oled.setDrawColor(1);
}

void Ui::drawHome(uint32_t now) {
  // Header: name on the left, state on the right. This keeps the area below free for
  // the last sent message and the feedback of BOTH houses.
  int batt = appBatteryPercent();
  const char* status = "Bereit";
  const char* problem = nullptr;        // problems are additionally shown large in the middle
  if (!appRadioOk()) { status = "Fehler!"; problem = "Funk-Fehler!"; }
  else if (!settings.has_channel) { status = "Fehler!"; problem = "Nicht eingerichtet"; }
  else if (batt >= 0 && batt <= 15) { status = "Akku!"; problem = "Akku fast leer!"; }

  oled.setFont(FONT_SMALL);
  int x = 128 - textWidth(status);
  text(x, 8, status);
  const bool phone = blelink::phoneConnected();
  if (phone) { x -= 11; drawBadge(x, 'H'); }
  if (blelink::keyboardConnected()) { x -= phone ? 10 : 11; drawBadge(x, 'T'); }
  text(0, 8, cut(settings.name, (size_t)((x - 4) / 6)));
  oled.drawHLine(0, 11, 128);

  const bf::OutMsg* om = node ? node->lastSent() : nullptr;
  if (problem != nullptr) {
    oled.setFont(FONT_MED);
    textCentered(28, problem);
    oled.setFont(FONT_SMALL);
    if (!settings.has_channel) {
      text(0, 42, "Siehe Anleitung:");
      text(0, 52, "/kanal <Passwort>");
    } else if (om != nullptr) {
      drawPeers(*om, 46, 1);
    }
  } else if (om != nullptr) {
    uint32_t age = node->sentAgeS(*om, now);
    text(0, 22, "Gesendet " + bf::formatAge(age) + ":");
    text(0, 32, cut(om->text, COLS_SMALL));
    drawPeers(*om, 43, 2);
  } else {
    textCentered(30, "Zum Schreiben einfach");
    textCentered(41, "lostippen");
  }
  oled.setFont(FONT_TINY);
  // during a recording: time left, packets heard, echoes (at most 24 x 5 px)
  if (appRecordRunning()) textCentered(64, bf::recordStatusLine(recording::state(), now));
  else textCentered(64, "kurz=Verlauf  lang=Menü");
}

void Ui::drawAlarm(uint32_t now) {
  const bf::InMsg* m = node ? node->firstUnread() : nullptr;
  if (m == nullptr) return;

  if (m->id != _alarm_id) {           // new message on the display
    _alarm_id = m->id;
    _ticker_text = bf::toDisplay(m->text);
    oled.setFont(FONT_BIG);
    _ticker_width = oled.getUTF8Width(_ticker_text.c_str());
    _ticker_offset = -40;             // starts a little to the right so the beginning is readable
  }

  // --- Header: sender and age ---
  int unread = node->unreadCount();
  std::string right = ageText(*m, now);
  if (unread > 1) right += " +" + std::to_string(unread - 1);
  oled.setFont(FONT_SMALL);
  oled.drawBox(0, 0, 128, 11);
  oled.setDrawColor(0);
  text(2, 9, cut(m->from, colsBeside(right, 20)));
  text(126 - textWidth(right), 9, right);
  oled.setDrawColor(1);

  // --- Ticker ---
  oled.setFont(FONT_BIG);
  const int baseline = 41;
  if (_ticker_width <= 128) {
    oled.drawUTF8((128 - _ticker_width) / 2, baseline, _ticker_text.c_str());
  } else {
    int period = _ticker_width + TICKER_GAP_PX;
    int x = -_ticker_offset;
    oled.setClipWindow(0, 13, 128, 50);
    oled.drawUTF8(x, baseline, _ticker_text.c_str());
    if (x + _ticker_width < 128) oled.drawUTF8(x + period, baseline, _ticker_text.c_str());
    oled.setMaxClipWindow();
    _ticker_offset += TICKER_STEP_PX;
    if (_ticker_offset >= period) _ticker_offset -= period;
  }

  // --- Footer ---
  oled.setFont(FONT_SMALL);
  if ((now / 800) % 2 == 0) {
    textCentered(61, "Taste = gelesen");
  } else {
    textCentered(61, ">> Taste = gelesen <<");
  }
}

void Ui::drawCompose() {
  char buf[16];
  snprintf(buf, sizeof(buf), "noch %d", (int)(bf::MAX_TEXT_BYTES - _compose.size()));
  drawHeader("An alle:", buf);

  oled.setFont(FONT_SMALL);
  std::vector<std::string> lines = bf::wrap(bf::toDisplay(_compose) + "_", COLS_SMALL);
  int first = lines.size() > 4 ? (int)lines.size() - 4 : 0;
  for (int i = first; i < (int)lines.size(); i++) {
    oled.drawUTF8(0, 22 + (i - first) * 10, lines[i].c_str());
  }
  oled.setFont(FONT_TINY);
  textCentered(64, "Enter=Senden  Esc=Abbruch");
}

void Ui::drawSent(uint32_t now) {
  const bf::OutMsg* om = nullptr;
  if (node != nullptr) {
    for (const auto& o : node->outbox()) if (o.id == _sent_id) om = &o;
  }
  drawHeader("Gesendet", "");
  if (om == nullptr) return;
  oled.setFont(FONT_SMALL);
  std::vector<std::string> lines = bf::wrap(bf::toDisplay(om->text), COLS_SMALL);
  for (int i = 0; i < (int)lines.size() && i < 2; i++) {
    std::string l = lines[i];
    if (i == 1 && lines.size() > 2) l = cut(l, COLS_SMALL - 2) + "..";
    oled.drawUTF8(0, 22 + i * 10, l.c_str());
  }
  oled.drawHLine(0, 35, 128);
  drawPeers(*om, 46, 2);
}

void Ui::drawMenu() {
  drawHeader("Menü", "lang = OK");
  oled.setFont(FONT_SMALL);
  int count = (int)_menu.size();
  int first = _menu_index - 1;
  if (first > count - 5) first = count - 5;
  if (first < 0) first = 0;
  for (int i = 0; i < 5 && first + i < count; i++) {
    int idx = first + i;
    int y = 22 + i * 10;
    std::string label = cut(_menu[idx].label, 20);
    if (idx == _menu_index) {
      oled.drawBox(0, y - 8, 128, 10);
      oled.setDrawColor(0);
      text(2, y, label);
      oled.setDrawColor(1);
    } else {
      text(2, y, label);
    }
  }
}

void Ui::drawHistory(uint32_t now) {
  const auto& box = node->inbox();
  int count = (int)box.size();
  if (_history_index >= count) return;
  const bf::InMsg& m = box[count - 1 - _history_index];

  char pos[12];
  snprintf(pos, sizeof(pos), "%d/%d", _history_index + 1, count);
  std::string age = ageText(m, now);
  drawHeader(cut(m.from, colsBeside(age + " " + pos)) + " " + age, pos);

  oled.setFont(FONT_SMALL);
  std::vector<std::string> lines = bf::wrap(bf::toDisplay(m.text), COLS_SMALL);
  int first = _history_page * 5;
  for (int i = 0; i < 5 && first + i < (int)lines.size(); i++) {
    oled.drawUTF8(0, 22 + i * 10, lines[first + i].c_str());
  }
  if (first + 5 < (int)lines.size()) text(116, 62, ">>");
}

void Ui::drawStatus(uint32_t now) {
  char buf[40];
  oled.setFont(FONT_SMALL);
  if (_status_page == 0) {
    drawHeader("Status 1/3", std::string("v") + BF_VERSION);
    text(0, 22, "Name:  " + cut(settings.name, 14));
    text(0, 32, "Kanal-Code: " + settings.channelCheckCode());
    text(0, 42, "Region: " + (settings.scope.empty() ? std::string("keine") : cut(settings.scope, 13)));
    snprintf(buf, sizeof(buf), "%.3f MHz SF%d", settings.freq, settings.sf);
    text(0, 52, buf);
    snprintf(buf, sizeof(buf), "BW %.1f CR%d %ddBm", settings.bw, settings.cr, settings.tx_power);
    text(0, 62, buf);
  } else if (_status_page == 1) {
    drawHeader("Status 2/3", "Funk");
    snprintf(buf, sizeof(buf), "Gehört: %lu Pakete", (unsigned long)the_mesh->packetsHeard());
    text(0, 22, buf);
    if (the_mesh->everHeard()) {
      text(0, 32, "zuletzt " + bf::formatAge(bf::elapsedMs(now, the_mesh->lastHeardMs()) / 1000));
      snprintf(buf, sizeof(buf), "%d dBm  SNR %.1f", (int)the_mesh->lastRssi(), the_mesh->lastSnr());
      text(0, 42, buf);
    } else {
      text(0, 32, "noch nichts gehört");
    }
    snprintf(buf, sizeof(buf), "Unsere: %lu", (unsigned long)the_mesh->packetsOurs());
    text(0, 52, buf);
    snprintf(buf, sizeof(buf), "Weitergereicht: %lu", (unsigned long)the_mesh->packetsRelayed());
    text(0, 62, buf);
  } else {
    drawHeader("Status 3/3", "Gerät");
    text(0, 22, std::string("Tastatur: ") + (blelink::keyboardConnected() ? "verbunden" : "-"));
    text(0, 32, std::string("Handy: ") + (blelink::phoneConnected() ? "verbunden" : "-"));
    int pct = appBatteryPercent();
    if (pct >= 0) snprintf(buf, sizeof(buf), "Akku: %.2f V (%d%%)", appBatteryMilliVolts() / 1000.0f, pct);
    else snprintf(buf, sizeof(buf), "Akku: -");
    text(0, 42, buf);
    uint32_t up = node->uptimeS(now);
    snprintf(buf, sizeof(buf), "Läuft: %lu Tg %lu Std", (unsigned long)(up / 86400), (unsigned long)((up % 86400) / 3600));
    text(0, 52, buf);
    snprintf(buf, sizeof(buf), "Speicher frei: %lu k", (unsigned long)(ESP.getFreeHeap() / 1024));
    text(0, 62, buf);
  }
}

void Ui::drawPing(uint32_t now) {
  drawHeader("Reichweitentest", "");
  oled.setFont(FONT_SMALL);
  if (_pongs.empty()) {
    text(0, 26, "Frage gesendet ...");
    text(0, 38, "warte auf Antworten");
    char buf[24];
    snprintf(buf, sizeof(buf), "(%lu s)", (unsigned long)(bf::elapsedMs(now, _screen_since) / 1000));
    text(0, 50, buf);
    return;
  }
  int y = 22;
  for (const auto& p : _pongs) {
    char buf[32];
    if (p.hops == 0) snprintf(buf, sizeof(buf), " dir %+.0f dB", p.snr);
    else snprintf(buf, sizeof(buf), " %d Stat.", p.hops);
    text(0, y, cut(p.peer, 10) + buf);
    y += 10;
  }
}

// Waiting for a keyboard. Font 6x10, at most 21 characters per line; header 16 characters on the
// left plus "m:ss" on the right (96 + 24 px); footer in 5x7 at the bottom (y 57..64).
void Ui::drawKeyboardPairing(uint32_t now) {
  uint32_t s = bf::elapsedMs(now, _screen_since) / 1000;
  char t[12];
  snprintf(t, sizeof(t), "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
  drawHeader("Tastatur koppeln", t);
  oled.setFont(FONT_SMALL);
  text(0, 22, "Tastatur einschalten,");
  text(0, 32, "Koppelmodus starten");
  text(0, 42, "(meist Fn+Taste lang)");
  std::string name;
  blelink::KeyboardState st = blelink::keyboardState(name);
  std::string status;
  if (st == blelink::KeyboardState::CONNECTING) {
    _kbd_failed = false;
    status = name.empty() ? std::string("Verbinde ...") : "Verbinde: " + cut(name, 11);
  } else if (_kbd_failed) {
    status = "Ging nicht, nochmal!";
  } else {
    status = std::string("Suche") + std::string(1 + s % 3, '.');
  }
  text(0, 52, status);
  oled.setFont(FONT_TINY);
  textCentered(64, "Taste = Abbrechen");
}

void Ui::drawSaver(uint32_t now) {
  if (_saver_moved == 0 || bf::elapsedMs(now, _saver_moved) > 20000) {
    _saver_moved = now;
    _saver_x = random(0, 128 - 80);
    _saver_y = random(10, 60);
  }
  oled.setFont(FONT_SMALL);
  text(_saver_x, _saver_y, cut(settings.name, 13));
  oled.drawPixel(_saver_x - 3 < 0 ? 0 : _saver_x - 3, _saver_y - 3);
}

void Ui::drawPairing(uint32_t code, bool keyboard) {
  drawHeader(keyboard ? "Tastatur koppeln" : "Handy koppeln", "");
  oled.setFont(FONT_SMALL);
  if (keyboard) {
    text(0, 22, "Auf Tastatur tippen");
    text(0, 32, "und Enter drücken:");
  } else {
    text(0, 22, "Diesen Code am Handy");
    text(0, 32, "eingeben:");
  }
  char buf[12];
  snprintf(buf, sizeof(buf), "%03lu %03lu", (unsigned long)(code / 1000), (unsigned long)(code % 1000));
  oled.setFont(FONT_BIG);
  textCentered(58, buf);
}

void Ui::drawToast() {
  oled.setFont(FONT_SMALL);
  std::vector<std::string> lines = bf::wrap(bf::toDisplay(_toast), COLS_SMALL - 2);
  int n = lines.size() > 3 ? 3 : (int)lines.size();
  int h = n * 10 + 8;
  int y0 = (64 - h) / 2;
  oled.setDrawColor(0);
  oled.drawBox(2, y0 - 2, 124, h + 4);
  oled.setDrawColor(1);
  oled.drawFrame(4, y0, 120, h);
  for (int i = 0; i < n; i++) {
    int w = oled.getUTF8Width(lines[i].c_str());
    oled.drawUTF8((128 - w) / 2, y0 + 12 + i * 10, lines[i].c_str());
  }
}
