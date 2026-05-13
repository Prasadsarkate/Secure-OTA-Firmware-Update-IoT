/*
 * recovery_mode.cpp — Boot Watchdog & Recovery Mode Implementation
 */
#include "recovery_mode.h"
#include "config.h"
#include "fleet_telemetry.h"
#include <LittleFS.h>
#include <ArduinoJson.h>
#include <ESP8266WebServer.h>
#include <Updater.h>

static bool recoveryActive = false;
static uint8_t bootCount = 0;
static ESP8266WebServer* recoveryServer = nullptr;

// HTML for the recovery upload page
static const char RECOVERY_HTML[] PROGMEM = R"HTML(
<!DOCTYPE html><html><head><meta charset='utf-8'>
<meta name='viewport' content='width=device-width,initial-scale=1'>
<title>NodeMCU Recovery Mode</title>
<style>
body{font-family:sans-serif;background:#1a1a2e;color:#eee;display:flex;justify-content:center;align-items:center;min-height:100vh;margin:0}
.card{background:#16213e;padding:2rem;border-radius:16px;box-shadow:0 8px 32px rgba(0,0,0,.3);max-width:400px;width:90%;text-align:center}
h1{color:#e94560;font-size:1.5rem;margin-bottom:.5rem}
p{color:#a8a8b3;font-size:.9rem}
.warn{background:#e9456020;border:1px solid #e94560;border-radius:8px;padding:.75rem;margin:1rem 0;color:#e94560;font-size:.85rem}
form{margin-top:1.5rem}
input[type=file]{display:block;width:100%;padding:.5rem;margin:.5rem 0;background:#0f3460;border:1px solid #533483;border-radius:8px;color:#eee}
button{background:linear-gradient(135deg,#e94560,#533483);color:#fff;border:none;padding:.75rem 2rem;border-radius:8px;cursor:pointer;font-size:1rem;width:100%;margin-top:.5rem}
button:hover{opacity:.9}
.progress{width:100%;height:8px;background:#0f3460;border-radius:4px;margin-top:1rem;display:none}
.progress-bar{height:100%;background:linear-gradient(90deg,#e94560,#533483);border-radius:4px;width:0;transition:width .3s}
#status{margin-top:1rem;font-size:.85rem}
</style></head><body>
<div class='card'>
<h1>⚠ Recovery Mode</h1>
<p>Device entered recovery due to boot failures.<br>Upload firmware to restore operation.</p>
<div class='warn'>⚡ Signature verification is DISABLED in recovery mode</div>
<form method='POST' action='/update' enctype='multipart/form-data' id='uploadForm'>
<input type='file' name='firmware' accept='.bin' required>
<button type='submit'>Upload Firmware</button>
</form>
<div class='progress' id='progressWrap'><div class='progress-bar' id='progressBar'></div></div>
<div id='status'></div>
<br><a href='/reset' style='color:#533483;font-size:.85rem'>Factory Reset</a>
</div>
<script>
document.getElementById('uploadForm').onsubmit=function(e){
  e.preventDefault();
  var f=new FormData(this);
  var xhr=new XMLHttpRequest();
  xhr.open('POST','/update',true);
  document.getElementById('progressWrap').style.display='block';
  xhr.upload.onprogress=function(e){if(e.lengthComputable){
    var p=Math.round(e.loaded/e.total*100);
    document.getElementById('progressBar').style.width=p+'%';
    document.getElementById('status').textContent=p+'% uploaded';
  }};
  xhr.onload=function(){document.getElementById('status').innerHTML=xhr.responseText;};
  xhr.send(f);
};
</script></body></html>
)HTML";

static uint8_t readBootCount() {
    if (!LittleFS.exists(BOOT_COUNT_PATH)) return 0;
    File f = LittleFS.open(BOOT_COUNT_PATH, "r");
    if (!f) return 0;
    StaticJsonDocument<128> doc;
    if (deserializeJson(doc, f)) { f.close(); return 0; }
    f.close();
    return doc["count"] | 0;
}

static void writeBootCount(uint8_t count) {
    File f = LittleFS.open(BOOT_COUNT_PATH, "w");
    if (!f) return;
    StaticJsonDocument<128> doc;
    doc["count"] = count;
    serializeJson(doc, f);
    f.close();
}

static bool checkGPIOTrigger() {
    pinMode(RECOVERY_GPIO_PIN, INPUT_PULLUP);
    if (digitalRead(RECOVERY_GPIO_PIN) == LOW) {
        Serial.println(F("[Recovery] GPIO0 held — waiting for hold duration..."));
        unsigned long start = millis();
        while (digitalRead(RECOVERY_GPIO_PIN) == LOW) {
            if (millis() - start >= RECOVERY_GPIO_HOLD_MS) {
                Serial.println(F("[Recovery] GPIO0 held long enough — entering recovery"));
                return true;
            }
            delay(50);
        }
    }
    return false;
}

void initRecovery() {
    Serial.println(F("[Recovery] Checking boot status..."));

    // Ensure LittleFS
    if (!LittleFS.begin()) { LittleFS.format(); LittleFS.begin(); }
    if (!LittleFS.exists("/sys")) LittleFS.mkdir("/sys");

    // Check GPIO trigger first
    if (checkGPIOTrigger()) {
        recoveryActive = true;
        enterRecoveryMode();
        return;
    }

    // Read and increment boot counter
    bootCount = readBootCount();
    bootCount++;
    writeBootCount(bootCount);
    Serial.printf("[Recovery] Boot count: %u / %u\n", bootCount, RECOVERY_BOOT_THRESHOLD);

    if (bootCount >= RECOVERY_BOOT_THRESHOLD) {
        Serial.println(F("[Recovery] Boot threshold exceeded — entering recovery"));
        recoveryActive = true;
        reportTelemetry(TelemetryEvent::RECOVERY_ENTERED, "Boot failures exceeded threshold");
        enterRecoveryMode();
    }
}

bool isRecoveryMode() { return recoveryActive; }

void markBootSuccessful() {
    Serial.println(F("[Recovery] ✓ Boot marked successful — resetting counter"));
    bootCount = 0;
    writeBootCount(0);
    reportTelemetry(TelemetryEvent::BOOT_OK, "");
}

void enterRecoveryMode() {
    recoveryActive = true;
    Serial.println(F("\n╔══════════════════════════════════╗"));
    Serial.println(F("║       RECOVERY MODE ACTIVE       ║"));
    Serial.println(F("╚══════════════════════════════════╝"));

    // Configure LED for SOS pattern
    pinMode(LED_BUILTIN_PIN, OUTPUT);

    // Start WiFi AP
    String apName = String(RECOVERY_AP_PREFIX) + String(ESP.getChipId(), HEX);
    WiFi.mode(WIFI_AP);
    WiFi.softAP(apName.c_str(), RECOVERY_AP_PASSWORD);
    Serial.printf("[Recovery] AP started: %s (password: %s)\n",
                  apName.c_str(), RECOVERY_AP_PASSWORD);
    Serial.printf("[Recovery] IP: %s\n", WiFi.softAPIP().toString().c_str());

    // Start HTTP server
    recoveryServer = new ESP8266WebServer(80);

    recoveryServer->on("/", HTTP_GET, []() {
        recoveryServer->send_P(200, "text/html", RECOVERY_HTML);
    });

    recoveryServer->on("/update", HTTP_POST, []() {
        if (Update.hasError()) {
            recoveryServer->send(500, "text/html", "<b style='color:#e94560'>Update FAILED!</b> Reboot and retry.");
        } else {
            recoveryServer->send(200, "text/html", "<b style='color:#00ff88'>Update OK!</b> Rebooting...");
            delay(1000);
            ESP.restart();
        }
    }, []() {
        HTTPUpload& upload = recoveryServer->upload();
        if (upload.status == UPLOAD_FILE_START) {
            Serial.printf("[Recovery] Receiving: %s\n", upload.filename.c_str());
            uint32_t maxSize = (ESP.getFreeSketchSpace() - 0x1000) & 0xFFFFF000;
            Update.begin(maxSize);
        } else if (upload.status == UPLOAD_FILE_WRITE) {
            Update.write(upload.buf, upload.currentSize);
        } else if (upload.status == UPLOAD_FILE_END) {
            Update.end(true);
            Serial.printf("[Recovery] Upload complete: %u bytes\n", upload.totalSize);
        }
    });

    recoveryServer->on("/reset", HTTP_GET, []() {
        recoveryServer->send(200, "text/html", "Factory reset in progress...");
        delay(500);
        factoryReset();
    });

    recoveryServer->begin();
    Serial.println(F("[Recovery] HTTP server started on port 80"));
}

void handleRecoveryLoop() {
    if (!recoveryServer) return;
    recoveryServer->handleClient();

    // SOS LED pattern: ...---...
    static unsigned long lastBlink = 0;
    static int sosStep = 0;
    const int sosPattern[] = {100,100,100,100,100,300,300,300,300,300,300,300,100,100,100,100,100,700};
    const int sosLen = 18;
    if (millis() - lastBlink > (unsigned long)sosPattern[sosStep % sosLen]) {
        digitalWrite(LED_BUILTIN_PIN, !digitalRead(LED_BUILTIN_PIN));
        lastBlink = millis();
        sosStep = (sosStep + 1) % sosLen;
    }
}

void factoryReset() {
    Serial.println(F("[Recovery] === FACTORY RESET ==="));
    LittleFS.format();
    delay(500);
    ESP.restart();
}

uint8_t getBootCount() { return bootCount; }
