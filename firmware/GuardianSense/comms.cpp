/*
 * comms.cpp
 * ---------
 * Wi-Fi MQTT publishing (primary, clinical-facility) + BLE advertisement
 * (fallback, home-use without a router).
 */
#include "comms.h"
#include "config.h"
#include <WiFi.h>
#include <PubSubClient.h>
#include <BLEDevice.h>
#include <BLEServer.h>
#include <BLEUtils.h>
#include <BLEAdvertising.h>
#include <ArduinoJson.h>

static WiFiClient wifiClient;
static PubSubClient mqttClient(wifiClient);
static BLEAdvertising *bleAdvertising = nullptr;

static void connectWiFi() {
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print(F("[comms] Connecting to Wi-Fi"));
  uint8_t attempts = 0;
  while (WiFi.status() != WL_CONNECTED && attempts < 40) {
    delay(250);
    Serial.print(".");
    attempts++;
  }
  if (WiFi.status() == WL_CONNECTED) {
    Serial.println(F(" connected."));
  } else {
    Serial.println(F(" FAILED — will retry / fall back to BLE."));
  }
}

static void connectMQTT() {
  mqttClient.setServer(MQTT_BROKER_HOST, MQTT_BROKER_PORT);
  if (mqttClient.connect(MQTT_CLIENT_ID)) {
    Serial.println(F("[comms] MQTT broker connected."));
  } else {
    Serial.println(F("[comms] MQTT connection failed."));
  }
}

static void initBLE() {
  BLEDevice::init(BLE_DEVICE_NAME);
  BLEServer *server = BLEDevice::createServer();
  bleAdvertising = server->getAdvertising();
  bleAdvertising->start();
  Serial.println(F("[comms] BLE advertising started (fallback channel)."));
}

void comms_init() {
  connectWiFi();
  if (WiFi.status() == WL_CONNECTED) connectMQTT();
  initBLE();
}

static void ensureConnected() {
  if (WiFi.status() != WL_CONNECTED) {
    connectWiFi();
  }
  if (WiFi.status() == WL_CONNECTED && !mqttClient.connected()) {
    connectMQTT();
  }
  if (mqttClient.connected()) {
    mqttClient.loop();
  }
}

void comms_publishFallAlert(float confidence, float heartRate, float spo2) {
  ensureConnected();

  StaticJsonDocument<256> doc;
  doc["event"]      = "fall_detected";
  doc["confidence"] = confidence;
  doc["heart_rate"] = heartRate;
  doc["spo2"]       = spo2;
  doc["timestamp"]  = millis();
  doc["device_id"]  = MQTT_CLIENT_ID;

  char payload[256];
  size_t n = serializeJson(doc, payload);

  if (mqttClient.connected()) {
    mqttClient.publish(MQTT_TOPIC_ALERTS, payload, n);
    Serial.println(F("[comms] Fall alert published via MQTT."));
  } else {
    Serial.println(F("[comms] MQTT unavailable — alert relies on BLE/local actuators only."));
  }
}

void comms_publishTelemetry(int tremorSeverity, float tremorFreqHz, float heartRate, float spo2) {
  ensureConnected();
  if (!mqttClient.connected()) return;

  static const char *severityLabels[] = {"None", "Mild", "Moderate", "Severe"};

  StaticJsonDocument<256> doc;
  doc["event"]           = "telemetry";
  doc["tremor_severity"] = severityLabels[constrain(tremorSeverity, 0, 3)];
  doc["tremor_freq_hz"]  = tremorFreqHz;
  doc["heart_rate"]      = heartRate;
  doc["spo2"]            = spo2;
  doc["timestamp"]       = millis();
  doc["device_id"]       = MQTT_CLIENT_ID;

  char payload[256];
  size_t n = serializeJson(doc, payload);
  mqttClient.publish(MQTT_TOPIC_TELEM, payload, n);
}

void comms_publishAck() {
  ensureConnected();
  if (!mqttClient.connected()) return;

  StaticJsonDocument<128> doc;
  doc["event"]     = "patient_ack";
  doc["timestamp"] = millis();
  doc["device_id"] = MQTT_CLIENT_ID;

  char payload[128];
  size_t n = serializeJson(doc, payload);
  mqttClient.publish(MQTT_TOPIC_ACK, payload, n);
  Serial.println(F("[comms] Patient 'I am OK' acknowledgement published."));
}

void comms_bleAdvertiseTick() {
  // BLE advertisement payload is static (device name/UUID); this hook is
  // reserved for future use (e.g. periodic manufacturer-data refresh).
  (void)bleAdvertising;
}
