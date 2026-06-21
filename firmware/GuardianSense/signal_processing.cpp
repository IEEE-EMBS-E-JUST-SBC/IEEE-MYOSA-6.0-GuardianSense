/*
 * signal_processing.cpp
 * ----------------------
 * Implements:
 *  (i)   resultant acceleration magnitude  ||a|| = sqrt(ax^2+ay^2+az^2)
 *  (ii)  kinematic jerk                    J = d||a||/dt
 *  (iii) 256-point FFT on gyroscope Z-axis -> 8 spectral tremor features
 */
#include "signal_processing.h"
#include <arduinoFFT.h>
#include <math.h>

#define FFT_SIZE 256

static double fftReal[FFT_SIZE];
static double fftImag[FFT_SIZE];
static ArduinoFFT<double> FFT(fftReal, fftImag, FFT_SIZE, (double)(1000.0 / SAMPLE_PERIOD_MS));

// ── Helper: linear index walking backwards from the window head ──────────
static inline const SensorSample &sampleAt(const SensorWindow *w, uint16_t i) {
  // i = 0 is oldest in the current logical window
  uint16_t idx = (w->head + WINDOW_LENGTH_SAMPLES - w->count + i) % WINDOW_LENGTH_SAMPLES;
  return w->data[idx];
}

FallFeatures sp_extractFallFeatures(const SensorWindow *w) {
  FallFeatures feat;
  float prevMag = 0.0f;

  for (uint16_t i = 0; i < FALL_FEATURE_LEN && i < w->count; i++) {
    const SensorSample &s = sampleAt(w, i);
    float mag = sqrtf(s.ax * s.ax + s.ay * s.ay + s.az * s.az);

    if (i == 0) {
      feat.buffer[i] = mag; // first sample: no jerk available yet
    } else {
      float dt = (s.timestampMs - sampleAt(w, i - 1).timestampMs) / 1000.0f;
      float jerk = dt > 0.0f ? (mag - prevMag) / dt : 0.0f;
      // Network is trained on magnitude; jerk is provided as an auxiliary
      // input channel in the full multi-channel CNN (see train_fall_cnn.py).
      feat.buffer[i] = mag;
      (void)jerk; // jerk channel concatenated separately in the dual-input model
    }
    prevMag = mag;
  }
  return feat;
}

TremorFeatures sp_extractTremorFeatures(const SensorWindow *w) {
  TremorFeatures feat;

  // Build FFT input from gyroscope Z-axis (most informative for wrist tremor)
  uint16_t n = min((uint16_t)FFT_SIZE, w->count);
  for (uint16_t i = 0; i < FFT_SIZE; i++) {
    if (i < n) {
      fftReal[i] = sampleAt(w, w->count - n + i).gz;
    } else {
      fftReal[i] = 0.0; // zero-pad
    }
    fftImag[i] = 0.0;
  }

  FFT.windowing(FFTWindow::Hamming, FFTDirection::Forward);
  FFT.compute(FFTDirection::Forward);
  FFT.complexToMagnitude();

  double binResolutionHz = (1000.0 / SAMPLE_PERIOD_MS) / FFT_SIZE;

  // ── Find dominant peak within the clinical tremor band (3-12 Hz) ──────
  int lowBin  = (int)(TREMOR_BAND_PARKINSONIAN_LOW / binResolutionHz);
  int highBin = (int)(TREMOR_BAND_ESSENTIAL_HIGH   / binResolutionHz);
  highBin = min(highBin, FFT_SIZE / 2 - 1);

  double peakMag = 0.0;
  int peakBin = lowBin;
  double bandPower = 0.0;
  double totalPower = 0.0;

  for (int b = 1; b < FFT_SIZE / 2; b++) {
    totalPower += fftReal[b] * fftReal[b];
    if (b >= lowBin && b <= highBin) {
      bandPower += fftReal[b] * fftReal[b];
      if (fftReal[b] > peakMag) {
        peakMag = fftReal[b];
        peakBin = b;
      }
    }
  }

  double peakFreqHz   = peakBin * binResolutionHz;
  double bandRatio     = totalPower > 0 ? bandPower / totalPower : 0.0;

  // Spectral centroid & spread within the band
  double centroidNum = 0.0, centroidDen = 0.0;
  for (int b = lowBin; b <= highBin; b++) {
    centroidNum += b * binResolutionHz * fftReal[b];
    centroidDen += fftReal[b];
  }
  double centroid = centroidDen > 0 ? centroidNum / centroidDen : 0.0;

  double spreadNum = 0.0;
  for (int b = lowBin; b <= highBin; b++) {
    double f = b * binResolutionHz;
    spreadNum += (f - centroid) * (f - centroid) * fftReal[b];
  }
  double spread = centroidDen > 0 ? sqrt(spreadNum / centroidDen) : 0.0;

  // Spectral entropy within the band (normalized)
  double entropy = 0.0;
  if (bandPower > 0) {
    for (int b = lowBin; b <= highBin; b++) {
      double p = (fftReal[b] * fftReal[b]) / bandPower;
      if (p > 1e-12) entropy -= p * log2(p);
    }
    entropy /= log2((double)(highBin - lowBin + 1));
  }

  // Two harmonic ratios (2nd, 3rd harmonic energy relative to fundamental)
  int h2bin = min(peakBin * 2, FFT_SIZE / 2 - 1);
  int h3bin = min(peakBin * 3, FFT_SIZE / 2 - 1);
  double harmonic2 = peakMag > 0 ? fftReal[h2bin] / peakMag : 0.0;
  double harmonic3 = peakMag > 0 ? fftReal[h3bin] / peakMag : 0.0;

  feat.buffer[0] = (float)peakFreqHz;
  feat.buffer[1] = (float)bandPower;
  feat.buffer[2] = (float)entropy;
  feat.buffer[3] = (float)centroid;
  feat.buffer[4] = (float)spread;
  feat.buffer[5] = (float)bandRatio;
  feat.buffer[6] = (float)harmonic2;
  feat.buffer[7] = (float)harmonic3;
  feat.dominantFreqHz = (float)peakFreqHz;

  return feat;
}
