// Buschfunk – buzzer/speaker (passive piezo or active buzzer on a GPIO)
#pragma once
#include <Arduino.h>

struct Note {
  uint16_t freq;   // Hz, 0 = rest
  uint16_t ms;
};

class Buzzer {
 public:
  void begin(int pin);
  void loop(uint32_t now);
  void stop();
  bool busy() const { return _seq != nullptr; }
  void setMuted(bool on) { _muted = on; if (on) stop(); }   // "/ton 0": no sound at all

  void playAlarm();      // new message
  void playReminder();   // reminder: message not yet acknowledged
  void playSent();       // message sent
  void playDelivered();  // delivery receipt arrived
  void playError();      // not possible
  void playClick();      // button press on the device

 private:
  void play(const Note* seq, size_t count);
  void startNote(uint32_t now);

  int _pin = -1;
  const Note* _seq = nullptr;
  size_t _count = 0;
  size_t _index = 0;
  uint32_t _note_end = 0;
  bool _started = false;
  bool _muted = false;
};

extern Buzzer buzzer;
