#pragma once

// ---- WiFi ----
#define WIFI_SSID "iphone(2)"   // change for real hardware
#define WIFI_PASS "Onamkulam1"

// ---- Pins (use ADC1 pins only: 32-39. ADC2 breaks when WiFi is on) ----
#define PIN_VOLTAGE 34            // ZMPT101B output
#define PIN_CURRENT 35            // ACS712 output (through 10k/20k divider!)
#define PIN_RELAY   26

#define RELAY_ACTIVE_LOW 1        // most opto relay modules are active-low

// ---- Calibration ----
// Volts per ADC count. Start with 0.5, then adjust until it matches a multimeter.
#define V_SCALE 0.5f
// ACS712-20A = 100 mV/A at 5V. Through 2/3 divider: 66.7 mV/A at the pin.
// A per count = (3.3/4095) / 0.0667 = 0.01208
#define I_SCALE 0.01208f

// ---- Protection ----
#define OVERCURRENT_DEFAULT_A 5.0f
#define OVERCURRENT_TRIP_COUNT 3  // consecutive bad readings (~1 s) before trip

// ---- Simulation ----
#define SIMULATION_MODE 1         // 1 = synthetic waveforms, 0 = real sensors