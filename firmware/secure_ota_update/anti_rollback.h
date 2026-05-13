/*
 * anti_rollback.h — Monotonic Version Counter (Anti-Rollback Protection)
 * 
 * Stores a monotonically increasing version counter in LittleFS to
 * prevent firmware downgrades via OTA. Uses CRC32 checksum for
 * data integrity verification of the counter file.
 */

#ifndef ANTI_ROLLBACK_H
#define ANTI_ROLLBACK_H

#include <Arduino.h>
#include <LittleFS.h>
#include <ArduinoJson.h>

/**
 * Initialize the anti-rollback system.
 * Mounts LittleFS (if not already mounted) and loads the version counter.
 * Creates the counter file with defaults if it doesn't exist.
 * 
 * @return true if initialization succeeded
 */
bool initAntiRollback();

/**
 * Get the current minimum allowed firmware version.
 * Any firmware with version <= this value will be rejected.
 */
uint32_t getCurrentMinVersion();

/**
 * Get the currently running firmware version from the counter file.
 */
uint32_t getCurrentVersion();

/**
 * Check if a given firmware version is allowed to be installed.
 * 
 * @param newVersion  The version number of the candidate firmware
 * @return true if newVersion > current min_version
 */
bool isVersionAllowed(uint32_t newVersion);

/**
 * Commit a new version after successful OTA install.
 * Updates both current_version and min_version in LittleFS.
 * Call this ONLY after the new firmware has been verified.
 * 
 * @param newVersion  The version that was successfully installed
 * @return true if the counter was successfully written
 */
bool commitNewVersion(uint32_t newVersion);

/**
 * Handle a corrupted version counter file.
 * Attempts recovery by resetting to the compile-time FIRMWARE_VERSION.
 * Logs a warning event via telemetry.
 */
void corruptionRecovery();

/**
 * Compute CRC32 checksum of a string for integrity verification.
 */
uint32_t computeCRC32(const String& data);

#endif // ANTI_ROLLBACK_H
