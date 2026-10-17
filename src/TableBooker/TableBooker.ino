
#include <Arduino.h>

// LED pins
const int redLeds[] = {3, 5, 7, 9};
const int greenLed = 11;
const int whiteLed = 12;

// Button pins
const int freeButton = 16;
const int occupiedButton = 18;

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

void setup() {
  Serial.begin(115200);

  // Configure red LEDs
  for (int i = 0; i < 4; i++) {
    pinMode(redLeds[i], OUTPUT);
  }

  // Configure green and white LEDs
  pinMode(greenLed, OUTPUT);
  pinMode(whiteLed, OUTPUT);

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
      if (stableState == LOW) {
        isOccupied = requestedState;
        updateLeds();

        Serial.println(isOccupied ? "State: OCCUPIED" : "State: FREE");
      }
    }
  }

  lastReading = reading;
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
