# Data Privacy Compliance (GDPR & HIPAA)

## Overview

This document assesses the Secure Firmware Update mechanism against major data privacy regulations, specifically the General Data Protection Regulation (GDPR) and the Health Insurance Portability and Accountability Act (HIPAA). 

Since this system manages IoT devices and firmware (not personal user data or medical records directly), the scope of compliance focuses on **telemetry data, audit logs, and security infrastructure**.

---

## 1. GDPR Compliance Checklist

Under GDPR, any data that can identify an individual (including IP addresses and device MAC addresses) is considered Personal Data.

| GDPR Principle | Implementation in this Project | Status |
|---|---|---|
| **Data Minimization (Art. 5c)** | Telemetry only collects `device_id`, `mac_address`, and `ip_address` strictly necessary for security monitoring. No user names or locations are collected. | ✅ Compliant |
| **Storage Limitation (Art. 5e)** | Audit logs (`jsonl`) and telemetry logs must be configured with a log-rotation policy (e.g., delete after 90 days) on the server. | ⚠️ Action Required (Server Admin) |
| **Security of Processing (Art. 32)** | All telemetry and updates are encrypted in transit via TLS 1.2. Firmware is cryptographically signed. | ✅ Compliant |
| **Right to Erasure (Art. 17)** | The API allows revocation of device tokens (`revokeDeviceToken()`). A server-side script should be added to purge MAC/IP logs upon user request. | ⚠️ Action Required (If device tied to user) |
| **Lawful Basis (Art. 6)** | Processing is necessary for the purposes of "Legitimate Interests" (network security and preventing unauthorized access). | ✅ Compliant |

---

## 2. HIPAA Compliance Checklist

If these IoT devices are used in a healthcare setting (e.g., connected medical monitors), the update mechanism must comply with the HIPAA Security Rule.

| HIPAA Safeguard | Implementation in this Project | Status |
|---|---|---|
| **Access Control (164.312(a)(1))** | The update server enforces Role-Based Access Control (RBAC) via JWT. Only Admins can upload firmware. | ✅ Compliant |
| **Audit Controls (164.312(b))** | `audit_log.py` logs all firmware uploads, deployments, and access attempts (including failed logins). | ✅ Compliant |
| **Integrity (164.312(c)(1))** | BearSSL SHA-256 and RSA-2048 signature verification ensures firmware has not been altered or tampered with. | ✅ Compliant |
| **Person or Entity Auth (164.312(d))** | Devices must authenticate using `X-Device-Token`. Server administrators must authenticate via username/password to receive a JWT. | ✅ Compliant |
| **Transmission Security (164.312(e)(1))** | All OTA payloads, manifests, and telemetry events are transmitted over HTTPS/TLS 1.2. | ✅ Compliant |
| **ePHI Protection** | This system does **not** process or store Electronic Protected Health Information (ePHI). It only handles firmware binaries. | ✅ Out of Scope |

---

## 3. Administrator Action Items for Full Compliance

To maintain compliance in a production environment, the system administrator MUST:

1. **Implement Log Retention/Deletion:** Configure a cron job or logrotate to automatically delete `audit_logs/*.jsonl` and `telemetry_events.jsonl` older than 90 days.
2. **Secure the Server:** Ensure the Flask update server is hosted on a hardened machine, utilizing full disk encryption (e.g., LUKS or BitLocker).
3. **Privacy Policy Update:** If device MAC addresses can be linked to specific human users, update your organization's Privacy Policy to disclose that device telemetry is collected for security purposes.
