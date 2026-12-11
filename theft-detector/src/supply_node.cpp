#include <Arduino.h>
#include <WiFi.h>
#include <esp_now.h>
#include <esp_wifi.h>
#include "PowerSensor.h"
#include "config.h"
#include "packet.h"

PowerSensor sensor(-1, PIN_CURRENT, 0, I_SCALE);   // current only
uint8_t loadMac[6] = LOAD_NODE_MAC;
uint32_t seq = 0;

void setup() {
  Serial.begin(115200);
  sensor.begin();

#if SIMULATION_MODE
  sensor.setSimulation(true, 0, 1.5f, 0);   // fake 1.5 A at the supply end
#endif

  WiFi.mode(WIFI_STA);
  WiFi.disconnect();
  esp_wifi_set_channel(WIFI_CHANNEL, WIFI_SECOND_CHAN_NONE);
  Serial.printf("Supply node MAC: %s\n", WiFi.macAddress().c_str());

  if (esp_now_init() != ESP_OK) { Serial.println("ESP-NOW init failed"); while (true) delay(1000); }

  esp_now_peer_info_t peer = {};
  memcpy(peer.peer_addr, loadMac, 6);
  peer.channel = WIFI_CHANNEL;
  peer.encrypt = false;
  if (esp_now_add_peer(&peer) != ESP_OK) Serial.println("Failed to add peer");
}

void loop() {
  PowerReading r;
  sensor.measure(r);                 // ~200 ms

  SupplyPacket pkt = { seq++, r.irms };
  esp_err_t res = esp_now_send(loadMac, (uint8_t *)&pkt, sizeof(pkt));
  Serial.printf("seq=%lu supply=%.2f A send=%s\n", pkt.seq, pkt.supplyCurrent, res == ESP_OK ? "ok" : "fail");

  delay(800);                        // ~1 packet per second
}