/*
 * device_auth.h — Device Authentication for Update Server
 * 
 * Manages per-device API tokens stored in LittleFS. Tokens are
 * sent as HTTP headers when communicating with the update server
 * to authenticate the device before firmware delivery.
 */

#ifndef DEVICE_AUTH_H
#define DEVICE_AUTH_H

#include <Arduino.h>
#include <ESP8266HTTPClient.h>

/**
 * Initialize the device authentication system.
 * Loads the device token from LittleFS.
 * 
 * @return true if a valid token was found
 */
bool initDeviceAuth();

/**
 * Check if the device has a registered authentication token.
 */
bool isDeviceRegistered();

/**
 * Add authentication headers to an HTTP request.
 * Injects X-Device-Token and X-Device-Id headers.
 * 
 * @param http  Reference to the HTTPClient to add headers to
 */
void addAuthHeaders(HTTPClient& http);

/**
 * Get the stored device token.
 */
String getDeviceToken();

/**
 * Provision a new device token (typically during factory flash).
 * 
 * @param token  The token string to store
 * @return true if stored successfully
 */
bool provisionDeviceToken(const String& token);

/**
 * Revoke the current device token (e.g., during factory reset).
 * Deletes the token file from LittleFS.
 */
void revokeDeviceToken();

#endif // DEVICE_AUTH_H
