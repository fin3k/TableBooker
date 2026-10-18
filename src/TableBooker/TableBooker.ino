
#include <Arduino.h>
#define BUZZER_ON 0

// Pin configuration
const int redLedPins[] = {3, 5, 7, 9};
const int greenLedPin = 11;
const int whiteLedPin = 12;

const int freeButtonPin = 16;
const int occupiedButtonPin = 18;
const int buzzerPin = 33;

const int redLedCount = 4;

// State machine
enum SystemState {
  WAITING_FOR_CONNECTION,
  FREE,
  OCCUPIED
};

SystemState currentState = WAITING_FOR_CONNECTION;

// Button handling
const unsigned long debounceDelay = 50;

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
const unsigned long beepDuration = 150;
const unsigned long beepPause = 50;

int beepsRemaining = 0;
bool buzzerOn = false;
unsigned long buzzerTimer = 0;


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

  updateLeds();

  // Temporary startup behavior until Wi-Fi is implemented.
  currentState = FREE;
  updateLeds();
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
void updateStateMachine() {
  switch (currentState) {
    case WAITING_FOR_CONNECTION:
      // Wi-Fi connection logic will be implemented here.
      // For now, transition to FREE immediately.
      currentState = FREE;
      break;

    case FREE:
      if (occupiedPressed) {
        currentState = OCCUPIED;
        Serial.println("Table is now occupied.");
#if BUZZER_ON
        startBeeps(1);
#endif
      }
      break;

    case OCCUPIED:
      if (freePressed) {
        currentState = FREE;
        Serial.println("Table is now free.");
#if BUZZER_ON
        startBeeps(2);
#endif
      }
      break;
  }
}


// Update LEDs based on current state
void updateLeds() {
  for (int i = 0; i < redLedCount; i++) {
    digitalWrite(redLedPins[i],
                 currentState == OCCUPIED ? HIGH : LOW);
  }

  digitalWrite(greenLedPin,
               currentState == FREE ? HIGH : LOW);

  // White LED will indicate server connectivity later.
  digitalWrite(whiteLedPin, LOW);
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


// Main loop
void loop() {
  freePressed = handleButton(freeButton);
  occupiedPressed = handleButton(occupiedButton);

  updateStateMachine();
  updateLeds();
  updateBuzzer();

  // Clear events after processing them.
  freePressed = false;
  occupiedPressed = false;
}
