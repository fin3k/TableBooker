
#include <Arduino.h>
#include <WiFi.h>
#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>
#include "secrets.h"
#include "SupabaseApi.h"
#include <time.h>

#define BUZZER_ON 1
#define WIFI_TIMEOUT_MS 10000UL
#define HEARTBEAT_INTERVAL_MS 60000UL
#define SERVER_SYNC_RETRY_MS 10000UL

//==========Structures==========
struct Button {
  int pin;
  bool lastReading;
  bool stableState;
  unsigned long lastChangeTime;
};

enum SystemState {
  WAITING_FOR_CONNECTION,
  FREE,
  OCCUPIED,
  LUNCH_BREAK
};

struct SyncRequest {
  SystemState state;
  unsigned int remainingSeconds;
  uint32_t generation;
};

struct SyncResult {
  uint32_t generation;
  bool success;
};


//==========Global variables==========
// Pin configuration
const int redLedPins[] = {35, 37, 3, 5};
const int greenLedPin = 7;
const int freeButtonPin = 18;
const int occupiedButtonPin = 16;
const int buzzerPin = 38;
const int redLedCount = 4;
const int whiteLedPin = 33;
const int whiteLedPWMFreq = 5000;
const int whiteLedPWMResolution = 8;
const int whiteLedPWMBrightness = 5; 

// Occupancy timer configuration
const unsigned long occupiedDurationMs = OCCUPIED_TIME_MINUTES * 60UL * 1000UL;
const unsigned long ledIntervalMs = occupiedDurationMs / 4UL;
const unsigned long finalBlinkDurationMs = occupiedDurationMs / 20UL;
const unsigned long blinkIntervalMs = 500UL;

unsigned long occupiedStartTime = 0;

// State machine
SystemState currentState = WAITING_FOR_CONNECTION;

// Button handling
const unsigned long debounceDelay = 50UL;
Button freeButton = {freeButtonPin, HIGH, HIGH, 0};
Button occupiedButton = {occupiedButtonPin, HIGH, HIGH, 0};

// Button events
bool freePressed = false;
bool occupiedPressed = false;

// Buzzer timing
const unsigned long shortBeepDuration = 150UL;
const unsigned long longBeepDuration = 500UL;
const unsigned long beepPause = 50UL;
int beepsRemaining = 0;
bool buzzerOn = false;
unsigned long buzzerTimer = 0;
unsigned long currentBeepDuration = shortBeepDuration;

//Server sync timing
bool serverSyncPending = false;
unsigned long lastServerSyncAttempt = 0;
unsigned long lastHeartbeatTime = 0;
bool serverSyncAttempted = false;
bool serverSyncSuccessful = false;
uint32_t serverSyncGeneration = 0;
QueueHandle_t syncRequestQueue = nullptr;
QueueHandle_t syncResultQueue = nullptr;

//==========local functions==========
// Convert state to a readable string
const char* stateName(SystemState state) {
  switch (state) {
    case WAITING_FOR_CONNECTION:
      return "WAITING_FOR_CONNECTION";
    case FREE:
      return "FREE";
    case OCCUPIED:
      return "OCCUPIED";
    case LUNCH_BREAK:
      return "LUNCH_BREAK";
    default:
      return "UNKNOWN";
  }
}


// Change state and print the transition
void setState(SystemState newState) {
  if (currentState == newState) {
    return;
  }

  SystemState previousState = currentState;
  currentState = newState;

  Serial.print("[STATE] ");
  Serial.print(stateName(previousState));
  Serial.print(" -> ");
  Serial.println(stateName(currentState));

  // Schedule server synchronization
  serverSyncPending = true;
  serverSyncAttempted = false;
  serverSyncGeneration++;

  if (currentState == OCCUPIED) {
    occupiedStartTime = millis();

    Serial.print("[TIMER] Occupied timer started: ");
    Serial.print(OCCUPIED_TIME_MINUTES);
    Serial.println(" minutes");
  }
}

void setupWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(false);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  Serial.print("[WiFi] Connecting to: ");
  Serial.println(WIFI_SSID);
}

bool updateWiFi() {
  unsigned long now = millis();
  bool connected = (WiFi.status() == WL_CONNECTED);
  static unsigned long lastWifiRetryTime = millis();
  static bool wasWifiConnected = false;
  static unsigned int consecutiveWifiRetries = 0;

  if (connected && !wasWifiConnected) {
    Serial.println("[WiFi] Connected!");
    Serial.print("[WiFi] IP address: ");
    Serial.println(WiFi.localIP());
  }
  if (connected) {
    consecutiveWifiRetries = 0;
  }
  if (!connected && wasWifiConnected) {
    Serial.println("[WiFi] Connection lost");
  }
  if (!connected && (now - lastWifiRetryTime >= WIFI_TIMEOUT_MS)) {
    Serial.println("[WiFi] Retrying connection...");
    consecutiveWifiRetries++;
    if (consecutiveWifiRetries >= 3) {
      Serial.println("[WiFi] Reinitializing connection with saved credentials");
      WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
      consecutiveWifiRetries = 0;
    } else {
      WiFi.reconnect();
    }
    lastWifiRetryTime = now;
  }

  wasWifiConnected = connected;
  return connected;
}

// Read a button and report a press event
bool handleButton(Button &button) {
  bool reading = digitalRead(button.pin);
  unsigned long now = millis();

  if (reading != button.lastReading) {
    button.lastChangeTime = now;
    button.lastReading = reading;
  }
  if (now - button.lastChangeTime >= debounceDelay) {
    if (reading != button.stableState) {
      button.stableState = reading;
      if (button.stableState == LOW) {
        return true;
      }
    }
  }
  return false;
}

//checking the time synronization
bool isTimeSynchronized() {
  // set time to Poland
  static bool configTimeStarted = false;
  if (!configTimeStarted){
    configTzTime("CET-1CEST,M3.5.0/2,M10.5.0/3",
      "pool.ntp.org","time.google.com");
    configTimeStarted = true;
  }
  time_t now;
  time(&now);
  // Unix timestamp must be later than 2024-01-01.
  if (now <= 1704067200) {
    return false;
  }
  else {
    Serial.println("[TIME] Time synchronized successfully");
    return true;
  }
}

bool isTimeForLunchBreak() {
  struct tm timeInfo;
  time_t now;
  time(&now);
  if (now < 1704067200) {
    return false; // Time is not synchronized
  }
  localtime_r(&now, &timeInfo);
  // Check if the current time is between 12:00 and 13:00 (lunch break time)
  if (timeInfo.tm_hour == 12) {
    return true;
  }
  return false;
}

//calulate the elapsed time since the table was marked as occupied
unsigned long getOccupiedElapsed() {
  if (currentState != OCCUPIED) {
    return 0;
  }
  return millis() - occupiedStartTime;
}


// Update state machine
void updateStateMachine(bool connection_stable) {
  switch (currentState) {
    case WAITING_FOR_CONNECTION:
      if (connection_stable && isTimeSynchronized()) {
        if (isTimeForLunchBreak()) {
          setState(LUNCH_BREAK);
        } else {
          setState(FREE);
        }
      }
      break;

    case FREE:
      if (isTimeForLunchBreak()) {
        setState(LUNCH_BREAK);
      } else if (occupiedPressed) {
        setState(OCCUPIED);
        startBeeps(1, shortBeepDuration);
      }
      break;

    case OCCUPIED: {
      bool timerExpired = getOccupiedElapsed() >= occupiedDurationMs;
      if (isTimeForLunchBreak()) {
        setState(LUNCH_BREAK);
        startBeeps(1, longBeepDuration);
      } else if (timerExpired) {
        setState(FREE);
        startBeeps(1, longBeepDuration);
      } else if (freePressed) {
        setState(FREE);
        startBeeps(1, shortBeepDuration);
      }
      break;
    }
    case LUNCH_BREAK:
      if (freePressed || occupiedPressed) {
        startBeeps(2, shortBeepDuration);
      }
      if (!isTimeForLunchBreak()) {
        setState(FREE);
      }
      break;
  }
}

bool blinkLED(unsigned long interval) {
  return ((millis() / interval) % 2UL) == 0;
}

// Update LEDs based on the current state and timer
void updateLeds() {
  unsigned long now = millis();

  /*-------------Green LED-------------*/
  digitalWrite(greenLedPin,
               currentState == FREE ? HIGH : LOW);

  //------------White LED-------------*/ 
  if (WiFi.status() == WL_CONNECTED) {
    ledcWrite(whiteLedPin, whiteLedPWMBrightness);
  } else {
    ledcWrite(whiteLedPin, blinkLED(blinkIntervalMs) ? whiteLedPWMBrightness : 0);
  }

  //------------Red LEDs-------------*/
  int litRedLedCount = 0;
  bool blinkLastLed = false;
  
  // In OCCUPIED state, the red LEDs represent the remaining time.
  if (currentState == OCCUPIED) {
    unsigned long elapsed = getOccupiedElapsed();
    if (elapsed < occupiedDurationMs) {
      // Four LEDs represent four quarters of the timer.
      litRedLedCount = redLedCount - (elapsed / ledIntervalMs);
      // Blink the remaining LED during the final 1/20 of the timer.
      if (elapsed >= occupiedDurationMs - finalBlinkDurationMs) {
        blinkLastLed = true;
      }
    } else {
      // Timer expired: turn off all red LEDs.
      litRedLedCount = 0;
    }
  }
  for (int i = 0; i < redLedCount; i++) {
    bool ledOn = currentState == LUNCH_BREAK
        ? (redLedPins[i] == 37 || redLedPins[i] == 3)
        : (i < litRedLedCount);
    // Only the remaining LED blinks during the final interval.
    if (blinkLastLed && i == 0) {
      ledOn = blinkLED(blinkIntervalMs);
    }
    digitalWrite(redLedPins[i], ledOn ? HIGH : LOW);
  }
}

// Start beep sequence
void startBeeps(int count, unsigned long duration) {
#if BUZZER_ON
  beepsRemaining = count;
  currentBeepDuration = duration;
  buzzerOn = false;
  buzzerTimer = millis() - beepPause;
#else
  (void)count;
  (void)duration;
#endif
}

// Update buzzer 
void updateBuzzer() {
#if BUZZER_ON
  if (beepsRemaining <= 0) {
    digitalWrite(buzzerPin, LOW);
    buzzerOn = false;
    return;
  }
  unsigned long now = millis();
  if (!buzzerOn && now - buzzerTimer >= beepPause) {
    digitalWrite(buzzerPin, HIGH);
    buzzerOn = true;
    buzzerTimer = now;
  } else if (buzzerOn && now - buzzerTimer >= currentBeepDuration) {
    digitalWrite(buzzerPin, LOW);
    buzzerOn = false;
    buzzerTimer = now;
    beepsRemaining--;
  }
#else
  digitalWrite(buzzerPin, LOW);
#endif
}

void serverSyncTask(void *parameter) {
  (void)parameter;
  SyncRequest request;

  for (;;) {
    xQueueReceive(syncRequestQueue, &request, portMAX_DELAY);

    bool success = false;
    switch (request.state) {
      case OCCUPIED:
        success = sendTableStatus("occupied", request.remainingSeconds);
        break;
      case FREE:
        success = sendTableStatus("free");
        break;
      case LUNCH_BREAK:
        success = sendTableStatus("lunch_break");
        break;
      default:
        Serial.println("[API] Ignoring invalid synchronization state");
        break;
    }

    SyncResult result = {request.generation, success};
    xQueueSend(syncResultQueue, &result, portMAX_DELAY);
  }
}

// Schedule synchronization and apply results without blocking the main loop.
void updateServerSync() {
  SyncResult result;
  while (xQueueReceive(syncResultQueue, &result, 0) == pdTRUE) {
    if (result.generation != serverSyncGeneration) {
      continue;
    }

    if (result.success) {
      serverSyncPending = false;
      serverSyncSuccessful = true;
      lastHeartbeatTime = millis();
      Serial.println("[API] Synchronization successful");
    }
    else {
      serverSyncPending = true;
      Serial.println("[API] Synchronization failed. Retry scheduled.");
    }
  }

  if (WiFi.status() != WL_CONNECTED) {
    return;
  }

  unsigned long now = millis();
  bool heartbeatDue = !serverSyncSuccessful ||
      now - lastHeartbeatTime >= HEARTBEAT_INTERVAL_MS;

  if (!serverSyncPending && !heartbeatDue) {
    return;
  }
  // Wait before retrying a failed request
  if (serverSyncAttempted && now - lastServerSyncAttempt < SERVER_SYNC_RETRY_MS) {
    return;
  }

  SyncRequest request = {currentState, 0, serverSyncGeneration};
  if (request.state == OCCUPIED) {
    unsigned long elapsed = getOccupiedElapsed();
    // Do not send an occupied status after timer expiration
    if (elapsed >= occupiedDurationMs) {
      return;
    }
    unsigned long remainingMs = occupiedDurationMs - elapsed;
    //rounding up remianing seconds to the nearest second:
    request.remainingSeconds = (remainingMs + 999UL) / 1000UL;
  } else if (request.state != FREE && request.state != LUNCH_BREAK) {
    return;
  }

  Serial.print("[API] Queuing status: ");
  Serial.println(stateName(request.state));
  if (xQueueOverwrite(syncRequestQueue, &request) != pdPASS) {
    Serial.println("[API] Failed to queue synchronization request");
    return;
  }

  lastServerSyncAttempt = now;
  serverSyncAttempted = true;
}

//==========MAIN FUNCTIONS==========
// Initialize hardware
void setup() {
  Serial.begin(115200);

  for (int i = 0; i < redLedCount; i++) {
    pinMode(redLedPins[i], OUTPUT);
    digitalWrite(redLedPins[i], LOW);
  }
  pinMode(greenLedPin, OUTPUT);
  pinMode(freeButtonPin, INPUT_PULLUP);
  pinMode(occupiedButtonPin, INPUT_PULLUP);
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);
  ledcAttach(whiteLedPin, whiteLedPWMFreq, whiteLedPWMResolution);
  ledcWrite(whiteLedPin, 0);

  Serial.println();
  Serial.println("[SYSTEM] TableBooker starting");
  Serial.println("[SYSTEM] Initial state: WAITING_FOR_CONNECTION");

  syncRequestQueue = xQueueCreate(1, sizeof(SyncRequest));
  syncResultQueue = xQueueCreate(1, sizeof(SyncResult));
  if (syncRequestQueue == nullptr || syncResultQueue == nullptr) {
    Serial.println("[ERROR] Failed to create server synchronization queues");
    while (true) {
      delay(1000);
    }
  }

  if (xTaskCreate(serverSyncTask, "ServerSync", 8192, nullptr, 1, nullptr) != pdPASS) {
    Serial.println("[ERROR] Failed to create server synchronization task");
    while (true) {
      delay(1000);
    }
  }

  setupWifi();
  updateLeds();
}

// Main loop
void loop() {
  bool connection_stable = false;
  freePressed = handleButton(freeButton);
  occupiedPressed = handleButton(occupiedButton);
  connection_stable = updateWiFi();
  updateStateMachine(connection_stable);
  updateLeds();
  updateBuzzer();
  updateServerSync();

  // Clear events after processing them.
  freePressed = false;
  occupiedPressed = false;
}
