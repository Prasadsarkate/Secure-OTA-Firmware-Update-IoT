/*
 * anti_rollback.cpp — Monotonic Version Counter Implementation
 */
#include "anti_rollback.h"
#include "config.h"
#include "fleet_telemetry.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

static uint32_t cachedMinVersion = 0;
static uint32_t cachedCurrentVersion = 0;
static bool initialized = false;

uint32_t computeCRC32(const String& data) {
    uint32_t crc = 0xFFFFFFFF;
    for (size_t i = 0; i < data.length(); i++) {
        crc ^= (uint8_t)data[i];
        for (int j = 0; j < 8; j++) {
            crc = (crc >> 1) ^ (0xEDB88320 & -(crc & 1));
        }
    }
    return ~crc;
}

static bool writeCounterFile(uint32_t minVer, uint32_t curVer) {
    StaticJsonDocument<256> doc;
    doc["min_version"] = minVer;
    doc["current_version"] = curVer;
    doc["last_update_ts"] = millis() / 1000;
    String dataStr;
    serializeJson(doc, dataStr);
    doc["crc32"] = computeCRC32(dataStr);

    File f = LittleFS.open(VERSION_COUNTER_PATH, "w");
    if (!f) return false;
    serializeJson(doc, f);
    f.close();
    Serial.printf("[AntiRollback] Written: min=%u, current=%u\n", minVer, curVer);
    return true;
}

static bool readCounterFile(uint32_t& minVer, uint32_t& curVer) {
    if (!LittleFS.exists(VERSION_COUNTER_PATH)) return false;
    File f = LittleFS.open(VERSION_COUNTER_PATH, "r");
    if (!f) return false;
    StaticJsonDocument<256> doc;
    if (deserializeJson(doc, f)) { f.close(); return false; }
    f.close();

    minVer = doc["min_version"] | 0;
    curVer = doc["current_version"] | 0;
    uint32_t storedCrc = doc["crc32"] | 0;

    // Verify CRC
    StaticJsonDocument<256> vDoc;
    vDoc["min_version"] = minVer;
    vDoc["current_version"] = curVer;
    vDoc["last_update_ts"] = doc["last_update_ts"] | 0;
    String vs;
    serializeJson(vDoc, vs);
    if (computeCRC32(vs) != storedCrc) {
        Serial.println(F("[AntiRollback] CRC32 MISMATCH"));
        return false;
    }
    return true;
}

bool initAntiRollback() {
    Serial.println(F("[AntiRollback] Initializing..."));
    if (!LittleFS.begin()) {
        LittleFS.format();
        if (!LittleFS.begin()) return false;
    }
    if (!LittleFS.exists("/sys")) LittleFS.mkdir("/sys");

    uint32_t minVer, curVer;
    if (readCounterFile(minVer, curVer)) {
        cachedMinVersion = minVer;
        cachedCurrentVersion = curVer;
    } else {
        cachedMinVersion = FIRMWARE_VERSION;
        cachedCurrentVersion = FIRMWARE_VERSION;
        writeCounterFile(cachedMinVersion, cachedCurrentVersion);
    }
    initialized = true;
    return true;
}

uint32_t getCurrentMinVersion() { return cachedMinVersion; }
uint32_t getCurrentVersion() { return cachedCurrentVersion; }

bool isVersionAllowed(uint32_t newVersion) {
    if (!initialized) return true;
    bool allowed = (newVersion > cachedMinVersion);
    Serial.printf("[AntiRollback] v%u vs min=%u → %s\n", newVersion, cachedMinVersion, allowed ? "OK" : "BLOCKED");
    return allowed;
}

bool commitNewVersion(uint32_t newVersion) {
    if (newVersion <= cachedMinVersion) return false;
    cachedMinVersion = newVersion;
    cachedCurrentVersion = newVersion;
    return writeCounterFile(cachedMinVersion, cachedCurrentVersion);
}

void corruptionRecovery() {
    Serial.println(F("[AntiRollback] Corruption recovery — resetting"));
    cachedMinVersion = FIRMWARE_VERSION;
    cachedCurrentVersion = FIRMWARE_VERSION;
    writeCounterFile(cachedMinVersion, cachedCurrentVersion);
}
