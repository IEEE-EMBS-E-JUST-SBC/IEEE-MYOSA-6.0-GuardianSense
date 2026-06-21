# Intended Live Demonstration

Fully self-contained — no external infrastructure or internet access required at
the venue. Total runtime: ~4 minutes across three acts.

## Act 1 — Baseline Monitoring (1 min)

The presenter wears the GuardianSense wristband and performs normal seated and
standing activities.

- OLED displays a stable tremor score of **None** and resting HR baseline.
- Node-RED dashboard confirms no active alerts.
- **Purpose:** establishes specificity under normal everyday motion (low false-positive rate).

## Act 2 — Simulated Fall Event (1.5 min)

A controlled fall motion — a rapid arm drop onto a padded surface — is executed.

- Within 500 ms: OLED switches to **FALL DETECTED**, piezo buzzer sounds, RGB LED
  turns red, structured JSON MQTT alert appears on the Node-RED dashboard.
- Presenter performs an APDS9960 left-swipe gesture → "I am OK" acknowledgement
  is published, clearing the dashboard alert.
- **Purpose:** demonstrates end-to-end alert latency and bidirectional patient
  acknowledgement.

## Act 3 — Tremor Simulation (1.5 min)

A compact handheld vibration motor held against the presenter's wrist generates
4–6 Hz mechanical oscillation simulating Parkinsonian resting tremor.

- OLED bar graph progresses in real time: **Mild → Moderate → Severe** as
  vibration amplitude increases.
- Spectral data streamed live to the dashboard.
- Removing the vibration source returns the classifier smoothly to **None**.
- **Purpose:** demonstrates real-time responsiveness, hysteresis handling, and
  classifier precision at both ends of the severity scale.

## Equipment Checklist

- [ ] GuardianSense wristband (charged Li-Po)
- [ ] Padded surface for the simulated fall
- [ ] Handheld vibration motor (4–6 Hz) + spare battery
- [ ] Laptop running Node-RED with `dashboard/node-red-flow.json` imported and deployed
- [ ] Local Wi-Fi access point / hotspot for the MQTT broker (no venue network dependency)
- [ ] Backup video recording of a successful demo run, in case of live A/V issues
