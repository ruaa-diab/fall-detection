# test_model_direct.py — feed raw window(s) straight to the model.
# Compares the OLD rule (1 positive window) vs NEW rule (2 out of 3).

import re, sys
import numpy as np
from tensorflow import keras

MODEL = "model/sentinel.keras"        # Change to your fine-tuned path if needed
MEAN  = "model/sentinel_norm_mean.npy"
STD   = "model/sentinel_norm_std.npy"
THRESHOLD = 0.55
BUFFER_SIZE = 3
REQUIRED = 2

# --- Load data ---
text = open(sys.argv[1]).read()
nums = [float(x) for x in re.findall(r"-?\d+\.?\d*(?:[eE][-+]?\d+)?", text)]
assert len(nums) % 900 == 0, f"{len(nums)} values, must be multiple of 900"
X = np.array(nums, dtype=np.float32).reshape(-1, 150, 6)

# --- Load model & norm params ---
mean = np.load(MEAN); std = np.load(STD)
m = keras.models.load_model(MODEL, compile=False)

# Normalize (UNFILTERED, matching your fine-tuning)
Xn = (X - mean) / std
probs = m.predict(Xn, verbose=0).ravel()

print(f"\n{'#':>4}{'peakG':>8}{'conf':>10}  OLD(1-trigger) vs NEW(2/3)")
print("-" * 55)

history = []
for i, w in enumerate(X):
    peak = np.sqrt((w[:, :3] ** 2).sum(axis=1)).max()
    prob = probs[i]
    
    # OLD rule: single trigger
    old_verdict = "FALL" if prob >= THRESHOLD else "not fall"
    
    # NEW rule: 2 out of 3
    history.append(1 if prob >= THRESHOLD else 0)
    if len(history) > BUFFER_SIZE:
        history.pop(0)
    
    new_verdict = "FALL" if (len(history) == BUFFER_SIZE and sum(history) >= REQUIRED) else "not fall"
    
    mismatch = "  <-- MISMATCH! (2/3 saves you)" if old_verdict != new_verdict else ""
    print(f"{i:>4}{peak:>8.2f}{prob:>10.3f}   {old_verdict:>8} vs {new_verdict:<8}{mismatch}")

print("\n" + "="*55)
print("🔴 OLD rule triggers on isolated high-confidence spikes (false alarms).")
print("🟢 NEW rule (2/3) requires sustained confidence, killing false alarms.")