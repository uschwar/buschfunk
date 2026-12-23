#include "Ui.h"
#include <U8g2lib.h>
#include <bf_text.h>
#include <bf_time.h>
#include <bf_diag.h>
#include "App.h"
#include "Settings.h"
#include "Buzzer.h"
#include "BleLink.h"
#include "CardKb.h"
#include "Recording.h"

#ifndef PIN_OLED_RESET
  #define PIN_OLED_RESET 21
#endif
#ifndef BF_EXT_BUTTON_PIN
  #define BF_EXT_BUTTON_PIN -1
#endif
#ifndef BF_MENU_BUTTON_PIN
  #define BF_MENU_BUTTON_PIN -1        // second button "Menü" (optional)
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
#define SAVER_AFTER_MS (3UL * 60 * 1000)
#define IDLE_TIMEOUT_MS (60UL * 1000)           // lists, older messages and status return to the start screen
#define PING_WAIT_S 90                          // range test: answers are awaited this long
#define PING_SCREEN_MS (10UL * 60 * 1000)       // ... and the result stays this long
#define BODY_ROWS 3                             // text rows of a message on HOME/HISTORY (y 32, 42, 52)
#define MARKER_COLS 3                           // room for " >>" behind the last row of a page
// Footer in FONT_TINY (5x7: 6 rows above the baseline, 1 descender row ON it). Baseline 63 puts
// the glyph cell on rows 57..63, so g/p keep their descender (at 64 it would fall off the
// 64-row display). The body ends at row 54 (descender of text row 52; highlight box ends at 53).
#define FOOTER_Y 63
#define FOOTER_COLS 25                          // 128 px / 5 px
#define KBD_PAIR_TIMEOUT_MS (3UL * 60 * 1000)   // pairing screen gives up after 3 minutes
#define COMPOSE_TIMEOUT_MS (10UL * 60 * 1000)
#define CONTRAST_NORMAL 200
#define CONTRAST_DIM 1

enum {
  ACT_PING = -1, ACT_STATUS = -2, ACT_REPAIR = -3, ACT_BACK = -4, ACT_CLEAR = -5, ACT_RECORD = -6,
  ACT_MORE = -7,
};

// Without a "Menü" button the footers name the two presses of the one button instead.
static const bool HAS_MENU_BUTTON = BF_MENU_BUTTON_PIN >= 0;

// The buttons are green ("OK") and red ("Menü"); the display calls them by colour.
static const char* const BTN_OK = "Grün";
static const char* const BTN_MENU = "Rot";

static const char* const LABEL_RESET = "Zurücksetzen";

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

// Footer text for two actions, e.g. "Grün=Ältere  Rot=Vorlagen". `first`/`second` are the labels
// of the two presses. Two spaces in between if that fits the 25 columns, otherwise one.
static std::string hint(const char* first, const std::string& first_does, const char* second,
                        const std::string& second_does) {
  std::string a = std::string(first) + "=" + first_does;
  std::string b = std::string(second) + "=" + second_does;
  return bf::utf8Length(a) + 2 + bf::utf8Length(b) <= FOOTER_COLS ? a + "  " + b : a + " " + b;
}

// "A keyboard is known": one is connected or paired, or a CardKB is plugged in.
static bool keyboardKnown() {
  return blelink::keyboardKnown() || cardkb::present();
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
  if (BF_MENU_BUTTON_PIN >= 0) pinMode(BF_MENU_BUTTON_PIN, INPUT_PULLUP);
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
  if (s == Screen::HOME) {
    _history_index = 0;
    _history_page = 0;
  }
  if (s != Screen::MENU && s != Screen::COMPOSE) _reply_to = 0;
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
  if (_screen == Screen::PING && _ping_all_s == UINT32_MAX && settings.partners > 0 &&
      _pongs.size() >= settings.partners) {
    _ping_all_s = bf::elapsedMs(millis(), _screen_since) / 1000;   // the timer stops here
  }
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
  // the start screen shows it, with its receipts
  if (_screen != Screen::COMPOSE) goHome(now);
  _dirty = true;
}

void Ui::onAckedElsewhere() {
  uint32_t now = millis();
  if (_screen == Screen::ALARM) goHome(now);
  _dirty = true;
}

void Ui::onHistoryCleared() {
  // History was cleared by command (USB/phone): an open history view would now be empty
  if (_screen == Screen::HISTORY) goHome(millis());
  _history_index = 0;
  _history_page = 0;
  _dirty = true;
}

void Ui::startSend(const std::string& t, uint32_t now) {
  if (appSend(t)) {
    // Replying counts as read: the alarm message this answers is acknowledged.
    if (_reply_to != 0 && appAck(_reply_to)) {
      buzzer.stop();
      _alarm_id = 0;
    }
    buzzer.playSent();
    goHome(now);                     // the start screen now shows the sent message and its receipts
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
      return;

    default:
      break;
  }

  // All other screens: typing starts a new message.
  switch (ev.key) {
    case bf::Key::TEXT:
      if (ev.utf8[0] == ' ' && _compose.empty()) break;
      {
        // typed from the alarm: this is a reply to the message on display
        const bf::InMsg* m = (_screen == Screen::ALARM && node != nullptr) ? node->firstUnread() : nullptr;
        setScreen(Screen::COMPOSE, now);
        _reply_to = m != nullptr ? m->id : 0;
      }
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
// Menu
// ---------------------------------------------------------------------------
void Ui::openMenu(bool two_buttons, uint32_t now) {
  // opened from the alarm: a template sent from here is a reply to the message on display
  const bf::InMsg* m = (_screen == Screen::ALARM && node != nullptr) ? node->firstUnread() : nullptr;
  buildMenu(1);
  _menu_two_buttons = two_buttons;
  setScreen(Screen::MENU, now);
  _reply_to = m != nullptr ? m->id : 0;
}

// Level 1 = the templates (the main use of the buttons), level 2 = tools behind "Mehr ...".
void Ui::buildMenu(int level) {
  _menu.clear();
  _menu_level = level;
  if (level == 1) {
    for (int i = 0; i < BF_NUM_QUICK; i++) {
      if (!settings.quick[i].empty()) _menu.push_back({settings.quick[i], i});
    }
    _menu.push_back({"Mehr ...", ACT_MORE});
  } else {
    _menu.push_back({"Reichweitentest", ACT_PING});
    _menu.push_back({"Tastatur koppeln", ACT_REPAIR});
    _menu.push_back({"Status anzeigen", ACT_STATUS});
    _menu.push_back({appRecordRunning() ? "Aufzeichnung beenden" : "Aufzeichnung 60 Min.", ACT_RECORD});
    _menu.push_back({LABEL_RESET, ACT_CLEAR});
  }
  _menu.push_back({"Zurück", ACT_BACK});
  _menu_index = 0;
  _confirm_clear = false;
}

// Move within the menu. An open confirmation ("Wirklich zurücksetzen?") is only cancelled by
// this; the selection stays on "Zurücksetzen".
void Ui::menuMove(int delta) {
  if (_menu.empty()) return;
  if (_confirm_clear) {
    _confirm_clear = false;
    return;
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
    case ACT_MORE:
      buildMenu(2);
      break;
    case ACT_BACK:
      if (_menu_level == 2) {
        buildMenu(1);                // back to the templates, on "Mehr ..."
        for (int i = 0; i < (int)_menu.size(); i++) if (_menu[i].action == ACT_MORE) _menu_index = i;
      } else {
        goHome(now);
      }
      break;
    case ACT_PING:
      _pongs.clear();
      _ping_all_s = UINT32_MAX;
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
        // Ask first: an accidental press must not delete anything
        _confirm_clear = true;
      } else {
        _confirm_clear = false;
        _history_index = 0;
        _history_page = 0;
        appFactoryReset();           // restarts the device in about a second
        toast("Zurückgesetzt. Neustart ...", 3000);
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

// The conversation, newest first: received and sent messages in one list.
std::vector<bf::TimelineEntry> Ui::timeline() const {
  if (node == nullptr) return std::vector<bf::TimelineEntry>();
  return bf::buildTimeline(node->inbox(), node->outbox());
}

// Pages of an entry on HOME/HISTORY. Only received texts are paged; a sent one is cut to a line.
int Ui::entryPages(const bf::TimelineEntry& e) const {
  if (e.sent) return 1;
  int n = (int)bf::paginate(bf::toDisplay(node->inbox()[e.index].text), COLS_SMALL, BODY_ROWS, MARKER_COLS).size();
  return n < 1 ? 1 : n;
}

// HOME/HISTORY, "OK": first through the pages of a long text, then to the next older message,
// after the oldest back to the start screen.
void Ui::showOlder(uint32_t now) {
  std::vector<bf::TimelineEntry> tl = timeline();
  int count = (int)tl.size();
  if (_history_index < count && _history_page + 1 < entryPages(tl[_history_index])) {
    _history_page++;
    return;
  }
  _history_page = 0;
  if (_history_index + 1 < count) {
    _history_index++;
    if (_screen != Screen::HISTORY) setScreen(Screen::HISTORY, now);
  } else {
    goHome(now);
  }
}

void Ui::cancelPairing(uint32_t now) {
  goHome(now);
  toast("Koppeln abgebrochen", 2000);
}

// Button "OK" (PRG on the board and the external button). Short = "yes/next". Long = what a
// short press on "Menü" does, so that everything can be reached with this one button; in a
// list opened that way short = next entry and long = take it.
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
      if (p == Press::SHORT) ackCurrent(now);
      else openMenu(false, now);
      break;

    case Screen::HOME:
    case Screen::HISTORY:
      if (p == Press::SHORT) showOlder(now);
      else openMenu(false, now);
      break;

    case Screen::MENU:
      if (p == Press::SHORT && !_menu_two_buttons) menuMove(1);
      else menuSelect(now);
      break;

    case Screen::STATUS:
      if (p == Press::LONG) openMenu(false, now);
      else if (_status_page < 2) _status_page++;
      else goHome(now);
      break;

    case Screen::COMPOSE:
      if (p == Press::SHORT) {
        sendComposed(now);           // same as Enter
      } else if (!HAS_MENU_BUTTON) {
        _compose.clear();            // one button only: long discards (two buttons: "Menü" long)
        goHome(now);
      } else {
        toast(std::string("Enter oder ") + BTN_OK + " = senden", 2000);
      }
      break;

    case Screen::KBD_PAIR:
      cancelPairing(now);
      break;

    case Screen::PING:
    default:
      if (p == Press::SHORT) goHome(now);
      else openMenu(false, now);
      break;
  }
}

// Second button "Menü". Short: opens the templates, inside a list moves to the next entry.
// Long: back to the start screen from anywhere (a text being typed is discarded).
void Ui::handleMenuButton(Press p, uint32_t now) {
  if (p == Press::NONE) return;
  bool was_saver = (_screen == Screen::SAVER);
  wake(now);
  _dirty = true;
  if (was_saver) return;   // first press only wakes the display

  if (p == Press::LONG) {
    if (_screen == Screen::KBD_PAIR) { cancelPairing(now); return; }
    _compose.clear();
    goHome(now);
    return;
  }
  switch (_screen) {
    case Screen::MENU:
      menuMove(1);
      break;
    case Screen::COMPOSE:
      toast(std::string("Enter oder ") + BTN_OK + " = senden", 2000);
      break;
    case Screen::KBD_PAIR:
      cancelPairing(now);
      break;
    default:
      openMenu(true, now);
      break;
  }
}

void Ui::injectPress(bool menu_button, bool long_press) {
  uint32_t now = millis();
  Press p = long_press ? Press::LONG : Press::SHORT;
  if (menu_button) handleMenuButton(p, now);
  else handlePress(p, now);
}

void Ui::copyScreen(uint8_t* out) {
  // U8g2 full buffer of the 128x64 SSD1306: 8 bands of 128 bytes (see bf::screenRowHex)
  memcpy(out, oled.getBufferPtr(), SCREEN_BYTES);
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
  bool ok_down = digitalRead(PIN_USER_BTN) == LOW;
  if (BF_EXT_BUTTON_PIN >= 0 && digitalRead(BF_EXT_BUTTON_PIN) == LOW) ok_down = true;
  handlePress(_btn_ok.update(ok_down, now), now);
  if (BF_MENU_BUTTON_PIN >= 0) {
    handleMenuButton(_btn_menu.update(digitalRead(BF_MENU_BUTTON_PIN) == LOW, now), now);
  }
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
    case Screen::MENU:
    case Screen::HISTORY:
    case Screen::STATUS:
      if (bf::elapsedMs(now, _last_activity) > IDLE_TIMEOUT_MS) goHome(now);
      break;
    case Screen::PING:
      if (bf::elapsedMs(now, _screen_since) > PING_SCREEN_MS) goHome(now);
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

void Ui::drawFooter(const std::string& s) {
  oled.setFont(FONT_TINY);
  textCentered(FOOTER_Y, s);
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

  std::vector<bf::TimelineEntry> tl = timeline();
  if (problem != nullptr) {
    const bf::OutMsg* om = node ? node->lastSent() : nullptr;
    oled.setFont(FONT_MED);
    textCentered(28, problem);
    oled.setFont(FONT_SMALL);
    if (!settings.has_channel) {
      text(0, 42, "Siehe Anleitung:");
      text(0, 52, "/kanal <Passwort>");
    } else if (om != nullptr) {
      drawPeers(*om, 46, 1);
    }
  } else if (!tl.empty()) {
    drawEntry(tl[0], now);           // the latest message, received or sent
  } else {
    textCentered(36, "Noch keine Nachricht");
  }

  const char* ok = HAS_MENU_BUTTON ? BTN_OK : "kurz";
  const char* menu = HAS_MENU_BUTTON ? BTN_MENU : "lang";
  if (appRecordRunning()) {
    // during a recording: time left, packets heard, echoes (at most 24 x 5 px)
    drawFooter(bf::recordStatusLine(recording::state(), now));
  } else if (keyboardKnown()) {
    drawFooter(std::string("Tippen oder ") + menu + "=Vorlagen");   // 25 x 5 = 125 px
  } else if (tl.size() > 1) {
    drawFooter(hint(ok, "Ältere", menu, "Vorlagen"));               // 24 x 5 = 120 px
  } else {
    drawFooter(std::string(menu) + "=Vorlagen");
  }
}

// Body of HOME and HISTORY, rows 22..52 (21 characters of 6 px each).
//  received: "<sender> <age>:", then up to three rows of text ("gerade eben:" leaves 8 columns
//            for the sender); if the text goes on, the third row is at most 18 characters
//            (108 px) and ">>" stands at x 116..127
//  sent:     "Gesendet <age>:" (at most 21 characters), the text cut to one row, two rows of
//            receipts
void Ui::drawEntry(const bf::TimelineEntry& e, uint32_t now) {
  oled.setFont(FONT_SMALL);
  if (e.sent) {
    const bf::OutMsg& om = node->outbox()[e.index];
    text(0, 22, "Gesendet " + bf::formatAge(node->sentAgeS(om, now)) + ":");
    text(0, 32, cut(om.text, COLS_SMALL));
    drawPeers(om, 42, 2);
    return;
  }
  const bf::InMsg& m = node->inbox()[e.index];
  std::string age = ageText(m, now) + ":";
  text(0, 22, cut(m.from, colsBeside(age)) + " " + age);
  auto pages = bf::paginate(bf::toDisplay(m.text), COLS_SMALL, BODY_ROWS, MARKER_COLS);
  if (pages.empty()) return;
  if (_history_page >= (int)pages.size()) _history_page = (int)pages.size() - 1;
  const std::vector<std::string>& lines = pages[_history_page];
  for (int i = 0; i < (int)lines.size(); i++) oled.drawUTF8(0, 32 + i * 10, lines[i].c_str());
  if (_history_page + 1 < (int)pages.size()) text(116, 52, ">>");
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
  const std::string what = HAS_MENU_BUTTON ? std::string(BTN_OK) + " = gelesen" : "Taste = gelesen";
  textCentered(61, (now / 800) % 2 == 0 ? what : ">> " + what + " <<");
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
  drawFooter("Enter=Senden  Esc=Abbruch");
}

// A list: header with title and position, four rows (22..52), footer with what the buttons do.
void Ui::drawMenu() {
  int count = (int)_menu.size();
  if (count == 0) return;
  if (_confirm_clear) {
    // Its own picture, so that nobody resets the device by pressing on through the list.
    // 6x10 font, at most 21 characters per row.
    drawHeader(LABEL_RESET, "");
    oled.setFont(FONT_SMALL);
    text(0, 22, "Wirklich");
    text(0, 32, "zurücksetzen?");
    text(0, 42, "Nachrichten, Tastatur");
    text(0, 52, "+ Einstellungen weg.");
    drawFooter(_menu_two_buttons ? hint(BTN_OK, "Ja", BTN_MENU, "Nein") : hint("kurz", "Nein", "lang", "Ja"));
    return;
  }
  char pos[12];
  snprintf(pos, sizeof(pos), "%d/%d", _menu_index + 1, count);
  drawHeader(_menu_level == 1 ? "Vorlage senden" : "Mehr", pos);
  oled.setFont(FONT_SMALL);
  int first = _menu_index - 1;
  if (first > count - 4) first = count - 4;
  if (first < 0) first = 0;
  for (int i = 0; i < 4 && first + i < count; i++) {
    int idx = first + i;
    int y = 22 + i * 10;
    std::string label = cut(_menu[idx].label, 20);
    if (idx == _menu_index) {
      oled.drawBox(0, y - 8, 128, 10);   // rows y-8..y+1, the last one ends at row 53
      oled.setDrawColor(0);
      text(2, y, label);
      oled.setDrawColor(1);
    } else {
      text(2, y, label);
    }
  }
  int action = _menu[_menu_index].action;
  const char* take = action >= 0 ? "Senden" : action == ACT_BACK ? "Zurück" : "Öffnen";
  // at most "Grün=Senden  Rot=Weiter" = 23 x 5 = 115 px
  drawFooter(_menu_two_buttons ? hint(BTN_OK, take, BTN_MENU, "Weiter") : hint("kurz", "Weiter", "lang", take));
}

// An older message: same body as the start screen. Position 1 is the start screen itself.
void Ui::drawHistory(uint32_t now) {
  std::vector<bf::TimelineEntry> tl = timeline();
  int count = (int)tl.size();
  if (_history_index >= count) return;
  char pos[12];
  snprintf(pos, sizeof(pos), "%d/%d", _history_index + 1, count);
  drawHeader("Ältere Nachricht", pos);   // 16 + at most 5 characters ("16/16") = 126 px
  drawEntry(tl[_history_index], now);
  drawFooter(hint(HAS_MENU_BUTTON ? BTN_OK : "kurz", "Ältere", HAS_MENU_BUTTON ? BTN_MENU : "lang", "Vorlagen"));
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

// Range test: one row per house that answered, then what is still open. Header: 15 characters
// plus "m:ss" (90 + 24 px). Row: name (10) + ": N Stat." (9) = 114 px, check mark at 116..122.
void Ui::drawPing(uint32_t now) {
  uint32_t s = bf::elapsedMs(now, _screen_since) / 1000;
  const bool over = s >= PING_WAIT_S;
  const int answers = (int)_pongs.size();
  const int missing = (int)settings.partners - answers;
  const bool all = settings.partners > 0 && missing <= 0;
  if (over) s = PING_WAIT_S;               // the timer stops at 1:30 ...
  if (_ping_all_s < s) s = _ping_all_s;    // ... or when every house has answered
  char t[12];
  snprintf(t, sizeof(t), "%lu:%02lu", (unsigned long)(s / 60), (unsigned long)(s % 60));
  drawHeader("Reichweitentest", t);

  std::string state;
  if (!over && !all) {
    state = "warte auf Antworten..";
  } else if (missing > 0) {
    state = std::to_string(missing) + (missing == 1 ? " Haus" : " Häuser") + " ohne Antwort";
  } else if (answers == 0) {
    state = "Keine Antwort";
  }
  oled.setFont(FONT_SMALL);
  int rows = state.empty() ? 4 : 3;
  int y = 22;
  for (int i = 0; i < answers && i < rows; i++) {
    const PongInfo& p = _pongs[i];
    std::string how = p.hops == 0 ? std::string(": direkt") : ": " + std::to_string(p.hops) + " Stat.";
    std::string label = cut(p.peer, 19 - how.size()) + how;   // at most 19 characters
    text(0, y, label);
    drawCheck(textWidth(label) + 2, y);
    y += 10;
  }
  if (!state.empty()) text(0, y, state);
  drawFooter(HAS_MENU_BUTTON ? std::string(BTN_OK) + "=Fertig" : std::string("kurz=Fertig"));
}

// Waiting for a keyboard. Font 6x10, at most 21 characters per line; header 16 characters on the
// left plus "m:ss" on the right (96 + 24 px); footer in 5x7 at the bottom (y 57..63).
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
  drawFooter(HAS_MENU_BUTTON ? std::string(BTN_OK) + "=Abbrechen" : std::string("Taste=Abbrechen"));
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
