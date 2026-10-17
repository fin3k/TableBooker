
#include <Arduino.h>

// LED
const int redLeds[] = {3, 5, 7, 9};
const int greenLed = 11;
const int whiteLed = 12;

// Switches
const int greenButton = 16;
const int redButton = 18;

// Diod state
bool ledsOn = false;

// switch operation
bool lastButtonState = HIGH;
unsigned long lastDebounceTime = 0;
const unsigned long debounceDelay = 50;

void setup() {
  Serial.begin(115200);

  // red diod config
  for (int i = 0; i < 4; i++) {
    pinMode(redLeds[i], OUTPUT);
    digitalWrite(redLeds[i], LOW);
  }

  // white and green config
  pinMode(greenLed, OUTPUT);
  pinMode(whiteLed, OUTPUT);

  digitalWrite(greenLed, LOW);
  digitalWrite(whiteLed, LOW);

  // button config
  pinMode(greenButton, INPUT_PULLUP);
  pinMode(redButton, INPUT_PULLUP);

  Serial.println("Test LED ESP32-S2");
  Serial.println("Click green button to switch LEDs");
}

void loop() {
  bool buttonState = digitalRead(greenButton);

  if (buttonState != lastButtonState) {
    lastDebounceTime = millis();
  }

  if ((millis() - lastDebounceTime) > debounceDelay) {
    static bool confirmedButtonState = HIGH;

    if (buttonState != confirmedButtonState) {
      confirmedButtonState = buttonState;

      if (confirmedButtonState == LOW) {
        ledsOn = !ledsOn;

        for (int i = 0; i < 4; i++) {
          digitalWrite(redLeds[i], ledsOn ? HIGH : LOW);
        }

        digitalWrite(greenLed, ledsOn ? HIGH : LOW);
        digitalWrite(whiteLed, ledsOn ? HIGH : LOW);

        Serial.println(ledsOn ? "All LEDs: ON" : "All LEDs OFF");
      }
    }
  }

  lastButtonState = buttonState;
}
