// Buschfunk – display (OLED), button, LED and alarm
#pragma once
#include <Arduino.h>
#include <string>
#include <vector>
#include <bf_keymap.h>
#include <bf_node.h>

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

 private:
  enum class Screen { SPLASH, HOME, ALARM, COMPOSE, SENT, MENU, HISTORY, STATUS, PING, KBD_PAIR, SAVER };
  enum class Press { NONE, SHORT, LONG };

  struct MenuItem {
    std::string label;
    int action;     // >= 0: quick message no., < 0: special function
  };
  struct PongInfo {
    std::string peer;
    uint8_t hops;
    float snr;
  };

  Press pollButton(uint32_t now);
  void handlePress(Press p, uint32_t now);
  void setScreen(Screen s, uint32_t now);
  void goHome(uint32_t now);
  void wake(uint32_t now);
  void buildMenu();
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
  void drawSent(uint32_t now);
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

  // Button
  bool _btn_down = false;
  bool _btn_long_fired = false;
  uint32_t _btn_since = 0;
  uint32_t _btn_last_change = 0;
  bool _btn_raw_last = false;

  // Alarm / ticker
  uint32_t _alarm_id = 0;
  std::string _ticker_text;
  int _ticker_width = 0;
  int _ticker_offset = 0;
  uint32_t _alarm_since = 0;
  uint32_t _next_reminder = 0;

  // Composing
  std::string _compose;
  uint32_t _sent_id = 0;

  // Menu / history / status
  std::vector<MenuItem> _menu;
  int _menu_index = 0;
  bool _confirm_clear = false;     // "Verlauf löschen" (clear history) waits for the second long press
  int _history_index = 0;
  int _history_page = 0;
  int _status_page = 0;
  std::vector<PongInfo> _pongs;
  bool _kbd_failed = false;        // pairing screen: the last attempt failed

  // Toast
  std::string _toast;
  uint32_t _toast_until = 0;

  // Screen saver
  int _saver_x = 10, _saver_y = 30;
  uint32_t _saver_moved = 0;
};

extern Ui ui;
