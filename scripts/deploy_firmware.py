#!/usr/bin/env python3
"""
deploy_firmware.py — Upload signed firmware to update server.
Usage:
  python deploy_firmware.py --server https://localhost:8080 \
    --firmware dist/firmware_signed.bin --version 14 \
    --username admin --password admin123
"""
import argparse
import requests
import json
import sys
import urllib3

urllib3.disable_warnings(urllib3.exceptions.InsecureRequestWarning)


def main():
    parser = argparse.ArgumentParser(description="Deploy firmware to update server")
    parser.add_argument("--server", required=True, help="Server base URL")
    parser.add_argument("--firmware", required=True, help="Signed firmware binary")
    parser.add_argument("--version", required=True, help="Firmware version")
    parser.add_argument("--username", required=True, help="Admin username")
    parser.add_argument("--password", required=True, help="Admin password")
    parser.add_argument("--insecure", action="store_true", help="Skip TLS verification")
    args = parser.parse_args()

    verify = not args.insecure
    base = args.server.rstrip("/")

    # Step 1: Login
    print(f"[deploy] Logging in as {args.username}...")
    r = requests.post(f"{base}/api/auth/login",
                      json={"username": args.username, "password": args.password},
                      verify=verify)
    if r.status_code != 200:
        print(f"[deploy] Login failed: {r.status_code} {r.text}")
        sys.exit(1)

    token = r.json()["token"]
    headers = {"Authorization": f"Bearer {token}"}

    # Step 2: Upload firmware
    print(f"[deploy] Uploading firmware v{args.version}...")
    with open(args.firmware, "rb") as f:
        r = requests.post(f"{base}/api/firmware/upload",
                          data={"version": args.version},
                          files={"firmware": f},
                          headers=headers,
                          verify=verify)

    if r.status_code == 200:
        result = r.json()
        print(f"[deploy] ✓ Uploaded successfully!")
        print(f"[deploy] Version: {result.get('version')}")
        print(f"[deploy] SHA-256: {result.get('sha256')}")
    else:
        print(f"[deploy] ✗ Upload failed: {r.status_code} {r.text}")
        sys.exit(1)


if __name__ == "__main__":
    main()
