# Key Management Guide

## Overview

This guide covers cryptographic key management for the Secure Firmware Update system, including generation, storage, rotation, and emergency revocation procedures.

---

## Key Inventory

| Key | Algorithm | Purpose | Storage | Rotation |
|---|---|---|---|---|
| **Firmware Signing Key** | RSA-2048 | Sign firmware binaries in CI/CD | HSM / Vault / Offline | Annual or on compromise |
| **Signing Public Key** | RSA-2048 | Embedded in firmware (PROGMEM) | Device flash | With firmware update |
| **TLS Server Certificate** | RSA-2048/ECC | HTTPS for update server | Server filesystem / ACME | 90 days (Let's Encrypt) |
| **Root CA Certificate** | RSA-2048+ | Pinned in firmware for TLS | Device flash (PROGMEM) | With firmware update |
| **Device Auth Tokens** | Random 32-byte | Per-device authentication | LittleFS on device | On factory reset |
| **JWT Secret** | HMAC-SHA256 | Server admin authentication | Environment variable | Quarterly |

---

## Key Generation Procedures

### 1. Firmware Signing Key Pair (RSA-2048)

```bash
# Option A: Direct OpenSSL generation
openssl genrsa -out private.key 2048
openssl rsa -in private.key -outform PEM -pubout -out public.key

# Option B: Using the project signing script
python scripts/sign_firmware.py keygen --output-dir firmware/keys/
```

### 2. TLS Server Certificate (Self-Signed for Dev)

```bash
openssl req -x509 -newkey rsa:2048 \
  -keyout server/key.pem -out server/cert.pem \
  -days 365 -nodes \
  -subj "/CN=updates.example.com"
```

### 3. Device Auth Token Provisioning

Tokens are auto-generated during first boot in development mode. For production:
```bash
# Generate a secure random token
python -c "import secrets; print(secrets.token_hex(32))"
```

---

## HashiCorp Vault Integration (Production)

### Setup

```bash
# Install Vault
# https://www.vaultproject.io/downloads

# Start Vault server
vault server -dev

# Enable transit secrets engine for signing
vault secrets enable transit

# Create a signing key
vault write transit/keys/firmware-signing type=rsa-2048

# Sign firmware hash
HASH=$(sha256sum firmware.bin | cut -d' ' -f1)
vault write transit/sign/firmware-signing \
  input=$(echo -n $HASH | base64) \
  hash_algorithm=sha2-256 \
  signature_algorithm=pkcs1v15
```

### CI/CD Integration (GitHub Actions Example)

```yaml
jobs:
  sign-firmware:
    runs-on: ubuntu-latest
    steps:
      - uses: hashicorp/vault-action@v2
        with:
          url: ${{ secrets.VAULT_ADDR }}
          token: ${{ secrets.VAULT_TOKEN }}
          secrets: |
            transit/keys/firmware-signing > SIGNING_KEY
      - name: Sign firmware
        run: python scripts/sign_firmware.py sign --binary firmware.bin --private-key $SIGNING_KEY --version ${{ github.run_number }}
```

---

## Key Rotation Procedure

1. **Generate new key pair** using the procedures above
2. **Update firmware** with new public key in `PROGMEM`
3. **Deploy transitional firmware** that accepts signatures from BOTH old and new keys
4. **Roll out** transitional firmware to all devices
5. **Deploy final firmware** that only accepts new key signatures
6. **Revoke old key** from Vault / destroy offline backup

---

## Emergency Key Revocation

If the signing private key is compromised:

1. **Immediately** rotate the key in Vault/HSM
2. **Push emergency firmware update** signed with the NEW key via physical serial flash (not OTA)
3. **Disable OTA** temporarily on the update server
4. **Audit** all firmware versions signed with the compromised key
5. **Notify** all device operators
6. **Post-mortem** and update security procedures

---

## Security Checklist

- [ ] Private signing key stored in HSM or Vault (never on developer machine)
- [ ] Private key NEVER committed to version control (.gitignore enforced)
- [ ] Key access restricted to CI/CD service accounts only
- [ ] Key usage audited (Vault audit log enabled)
- [ ] Key rotation calendar established and followed
- [ ] Emergency revocation procedure tested annually
- [ ] Backup of signing key stored in secure offline location
- [ ] JWT secret set via environment variable (not hardcoded)
