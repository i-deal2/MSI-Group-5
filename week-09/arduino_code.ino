#include <SoftwareSerial.h>
#include "HUSKYLENS.h"

HUSKYLENS huskylens;
SoftwareSerial mySerial(4, 5); // RX (Green) on Pin 4, TX (Blue) on Pin 5

void setup() {
  Serial.begin(9600);
  mySerial.begin(9600);
  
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
  
  if (!huskylens.available()) {
    Serial.println("NONE"); // No colors detected in this frame
  } else {
    bool first = true;
    // Loop through ALL detected objects in the current frame
    while (huskylens.available()) {
      HUSKYLENSResult result = huskylens.read();
      if (!first) {
        Serial.print(";"); // Separator between multiple objects
      }
      Serial.print(result.ID);
      Serial.print(",");
      Serial.print(result.xCenter);
      Serial.print(",");
      Serial.print(result.yCenter);
      first = false;
    }
    Serial.println(); // End of frame
  }

  delay(100);
}
