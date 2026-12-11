#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "PowerSensor.h"
#include "config.h"
#include "packet.h"

PowerSensor sensor(-1, PIN_CURRENT, 0, I_SCALE);
AsyncWebServer server(80);

// Latest packet from supply node
portMUX_TYPE rxMux = portMUX_INITIALIZER_UNLOCKED;
volatile float rxSupplyA = 0;
volatile uint32_t rxSeq = 0;
volatile uint32_t rxTimeMs = 0;
volatile bool rxAny = false;

// Shared status for dashboard
volatile float loadA = 0, supplyA = 0, diffA = 0;
volatile int strikes = 0;
volatile bool theft = false, supplyOffline = false;
volatile uint32_t lastAlertMs = 0;

#if SIMULATION_MODE
volatile float simLoadA = 1.5f;   // set lower than supply to fake a tap
#endif

void onRecv(const uint8_t *mac, const uint8_t *data, int len) {
  if (len != sizeof(SupplyPacket)) return;
  SupplyPacket p;
  memcpy(&p, data, sizeof(p));
  portENTER_CRITICAL(&rxMux);
  rxSupplyA = p.supplyCurrent;
  rxSeq = p.seq;
  rxTimeMs = millis();
  rxAny = true;
  portEXIT_CRITICAL(&rxMux);
}

void setAlarm(bool on) {
  digitalWrite(PIN_BUZZER, on ? HIGH : LOW);
  digitalWrite(PIN_LED, on ? HIGH : LOW);
}

void setup() {
  Serial.begin(115200);
  pinMode(PIN_BUZZER, OUTPUT);
  pinMode(PIN_LED, OUTPUT);
  setAlarm(false);
  sensor.begin();

#if !SINGLE_BOARD_TEST
  LittleFS.begin(true);

  WiFi.mode(WIFI_AP_STA);
  WiFi.softAP(AP_SSID, AP_PASS, WIFI_CHANNEL);
  Serial.printf("Load node MAC: %s\r\n", WiFi.macAddress().c_str());   // copy into config.h on supply node
  Serial.printf("Dashboard: http://%s\r\n", WiFi.softAPIP().toString().c_str());

  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW init failed"); while (true) delay(1000); }
  esp_now_register_recv_cb(onRecv);

  server.on("/api/data", HTTP_GET, [](AsyncWebServerRequest *req) {
    JsonDocument doc;
    doc["supply"] = supplyA;
    doc["load"] = loadA;
    doc["diff"] = diffA;
    doc["theft"] = theft;
    doc["offline"] = supplyOffline;
    doc["strikes"] = strikes;
    doc["last_alert_s_ago"] = lastAlertMs ? (millis() - lastAlertMs) / 1000 : -1;
    String out;
    serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  server.on("/api/ack", HTTP_POST, [](AsyncWebServerRequest *req) {   // silence alarm
    theft = false; strikes = 0; setAlarm(false);
    req->send(200, "application/json", "{\"ok\":true}");
  });

#if SIMULATION_MODE
  server.on("/api/sim", HTTP_POST, [](AsyncWebServerRequest *req) {   // POST /api/sim?amps=1.0
    if (req->hasParam("amps")) simLoadA = req->getParam("amps")->value().toFloat();
    req->send(200, "application/json", "{\"ok\":true}");
  });
#endif

  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
  server.begin();
#else
  Serial.println("SINGLE_BOARD_TEST: supply end is faked locally.");
  Serial.println("Serial commands: t = tap (load drops), n = normal, a = acknowledge alarm");
#endif
}

void loop() {
#if SIMULATION_MODE
  while (Serial.available()) {
    char c = Serial.read();
    if (c == 't') { simLoadA = 0.8f; Serial.println(">> TAP simulated: load end now 0.8 A\r"); }
    if (c == 'n') { simLoadA = 1.5f; Serial.println(">> Normal: load end 1.5 A\r"); }
    if (c == 'a') { theft = false; strikes = 0; setAlarm(false); Serial.println(">> Alarm acknowledged\r"); }
  }
  sensor.setSimulation(true, 0, simLoadA, 0);
#endif

  PowerReading r;
  sensor.measure(r);                       // ~200 ms
  loadA = r.irms;

#if SINGLE_BOARD_TEST
  float sA = FAKE_SUPPLY_A; uint32_t tMs = millis(); bool any = true;
#else
  float sA; uint32_t tMs; bool any;
  portENTER_CRITICAL(&rxMux);
  sA = rxSupplyA; tMs = rxTimeMs; any = rxAny;
  portEXIT_CRITICAL(&rxMux);
#endif

  supplyOffline = !any || (millis() - tMs > SUPPLY_STALE_MS);

  if (!supplyOffline) {
    supplyA = sA;
    diffA = sA - loadA;
    float threshold = max(THEFT_ABS_A, THEFT_PCT * sA);
    strikes = (diffA > threshold) ? strikes + 1 : 0;

    if (strikes >= THEFT_CONFIRM_COUNT && !theft) {
      theft = true;
      lastAlertMs = millis();
      Serial.printf("!! POSSIBLE POWER THEFT: supply=%.2f A load=%.2f A diff=%.2f A\r\n", sA, loadA, diffA);
    }
  } else {
    strikes = 0;
  }

  // Alarm on theft (latched until acked) or supply link lost (possible tampering)
  setAlarm(theft || supplyOffline);

  Serial.printf("supply=%.2f load=%.2f diff=%.2f strikes=%d%s\r\n",
                (float)supplyA, (float)loadA, (float)diffA, (int)strikes, supplyOffline ? " [SUPPLY OFFLINE]" : "");
  delay(800);
}