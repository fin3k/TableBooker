
#include <Arduino.h>
#define BUZZER_ON false
           
// LED pins
const int redLeds[] = {3, 5, 7, 9};
const int greenLed = 11;
const int whiteLed = 12;

// Button pins
const int freeButton = 16;
const int occupiedButton = 18;

// Buzzer pin
const int buzzerPin = 33;

// Table state
bool isOccupied = false;

// Debounce settings
const unsigned long debounceDelay = 50;

int lastFreeReading = HIGH;
int lastOccupiedReading = HIGH;

int stableFreeState = HIGH;
int stableOccupiedState = HIGH;

unsigned long freeDebounceTime = 0;
unsigned long occupiedDebounceTime = 0;

// Buzzer timing
const unsigned long beepDuration = 150;
const unsigned long beepPause = 50;

int beepsRemaining = 0;
bool buzzerOn = false;
unsigned long buzzerTimer = 0;

void setup() {
  Serial.begin(115200);

  // Configure red LEDs
  for (int i = 0; i < 4; i++) {
    pinMode(redLeds[i], OUTPUT);
  }

  // Configure green and white LEDs
  pinMode(greenLed, OUTPUT);
  pinMode(whiteLed, OUTPUT);

  // Configure buzzer
  pinMode(buzzerPin, OUTPUT);
  digitalWrite(buzzerPin, LOW);

  // Configure buttons with internal pull-up resistors
  pinMode(freeButton, INPUT_PULLUP);
  pinMode(occupiedButton, INPUT_PULLUP);

  // Initialize the table as free
  updateLeds();

  Serial.println("Foosball table controller started.");
  Serial.println("Initial state: FREE");
}

void loop() {
  handleButton(freeButton, lastFreeReading,
               stableFreeState, freeDebounceTime,
               false);

  handleButton(occupiedButton, lastOccupiedReading,
               stableOccupiedState, occupiedDebounceTime,
               true);

  if (BUZZER_ON) {
    updateBuzzer();
  }
}

void handleButton(
  int pin,
  int &lastReading,
  int &stableState,
  unsigned long &debounceTime,
  bool requestedState
) {
  int reading = digitalRead(pin);

  // Restart the debounce timer when the reading changes
  if (reading != lastReading) {
    debounceTime = millis();
  }

  // Accept the new state after it remains stable
  if ((millis() - debounceTime) >= debounceDelay) {
    if (reading != stableState) {
      stableState = reading;

      // Buttons are active LOW with INPUT_PULLUP
      if (stableState == LOW && isOccupied != requestedState) {
        isOccupied = requestedState;
        updateLeds();

        // One beep for OCCUPIED, two beeps for FREE
        startBeeps(isOccupied ? 1 : 2);

        Serial.println(isOccupied ? "State: OCCUPIED" : "State: FREE");
      }
    }
  }

  lastReading = reading;
}

void startBeeps(int count) {
  beepsRemaining = count;
  buzzerOn = false;
  buzzerTimer = millis() - beepPause;
}

void updateBuzzer() {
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
}

void updateLeds() {
  // Green LED is on only when the table is free
  digitalWrite(greenLed, isOccupied ? LOW : HIGH);

  // All red LEDs are on when the table is occupied
  for (int i = 0; i < 4; i++) {
    digitalWrite(redLeds[i], isOccupied ? HIGH : LOW);
  }

  // Wi-Fi/server status LED is not used yet
  digitalWrite(whiteLed, LOW);
}
