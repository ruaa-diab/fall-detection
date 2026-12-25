// // main.cpp
// // Main entry point for the SENTINEL fall-detection ESP32 firmware.
// //
// // FLOW (matches Figure 3.1 in the report):
// //   1. Read MPU6500 -> collect 3-second window (150 samples @ 50Hz)
// //   2. Check peak acceleration against 2.5g threshold (Stage 1, on-device)
// //   3. If exceeded -> send window to backend over Wi-Fi (Stage 2 happens there)
// //   4. If backend says "voice_confirm" -> play prompt, listen, send response
// //   5. Backend decides whether to alert caregivers
// //   6. Loop forever


// #include <Arduino.h>
// #include "IMUSensor.h"
// #include "BackendClient.h"
// #include "VoiceConfirm.h"

// static constexpr float FALL_THRESHOLD_G = 2.5f;

// IMUSensor     imu;
// BackendClient backend;
// VoiceConfirm  voice;

// // Generate a session ID that is unique across reboots and windows.
// // Format: <MAC as hex>_<millis>  e.g. "A4CF12B3E01F_45230"
// // This ID links a /sensor-data call to its later /voice-response call.
// static String makeSessionId() {
//     char buf[32];
//     snprintf(buf, sizeof(buf), "%llX_%lu",
//              (unsigned long long)ESP.getEfuseMac(),
//              (unsigned long)millis());
//     return String(buf);
// }

// void setup() {
//     Serial.begin(115200);
//     delay(500);
//     Serial.println("\n=== SENTINEL fall-detection node starting ===");

//     if (!imu.begin()) {
//         Serial.println("[FATAL] IMU init failed -- check SDA=21 SCL=22 and power");
//         while (true) delay(1000); // halt; watchdog will reset eventually
//     }
//     Serial.println("[IMU] MPU6500 OK");

//     if (!voice.begin()) {
//         Serial.println("[WARN] Voice system failed to init -- "
//                        "confirmations will not work, but fall detection still will");
//     }

//     backend.connect(); // non-fatal; ensureConnected() retries before each send
// }
// void loop() {
//     // Collect one 3-second window
//     imu.collectWindow();

//     float peak = imu.peakAccelG();
//     int label = (peak > FALL_THRESHOLD_G) ? 1 : 0;

//     // ---------- PRINT WINDOW ----------
//     Serial.println("WINDOW_START");

//     for (int i = 0; i < WINDOW_SIZE; i++) {
//         Serial.printf("%.5f,%.5f,%.5f,%.5f,%.5f,%.5f\n",
//                       imu.window[i][0],
//                       imu.window[i][1],
//                       imu.window[i][2],
//                       imu.window[i][3],
//                       imu.window[i][4],
//                       imu.window[i][5]);
//     }

//     Serial.printf("LABEL:%d\n", label);
//     Serial.println("WINDOW_END");

//     // If no fall, skip backend
//     if (label == 0)
//         return;

//     Serial.printf("[IMU] Peak %.3f g -> sending to backend\n", peak);

//     String sessionId = makeSessionId();
//     String action = backend.sendWindow(imu.window, sessionId);

//     if (action == "voice_confirm") {

//         voice.promptUser();

//         String response = voice.getResponse();

//         backend.sendVoiceResponse(sessionId, response);
//     }
// }