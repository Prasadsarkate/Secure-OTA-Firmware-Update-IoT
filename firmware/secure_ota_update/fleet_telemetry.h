/*
 * fleet_telemetry.h — Device Fleet Monitoring & Event Reporting
 * 
 * Reports device events (auth failures, successful updates, recovery
 * entries, etc.) to a central telemetry server via HTTPS POST.
 * Non-blocking, rate-limited, fire-and-forget design.
 */

#ifndef FLEET_TELEMETRY_H
#define FLEET_TELEMETRY_H

#include <Arduino.h>

// Event types for telemetry reporting
enum class TelemetryEvent {
    BOOT_OK,
    AUTH_FAILURE,
    UPDATE_SUCCESS,
    UPDATE_FAILED,
    ROLLBACK_BLOCKED,
    RECOVERY_ENTERED,
    POST_VERIFY_PASS,
    POST_VERIFY_FAIL,
    UPDATE_AVAILABLE,
    UPDATE_SCHEDULED,
    UPDATE_DEFERRED,
    FACTORY_RESET
};

/**
 * Initialize the telemetry system.
 * Generates the device ID from ESP chip ID if not already set.
 */
void initTelemetry();

/**
 * Report a telemetry event to the central server.
 * Non-blocking: fails silently if server is unreachable.
 * Rate-limited: drops events if called faster than TELEMETRY_MIN_INTERVAL_MS.
 * 
 * @param event    The event type to report
 * @param details  Optional additional context (max 128 chars)
 */
void reportTelemetry(TelemetryEvent event, const String& details = "");

/**
 * Get the device's unique identifier (based on ESP chip ID).
 */
String getDeviceId();

/**
 * Get the device's MAC address as a string.
 */
String getDeviceMac();

/**
 * Convert a TelemetryEvent enum to its string representation.
 */
const char* eventToString(TelemetryEvent event);

#endif // FLEET_TELEMETRY_H
