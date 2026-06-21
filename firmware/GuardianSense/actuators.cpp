/*
 * actuators.cpp
 * -------------
 * Drives the piezo buzzer (audible fall alarm) and RGB LED
 * (colour-coded status: green=nominal, red=fall, amber=tremor).
 */
#include "actuators.h"
#include "config.h"
#include <Arduino.h>

static void setRGB(uint8_t r, uint8_t g, uint8_t b) {
  analogWrite(RGB_LED_R_PIN, r);
  analogWrite(RGB_LED_G_PIN, g);
  analogWrite(RGB_LED_B_PIN, b);
}

void actuators_init() {
  pinMode(BUZZER_PIN, OUTPUT);
  pinMode(RGB_LED_R_PIN, OUTPUT);
  pinMode(RGB_LED_G_PIN, OUTPUT);
  pinMode(RGB_LED_B_PIN, OUTPUT);
  setRGB(0, 255, 0); // boot state: nominal green
  digitalWrite(BUZZER_PIN, LOW);
}

void actuators_triggerFallAlarm() {
  // Three short bursts — audible but not continuously alarming.
  for (int i = 0; i < 3; i++) {
    digitalWrite(BUZZER_PIN, HIGH);
    delay(150);
    digitalWrite(BUZZER_PIN, LOW);
    delay(100);
  }
}

void actuators_setStatusColor(bool fallDetected, int tremorSeverity) {
  if (fallDetected) {
    setRGB(255, 0, 0); // red: fall alert
    return;
  }

  switch (constrain(tremorSeverity, 0, 3)) {
    case 0: setRGB(0, 255, 0);   break; // None      -> green
    case 1: setRGB(255, 200, 0); break; // Mild      -> light amber
    case 2: setRGB(255, 120, 0); break; // Moderate  -> amber
    case 3: setRGB(255, 60, 0);  break; // Severe    -> deep amber/red
  }
}
