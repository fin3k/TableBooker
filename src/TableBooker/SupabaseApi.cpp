
#include <Arduino.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <HTTPClient.h>
#include "SupabaseApi.h"
#include "secrets.h"
#include "RootCa.h"

bool sendTableStatus(const char* status, unsigned int remainingSeconds) {
  if (WiFi.status() != WL_CONNECTED) {
    Serial.println("[API] No Wi-Fi connection");
    return false;
  }

  if (strcmp(status, "free") != 0 && strcmp(status, "occupied") != 0 && strcmp(status, "lunch_break") != 0) {
    Serial.println("[API] Invalid table status");
    return false;
  }

  if (strcmp(status, "occupied") == 0 &&
      (remainingSeconds < 1 || remainingSeconds > OCCUPIED_TIME_MINUTES * 60)) {
    Serial.println("[API] Invalid remaining time");
    return false;
  }

  WiFiClientSecure client;

  // Set the root CA certificate for the HTTPS connection
  client.setCACert(GTS_ROOT_R4);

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
  payload += "\"";

  if (strcmp(status, "occupied") == 0) {
    payload += ",\"remaining_seconds\":";
    payload += String(remainingSeconds);
  }

  payload += "}";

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
