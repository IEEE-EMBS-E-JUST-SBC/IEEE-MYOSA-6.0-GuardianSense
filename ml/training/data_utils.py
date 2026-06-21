"""
data_utils.py
--------------
Shared utilities for loading accelerometer/gyroscope datasets, windowing
signals into fixed-length frames, and computing the spectral features used
by the tremor MLP. Used by both train_fall_cnn.py and train_tremor_mlp.py.
"""
import numpy as np
from scipy import signal as sps

SAMPLE_RATE_HZ = 100
WINDOW_SECONDS = 2.5
WINDOW_LEN = int(SAMPLE_RATE_HZ * WINDOW_SECONDS)   # 250 samples
WINDOW_OVERLAP = 0.5
FFT_SIZE = 256

TREMOR_BAND_LOW_HZ = 3.0
TREMOR_BAND_HIGH_HZ = 12.0


def sliding_windows(arr: np.ndarray, win_len: int = WINDOW_LEN, overlap: float = WINDOW_OVERLAP):
    """Yield overlapping windows of shape (win_len, n_channels) from a (N, C) array."""
    step = int(win_len * (1 - overlap))
    n = arr.shape[0]
    for start in range(0, n - win_len + 1, step):
        yield arr[start:start + win_len]


def accel_magnitude(ax, ay, az):
    """Resultant acceleration magnitude ||a|| = sqrt(ax^2 + ay^2 + az^2)."""
    return np.sqrt(ax**2 + ay**2 + az**2)


def kinematic_jerk(mag: np.ndarray, dt: float = 1.0 / SAMPLE_RATE_HZ):
    """Discrete derivative of acceleration magnitude (jerk)."""
    jerk = np.diff(mag) / dt
    return np.concatenate([[0.0], jerk])


def extract_fall_window_features(window: np.ndarray) -> np.ndarray:
    """
    window: (WINDOW_LEN, 6) -> columns [ax, ay, az, gx, gy, gz]
    Returns a (WINDOW_LEN,) magnitude sequence — the raw channel the
    on-device 1D-CNN consumes (mirrors signal_processing.cpp).
    """
    ax, ay, az = window[:, 0], window[:, 1], window[:, 2]
    mag = accel_magnitude(ax, ay, az)
    return mag.astype(np.float32)


def extract_tremor_spectral_features(gz_window: np.ndarray, fs: int = SAMPLE_RATE_HZ) -> np.ndarray:
    """
    gz_window: (N,) gyroscope Z-axis samples.
    Returns the 8 spectral features matching firmware signal_processing.cpp:
      [peak_freq, band_power, entropy, centroid, spread, band_ratio, h2_ratio, h3_ratio]
    """
    n = min(len(gz_window), FFT_SIZE)
    windowed = gz_window[:n] * np.hamming(n)
    padded = np.zeros(FFT_SIZE)
    padded[:n] = windowed

    spectrum = np.abs(np.fft.rfft(padded))
    freqs = np.fft.rfftfreq(FFT_SIZE, d=1.0 / fs)

    band_mask = (freqs >= TREMOR_BAND_LOW_HZ) & (freqs <= TREMOR_BAND_HIGH_HZ)
    band_spectrum = spectrum[band_mask]
    band_freqs = freqs[band_mask]

    total_power = float(np.sum(spectrum[1:] ** 2))
    band_power = float(np.sum(band_spectrum ** 2))
    band_ratio = band_power / total_power if total_power > 0 else 0.0

    if len(band_spectrum) == 0 or band_power == 0:
        return np.zeros(8, dtype=np.float32)

    peak_idx = int(np.argmax(band_spectrum))
    peak_freq = float(band_freqs[peak_idx])
    peak_mag = float(band_spectrum[peak_idx])

    centroid = float(np.sum(band_freqs * band_spectrum) / np.sum(band_spectrum))
    spread = float(np.sqrt(np.sum(((band_freqs - centroid) ** 2) * band_spectrum) / np.sum(band_spectrum)))

    probs = (band_spectrum ** 2) / band_power
    probs = probs[probs > 1e-12]
    entropy = float(-np.sum(probs * np.log2(probs)) / np.log2(len(band_spectrum))) if len(band_spectrum) > 1 else 0.0

    h2_freq_idx = np.argmin(np.abs(freqs - 2 * peak_freq))
    h3_freq_idx = np.argmin(np.abs(freqs - 3 * peak_freq))
    h2_ratio = float(spectrum[h2_freq_idx] / peak_mag) if peak_mag > 0 else 0.0
    h3_ratio = float(spectrum[h3_freq_idx] / peak_mag) if peak_mag > 0 else 0.0

    return np.array([peak_freq, band_power, entropy, centroid, spread,
                      band_ratio, h2_ratio, h3_ratio], dtype=np.float32)


def bandpass_filter(sig: np.ndarray, low_hz: float, high_hz: float, fs: int = SAMPLE_RATE_HZ, order: int = 4):
    """Butterworth bandpass — used for synthetic tremor data generation / cleanup."""
    nyq = fs / 2.0
    b, a = sps.butter(order, [low_hz / nyq, high_hz / nyq], btype="band")
    return sps.filtfilt(b, a, sig)
