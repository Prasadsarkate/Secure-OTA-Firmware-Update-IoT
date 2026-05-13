/*
 * secure_ota_update.ino — Main Firmware Sketch
 * 
 * Secure Firmware Update Mechanism for NodeMCU (ESP8266)
 * Integrates: Secure Boot, Anti-Rollback, Recovery Mode,
 * Device Auth, Update Scheduling, Post-Install Verification,
 * and Fleet Telemetry.
 * 
 * Libraries required (install via Arduino Library Manager):
 *   - ArduinoJson (v6+)
 *   - ESP8266 Board Package (v3.x+)
 *   
 * Board: NodeMCU 1.0 (ESP-12E Module)
 * Flash Size: 4MB (FS:1MB OTA:~1019KB)
 * CPU Frequency: 160MHz (recommended for BearSSL performance)
 */

#include "config.h"
#include "secure_boot.h"
#include "anti_rollback.h"
#include "recovery_mode.h"
#include "fleet_telemetry.h"
#include "post_verify.h"
#include "device_auth.h"
#include "update_scheduler.h"

#include <ESP8266WiFi.h>
#include <LittleFS.h>

// ============================================================
//  Setup
// ============================================================
void setup() {
    Serial.begin(115200);
    delay(100);
    Serial.println(F("\n\n"));
    Serial.println(F("╔══════════════════════════════════════════════╗"));
    Serial.println(F("║  Secure Firmware Update - NodeMCU (ESP8266)  ║"));
    Serial.printf( "║  Firmware Version: %-26s║\n", FIRMWARE_VERSION_STRING);
    Serial.printf( "║  Build Version ID: %-26u║\n", FIRMWARE_VERSION);
    Serial.println(F("╚══════════════════════════════════════════════╝"));
    Serial.printf("Free heap: %u bytes\n\n", ESP.getFreeHeap());

    // === PHASE 1: Recovery Check (before anything else) ===
    initRecovery();
    if (isRecoveryMode()) {
        return;  // Recovery mode handles everything in loop()
    }

    // === PHASE 2: Initialize subsystems ===
    
    // Mount LittleFS (may already be mounted by recovery check)
    if (!LittleFS.begin()) {
        Serial.println(F("[MAIN] LittleFS mount failed — formatting"));
        LittleFS.format();
        LittleFS.begin();
    }

    // Initialize telemetry first (other modules report to it)
    initTelemetry();

    // Initialize anti-rollback
#if ENABLE_ANTI_ROLLBACK
    if (!initAntiRollback()) {
        Serial.println(F("[MAIN] WARNING: Anti-rollback init failed"));
    }
#endif

    // Initialize device authentication
#if ENABLE_DEVICE_AUTH
    if (!initDeviceAuth()) {
        Serial.println(F("[MAIN] Device not provisioned — generate token"));
        // Auto-provision with a default token for development
        // In production, provision during factory flash
        String defaultToken = "dev-" + String(ESP.getChipId(), HEX);
        provisionDeviceToken(defaultToken);
    }
#endif

    // Initialize secure boot (BearSSL signature verifier)
#if ENABLE_SIGNATURE_CHECK
    initSecureBoot();
#endif

    // === PHASE 3: Connect to WiFi ===
    Serial.printf("[MAIN] Connecting to WiFi: %s\n", WIFI_SSID);
    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    unsigned long wifiStart = millis();
    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
        if (millis() - wifiStart > WIFI_CONNECT_TIMEOUT_MS) {
            Serial.println(F("\n[MAIN] WiFi connection timeout!"));
            break;
        }
    }

    if (WiFi.status() == WL_CONNECTED) {
        Serial.printf("\n[MAIN] Connected! IP: %s\n", WiFi.localIP().toString().c_str());
        Serial.printf("[MAIN] RSSI: %d dBm\n", WiFi.RSSI());
    }

    // === PHASE 4: Post-install verification (if we just updated) ===
#if ENABLE_POST_VERIFY
    if (isPostVerifyPending()) {
        bool verified = performPostInstallVerification();
        if (verified) {
            reportTelemetry(TelemetryEvent::POST_VERIFY_PASS, "Firmware integrity OK");
        } else {
            reportTelemetry(TelemetryEvent::POST_VERIFY_FAIL, "Hash mismatch!");
            // Don't enter recovery immediately — let boot counter handle it
        }
    }
#endif

    // === PHASE 5: Mark boot successful ===
    markBootSuccessful();

    // === PHASE 6: Initialize scheduler ===
#if ENABLE_UPDATE_SCHEDULER
    initScheduler();
#endif

    Serial.println(F("\n[MAIN] ✓ All systems initialized"));
    Serial.printf("[MAIN] Free heap: %u bytes\n", ESP.getFreeHeap());
    Serial.println(F("========================================\n"));
}

// ============================================================
//  Main Loop
// ============================================================
void loop() {
    // Recovery mode has its own loop
    if (isRecoveryMode()) {
        handleRecoveryLoop();
        return;
    }

    // Normal operation — check for updates on schedule
#if ENABLE_UPDATE_SCHEDULER
    if (isTimeToCheck()) {
        Serial.println(F("[MAIN] Scheduled update check..."));

        bool manualRequest = isManualUpdateRequested();

        // Check maintenance window (skip for manual requests)
        if (!manualRequest && !isInMaintenanceWindow()) {
            Serial.println(F("[MAIN] Outside maintenance window — deferring"));
            reportTelemetry(TelemetryEvent::UPDATE_DEFERRED, "Outside window");
            markCheckCompleted();
        } else {
            // Perform secure OTA update
            SecureOTAResult result = performSecureOTA();
            Serial.printf("[MAIN] OTA result: %s\n", otaResultToString(result));
            markCheckCompleted();
        }
    }
#endif

    // === Your application logic goes here ===
    // Example: sensor reading, actuator control, MQTT, etc.

    delay(100);  // Prevent tight loop, allow WiFi stack processing
}
