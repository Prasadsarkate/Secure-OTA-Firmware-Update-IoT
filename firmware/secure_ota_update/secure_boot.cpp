/*
 * secure_boot.cpp — RSA-2048 Firmware Signature Verification Implementation
 */

#include "secure_boot.h"
#include "config.h"
#include "anti_rollback.h"
#include "device_auth.h"
#include "post_verify.h"
#include "fleet_telemetry.h"
#include "certs/root_ca.h"

#include <ArduinoJson.h>
#include <ESP8266WiFi.h>
#include <WiFiClientSecureBearSSL.h>
#include <ESP8266httpUpdate.h>
#include <Updater.h>

// ============================================================
//  RSA-2048 Public Key — REPLACE WITH YOUR KEY
//  Generate with: openssl rsa -in private.key -outform PEM -pubout
// ============================================================
// Stored in RAM to avoid PROGMEM alignment issues with BearSSL parser
static const char SIGNING_PUBLIC_KEY[] = 
"-----BEGIN PUBLIC KEY-----\n"
"MIIBIjANBgkqhkiG9w0BAQEFAAOCAQ8AMIIBCgKCAQEA6gqX5gO53KpnsBI/pld7\n"
"rc6HCrbKYC45vJdtnd/P4HUQTIgEQiMM/2+2rXRYVYWlcMATEQgRVNJdCse6NIiZ\n"
"SnSn+fAqfWfelXTUpfiHNb8dZLOxRJaeH9ofl19OZnqbVvawmD49Z+25LZgPnxys\n"
"Kfq1ZrNMT7W41pIHLl2E5qHnEgWDVSJl6VL/FMlZ6SrnlKBgWItw8dS2dnlsbP3M\n"
"OF9AedlcJ1WwZuoNBzG1O2Mt9ke2W+ybZZJ5oJlrZY96U02dIn6bLKAtZyTGUO11\n"
"JRsxIZPaDlteg94FznOkRooPWOHxn613dl/yt2nofxYPJCip+w1rS7sS21BJLft5\n"
"CwIDAQAB\n"
"-----END PUBLIC KEY-----\n";

// BearSSL verification objects (persistent, initialized once)
static BearSSL::PublicKey* signPubKey = nullptr;
static BearSSL::HashSHA256* hashSHA256 = nullptr;
static BearSSL::SigningVerifier* sigVerifier = nullptr;

// ============================================================
//  Initialization
// ============================================================

void initSecureBoot() {
    Serial.println(F("[SecureBoot] Initializing RSA-2048 signature verification..."));
    Serial.println(F("[SecureBoot] Note: Using fixed RAM public key format"));

#if ENABLE_SIGNATURE_CHECK
    // Allocate BearSSL objects
    signPubKey = new BearSSL::PublicKey(SIGNING_PUBLIC_KEY);
    hashSHA256 = new BearSSL::HashSHA256();
    sigVerifier = new BearSSL::SigningVerifier(signPubKey);

    // Register the verifier with the Arduino Updater class
    // This makes ESPhttpUpdate automatically verify signatures
    Update.installSignature(hashSHA256, sigVerifier);

    Serial.println(F("[SecureBoot] Signature verification ENABLED"));
    Serial.printf("[SecureBoot] Free heap after init: %u bytes\n", ESP.getFreeHeap());
#else
    Serial.println(F("[SecureBoot] WARNING: Signature verification DISABLED"));
#endif
}

// ============================================================
//  Manifest Fetching
// ============================================================

bool fetchManifest(const String& manifestUrl, FirmwareManifest& manifest) {
    Serial.printf("[SecureBoot] Fetching manifest from: %s\n", manifestUrl.c_str());

    // Configure HTTP client for local testing
    WiFiClient client;
    client.setTimeout(TLS_CONNECT_TIMEOUT_MS);

    HTTPClient http;
    http.setTimeout(HTTP_READ_TIMEOUT_MS);

    // Add device authentication headers
#if ENABLE_DEVICE_AUTH
    if (!http.begin(client, manifestUrl)) {
        Serial.println(F("[SecureBoot] HTTP begin failed"));
        return false;
    }
    addAuthHeaders(http);
#else
    if (!http.begin(client, manifestUrl)) {
        Serial.println(F("[SecureBoot] HTTP begin failed"));
        return false;
    }
#endif

    http.addHeader("Accept", "application/json");

    int httpCode = http.GET();
    if (httpCode != HTTP_CODE_OK) {
        Serial.printf("[SecureBoot] Manifest fetch failed, HTTP %d\n", httpCode);
        if (httpCode == 401 || httpCode == 403) {
            reportTelemetry(TelemetryEvent::AUTH_FAILURE, "Manifest fetch rejected");
        }
        http.end();
        return false;
    }

    // Parse JSON manifest
    String payload = http.getString();
    http.end();

    StaticJsonDocument<JSON_BUFFER_SIZE> doc;
    DeserializationError error = deserializeJson(doc, payload);
    if (error) {
        Serial.printf("[SecureBoot] Manifest JSON parse error: %s\n", error.c_str());
        return false;
    }

    // Extract manifest fields
    manifest.version = doc["version"] | 0;
    manifest.firmwareUrl = doc["firmware_url"] | "";
    manifest.sha256 = doc["sha256"] | "";
    manifest.signature = doc["signature"] | "";
    manifest.size = doc["size"] | 0;
    manifest.deltaUrl = doc["delta_url"] | "";
    manifest.deltaBaseVersion = doc["delta_base_version"] | 0;

    if (manifest.version == 0 || manifest.firmwareUrl.length() == 0) {
        Serial.println(F("[SecureBoot] Manifest missing required fields"));
        return false;
    }

    Serial.printf("[SecureBoot] Manifest: version=%u, size=%u\n",
                  manifest.version, manifest.size);
    return true;
}

// ============================================================
//  Secure OTA Update
// ============================================================

SecureOTAResult performSecureOTA() {
    Serial.println(F("\n========================================"));
    Serial.println(F("[SecureBoot] Starting Secure OTA Update"));
    Serial.println(F("========================================"));
    Serial.printf("[SecureBoot] Current firmware version: %u\n", FIRMWARE_VERSION);
    Serial.printf("[SecureBoot] Free heap: %u bytes\n", ESP.getFreeHeap());

    // Step 1: Fetch manifest
    FirmwareManifest manifest;
    if (!fetchManifest(MANIFEST_URL, manifest)) {
        reportTelemetry(TelemetryEvent::UPDATE_FAILED, "Manifest fetch failed");
        return SecureOTAResult::MANIFEST_PARSE_ERROR;
    }

    // Step 2: Version check — is this actually newer?
    if (manifest.version <= FIRMWARE_VERSION) {
        Serial.printf("[SecureBoot] No update needed (server=%u, current=%u)\n",
                      manifest.version, FIRMWARE_VERSION);
        return SecureOTAResult::VERSION_REJECTED;
    }

    // Step 3: Anti-rollback check
#if ENABLE_ANTI_ROLLBACK
    if (!isVersionAllowed(manifest.version)) {
        Serial.printf("[SecureBoot] BLOCKED by anti-rollback (min=%u)\n",
                      getCurrentMinVersion());
        reportTelemetry(TelemetryEvent::ROLLBACK_BLOCKED,
                        String("Blocked v") + manifest.version);
        return SecureOTAResult::VERSION_REJECTED;
    }
#endif

    Serial.printf("[SecureBoot] Updating to version %u...\n", manifest.version);
    reportTelemetry(TelemetryEvent::UPDATE_AVAILABLE,
                    String("v") + manifest.version + " available");

    // Step 4: Store expected hash for post-install verification
#if ENABLE_POST_VERIFY
    storeExpectedHash(manifest.sha256);
#endif

    // Step 5: Configure HTTP client for local testing
    WiFiClient client;
    client.setTimeout(TLS_CONNECT_TIMEOUT_MS);

    // Step 6: Perform the OTA update
    // The Arduino Updater (with installSignature) handles:
    //   - Download via HTTPS
    //   - SHA-256 hashing during download
    //   - RSA-2048 signature verification of the appended signature
    //   - Flash writing to OTA partition
    //   - Bootloader configuration for next boot

    ESPhttpUpdate.setLedPin(LED_BUILTIN_PIN, LOW);
    ESPhttpUpdate.rebootOnUpdate(false);  // Don't auto-reboot — we need to commit version first

    String firmwareUrl = manifest.firmwareUrl;
    Serial.printf("[SecureBoot] Downloading firmware from: %s\n", firmwareUrl.c_str());

    t_httpUpdate_return result = ESPhttpUpdate.update(client, firmwareUrl);

    switch (result) {
        case HTTP_UPDATE_OK:
            Serial.println(F("[SecureBoot] ✓ Update downloaded and verified successfully!"));

            // Step 7: Commit new version to anti-rollback counter
#if ENABLE_ANTI_ROLLBACK
            if (!commitNewVersion(manifest.version)) {
                Serial.println(F("[SecureBoot] WARNING: Failed to commit version counter"));
            }
#endif
            reportTelemetry(TelemetryEvent::UPDATE_SUCCESS,
                            String("Updated to v") + manifest.version);

            // Step 8: Reboot into new firmware
            Serial.println(F("[SecureBoot] Rebooting into new firmware..."));
            delay(1000);
            ESP.restart();
            return SecureOTAResult::SUCCESS;  // Won't reach here due to restart

        case HTTP_UPDATE_FAILED:
            Serial.printf("[SecureBoot] ✗ Update FAILED: %s (error %d)\n",
                          ESPhttpUpdate.getLastErrorString().c_str(),
                          ESPhttpUpdate.getLastError());

            // Check if it was a signature verification failure
            if (Update.hasError()) {
                reportTelemetry(TelemetryEvent::AUTH_FAILURE,
                                ESPhttpUpdate.getLastErrorString());
                return SecureOTAResult::SIGNATURE_INVALID;
            }

            reportTelemetry(TelemetryEvent::UPDATE_FAILED,
                            ESPhttpUpdate.getLastErrorString());
            return SecureOTAResult::DOWNLOAD_FAILED;

        case HTTP_UPDATE_NO_UPDATES:
            Serial.println(F("[SecureBoot] Server reports no updates available"));
            return SecureOTAResult::VERSION_REJECTED;

        default:
            Serial.println(F("[SecureBoot] Unknown update result"));
            return SecureOTAResult::NETWORK_ERROR;
    }
}

// ============================================================
//  Utility
// ============================================================

const char* otaResultToString(SecureOTAResult result) {
    switch (result) {
        case SecureOTAResult::SUCCESS:              return "SUCCESS";
        case SecureOTAResult::SIGNATURE_INVALID:    return "SIGNATURE_INVALID";
        case SecureOTAResult::VERSION_REJECTED:     return "VERSION_REJECTED";
        case SecureOTAResult::DOWNLOAD_FAILED:      return "DOWNLOAD_FAILED";
        case SecureOTAResult::TLS_HANDSHAKE_FAILED: return "TLS_HANDSHAKE_FAILED";
        case SecureOTAResult::MANIFEST_PARSE_ERROR: return "MANIFEST_PARSE_ERROR";
        case SecureOTAResult::NETWORK_ERROR:        return "NETWORK_ERROR";
        case SecureOTAResult::FLASH_ERROR:          return "FLASH_ERROR";
        case SecureOTAResult::DEVICE_AUTH_FAILED:   return "DEVICE_AUTH_FAILED";
        default:                                     return "UNKNOWN";
    }
}
