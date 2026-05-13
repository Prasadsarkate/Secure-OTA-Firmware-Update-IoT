/*
 * recovery_mode.h — Boot Watchdog & Factory Reset
 * 
 * Implements a safe recovery strategy for ESP8266 using a boot-count
 * watchdog. If the device fails to boot successfully 3 consecutive
 * times, it enters Recovery Mode (WiFi AP + HTTP upload server).
 * Also supports GPIO0 (FLASH button) hardware trigger.
 */

#ifndef RECOVERY_MODE_H
#define RECOVERY_MODE_H

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <ESP8266WebServer.h>
#include <LittleFS.h>

/**
 * Initialize the recovery system. Call early in setup().
 * - Reads boot counter from LittleFS
 * - Checks GPIO0 hardware trigger
 * - Increments boot counter
 * - Enters recovery mode if threshold exceeded or GPIO held
 */
void initRecovery();

/**
 * Check if the device is currently in Recovery Mode.
 */
bool isRecoveryMode();

/**
 * Mark the current boot as successful.
 * Resets the boot counter to 0. Call this after WiFi connects
 * and basic health checks pass (within BOOT_SUCCESS_WINDOW_MS).
 */
void markBootSuccessful();

/**
 * Enter Recovery Mode:
 * - Start WiFi AP (NodeMCU-Recovery-XXXX)
 * - Serve HTTP page for manual firmware upload
 * - Blink LED in SOS pattern
 * - Block normal execution (infinite loop serving HTTP)
 */
void enterRecoveryMode();

/**
 * Handle recovery mode HTTP server loop.
 * Call this in the main loop() if isRecoveryMode() is true.
 */
void handleRecoveryLoop();

/**
 * Factory reset: erase all LittleFS data and restart.
 * Resets version counter, boot counter, device token, schedule.
 */
void factoryReset();

/**
 * Get current boot count (for telemetry/diagnostics).
 */
uint8_t getBootCount();

#endif // RECOVERY_MODE_H
