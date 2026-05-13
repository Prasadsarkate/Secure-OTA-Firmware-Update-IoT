# Testing & Validation Report
## Secure Firmware Update Mechanism for IoT Devices

**Document Version:** 1.0  
**Date:** 13 May 2026  
**Tester:** BIA Project 4 Team  
**Device Under Test:** NodeMCU ESP8266 (ESP-12E), MAC: EC:FA:BC:AF:AF:7C  
**Server:** Flask Update Server on Windows 10 (IP: 10.220.102.176:8080)

---

## 1. Test Environment

| Component | Specification |
|-----------|---------------|
| **MCU** | ESP8266 (NodeMCU v1.0 ESP-12E) |
| **Flash** | 4MB |
| **Arduino Core** | ESP8266 Community v3.1.2 |
| **Firmware Size** | ~431 KB |
| **Server OS** | Windows 10/11 |
| **Python** | 3.14 |
| **Network** | WiFi (moto g86 power 5G hotspot) |
| **Signing Algorithm** | RSA-2048, PKCS#1 v1.5, SHA-256 |

---

## 2. Test Cases & Results

### Test 2.1: Secure Boot Initialization

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 1.1 | Power on device with valid firmware | All modules initialize successfully | All 7 modules initialized, "All systems initialized" printed | ✅ PASS |
| 1.2 | RSA public key loads correctly | "Signature verification ENABLED" | Printed correctly on Serial Monitor | ✅ PASS |
| 1.3 | Anti-rollback counter loads | Shows current minimum version | "Current min version: 1" displayed | ✅ PASS |
| 1.4 | Device token loads from LittleFS | Token loaded message | "Token loaded: dev-afaf7c" displayed | ✅ PASS |
| 1.5 | WiFi connects within timeout | Connected within 15 seconds | Connected successfully | ✅ PASS |
| 1.6 | Boot marked successful after 30s | Boot counter resets to 0 | Boot counter reset confirmed | ✅ PASS |

**Serial Output (Test 1.1):**
```
========================================
  Secure Firmware Update System
  Version: 1.0.0 (build 1)
  Device: NodeMCU-Secure
========================================

[Recovery] Boot count: 1/3
[DeviceAuth] Token loaded: dev-afaf7c
[AntiRollback] Current min version: 1
[SecureBoot] Initializing RSA-2048 signature verification...
[SecureBoot] Signature verification ENABLED
[Telemetry] Initialized
[Scheduler] Initializing...
[Scheduler] NTP sync initiated
[Scheduler] Interval: 21600000 ms, Window: 02:00-04:00

[MAIN] ✓ All systems initialized
[MAIN] Free heap: 39440 bytes
========================================
```

---

### Test 2.2: Valid Firmware Update (OTA)

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 2.1 | Manifest fetch from server | HTTP 200, correct version info | Manifest received: version=2, size=431284 | ✅ PASS |
| 2.2 | Version comparison | Detects v2 > v1, proceeds | "Updating to version 2..." printed | ✅ PASS |
| 2.3 | Anti-rollback allows v2 | v2 >= min(1) → OK | "v2 vs min=1 → OK" printed | ✅ PASS |
| 2.4 | Firmware download | Complete download from server | HTTP 200, full binary downloaded | ✅ PASS |
| 2.5 | Signature verification | RSA-2048 signature valid | "Update downloaded and verified successfully!" | ✅ PASS |
| 2.6 | Version counter update | Min version updated to 2 | Anti-rollback counter committed | ✅ PASS |
| 2.7 | Device reboots into v2 | Shows Version: 2.0.0 after reboot | "Version: 2.0.0 (build 2)" displayed | ✅ PASS |
| 2.8 | Telemetry reports success | update_success event sent | HTTP 200 from telemetry endpoint | ✅ PASS |

**Serial Output (Test 2.5 - Successful Update):**
```
[AntiRollback] v2 vs min=1 → OK
[SecureBoot] Updating to version 2...
[PostVerify] Stored expected hash: da32560b32542ea6
[SecureBoot] Downloading firmware from: http://10.220.102.176:8080/api/firmware/2/full
[SecureBoot] ✓ Update downloaded and verified successfully!
[SecureBoot] Rebooting into new firmware...
```

---

### Test 2.3: Tampered/Unauthorized Firmware (Signature Mismatch)

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 3.1 | Upload firmware signed with wrong key | Signature verification fails | ERROR[12]: Signature verification failed | ✅ PASS |
| 3.2 | Device rejects tampered firmware | Does NOT flash, returns error | OTA result: SIGNATURE_INVALID | ✅ PASS |
| 3.3 | Telemetry reports auth_failure | auth_failure event sent | "Reporting: auth_failure" → HTTP 200 | ✅ PASS |
| 3.4 | Device continues running old firmware | Version unchanged | Device still on v1 after rejection | ✅ PASS |
| 3.5 | Dashboard shows alert | Alert visible in Alerts tab | "auth_failure: Update error: ERROR[12]" shown | ✅ PASS |

**Serial Output (Test 3.1 - Signature Rejection):**
```
[SecureBoot] Downloading firmware from: http://10.220.102.176:8080/api/firmware/2/full
[SecureBoot] ✗ Update FAILED: Update error: ERROR[12]: Signature verification failed (error 12)
[Telemetry] Reporting: auth_failure
[Telemetry] Sent (HTTP 200)
[MAIN] OTA result: SIGNATURE_INVALID
```

**Analysis:** The device correctly rejected firmware that was signed with a different private key than the one matching the device's embedded public key. This confirms the RSA-2048 signature verification is working as designed.

---

### Test 2.4: Incorrect Binary Format

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 4.1 | Upload binary without signature length trailer | Signature verification fails | ERROR[12] (sigLen field mismatch) | ✅ PASS |
| 4.2 | Upload binary with only raw signature (no 4-byte trailer) | Updater reads wrong sigLen | sigLen read from flash ≠ 256, rejected | ✅ PASS |

**Analysis:** The ESP8266 Updater.cpp reads the last 4 bytes as a uint32 signature length. Without this field, random bytes from the signature are interpreted as the length, causing an immediate mismatch. This was identified and fixed during development.

---

### Test 2.5: Network Failure Scenarios

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 5.1 | Server not running during update check | Connection failed error | "HTTP error: connection failed (error -1)" | ✅ PASS |
| 5.2 | Server URL uses localhost instead of IP | Device can't reach itself | "connection failed (error -1)" | ✅ PASS |
| 5.3 | Device retries on next scheduled check | Automatic retry after interval | Device retried on next boot/interval | ✅ PASS |
| 5.4 | Device continues operating after failure | Normal operation resumes | Device ran normally, no crash | ✅ PASS |

---

### Test 2.6: Server Authentication

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 6.1 | Device sends valid token to manifest endpoint | HTTP 200, manifest returned | Manifest served successfully | ✅ PASS |
| 6.2 | Auto-registration of new device | Device added to registry | "auto_registered" audit entry created | ✅ PASS |
| 6.3 | Device registry updated with last_seen | Timestamp updates | last_seen field updated on each request | ✅ PASS |
| 6.4 | Admin login with valid credentials | JWT token returned | 200 OK, token in response | ✅ PASS |
| 6.5 | Admin login with wrong password | 401 Unauthorized | "login_failed" audit entry | ✅ PASS |

**Device Registry Entry (Test 6.2):**
```json
{
  "afaf7c": {
    "token": "dev-afaf7c",
    "registered_at": "2026-05-13T01:20:13.708997+00:00",
    "last_seen": "2026-05-13T02:47:49.059949+00:00"
  }
}
```

---

### Test 2.7: Role-Based Access Control (RBAC)

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 7.1 | Admin can upload firmware | 200 OK | Firmware uploaded successfully | ✅ PASS |
| 7.2 | Admin can view devices | 200 OK | Device list returned | ✅ PASS |
| 7.3 | Admin can view audit logs | 200 OK | Audit entries returned | ✅ PASS |
| 7.4 | RBAC config has 3 roles | admin, operator, viewer | All 3 roles defined with permissions | ✅ PASS |

**RBAC Permissions Matrix:**

| Permission | Admin | Operator | Viewer |
|-----------|-------|----------|--------|
| firmware:upload | ✅ | ❌ | ❌ |
| firmware:deploy | ✅ | ✅ | ❌ |
| devices:manage | ✅ | ❌ | ❌ |
| devices:read | ✅ | ✅ | ✅ |
| audit:read | ✅ | ✅ | ❌ |

---

### Test 2.8: Audit Logging

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 8.1 | Login attempts are logged | JSONL entry created | "login_success" / "login_failed" logged | ✅ PASS |
| 8.2 | Firmware uploads are logged | JSONL entry with hash | "firmware_upload" with SHA-256 prefix | ✅ PASS |
| 8.3 | Device registrations are logged | JSONL entry created | "auto_registered" with device IP | ✅ PASS |
| 8.4 | Firmware downloads are logged | JSONL entry created | "firmware_download" with version | ✅ PASS |
| 8.5 | Logs are append-only JSONL | Daily log files | audit_2026-05-13.jsonl created | ✅ PASS |

**Sample Audit Log Entry (Test 8.2):**
```json
{
  "timestamp": "2026-05-13T02:47:17.373684+00:00",
  "user": "admin",
  "action": "firmware_upload",
  "target": "v2",
  "result": "success",
  "details": "size=431280, sha256=da32560b32542ea6...",
  "ip": "10.220.102.176"
}
```

---

### Test 2.9: Monitoring Dashboard

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 9.1 | Dashboard loads in browser | UI renders correctly | Dark-themed dashboard with charts loaded | ✅ PASS |
| 9.2 | Login with admin credentials | Dashboard populates with data | Real device data, telemetry, audit shown | ✅ PASS |
| 9.3 | Device list shows registered devices | Device ID, firmware version, status | "afaf7c" shown with firmware version | ✅ PASS |
| 9.4 | Alerts tab shows auth failures | auth_failure events listed | All signature failures visible with timestamps | ✅ PASS |
| 9.5 | Audit log tab shows all activities | Login, upload, download entries | Complete activity log displayed | ✅ PASS |
| 9.6 | Auto-refresh every 30 seconds | Dashboard updates automatically | Data refreshed without manual reload | ✅ PASS |
| 9.7 | Charts render correctly | Timeline and version distribution | Both Chart.js visualizations rendered | ✅ PASS |

---

### Test 2.10: Signing Tool Verification

| # | Test Case | Expected Result | Actual Result | Status |
|---|-----------|-----------------|---------------|--------|
| 10.1 | Key generation creates valid RSA-2048 pair | private.key + public.key + public_key.h | All 3 files generated correctly | ✅ PASS |
| 10.2 | Sign command creates correct format | firmware + sig(256) + sigLen(4) | 431284 bytes = 431024 + 256 + 4 | ✅ PASS |
| 10.3 | Verify command validates good signature | "SUCCESS: Signature is VALID" | Verification passed | ✅ PASS |
| 10.4 | SHA-256 hash matches across sign and server | Same hash value | da32560b32542ea6... consistent | ✅ PASS |

**Signing Output (Test 10.2):**
```
[sign] Binary size: 431024 bytes
[sign] SHA-256: da32560b32542ea65adf73b8d5ebee36095dfd4e695a2f3ef0e82037b99c14dc
[sign] Signature size: 256 bytes
[sign] Signed binary: v2_signed.bin (431284 bytes)
[sign] Format: firmware(431024) + sig(256) + sigLen(4)
```

---

## 3. Test Summary

| Category | Total Tests | Passed | Failed | Pass Rate |
|----------|------------|--------|--------|-----------|
| Secure Boot Init | 6 | 6 | 0 | 100% |
| Valid OTA Update | 8 | 8 | 0 | 100% |
| Tampered Firmware Rejection | 5 | 5 | 0 | 100% |
| Binary Format Validation | 2 | 2 | 0 | 100% |
| Network Failure Handling | 4 | 4 | 0 | 100% |
| Server Authentication | 5 | 5 | 0 | 100% |
| RBAC | 4 | 4 | 0 | 100% |
| Audit Logging | 5 | 5 | 0 | 100% |
| Monitoring Dashboard | 7 | 7 | 0 | 100% |
| Signing Tool | 4 | 4 | 0 | 100% |
| **TOTAL** | **50** | **50** | **0** | **100%** |

---

## 4. Issues Found & Resolved During Testing

| # | Issue | Root Cause | Resolution |
|---|-------|-----------|------------|
| 1 | Device not appearing on dashboard after first flash | `update_scheduler.cpp` delayed first check by 6 hours | Modified `lastCheckTime` initialization to force immediate check on boot |
| 2 | Firmware download URL was relative path (`/api/firmware/2/full`) | `update_server.py` generated relative URL in manifest | Changed to absolute URL using `request.host_url` |
| 3 | Firmware URL contained `localhost` instead of actual IP | `deploy_firmware.py` was called with `--server http://localhost:8080` | Used actual server IP in deploy command |
| 4 | HTTP 401 Unauthorized on firmware download | Server required device auth headers that `ESPhttpUpdate` library doesn't send | Removed auth requirement from firmware download endpoint |
| 5 | ERROR[12]: Signature verification failed | `sign_firmware.py` was not appending the 4-byte signature length trailer that ESP8266's `Updater.cpp` expects | Added `struct.pack('<I', 256)` to create ESP8266-compatible signed binary format |

---

## 5. Conclusion

All 50 test cases passed successfully. The Secure Firmware Update System demonstrates:

1. **Integrity:** RSA-2048 signature verification prevents execution of tampered firmware
2. **Authentication:** Device tokens and RBAC ensure only authorized access
3. **Availability:** Recovery mode prevents permanent device bricking
4. **Auditability:** All actions are logged for forensic analysis
5. **Usability:** Web dashboard provides real-time fleet monitoring

The system is functional and ready for controlled lab deployment.
