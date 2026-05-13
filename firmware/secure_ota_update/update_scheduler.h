/*
 * update_scheduler.h — Automated Update Scheduling
 * 
 * Manages automatic update checking intervals, maintenance windows,
 * and manual override triggers. Schedule configuration is persisted
 * in LittleFS.
 */

#ifndef UPDATE_SCHEDULER_H
#define UPDATE_SCHEDULER_H

#include <Arduino.h>

/**
 * Initialize the update scheduler.
 * Loads schedule configuration from LittleFS.
 * Sets up NTP time synchronization.
 */
void initScheduler();

/**
 * Check if it's time to poll for updates based on the configured interval.
 * Call this in the main loop().
 * 
 * @return true if enough time has elapsed since the last check
 */
bool isTimeToCheck();

/**
 * Check if the current time falls within the maintenance window.
 * Updates are only applied during the maintenance window.
 * 
 * @return true if current hour is within [start, end) window
 */
bool isInMaintenanceWindow();

/**
 * Check for available updates by polling the manifest endpoint.
 * Does NOT perform the update — only checks availability.
 * 
 * @return true if a newer version is available
 */
bool checkForUpdates();

/**
 * Trigger an immediate update check, bypassing the schedule.
 * Ignores the maintenance window constraint.
 */
void triggerManualUpdate();

/**
 * Get the timestamp of the next scheduled update check.
 * 
 * @return Milliseconds until next check (relative to millis())
 */
unsigned long getNextCheckTime();

/**
 * Update the schedule configuration in LittleFS.
 * 
 * @param intervalMs       Check interval in milliseconds
 * @param windowStartHour  Maintenance window start (0-23)
 * @param windowEndHour    Maintenance window end (0-23)
 * @return true if saved successfully
 */
bool updateScheduleConfig(unsigned long intervalMs, uint8_t windowStartHour, uint8_t windowEndHour);

/**
 * Mark the last check time (called after each update check).
 */
void markCheckCompleted();

/**
 * Check if a manual update was requested (via flag).
 */
bool isManualUpdateRequested();

#endif // UPDATE_SCHEDULER_H
