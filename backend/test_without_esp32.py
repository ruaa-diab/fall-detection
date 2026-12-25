# test_without_esp32.py — sends raw window(s) to the running backend
# Also simulates the "2 out of 3" rule locally to verify it kills false alarms.

import re, sys, time
import numpy as np
import requests

BACKEND_URL = "http://127.0.0.1:8000"
WINDOW_SIZE, N_CH = 150, 6
THRESHOLD = 0.55
BUFFER_SIZE = 3
REQUIRED = 2

# --- Load data ---
text = open(sys.argv[1]).read()
nums = [float(x) for x in re.findall(r"-?\d+\.?\d*(?:[eE][-+]?\d+)?", text)]
assert len(nums) % (WINDOW_SIZE * N_CH) == 0, f"{len(nums)} values, not multiple of 900"
X = np.array(nums, dtype=np.float32).reshape(-1, WINDOW_SIZE, N_CH)
print(f"Loaded {len(X)} window(s)")

# --- Check server ---
try:
    print("Server health:", requests.get(f"{BACKEND_URL}/health").json())
except Exception:
    print(f"ERROR: cannot reach backend at {BACKEND_URL} — is the server running?")
    sys.exit(1)

# --- Simulate streaming with the new 2/3 rule ---
history = []  # Stores 1 (fall) or 0 (no fall) for the last N windows

for i, w in enumerate(X):
    peak = np.sqrt((w[:, :3] ** 2).sum(axis=1)).max()
    payload = {
        "readings": w.flatten().tolist(),
        "session_id": f"rawtest_{i}",
        "subject_id": "replay"
    }
    r = requests.post(f"{BACKEND_URL}/sensor-data", json=payload)
    
    # Parse server response (get confidence)
    try:
        resp_json = r.json()
        conf = resp_json.get("confidence", 0.0)
        server_action = resp_json.get("action")
    except:
        conf = 0.0
        server_action = "error"
    
    # Local 2/3 rule simulation
    is_fall_single = conf >= THRESHOLD
    history.append(1 if is_fall_single else 0)
    if len(history) > BUFFER_SIZE:
        history.pop(0)
    
    local_trigger = (len(history) == BUFFER_SIZE and sum(history) >= REQUIRED)
    server_trigger = (server_action == "voice_confirm")

    print(f"win {i:>2}: peakG={peak:.2f}  conf={conf:.3f}  "
          f"Server(1-trigger)={server_trigger}  Local(2/3)={local_trigger}")
    time.sleep(0.03)

print("\n✅ If 'Local(2/3)' is False but 'Server' is True, the 2/3 rule just saved you from a false alarm!")