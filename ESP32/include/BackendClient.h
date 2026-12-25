// BackendClient.h
// Handles all Wi-Fi and HTTP communication with the Python backend.

#ifndef BACKENDCLIENT_H
#define BACKENDCLIENT_H

#include <Arduino.h>
#include <WiFi.h>
#include <HTTPClient.h>
#include "IMUSensor.h"   // for WINDOW_SIZE
#include "config.h"      // real WIFI_SSID, WIFI_PASS, SERVER_IP, SUBJECT_ID
                          // live here (gitignored). Copy config.h.example to
                          // config.h and fill in your real values -- do NOT
                          // add WIFI_SSID/WIFI_PASS/SERVER_IP/SUBJECT_ID here.

class BackendClient {
public:
    // Connects to Wi-Fi. Returns true on success. Safe to call multiple times.
    bool connect();

    // Checks Wi-Fi is still connected, reconnects if it dropped.
    void ensureConnected();

    // Sends one window of sensor data to POST /sensor-data.
    // Returns the "action" field from the backend's JSON response
    // ("voice_confirm", "none", or "" on error).
    String sendWindow(const float window[][6], const String& sessionId);

    // Sends the user's voice response to POST /voice-response.
    // Returns true if the backend accepted it (HTTP 200).
    bool sendVoiceResponse(const String& sessionId, const String& response);

private:
    // Builds the JSON body for /sensor-data manually (no JSON library needed).
    String buildWindowJson(const float window[][6], const String& sessionId);
};

#endif