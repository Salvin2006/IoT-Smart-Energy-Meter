#pragma once

#define PIN_CURRENT 35     // ACS712 output (via divider), ADC1 pin
#define PIN_BUZZER  25
#define PIN_LED     2
#define SINGLE_BOARD_TEST 1    // 1 = fake the supply node locally (no ESP-NOW, no WiFi)
#define FAKE_SUPPLY_A 1.5f     // what the "supply end" reads

#define I_SCALE 0.01208f   // A per ADC count (ACS712-20A through 2/3 divider)

// ESP-NOW and the load node's SoftAP must share this channel
#define WIFI_CHANNEL 1
#define AP_SSID "TheftGuard"
#define AP_PASS "theft1234"

// Paste the LOAD node's MAC here (printed on its serial monitor at boot)
#define LOAD_NODE_MAC { 0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF }

// Detection
#define THEFT_ABS_A        0.30f   // minimum difference to care about
#define THEFT_PCT          0.10f   // or 10% of supply current, whichever is larger
#define THEFT_CONFIRM_COUNT 3      // consecutive 1 s checks before alarm
#define SUPPLY_STALE_MS    5000    // no packet for this long = supply node offline

#define SIMULATION_MODE 1