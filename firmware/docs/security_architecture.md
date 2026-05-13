# Security Architecture — Secure Firmware Update for ESP8266

## 1. Trust Flow Diagram

```mermaid
flowchart TD
    DEV["👨‍💻 Developer"]
    CI["🔧 CI/CD Pipeline"]
    SIGN["🔑 sign_firmware.py"]
    VAULT["🔐 Key Vault / HSM"]
    SERVER["☁️ Update Server (Flask/HTTPS)"]
    TLS["🔒 TLS 1.2 + Cert Pinning"]
    AUTH["🪪 Device Auth (X-Device-Token)"]
    MCU["📟 NodeMCU (ESP8266)"]
    BEAR["🐻 BearSSL RSA-2048 Verify"]
    ROLLBACK["🔢 Anti-Rollback Counter"]
    FLASH["💾 Flash Write (OTA Partition)"]
    VERIFY["✅ Post-Install SHA-256 Check"]
    TELEM["📊 Telemetry Report"]

    DEV -->|"Compile firmware"| CI
    CI -->|"Hash SHA-256"| SIGN
    VAULT -->|"Private key"| SIGN
    SIGN -->|"RSA PKCS#1 v1.5 sign"| SIGN
    SIGN -->|"Append signature + manifest"| SERVER
    MCU -->|"HTTPS GET /api/manifest"| TLS
    TLS --> SERVER
    SERVER -->|"Check X-Device-Token"| AUTH
    AUTH -->|"Serve firmware"| TLS
    TLS -->|"Encrypted firmware + signature"| MCU
    MCU --> BEAR
    BEAR -->|"Verify RSA signature"| ROLLBACK
    ROLLBACK -->|"Version > min_version?"| FLASH
    FLASH -->|"Reboot"| VERIFY
    VERIFY -->|"SHA-256 match?"| TELEM
    TELEM -->|"Report to server"| SERVER

    style VAULT fill:#7c3aed,color:#fff
    style BEAR fill:#059669,color:#fff
    style FLASH fill:#d97706,color:#fff
    style SIGN fill:#2563eb,color:#fff
```

## 2. Boot Sequence

```mermaid
flowchart TD
    POWER["⚡ Power On"]
    EBOOT["eboot Bootloader"]
    INIT["setup() Start"]
    GPIO["Check GPIO0 (FLASH btn)"]
    HELD{GPIO held 5s?}
    BOOT_COUNT["Read boot_count.json"]
    THRESHOLD{count >= 3?}
    RECOVERY["🚨 RECOVERY MODE<br/>WiFi AP + HTTP Upload"]
    FS_INIT["Mount LittleFS"]
    TELEM_INIT["Init Telemetry"]
    AR_INIT["Init Anti-Rollback"]
    AUTH_INIT["Init Device Auth"]
    SB_INIT["Init Secure Boot (BearSSL)"]
    WIFI["Connect WiFi"]
    POST_VER{Post-verify pending?}
    POST_CHECK["SHA-256 Self-Check"]
    HASH_OK{Hash match?}
    MARK_OK["✅ markBootSuccessful()"]
    SCHED["Init Update Scheduler"]
    MAIN_LOOP["🔄 Main Loop"]

    POWER --> EBOOT --> INIT --> GPIO
    GPIO --> HELD
    HELD -->|Yes| RECOVERY
    HELD -->|No| BOOT_COUNT
    BOOT_COUNT --> THRESHOLD
    THRESHOLD -->|Yes| RECOVERY
    THRESHOLD -->|No| FS_INIT
    FS_INIT --> TELEM_INIT --> AR_INIT --> AUTH_INIT --> SB_INIT --> WIFI
    WIFI --> POST_VER
    POST_VER -->|Yes| POST_CHECK
    POST_VER -->|No| MARK_OK
    POST_CHECK --> HASH_OK
    HASH_OK -->|Yes| MARK_OK
    HASH_OK -->|No| MARK_OK
    MARK_OK --> SCHED --> MAIN_LOOP

    style RECOVERY fill:#ef4444,color:#fff
    style MARK_OK fill:#10b981,color:#fff
```

## 3. OTA Update Sequence

```mermaid
sequenceDiagram
    participant D as NodeMCU
    participant S as Update Server
    participant A as Audit Log

    D->>D: isTimeToCheck()? isInMaintenanceWindow()?
    D->>S: GET /api/manifest (X-Device-Token, TLS 1.2)
    S->>S: Validate device token
    S->>A: Log: manifest_request
    S-->>D: 200 OK {version, sha256, firmware_url}

    D->>D: version > FIRMWARE_VERSION?
    D->>D: isVersionAllowed(version)?  (anti-rollback)
    D->>D: storeExpectedHash(sha256)

    D->>S: GET /api/firmware/{version}/full (TLS 1.2)
    S->>A: Log: firmware_download
    S-->>D: Firmware binary (with appended RSA signature)

    D->>D: BearSSL: Stream SHA-256 hash during download
    D->>D: BearSSL: RSA-2048 PKCS#1 v1.5 verify signature

    alt Signature Valid
        D->>D: Flash to OTA partition
        D->>D: commitNewVersion(version)
        D->>S: POST /api/telemetry {event: update_success}
        D->>D: ESP.restart()
        D->>D: Post-boot: SHA-256 self-check
        D->>D: markBootSuccessful()
    else Signature Invalid
        D->>D: Reject update, stay on current firmware
        D->>S: POST /api/telemetry {event: auth_failure}
    end
```

## 4. Threat Model

| Attack Vector | Threat | Mitigation | Residual Risk |
|---|---|---|---|
| **MITM on OTA download** | Attacker intercepts and replaces firmware | TLS 1.2 + Root CA pinning | None (assuming CA not compromised) |
| **Unsigned firmware injection** | Attacker serves malicious firmware | RSA-2048 signature verification | None (without private key) |
| **Firmware rollback** | Attacker pushes older vulnerable version | Monotonic version counter in LittleFS | Physical flash access bypasses |
| **Replay attack** | Attacker replays old valid OTA packet | Version counter prevents reinstall | None for OTA; physical access risk |
| **Physical flash tampering** | Attacker desolders/rewrites SPI flash | ⚠️ NOT mitigated on ESP8266 | **HIGH** — migrate to ESP32 for hardware secure boot |
| **Unauthorized OTA request** | Rogue device requests firmware | Per-device API token authentication | Token theft via physical access |
| **Server compromise** | Attacker gains server access | RBAC limits blast radius; signing key in Vault | Key compromise = full breach |
| **Bricked device** | Failed update leaves device inoperable | Boot-count watchdog → Recovery Mode | Recovery disables signature check (trade-off) |
| **DoS on telemetry** | Flood telemetry endpoint | Rate limiting (10s min interval) | Server-side rate limiting also needed |
