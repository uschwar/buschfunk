// Buschfunk – frequency correction and frequency deviation (platform independent, testable on the PC)
//
// The Heltec V2 has a plain crystal without temperature compensation. Three measured boards were
// about 22 ppm off: tuned to 869.618 MHz they really listen about 20 kHz too low and miss the
// community repeaters (tolerance at 62.5 kHz bandwidth: about +/-15 kHz). Each device therefore
// gets a correction in Hz that is added to the nominal network frequency before the radio is
// programmed. The radio measures by how much a received packet was off ("deviation"); averaged
// over several packets this gives the correction to use.
#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string>

namespace bf {

// Allowed correction: +/-30 kHz (twice the receive tolerance; larger values mean a typo)
const int32_t FREQ_CORRECTION_MAX_HZ = 30000;
// European 868 MHz band the device may use (nominal AND tuned frequency)
const double FREQ_BAND_LOW_MHZ = 863.0;
const double FREQ_BAND_HIGH_MHZ = 870.0;

// kHz -> Hz, rounded to the nearest Hz
int32_t khzToHz(double khz);
bool correctionInRange(int32_t hz);

// Parses a correction in kHz typed by the user: "+10.5", "-3", "0", "10,5", "7.2 kHz".
// false = not a number or outside +/-30 kHz.
bool parseCorrectionKhz(const std::string& text, int32_t& hz);

// Frequency the radio is actually programmed to: nominal + correction
double tunedFreqMHz(double nominal_mhz, int32_t correction_hz);
bool freqInBand(double mhz);
// nominal and corrected frequency both inside 863-870 MHz, correction inside +/-30 kHz
bool tunedInBand(double nominal_mhz, int32_t correction_hz);

// kHz with sign and one decimal: "+10.5", "-3.0", "0.0"
std::string formatKhz(double khz);
std::string formatCorrection(int32_t hz);   // formatKhz(hz / 1000)

// Converts the SX127x frequency error indication (RadioLib SX127x::getFrequencyError(), Hz) into
// the deviation used by Buschfunk: how many kHz the SENDER is above the frequency we are tuned
// to. Then the better correction is simply: current correction + deviation.
//
// Sign: the SX1276 datasheet (Rev. 7, May 2020, sections 4.1.5/4.1.6) gives the LoRa AFC step as
//   FRF_new = FRF - (FRF / 10^6) * FErr_ppm   with   FErr_ppm = FErr_Hz * 10^6 / FRF,
// i.e. FRF_new = FRF - FErr_Hz: the receiver must move DOWN by a positive FErr to meet the sender,
// so FErr_Hz = receiver - sender. RadioLib (SX127x.cpp, getFrequencyError) only decodes the
// 20-bit two's complement register value and scales it (2^24 / 32 MHz * BW / 500), it does not
// change the sign. Hence deviation = sender - receiver = -FErr.
float deviationFromSx127xFeiHz(float fei_hz);

// Where a heard packet came from, for averaging the deviation
enum class DevSource : uint8_t {
  NETWORK = 0,   // not our channel: a station of the community network (repeater, other node)
  HOUSE = 1,     // our channel, heard directly: one of our own houses
  UNKNOWN = 2,   // our channel via a station: the last sender may be a house or a repeater
};

// Deviation of the most recent packets, kept apart for network stations and own houses.
// The network (repeaters with TCXO) is the reference for the suggested correction; the own houses
// only show how far the boards are apart. Must be cleared whenever the tuned frequency changes,
// because every value is relative to it.
class FreqDeviation {
 public:
  static const size_t SIZE = 16;                 // packets per group
  static const size_t SUGGEST_MIN_COUNT = 3;     // a suggestion needs at least that many
  static constexpr float SUGGEST_MIN_KHZ = 1.5f; // ... and at least that much deviation

  void add(float dev_khz, DevSource src);
  void clear();
  size_t count(DevSource src) const;             // values in the group (at most SIZE)
  float mean(DevSource src) const;               // 0 if empty

  // Suggested new correction (rounded to 0.1 kHz) from the network packets.
  // false = too few packets, deviation too small, or the result would leave +/-30 kHz.
  bool suggestion(int32_t current_hz, int32_t& new_hz) const;

 private:
  struct Group {
    float v[SIZE] = {0};
    size_t n = 0, next = 0;
  };
  const Group* group(DevSource src) const;
  Group _net, _house;
};

// Lines for /diagnose (without the "-- " prefix handling: complete lines)
//   "-- Frequenzabweichung (Sender minus eigene Frequenz, Korrektur +0.0 kHz): Netz +10.2 kHz (12 Pakete), eigene Häuser +0.4 kHz (5 Pakete)"
std::string deviationLine(const FreqDeviation& d, int32_t correction_hz);
// "-- Vorschlag: /korrektur +10.2" or "" if there is no suggestion
std::string suggestionLine(const FreqDeviation& d, int32_t correction_hz);

}  // namespace bf
