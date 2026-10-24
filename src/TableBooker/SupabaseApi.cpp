
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>

#include "SupabaseApi.h"
#include "secrets.h"

bool sendTableStatus(const char* status) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[API] No Wi-Fi connection");
    return false;
  }

  WiFiClientSecure client;

  // Temporary for the first connectivity test only.
  // This disables server certificate verification.
  client.setInsecure();

  HTTPClient http;
  http.setConnectTimeout(5000);
  http.setTimeout(5000);

  Serial.println("[API] Sending table status...");

  if (!http.begin(client, API_URL)) {
    Serial.println("[API] Failed to initialize HTTPS");
    return false;
  }

  http.addHeader("Content-Type", "application/json");
  http.addHeader("x-device-token", DEVICE_API_TOKEN);

  String payload = "{\"status\":\"";
  payload += status;
  payload += "\"}";

  Serial.print("[API] Device token length: ");
  Serial.println(strlen(DEVICE_API_TOKEN));

  Serial.print("[API] JSON payload: ");
  Serial.println(payload);
  int httpCode = http.POST(payload);

  if (httpCode > 0) {
    Serial.print("[API] HTTP status: ");
    Serial.println(httpCode);

    String response = http.getString();
    Serial.print("[API] Response: ");
    Serial.println(response);
  } else {
    Serial.print("[API] Request failed: ");
    Serial.println(http.errorToString(httpCode));
  }

  http.end();

  return httpCode >= 200 && httpCode < 300;
}
