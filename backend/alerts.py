import os
import smtplib
import requests
from datetime import datetime
from email.mime.text import MIMEText
from email.mime.multipart import MIMEMultipart
from dotenv import load_dotenv

load_dotenv()

SENDER_EMAIL     = os.getenv("SENDER_EMAIL")
SENDER_APP_PASS  = os.getenv("SENDER_APP_PASS")
CAREGIVER_EMAILS = os.getenv("CAREGIVER_EMAILS", "").split(",")
TELEGRAM_TOKEN   = os.getenv("TELEGRAM_TOKEN")
TELEGRAM_CHAT_ID = os.getenv("TELEGRAM_CHAT_ID")


def get_user_info(user_id: str) -> dict:
    try:
        from database import get_connection
        conn = get_connection()
        row = conn.execute("SELECT * FROM users WHERE subject_id=?", (user_id,)).fetchone()
        conn.close()
        if row:
            return {
                "name":            row["name"],
                "age":             row["age"],
                "location":        row["location"],
                "caregiver_email": row["caregiver_email"]
            }
    except Exception as e:
        print(f"[alerts] Could not fetch user info: {e}")
    return {
        "name":            user_id or "Unknown",
        "age":             "Unknown",
        "location":        "Unknown",
        "caregiver_email": None
    }


def send_email_alert(confidence: float, timestamp: str, user: dict) -> bool:
    try:
        recipients = [user["caregiver_email"]] if user.get("caregiver_email") else CAREGIVER_EMAILS

        subject = "⚠️ FALL DETECTED — Immediate Attention Needed"
        body = f"""
A fall has been detected by the SENTINEL system.

Person:     {user['name']}
Age:        {user['age']}
Location:   {user['location']}
Time:       {timestamp}
Confidence: {confidence * 100:.1f}%
Status:     User may need assistance.

— SENTINEL Fall Detection System
"""
        server = smtplib.SMTP('smtp.gmail.com', 587)
        server.starttls()
        server.login(SENDER_EMAIL, SENDER_APP_PASS)

        for email in recipients:
            msg = MIMEMultipart()
            msg['From']    = SENDER_EMAIL
            msg['To']      = email
            msg['Subject'] = subject
            msg.attach(MIMEText(body, 'plain'))
            server.sendmail(SENDER_EMAIL, email, msg.as_string())

        server.quit()
        print(f"[alerts] Email sent to {recipients}")
        return True

    except Exception as e:
        print(f"[alerts] Email failed: {e}")
        return False


def send_telegram_alert(confidence: float, timestamp: str, user: dict) -> bool:
    try:
        message = (
            f"🚨 FALL DETECTED\n\n"
            f"Person:     {user['name']}\n"
            f"Age:        {user['age']}\n"
            f"Location:   {user['location']}\n"
            f"Time:       {timestamp}\n"
            f"Confidence: {confidence * 100:.1f}%\n\n"
            f"Please check immediately."
        )

        url = f"https://api.telegram.org/bot{TELEGRAM_TOKEN}/sendMessage"
        response = requests.post(url, data={
            "chat_id": TELEGRAM_CHAT_ID,
            "text":    message
        }, timeout=10)

        if response.status_code == 200:
            print("[alerts] Telegram alert sent")
            return True
        else:
            print(f"[alerts] Telegram failed: {response.text}")
            return False

    except Exception as e:
        print(f"[alerts] Telegram error: {e}")
        return False


def send_all_alerts(confidence: float, subject_id: str = None) -> dict:
    timestamp = datetime.now().strftime("%Y-%m-%d %H:%M:%S")
    user      = get_user_info(subject_id)

    email_ok    = send_email_alert(confidence, timestamp, user)
    telegram_ok = send_telegram_alert(confidence, timestamp, user)

    methods = []
    if email_ok:    methods.append("email")
    if telegram_ok: methods.append("telegram")

    return {
        "email":     email_ok,
        "telegram":  telegram_ok,
        "method":    ", ".join(methods) if methods else "none",
        "timestamp": timestamp
    }