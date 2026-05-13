/*
 * post_verify.h — Post-Installation Firmware Verification
 * 
 * After an OTA update and reboot, verifies the integrity of the
 * running firmware by computing its SHA-256 hash and comparing
 * against the expected hash stored before the update.
 */

#ifndef POST_VERIFY_H
#define POST_VERIFY_H

#include <Arduino.h>

/**
 * Store the expected SHA-256 hash for the firmware about to be installed.
 * Call this BEFORE rebooting into the new firmware.
 * 
 * @param sha256Hex  Hex-encoded SHA-256 hash from the manifest
 * @return true if stored successfully in LittleFS
 */
bool storeExpectedHash(const String& sha256Hex);

/**
 * Perform post-installation verification.
 * Reads the running firmware from flash, computes SHA-256,
 * and compares against the stored expected hash.
 * 
 * @return true if hashes match (firmware is intact)
 */
bool performPostInstallVerification();

/**
 * Compute SHA-256 hash of the currently running firmware image.
 * Reads the flash in STREAM_BUFFER_SIZE chunks to minimize RAM.
 * 
 * @return Hex-encoded SHA-256 hash string
 */
String computeRunningFirmwareHash();

/**
 * Check if a post-install verification is pending.
 * Returns true if an expected hash file exists (meaning we just updated).
 */
bool isPostVerifyPending();

/**
 * Clear the stored expected hash after verification completes.
 */
void clearExpectedHash();

#endif // POST_VERIFY_H
