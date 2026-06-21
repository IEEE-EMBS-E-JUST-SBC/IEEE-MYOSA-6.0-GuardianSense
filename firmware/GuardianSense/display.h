/*
 * display.h
 * ---------
 * OLED (SSD1306, 128x64, I2C) rendering: tremor severity bar graph,
 * live HR, and system/fall-alert status.
 */
#ifndef DISPLAY_H
#define DISPLAY_H

void display_init();
void display_render(bool fallDetected, int tremorSeverity, float heartRate, float spo2);

#endif // DISPLAY_H
