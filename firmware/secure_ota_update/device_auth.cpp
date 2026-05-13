/*
 * device_auth.cpp — Device Authentication Token Management
 */
#include "device_auth.h"
#include "config.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

static String deviceToken = "";
static bool tokenLoaded = false;

bool initDeviceAuth() {
    Serial.println(F("[DeviceAuth] Initializing..."));
    if (!LittleFS.exists(DEVICE_TOKEN_PATH)) {
        Serial.println(F("[DeviceAuth] No token found — device not provisioned"));
        return false;
    }
    File f = LittleFS.open(DEVICE_TOKEN_PATH, "r");
    if (!f) return false;
    StaticJsonDocument<256> doc;
    if (deserializeJson(doc, f)) { f.close(); return false; }
    f.close();
    deviceToken = doc["token"] | "";
    tokenLoaded = (deviceToken.length() > 0);
    if (tokenLoaded) Serial.println(F("[DeviceAuth] Token loaded"));
    return tokenLoaded;
}

bool isDeviceRegistered() { return tokenLoaded && deviceToken.length() > 0; }

void addAuthHeaders(HTTPClient& http) {
    if (tokenLoaded) {
        http.addHeader("X-Device-Token", deviceToken);
        http.addHeader("X-Device-Id", String(ESP.getChipId(), HEX));
    }
}

String getDeviceToken() { return deviceToken; }

bool provisionDeviceToken(const String& token) {
    File f = LittleFS.open(DEVICE_TOKEN_PATH, "w");
    if (!f) return false;
    StaticJsonDocument<256> doc;
    doc["token"] = token;
    doc["chip_id"] = String(ESP.getChipId(), HEX);
    doc["provisioned_at"] = millis() / 1000;
    serializeJson(doc, f);
    f.close();
    deviceToken = token;
    tokenLoaded = true;
    Serial.println(F("[DeviceAuth] Token provisioned"));
    return true;
}

void revokeDeviceToken() {
    LittleFS.remove(DEVICE_TOKEN_PATH);
    deviceToken = "";
    tokenLoaded = false;
    Serial.println(F("[DeviceAuth] Token revoked"));
}
