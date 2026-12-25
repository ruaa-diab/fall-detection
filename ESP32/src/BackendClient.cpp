// BackendClient.cpp
#include "BackendClient.h"

bool BackendClient::connect() {
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASS);

    Serial.printf("[WiFi] Connecting to %s", WIFI_SSID);
    for (int i = 0; i < 40 && WiFi.status() != WL_CONNECTED; i++) {
        delay(500);
        Serial.print('.');
    }
    Serial.println();

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[WiFi] Connection failed -- will retry before each send");
        return false;
    }

    Serial.printf("[WiFi] Connected -- IP %s\n", WiFi.localIP().toString().c_str());
    return true;
}

void BackendClient::ensureConnected() {
    if (WiFi.status() != WL_CONNECTED) {
        Serial.println("[WiFi] Link dropped -- reconnecting...");
        connect();
    }
}

String BackendClient::buildWindowJson(const float window[][6],
                                      const String& sessionId) {
    String body;
    body.reserve(10500);
    body = F("{\"readings\":[");

    for (int i = 0; i < WINDOW_SIZE; i++) {
        for (int j = 0; j < 6; j++) {
            if (i > 0 || j > 0) body += ',';
            body += String(window[i][j], 5);
        }
    }

    body += F("],\"session_id\":\"");
    body += sessionId;
    body += F("\",\"subject_id\":\"");
    body += SUBJECT_ID;
    body += F("\",\"user_id\":\"");
    body += USER_ID;
    body += F("\"}");

    return body;
}

String BackendClient::sendWindow(const float window[][6],
                                 const String& sessionId) {
    ensureConnected();

    String body = buildWindowJson(window, sessionId);
    String url  = String("http://") + SERVER_IP + ":8000/sensor-data";

    HTTPClient http;
    http.begin(url);
    http.addHeader("Content-Type", "application/json");
    http.setTimeout(15000);

    Serial.printf("[HTTP] POST %s (%u bytes)\n", url.c_str(), body.length());

    int code = http.POST(body);

    if (code <= 0) {
        Serial.printf("[HTTP] POST failed: %s -- retrying...\n",
                      http.errorToString(code).c_str());
        http.end();
        delay(1000);
        ensureConnected();
        http.begin(url);
        http.addHeader("Content-Type", "application/json");
        http.setTimeout(15000);
        code = http.POST(body);
        if (code <= 0) {
            Serial.println("[HTTP] Retry also failed");
            http.end();
            return "";
        }
    }

    if (code != 200) {
        Serial.printf("[HTTP] HTTP code: %d\n", code);
        Serial.println(http.getString());
        http.end();
        return "";
    }

    String resp = http.getString();
    http.end();

    int start = resp.indexOf("\"action\":\"");
    if (start < 0) return "";
    start += 10;
    int end = resp.indexOf('"', start);
    if (end < 0) return "";

    String action = resp.substring(start, end);
    Serial.printf("[Backend] action=%s  resp=%s\n", action.c_str(), resp.c_str());
    return action;
}

bool BackendClient::sendVoiceResponse(const String& sessionId,
                                      const String& response) {
    ensureConnected();

    String body = String(F("{\"session_id\":\"")) + sessionId +
                  F("\",\"response\":\"") + response +
                  F("\",\"user_id\":\"") + USER_ID + F("\"}");

    String url = String("http://") + SERVER_IP + ":8000/voice-response";

    HTTPClient http;
    http.begin(url);
    http.addHeader("Content-Type", "application/json");

    int code = http.POST(body);
    http.end();

    Serial.printf("[Backend] /voice-response HTTP %d\n", code);
    return code == 200;
}