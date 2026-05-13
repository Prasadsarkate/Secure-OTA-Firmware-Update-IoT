/*
 * update_scheduler.cpp — Update Scheduling Implementation
 */
#include "update_scheduler.h"
#include "config.h"
#include "fleet_telemetry.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <time.h>

static unsigned long checkIntervalMs = DEFAULT_CHECK_INTERVAL_MS;
static uint8_t windowStart = MAINTENANCE_WINDOW_START;
static uint8_t windowEnd = MAINTENANCE_WINDOW_END;
static unsigned long lastCheckTime = 0;
static bool manualUpdateRequested = false;
static bool schedulerReady = false;

static void loadScheduleConfig() {
    if (!LittleFS.exists(SCHEDULE_CONFIG_PATH)) return;
    File f = LittleFS.open(SCHEDULE_CONFIG_PATH, "r");
    if (!f) return;
    StaticJsonDocument<256> doc;
    if (deserializeJson(doc, f)) { f.close(); return; }
    f.close();
    checkIntervalMs = doc["interval_ms"] | DEFAULT_CHECK_INTERVAL_MS;
    windowStart = doc["window_start"] | MAINTENANCE_WINDOW_START;
    windowEnd = doc["window_end"] | MAINTENANCE_WINDOW_END;
}

void initScheduler() {
    Serial.println(F("[Scheduler] Initializing..."));
    loadScheduleConfig();

    // Sync NTP time
    configTime(NTP_OFFSET_SEC, 0, NTP_SERVER);
    Serial.println(F("[Scheduler] NTP sync initiated"));

    lastCheckTime = millis() - checkIntervalMs; // Force immediate check on boot
    schedulerReady = true;
    Serial.printf("[Scheduler] Interval: %lu ms, Window: %02d:00-%02d:00\n",
                  checkIntervalMs, windowStart, windowEnd);
}

bool isTimeToCheck() {
    if (!schedulerReady) return false;
    if (manualUpdateRequested) return true;
    return (millis() - lastCheckTime) >= checkIntervalMs;
}

bool isInMaintenanceWindow() {
    time_t now = time(nullptr);
    if (now < 100000) return true;  // NTP not synced yet — allow updates
    struct tm* timeinfo = localtime(&now);
    int hour = timeinfo->tm_hour;

    if (windowStart <= windowEnd) {
        return (hour >= windowStart && hour < windowEnd);
    } else {
        // Window crosses midnight (e.g., 22:00–04:00)
        return (hour >= windowStart || hour < windowEnd);
    }
}

bool checkForUpdates() {
    // This is a lightweight check — actual manifest fetching
    // is handled by secure_boot.cpp's performSecureOTA()
    Serial.println(F("[Scheduler] Update check triggered"));
    markCheckCompleted();
    return true;  // Signal to main loop to proceed with OTA
}

void triggerManualUpdate() {
    Serial.println(F("[Scheduler] Manual update requested"));
    manualUpdateRequested = true;
    reportTelemetry(TelemetryEvent::UPDATE_SCHEDULED, "Manual trigger");
}

bool isManualUpdateRequested() {
    bool req = manualUpdateRequested;
    manualUpdateRequested = false;
    return req;
}

unsigned long getNextCheckTime() {
    unsigned long elapsed = millis() - lastCheckTime;
    if (elapsed >= checkIntervalMs) return 0;
    return checkIntervalMs - elapsed;
}

void markCheckCompleted() {
    lastCheckTime = millis();
    manualUpdateRequested = false;
}

bool updateScheduleConfig(unsigned long intervalMs, uint8_t winStart, uint8_t winEnd) {
    checkIntervalMs = intervalMs;
    windowStart = winStart;
    windowEnd = winEnd;

    File f = LittleFS.open(SCHEDULE_CONFIG_PATH, "w");
    if (!f) return false;
    StaticJsonDocument<256> doc;
    doc["interval_ms"] = intervalMs;
    doc["window_start"] = winStart;
    doc["window_end"] = winEnd;
    serializeJson(doc, f);
    f.close();
    return true;
}
