/*
 * comms.h
 * -------
 * Wi-Fi, MQTT, and BLE advertisement layer.
 */
#ifndef COMMS_H
#define COMMS_H

void comms_init();
void comms_publishFallAlert(float confidence, float heartRate, float spo2);
void comms_publishTelemetry(int tremorSeverity, float tremorFreqHz, float heartRate, float spo2);
void comms_publishAck();
void comms_bleAdvertiseTick();

#endif // COMMS_H
