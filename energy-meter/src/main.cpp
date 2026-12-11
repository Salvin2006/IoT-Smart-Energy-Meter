#include <Arduino.h>
#include <WiFi.h>
#include <LittleFS.h>
#include <ESPAsyncWebServer.h>
#include <ArduinoJson.h>
#include "PowerSensor.h"
#include "config.h"

PowerSensor sensor(PIN_VOLTAGE, PIN_CURRENT, V_SCALE, I_SCALE);
AsyncWebServer server(80);

struct MeterState {
  PowerReading r;
  double energyWh = 0;
  bool relayOn = true;
  bool tripped = false;
  float limitA = OVERCURRENT_DEFAULT_A;
} state;

SemaphoreHandle_t stateMutex;
QueueHandle_t readingQueue;

#if SIMULATION_MODE
volatile float simAmps = 7.0f;
volatile float simPhi = 25.0f;
#endif

// ---------- Relay ----------
void setRelay(bool on) {
  digitalWrite(PIN_RELAY, (on ^ RELAY_ACTIVE_LOW) ? HIGH : LOW);
  xSemaphoreTake(stateMutex, portMAX_DELAY);
  state.relayOn = on;
  xSemaphoreGive(stateMutex);
}

// ---------- Task: sampling ----------
void sensorTask(void *) {
  uint32_t last = millis();
  for (;;) {
#if SIMULATION_MODE
    sensor.setSimulation(true, 230.0f, state.relayOn ? simAmps : 0.0f, simPhi);
#endif
    PowerReading r;
    sensor.measure(r);

    uint32_t now = millis();
    double dtHours = (now - last) / 3600000.0;
    last = now;

    xSemaphoreTake(stateMutex, portMAX_DELAY);
    state.r = r;
    if (state.relayOn) state.energyWh += r.realPower * dtHours;
    xSemaphoreGive(stateMutex);

    xQueueSend(readingQueue, &r, 0);
    Serial.printf("V=%.1f V  I=%.2f A  P=%.1f W  PF=%.2f\n", r.vrms, r.irms, r.realPower, r.powerFactor);
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// ---------- Task: overcurrent protection ----------
void protectionTask(void *) {
  PowerReading r;
  int strikes = 0;
  for (;;) {
    if (xQueueReceive(readingQueue, &r, portMAX_DELAY) != pdTRUE) continue;

    xSemaphoreTake(stateMutex, portMAX_DELAY);
    float limit = state.limitA;
    bool on = state.relayOn;
    xSemaphoreGive(stateMutex);

    strikes = (on && r.irms > limit) ? strikes + 1 : 0;

    if (strikes >= OVERCURRENT_TRIP_COUNT) {
      setRelay(false);
      xSemaphoreTake(stateMutex, portMAX_DELAY);
      state.tripped = true;
      xSemaphoreGive(stateMutex);
      strikes = 0;
      Serial.println("!! OVERCURRENT TRIP: relay opened");
    }
  }
}

// ---------- Web API ----------
void setupRoutes() {
  server.on("/api/data", HTTP_GET, [](AsyncWebServerRequest *req) {
    JsonDocument doc;
    xSemaphoreTake(stateMutex, portMAX_DELAY);
    doc["voltage"] = state.r.vrms;
    doc["current"] = state.r.irms;
    doc["power"] = state.r.realPower;
    doc["apparent"] = state.r.apparentPower;
    doc["pf"] = state.r.powerFactor;
    doc["energy_kwh"] = state.energyWh / 1000.0;
    doc["relay"] = state.relayOn;
    doc["tripped"] = state.tripped;
    doc["limit"] = state.limitA;
    xSemaphoreGive(stateMutex);
    String out;
    serializeJson(doc, out);
    req->send(200, "application/json", out);
  });

  server.on("/api/relay", HTTP_POST, [](AsyncWebServerRequest *req) {
    if (!req->hasParam("state")) { req->send(400, "text/plain", "missing state"); return; }
    bool on = req->getParam("state")->value() == "on";
    if (on) {
      xSemaphoreTake(stateMutex, portMAX_DELAY);
      state.tripped = false;   // manual ON also clears the trip latch
      xSemaphoreGive(stateMutex);
    }
    setRelay(on);
    req->send(200, "application/json", "{\"ok\":true}");
  });

  server.on("/api/limit", HTTP_POST, [](AsyncWebServerRequest *req) {
    if (!req->hasParam("amps")) { req->send(400, "text/plain", "missing amps"); return; }
    float a = constrain(req->getParam("amps")->value().toFloat(), 0.1f, 20.0f);
    xSemaphoreTake(stateMutex, portMAX_DELAY);
    state.limitA = a;
    xSemaphoreGive(stateMutex);
    req->send(200, "application/json", "{\"ok\":true}");
  });

#if SIMULATION_MODE
  // Change the fake load so you can test the trip: POST /api/sim?amps=7&phi=30
  server.on("/api/sim", HTTP_POST, [](AsyncWebServerRequest *req) {
    if (req->hasParam("amps")) simAmps = req->getParam("amps")->value().toFloat();
    if (req->hasParam("phi"))  simPhi  = req->getParam("phi")->value().toFloat();
    req->send(200, "application/json", "{\"ok\":true}");
  });
#endif

  server.serveStatic("/", LittleFS, "/").setDefaultFile("index.html");
}

// ---------- Setup / loop ----------
void setup() {
  Serial.begin(115200);
  pinMode(PIN_RELAY, OUTPUT);

  stateMutex = xSemaphoreCreateMutex();
  readingQueue = xQueueCreate(4, sizeof(PowerReading));

  setRelay(true);
  sensor.begin();

  if (!LittleFS.begin(true)) Serial.println("LittleFS mount failed");

  WiFi.mode(WIFI_STA);
  WiFi.begin(WIFI_SSID, WIFI_PASS);
  Serial.print("Connecting WiFi");
  uint32_t t0 = millis();
  while (WiFi.status() != WL_CONNECTED && millis() - t0 < 15000) { delay(300); Serial.print("."); }
  Serial.printf("\nIP: %s\n", WiFi.localIP().toString().c_str());

  setupRoutes();
  server.begin();

  xTaskCreatePinnedToCore(sensorTask, "sensor", 6144, NULL, 2, NULL, 1);
  xTaskCreatePinnedToCore(protectionTask, "protect", 4096, NULL, 3, NULL, 1);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}