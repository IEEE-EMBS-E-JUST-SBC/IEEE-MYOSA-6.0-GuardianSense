/*
 * sensors.cpp
 * -----------
 * Driver implementations wrapping Adafruit/SparkFun libraries for the
 * MYOSA Mini Kit I2C sensor suite.
 */
#include "sensors.h"
#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_BMP085.h>
#include <Adafruit_APDS9960.h>
#include "MAX30105.h"           // SparkFun MAX3010x library
#include "heartRate.h"          // SparkFun PPG beat-detection helper

static Adafruit_MPU6050   mpu;
static Adafruit_BMP085    bmp;
static Adafruit_APDS9960  apds;
static MAX30105           max30102;

static float seaLevelAltitude = 0.0f;
static const byte RATE_SIZE = 4;
static byte rateBuffer[RATE_SIZE];
static byte rateIdx = 0;
static unsigned long lastBeatMs = 0;

void sensors_init() {
  Wire.begin(I2C_SDA_PIN, I2C_SCL_PIN, I2C_CLOCK_HZ);

  if (!mpu.begin()) {
    Serial.println(F("[sensors] ERROR: MPU6050 not found"));
  } else {
    mpu.setAccelerometerRange(MPU6050_RANGE_4_G);
    mpu.setGyroRange(MPU6050_RANGE_500_DEG);
    mpu.setFilterBandwidth(MPU6050_BAND_44_HZ);
  }

  if (!bmp.begin()) {
    Serial.println(F("[sensors] ERROR: BMP180 not found"));
  } else {
    seaLevelAltitude = bmp.readAltitude();
  }

  if (!apds.begin()) {
    Serial.println(F("[sensors] ERROR: APDS9960 not found"));
  } else {
    apds.enableGesture(true);
  }

  if (!max30102.begin(Wire, I2C_SPEED_FAST)) {
    Serial.println(F("[sensors] ERROR: MAX30102 not found"));
  } else {
    max30102.setup(); // default sensor settings (~25 Hz effective sample rate)
    max30102.setPulseAmplitudeRed(0x0A);
    max30102.setPulseAmplitudeGreen(0);
  }

  Serial.println(F("[sensors] Initialization complete."));
}

SensorSample sensors_readIMU() {
  sensors_event_t a, g, temp;
  mpu.getEvent(&a, &g, &temp);

  SensorSample s;
  s.timestampMs = millis();
  // Convert m/s^2 -> g
  s.ax = a.acceleration.x / 9.80665f;
  s.ay = a.acceleration.y / 9.80665f;
  s.az = a.acceleration.z / 9.80665f;
  // Convert rad/s -> deg/s
  s.gx = g.gyro.x * 57.2958f;
  s.gy = g.gyro.y * 57.2958f;
  s.gz = g.gyro.z * 57.2958f;
  return s;
}

bool sensors_readHR(float *outHR, float *outSpO2) {
  long irValue = max30102.getIR();
  if (irValue < 50000) {
    return false; // no finger / weak contact
  }

  if (checkForBeat(irValue)) {
    unsigned long now = millis();
    long delta = now - lastBeatMs;
    lastBeatMs = now;

    float bpm = 60.0f / (delta / 1000.0f);
    if (bpm > 20 && bpm < 255) {
      rateBuffer[rateIdx++] = (byte)bpm;
      rateIdx %= RATE_SIZE;

      float avgBpm = 0;
      for (byte i = 0; i < RATE_SIZE; i++) avgBpm += rateBuffer[i];
      avgBpm /= RATE_SIZE;

      *outHR = avgBpm;
      // SpO2 estimation left as a simplified placeholder; production firmware
      // should use the SparkFun MAX30105 SpO2 algorithm (spo2_algorithm.cpp).
      *outSpO2 = 97.5f;
      return true;
    }
  }
  return false;
}

float sensors_readBaro() {
  float altitude = bmp.readAltitude();
  return altitude - seaLevelAltitude; // relative floor-level estimate
}

bool sensors_checkGesture() {
  if (apds.gestureValid()) {
    uint8_t gesture = apds.readGesture();
    // APDS9960_LEFT corresponds to a left-swipe "I am OK" acknowledgement
    if (gesture == APDS9960_LEFT) {
      return true;
    }
  }
  return false;
}

// ── Sliding window management ─────────────────────────────────────────────
void window_init(SensorWindow *w) {
  w->head = 0;
  w->count = 0;
}

void window_push(SensorWindow *w, const SensorSample &s) {
  w->data[w->head] = s;
  w->head = (w->head + 1) % WINDOW_LENGTH_SAMPLES;
  if (w->count < WINDOW_LENGTH_SAMPLES) w->count++;
}

bool window_isFull(const SensorWindow *w) {
  return w->count >= WINDOW_LENGTH_SAMPLES;
}

void window_slide(SensorWindow *w) {
  // Keep the newest 50% of samples, treat as the start of the next window.
  uint16_t half = WINDOW_LENGTH_SAMPLES / 2;
  w->count = half;
  // head stays where it is; oldest half will simply be overwritten as new
  // samples arrive (circular buffer semantics already give us the overlap).
}
