
#include <Arduino.h>
#include <WiFi.h>
#include "secrets.h"

#define BUZZER_ON 0
#define OCCUPIED_TIME_MINUTES 20UL
#define WIFI_TIMEOUT_MS 10000UL

//==========Global variables==========
// Pin configuration
const int redLedPins[] = {3, 5, 7, 9};
const int greenLedPin = 11;
const int whiteLedPin = 12;

const int freeButtonPin = 16;
const int occupiedButtonPin = 18;
const int buzzerPin = 33;

const int redLedCount = 4;

// Occupancy timer configuration
const unsigned long occupiedDurationMs =
    OCCUPIED_TIME_MINUTES * 60UL * 1000UL;

const unsigned long ledIntervalMs =
    occupiedDurationMs / 4UL;

const unsigned long finalBlinkDurationMs =
    occupiedDurationMs / 20UL;

const unsigned long blinkIntervalMs = 500UL;

unsigned long occupiedStartTime = 0;

// State machine
enum SystemState {
  WAITING_FOR_CONNECTION,
  FREE,
  OCCUPIED
};

SystemState currentState = WAITING_FOR_CONNECTION;

// Button handling
const unsigned long debounceDelay = 50UL;

struct Button {
  int pin;
  bool lastReading;
  bool stableState;
  unsigned long lastChangeTime;
};

Button freeButton = {freeButtonPin, HIGH, HIGH, 0};
Button occupiedButton = {occupiedButtonPin, HIGH, HIGH, 0};

// Button events
bool freePressed = false;
bool occupiedPressed = false;

// Buzzer timing
const unsigned long beepDuration = 150UL;
const unsigned long beepPause = 50UL;

int beepsRemaining = 0;
bool buzzerOn = false;
unsigned long buzzerTimer = 0;

//Wifi handling
unsigned long lastWifiRetryTime = 0;
bool wasWifiConnected = false;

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

  if (currentState == OCCUPIED) {
    occupiedStartTime = millis();

    Serial.print("[TIMER] Occupied timer started: ");
    Serial.print(OCCUPIED_TIME_MINUTES);
    Serial.println(" minutes");
  }

  if (currentState == FREE) {
    Serial.println("[TIMER] Occupied timer stopped/reset");
  }
}

void setupWifi() {
  WiFi.mode(WIFI_STA);
  WiFi.setAutoReconnect(true);
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

  lastWifiRetryTime = millis();

  Serial.print("[WiFi] Connecting to: ");
  Serial.println(WIFI_SSID);
}

bool updateWiFi() {
  unsigned long now = millis();
  bool connected = (WiFi.status() == WL_CONNECTED);

  if (connected && !wasWifiConnected) {
    Serial.println("[WiFi] Connected!");
    Serial.print("[WiFi] IP address: ");
    Serial.println(WiFi.localIP());
  }
  if (!connected && wasWifiConnected) {
    Serial.println("[WiFi] Connection lost");
  }
  if (!connected &&
      now - lastWifiRetryTime >= WIFI_TIMEOUT_MS) {
    Serial.println("[WiFi] Retrying connection...");
    WiFi.reconnect();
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


// Update state machine

void updateStateMachine(bool connection_stable) {
  switch (currentState) {
    case WAITING_FOR_CONNECTION:
      if (connection_stable) {
        setState(FREE);
      }
      break;

    case FREE:
      if (occupiedPressed) {
        setState(OCCUPIED);

#if BUZZER_ON
        startBeeps(1);
#endif
      }
      break;

    case OCCUPIED: {
      unsigned long elapsed = millis() - occupiedStartTime;
      bool timerExpired = elapsed >= occupiedDurationMs;

      if (freePressed) {
        Serial.println("[EVENT] FREE button pressed");
        setState(FREE);

#if BUZZER_ON
        startBeeps(2);
#endif
      } else if (timerExpired) {
        Serial.println("[TIMER] Time expired");
        setState(FREE);

#if BUZZER_ON
        startBeeps(2);
#endif
      }

      break;
    }
  }
}



// Update LEDs based on the current state and timer
void updateLeds() {
  unsigned long now = millis();

  // Green LED indicates that the table is free.
  digitalWrite(greenLedPin,
               currentState == FREE ? HIGH : LOW);

  // White LED will indicate Wifi Connection
  digitalWrite(
    whiteLedPin,
    WiFi.status() == WL_CONNECTED ? HIGH : LOW
);

  int litRedLedCount = 0;
  bool blinkLastLed = false;
  
  //Red LEDs indicate the occupancy timer.
  if (currentState == OCCUPIED) {
    unsigned long elapsed = now - occupiedStartTime;

    if (elapsed < occupiedDurationMs) {
      // Four LEDs represent four quarters of the timer.
      litRedLedCount =
          redLedCount - (elapsed / ledIntervalMs);

      // Blink the remaining LED during the final 1/20 of the timer.
      if (elapsed >= occupiedDurationMs - finalBlinkDurationMs) {
        blinkLastLed = true;
      }
    } else {
      // Timer expired: turn off all red LEDs.
      // The state remains OCCUPIED until FREE is pressed.
      litRedLedCount = 0;
    }
  }

  for (int i = 0; i < redLedCount; i++) {
    bool ledOn = (i < litRedLedCount);

    // Only the remaining LED blinks during the final interval.
    if (blinkLastLed && i == 0) {
      ledOn = ((now / blinkIntervalMs) % 2UL) == 0;
    }

    digitalWrite(redLedPins[i], ledOn ? HIGH : LOW);
  }
}


// Start a non-blocking beep sequence
void startBeeps(int count) {
#if BUZZER_ON
  beepsRemaining = count;
  buzzerOn = false;
  buzzerTimer = millis() - beepPause;
#else
  (void)count;
#endif
}


// Update buzzer without blocking the main loop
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
  } else if (buzzerOn && now - buzzerTimer >= beepDuration) {
    digitalWrite(buzzerPin, LOW);
    buzzerOn = false;
    buzzerTimer = now;
    beepsRemaining--;
  }
#else
  digitalWrite(buzzerPin, LOW);
#endif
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
  pinMode(whiteLedPin, OUTPUT);

  pinMode(freeButtonPin, INPUT_PULLUP);
  pinMode(occupiedButtonPin, INPUT_PULLUP);

  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);

  Serial.println();
  Serial.println("[SYSTEM] TableBooker starting");
  Serial.println("[SYSTEM] Initial state: WAITING_FOR_CONNECTION");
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

  // Clear events after processing them.
  freePressed = false;
  occupiedPressed = false;
}
