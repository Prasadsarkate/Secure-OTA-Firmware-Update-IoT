#!/usr/bin/env python3
"""
sign_firmware.py — Firmware Signing & Delta Generation Utility
=============================================================
CI/CD pipeline tool for:
  - RSA-2048 key pair generation
  - SHA-256 hashing of firmware binaries
  - RSA PKCS#1 v1.5 signing
  - Signature appending (creating signed binaries)
  - Manifest generation for OTA update server
  - Delta patch generation (using detools)
  - Signed binary verification

Usage:
  python sign_firmware.py keygen --output-dir keys/
  python sign_firmware.py sign --binary fw.bin --private-key keys/private.key --version 5 --output fw_signed.bin
  python sign_firmware.py verify --binary fw_signed.bin --public-key keys/public.key
  python sign_firmware.py delta --old fw_v4.bin --new fw_v5.bin --output patch_v4_to_v5.bin
"""

import argparse
import hashlib
import json
import os
import struct
import sys
import base64
from datetime import datetime, timezone

from cryptography.hazmat.primitives import hashes, serialization
from cryptography.hazmat.primitives.asymmetric import rsa, padding
from cryptography.hazmat.backends import default_backend
from cryptography.exceptions import InvalidSignature

RSA_KEY_SIZE = 2048
SIGNATURE_SIZE = RSA_KEY_SIZE // 8  # 256 bytes


def cmd_keygen(args):
    """Generate RSA-2048 key pair."""
    os.makedirs(args.output_dir, exist_ok=True)
    priv_path = os.path.join(args.output_dir, "private.key")
    pub_path = os.path.join(args.output_dir, "public.key")

    # Generate private key
    private_key = rsa.generate_private_key(
        public_exponent=65537,
        key_size=RSA_KEY_SIZE,
        backend=default_backend()
    )

    # Save private key (PEM, unencrypted)
    with open(priv_path, "wb") as f:
        f.write(private_key.private_bytes(
            encoding=serialization.Encoding.PEM,
            format=serialization.PrivateFormat.TraditionalOpenSSL,
            encryption_algorithm=serialization.NoEncryption()
        ))

    # Save public key (PEM)
    public_key = private_key.public_key()
    with open(pub_path, "wb") as f:
        f.write(public_key.public_bytes(
            encoding=serialization.Encoding.PEM,
            format=serialization.PublicFormat.SubjectPublicKeyInfo
        ))

    print(f"[keygen] Private key: {priv_path}")
    print(f"[keygen] Public key:  {pub_path}")

    # Generate Arduino header with public key
    header_path = os.path.join(args.output_dir, "public_key.h")
    with open(pub_path, "r") as f:
        pub_pem = f.read()
    with open(header_path, "w") as f:
        f.write('// Auto-generated — do not edit manually\n')
        f.write('#ifndef PUBLIC_KEY_H\n#define PUBLIC_KEY_H\n\n')
        f.write('#include <pgmspace.h>\n\n')
        f.write('static const char SIGNING_PUBLIC_KEY[] PROGMEM = R"KEY(\n')
        f.write(pub_pem)
        f.write(')KEY";\n\n#endif // PUBLIC_KEY_H\n')
    print(f"[keygen] Arduino header: {header_path}")

    # Create .gitignore for private key
    gitignore_path = os.path.join(args.output_dir, ".gitignore")
    with open(gitignore_path, "w") as f:
        f.write("private.key\n*.pem\n")
    print(f"[keygen] .gitignore created (excludes private.key)")

    return {"private_key": priv_path, "public_key": pub_path, "header": header_path}


def cmd_sign(args):
    """Sign a firmware binary and generate manifest."""
    # Read firmware binary
    with open(args.binary, "rb") as f:
        firmware_data = f.read()

    # Compute SHA-256 hash
    sha256_hash = hashlib.sha256(firmware_data).hexdigest()
    print(f"[sign] Binary size: {len(firmware_data)} bytes")
    print(f"[sign] SHA-256: {sha256_hash}")

    # Load private key
    with open(args.private_key, "rb") as f:
        private_key = serialization.load_pem_private_key(
            f.read(), password=None, backend=default_backend()
        )

    # Sign the SHA-256 hash with RSA PKCS#1 v1.5
    signature = private_key.sign(
        firmware_data,
        padding.PKCS1v15(),
        hashes.SHA256()
    )

    assert len(signature) == SIGNATURE_SIZE, f"Unexpected signature size: {len(signature)}"
    print(f"[sign] Signature size: {len(signature)} bytes")

    # Create signed binary: firmware + signature + sigLen (uint32 LE)
    # ESP8266 Updater.cpp expects the last 4 bytes to be the signature length
    sig_len_bytes = struct.pack('<I', SIGNATURE_SIZE)  # 256 as uint32 little-endian
    output_path = args.output or args.binary.replace(".bin", "_signed.bin")
    total_size = len(firmware_data) + len(signature) + len(sig_len_bytes)
    with open(output_path, "wb") as f:
        f.write(firmware_data)
        f.write(signature)
        f.write(sig_len_bytes)

    print(f"[sign] Signed binary: {output_path} ({total_size} bytes)")
    print(f"[sign] Format: firmware({len(firmware_data)}) + sig({len(signature)}) + sigLen(4)")

    # Generate manifest
    manifest = {
        "version": args.version,
        "sha256": sha256_hash,
        "signature": base64.b64encode(signature).decode(),
        "size": total_size,
        "firmware_url": args.firmware_url or f"https://updates.example.com/firmware/v{args.version}/firmware_signed.bin",
        "timestamp": datetime.now(timezone.utc).isoformat(),
        "unsigned_size": len(firmware_data)
    }

    if args.manifest:
        with open(args.manifest, "w") as f:
            json.dump(manifest, f, indent=2)
        print(f"[sign] Manifest: {args.manifest}")

    # JSON output for CI/CD
    if args.json_output:
        print(json.dumps(manifest, indent=2))

    return manifest


def cmd_verify(args):
    """Verify a signed firmware binary (format: firmware + sig + sigLen)."""
    with open(args.binary, "rb") as f:
        data = f.read()

    # ESP8266 format: firmware + signature(256) + sigLen(4 bytes LE)
    SIG_LEN_SIZE = 4
    if len(data) < SIGNATURE_SIZE + SIG_LEN_SIZE:
        print("[verify] ERROR: File too small to contain signature")
        sys.exit(1)

    # Read the trailing 4-byte signature length
    sig_len_field = struct.unpack('<I', data[-SIG_LEN_SIZE:])[0]
    print(f"[verify] Signature length field: {sig_len_field}")

    if sig_len_field != SIGNATURE_SIZE:
        print(f"[verify] WARNING: sigLen field ({sig_len_field}) != expected ({SIGNATURE_SIZE})")
        print(f"[verify] This file may not be in ESP8266 format")
        # Try old format (without sigLen trailer)
        firmware_data = data[:-SIGNATURE_SIZE]
        signature = data[-SIGNATURE_SIZE:]
    else:
        firmware_data = data[:-(SIGNATURE_SIZE + SIG_LEN_SIZE)]
        signature = data[-(SIGNATURE_SIZE + SIG_LEN_SIZE):-SIG_LEN_SIZE]

    print(f"[verify] Total size: {len(data)} bytes")
    print(f"[verify] Firmware: {len(firmware_data)} bytes")
    print(f"[verify] Signature: {len(signature)} bytes")
    print(f"[verify] SHA-256: {hashlib.sha256(firmware_data).hexdigest()}")

    # Load public key
    with open(args.public_key, "rb") as f:
        public_key = serialization.load_pem_public_key(
            f.read(), backend=default_backend()
        )

    try:
        public_key.verify(
            signature,
            firmware_data,
            padding.PKCS1v15(),
            hashes.SHA256()
        )
        print("[verify] SUCCESS: Signature is VALID")
        return True
    except InvalidSignature:
        print("[verify] ERROR: Signature is INVALID")
        sys.exit(1)


def cmd_delta(args):
    """Generate a delta patch between two firmware versions."""
    try:
        import detools  # type: ignore
    except ImportError:
        print("[delta] ERROR: 'detools' not installed. Run: pip install detools")
        sys.exit(1)

    with open(args.old, "rb") as f:
        old_data = f.read()
    with open(args.new, "rb") as f:
        new_data = f.read()

    print(f"[delta] Old firmware: {len(old_data)} bytes")
    print(f"[delta] New firmware: {len(new_data)} bytes")

    output_path = args.output or "patch.bin"
    with open(args.old, "rb") as fold, \
         open(args.new, "rb") as fnew, \
         open(output_path, "wb") as fout:
        detools.create_patch(fold, fnew, fout, compression="heatshrink")

    patch_size = os.path.getsize(output_path)
    savings = (1 - patch_size / len(new_data)) * 100
    print(f"[delta] Patch size: {patch_size} bytes ({savings:.1f}% savings)")
    print(f"[delta] Output: {output_path}")

    return {"patch_size": patch_size, "savings_pct": round(savings, 1)}


def main():
    parser = argparse.ArgumentParser(
        description="Firmware Signing & Delta Utility for ESP8266 Secure OTA"
    )
    subparsers = parser.add_subparsers(dest="command", help="Command")

    # keygen
    p_keygen = subparsers.add_parser("keygen", help="Generate RSA-2048 key pair")
    p_keygen.add_argument("--output-dir", required=True, help="Output directory for keys")

    # sign
    p_sign = subparsers.add_parser("sign", help="Sign firmware binary")
    p_sign.add_argument("--binary", required=True, help="Input firmware .bin file")
    p_sign.add_argument("--private-key", required=True, help="RSA private key (PEM)")
    p_sign.add_argument("--version", type=int, required=True, help="Firmware version (integer)")
    p_sign.add_argument("--output", help="Output signed binary path")
    p_sign.add_argument("--manifest", help="Output manifest JSON path")
    p_sign.add_argument("--firmware-url", help="URL where firmware will be hosted")
    p_sign.add_argument("--json-output", action="store_true", help="Print manifest as JSON")

    # verify
    p_verify = subparsers.add_parser("verify", help="Verify signed binary")
    p_verify.add_argument("--binary", required=True, help="Signed firmware .bin file")
    p_verify.add_argument("--public-key", required=True, help="RSA public key (PEM)")

    # delta
    p_delta = subparsers.add_parser("delta", help="Generate delta patch")
    p_delta.add_argument("--old", required=True, help="Old firmware binary")
    p_delta.add_argument("--new", required=True, help="New firmware binary")
    p_delta.add_argument("--output", help="Output patch file")

    args = parser.parse_args()

    if args.command == "keygen":
        cmd_keygen(args)
    elif args.command == "sign":
        cmd_sign(args)
    elif args.command == "verify":
        cmd_verify(args)
    elif args.command == "delta":
        cmd_delta(args)
    else:
        parser.print_help()
        sys.exit(1)


if __name__ == "__main__":
    main()
