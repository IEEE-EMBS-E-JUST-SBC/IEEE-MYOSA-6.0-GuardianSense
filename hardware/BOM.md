# Hardware: Bill of Materials & Wiring Notes

## Bill of Materials

| Component | Interface | Role | Source | Approx. Cost |
|---|---|---|---|---|
| MYOSA Motherboard (ESP32, dual-core, 240 MHz, 520 KB SRAM) | — | Compute, comms, display hub | MYOSA Mini Kit | Kit |
| MPU6050 (Accelerometer + Gyroscope) | I²C | Fall detection + tremor characterisation, 100 Hz | MYOSA Mini Kit | Kit |
| APDS9960 (Gesture/Proximity/Ambient Light) | I²C | "I am OK" swipe ack; adaptive thresholding | MYOSA Mini Kit | Kit |
| BMP180 (Barometric Pressure) | I²C | Floor-level/altitude context, reduces false positives | MYOSA Mini Kit | Kit |
| OLED SSD1306 128×64 | I²C | Local display: tremor bar graph, HR, status | MYOSA Mini Kit | Kit |
| MAX30102 (HR / SpO₂) | I²C | Post-fall triage vitals | Additional | ~$4 |
| Piezo Buzzer | GPIO | Audible fall alarm | Additional | ~$1 |
| RGB LED (common cathode) | GPIO (PWM) | Colour-coded status indicator | Additional | ~$1 |
| Li-Po battery (3.7 V, 500–1000 mAh) + TP4056 charge module | — | Portable untethered power | Additional | ~$6 |
| 100 Ω resistors ×3 | — | Current limiting for buzzer/LED | Additional | <$1 |
| 3D-printed wrist enclosure | — | Wearable housing | Additional (printed) | ~$2 (filament) |

**Total additional BOM cost (beyond the MYOSA Mini Kit): under $15.**

## Wiring Notes

### I²C Bus (shared JST 4-wire connector)
All four kit sensors (MPU6050, BMP180, APDS9960, SSD1306 OLED) and the
additional MAX30102 share the single MYOSA I²C JST bus:

| Signal | MYOSA Pin (default) |
|---|---|
| SDA | GPIO 21 |
| SCL | GPIO 22 |
| VCC | 3.3 V |
| GND | GND |

> Verify no I²C address conflicts: MPU6050 (0x68), BMP180 (0x77), APDS9960 (0x39),
> SSD1306 (0x3C), MAX30102 (0x57). All are distinct — no conflicts on this bus.

### GPIO Actuators

| Component | MYOSA GPIO | Notes |
|---|---|---|
| Piezo Buzzer (+) | GPIO 25 | Through 100 Ω resistor to buzzer +, buzzer − to GND |
| RGB LED — Red | GPIO 26 | PWM-capable pin, 100 Ω resistor in series |
| RGB LED — Green | GPIO 27 | PWM-capable pin, 100 Ω resistor in series |
| RGB LED — Blue | GPIO 14 | PWM-capable pin, 100 Ω resistor in series |

### Power

- TP4056 module charges the Li-Po via micro-USB and regulates output to 3.7 V,
  fed into the MYOSA board's battery input.
- Confirm the MYOSA board's onboard regulator accepts 3.7 V Li-Po input directly;
  otherwise insert a 3.3 V buck/LDO regulator between the battery and the board.

### Enclosure

- 3D-printed wrist enclosure houses the MYOSA board + MAX30102 breakout against
  the inside of the wrist for clean PPG signal contact.
- Buzzer and RGB LED are mounted on the outward-facing surface for audible/visible
  caregiver alerting.
- Velcro or elastic strap for adjustable wrist fit.
