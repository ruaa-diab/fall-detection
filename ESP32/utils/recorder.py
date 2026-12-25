import serial
import wave
import os
import time
from datetime import datetime

# ── Configuration ────────────────────────────────────────────
SERIAL_PORT    = "COM5"
BAUD_RATE      = 921600
SAMPLE_RATE    = 16000
CHUNK          = 1024
RECORD_DURATION = 60   # seconds — change as needed
# ─────────────────────────────────────────────────────────────


class AudioRecorder:
    def __init__(self):
        self.ser       = None
        self.recording = False

    # ── Serial ───────────────────────────────────────────────
    def connect_serial(self):
        try:
            self.ser = serial.Serial(SERIAL_PORT, BAUD_RATE, timeout=2)
            time.sleep(2)  # Let ESP32 boot

            # Wait for READY signal
            print("Waiting for ESP32...")
            self.ser.reset_input_buffer()
            deadline = time.time() + 1
            while time.time() < deadline:
                line = self.ser.readline().decode("utf-8", errors="ignore").strip()
                if line == "READY":
                    print(f"ESP32 ready on {SERIAL_PORT} at {BAUD_RATE} baud")
                    return True

            # If no READY received, continue anyway
            print(f"Connected to {SERIAL_PORT} (no READY signal, continuing anyway)")
            return True

        except serial.SerialException as e:
            print(f"Error connecting to {SERIAL_PORT}: {e}")
            return False

    # ── Recording ────────────────────────────────────────────
    def record_audio(self, label):
        if self.recording:
            print("Already recording! Please wait...")
            return

        self.recording   = True
        audio_data       = []
        total_bytes      = SAMPLE_RATE * RECORD_DURATION * 2  # 16-bit = 2 bytes/sample
        bytes_recorded   = 0
        last_progress    = -1

        print(f"\n🎙  Recording '{label}' for {RECORD_DURATION} seconds...")
        print("Speak now!")

        # Flush stale buffer before recording
        self.ser.reset_input_buffer()

        try:
            while bytes_recorded < total_bytes:
                to_read = min(CHUNK * 2, total_bytes - bytes_recorded)
                data    = self.ser.read(to_read)  # Blocking read

                if not data:
                    print("Warning: no data received, retrying...")
                    continue

                audio_data.append(data)
                bytes_recorded += len(data)

                # Progress bar
                progress = int((bytes_recorded / total_bytes) * 100)
                if progress % 10 == 0 and progress != last_progress:
                    bar = "█" * (progress // 5) + "░" * (20 - progress // 5)
                    print(f"  [{bar}] {progress}%", end="\r")
                    last_progress = progress

            print(f"  [{'█' * 20}] 100%")
            print("Recording complete!")
            self.save_recording(label, audio_data)

        except Exception as e:
            print(f"Error during recording: {e}")
        finally:
            self.recording = False

    # ── Save WAV ─────────────────────────────────────────────
    def save_recording(self, label, audio_data):
        if not audio_data:
            print("No audio data to save!")
            return

        os.makedirs("recordings", exist_ok=True)

        timestamp = datetime.now().strftime("%Y%m%d_%H%M%S")
        filename  = f"recordings/{label}_{timestamp}.wav"
        raw       = b"".join(audio_data)

        try:
            with wave.open(filename, "wb") as wf:
                wf.setnchannels(1)   # Mono
                wf.setsampwidth(2)   # 16-bit
                wf.setframerate(SAMPLE_RATE)
                wf.writeframes(raw)

            size_kb = len(raw) / 1024
            print(f"Saved → {filename}  ({size_kb:.1f} KB)")

        except Exception as e:
            print(f"Error saving file: {e}")

    # ── Main loop ────────────────────────────────────────────
    def run(self):
        print("=" * 50)
        print("       ESP32 INMP441 Audio Recorder")
        print("=" * 50)
        print(f"  Port        : {SERIAL_PORT}")
        print(f"  Baud rate   : {BAUD_RATE}")
        print(f"  Sample rate : {SAMPLE_RATE} Hz")
        print(f"  Duration    : {RECORD_DURATION} seconds")
        print(f"  Output dir  : recordings/")
        print("=" * 50)
        print("  Commands:")
        print("    <label>  — record with that label (e.g. 'hello')")
        print("    quit     — exit the program")
        print("=" * 50)

        if not self.connect_serial():
            return

        try:
            while True:
                command = input("\nEnter label: ").strip().lower()

                if command in ("quit", "exit", "q"):
                    break
                elif command == "":
                    print("Please enter a label.")
                else:
                    self.record_audio(command)

        except KeyboardInterrupt:
            print("\nInterrupted by user.")
        finally:
            self.cleanup()

    # ── Cleanup ──────────────────────────────────────────────
    def cleanup(self):
        print("\nCleaning up...")
        if self.ser and self.ser.is_open:
            self.ser.close()
        print("Goodbye!")


# ── Entry point ──────────────────────────────────────────────
if __name__ == "__main__":
    AudioRecorder().run()