# Experiment 9: Modbus Protocol

## Hardware & Circuit Setup (Arduino Uno Slave & Raspberry Pi Master)

### 1. System Architecture
* **Modbus Master:** Raspberry Pi running Python 3 (`minimalmodbus` + built-in HTTP SCADA Web Monitor at `http://127.0.0.1:5000`).
* **Modbus Slave (PLC Simulator):** Arduino Uno connected to the Raspberry Pi via USB serial (`/dev/ttyUSB0`, **9600 baud**, **Slave ID 1**).

### 2. Wiring Connections (Arduino Uno)
* **Microswitch (Limit Switch)**
  * **COM** → Arduino **GND**
  * **NO** (Normally Open) → Arduino **D2** (`INPUT_PULLUP`; `0` = Released, `1` = Pressed)
  * **NC** → *Unconnected*
* **MPU6050 Accelerometer / Gyroscope (I2C)**
  * **VCC** → Arduino **5V**
  * **GND** → Arduino **GND**
  * **SDA** → Arduino **A4**
  * **SCL** → Arduino **A5**
* **TF-Luna LiDAR Distance Sensor (UART Mode)**
  * **Pin 1 (`+5V`)** → Arduino **5V**
  * **Pin 2 (`RXD`)** → Arduino **D11** (`SoftwareSerial TX`)
  * **Pin 3 (`TXD`)** → Arduino **D10** (`SoftwareSerial RX`)
  * **Pin 4 (`GND`)** → Arduino **GND**
  * **Pin 5 (`CFG`)** → *Unconnected* (kept floating for UART mode)
  * **Pin 6 (`MUX`)** → *Unconnected*
* **5V Relay Module & Micro Water Pump (Isolated Power)**
  * *Control Side (Active-HIGH):* **DC+** → **5V**, **DC-** → **GND**, **IN** → Arduino **D7** (`HIGH` = ON, `LOW` = OFF)
  * *Load Side:* Relay **COM** → External 5V Supply `+`, Relay **NO** → Pump `+`, External 5V Supply `-` → Pump `-`

### 3. Modbus RTU Holding Register Map
| Register | Parameter | Access | Description / Scaling |
| :--- | :--- | :--- | :--- |
| **0** | Limit Switch | Read (`FC 03`) | `0` = Released, `1` = Pressed |
| **1** | MPU6050 Accel X | Read (`FC 03`) | Signed 16-bit integer scaled by `100` (`raw / 100.0` in m/s²) |
| **2** | TF-Luna LiDAR | Read (`FC 03`) | Distance in `cm` |
| **3** | Water Pump Relay | Write (`FC 06`) | `0` = OFF, `1` = ON |
| **4** | Reserved | Read/Write | Unused (buffer register) |

### 4. Automation & Trigger Logic
* **Auto Mode (Default):** The water pump turns **ON** when **any** of the following triggers:
  * Limit Switch is **Pressed** (`1`)
  * TF-Luna LiDAR distance is **< 15 cm** (`0 < dist < 15`)
  * MPU6050 tilt magnitude **|Accel X| > 5.0 m/s²**
* **Manual Override:** Use the web dashboard buttons (**Auto Mode**, **Force Pump ON**, **Force Pump OFF**) to override sensor automation in real time.

---

## Software Setup

### 1. Arduino Uno (Modbus Slave)
1. Open the Arduino IDE and check for the required **external libraries** (these do not come pre-installed). If they are not found under **Sketch → Include Library**, install them from the **Library Manager** (**Sketch → Include Library → Manage Libraries...**):
   * `Adafruit MPU6050` *(click **Install All** if prompted to include dependencies like `Adafruit BusIO`)*
   * `Adafruit Unified Sensor` *(install manually if not pulled in automatically)*
   * *(Note: `Wire.h` and `SoftwareSerial.h` are built into the Arduino IDE, and custom CRC-16 Modbus RTU polling is included directly in the sketch.)*
2. Connect the Arduino Uno to your computer and upload the slave `.ino` sketch.
3. Close the Arduino Serial Monitor after uploading so the USB serial port is free.
   
### 2. Raspberry Pi (Modbus Master & Web Dashboard)
1. Plug the Arduino Uno into any USB-A port on the Raspberry Pi and verify the serial port name:
   ```bash
   ls /dev/ttyUSB* /dev/ttyACM*

(Video Link)[https://vt.tiktok.com/ZSGb8mY1d/]
