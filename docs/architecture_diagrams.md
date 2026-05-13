# Architecture & Process Documentation
## Secure Firmware Update Mechanism for IoT Devices

**Document Version:** 1.0  
**Date:** 13 May 2026  
**Project:** BIA Project 4 — Secure OTA Update System for ESP8266

---

## 1. System Architecture Overview

```
┌─────────────────────────────────────────────────────────────────────┐
│                        DEVELOPMENT ENVIRONMENT                      │
│                                                                     │
│  ┌──────────┐    ┌──────────────┐    ┌──────────────────┐          │
│  │ Arduino  │    │ sign_firmware│    │ deploy_firmware   │          │
│  │   IDE    │───→│    .py       │───→│     .py           │          │
│  │ Compile  │    │  RSA Sign    │    │  Upload to Server │          │
│  └──────────┘    └──────────────┘    └────────┬─────────┘          │
│       │                                        │                    │
│       │ USB Flash                              │ HTTPS POST         │
│       │ (First time only)                      │                    │
│       ▼                                        ▼                    │
│  ┌──────────┐                        ┌──────────────────┐          │
│  │ ESP8266  │◄──── WiFi OTA ────────│  Flask Update    │          │
│  │ NodeMCU  │                        │  Server (:8080)  │          │
│  │ Device   │────── Telemetry ──────→│                  │          │
│  └──────────┘                        └────────┬─────────┘          │
│                                                │                    │
│                                        ┌───────▼────────┐          │
│                                        │  Web Dashboard  │          │
│                                        │  (dashboard.html)│         │
│                                        └────────────────┘          │
└─────────────────────────────────────────────────────────────────────┘
```

---

## 2. Secure Boot Flow

This diagram shows what happens when the ESP8266 device powers on.

```
┌─────────────────┐
│   POWER ON /    │
│   RESET         │
└────────┬────────┘
         │
         ▼
┌─────────────────┐
│ Stage 1:        │
│ ESP8266 ROM     │     Hardware bootloader (cannot be modified)
│ Bootloader      │     Loads firmware from flash
└────────┬────────┘
         │
         ▼
┌─────────────────┐     Checks boot_count.json in LittleFS
│ Stage 2:        │     If boot_count >= 3 → Enter Recovery Mode
│ Recovery Check  │     If GPIO0 held 5sec → Enter Recovery Mode
│ (recovery_mode) │     Otherwise → Continue normal boot
└────────┬────────┘
         │
    ┌────┴────┐
    │         │
    ▼         ▼
┌────────┐ ┌──────────────┐
│Recovery│ │ Stage 3:     │
│  Mode  │ │ WiFi Connect │     Connect to configured SSID
│ (AP)   │ │              │     Timeout: 15 seconds
└────────┘ └──────┬───────┘
                  │
                  ▼
           ┌──────────────┐
           │ Stage 4:     │
           │ Init Device  │     Load device token from LittleFS
           │ Auth         │     Generate token if first boot
           └──────┬───────┘
                  │
                  ▼
           ┌──────────────┐
           │ Stage 5:     │
           │ Init Secure  │     Load RSA-2048 public key
           │ Boot (RSA)   │     Register with BearSSL verifier
           └──────┬───────┘
                  │
                  ▼
           ┌──────────────┐
           │ Stage 6:     │
           │ Init Anti-   │     Load monotonic version counter
           │ Rollback     │     from LittleFS
           └──────┬───────┘
                  │
                  ▼
           ┌──────────────┐
           │ Stage 7:     │
           │ Init         │     Configure telemetry endpoint
           │ Telemetry    │     Report BOOT_OK event
           └──────┬───────┘
                  │
                  ▼
           ┌──────────────┐
           │ Stage 8:     │
           │ Mark Boot    │     Reset boot failure counter
           │ Successful   │     (prevents false recovery trigger)
           └──────┬───────┘
                  │
                  ▼
           ┌──────────────┐
           │ Stage 9:     │
           │ Start Update │     Begin periodic update checks
           │ Scheduler    │     Default interval: 6 hours
           └──────┬───────┘
                  │
                  ▼
           ┌──────────────┐
           │ DEVICE READY │
           │ Normal       │
           │ Operation    │
           └──────────────┘
```

---

## 3. OTA Firmware Update Flow

This diagram shows the complete process when a firmware update is available.

```
┌───────────────┐                          ┌───────────────┐
│   ESP8266     │                          │ Update Server │
│   Device      │                          │ (Flask:8080)  │
└───────┬───────┘                          └───────┬───────┘
        │                                          │
        │  1. GET /api/manifest                    │
        │  Headers: X-Device-Token, X-Device-Id    │
        │─────────────────────────────────────────→│
        │                                          │
        │  Response: {version, sha256, size,       │
        │            firmware_url}                  │
        │←─────────────────────────────────────────│
        │                                          │
        │  2. VERSION CHECK                        │
        │  Is server_version > current_version?    │
        │  ┌─────────────────────────┐             │
        │  │ NO → Return             │             │
        │  │ "VERSION_REJECTED"      │             │
        │  └─────────────────────────┘             │
        │                                          │
        │  3. ANTI-ROLLBACK CHECK                  │
        │  Is server_version >= min_version?       │
        │  ┌─────────────────────────┐             │
        │  │ NO → Return             │             │
        │  │ "ROLLBACK_BLOCKED"      │             │
        │  └─────────────────────────┘             │
        │                                          │
        │  4. Store expected SHA-256 hash          │
        │     in LittleFS for post-verify          │
        │                                          │
        │  5. GET /api/firmware/{ver}/full          │
        │─────────────────────────────────────────→│
        │                                          │
        │  Response: signed_binary_file            │
        │  Format: [firmware][sig_256][sigLen_4]    │
        │←─────────────────────────────────────────│
        │                                          │
        │  6. SIGNATURE VERIFICATION               │
        │  ┌─────────────────────────────────┐     │
        │  │ a. Read last 4 bytes → sigLen   │     │
        │  │ b. Read signature (256 bytes)    │     │
        │  │ c. Hash firmware data (SHA-256)  │     │
        │  │ d. RSA-2048 PKCS#1 v1.5 verify  │     │
        │  │                                  │     │
        │  │ FAIL → Return SIGNATURE_INVALID  │     │
        │  │ PASS → Continue                  │     │
        │  └─────────────────────────────────┘     │
        │                                          │
        │  7. FLASH FIRMWARE                       │
        │  Write verified firmware to OTA partition │
        │                                          │
        │  8. COMMIT VERSION                       │
        │  Update anti-rollback counter            │
        │  min_version = new_version               │
        │                                          │
        │  9. POST /api/telemetry                  │
        │  Event: "update_success"                 │
        │─────────────────────────────────────────→│
        │                                          │
        │  10. REBOOT                              │
        │  ESP.restart() into new firmware         │
        │                                          │
```

---

## 4. Signed Binary Format

```
┌──────────────────────────────────────────────────────────────┐
│                    SIGNED FIRMWARE BINARY                     │
├────────────────────────┬──────────────────┬──────────────────┤
│   Firmware Image       │  RSA Signature   │  Signature       │
│   (variable size)      │  (256 bytes)     │  Length Field     │
│                        │                  │  (4 bytes LE)     │
│   ~430 KB typically    │  PKCS#1 v1.5     │  Value: 0x100     │
│                        │  SHA-256         │  (= 256 decimal)  │
├────────────────────────┼──────────────────┼──────────────────┤
│   ← Hashed by SHA-256  │  ← Verified by   │  ← Read first    │
│     during download     │    BearSSL RSA   │    by Updater     │
└────────────────────────┴──────────────────┴──────────────────┘

Verification Order:
  Step 1: Read last 4 bytes → get signature length (must = 256)
  Step 2: Read 256 bytes before that → get RSA signature
  Step 3: Hash everything before signature → SHA-256
  Step 4: Verify hash with RSA-2048 public key
```

---

## 5. Server Architecture

```
┌─────────────────────────────────────────────────────────────┐
│                    FLASK UPDATE SERVER                       │
│                    Port: 8080 (HTTP) / 443 (HTTPS)          │
├─────────────────────────────────────────────────────────────┤
│                                                             │
│  AUTHENTICATION LAYER                                       │
│  ┌──────────────────────────────────────────────┐          │
│  │  JWT Token Authentication (24h expiry)        │          │
│  │  RBAC: admin / operator / viewer              │          │
│  │  Device Auth: X-Device-Token + X-Device-Id    │          │
│  └──────────────────────────────────────────────┘          │
│                                                             │
│  API ENDPOINTS                                              │
│  ┌──────────────────────────────────────────────┐          │
│  │  POST /api/auth/login     → JWT token         │          │
│  │  GET  /api/manifest       → Firmware manifest │          │
│  │  GET  /api/firmware/v/full→ Download binary   │          │
│  │  GET  /api/firmware/v/delta→ Download patch   │          │
│  │  POST /api/firmware/upload→ Upload new FW     │          │
│  │  POST /api/telemetry      → Device events     │          │
│  │  GET  /api/devices        → Device list       │          │
│  │  GET  /api/audit          → Audit log         │          │
│  │  GET  /api/telemetry/events→ Event history    │          │
│  └──────────────────────────────────────────────┘          │
│                                                             │
│  DATA STORAGE                                               │
│  ┌──────────────────────────────────────────────┐          │
│  │  firmware/         → Signed binary files      │          │
│  │  manifest.json     → Current version info     │          │
│  │  device_registry   → Registered devices       │          │
│  │  users.json        → Admin credentials        │          │
│  │  rbac_config.json  → Role permissions         │          │
│  │  audit_logs/       → Append-only JSONL logs   │          │
│  │  telemetry_events  → Device telemetry data    │          │
│  └──────────────────────────────────────────────┘          │
│                                                             │
│  SECURITY                                                   │
│  ┌──────────────────────────────────────────────┐          │
│  │  TLS 1.2 (optional, via cert.pem/key.pem)    │          │
│  │  CORS enabled for dashboard                   │          │
│  │  Auto device registration (dev mode)          │          │
│  │  Device revocation support                    │          │
│  └──────────────────────────────────────────────┘          │
└─────────────────────────────────────────────────────────────┘
```

---

## 6. Recovery Mode Flow

```
┌───────────────┐
│  Device Boot  │
└───────┬───────┘
        │
        ▼
┌───────────────────┐     boot_count.json
│ Read Boot Counter │────→ Stored in LittleFS
└───────┬───────────┘
        │
        ▼
┌───────────────────┐
│ boot_count >= 3?  │──── YES ──→ ┌────────────────────────┐
│ OR                │              │   RECOVERY MODE        │
│ GPIO0 held 5 sec? │              │                        │
└───────┬───────────┘              │ 1. Start WiFi AP       │
        │ NO                       │    SSID: NodeMCU-      │
        ▼                          │    Recovery-XXXX       │
┌───────────────────┐              │    Pass: recover123    │
│ Increment         │              │                        │
│ boot_count++      │              │ 2. Start HTTP server   │
└───────┬───────────┘              │    on 192.168.4.1      │
        │                          │                        │
        ▼                          │ 3. Serve recovery page │
┌───────────────────┐              │    - Manual firmware   │
│ Normal Boot       │              │      upload            │
│ Continue...       │              │    - WiFi config       │
└───────┬───────────┘              │    - Factory reset     │
        │                          │    - Device info       │
        ▼                          └────────────────────────┘
┌───────────────────┐
│ After 30 sec:     │
│ markBootSuccessful│
│ boot_count = 0    │
└───────────────────┘
```

---

## 7. Device Authentication Flow

```
┌───────────────┐                         ┌───────────────┐
│   ESP8266     │                         │ Update Server │
└───────┬───────┘                         └───────┬───────┘
        │                                         │
        │  First Boot (No Token)                  │
        │                                         │
        │  1. Generate unique device token         │
        │     Format: "dev-XXXXXX"                │
        │     Store in LittleFS                    │
        │                                         │
        │  2. GET /api/manifest                    │
        │     X-Device-Id: 00afaf7c               │
        │     X-Device-Token: dev-afaf7c          │
        │────────────────────────────────────────→│
        │                                         │
        │                    3. Device not in      │
        │                       registry?          │
        │                       Auto-register      │
        │                       (dev mode only)    │
        │                                         │
        │  Response: 200 OK + manifest             │
        │←────────────────────────────────────────│
        │                                         │
        │  Subsequent Boots                        │
        │                                         │
        │  4. Load token from LittleFS             │
        │     Send with every request              │
        │────────────────────────────────────────→│
        │                                         │
        │                    5. Verify token        │
        │                       against registry   │
        │                       Update last_seen   │
        │                                         │
        │  Response: 200 OK                        │
        │←────────────────────────────────────────│
```

---

## 8. Component Interaction Diagram

```
┌────────────────────────────────────────────────────────────────┐
│                     ESP8266 FIRMWARE MODULES                   │
│                                                                │
│  ┌──────────────┐    ┌──────────────┐    ┌──────────────┐    │
│  │ secure_ota   │    │ config.h     │    │ recovery     │    │
│  │ _update.ino  │    │              │    │ _mode.cpp    │    │
│  │ (Main Entry) │───→│ All settings │←───│              │    │
│  └──────┬───────┘    │ & constants  │    │ Watchdog &   │    │
│         │            └──────────────┘    │ AP Recovery  │    │
│         │                                └──────────────┘    │
│         │                                                     │
│         ├──────────────────────────────────────┐              │
│         │                                      │              │
│         ▼                                      ▼              │
│  ┌──────────────┐    ┌──────────────┐  ┌──────────────┐     │
│  │ secure_boot  │    │ anti_rollback│  │ device_auth  │     │
│  │ .cpp         │    │ .cpp         │  │ .cpp         │     │
│  │              │    │              │  │              │     │
│  │ RSA-2048     │───→│ Version      │  │ Token mgmt   │     │
│  │ Signature    │    │ Counter      │  │ HTTP headers  │     │
│  │ Verification │    │ Min version  │  │              │     │
│  └──────┬───────┘    └──────────────┘  └──────────────┘     │
│         │                                                     │
│         ├──────────────────────────────────────┐              │
│         │                                      │              │
│         ▼                                      ▼              │
│  ┌──────────────┐                      ┌──────────────┐     │
│  │ post_verify  │                      │ fleet        │     │
│  │ .cpp         │                      │ _telemetry   │     │
│  │              │                      │ .cpp         │     │
│  │ SHA-256      │                      │              │     │
│  │ Post-install │                      │ Event        │     │
│  │ Check        │                      │ Reporting    │     │
│  └──────────────┘                      └──────────────┘     │
│                                                               │
│  ┌──────────────┐                                            │
│  │ update       │                                            │
│  │ _scheduler   │                                            │
│  │ .cpp         │                                            │
│  │              │                                            │
│  │ 6-hour       │                                            │
│  │ intervals    │                                            │
│  │ Maint window │                                            │
│  └──────────────┘                                            │
└────────────────────────────────────────────────────────────────┘
```
