#include "bf_freq.h"
#include <math.h>
#include <cmath>
#include <stdio.h>

namespace bf {

int32_t khzToHz(double khz) {
  return (int32_t)lround(khz * 1000.0);
}

bool correctionInRange(int32_t hz) {
  return hz >= -FREQ_CORRECTION_MAX_HZ && hz <= FREQ_CORRECTION_MAX_HZ;
}

bool parseCorrectionKhz(const std::string& text, int32_t& hz) {
  // Own parser: no locale, accepts both '.' and ',' as decimal mark
  size_t i = 0, n = text.size();
  while (i < n && text[i] == ' ') i++;
  bool neg = false;
  if (i < n && (text[i] == '+' || text[i] == '-')) {
    neg = text[i] == '-';
    i++;
  }
  double value = 0, scale = 0;   // scale 0 = before the decimal mark
  int digits = 0;
  bool mark = false;
  for (; i < n; i++) {
    char c = text[i];
    if (c >= '0' && c <= '9') {
      if (digits >= 9) return false;   // nonsense length
      digits++;
      if (!mark) value = value * 10 + (c - '0');
      else { scale /= 10; value += (c - '0') * scale; }
    } else if ((c == '.' || c == ',') && !mark) {
      mark = true;
      scale = 1;
    } else {
      break;
    }
  }
  if (digits == 0) return false;
  // optional unit
  while (i < n && text[i] == ' ') i++;
  if (i < n) {
    std::string unit = text.substr(i);
    while (!unit.empty() && unit.back() == ' ') unit.pop_back();
    for (auto& c : unit) if (c >= 'A' && c <= 'Z') c = (char)(c + 32);
    if (unit != "khz") return false;
  }
  int32_t v = khzToHz(neg ? -value : value);
  if (!correctionInRange(v)) return false;
  hz = v;
  return true;
}

double tunedFreqMHz(double nominal_mhz, int32_t correction_hz) {
  return nominal_mhz + correction_hz / 1e6;
}

bool freqInBand(double mhz) {
  return mhz >= FREQ_BAND_LOW_MHZ && mhz <= FREQ_BAND_HIGH_MHZ;
}

bool tunedInBand(double nominal_mhz, int32_t correction_hz) {
  return correctionInRange(correction_hz) && freqInBand(nominal_mhz) &&
         freqInBand(tunedFreqMHz(nominal_mhz, correction_hz));
}

std::string formatKhz(double khz) {
  long tenths = lround(khz * 10.0);
  char buf[24];
  if (tenths == 0) return "0.0";
  long a = tenths < 0 ? -tenths : tenths;
  snprintf(buf, sizeof(buf), "%c%ld.%ld", tenths < 0 ? '-' : '+', a / 10, a % 10);
  return buf;
}

std::string formatCorrection(int32_t hz) {
  return formatKhz(hz / 1000.0);
}

float deviationFromSx127xFeiHz(float fei_hz) {
  return -fei_hz / 1000.0f;   // see the comment in bf_freq.h
}

// ---------------------------------------------------------------------------
void FreqDeviation::add(float dev_khz, DevSource src) {
  if (src == DevSource::UNKNOWN || !std::isfinite(dev_khz)) return;
  Group& g = (src == DevSource::NETWORK) ? _net : _house;
  g.v[g.next] = dev_khz;
  g.next = (g.next + 1) % SIZE;
  if (g.n < SIZE) g.n++;
}

void FreqDeviation::clear() {
  _net = Group();
  _house = Group();
}

const FreqDeviation::Group* FreqDeviation::group(DevSource src) const {
  if (src == DevSource::NETWORK) return &_net;
  if (src == DevSource::HOUSE) return &_house;
  return nullptr;
}

size_t FreqDeviation::count(DevSource src) const {
  const Group* g = group(src);
  return g ? g->n : 0;
}

float FreqDeviation::mean(DevSource src) const {
  const Group* g = group(src);
  if (g == nullptr || g->n == 0) return 0;
  double sum = 0;
  for (size_t i = 0; i < g->n; i++) sum += g->v[i];
  return (float)(sum / g->n);
}

bool FreqDeviation::suggestion(int32_t current_hz, int32_t& new_hz) const {
  if (count(DevSource::NETWORK) < SUGGEST_MIN_COUNT) return false;
  float m = mean(DevSource::NETWORK);
  if (fabsf(m) < SUGGEST_MIN_KHZ) return false;
  // round to 0.1 kHz: more is not measurable and only looks precise
  int32_t v = (int32_t)lround((current_hz + m * 1000.0) / 100.0) * 100;
  if (!correctionInRange(v)) return false;
  new_hz = v;
  return true;
}

static std::string groupText(const FreqDeviation& d, DevSource src) {
  size_t n = d.count(src);
  if (n == 0) return "noch keine Pakete";
  return formatKhz(d.mean(src)) + " kHz (" + std::to_string(n) + (n == 1 ? " Paket)" : " Pakete)");
}

std::string deviationLine(const FreqDeviation& d, int32_t correction_hz) {
  return "-- Frequenzabweichung (Sender minus eigene Frequenz, Mittel der letzten " +
         std::to_string(FreqDeviation::SIZE) + ", Korrektur " + formatCorrection(correction_hz) +
         " kHz): Netz " + groupText(d, DevSource::NETWORK) + ", eigene Häuser direkt " +
         groupText(d, DevSource::HOUSE);
}

std::string suggestionLine(const FreqDeviation& d, int32_t correction_hz) {
  int32_t v = 0;
  if (!d.suggestion(correction_hz, v)) return "";
  return "-- Vorschlag: /korrektur " + formatCorrection(v);
}

}  // namespace bf
