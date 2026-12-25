import wave
import numpy as np
import os
import glob

# ── Configuration ────────────────────────────────────────────
INPUT_DIR   = "recordings"
OUTPUT_DIR  = "recordings_normalized"
TARGET_PEAK = 0.95   # use 95% of full range, leaves a little headroom
# ─────────────────────────────────────────────────────────────


def normalize_wav(in_path, out_path):
    with wave.open(in_path, "rb") as wf:
        n_channels = wf.getnchannels()
        sampwidth  = wf.getsampwidth()
        framerate  = wf.getframerate()
        raw        = wf.readframes(wf.getnframes())

    samples = np.frombuffer(raw, dtype=np.int16).astype(np.float32)

    peak = np.max(np.abs(samples))
    if peak == 0:
        print(f"  Skipping {in_path} (silent/empty)")
        return

    # Scale so the loudest sample hits TARGET_PEAK of full range —
    # this boosts quiet recordings without ever clipping, unlike a
    # fixed multiplier which flattens anything above a threshold.
    scale = (32767 * TARGET_PEAK) / peak
    normalized = np.clip(samples * scale, -32768, 32767).astype(np.int16)

    with wave.open(out_path, "wb") as wf_out:
        wf_out.setnchannels(n_channels)
        wf_out.setsampwidth(sampwidth)
        wf_out.setframerate(framerate)
        wf_out.writeframes(normalized.tobytes())

    print(f"  {os.path.basename(in_path)}  peak was {peak:.0f}  →  gain x{scale:.2f}")


def main():
    os.makedirs(OUTPUT_DIR, exist_ok=True)
    files = glob.glob(os.path.join(INPUT_DIR, "*.wav"))

    if not files:
        print(f"No .wav files found in '{INPUT_DIR}/'")
        return

    print(f"Normalizing {len(files)} file(s)...")
    for f in files:
        out_path = os.path.join(OUTPUT_DIR, os.path.basename(f))
        normalize_wav(f, out_path)

    print(f"\nDone. Normalized files are in '{OUTPUT_DIR}/'")


if __name__ == "__main__":
    main()