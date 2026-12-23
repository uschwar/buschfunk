// Buschfunk – buzzer/speaker (passive piezo or active buzzer on a GPIO)
#pragma once
#include <Arduino.h>

struct Note {
  uint16_t freq;   // Hz, 0 = rest
  uint16_t ms;
};

class Buzzer {
 public:
  // pin2 >= 0: second buzzer wire on a GPIO driven in antiphase (twice the voltage swing,
  // about 6 dB louder). The old wiring with the second wire on GND keeps working.
  void begin(int pin, int pin2 = -1);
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
  void setTone(uint16_t freq);   // 0 = silence: both pins low, no DC across the piezo

  int _pin = -1;
  int _pin2 = -1;
  const Note* _seq = nullptr;
  size_t _count = 0;
  size_t _index = 0;
  uint32_t _note_end = 0;
  bool _started = false;
  bool _muted = false;
};

extern Buzzer buzzer;
