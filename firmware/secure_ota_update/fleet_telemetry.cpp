/*
 * fleet_telemetry.cpp — Device Event Reporting Implementation
 */
#include "fleet_telemetry.h"
#include "config.h"
#include <ESP8266WiFi.h>
#include <ESP8266HTTPClient.h>
#include <WiFiClientSecureBearSSL.h>
#include <ArduinoJson.h>

static String deviceId = "";
static unsigned long lastTelemetryTime = 0;

void initTelemetry() {
    deviceId = String(ESP.getChipId(), HEX);
    while (deviceId.length() < 8) deviceId = "0" + deviceId;
    Serial.printf("[Telemetry] Device ID: %s\n", deviceId.c_str());
}

String getDeviceId() { return deviceId; }
String getDeviceMac() { return WiFi.macAddress(); }

const char* eventToString(TelemetryEvent event) {
    switch (event) {
        case TelemetryEvent::BOOT_OK:           return "boot_ok";
        case TelemetryEvent::AUTH_FAILURE:       return "auth_failure";
        case TelemetryEvent::UPDATE_SUCCESS:     return "update_success";
        case TelemetryEvent::UPDATE_FAILED:      return "update_failed";
        case TelemetryEvent::ROLLBACK_BLOCKED:   return "rollback_blocked";
        case TelemetryEvent::RECOVERY_ENTERED:   return "recovery_entered";
        case TelemetryEvent::POST_VERIFY_PASS:   return "post_verify_pass";
        case TelemetryEvent::POST_VERIFY_FAIL:   return "post_verify_fail";
        case TelemetryEvent::UPDATE_AVAILABLE:   return "update_available";
        case TelemetryEvent::UPDATE_SCHEDULED:   return "update_scheduled";
        case TelemetryEvent::UPDATE_DEFERRED:    return "update_deferred";
        case TelemetryEvent::FACTORY_RESET:      return "factory_reset";
        default:                                  return "unknown";
    }
}

void reportTelemetry(TelemetryEvent event, const String& details) {
#if !ENABLE_TELEMETRY
    return;
#endif

    // Rate limiting
    if (millis() - lastTelemetryTime < TELEMETRY_MIN_INTERVAL_MS) {
        Serial.println(F("[Telemetry] Rate limited — skipping"));
        return;
    }

    if (WiFi.status() != WL_CONNECTED) {
        Serial.println(F("[Telemetry] No WiFi — skipping"));
        return;
    }

    Serial.printf("[Telemetry] Reporting: %s\n", eventToString(event));

    // Build JSON payload
    StaticJsonDocument<JSON_BUFFER_SIZE> doc;
    doc["device_id"] = deviceId;
    doc["mac"] = WiFi.macAddress();
    doc["firmware_version"] = FIRMWARE_VERSION;
    doc["firmware_version_str"] = FIRMWARE_VERSION_STRING;
    doc["event"] = eventToString(event);
    doc["details"] = details.substring(0, 128);
    doc["free_heap"] = ESP.getFreeHeap();
    doc["uptime_sec"] = millis() / 1000;
    doc["rssi"] = WiFi.RSSI();

    String payload;
    serializeJson(doc, payload);

    // Fire-and-forget HTTP POST
    WiFiClient client;
    client.setTimeout(5000);

    HTTPClient http;
    http.setTimeout(5000);
    if (http.begin(client, TELEMETRY_URL)) {
        http.addHeader("Content-Type", "application/json");
        int code = http.POST(payload);
        if (code > 0) {
            Serial.printf("[Telemetry] Sent (HTTP %d)\n", code);
        } else {
            Serial.printf("[Telemetry] Send failed: %s\n", http.errorToString(code).c_str());
        }
        http.end();
    }

    lastTelemetryTime = millis();
}
