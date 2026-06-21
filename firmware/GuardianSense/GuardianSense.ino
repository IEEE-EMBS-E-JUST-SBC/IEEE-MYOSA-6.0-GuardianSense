/*
 * GuardianSense.ino
 * ------------------
 * Dual-function wearable: real-time fall detection (1D-CNN) and
 * pathological tremor severity assessment (spectral MLP) on the
 * MYOSA ESP32 board.
 *
 * Core 0: sensor acquisition, signal processing, TinyML inference
 * Core 1: Wi-Fi/MQTT, BLE, OLED rendering, actuators
 *
 * IEEE EMBS E-JUST SBC — MYOSA Event 6.0
 */

#include "config.h"
#include "sensors.h"
#include "signal_processing.h"
#include "fall_model.h"
#include "tremor_model.h"
#include "comms.h"
#include "display.h"
#include "actuators.h"

// ── Shared state (protected by mutex) ────────────────────────────────────
SemaphoreHandle_t stateMutex;

struct SharedState {
  bool   fallDetected      = false;
  float  fallConfidence    = 0.0f;
  int    tremorSeverity    = 0;     // 0=None,1=Mild,2=Moderate,3=Severe
  float  tremorFreqHz      = 0.0f;
  float  heartRate         = 0.0f;
  float  spo2              = 0.0f;
  bool   patientAckPending = false;
} g_state;

// ── FreeRTOS task handles ────────────────────────────────────────────────
TaskHandle_t taskAcquisitionHandle;
TaskHandle_t taskInferenceHandle;
TaskHandle_t taskCommsHandle;
TaskHandle_t taskDisplayHandle;

// ── Circular buffer for the 2.5 s sliding window (250 samples @ 100 Hz) ──
static SensorWindow g_window;

// ═════════════════════════════════════════════════════════════════════════
// Core 0 — Task 1: Sensor Acquisition (100 Hz IMU, 25 Hz PPG, 5 Hz baro)
// ═════════════════════════════════════════════════════════════════════════
void taskAcquisition(void *pvParameters) {
  TickType_t lastWake = xTaskGetTickCount();
  uint8_t ppgDivider = 0, baroDivider = 0;

  for (;;) {
    SensorSample s = sensors_readIMU();
    window_push(&g_window, s);

    // MAX30102 sampled at 25 Hz (every 4th IMU tick)
    if (++ppgDivider >= 4) {
      ppgDivider = 0;
      float hr, spo2;
      if (sensors_readHR(&hr, &spo2)) {
        if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
          g_state.heartRate = hr;
          g_state.spo2 = spo2;
          xSemaphoreGive(stateMutex);
        }
      }
    }

    // BMP180 sampled at 5 Hz (every 20th IMU tick)
    if (++baroDivider >= 20) {
      baroDivider = 0;
      sensors_readBaro(); // used for floor-level context, see signal_processing.cpp
    }

    // APDS9960 "I am OK" gesture check (cheap poll, every tick)
    if (sensors_checkGesture()) {
      if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(5)) == pdTRUE) {
        g_state.fallDetected = false;
        g_state.patientAckPending = false;
        xSemaphoreGive(stateMutex);
        comms_publishAck();
      }
    }

    vTaskDelayUntil(&lastWake, pdMS_TO_TICKS(SAMPLE_PERIOD_MS)); // 10 ms -> 100 Hz
  }
}

// ═════════════════════════════════════════════════════════════════════════
// Core 0 — Task 2: Signal Processing + Dual TinyML Inference
// ═════════════════════════════════════════════════════════════════════════
void taskInference(void *pvParameters) {
  for (;;) {
    if (window_isFull(&g_window)) {
      // ── Feature extraction ──────────────────────────────────────────
      FallFeatures   fallFeat   = sp_extractFallFeatures(&g_window);
      TremorFeatures tremFeat   = sp_extractTremorFeatures(&g_window);

      // ── 1D-CNN: fall detection ──────────────────────────────────────
      float fallProb = fallModel_infer(fallFeat.buffer, FALL_FEATURE_LEN);
      bool  isFall   = fallProb >= FALL_DETECTION_THRESHOLD;

      // ── Spectral MLP: tremor severity ───────────────────────────────
      int tremorClass = tremorModel_infer(tremFeat.buffer, TREMOR_FEATURE_LEN);

      if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
        if (isFall && !g_state.fallDetected) {
          g_state.fallDetected = true;
          g_state.patientAckPending = true;
          g_state.fallConfidence = fallProb;
        }
        g_state.tremorSeverity = tremorClass;
        g_state.tremorFreqHz   = tremFeat.dominantFreqHz;
        xSemaphoreGive(stateMutex);
      }

      // 50% overlap: slide window forward by half its length
      window_slide(&g_window);
    }
    vTaskDelay(pdMS_TO_TICKS(25)); // inference cadence ~40 Hz check rate
  }
}

// ═════════════════════════════════════════════════════════════════════════
// Core 1 — Task 3: Communications (Wi-Fi MQTT publish + BLE advertise)
// ═════════════════════════════════════════════════════════════════════════
void taskComms(void *pvParameters) {
  static bool lastFallState = false;
  for (;;) {
    SharedState snapshot;
    if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
      snapshot = g_state;
      xSemaphoreGive(stateMutex);
    }

    if (snapshot.fallDetected && !lastFallState) {
      comms_publishFallAlert(snapshot.fallConfidence, snapshot.heartRate, snapshot.spo2);
      actuators_triggerFallAlarm();
    }
    lastFallState = snapshot.fallDetected;

    comms_publishTelemetry(snapshot.tremorSeverity, snapshot.tremorFreqHz,
                            snapshot.heartRate, snapshot.spo2);
    comms_bleAdvertiseTick();
    actuators_setStatusColor(snapshot.fallDetected, snapshot.tremorSeverity);

    vTaskDelay(pdMS_TO_TICKS(COMMS_PUBLISH_PERIOD_MS)); // e.g. every 250 ms
  }
}

// ═════════════════════════════════════════════════════════════════════════
// Core 1 — Task 4: OLED Display Rendering
// ═════════════════════════════════════════════════════════════════════════
void taskDisplay(void *pvParameters) {
  for (;;) {
    SharedState snapshot;
    if (xSemaphoreTake(stateMutex, pdMS_TO_TICKS(10)) == pdTRUE) {
      snapshot = g_state;
      xSemaphoreGive(stateMutex);
    }
    display_render(snapshot.fallDetected, snapshot.tremorSeverity,
                    snapshot.heartRate, snapshot.spo2);
    vTaskDelay(pdMS_TO_TICKS(DISPLAY_REFRESH_PERIOD_MS)); // e.g. 200 ms
  }
}

// ═════════════════════════════════════════════════════════════════════════
void setup() {
  Serial.begin(115200);
  delay(200);
  Serial.println(F("[GuardianSense] Booting..."));

  stateMutex = xSemaphoreCreateMutex();

  sensors_init();
  window_init(&g_window);
  fallModel_init();
  tremorModel_init();
  display_init();
  actuators_init();
  comms_init();   // Wi-Fi connect, MQTT connect, BLE advertise setup

  // Pin acquisition + inference to Core 0, comms + display to Core 1
  xTaskCreatePinnedToCore(taskAcquisition, "Acquisition", 4096, NULL, 3, &taskAcquisitionHandle, 0);
  xTaskCreatePinnedToCore(taskInference,   "Inference",   8192, NULL, 2, &taskInferenceHandle,   0);
  xTaskCreatePinnedToCore(taskComms,       "Comms",       6144, NULL, 1, &taskCommsHandle,        1);
  xTaskCreatePinnedToCore(taskDisplay,     "Display",     4096, NULL, 1, &taskDisplayHandle,      1);

  Serial.println(F("[GuardianSense] All tasks started."));
}

void loop() {
  // Intentionally empty — all work happens in FreeRTOS tasks above.
  vTaskDelay(pdMS_TO_TICKS(1000));
}
