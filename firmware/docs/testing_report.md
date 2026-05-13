# Testing & Validation Report

## Test Environment

| Component | Details |
|---|---|
| Board | NodeMCU v1.0 (ESP-12E, 4MB Flash) |
| Arduino Core | ESP8266 v3.x |
| CPU Frequency | 160 MHz |
| Flash Layout | 4MB (FS:1MB OTA:~1019KB) |
| Python | 3.10+ |
| Server OS | Ubuntu 22.04 / Windows 11 |

---

## Test Matrix

### 1. Secure Boot — Signature Verification

| # | Test Case | Input | Expected | Actual | Status |
|---|---|---|---|---|---|
| 1.1 | Valid signed firmware | Correctly signed .bin | Signature passes, OTA proceeds | | ☐ |
| 1.2 | Unsigned firmware | Raw .bin without signature | Update rejected | | ☐ |
| 1.3 | Tampered firmware | Modified 1 byte in signed .bin | Signature fails, update rejected | | ☐ |
| 1.4 | Wrong key signature | Signed with different private key | Signature fails | | ☐ |
| 1.5 | Truncated signature | Signature < 256 bytes | Update rejected | | ☐ |
| 1.6 | Signature check disabled | `ENABLE_SIGNATURE_CHECK = 0` | Update proceeds without verification | | ☐ |

### 2. Anti-Rollback Protection

| # | Test Case | Input | Expected | Actual | Status |
|---|---|---|---|---|---|
| 2.1 | Newer version accepted | v2 when current=v1 | Update allowed | | ☐ |
| 2.2 | Same version blocked | v1 when current=v1 | Update rejected | | ☐ |
| 2.3 | Older version blocked | v1 when min=v2 | Update rejected | | ☐ |
| 2.4 | Counter persistence | Reboot device | Counter survives reboot | | ☐ |
| 2.5 | Counter corruption | Manually corrupt JSON | Corruption recovery triggers | | ☐ |
| 2.6 | CRC32 mismatch | Modify counter without CRC | File rejected, recovery | | ☐ |

### 3. Recovery Mode

| # | Test Case | Trigger | Expected | Actual | Status |
|---|---|---|---|---|---|
| 3.1 | Boot failure threshold | 3 consecutive boot failures | Recovery AP starts | | ☐ |
| 3.2 | GPIO0 trigger | Hold FLASH button 5+ seconds | Recovery AP starts | | ☐ |
| 3.3 | Recovery upload | Upload .bin via HTTP | Firmware flashed, device reboots | | ☐ |
| 3.4 | Factory reset | Navigate to /reset | LittleFS formatted, device reboots | | ☐ |
| 3.5 | Boot count reset | Successful boot within 30s | Counter resets to 0 | | ☐ |
| 3.6 | LED SOS pattern | Enter recovery mode | LED blinks SOS pattern | | ☐ |

### 4. TLS / HTTPS Security

| # | Test Case | Config | Expected | Actual | Status |
|---|---|---|---|---|---|
| 4.1 | Valid CA certificate | Correct Root CA pinned | TLS handshake succeeds | | ☐ |
| 4.2 | Wrong CA certificate | Incorrect CA pinned | TLS handshake fails | | ☐ |
| 4.3 | Expired certificate | Expired server cert | Connection rejected | | ☐ |
| 4.4 | Self-signed server | No CA pinning | Connection rejected (if strict) | | ☐ |

### 5. Device Authentication

| # | Test Case | Headers | Expected | Actual | Status |
|---|---|---|---|---|---|
| 5.1 | Valid token | Correct X-Device-Token | 200 OK, firmware served | | ☐ |
| 5.2 | Invalid token | Wrong token | 401 Unauthorized | | ☐ |
| 5.3 | Missing token | No X-Device-Token header | 401 Unauthorized | | ☐ |
| 5.4 | Revoked device | Token marked revoked | 401 Unauthorized | | ☐ |

### 6. Post-Installation Verification

| # | Test Case | Condition | Expected | Actual | Status |
|---|---|---|---|---|---|
| 6.1 | Hash match | Clean OTA update | post_verify_pass event | | ☐ |
| 6.2 | Hash mismatch | Corrupted expected hash | post_verify_fail event | | ☐ |
| 6.3 | No pending verification | Normal boot (no update) | Skipped | | ☐ |

### 7. Update Scheduler

| # | Test Case | Config | Expected | Actual | Status |
|---|---|---|---|---|---|
| 7.1 | Interval check | 6-hour interval | Check triggers after 6h | | ☐ |
| 7.2 | Maintenance window | Window 02:00-04:00 | Update deferred outside window | | ☐ |
| 7.3 | Manual override | triggerManualUpdate() | Immediate check regardless of window | | ☐ |

### 8. RBAC & Access Control

| # | Test Case | User Role | Expected | Actual | Status |
|---|---|---|---|---|---|
| 8.1 | Admin upload | admin | 200 OK, firmware uploaded | | ☐ |
| 8.2 | Operator upload | operator | 403 Forbidden | | ☐ |
| 8.3 | Viewer access | viewer | Can view devices only | | ☐ |
| 8.4 | Invalid JWT | Expired token | 401 Unauthorized | | ☐ |

### 9. Audit Logging

| # | Test Case | Action | Expected | Actual | Status |
|---|---|---|---|---|---|
| 9.1 | Login logged | Successful login | Entry in audit log | | ☐ |
| 9.2 | Upload logged | Firmware upload | Entry with version and hash | | ☐ |
| 9.3 | Auth failure logged | Bad device token | Entry with "denied" result | | ☐ |
| 9.4 | Log integrity | Normal operations | JSONL format, append-only | | ☐ |

### 10. Python Signing Script

| # | Test Case | Command | Expected | Actual | Status |
|---|---|---|---|---|---|
| 10.1 | Key generation | `keygen --output-dir keys/` | private.key + public.key + header | | ☐ |
| 10.2 | Sign firmware | `sign --binary fw.bin ...` | Signed binary + manifest.json | | ☐ |
| 10.3 | Verify valid | `verify --binary signed.bin ...` | "Signature is VALID" | | ☐ |
| 10.4 | Verify tampered | Modified signed binary | "Signature is INVALID", exit 1 | | ☐ |
| 10.5 | Delta generation | `delta --old v1.bin --new v2.bin` | Patch file smaller than full binary | | ☐ |

---

## Test Execution Instructions

```bash
# 1. Install Python dependencies
pip install -r scripts/requirements.txt

# 2. Run signing script tests
cd scripts
python sign_firmware.py keygen --output-dir ../test_keys/
python -c "open('../test_fw.bin','wb').write(b'\\x00'*1024)"
python sign_firmware.py sign --binary ../test_fw.bin --private-key ../test_keys/private.key --version 1 --output ../test_signed.bin --manifest ../test_manifest.json
python sign_firmware.py verify --binary ../test_signed.bin --public-key ../test_keys/public.key

# 3. Start update server
cd ../server
pip install -r requirements.txt
python update_server.py

# 4. Compile firmware (requires Arduino CLI + ESP8266 board package)
arduino-cli compile --fqbn esp8266:esp8266:nodemcuv2 ../firmware/secure_ota_update/

# 5. Flash and test on device
arduino-cli upload --fqbn esp8266:esp8266:nodemcuv2 --port COMx ../firmware/secure_ota_update/
```

---

## Results Summary

| Category | Total Tests | Passed | Failed | Skipped |
|---|---|---|---|---|
| Secure Boot | 6 | | | |
| Anti-Rollback | 6 | | | |
| Recovery Mode | 6 | | | |
| TLS/HTTPS | 4 | | | |
| Device Auth | 4 | | | |
| Post-Install Verify | 3 | | | |
| Update Scheduler | 3 | | | |
| RBAC | 4 | | | |
| Audit Logging | 4 | | | |
| Signing Script | 5 | | | |
| **TOTAL** | **45** | | | |
