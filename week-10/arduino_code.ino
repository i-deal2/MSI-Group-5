#include <Wire.h>
#include <Adafruit_MPU6050.h>
#include <Adafruit_Sensor.h>
#include <SoftwareSerial.h>

#define LIMIT_PIN 2
#define RELAY_PIN 7
#define LIDAR_RX 10  // Connects to TF-Luna TXD
#define LIDAR_TX 11  // Connects to TF-Luna RXD
#define SLAVE_ID 1

uint16_t holdingRegisters[5] = {0, 0, 0, 0, 0};

Adafruit_MPU6050 mpu;
bool mpuReady = false;

SoftwareSerial lidarSerial(LIDAR_RX, LIDAR_TX);
uint16_t lidarDistance = 0;

// Standard Modbus RTU CRC-16 calculation
uint16_t modbusCRC(uint8_t *buf, uint8_t len) {
  uint16_t crc = 0xFFFF;
  for (uint8_t pos = 0; pos < len; pos++) {
    crc ^= (uint16_t)buf[pos];
    for (uint8_t i = 8; i != 0; i--) {
      if ((crc & 0x0001) != 0) {
        crc >>= 1;
        crc ^= 0xA001;
      } else {
        crc >>= 1;
      }
    }
  }
  return crc;
}

void readTFLuna() {
  static uint8_t buf[9];
  static uint8_t idx = 0;

  while (lidarSerial.available()) {
    uint8_t b = lidarSerial.read();
    if (idx == 0 && b != 0x59) continue;
    if (idx == 1 && b != 0x59) { idx = 0; continue; }
    buf[idx++] = b;

    if (idx == 9) {
      uint16_t checksum = 0;
      for (int i = 0; i < 8; i++) checksum += buf[i];
      if ((checksum & 0xFF) == buf[8]) {
        lidarDistance = buf[2] | (buf[3] << 8);
      }
      idx = 0;
    }
  }
}

// Built-in Modbus RTU Slave handler (supports FC 03 Read & FC 06 Write)
void pollModbus() {
  static uint8_t req[8];
  static uint8_t reqIdx = 0;
  static unsigned long lastByteTime = 0;

  while (Serial.available()) {
    if (millis() - lastByteTime > 20) reqIdx = 0; // Reset frame on timeout
    lastByteTime = millis();
    if (reqIdx < 8) {
      req[reqIdx++] = Serial.read();
    } else {
      Serial.read();
    }

    if (reqIdx == 8) {
      reqIdx = 0;
      if (req[0] != SLAVE_ID) return;

      uint16_t receivedCRC = req[6] | (req[7] << 8);
      if (modbusCRC(req, 6) != receivedCRC) return;

      uint8_t fc = req[1];
      uint16_t startAddr = (req[2] << 8) | req[3];
      uint16_t valOrQty  = (req[4] << 8) | req[5];

      if (fc == 3 && startAddr + valOrQty <= 5) {
        // Function Code 03: Read Holding Registers
        uint8_t resp[20];
        resp[0] = SLAVE_ID;
        resp[1] = 3;
        resp[2] = valOrQty * 2;
        for (uint8_t i = 0; i < valOrQty; i++) {
          resp[3 + i * 2] = highByte(holdingRegisters[startAddr + i]);
          resp[4 + i * 2] = lowByte(holdingRegisters[startAddr + i]);
        }
        uint8_t len = 3 + valOrQty * 2;
        uint16_t crc = modbusCRC(resp, len);
        resp[len]     = lowByte(crc);
        resp[len + 1] = highByte(crc);
        Serial.write(resp, len + 2);
      }
      else if (fc == 6 && startAddr < 5) {
        // Function Code 06: Write Single Holding Register
        holdingRegisters[startAddr] = valOrQty;
        Serial.write(req, 8); // Echo request back per Modbus standard
      }
    }
  }
}

void setup() {
  pinMode(LIMIT_PIN, INPUT_PULLUP);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  Serial.begin(9600);
  lidarSerial.begin(115200);

  Wire.begin();
  Wire.setWireTimeout(3000, true);
  mpuReady = mpu.begin();
}

void loop() {
  // Register 0: Limit Switch (1 = Pressed, 0 = Released)
  holdingRegisters[0] = (digitalRead(LIMIT_PIN) == LOW) ? 1 : 0;

  // Register 1: MPU6050 X-axis acceleration (scaled x100)
  if (mpuReady) {
    sensors_event_t a, g, temp;
    if (mpu.getEvent(&a, &g, &temp)) {
      holdingRegisters[1] = (uint16_t)((int16_t)(a.acceleration.x * 100));
    }
  }

  // Register 2: TF-Luna Distance (cm)
  readTFLuna();
  holdingRegisters[2] = lidarDistance;

  // Handle Modbus RTU frames from Raspberry Pi
  pollModbus();

  // Register 3: Relay Output (swap HIGH/LOW if your relay is Active-LOW)
  digitalWrite(RELAY_PIN, (holdingRegisters[3] == 1) ? HIGH : LOW);
}
