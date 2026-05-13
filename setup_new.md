# 🔐 Secure OTA Firmware Update System — Complete Setup Guide

> **Project:** Secure Firmware Update Mechanism for NodeMCU (ESP8266)  
> **Last Updated:** 13 May 2026  
> **Tested With:** ESP8266 Core v3.1.2, Arduino IDE 2.x, Python 3.x

---

## 📋 Table of Contents

1. [Prerequisites](#1-prerequisites)
2. [Project Structure](#2-project-structure)
3. [One-Time Setup](#3-one-time-setup)
4. [First-Time Device Flash (USB)](#4-first-time-device-flash-usb)
5. [Creating & Deploying OTA Updates](#5-creating--deploying-ota-updates)
6. [Monitoring Dashboard](#6-monitoring-dashboard)
7. [Complete Command Reference](#7-complete-command-reference)
8. [Common Errors & Solutions](#8-common-errors--solutions)
9. [Architecture Overview](#9-architecture-overview)
10. [Security Notes](#10-security-notes)

---

## 1. Prerequisites

### Hardware
- **NodeMCU ESP8266** (ESP-12E/F) development board
- **USB Micro-B cable** (for first-time flash)
- **WiFi network** (device and laptop must be on same network)

### Software — Install These First

#### A. Arduino IDE
1. Download from: https://www.arduino.cc/en/software
2. Install ESP8266 Board Package:
   - Go to **File → Preferences**
   - In "Additional Board Manager URLs", add:
     ```
     https://arduino.esp8266.com/stable/package_esp8266com_index.json
     ```
   - Go to **Tools → Board → Board Manager**
   - Search **"esp8266"** and install **esp8266 by ESP8266 Community** (v3.1.2+)

3. Install Arduino Libraries:
   - Go to **Tools → Manage Libraries**
   - Search and install: **ArduinoJson** (v6.x or v7.x)

4. Board Settings (Tools menu):
   | Setting | Value |
   |---------|-------|
   | Board | NodeMCU 1.0 (ESP-12E Module) |
   | Flash Size | 4MB (FS:2MB OTA:~1019KB) |
   | Upload Speed | 115200 |
   | Port | COM3 (or whatever your device shows) |

#### B. Python (3.10+)
1. Download from: https://www.python.org/downloads/
2. Install required packages:
   ```powershell
   pip install flask flask-cors pyjwt cryptography requests
   ```

---

## 2. Project Structure

```
BIA project 4/
├── firmware/
│   ├── keys/                          # RSA key pair (generated once)
│   │   ├── private.key                # ⚠️ NEVER share this!
│   │   ├── public.key                 # Used for verification
│   │   └── public_key.h               # Auto-generated Arduino header
│   └── secure_ota_update/             # Arduino firmware source code
│       ├── secure_ota_update.ino      # Main sketch
│       ├── config.h                   # ⭐ All configuration here
│       ├── secure_boot.cpp/h          # Signature verification
│       ├── anti_rollback.cpp/h        # Version rollback protection
│       ├── device_auth.cpp/h          # Device authentication
│       ├── fleet_telemetry.cpp/h      # Telemetry reporting
│       ├── recovery_mode.cpp/h        # Watchdog & recovery
│       ├── update_scheduler.cpp/h     # Scheduled update checks
│       └── post_verify.cpp/h          # Post-install verification
├── server/
│   ├── update_server.py               # Flask OTA server
│   ├── users.json                     # Admin credentials
│   ├── device_registry.json           # Auto-generated device list
│   ├── manifest.json                  # Current firmware manifest
│   └── firmware/                      # Stored firmware binaries
│       └── v2/
│           └── firmware_signed.bin
├── monitoring/
│   └── index.html                     # Web dashboard
├── scripts/
│   ├── sign_firmware.py               # Sign & verify firmware
│   └── deploy_firmware.py             # Upload to server
└── setup_new.md                       # ⭐ This file
```

---

## 3. One-Time Setup

### Step 1: Generate RSA-2048 Key Pair

Run this command **only once**. These keys are used for all future firmware signing.

```powershell
cd "D:\BIA project 4"
python scripts\sign_firmware.py keygen --output-dir firmware\keys
```

**Output:**
```
[keygen] Private key: firmware\keys\private.key
[keygen] Public key:  firmware\keys\public.key
[keygen] Arduino header: firmware\keys\public_key.h
```

### Step 2: Copy Public Key to Firmware Code

The public key in `secure_boot.cpp` must match `firmware\keys\public.key`.

Open `firmware\secure_ota_update\secure_boot.cpp` and update the `SIGNING_PUBLIC_KEY` 
variable with the content from `firmware\keys\public_key.h`.

> ⚠️ **CRITICAL:** If you ever regenerate keys, you MUST:
> 1. Update `secure_boot.cpp` with the new public key
> 2. Flash the device via USB again (OTA won't work with mismatched keys)
> 3. Re-sign all firmware with the new private key

### Step 3: Configure WiFi & Server IP

Edit `firmware\secure_ota_update\config.h`:

```cpp
// Your WiFi credentials
#define WIFI_SSID                 "your_wifi_name"
#define WIFI_PASSWORD             "your_wifi_password"

// Your laptop's IP address on the same network
#define UPDATE_SERVER_HOST        "10.220.102.176"    // Change this!
#define UPDATE_SERVER_PORT        8080
#define MANIFEST_URL              "http://10.220.102.176:8080/api/manifest"
#define TELEMETRY_URL             "http://10.220.102.176:8080/api/telemetry"
#define RECOVERY_FIRMWARE_URL     "http://10.220.102.176:8080/api/firmware/recovery"
```

**How to find your laptop's IP:**
```powershell
ipconfig
```
Look for **IPv4 Address** under your active WiFi adapter.

---

## 4. First-Time Device Flash (USB)

> ⚠️ The very first flash MUST be done via USB cable. OTA only works after this.

### Step 1: Set Version to 1
In `config.h`:
```cpp
#define FIRMWARE_VERSION          1
#define FIRMWARE_VERSION_STRING   "1.0.0"
```

### Step 2: Connect & Upload
1. Connect NodeMCU to laptop via USB cable
2. Open `firmware\secure_ota_update\secure_ota_update.ino` in Arduino IDE
3. Select correct **Port** in Tools menu (e.g., COM3)
4. **Close Serial Monitor** if it's open (otherwise upload will fail!)
5. Click **Upload** (→ arrow button)
6. Wait for "Done uploading"

### Step 3: Verify on Serial Monitor
1. Open **Tools → Serial Monitor**
2. Set baud rate to **115200**
3. Press **RST** button on NodeMCU
4. You should see:
```
========================================
  Secure Firmware Update System
  Version: 1.0.0 (build 1)
  Device: NodeMCU-Secure
========================================

[Recovery] Boot count: 1/3
[DeviceAuth] Token loaded: dev-XXXXXX
[AntiRollback] Current min version: 1
[SecureBoot] Initializing RSA-2048 signature verification...
[SecureBoot] Signature verification ENABLED
[Telemetry] Initialized
[Scheduler] Initializing...

[MAIN] ✓ All systems initialized
```

---

## 5. Creating & Deploying OTA Updates

This is the main workflow you'll use every time you want to push a new firmware version.

### Step 1: Start the Update Server

Open a terminal and run (keep this running):
```powershell
cd "D:\BIA project 4"
python server\update_server.py
```

You should see:
```
=== Secure OTA Update Server ===
 * Running on http://127.0.0.1:8080
 * Running on http://10.220.102.176:8080
```

### Step 2: Increment Version Number

In `config.h`, change version to the **next number**:
```cpp
#define FIRMWARE_VERSION          2        // Was 1, now 2
#define FIRMWARE_VERSION_STRING   "2.0.0"  // Update this too
```

### Step 3: Export Compiled Binary

In Arduino IDE:
1. Go to **Sketch → Export compiled Binary**
2. Wait for compilation to finish
3. The `.bin` file will be saved at:
   ```
   firmware\secure_ota_update\build\esp8266.esp8266.nodemcuv2\secure_ota_update.ino.bin
   ```

### Step 4: Sign the Binary

```powershell
python scripts\sign_firmware.py sign --binary "firmware\secure_ota_update\build\esp8266.esp8266.nodemcuv2\secure_ota_update.ino.bin" --private-key firmware\keys\private.key --version 2 --output v2_signed.bin
```

**Expected output:**
```
[sign] Binary size: 431024 bytes
[sign] SHA-256: da32560b32542ea6...
[sign] Signature size: 256 bytes
[sign] Signed binary: v2_signed.bin (431284 bytes)
[sign] Format: firmware(431024) + sig(256) + sigLen(4)
```

> ⚠️ **IMPORTANT:** The signed binary format is:
> `[firmware_data] + [RSA signature 256 bytes] + [signature_length 4 bytes LE]`
> The trailing 4-byte length field is required by ESP8266's Updater library.

### Step 5: (Optional) Verify the Signed Binary

```powershell
python scripts\sign_firmware.py verify --binary v2_signed.bin --public-key firmware\keys\public.key
```

Expected: `[verify] SUCCESS: Signature is VALID`

### Step 6: Deploy to Server

```powershell
python scripts\deploy_firmware.py --server http://10.220.102.176:8080 --firmware v2_signed.bin --version 2 --username admin --password admin123 --insecure
```

> ⚠️ Replace `10.220.102.176` with your actual laptop IP!

### Step 7: Trigger the Update

**Option A:** Press the **RST** button on NodeMCU (instant check)

**Option B:** Wait for the scheduled check (default: every 6 hours)

### Step 8: Verify Success

On the Serial Monitor, you should see:
```
[SecureBoot] Updating to version 2...
[SecureBoot] Downloading firmware from: http://10.220.102.176:8080/api/firmware/2/full
[SecureBoot] ✓ Update downloaded and verified successfully!
[SecureBoot] Rebooting into new firmware...
```

After reboot:
```
  Secure Firmware Update System
  Version: 2.0.0 (build 2)
```

---

## 6. Monitoring Dashboard

### Open the Dashboard
1. Open `monitoring/index.html` in your browser
2. Login with: **admin / admin123**
3. Set server URL to: `http://10.220.102.176:8080` (your laptop IP)

### Dashboard Tabs
| Tab | Shows |
|-----|-------|
| **Devices** | All registered devices, online status, firmware version |
| **Alerts** | Failed updates, auth failures, signature errors |
| **Audit Log** | Login attempts, firmware uploads, downloads |

---

## 7. Complete Command Reference

### Key Generation (One-Time)
```powershell
python scripts\sign_firmware.py keygen --output-dir firmware\keys
```

### Sign Firmware
```powershell
python scripts\sign_firmware.py sign ^
  --binary "path\to\firmware.bin" ^
  --private-key firmware\keys\private.key ^
  --version <VERSION_NUMBER> ^
  --output v<VERSION>_signed.bin
```

### Verify Signed Binary
```powershell
python scripts\sign_firmware.py verify ^
  --binary v<VERSION>_signed.bin ^
  --public-key firmware\keys\public.key
```

### Deploy to Server
```powershell
python scripts\deploy_firmware.py ^
  --server http://<YOUR_IP>:8080 ^
  --firmware v<VERSION>_signed.bin ^
  --version <VERSION_NUMBER> ^
  --username admin ^
  --password admin123 ^
  --insecure
```

### Start Server
```powershell
python server\update_server.py
```

---

## 8. Common Errors & Solutions

### ❌ ERROR[12]: Signature verification failed

**Cause:** Key mismatch between device firmware and signed binary.

**Solutions:**
1. Make sure `secure_boot.cpp` has the same public key as `firmware\keys\public.key`
2. Make sure you signed the binary with `firmware\keys\private.key` (the matching private key)
3. If you regenerated keys, you MUST re-flash the device via USB first
4. Make sure the signing format includes the 4-byte signature length trailer

---

### ❌ HTTP error: connection failed (error -1)

**Cause:** Device cannot reach the server.

**Solutions:**
1. Make sure the server is running (`python server\update_server.py`)
2. Check that `config.h` has the correct server IP address
3. Make sure device and laptop are on the **same WiFi network**
4. Make sure deploy command uses the actual IP, not `localhost`

---

### ❌ Unauthorized (401)

**Cause:** Server requires device authentication for firmware download.

**Solution:** This has been fixed in `update_server.py` — the firmware download 
endpoint no longer requires device auth headers (manifest endpoint still does).

---

### ❌ COM3: PermissionError / Access is denied

**Cause:** Another program is using the serial port.

**Solutions:**
1. **Close Serial Monitor** in Arduino IDE before uploading
2. Close any other serial terminal (PuTTY, etc.)
3. Unplug and replug the USB cable
4. Try a different USB port

---

### ❌ sign_firmware.py: unrecognized arguments

**Cause:** Command was pasted twice in one line.

**Solution:** Clear the terminal line completely, then paste the command only once.

---

### ❌ Device not showing on Dashboard

**Cause:** Device hasn't contacted the server yet.

**Solution:** Press the RST button on NodeMCU. It checks the server immediately on boot.

---

### ❌ Version shows 0 online / No updates happening

**Cause:** Device is waiting for the 6-hour scheduled check interval.

**Solution:** Press RST button to force an immediate check.

---

## 9. Architecture Overview

```
┌─────────────────────────────────────────────────────────┐
│                    DEPLOYMENT PIPELINE                   │
│                                                         │
│  Arduino IDE                                            │
│  ┌──────────┐    sign_firmware.py    deploy_firmware.py  │
│  │ Compile  │──→ Sign with ──────→ Upload to ──────→    │
│  │ .ino.bin │    private.key        Flask Server         │
│  └──────────┘                                           │
└─────────────────────────────────────────────────────────┘
                                          │
                                          ▼
┌─────────────────────────────────────────────────────────┐
│                    UPDATE SERVER (Flask)                 │
│                    Port 8080                             │
│                                                         │
│  /api/manifest          → Returns version & firmware URL│
│  /api/firmware/v2/full  → Serves signed binary          │
│  /api/telemetry         → Receives device events        │
│  /api/devices           → Lists registered devices      │
│  /api/audit             → Shows audit logs              │
└─────────────────────────────────────────────────────────┘
                                          │
                                          ▼
┌─────────────────────────────────────────────────────────┐
│                    ESP8266 DEVICE                        │
│                                                         │
│  1. Check /api/manifest for new version                 │
│  2. Compare with current FIRMWARE_VERSION               │
│  3. Anti-rollback check (version >= minimum)            │
│  4. Download signed binary                              │
│  5. Verify RSA-2048 signature using public key           │
│  6. Flash to OTA partition                              │
│  7. Reboot into new firmware                            │
│  8. Report telemetry (success/failure)                  │
└─────────────────────────────────────────────────────────┘
```

### Signed Binary Format (ESP8266 Compatible)

```
┌────────────────────────┬──────────────────┬──────────────┐
│     Firmware Data      │  RSA Signature   │  Sig Length   │
│     (N bytes)          │  (256 bytes)     │  (4 bytes LE) │
└────────────────────────┴──────────────────┴──────────────┘
│←────── hashed ────────→│←── verified ────→│←── checked ──→│
```

### Security Features

| Feature | Description |
|---------|-------------|
| **RSA-2048 Signing** | Firmware must be signed with private key; device verifies with public key |
| **Anti-Rollback** | Device refuses firmware older than current minimum version |
| **Device Authentication** | Each device has a unique token for server communication |
| **Post-Install Verify** | SHA-256 hash check after flashing to detect corruption |
| **Recovery Mode** | After 3 failed boots, device enters safe mode with WiFi AP |
| **Fleet Telemetry** | Devices report events (boot, update, failure) to server |

---

## 10. Security Notes

### Before Production Deployment

1. **Change default credentials** in `server/users.json`:
   ```json
   {
     "admin": {
       "password_hash": "<generate new bcrypt hash>",
       "role": "admin"
     }
   }
   ```

2. **Change recovery mode password** in `config.h`:
   ```cpp
   #define RECOVERY_AP_PASSWORD      "a_strong_password_here"
   ```

3. **Enable TLS/HTTPS** on the server:
   ```powershell
   openssl req -x509 -newkey rsa:2048 -keyout server/key.pem -out server/cert.pem -days 365 -nodes
   ```
   The server auto-detects `cert.pem` and `key.pem` in the server directory.

4. **Protect your private key:**
   - `firmware/keys/private.key` should NEVER be committed to Git
   - The `.gitignore` in the keys folder already excludes it
   - Store it in a secure location (e.g., encrypted USB drive)

5. **Disable development mode** auto-registration in production.

---

## 🔄 Quick Reference: OTA Update Checklist

```
□ 1. Server running?          → python server\update_server.py
□ 2. Version incremented?     → config.h → FIRMWARE_VERSION
□ 3. Binary exported?         → Sketch → Export compiled Binary
□ 4. Binary signed?           → python scripts\sign_firmware.py sign ...
□ 5. Deployed to server?      → python scripts\deploy_firmware.py ...
□ 6. Device reset/waiting?    → Press RST or wait for scheduled check
□ 7. Check dashboard          → monitoring/index.html
```

---

*Created with ❤️ for the BIA Project 4 Secure OTA System*
