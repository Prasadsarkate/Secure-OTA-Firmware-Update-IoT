/*
 * post_verify.cpp — Post-Installation SHA-256 Verification
 */
#include "post_verify.h"
#include "config.h"
#include <LittleFS.h>
#include <ArduinoJson.h>

// BearSSL SHA-256
extern "C" {
#include <bearssl/bearssl_hash.h>
}

bool storeExpectedHash(const String& sha256Hex) {
    File f = LittleFS.open(EXPECTED_HASH_PATH, "w");
    if (!f) return false;
    StaticJsonDocument<128> doc;
    doc["sha256"] = sha256Hex;
    doc["timestamp"] = millis() / 1000;
    serializeJson(doc, f);
    f.close();
    Serial.printf("[PostVerify] Stored expected hash: %s\n", sha256Hex.substring(0, 16).c_str());
    return true;
}

bool isPostVerifyPending() {
    return LittleFS.exists(EXPECTED_HASH_PATH);
}

void clearExpectedHash() {
    LittleFS.remove(EXPECTED_HASH_PATH);
    Serial.println(F("[PostVerify] Cleared expected hash"));
}

String computeRunningFirmwareHash() {
    uint32_t sketchSize = ESP.getSketchSize();
    Serial.printf("[PostVerify] Computing SHA-256 of %u bytes...\n", sketchSize);

    br_sha256_context ctx;
    br_sha256_init(&ctx);

    uint8_t buf[STREAM_BUFFER_SIZE];
    uint32_t offset = 0;

    while (offset < sketchSize) {
        uint32_t chunkSize = min((uint32_t)STREAM_BUFFER_SIZE, sketchSize - offset);
        if (!ESP.flashRead(0x40200000 + offset, (uint32_t*)buf, chunkSize)) {
            Serial.println(F("[PostVerify] Flash read error!"));
            return "";
        }
        br_sha256_update(&ctx, buf, chunkSize);
        offset += chunkSize;
        yield();  // Prevent WDT reset during long reads
    }

    uint8_t hash[SHA256_HASH_SIZE];
    br_sha256_out(&ctx, hash);

    // Convert to hex string
    String hexHash = "";
    for (int i = 0; i < SHA256_HASH_SIZE; i++) {
        if (hash[i] < 0x10) hexHash += "0";
        hexHash += String(hash[i], HEX);
    }

    Serial.printf("[PostVerify] Computed hash: %s\n", hexHash.substring(0, 16).c_str());
    return hexHash;
}

bool performPostInstallVerification() {
    if (!isPostVerifyPending()) {
        Serial.println(F("[PostVerify] No pending verification"));
        return true;
    }

    Serial.println(F("[PostVerify] === Post-Install Verification ==="));

    // Read expected hash
    File f = LittleFS.open(EXPECTED_HASH_PATH, "r");
    if (!f) {
        Serial.println(F("[PostVerify] Cannot read expected hash file"));
        clearExpectedHash();
        return false;
    }

    StaticJsonDocument<128> doc;
    if (deserializeJson(doc, f)) { f.close(); clearExpectedHash(); return false; }
    f.close();

    String expectedHash = doc["sha256"] | "";
    if (expectedHash.length() == 0) {
        clearExpectedHash();
        return false;
    }

    // Compute actual hash
    String actualHash = computeRunningFirmwareHash();
    if (actualHash.length() == 0) {
        clearExpectedHash();
        return false;
    }

    // Compare
    bool match = expectedHash.equalsIgnoreCase(actualHash);
    if (match) {
        Serial.println(F("[PostVerify] ✓ Firmware integrity VERIFIED"));
    } else {
        Serial.println(F("[PostVerify] ✗ HASH MISMATCH — firmware may be corrupt!"));
        Serial.printf("[PostVerify] Expected: %s\n", expectedHash.c_str());
        Serial.printf("[PostVerify] Actual:   %s\n", actualHash.c_str());
    }

    clearExpectedHash();
    return match;
}
