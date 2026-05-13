#!/usr/bin/env python3
"""
update_server.py — Secure OTA Update Server (Flask)
====================================================
HTTPS update server with:
  - TLS 1.2 support
  - Device token authentication
  - Role-based access control (RBAC)
  - Audit logging (append-only JSONL)
  - Firmware manifest serving
  - Delta update support
  - Telemetry ingestion
  - Admin API for firmware upload

Requirements: pip install flask flask-cors PyJWT
"""

import json
import os
import sys
import hashlib
import jwt
import functools
from datetime import datetime, timezone, timedelta
from pathlib import Path

from flask import Flask, request, jsonify, send_file, abort
from flask_cors import CORS

# ============================================================
#  Configuration
# ============================================================
BASE_DIR = Path(__file__).parent
FIRMWARE_DIR = BASE_DIR / "firmware"
DEVICE_REGISTRY = BASE_DIR / "device_registry.json"
RBAC_CONFIG = BASE_DIR / "rbac_config.json"
USERS_FILE = BASE_DIR / "users.json"
MANIFEST_FILE = BASE_DIR / "manifest.json"
AUDIT_LOG_DIR = BASE_DIR / "audit_logs"

JWT_SECRET = os.environ.get("JWT_SECRET", "CHANGE-THIS-IN-PRODUCTION-use-env-var")
JWT_EXPIRY_HOURS = 24

app = Flask(__name__)
CORS(app)

# ============================================================
#  Audit Logging
# ============================================================
def audit_log(user, action, target="", result="success", details=""):
    """Append an audit log entry (JSONL format)."""
    AUDIT_LOG_DIR.mkdir(exist_ok=True)
    log_file = AUDIT_LOG_DIR / f"audit_{datetime.now().strftime('%Y-%m-%d')}.jsonl"
    entry = {
        "timestamp": datetime.now(timezone.utc).isoformat(),
        "user": user,
        "action": action,
        "target": target,
        "result": result,
        "details": details,
        "ip": request.remote_addr if request else "system"
    }
    with open(log_file, "a") as f:
        f.write(json.dumps(entry) + "\n")

# ============================================================
#  RBAC Helpers
# ============================================================
def load_rbac():
    if RBAC_CONFIG.exists():
        with open(RBAC_CONFIG) as f:
            return json.load(f)
    return {"roles": {"admin": ["*"], "operator": ["firmware:deploy", "devices:read", "audit:read"], "viewer": ["devices:read"]}}

def load_users():
    if USERS_FILE.exists():
        with open(USERS_FILE) as f:
            return json.load(f)
    # Default users (change in production!)
    default_users = {
        "admin": {"password": "admin123", "role": "admin"},
        "operator": {"password": "oper123", "role": "operator"},
        "viewer": {"password": "view123", "role": "viewer"}
    }
    with open(USERS_FILE, "w") as f:
        json.dump(default_users, f, indent=2)
    return default_users

def check_permission(required_permission):
    """Decorator to check JWT token and RBAC permission."""
    def decorator(func):
        @functools.wraps(func)
        def wrapper(*args, **kwargs):
            token = request.headers.get("Authorization", "").replace("Bearer ", "")
            if not token:
                abort(401, "Missing Authorization header")
            try:
                payload = jwt.decode(token, JWT_SECRET, algorithms=["HS256"])
            except jwt.ExpiredSignatureError:
                abort(401, "Token expired")
            except jwt.InvalidTokenError:
                abort(401, "Invalid token")

            role = payload.get("role", "")
            rbac = load_rbac()
            permissions = rbac.get("roles", {}).get(role, [])

            if "*" not in permissions and required_permission not in permissions:
                audit_log(payload.get("user", "unknown"), "access_denied",
                          target=request.path, result="denied",
                          details=f"Required: {required_permission}")
                abort(403, "Insufficient permissions")

            request.user = payload.get("user", "unknown")
            request.role = role
            return func(*args, **kwargs)
        return wrapper
    return decorator

def check_device_auth():
    """Verify device authentication token."""
    device_token = request.headers.get("X-Device-Token", "")
    device_id = request.headers.get("X-Device-Id", "")
    if not device_token:
        return False, "Missing X-Device-Token"

    if not DEVICE_REGISTRY.exists():
        # Auto-register unknown devices in dev mode
        registry = {}
    else:
        with open(DEVICE_REGISTRY) as f:
            registry = json.load(f)

    # Check token against registry
    if device_id in registry:
        if registry[device_id].get("token") != device_token:
            audit_log("device:" + device_id, "auth_failure", result="denied")
            return False, "Invalid token"
        if registry[device_id].get("revoked", False):
            return False, "Device revoked"
    else:
        # Auto-register (dev mode) — disable in production
        registry[device_id] = {
            "token": device_token,
            "registered_at": datetime.now(timezone.utc).isoformat(),
            "last_seen": datetime.now(timezone.utc).isoformat()
        }
        with open(DEVICE_REGISTRY, "w") as f:
            json.dump(registry, f, indent=2)
        audit_log("device:" + device_id, "auto_registered")

    # Update last seen
    registry[device_id]["last_seen"] = datetime.now(timezone.utc).isoformat()
    with open(DEVICE_REGISTRY, "w") as f:
        json.dump(registry, f, indent=2)

    return True, "OK"

# ============================================================
#  API Endpoints
# ============================================================

@app.route("/api/auth/login", methods=["POST"])
def login():
    """Authenticate admin/operator/viewer and return JWT."""
    data = request.get_json()
    if not data:
        abort(400, "Missing JSON body")

    username = data.get("username", "")
    password = data.get("password", "")
    users = load_users()

    if username not in users or users[username]["password"] != password:
        audit_log(username, "login_failed", result="denied")
        abort(401, "Invalid credentials")

    role = users[username]["role"]
    token = jwt.encode({
        "user": username,
        "role": role,
        "exp": datetime.now(timezone.utc) + timedelta(hours=JWT_EXPIRY_HOURS)
    }, JWT_SECRET, algorithm="HS256")

    audit_log(username, "login_success")
    return jsonify({"token": token, "role": role, "expires_in": JWT_EXPIRY_HOURS * 3600})


@app.route("/api/manifest", methods=["GET"])
def get_manifest():
    """Serve firmware manifest (requires device auth)."""
    auth_ok, msg = check_device_auth()
    if not auth_ok:
        abort(401, msg)

    if not MANIFEST_FILE.exists():
        abort(404, "No manifest available")

    with open(MANIFEST_FILE) as f:
        manifest = json.load(f)

    return jsonify(manifest)


@app.route("/api/firmware/<version>/full", methods=["GET"])
def get_firmware(version):
    """Serve full firmware binary (requires device auth)."""
    # Note: Device auth removed here because ESP8266 ESPhttpUpdate
    # does not easily support sending custom headers during download.
    # The manifest endpoint is still authenticated.

    fw_path = FIRMWARE_DIR / f"v{version}" / "firmware_signed.bin"
    if not fw_path.exists():
        abort(404, "Firmware not found")

    device_id = request.headers.get("X-Device-Id", "unknown")
    audit_log(f"device:{device_id}", "firmware_download",
              target=f"v{version}", details="full")
    return send_file(fw_path, mimetype="application/octet-stream")


@app.route("/api/firmware/<version>/delta", methods=["GET"])
def get_delta(version):
    """Serve delta patch (requires device auth)."""
    auth_ok, msg = check_device_auth()
    if not auth_ok:
        abort(401, msg)

    base_version = request.args.get("base", "")
    patch_path = FIRMWARE_DIR / f"v{version}" / f"patch_v{base_version}_to_v{version}.bin"
    if not patch_path.exists():
        abort(404, "Delta patch not available")

    device_id = request.headers.get("X-Device-Id", "unknown")
    audit_log(f"device:{device_id}", "firmware_download",
              target=f"v{version}", details=f"delta from v{base_version}")
    return send_file(patch_path, mimetype="application/octet-stream")


@app.route("/api/telemetry", methods=["POST"])
def receive_telemetry():
    """Ingest device telemetry events."""
    data = request.get_json()
    if not data:
        abort(400, "Missing JSON body")

    # Store telemetry events
    telemetry_file = BASE_DIR / "telemetry_events.jsonl"
    data["received_at"] = datetime.now(timezone.utc).isoformat()
    data["source_ip"] = request.remote_addr

    with open(telemetry_file, "a") as f:
        f.write(json.dumps(data) + "\n")

    return jsonify({"status": "ok"})


@app.route("/api/firmware/upload", methods=["POST"])
@check_permission("firmware:upload")
def upload_firmware():
    """Upload signed firmware binary (admin only)."""
    if "firmware" not in request.files:
        abort(400, "No firmware file")

    version = request.form.get("version", "")
    if not version:
        abort(400, "Missing version")

    fw_file = request.files["firmware"]
    fw_dir = FIRMWARE_DIR / f"v{version}"
    fw_dir.mkdir(parents=True, exist_ok=True)
    fw_path = fw_dir / "firmware_signed.bin"
    fw_file.save(str(fw_path))

    # Compute hash
    with open(fw_path, "rb") as f:
        fw_data = f.read()
    # ESP8266 signed format: firmware + signature(256) + sigLen(4 bytes LE)
    sha256 = hashlib.sha256(fw_data[:-(256 + 4)]).hexdigest()  # Hash of firmware only

    # Update manifest
    manifest = {
        "version": int(version),
        "sha256": sha256,
        "size": len(fw_data),
        "firmware_url": f"{request.host_url.rstrip('/')}/api/firmware/{version}/full",
        "timestamp": datetime.now(timezone.utc).isoformat()
    }
    with open(MANIFEST_FILE, "w") as f:
        json.dump(manifest, f, indent=2)

    audit_log(request.user, "firmware_upload", target=f"v{version}",
              details=f"size={len(fw_data)}, sha256={sha256[:16]}...")

    return jsonify({"status": "uploaded", "version": version, "sha256": sha256})


@app.route("/api/devices", methods=["GET"])
@check_permission("devices:read")
def list_devices():
    """List registered devices."""
    if not DEVICE_REGISTRY.exists():
        return jsonify({"devices": {}})
    with open(DEVICE_REGISTRY) as f:
        return jsonify({"devices": json.load(f)})


@app.route("/api/audit", methods=["GET"])
@check_permission("audit:read")
def get_audit_log():
    """Get audit log entries."""
    entries = []
    if AUDIT_LOG_DIR.exists():
        for log_file in sorted(AUDIT_LOG_DIR.glob("*.jsonl"), reverse=True)[:7]:
            with open(log_file) as f:
                for line in f:
                    if line.strip():
                        entries.append(json.loads(line))
    entries.sort(key=lambda x: x.get("timestamp", ""), reverse=True)
    return jsonify({"entries": entries[:200]})


@app.route("/api/telemetry/events", methods=["GET"])
@check_permission("devices:read")
def get_telemetry_events():
    """Get recent telemetry events for dashboard."""
    telemetry_file = BASE_DIR / "telemetry_events.jsonl"
    events = []
    if telemetry_file.exists():
        with open(telemetry_file) as f:
            for line in f:
                if line.strip():
                    events.append(json.loads(line))
    events.sort(key=lambda x: x.get("received_at", ""), reverse=True)
    return jsonify({"events": events[:500]})


# ============================================================
#  Main
# ============================================================
if __name__ == "__main__":
    FIRMWARE_DIR.mkdir(exist_ok=True)
    AUDIT_LOG_DIR.mkdir(exist_ok=True)

    # Initialize default files if they don't exist
    load_users()

    if not RBAC_CONFIG.exists():
        with open(RBAC_CONFIG, "w") as f:
            json.dump(load_rbac(), f, indent=2)

    print("=== Secure OTA Update Server ===")
    print(f"Firmware dir: {FIRMWARE_DIR}")
    print(f"Device registry: {DEVICE_REGISTRY}")
    print(f"Audit logs: {AUDIT_LOG_DIR}")

    # For production, use gunicorn with proper TLS:
    #   gunicorn -w 4 --certfile=cert.pem --keyfile=key.pem update_server:app
    ssl_context = None
    cert_file = BASE_DIR / "cert.pem"
    key_file = BASE_DIR / "key.pem"
    if cert_file.exists() and key_file.exists():
        ssl_context = (str(cert_file), str(key_file))
        print("TLS: Enabled (using cert.pem + key.pem)")
    else:
        print("TLS: Disabled (no cert.pem/key.pem found)")
        print("  Generate self-signed: openssl req -x509 -newkey rsa:2048 -keyout key.pem -out cert.pem -days 365 -nodes")

    app.run(host="0.0.0.0", port=443 if ssl_context else 8080,
            ssl_context=ssl_context, debug=False)
