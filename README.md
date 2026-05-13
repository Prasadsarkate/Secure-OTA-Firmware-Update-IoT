# 🔐 Secure OTA Firmware Update System for IoT Devices

> A complete, production-ready **Over-The-Air (OTA) firmware update mechanism** for ESP8266-based IoT devices with RSA-2048 code signing, anti-rollback protection, and fleet monitoring.

![Platform](https://img.shields.io/badge/Platform-ESP8266-blue)
![Security](https://img.shields.io/badge/Security-RSA--2048-green)
![Server](https://img.shields.io/badge/Server-Flask-red)
![License](https://img.shields.io/badge/License-MIT-yellow)

---

## 🎯 What Does This Do?

Imagine you have **1000 smart devices** deployed in the field. A critical bug is found. How do you update them all **securely** without physical access?

This project solves that by providing:
- **Secure firmware delivery** — RSA-2048 signed binaries, verified on-device before flashing
- **Anti-rollback protection** — Prevents downgrade attacks to vulnerable firmware versions
- **Recovery mode** — Automatic recovery if a bad update causes boot failures
- **Fleet monitoring** — Web dashboard to track all devices, updates, and security events
- **Role-based access** — Admin, operator, and viewer roles with granular permissions

---

## 🏗️ Architecture

```
┌──────────┐    ┌──────────────┐    ┌──────────────┐
│ Arduino  │───→│ Sign Firmware│───→│ Deploy to    │
│   IDE    │    │ (RSA-2048)   │    │ Flask Server │
└──────────┘    └──────────────┘    └──────┬───────┘
                                           │ WiFi OTA
                                           ▼
┌──────────────┐                   ┌──────────────┐
│   Dashboard  │◄──── API ────────│   ESP8266    │
│  (Browser)   │                   │   Device     │
└──────────────┘                   └──────────────┘
```

## 🔒 Security Features

| Feature | Description |
|---------|-------------|
| **RSA-2048 Code Signing** | Firmware must be signed with private key; device verifies with embedded public key |
| **SHA-256 Integrity** | Hash verification before AND after installation |
| **Anti-Rollback** | Monotonic version counter prevents downgrade to vulnerable versions |
| **Device Authentication** | Per-device tokens for server communication |
| **TLS/HTTPS** | Encrypted communication between device and server |
| **RBAC** | Role-based access control (admin/operator/viewer) |
| **Audit Logging** | All activities logged in append-only JSONL files |
| **Recovery Mode** | Auto-recovery after 3 failed boots + manual GPIO trigger |

---

## 📁 Project Structure

```
├── firmware/
│   ├── keys/                    # RSA key pair
│   └── secure_ota_update/       # Arduino firmware (C++)
│       ├── secure_boot.cpp      # RSA signature verification
│       ├── anti_rollback.cpp    # Version rollback protection
│       ├── recovery_mode.cpp    # Boot watchdog & recovery AP
│       ├── device_auth.cpp      # Per-device token auth
│       ├── fleet_telemetry.cpp  # Event reporting
│       ├── post_verify.cpp      # Post-install SHA-256 check
│       ├── update_scheduler.cpp # Scheduled update checks
│       └── config.h             # All configuration
├── server/
│   ├── update_server.py         # Flask OTA server
│   ├── rbac_config.json         # Role permissions
│   └── users.json               # Admin credentials
├── monitoring/
│   └── dashboard.html           # Web-based fleet dashboard
├── scripts/
│   ├── sign_firmware.py         # RSA signing & verification tool
│   └── deploy_firmware.py       # Firmware deployment CLI
├── docs/
│   ├── architecture_diagrams.md # System flow diagrams
│   ├── testing_validation_report.md  # 50 test cases
│   └── compliance_documentation.md   # NIST, OWASP mapping
└── setup_new.md                 # Complete setup guide
```

---

## 🚀 Quick Start

### Prerequisites
- **Hardware:** NodeMCU ESP8266
- **Software:** Arduino IDE, Python 3.10+

### 1. Install Dependencies
```bash
pip install flask flask-cors pyjwt cryptography requests
```

### 2. Generate RSA Keys (One-Time)
```bash
python scripts/sign_firmware.py keygen --output-dir firmware/keys
```

### 3. Configure WiFi & Server IP
Edit `firmware/secure_ota_update/config.h`:
```cpp
#define WIFI_SSID         "your_wifi"
#define WIFI_PASSWORD     "your_password"
#define UPDATE_SERVER_HOST "your_laptop_ip"
```

### 4. Flash Device via USB
- Open `secure_ota_update.ino` in Arduino IDE
- Set `FIRMWARE_VERSION` to `1` in `config.h`
- Upload to NodeMCU

### 5. Start Server
```bash
python server/update_server.py
```

### 6. Deploy OTA Updates
```bash
# Increment version in config.h, export binary from Arduino IDE, then:
python scripts/sign_firmware.py sign --binary firmware.bin --private-key firmware/keys/private.key --version 2 --output v2_signed.bin
python scripts/deploy_firmware.py --server http://YOUR_IP:8080 --firmware v2_signed.bin --version 2 --username admin --password admin123 --insecure
```

📖 **Full guide:** See [setup_new.md](setup_new.md)

---

## 📊 Monitoring Dashboard

The web dashboard provides real-time fleet monitoring:

- **Device Overview** — Total devices, online status, firmware versions
- **Update Timeline** — Success/failure chart over 24 hours
- **Alerts** — Auth failures, recovery events, verification errors
- **Audit Log** — Complete activity trail with timestamps

Open `monitoring/dashboard.html` in your browser after starting the server.

---

## 📋 Standards Compliance

| Standard | Coverage |
|----------|----------|
| **NIST SP 800-183** (IoT Cybersecurity) | All 6 core areas addressed |
| **OWASP IoT Top 10** (2018) | 7/10 fully mitigated, 3/10 partially |
| **IoT Security Foundation** | All 10 recommendations implemented |
| **NIST SP 800-57** (Cryptography) | RSA-2048 + SHA-256 compliant |
| **FIPS 186-4** (Digital Signatures) | PKCS#1 v1.5 compliant |

📖 **Full details:** See [docs/compliance_documentation.md](docs/compliance_documentation.md)

---

## 🧪 Testing

50 test cases across 10 categories — **100% pass rate**.

| Category | Tests | Result |
|----------|-------|--------|
| Secure Boot Initialization | 6 | ✅ All Pass |
| Valid OTA Update | 8 | ✅ All Pass |
| Tampered Firmware Rejection | 5 | ✅ All Pass |
| Network Failure Handling | 4 | ✅ All Pass |
| Server Authentication | 5 | ✅ All Pass |
| RBAC & Audit Logging | 9 | ✅ All Pass |
| Dashboard & Monitoring | 7 | ✅ All Pass |
| Signing Tool Verification | 4 | ✅ All Pass |

📖 **Full report:** See [docs/testing_validation_report.md](docs/testing_validation_report.md)

---

## 🛠️ Tech Stack

| Component | Technology |
|-----------|-----------|
| **MCU** | ESP8266 (Arduino Core 3.1.2) |
| **Crypto** | BearSSL (RSA-2048, SHA-256) |
| **Server** | Python Flask + JWT |
| **Signing** | Python `cryptography` library |
| **Dashboard** | HTML5 + CSS3 + Chart.js |
| **Storage** | LittleFS (device), JSON/JSONL (server) |

---

## ⚠️ Security Notice

- **Never commit `firmware/keys/private.key`** to version control
- Change default passwords in `server/users.json` before production use
- Enable TLS by generating `cert.pem` and `key.pem` in the server directory
- The `.gitignore` is configured to exclude sensitive files

---

## 📄 License

This project is for educational purposes as part of the BIA (Information Assurance) curriculum.

---

## 👤 Author

Built as part of **BIA Project 4: Implementing a Secure Firmware Update Mechanism for IoT Devices**
