# database.py
# Simple SQLite database to store all incoming sensor windows and alert events.
# This data will be used later for offline retraining (as described in your methodology).

import sqlite3
import json
import os
from datetime import datetime

DB_PATH = os.path.join(os.path.dirname(__file__), 'fall_detection.db')


def get_connection():
    conn = sqlite3.connect(DB_PATH)
    conn.row_factory = sqlite3.Row
    return conn


def init_db():
    """Create tables if they don't exist. Called once at server startup."""
    conn = get_connection()
    cursor = conn.cursor()

    # Table 1: every window sent to the model
    cursor.execute("""
        CREATE TABLE IF NOT EXISTS sensor_windows (
            id          INTEGER PRIMARY KEY AUTOINCREMENT,
            timestamp   TEXT NOT NULL,
            subject_id  TEXT,
            confidence  REAL,
            decision    TEXT,
            peak_accel  REAL,
            raw_data    TEXT   -- JSON array of the 150x6 window (for retraining)
        )
    """)

    # Table 2: every confirmed fall event and its alert status
    cursor.execute("""
        CREATE TABLE IF NOT EXISTS fall_events (
            id              INTEGER PRIMARY KEY AUTOINCREMENT,
            timestamp       TEXT NOT NULL,
            window_id       INTEGER,
            confidence      REAL,
            user_response   TEXT,    -- "fallen", "no_help_needed", "timeout"
            alert_sent      INTEGER, -- 1 = yes, 0 = no
            alert_method    TEXT     -- "app", "sms", "email"
        )
    """)

    cursor.execute("""
        CREATE TABLE IF NOT EXISTS users (
            subject_id  TEXT PRIMARY KEY,
            name        TEXT,
            age         INTEGER,
            location    TEXT,
            caregiver_email TEXT
        )
    """)

    conn.commit()
    conn.close()
    print("[database] Tables ready.")


def save_window(confidence: float, decision: str, peak_accel: float,
                raw_data: list, subject_id: str = None, user_id: str = None) -> int:
    conn = get_connection()
    cursor = conn.cursor()
    cursor.execute("""
        INSERT INTO sensor_windows
            (timestamp, subject_id, user_id, confidence, decision, peak_accel, raw_data)
        VALUES (?, ?, ?, ?, ?, ?, ?)
    """, (
        datetime.now().isoformat(),
        subject_id,
        user_id,
        confidence,
        decision,
        peak_accel,
        json.dumps(raw_data)
    ))
    conn.commit()
    row_id = cursor.lastrowid
    conn.close()
    return row_id

def save_fall_event(window_id: int, confidence: float,
                    user_response: str, alert_sent: bool, alert_method: str,
                    user_id: str = None):
    conn = get_connection()
    cursor = conn.cursor()
    cursor.execute("""
        INSERT INTO fall_events
            (timestamp, window_id, confidence, user_response, alert_sent, alert_method, user_id)
        VALUES (?, ?, ?, ?, ?, ?, ?)
    """, (
        datetime.now().isoformat(),
        window_id,
        confidence,
        user_response,
        1 if alert_sent else 0,
        alert_method,
        user_id
    ))
    conn.commit()
    conn.close()