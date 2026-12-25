# preprocessing.py
# Matches the fine-tuned model: UNFILTERED input.
# 1. Downsample from 200Hz to 50Hz (if needed)
# 2. Z-score normalize using saved mean/std from training

import numpy as np

# These must match the training notebook exactly
ORIG_FS       = 200
TARGET_FS     = 50
DOWNSAMPLE    = ORIG_FS // TARGET_FS   # = 4
WINDOW_SIZE   = 150                    # 3 seconds at 50Hz
PEAK_G_THRESH = 2.5                    # g — ESP32 pre-filter threshold


def downsample(signal: np.ndarray) -> np.ndarray:
    """Take every 4th sample (200Hz -> 50Hz)."""
    return signal[::DOWNSAMPLE]


def preprocess_window(raw_window: np.ndarray,
                      mean: np.ndarray,
                      std: np.ndarray) -> np.ndarray:
    """
    Takes a raw window (600x6 at 200Hz OR 150x6 at 50Hz).
    NO FILTER applied here — matches the fine-tuned model!
    Returns (150, 6) normalized.
    """
    # If ESP32 sends at 200Hz (600 samples), downsample first
    if raw_window.shape[0] == 600:
        raw_window = downsample(raw_window)

    # Z-score normalize using training mean/std
    normalized = (raw_window - mean) / std
    return normalized.astype(np.float32)


def peak_acceleration_g(window: np.ndarray) -> float:
    """Compute peak acceleration magnitude (ax, ay, az)."""
    accel = window[:, 0:3]
    magnitudes = np.sqrt((accel ** 2).sum(axis=1))
    return float(magnitudes.max())