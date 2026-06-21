/*
 * signal_processing.h
 * -------------------
 * Feature extraction: acceleration magnitude, kinematic jerk, and
 * FFT-based spectral tremor features.
 */
#ifndef SIGNAL_PROCESSING_H
#define SIGNAL_PROCESSING_H

#include "sensors.h"
#include "config.h"

// Raw |a| + jerk sequence fed directly into the 1D-CNN (length = window size)
struct FallFeatures {
  float buffer[FALL_FEATURE_LEN];
};

// 8 FFT-derived spectral features fed into the tremor MLP
struct TremorFeatures {
  float buffer[TREMOR_FEATURE_LEN];
  float dominantFreqHz;
};

FallFeatures   sp_extractFallFeatures(const SensorWindow *w);
TremorFeatures sp_extractTremorFeatures(const SensorWindow *w);

#endif // SIGNAL_PROCESSING_H
