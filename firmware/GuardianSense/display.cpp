/*
 * display.cpp
 * -----------
 * Renders system status to the onboard 128x64 SSD1306 OLED.
 */
#include "display.h"
#include "config.h"
#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <WiFi.h>

static Adafruit_SSD1306 oled(OLED_WIDTH, OLED_HEIGHT, &Wire, OLED_RESET_PIN);

static const char *kSeverityLabels[] = {"None", "Mild", "Moderate", "Severe"};

void display_init() {
  if (!oled.begin(SSD1306_SWITCHCAPVCC, OLED_I2C_ADDR)) {
    Serial.println(F("[display] ERROR: SSD1306 not found"));
    return;
  }
  oled.clearDisplay();
  oled.setTextColor(SSD1306_WHITE);
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  oled.println(F("GuardianSense"));
  oled.println(F("Initializing..."));
  oled.display();
}

void display_render(bool fallDetected, int tremorSeverity, float heartRate, float spo2) {
  oled.clearDisplay();

  // ── Header ────────────────────────────────────────────────────────────
  oled.setTextSize(1);
  oled.setCursor(0, 0);
  if (fallDetected) {
    oled.setTextSize(1);
    oled.println(F("*** FALL DETECTED ***"));
  } else {
    oled.println(F("GuardianSense -- OK"));
  }

  // ── Tremor severity bar graph ───────────────────────────────────────────
  int sev = constrain(tremorSeverity, 0, 3);
  oled.setCursor(0, 14);
  oled.print(F("Tremor: "));
  oled.println(kSeverityLabels[sev]);

  int barMaxWidth = OLED_WIDTH - 4;
  int barWidth = (barMaxWidth * (sev + 1)) / 4;
  oled.drawRect(2, 24, barMaxWidth, 8, SSD1306_WHITE);
  oled.fillRect(2, 24, barWidth, 8, SSD1306_WHITE);

  // ── Heart rate / SpO2 ─────────────────────────────────────────────────
  oled.setCursor(0, 40);
  oled.print(F("HR: "));
  oled.print((int)heartRate);
  oled.print(F(" bpm  SpO2: "));
  oled.print((int)spo2);
  oled.println(F("%"));

  // ── Footer status ────────────────────────────────────────────────────
  oled.setCursor(0, 56);
  oled.print(F("Wi-Fi: "));
  oled.println(WiFi.status() == WL_CONNECTED ? F("OK") : F("--"));

  oled.display();
}
