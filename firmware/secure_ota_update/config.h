/*
 * config.h — Centralized Configuration
 * Secure Firmware Update Mechanism for NodeMCU (ESP8266)
 * 
 * All compile-time constants, feature flags, and tunable parameters
 * are defined here for easy management across the project.
 */

#ifndef CONFIG_H
#define CONFIG_H

// ============================================================
//  FIRMWARE IDENTITY
// ============================================================
#define FIRMWARE_VERSION          2        // Monotonic integer — increment on every release
#define FIRMWARE_VERSION_STRING   "2.0.0"  // Human-readable version
#define DEVICE_NAME               "NodeMCU-Secure"

// ============================================================
//  FEATURE FLAGS — Enable/disable at compile time
// ============================================================
#define ENABLE_SIGNATURE_CHECK    1   // RSA-2048 signature verification
#define ENABLE_ANTI_ROLLBACK      1   // Monotonic version counter
#define ENABLE_TELEMETRY          1   // Fleet monitoring events
#define ENABLE_POST_VERIFY        1   // Post-install SHA-256 self-check
#define ENABLE_DEVICE_AUTH        1   // Per-device API token authentication
#define ENABLE_DELTA_UPDATES      0   // Delta/patch updates (experimental on ESP8266)
#define ENABLE_UPDATE_SCHEDULER   1   // Automated update scheduling

// ============================================================
//  WIFI CONFIGURATION — Replace with your credentials
// ============================================================
#define WIFI_SSID                 "moto g86 power 5G_3650"
#define WIFI_PASSWORD             "1234567890"
#define WIFI_CONNECT_TIMEOUT_MS   15000   // 15 seconds

// ============================================================
//  UPDATE SERVER
// ============================================================
#define UPDATE_SERVER_HOST        "10.220.102.176"
#define UPDATE_SERVER_PORT        8080
#define MANIFEST_URL              "http://10.220.102.176:8080/api/manifest"
#define RECOVERY_FIRMWARE_URL     "http://10.220.102.176:8080/api/firmware/recovery"

// ============================================================
//  TELEMETRY SERVER
// ============================================================
#define TELEMETRY_URL             "http://10.220.102.176:8080/api/telemetry"
#define TELEMETRY_MIN_INTERVAL_MS 10000   // Rate limit: 1 event per 10 seconds

// ============================================================
//  SECURITY PARAMETERS
// ============================================================
#define RSA_KEY_BITS              2048
#define RSA_SIGNATURE_SIZE        256     // RSA-2048 signature = 256 bytes
#define SHA256_HASH_SIZE          32

// ============================================================
//  ANTI-ROLLBACK
// ============================================================
#define VERSION_COUNTER_PATH      "/sys/version_counter.json"
#define BOOT_COUNT_PATH           "/sys/boot_count.json"
#define EXPECTED_HASH_PATH        "/sys/expected_hash.json"
#define DEVICE_TOKEN_PATH         "/sys/device_token.json"
#define SCHEDULE_CONFIG_PATH      "/sys/schedule.json"

// ============================================================
//  RECOVERY MODE
// ============================================================
#define RECOVERY_BOOT_THRESHOLD   3       // Enter recovery after N failed boots
#define RECOVERY_AP_PREFIX        "NodeMCU-Recovery-"
#define RECOVERY_AP_PASSWORD      "recover123"   // Change in production!
#define BOOT_SUCCESS_WINDOW_MS    30000   // 30 seconds to mark boot successful
#define RECOVERY_GPIO_PIN         0       // GPIO0 = FLASH button on NodeMCU
#define RECOVERY_GPIO_HOLD_MS     5000    // Hold 5 seconds to force recovery
#define LED_BUILTIN_PIN           2       // Onboard LED (GPIO2)

// ============================================================
//  UPDATE SCHEDULER
// ============================================================
#define DEFAULT_CHECK_INTERVAL_MS 21600000UL  // 6 hours in milliseconds
#define MAINTENANCE_WINDOW_START  2            // 02:00 local time
#define MAINTENANCE_WINDOW_END    4            // 04:00 local time

// ============================================================
//  NETWORK TIMEOUTS
// ============================================================
#define TLS_CONNECT_TIMEOUT_MS    15000
#define HTTP_READ_TIMEOUT_MS      60000
#define NTP_SERVER                "pool.ntp.org"
#define NTP_OFFSET_SEC            0       // UTC offset in seconds

// ============================================================
//  MEMORY OPTIMIZATION
// ============================================================
#define JSON_BUFFER_SIZE          512     // ArduinoJson document size
#define STREAM_BUFFER_SIZE        512     // OTA download buffer

#endif // CONFIG_H
