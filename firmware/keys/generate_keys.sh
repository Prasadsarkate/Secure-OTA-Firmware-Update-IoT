#!/bin/bash
# generate_keys.sh — Helper to generate RSA-2048 key pair via OpenSSL
# Run this once during initial project setup.

set -e

KEYS_DIR="$(cd "$(dirname "$0")" && pwd)"

echo "=== Generating RSA-2048 Key Pair ==="

# Generate private key
openssl genrsa -out "$KEYS_DIR/private.key" 2048
echo "[+] Private key: $KEYS_DIR/private.key"

# Extract public key
openssl rsa -in "$KEYS_DIR/private.key" -outform PEM -pubout -out "$KEYS_DIR/public.key"
echo "[+] Public key:  $KEYS_DIR/public.key"

# Display key info
echo ""
echo "=== Key Info ==="
openssl rsa -in "$KEYS_DIR/private.key" -text -noout | head -2

echo ""
echo "IMPORTANT: Keep private.key SECRET. Never commit it to git."
echo "The .gitignore in this directory excludes private.key."
