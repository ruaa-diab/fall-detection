from fastapi import FastAPI, HTTPException
from pydantic import BaseModel
from typing import List, Optional
import numpy as np
from datetime import datetime
import threading

from preprocessing import preprocess_window, peak_acceleration_g, PEAK_G_THRESH
from inference import predict, get_norm_params
from database import init_db, save_window, save_fall_event
from alerts import send_all_alerts


app = FastAPI(
    title="SENTINEL Fall Detection Backend",
    description="Receives sensor data from ESP32 and detects falls using CNN-BiLSTM.",
    version="1.0.0"
)

norm_mean, norm_std = get_norm_params()
pending_falls = {}


class SensorWindow(BaseModel):
    readings:    List[float]
    session_id:  str
    subject_id:  Optional[str] = None
    user_id:     Optional[str] = None


class VoiceResponse(BaseModel):
    session_id: str
    response:   str
    user_id:    Optional[str] = None


@app.on_event("startup")
async def startup_event():
    init_db()
    print("[app] SENTINEL backend is ready.")
    print(f"[app] Loaded norm_mean shape: {norm_mean.shape}")
    print(f"[app] Fall threshold: {PEAK_G_THRESH}g (pre-filter) + 0.55 confidence (model)")


@app.post("/sensor-data")
async def receive_sensor_data(data: SensorWindow):
    if len(data.readings) not in [900, 600 * 6]:
        raise HTTPException(
            status_code=400,
            detail=f"Expected 900 values (150x6) or 3600 values (600x6), got {len(data.readings)}"
        )

    n_samples = len(data.readings) // 6
    raw_window = np.array(data.readings, dtype=np.float32).reshape(n_samples, 6)

    peak = peak_acceleration_g(raw_window)
    print(f"[/sensor-data] session={data.session_id} | peak_accel={peak:.2f}g")

    processed = preprocess_window(raw_window, norm_mean, norm_std)

    result = predict(processed)
    confidence = result["confidence"]
    decision   = result["decision"]

    print(f"[/sensor-data] confidence={confidence:.4f} | decision={decision}")

    window_id = save_window(
        confidence  = confidence,
        decision    = decision,
        peak_accel  = peak,
        raw_data    = data.readings,
        subject_id  = data.subject_id,
        user_id     = data.user_id
    )

    if result["is_fall"]:
        pending_falls[data.session_id] = {
            "confidence": confidence,
            "window_id":  window_id,
            "timestamp":  datetime.now().isoformat(),
            "user_id":    data.user_id
        }
        print(f"[/sensor-data] FALL DETECTED — waiting for voice confirmation (session={data.session_id})")
        return {
            "action":     "voice_confirm",
            "confidence": confidence,
            "session_id": data.session_id
        }

    return {
        "action":     "none",
        "confidence": confidence,
        "session_id": data.session_id
    }


@app.post("/voice-response")
async def receive_voice_response(data: VoiceResponse):
    fall_info = pending_falls.get(data.session_id)
    if not fall_info:
        raise HTTPException(
            status_code=404,
            detail=f"No pending fall found for session_id={data.session_id}"
        )

    confidence = fall_info["confidence"]
    window_id  = fall_info["window_id"]
    user_id    = fall_info.get("user_id")

    print(f"[/voice-response] session={data.session_id} | response={data.response}")
    del pending_falls[data.session_id]

    if data.response == "no_help_needed":
        save_fall_event(
            window_id     = window_id,
            confidence    = confidence,
            user_response = data.response,
            alert_sent    = False,
            alert_method  = "none",
            user_id       = user_id
        )

        print(f"[/voice-response] User is fine — alert cancelled.")
        return {"action": "cancelled", "message": "User confirmed they are okay."}

    def send_alerts_background():
        try:
            alert_result = send_all_alerts(confidence, subject_id=user_id)
            method = alert_result.get("method", "none")
            save_fall_event(
                window_id     = window_id,
                confidence    = confidence,
                user_response = data.response,
                alert_sent    = alert_result.get("email", False) or alert_result.get("telegram", False),
                alert_method  = method,
                user_id       = user_id )
            print(f"[/voice-response] Alert sent via {method}")
        except Exception as e:
            print(f"[/voice-response] Alert background error: {e}")

    threading.Thread(target=send_alerts_background, daemon=True).start()

    return {
        "action":  "alert_sent",
        "method":  "email+telegram",
        "message": "Caregiver has been notified."
    }


@app.get("/health")
async def health_check():
    return {
        "status":  "ok",
        "model":   "sentinel.keras loaded",
        "pending": len(pending_falls)
    }


@app.get("/recent-events")
async def recent_events():
    from database import get_connection
    conn = get_connection()
    cursor = conn.cursor()
    cursor.execute("""
        SELECT id, timestamp, confidence, decision, peak_accel, subject_id
        FROM sensor_windows
        ORDER BY id DESC
        LIMIT 20
    """)
    rows = [dict(r) for r in cursor.fetchall()]
    conn.close()
    return {"recent_windows": rows}







# app = FastAPI(
#     title="SENTINEL Fall Detection Backend",
#     description="Receives sensor data from ESP32 and detects falls using CNN-BiLSTM.",
#     version="1.0.0"
# )

# norm_mean, norm_std = get_norm_params()

# # ----------------------------------------------
# # Pending falls & 2-out-of-3 sliding buffer
# # ----------------------------------------------
# pending_falls = {}

# FALL_BUFFER_SIZE = 3
# CONSECUTIVE_FALLS_REQUIRED = 2
# prediction_history = {}  # session_id -> list of 1s and 0s


# class SensorWindow(BaseModel):
#     readings:    List[float]
#     session_id:  str
#     subject_id:  Optional[str] = None
#     user_id:     Optional[str] = None


# class VoiceResponse(BaseModel):
#     session_id: str
#     response:   str
#     user_id:    Optional[str] = None


# @app.on_event("startup")
# async def startup_event():
#     init_db()
#     print("[app] SENTINEL backend is ready.")
#     print(f"[app] Loaded norm_mean shape: {norm_mean.shape}")
#     print(f"[app] Fall threshold: {PEAK_G_THRESH}g (pre-filter) + 0.55 confidence (model)")
#     print(f"[app] Using 2-out-of-3 sliding buffer.")


# @app.post("/sensor-data")
# async def receive_sensor_data(data: SensorWindow):
#     if len(data.readings) not in [900, 600 * 6]:
#         raise HTTPException(
#             status_code=400,
#             detail=f"Expected 900 values (150x6) or 3600 values (600x6), got {len(data.readings)}"
#         )

#     n_samples = len(data.readings) // 6
#     raw_window = np.array(data.readings, dtype=np.float32).reshape(n_samples, 6)

#     peak = peak_acceleration_g(raw_window)
#     print(f"[/sensor-data] session={data.session_id} | peak_accel={peak:.2f}g")

#     processed = preprocess_window(raw_window, norm_mean, norm_std)

#     result = predict(processed)
#     confidence = result["confidence"]
#     decision   = result["decision"]

#     print(f"[/sensor-data] confidence={confidence:.4f} | decision={decision}")

#     window_id = save_window(
#         confidence  = confidence,
#         decision    = decision,
#         peak_accel  = peak,
#         raw_data    = data.readings,
#         subject_id  = data.subject_id,
#         user_id     = data.user_id
#     )

#     # =============================================
#     # 2-out-of-3 sliding buffer logic
#     # =============================================
#     is_fall_single = confidence >= 0.55

#     history = prediction_history.get(data.session_id, [])
#     history.append(1 if is_fall_single else 0)

#     if len(history) > FALL_BUFFER_SIZE:
#         history.pop(0)
#     prediction_history[data.session_id] = history

#     is_fall_confirmed = (len(history) == FALL_BUFFER_SIZE and
#                          sum(history) >= CONSECUTIVE_FALLS_REQUIRED)

#     print(f"[/sensor-data] session={data.session_id} | History: {history} -> Confirmed: {is_fall_confirmed}")

#     if is_fall_confirmed:
#         pending_falls[data.session_id] = {
#             "confidence": confidence,
#             "window_id":  window_id,
#             "timestamp":  datetime.now().isoformat(),
#             "user_id":    data.user_id
#         }
#         print(f"[/sensor-data] FALL CONFIRMED (2/3) — waiting for voice confirmation.")
#         return {
#             "action":     "voice_confirm",
#             "confidence": confidence,
#             "session_id": data.session_id
#         }

#     return {
#         "action":     "none",
#         "confidence": confidence,
#         "session_id": data.session_id
#     }


# @app.post("/voice-response")
# async def receive_voice_response(data: VoiceResponse):
#     fall_info = pending_falls.get(data.session_id)
#     if not fall_info:
#         raise HTTPException(
#             status_code=404,
#             detail=f"No pending fall found for session_id={data.session_id}"
#         )

#     confidence = fall_info["confidence"]
#     window_id  = fall_info["window_id"]
#     user_id    = fall_info.get("user_id")

#     print(f"[/voice-response] session={data.session_id} | response={data.response}")

#     # Clean up the prediction history for this session
#     prediction_history.pop(data.session_id, None)

#     del pending_falls[data.session_id]

#     if data.response == "no_help_needed":
#         save_fall_event(
#             window_id     = window_id,
#             confidence    = confidence,
#             user_response = data.response,
#             alert_sent    = False,
#             alert_method  = "none",
#             user_id       = user_id
#         )
#         print(f"[/voice-response] User is fine — alert cancelled.")
#         return {"action": "cancelled", "message": "User confirmed they are okay."}

#     def send_alerts_background():
#         try:
#             alert_result = send_all_alerts(confidence, subject_id=user_id)
#             method = alert_result.get("method", "none")
#             save_fall_event(
#                 window_id     = window_id,
#                 confidence    = confidence,
#                 user_response = data.response,
#                 alert_sent    = alert_result.get("email", False) or alert_result.get("telegram", False),
#                 alert_method  = method,
#                 user_id       = user_id
#             )
#             print(f"[/voice-response] Alert sent via {method}")
#         except Exception as e:
#             print(f"[/voice-response] Alert background error: {e}")

#     threading.Thread(target=send_alerts_background, daemon=True).start()

#     return {
#         "action":  "alert_sent",
#         "method":  "email+telegram",
#         "message": "Caregiver has been notified."
#     }


# @app.get("/health")
# async def health_check():
#     return {
#         "status":  "ok",
#         "model":   "sentinel.keras loaded",
#         "pending": len(pending_falls)
#     }


# @app.get("/recent-events")
# async def recent_events():
#     from database import get_connection
#     conn = get_connection()
#     cursor = conn.cursor()
#     cursor.execute("""
#         SELECT id, timestamp, confidence, decision, peak_accel, subject_id
#         FROM sensor_windows
#         ORDER BY id DESC
#         LIMIT 20
#     """)
#     rows = [dict(r) for r in cursor.fetchall()]
#     conn.close()
#     return {"recent_windows": rows}