#include "Buzzer.h"

#include <esp_rom_gpio.h>
#include <soc/gpio_sig_map.h>

#define BF_LEDC_CHANNEL 4
#define BF_LEDC_RESOLUTION 10

// Output signal of the LEDC channel in the GPIO matrix. Arduino-ESP32 2.x puts channels 0-7 of
// the ESP32 in the high-speed group; the ESP32-S3 only has the low-speed group.
#if CONFIG_IDF_TARGET_ESP32
  #define BF_LEDC_SIGNAL (LEDC_HS_SIG_OUT0_IDX + BF_LEDC_CHANNEL)
#else
  #define BF_LEDC_SIGNAL (LEDC_LS_SIG_OUT0_IDX + BF_LEDC_CHANNEL)
#endif

Buzzer buzzer;

// Melodies: {frequency in Hz, duration in ms}
static const Note SEQ_ALARM[] = {
  {1568, 140}, {0, 40}, {2093, 140}, {0, 40}, {2637, 260}, {0, 220},
  {1568, 140}, {0, 40}, {2093, 140}, {0, 40}, {2637, 260}, {0, 220},
  {1568, 140}, {0, 40}, {2093, 140}, {0, 40}, {2637, 420},
};
static const Note SEQ_REMINDER[] = {{2093, 120}, {0, 80}, {2637, 180}};
static const Note SEQ_SENT[] = {{1760, 60}, {0, 30}, {2349, 90}};
static const Note SEQ_DELIVERED[] = {{2637, 70}};
static const Note SEQ_ERROR[] = {{330, 180}, {0, 60}, {262, 300}};
static const Note SEQ_CLICK[] = {{3000, 15}};

#define PLAY(seq) play(seq, sizeof(seq) / sizeof(seq[0]))

void Buzzer::begin(int pin, int pin2) {
  _pin = pin;
  if (_pin < 0) return;
  ledcSetup(BF_LEDC_CHANNEL, 2000, BF_LEDC_RESOLUTION);
  ledcAttachPin(_pin, BF_LEDC_CHANNEL);
  if (pin2 >= 0 && pin2 != pin) {
    _pin2 = pin2;
    pinMode(_pin2, OUTPUT);
    digitalWrite(_pin2, LOW);
  }
  setTone(0);
}

void Buzzer::setTone(uint16_t freq) {
  if (freq == 0) {
    ledcWrite(BF_LEDC_CHANNEL, 0);
    // plain GPIO again, held low: both wires low, no DC across the piezo
    if (_pin2 >= 0) esp_rom_gpio_connect_out_signal(_pin2, SIG_GPIO_OUT_IDX, false, false);
    return;
  }
  ledcWriteTone(BF_LEDC_CHANNEL, freq);   // square wave, 50 % duty cycle
  // same PWM signal, inverted: pin2 is high while pin is low and vice versa
  if (_pin2 >= 0) esp_rom_gpio_connect_out_signal(_pin2, BF_LEDC_SIGNAL, true, false);
}

void Buzzer::play(const Note* seq, size_t count) {
  if (_pin < 0 || _muted) return;
  _seq = seq;
  _count = count;
  _index = 0;
  _started = false;
}

void Buzzer::startNote(uint32_t now) {
  const Note& n = _seq[_index];
  setTone(n.freq);
  _note_end = now + n.ms;
  _started = true;
}

void Buzzer::loop(uint32_t now) {
  if (_seq == nullptr) return;
  if (!_started) {
    startNote(now);
    return;
  }
  if ((int32_t)(now - _note_end) < 0) return;
  _index++;
  if (_index >= _count) {
    stop();
    return;
  }
  startNote(now);
}

void Buzzer::stop() {
  _seq = nullptr;
  if (_pin >= 0) setTone(0);
}

void Buzzer::playAlarm() { PLAY(SEQ_ALARM); }
void Buzzer::playReminder() { PLAY(SEQ_REMINDER); }
void Buzzer::playSent() { PLAY(SEQ_SENT); }
void Buzzer::playDelivered() { PLAY(SEQ_DELIVERED); }
void Buzzer::playError() { PLAY(SEQ_ERROR); }
void Buzzer::playClick() { PLAY(SEQ_CLICK); }
