/*
 * root_ca.h — Root CA Certificate for TLS 1.2 Certificate Pinning
 * 
 * INSTRUCTIONS:
 * 1. Replace the PEM certificate below with your update server's Root CA.
 * 2. If using Let's Encrypt, use the ISRG Root X1 certificate.
 * 3. To extract your server's CA:
 *    openssl s_client -connect updates.example.com:443 -showcerts
 *    Copy the last certificate in the chain (Root CA).
 * 
 * Stored in PROGMEM to save heap RAM (~1.2KB savings).
 */

#ifndef ROOT_CA_H
#define ROOT_CA_H

#include <pgmspace.h>

// Example: ISRG Root X1 (Let's Encrypt) — Replace with your CA
static const char ROOT_CA_CERT[] PROGMEM = R"EOF(
-----BEGIN CERTIFICATE-----
MIIFazCCA1OgAwIBAgIRAIIQz7DSQONZRGPgu2OCiwAwDQYJKoZIhvcNAQELBQAw
TzELMAkGA1UEBhMCVVMxKTAnBgNVBAoTIEludGVybmV0IFNlY3VyaXR5IFJlc2Vh
cmNoIEdyb3VwMRUwEwYDVQQDEwxJU1JHIFJvb3QgWDEwHhcNMTUwNjA0MTEwNDM4
WhcNMzUwNjA0MTEwNDM4WjBPMQswCQYDVQQGEwJVUzEpMCcGA1UEChMgSW50ZXJu
ZXQgU2VjdXJpdHkgUmVzZWFyY2ggR3JvdXAxFTATBgNVBAMTDElTUkcgUm9vdCBY
MTCCAiIwDQYJKoZIhvcNAQEBBQADggIPADCCAgoCggIBAK3oJHP0FDfzm54rVygc
h77ct984kIxuPOZXoHj3dcKi/vVqbvYATyjb3miGbESTtrFj/RQSa78f0uoxmyF+
0TM8ukj13Xnfs7j/EvEhmkvBioZxaUpmZmyPfjxwv60pIgbz5MDmgK7iS4+3mX6
UA5/TR5d8mUgjU+g4rk8Kb4Mu0UlXjIB0ttov0DiNewNwIRt18jA8+o+u3dpjq+s
WT8KOEUt+zwvo/7V3LvSye0rgTBIlDHCNAymg4VMk7BPZ7hm/ELNKjD+Jo2FR3qy
HB5T0Y3HsLuJvW5iB4YlcNHlsdu87kGJ55tukmi8mxdAQ4Q7e2RCOFvu396j3x+U
CvdR+v8OhEIGDPnEJk5hjhTD0oOhZGhqEGoVmIhLSA0iBfNNPEPtF8mvfNoHJ2T
REPLACE_THIS_WITH_YOUR_ACTUAL_ROOT_CA_CERTIFICATE
-----END CERTIFICATE-----
)EOF";

#endif // ROOT_CA_H
