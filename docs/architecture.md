# System Architecture

GuardianSense's signal flow is partitioned into four horizontal layers, mapped onto the
MYOSA ESP32's dual-core architecture:

```
SENSORS                  MYOSA ESP32 CORE (TFLite Micro, Dual-Core)                OUTPUT
─────────                ──────────────────────────────────────────                ──────
MPU6050 ──┐                                                                 ┌─► OLED
(Accel+Gyro,100Hz)        ┌────────────────┐     ┌──────────────┐          │    (bar graph, HR, status)
           ├──► Data ────►│ Data            │────►│  1D-CNN       │────────┤
BMP180 ────┤    Acq.      │ Acquisition     │     │  Fall         │        ├─► Buzzer + LED
(Baro,5Hz)                │ (circular buf.) │     │  Detector     │        │    (alarm, colour status)
           │              └────────┬────────┘     │ INT8,<60KB    │        │
APDS9960 ──┤                       │              │ <15ms         │        ├─► Wi-Fi MQTT
(Gesture)                ┌────────▼────────┐     └──────────────┘        │    (Node-RED dashboard)
           │              │ Signal           │                            │
MAX30102 ──┘              │ Processing       │     ┌──────────────┐        └─► BLE
(HR/SpO2,25Hz)             │ ‖a‖, jerk, FFT   │────►│ Spectral MLP  │             (fallback telemetry)
                           └────────┬────────┘     │ Tremor        │
                           ┌────────▼────────┐     │ Classifier    │
                           │ Feature          │────►│ None/Mild/    │
                           │ Extraction       │     │ Mod/Severe    │
                           └─────────────────┘     └──────────────┘

         Core 0: Acquisition, Signal Processing, TinyML Inference
         Core 1: Wi-Fi MQTT, BLE, OLED rendering, actuators
```

## Layer Breakdown

### Layer 1 — Data Acquisition (Core 0)
- MPU6050 sampled at 100 Hz via I²C in a dedicated FreeRTOS task.
- Circular buffer holds a 2.5 s sliding window (250 samples, 50% overlap).
- MAX30102 PPG sampled at 25 Hz on a lower-priority task.
- BMP180 polled at 5 Hz for floor-level context.

### Layer 2 — Signal Processing (Core 0)
- Resultant acceleration magnitude: `‖a‖ = sqrt(ax² + ay² + az²)`
- Kinematic jerk: `J = Δ‖a‖ / Δt` (sensitive fall-discriminating feature)
- 256-point FFT on gyroscope Z-axis → dominant tremor frequency + spectral
  power in the 3–12 Hz clinical band.

### Layer 3 — TinyML Inference (Core 0)
- **Fall Detector**: 1D-CNN (3 conv layers + GAP + dense head), INT8 quantized,
  <60 KB flash, <15 ms per-window latency. Trained on SisFall + MobiAct.
- **Tremor Classifier**: shallow MLP on 8 FFT-derived spectral features
  (peak frequency, band power, entropy, centroid, spread, band ratio, 2
  harmonic ratios) → 4-class severity output.

### Layer 4 — Communication & Output (Core 1)
- Confirmed falls publish a structured JSON MQTT alert to Node-RED, end-to-end
  latency <500 ms.
- BLE advertisement provides connectivity fallback in Wi-Fi-free home settings.
- APDS9960 swipe gesture sends an "I am OK" acknowledgement, suppressing escalation.
- OLED renders a live tremor bar graph, HR, and system status (128×64 px).

## Concurrency Model

| Core | Tasks | Priority |
|---|---|---|
| Core 0 | `taskAcquisition` (sensor sampling) | High (3) |
| Core 0 | `taskInference` (signal processing + dual TinyML) | Medium (2) |
| Core 1 | `taskComms` (Wi-Fi/MQTT/BLE) | Low (1) |
| Core 1 | `taskDisplay` (OLED rendering) | Low (1) |

Shared state between cores is protected by a single FreeRTOS mutex
(`stateMutex`) guarding the `SharedState` struct defined in `GuardianSense.ino`.
