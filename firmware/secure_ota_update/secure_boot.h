/*
 * secure_boot.h — RSA-2048 Firmware Signature Verification
 * 
 * Uses BearSSL (built into ESP8266 Arduino core) to verify firmware
 * signatures before allowing OTA updates. Implements PKCS#1 v1.5
 * with SHA-256 hashing.
 * 
 * The public key is embedded in PROGMEM to minimize RAM usage.
 */

#ifndef SECURE_BOOT_H
#define SECURE_BOOT_H

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WiFiClientSecureBearSSL.h>
#include <ESP8266httpUpdate.h>
#include <Updater.h>

// Result codes for secure OTA operations
enum class SecureOTAResult {
    SUCCESS,
    SIGNATURE_INVALID,
    VERSION_REJECTED,
    DOWNLOAD_FAILED,
    TLS_HANDSHAKE_FAILED,
    MANIFEST_PARSE_ERROR,
    NETWORK_ERROR,
    FLASH_ERROR,
    DEVICE_AUTH_FAILED
};

// Manifest data parsed from server JSON
struct FirmwareManifest {
    uint32_t version;
    String firmwareUrl;
    String sha256;
    String signature;      // Base64-encoded
    uint32_t size;
    String deltaUrl;       // Empty if no delta available
    uint32_t deltaBaseVersion;
};

/**
 * Initialize the BearSSL signature verification system.
 * Must be called once during setup() before any OTA operations.
 */
void initSecureBoot();

/**
 * Fetch and parse the firmware manifest from the update server.
 * Validates TLS certificate and device authentication.
 * 
 * @param manifestUrl  HTTPS URL of the manifest endpoint
 * @param manifest     Output: parsed manifest data
 * @return true if manifest was successfully fetched and parsed
 */
bool fetchManifest(const String& manifestUrl, FirmwareManifest& manifest);

/**
 * Perform a full secure OTA update with all verification steps:
 * 1. TLS handshake with certificate pinning
 * 2. Device authentication
 * 3. Manifest fetch + version check
 * 4. Anti-rollback validation
 * 5. Firmware download with signature verification
 * 6. Post-install hash storage for self-check after reboot
 * 
 * @return SecureOTAResult indicating success or specific failure reason
 */
SecureOTAResult performSecureOTA();

/**
 * Get a human-readable string for a SecureOTAResult code.
 */
const char* otaResultToString(SecureOTAResult result);

#endif // SECURE_BOOT_H
