#include "PowerSensor.h"
#include <math.h>

static const int      N_SAMPLES = 800;   // 800 x 250 us = 200 ms = 10 cycles @ 50 Hz
static const uint32_t SAMPLE_US = 250;
static const float    MAINS_HZ  = 50.0f;
static const float    I_NOISE_FLOOR = 0.05f;  // amps, below this we report 0

static int16_t vBuf[N_SAMPLES];
static int16_t iBuf[N_SAMPLES];

PowerSensor::PowerSensor(int vPin, int iPin, float vScale, float iScale)
  : vPin_(vPin), iPin_(iPin), vScale_(vScale), iScale_(iScale) {}

void PowerSensor::begin() {
  analogReadResolution(12);
  if (vPin_ >= 0) { pinMode(vPin_, INPUT); analogSetPinAttenuation(vPin_, ADC_11db); }
  pinMode(iPin_, INPUT);
  analogSetPinAttenuation(iPin_, ADC_11db);
}

void PowerSensor::setSimulation(bool on, float vrms, float irms, float phiDeg) {
  sim_ = on; simV_ = vrms; simI_ = irms; simPhi_ = phiDeg;
}

bool PowerSensor::measure(PowerReading &r) {
  const bool hasV = (vPin_ >= 0);

  if (sim_) {
    float vpk = simV_ * 1.41421356f / vScale_;
    float ipk = simI_ * 1.41421356f / iScale_;
    float phi = simPhi_ * PI / 180.0f;
    for (int n = 0; n < N_SAMPLES; n++) {
      float w = 2.0f * PI * MAINS_HZ * (n * SAMPLE_US * 1e-6f);
      vBuf[n] = hasV ? (int16_t)(2048 + vpk * sinf(w) + random(-4, 5)) : 2048;
      iBuf[n] = (int16_t)(2048 + ipk * sinf(w - phi) + random(-4, 5));
    }
  } else {
    uint32_t next = micros();
    for (int n = 0; n < N_SAMPLES; n++) {
      while ((int32_t)(micros() - next) < 0) {}
      next += SAMPLE_US;
      vBuf[n] = hasV ? analogRead(vPin_) : 2048;
      iBuf[n] = analogRead(iPin_);
    }
  }

  // Remove DC offset by averaging (no hardcoded midpoint)
  double vMean = 0, iMean = 0;
  for (int n = 0; n < N_SAMPLES; n++) { vMean += vBuf[n]; iMean += iBuf[n]; }
  vMean /= N_SAMPLES; iMean /= N_SAMPLES;

  double vv = 0, ii = 0, pp = 0;
  for (int n = 0; n < N_SAMPLES; n++) {
    double v = (vBuf[n] - vMean) * vScale_;
    double i = (iBuf[n] - iMean) * iScale_;
    vv += v * v; ii += i * i; pp += v * i;
  }

  r.vrms = hasV ? sqrt(vv / N_SAMPLES) : 0;
  r.irms = sqrt(ii / N_SAMPLES);
  if (r.irms < I_NOISE_FLOOR) {
    r.irms = 0; r.realPower = 0; r.apparentPower = 0; r.powerFactor = 0;
    return true;
  }
  r.realPower = fabs(pp / N_SAMPLES);
  r.apparentPower = r.vrms * r.irms;
  r.powerFactor = (hasV && r.apparentPower > 1.0f) ? constrain(r.realPower / r.apparentPower, 0.0f, 1.0f) : 0;
  return true;
}