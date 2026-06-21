/*
 * actuators.h
 * -----------
 * Piezo buzzer + RGB LED status indicator control.
 */
#ifndef ACTUATORS_H
#define ACTUATORS_H

void actuators_init();
void actuators_triggerFallAlarm();
void actuators_setStatusColor(bool fallDetected, int tremorSeverity);

#endif // ACTUATORS_H
