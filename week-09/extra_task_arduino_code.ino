#include <SoftwareSerial.h>
#include "HUSKYLENS.h"

HUSKYLENS huskylens;
SoftwareSerial mySerial(4, 5); // RX (Green) on Pin 4, TX (Blue) on Pin 5

// LED Pin Definitions
const int PURPLE_LED = 8;
const int BLUE_LED   = 9;
const int RED_LED    = 10;

// Returns empty string for any ID other than 1, 2, or 3
String getColorName(int id) {
  switch (id) {
    case 1: return "Purple";
    case 2: return "Blue";
    case 3: return "Red";
    default: return "";
  }
}

void setup() {
  Serial.begin(9600);
  mySerial.begin(9600);

  pinMode(PURPLE_LED, OUTPUT);
  pinMode(BLUE_LED, OUTPUT);
  pinMode(RED_LED, OUTPUT);
  digitalWrite(PURPLE_LED, LOW);
  digitalWrite(BLUE_LED, LOW);
  digitalWrite(RED_LED, LOW);
  
  while (!huskylens.begin(mySerial)) {
    Serial.println("ERR");
    delay(1000);
  }
  Serial.println("READY");
}

void loop() {
  if (!huskylens.request()) {
    return;
  }

  bool purpleDetected = false;
  bool blueDetected   = false;
  bool redDetected    = false;
  
  if (!huskylens.available()) {
    Serial.println("NONE");
  } else {
    bool first = true;
    while (huskylens.available()) {
      HUSKYLENSResult result = huskylens.read();
      String colorName = getColorName(result.ID);

      // Skip any unknown/unlearned IDs
      if (colorName == "") {
        continue;
      }

      if (result.ID == 1) purpleDetected = true;
      else if (result.ID == 2) blueDetected = true;
      else if (result.ID == 3) redDetected = true;

      if (!first) {
        Serial.print(";");
      }
      Serial.print(colorName);
      Serial.print(",");
      Serial.print(result.xCenter);
      Serial.print(",");
      Serial.print(result.yCenter);
      first = false;
    }

    // If only unknown objects were in the frame, report NONE
    if (first) {
      Serial.println("NONE");
    } else {
      Serial.println();
    }
  }

  digitalWrite(PURPLE_LED, purpleDetected ? HIGH : LOW);
  digitalWrite(BLUE_LED,   blueDetected   ? HIGH : LOW);
  digitalWrite(RED_LED,    redDetected    ? HIGH : LOW);

  delay(100);
}
