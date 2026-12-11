#pragma once
#include <Arduino.h>

struct PowerReading {
  float vrms = 0;
  float irms = 0;
  float realPower = 0;      // W
  float apparentPower = 0;  // VA
  float powerFactor = 0;    // 0..1
};

class PowerSensor {
public:
  // vPin = -1 -> current-only mode (used by theft detector nodes)
  // vScale = volts per ADC count, iScale = amps per ADC count
  PowerSensor(int vPin, int iPin, float vScale, float iScale);

  void begin();
  bool measure(PowerReading &r);  // blocks ~200 ms (10 mains cycles)

  // Synthetic sine waves instead of ADC reads (for Wokwi / bench testing)
  void setSimulation(bool on, float vrms = 230.0f, float irms = 1.0f, float phiDeg = 20.0f);

private:
  int vPin_, iPin_;
  float vScale_, iScale_;
  bool sim_ = false;
  float simV_ = 230, simI_ = 1, simPhi_ = 20;
};