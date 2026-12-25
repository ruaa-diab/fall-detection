# inference.py
# Loads the trained SENTINEL model ONCE at startup (not per request — that would be slow).
# Provides a single function: predict(window) -> confidence score (0.0 to 1.0)

import numpy as np
import tensorflow as tf
import os

# Paths to your downloaded model files — put these in the /model folder
MODEL_PATH = os.path.join(os.path.dirname(__file__), 'model', 'sentinel.keras')
MEAN_PATH  = os.path.join(os.path.dirname(__file__), 'model', 'sentinel_norm_mean.npy')
STD_PATH   = os.path.join(os.path.dirname(__file__), 'model', 'sentinel_norm_std.npy')

CLS_THRESHOLD = 0.55   # same as your paper (Table 4.1)

# ---- Load model and normalization params once when the server starts ----
print("[inference] Loading SENTINEL model...")
model = tf.keras.models.load_model(MODEL_PATH, compile=False)
norm_mean = np.load(MEAN_PATH)   # shape: (6,)
norm_std  = np.load(STD_PATH)    # shape: (6,)
print("[inference] Model loaded successfully.")
print(f"[inference] Input shape expected: {model.input_shape}")


def predict(preprocessed_window: np.ndarray) -> dict:
    """
    Takes a preprocessed window of shape (150, 6) — already filtered and normalized.
    Returns a dict with:
        - confidence: float between 0 and 1 (model's fall probability)
        - is_fall: bool (True if confidence >= 0.55)
        - decision: str ("FALL" or "ADL")
    """
    # Model expects batch dimension: (1, 150, 6)
    batch = np.expand_dims(preprocessed_window, axis=0)

    confidence = float(model.predict(batch, verbose=0)[0][0])
    is_fall    = confidence >= CLS_THRESHOLD

    return {
        "confidence": round(confidence, 4),
        "is_fall":    is_fall,
        "decision":   "FALL" if is_fall else "ADL"
    }


def get_norm_params():
    """Return the normalization mean and std (needed by preprocessing.py)."""
    return norm_mean, norm_std
