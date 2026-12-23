// Buschfunk – display (OLED), buttons, LED and alarm
#pragma once
#include <Arduino.h>
#include <string>
#include <vector>
#include <bf_button.h>
#include <bf_keymap.h>
#include <bf_node.h>
#include <bf_timeline.h>

class Ui {
 public:
  void begin();
  void loop(uint32_t now);

  // Events from outside
  void onKey(const bf::KeyEvent& ev);                         // keyboard
  void onIncoming(const bf::InMsg& msg);                      // new message
  void onReceipt(const std::string& peer, uint8_t state);     // receipt for an own message
  void onGaveUp();                                            // no confirmation despite retries
  void onPong(const std::string& peer, uint8_t hops, float snr);
  void onSentFromElsewhere();                                 // sent via phone/USB
  void onAckedElsewhere();                                    // acknowledged via phone/USB
  void onHistoryCleared();                                    // history cleared via phone/USB
  void toast(const std::string& text, uint32_t ms = 2500);
  void applyRotation();
  void onRecordingStarted();                                  // recording started via USB/phone
  void startKeyboardPairing();                                // forget keyboards, show the pairing screen
  void onKeyboardConnected();
  void onKeyboardPairFailed();

  // Test aids for the USB console: press a button without touching it ("/taste"), and copy the
  // display buffer ("/bild"; SCREEN_BYTES bytes, layout see bf::screenRowHex)
  static const size_t SCREEN_BYTES = 128 * 64 / 8;
  void injectPress(bool menu_button, bool long_press);
  void copyScreen(uint8_t* out);

 private:
  enum class Screen { SPLASH, HOME, ALARM, COMPOSE, MENU, HISTORY, STATUS, PING, KBD_PAIR, SAVER };
  using Press = bf::Press;

  struct MenuItem {
    std::string label;
    int action;     // >= 0: quick message no., < 0: special function
  };
  struct PongInfo {
    std::string peer;
    uint8_t hops;
    float snr;
  };

  void handlePress(Press p, uint32_t now);
  void handleMenuButton(Press p, uint32_t now);   // optional second button "Menü"
  void openMenu(bool two_buttons, uint32_t now);
  void cancelPairing(uint32_t now);
  void showOlder(uint32_t now);                   // HOME/HISTORY: next page or next older message
  void setScreen(Screen s, uint32_t now);
  void goHome(uint32_t now);
  void wake(uint32_t now);
  void buildMenu(int level);
  void menuSelect(uint32_t now);
  void sendComposed(uint32_t now);
  void startSend(const std::string& text, uint32_t now);
  void ackCurrent(uint32_t now);
  void handleAlarmSound(uint32_t now);

  void draw(uint32_t now);
  void drawSplash();
  void drawHome(uint32_t now);
  void drawAlarm(uint32_t now);
  void drawCompose();
  void drawMenu();
  void drawHistory(uint32_t now);
  void drawStatus(uint32_t now);
  void drawPing(uint32_t now);
  void drawKeyboardPairing(uint32_t now);
  void drawSaver(uint32_t now);
  void drawPairing(uint32_t code, bool keyboard);
  void drawToast();
  void drawHeader(const std::string& left, const std::string& right);
  void drawPeers(const bf::OutMsg& om, int y, int max_lines);
  void drawEntry(const bf::TimelineEntry& e, uint32_t now);   // body of HOME and HISTORY
  void drawFooter(const std::string& s);
  std::vector<bf::TimelineEntry> timeline() const;
  int entryPages(const bf::TimelineEntry& e) const;
  void menuMove(int delta);
  void drawCheck(int x, int y);
  void drawCross(int x, int y);

  Screen _screen = Screen::SPLASH;
  uint32_t _screen_since = 0;
  uint32_t _last_activity = 0;
  uint32_t _last_draw = 0;
  uint32_t _last_full_draw = 0;
  bool _dirty = true;
  bool _dimmed = false;

  // Buttons: PRG on the board and the external button act as one ("OK"); the optional
  // second button "Menü" opens and browses the lists, held long it leads back to the start
  // screen. If a list was opened with it, a short press on OK takes the entry (otherwise
  // short = next, long = take, as with one button).
  bf::Button _btn_ok;
  bf::Button _btn_menu;
  bool _menu_two_buttons = false;

  // Alarm / ticker
  uint32_t _alarm_id = 0;
  std::string _ticker_text;
  int _ticker_width = 0;
  int _ticker_offset = 0;
  uint32_t _alarm_since = 0;
  uint32_t _next_reminder = 0;

  // Composing
  std::string _compose;
  uint32_t _reply_to = 0;          // list or typing was started from this alarm message (0 = none)

  // Menu / history / status
  std::vector<MenuItem> _menu;
  int _menu_index = 0;
  int _menu_level = 1;             // 1 = templates ("Vorlage senden"), 2 = tools ("Mehr")
  bool _confirm_clear = false;     // "Zurücksetzen" (factory reset) shows its question and waits for yes/no
  int _history_index = 0;          // position in the conversation, 0 = newest (the start screen)
  int _history_page = 0;           // page within a long received text
  int _status_page = 0;
  std::vector<PongInfo> _pongs;
  uint32_t _ping_all_s = UINT32_MAX;   // range test: second at which every house had answered
  bool _kbd_failed = false;        // pairing screen: the last attempt failed

  // Toast
  std::string _toast;
  uint32_t _toast_until = 0;

  // Screen saver
  int _saver_x = 10, _saver_y = 30;
  uint32_t _saver_moved = 0;
};

extern Ui ui;
