/*
 * sensors.h
 * ---------
 * Unified driver interface for the MYOSA Mini Kit I2C sensors:
 * MPU6050 (IMU), BMP180 (barometric), APDS9960 (gesture), MAX30102 (HR/SpO2).
 */
#ifndef SENSORS_H
#define SENSORS_H

#include <Arduino.h>
#include "config.h"

// ── Single timestamped IMU sample ─────────────────────────────────────────
struct SensorSample {
  uint32_t timestampMs;
  float ax, ay, az;   // accelerometer, g
  float gx, gy, gz;   // gyroscope, deg/s
};

// ── Fixed-size circular window of IMU samples (2.5 s @ 100 Hz = 250) ─────
struct SensorWindow {
  SensorSample data[WINDOW_LENGTH_SAMPLES];
  uint16_t head;
  uint16_t count;
};

// ── Lifecycle ──────────────────────────────────────────────────────────────
void sensors_init();

// ── Acquisition ────────────────────────────────────────────────────────────
SensorSample sensors_readIMU();
bool         sensors_readHR(float *outHR, float *outSpO2);
float        sensors_readBaro();          // returns altitude estimate (m)
bool         sensors_checkGesture();       // true on "swipe" (I am OK ack)

// ── Window management ──────────────────────────────────────────────────────
void window_init(SensorWindow *w);
void window_push(SensorWindow *w, const SensorSample &s);
bool window_isFull(const SensorWindow *w);
void window_slide(SensorWindow *w); // discard oldest 50%, keep newest 50%

#endif // SENSORS_H
