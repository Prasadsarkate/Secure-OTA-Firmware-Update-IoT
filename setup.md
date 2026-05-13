# Project Setup & Usage Guide

**Project:** Secure Firmware Update Mechanism for IoT Devices (ESP8266)

This guide walks you through the complete process of setting up the environment, generating cryptographic keys, configuring the firmware, and performing your first secure Over-The-Air (OTA) update.

---

## Prerequisites

1. **Hardware:** NodeMCU ESP8266 (or equivalent ESP8266 board) and a Micro-USB cable.
2. **Software:** 
   - [Python 3.10+](https://www.python.org/downloads/) (Ensure "Add python.exe to PATH" is checked during installation).
   - [Arduino IDE](https://www.arduino.cc/en/software).
3. **Arduino Core:** Install the ESP8266 board package in Arduino IDE via the Boards Manager.
4. **Arduino Libraries:** Install the `ArduinoJson` library via the Arduino Library Manager.

---

## Phase 1: Environment Setup & Key Generation

1. **Install Python Dependencies:**
   Open a terminal in the project root directory (`D:\BIA project 4`) and run:
   ```powershell
   pip install -r scripts/requirements.txt
   pip install -r server/requirements.txt
   ```

2. **Generate Cryptographic Keys:**
   You need a private key to sign firmware, and a public key to put on the device. Run:
   ```powershell
   python scripts\sign_firmware.py keygen --output-dir firmware\keys\
   ```
   *This creates `private.key`, `public.key`, and an Arduino header file `public_key.h`.*

---

## Phase 2: Firmware Configuration & Flashing

1. **Embed the Public Key:**
   - Open `firmware\keys\public_key.h` and copy the entire block of text (from `-----BEGIN PUBLIC KEY-----` to `-----END PUBLIC KEY-----`).
   - Open `firmware\secure_ota_update\secure_boot.cpp`.
   - Paste the copied text over the placeholder value inside `const char SIGNING_PUBLIC_KEY[] PROGMEM = R"KEY( ... )KEY";`.

2. **Configure Network & Server Settings:**
   - Open `firmware\secure_ota_update\config.h`.
   - Update `WIFI_SSID` and `WIFI_PASSWORD` with your local WiFi credentials.
   - Change the IP address in `UPDATE_SERVER_HOST`, `MANIFEST_URL`, and `TELEMETRY_URL` to the local IP address of the computer running the update server (e.g., `192.168.1.100`).

3. **Flash the Device:**
   - Connect the NodeMCU to your PC via USB.
   - Open `secure_ota_update.ino` in the Arduino IDE.
   - Select your board (`NodeMCU 1.0 (ESP-12E Module)`) and COM Port.
   - Click **Upload**.

---

## Phase 3: Start the Update Server & Dashboard

1. **Start the Flask Server:**
   Open a new terminal in the project root and run:
   ```powershell
   python server\update_server.py
   ```
   *The server will start listening on port 8080.*

2. **Open the Monitoring Dashboard:**
   - Navigate to `monitoring\dashboard.html` and open it in any web browser.
   - Login using the default admin credentials:
     - **Username:** `admin`
     - **Password:** `admin123`
   - You should see the dashboard load. If your NodeMCU is powered on and connected to WiFi, it will automatically register itself and appear in the "Devices" table.

---

## Phase 4: Performing a Secure OTA Update

To test the OTA update pipeline, you will compile a new firmware version, sign it, and push it to the server.

1. **Bump the Version:**
   In the Arduino IDE, open `config.h` and change `#define FIRMWARE_VERSION 1` to `#define FIRMWARE_VERSION 2`.

2. **Export the Compiled Binary:**
   In the Arduino IDE menu, go to **Sketch -> Export compiled Binary**. This creates a `.bin` file in your sketch folder.

3. **Sign the Firmware:**
   In your terminal, use the signing script to cryptographically sign the `.bin` file. Adjust the path to your compiled `.bin` file accordingly:
   ```powershell
   python scripts\sign_firmware.py sign --binary "firmware\secure_ota_update\build\esp8266.esp8266.nodemcuv2\secure_ota_update.ino.bin" --private-key firmware\keys\private.key --version 2 --output v2_signed.bin
   ```

4. **Upload to the Update Server:**
   Deploy the signed binary (`v2_signed.bin`) to your server via the API script:
   ```powershell
   python scripts\deploy_firmware.py --server http://localhost:8080 --firmware v2_signed.bin --version 2 --username admin --password admin123 --insecure
   ```

5. **Watch the Magic Happen:**
   - Look at your NodeMCU's serial monitor output. It checks for updates every few hours, but you can reboot it to force it to check quickly.
   - The device will download the manifest, see that `v2` is available, verify the RSA signature, and flash itself.
   - Check the **Dashboard** in your browser. You will see a `update_success` event appear in the Alerts/Telemetry tab!

---

## Emergency Recovery Mode

If a bad firmware update somehow causes the device to crash continuously:
1. The device will count consecutive boot failures.
2. After 3 failures, it will automatically enter **Recovery Mode**.
3. It will broadcast a WiFi network called `NodeMCU_Recovery`.
4. Connect to this WiFi and navigate to `http://192.168.4.1`.
5. You will be presented with a web interface to manually upload a stable `.bin` file to rescue the device.
