# NIST Compliance Mapping — NISTIR 8259A

## IoT Device Cybersecurity Capability Core Baseline

This document maps our Secure Firmware Update implementation to the requirements of **NISTIR 8259A** (IoT Device Cybersecurity Capability Core Baseline) and **NISTIR 8425** (Profile for Consumer IoT Products).

---

## Compliance Matrix

| NIST Requirement | Section | Our Implementation | Status |
|---|---|---|---|
| **Device Identification** | 8259A §4.1 | Unique device ID from ESP chip ID; stored in telemetry | ✅ Compliant |
| **Device Configuration** | 8259A §4.2 | Config via LittleFS JSON files; schedule config | ✅ Compliant |
| **Data Protection** | 8259A §4.3 | TLS 1.2 for all communications; cert pinning | ✅ Compliant |
| **Logical Access** | 8259A §4.4 | Device tokens for server auth; RBAC on server | ✅ Compliant |
| **Software Update** | 8259A §4.5 | See detailed breakdown below | ✅ Compliant |
| **Cybersecurity State Awareness** | 8259A §4.6 | Telemetry reporting; fleet dashboard | ✅ Compliant |

---

## Detailed: Software Update Requirements (§4.5)

| Sub-Requirement | Description | Implementation | File Reference |
|---|---|---|---|
| **Authorized Updates** | Only authorized entities can update | RSA-2048 signature verification; only firmware signed with private key accepted | `secure_boot.cpp` |
| **Update Integrity** | Verify integrity before installation | SHA-256 hash + RSA signature checked before flash write | `secure_boot.cpp` |
| **Update Authenticity** | Verify source authenticity | BearSSL PKCS#1 v1.5 verification with embedded public key | `secure_boot.h` |
| **Post-Install Verification** | Verify after installation | SHA-256 self-check of running firmware after reboot | `post_verify.cpp` |
| **Rollback Prevention** | Prevent downgrade to vulnerable versions | Monotonic version counter in LittleFS | `anti_rollback.cpp` |
| **Update Configurability** | Allow update management | Scheduler with intervals, maintenance windows, manual override | `update_scheduler.cpp` |
| **Secure Communication** | Encrypted update delivery | TLS 1.2 with Root CA certificate pinning | `secure_boot.cpp`, `root_ca.h` |
| **Recovery Mechanism** | Handle failed updates | Boot-count watchdog; Recovery AP with HTTP upload | `recovery_mode.cpp` |
| **Audit Trail** | Log update activities | Server-side JSONL audit log; device telemetry events | `update_server.py`, `fleet_telemetry.cpp` |

---

## NISTIR 8425 — Consumer IoT Profile

| Criterion | Requirement | Our Status |
|---|---|---|
| Asset ID | Unique per-device identifier | ✅ ESP Chip ID |
| Product Security | Authenticate update source | ✅ RSA-2048 + device tokens |
| Automatic Updates | Support for automatic updating | ✅ Scheduler with configurable interval |
| Security Patching | Timely security updates | ✅ CI/CD signing pipeline |
| Transparency | Support period documentation | ✅ Documented in key_management_guide |
| Vulnerability Disclosure | Process for reporting | 📋 Recommended: add SECURITY.md |

---

## Gaps & Recommendations

> [!WARNING]
> **Physical Security**: ESP8266 cannot meet NIST requirements for tamper-resistant key storage (external SPI flash). For deployments requiring physical security, migrate to ESP32-S2/S3 with hardware secure boot and flash encryption.

> [!NOTE]
> **Key Management**: NIST recommends HSM-based key storage. Our implementation supports HashiCorp Vault integration for CI/CD signing keys. See `key_management_guide.md`.
