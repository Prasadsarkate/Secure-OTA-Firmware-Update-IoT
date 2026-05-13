# IoT Security Foundation Compliance Mapping

## IoTSF Secure Design Best Practice Guide

This document maps our implementation to the **IoT Security Foundation (IoTSF)** recommendations for secure boot and firmware updates.

---

## Compliance Matrix

| IoTSF Recommendation | Category | Our Implementation | Status |
|---|---|---|---|
| **Root of Trust** | Secure Boot | Software-based via BearSSL RSA-2048 verification | ⚠️ Partial (no hardware RoT on ESP8266) |
| **Staged Boot Verification** | Secure Boot | Boot counter watchdog validates boot integrity | ✅ Implemented |
| **ROM-Based Secure Boot** | Secure Boot | Not available on ESP8266 hardware | ❌ Hardware limitation |
| **Fail-Safe Boot** | Secure Boot | Recovery mode on 3 consecutive failures; GPIO trigger | ✅ Implemented |
| **Cryptographic Validation** | Firmware Update | RSA-2048 PKCS#1 v1.5 + SHA-256 | ✅ Implemented |
| **Trusted Update Source** | Firmware Update | HTTPS + Root CA pinning + device auth tokens | ✅ Implemented |
| **Anti-Rollback** | Firmware Update | Monotonic version counter in LittleFS | ✅ Implemented |
| **Secure Delivery** | Firmware Update | TLS 1.2 encrypted transport | ✅ Implemented |
| **Automatic Updates** | Firmware Update | Configurable scheduler with maintenance windows | ✅ Implemented |
| **Lifecycle Management** | Operations | Fleet dashboard with version tracking | ✅ Implemented |
| **Tamper-Resistant Storage** | Key Management | Software-only (PROGMEM); recommend HSM for production | ⚠️ Partial |
| **TOCTOU Protection** | Security | Signature verified during download stream, not after | ✅ Implemented |
| **Dependency Management** | Update Process | Single monolithic firmware binary (no external deps) | ✅ N/A |
| **User Notification** | Usability | Telemetry events for update_available, update_success | ✅ Implemented |
| **Access Control** | Server Security | RBAC with admin/operator/viewer roles | ✅ Implemented |
| **Audit Logging** | Compliance | Append-only JSONL audit trail on server | ✅ Implemented |

---

## Risk Assessment per IoTSF Framework

| Risk Level | Area | Description | Mitigation |
|---|---|---|---|
| 🟢 Low | Remote OTA attacks | Signature + TLS + auth tokens | Fully mitigated |
| 🟢 Low | Firmware rollback via OTA | Version counter blocks downgrades | Fully mitigated |
| 🟡 Medium | Recovery mode bypass | Recovery disables signature check | Requires physical access (GPIO0) |
| 🔴 High | Physical flash tampering | SPI flash is externally accessible | **Cannot mitigate on ESP8266** — ESP32 recommended |

---

## Recommendations for Full Compliance

1. **Hardware Migration**: For IoTSF Level 2+ compliance, use ESP32-S2/S3 with hardware secure boot
2. **Key Ceremony**: Document key generation and custody procedures
3. **Vulnerability Disclosure**: Add `SECURITY.md` with responsible disclosure process
4. **Incident Response**: Define procedures for compromised signing key scenarios
5. **End-of-Life**: Document firmware support lifecycle and EoL procedures
