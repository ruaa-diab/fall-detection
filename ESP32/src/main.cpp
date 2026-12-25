// main.cpp
// Main entry point for the SENTINEL fall-detection ESP32 firmware.
//
// FLOW (matches Figure 3.1 in the report):
//   1. Read MPU6500 -> collect 3-second window (150 samples @ 50Hz)
//   2. Check peak acceleration against 2.5g threshold (Stage 1, on-device)
//   3. If exceeded -> send window to backend over Wi-Fi (Stage 2 happens there)
//   4. If backend says "voice_confirm" -> play prompt, listen, send response
//   5. Backend decides whether to alert caregivers
//   6. Loop forever


#include <Arduino.h>
#include "IMUSensor.h"
#include "BackendClient.h"
#include "VoiceConfirm.h"

static constexpr float FALL_THRESHOLD_G = 2.5f;

IMUSensor     imu;
BackendClient backend;
VoiceConfirm  voice;

// Generate a session ID that is unique across reboots and windows.
// Format: <MAC as hex>_<millis>  e.g. "A4CF12B3E01F_45230"
// This ID links a /sensor-data call to its later /voice-response call.
static String makeSessionId() {
    char buf[32];
    snprintf(buf, sizeof(buf), "%llX_%lu",
             (unsigned long long)ESP.getEfuseMac(),
             (unsigned long)millis());
    return String(buf);
}

void setup() {
    Serial.begin(115200);
    delay(500);
    Serial.println("\n=== SENTINEL fall-detection node starting ===");

    if (!imu.begin()) {
        Serial.println("[FATAL] IMU init failed -- check SDA=21 SCL=22 and power");
        while (true) delay(1000); // halt; watchdog will reset eventually
    }
    Serial.println("[IMU] MPU6500 OK");

    if (!voice.begin()) {
        Serial.println("[WARN] Voice system failed to init -- "
                       "confirmations will not work, but fall detection still will");
    }

    backend.connect(); // non-fatal; ensureConnected() retries before each send
}

void loop() {
    // ---- 1. Collect one 3-second window at 50 Hz ----
    imu.collectWindow();
    float peak = imu.peakAccelG();
    Serial.printf("[IMU] window peak: %.3f g\n", peak);

    // ---- 2. On-device pre-filter: skip window if below threshold ----
    if (peak <= FALL_THRESHOLD_G) {
        // No significant acceleration -- discard, no network traffic
        return;
    }

    Serial.printf("[IMU] >>> %.3f g exceeds 2.5 g threshold -- sending to backend\n", peak);

    // ---- 3. POST window to /sensor-data ----
    String sessionId = makeSessionId();
    String action = backend.sendWindow(imu.window, sessionId);

    // ---- 4. If backend requests voice confirmation, run the dialog ----
    if (action == "voice_confirm") {
        Serial.println("[Flow] backend requests voice confirmation");

        voice.promptUser();
        String response = voice.getResponse(); // "fallen" | "no_help_needed" | "timeout"
        Serial.printf("[Flow] voice response: %s\n", response.c_str());

        backend.sendVoiceResponse(sessionId, response);
    }

    // action == "none" (or error): nothing more to do for this window
}