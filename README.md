# IMU Monitoring System

**WT61C-TTL + Heltec LoRa 32 V2 + Flask Dashboard**

A wireless IMU monitoring system that captures orientation, acceleration, and gyroscope data from a WITMotion WT61C-TTL sensor and transmits it via LoRa radio to a receiver, viewable in real time through a browser-based dashboard.

---

## System Architecture

| Component | Role | Interface | Connection |
|---|---|---|---|
| WT61C-TTL | IMU Sensor | UART TTL 3.3V | GPIO13/12 |
| Heltec LoRa 32 V2 #1 | Sender | USB Serial / LoRa | COM port |
| Heltec LoRa 32 V2 #2 | Receiver | LoRa | Wireless |
| PC (Flask Server) | Dashboard | USB Serial + HTTP | localhost:5000 |

---

## Hardware

![Hardware Setup](/source/hardware_setup.png)
*WITMotion WT61C-TTL connected to the Heltec LoRa 32 V2 sender board on a breadboard, with live gyroscope and orientation data shown on the OLED displays.*

### WITMotion WT61C-TTL

A 6-axis AHRS module that outputs Roll, Pitch, and Yaw angles along with raw accelerometer and gyroscope data.

| Specification | Value |
|---|---|
| Interface | UART TTL 3.3V |
| Default Baud Rate | 9600 bps |
| Output Rate | Up to 200 Hz |
| Accelerometer Range | ±16 g |
| Gyroscope Range | ±2000 °/s |
| Angle Range | Roll/Pitch/Yaw ±180° |
| Supply Voltage | 3.3V – 5V |
| Logic Level | 3.3V (direct ESP32 compatible) |

### Heltec WiFi LoRa 32 V2

An ESP32-based board with an integrated SX1276 LoRa transceiver and 0.96-inch OLED display. Two boards are used — one as sender, one as receiver.

| Specification | Value |
|---|---|
| MCU | ESP32 (dual-core 240 MHz) |
| LoRa Chip | SX1276 |
| Frequency | 915 MHz (adjustable to 433/868 MHz) |
| OLED | SSD1306 128×64 (SDA=4, SCL=15, RST=16) |
| USB Serial | CP2102 / CH340 (GPIO1/GPIO3) |
| Logic Level | 3.3V |

### Sender Board Pin Assignment

| Signal | WT61C-TTL Pin | Heltec Pin | Notes |
|---|---|---|---|
| Serial TX | TX | GPIO13 (RX2) | Sensor sends data |
| Serial RX | RX | GPIO12 (TX2) | Commands to sensor |
| Power | VCC | 3.3V | Do NOT use 5V |
| Ground | GND | GND | Common ground |

> **Note:** GPIO16 is reserved for OLED RST. GPIO1/3 are reserved for USB Serial. GPIO5/14/19/27/26/18 are reserved for LoRa SPI.

---

## Firmware

### Arduino IDE Configuration

| Setting | Value |
|---|---|
| Board | Heltec WiFi LoRa 32 (V2) |
| Upload Speed | 921600 |
| CPU Frequency | 240 MHz |
| Board URL | `https://resource.heltec.cn/download/package_heltec_esp32_index.json` |

### Required Libraries

| Library | Purpose | Source |
|---|---|---|
| `SSD1306Wire.h` | OLED Display | Bundled with Heltec package |
| `LoRa.h` | LoRa Radio | Library Manager: "LoRa" by Sandeep Mistry |
| `HardwareSerial.h` | UART Communication | Built-in ESP32 library |

### WITMotion Packet Protocol

The WT61C-TTL sends 11-byte binary packets over UART. Each packet starts with `0x55`, followed by a type byte, 8 data bytes, and a checksum byte.

| Byte 0 | Byte 1 | Bytes 2–3 | Bytes 4–5 | Bytes 6–7 | Byte 10 |
|---|---|---|---|---|---|
| 0x55 | Type | Data 1 (LSB, MSB) | Data 2 (LSB, MSB) | Data 3 (LSB, MSB) | Checksum |

| Type Byte | Data Type | Data 1 | Data 2 | Data 3 |
|---|---|---|---|---|
| 0x51 | Accelerometer | Ax | Ay | Az |
| 0x52 | Gyroscope | Gx | Gy | Gz |
| 0x53 | Euler Angles | Roll | Pitch | Yaw |

### LoRa Configuration

Both sender and receiver must use **identical** settings.

| Parameter | Value | Notes |
|---|---|---|
| Frequency | 915 MHz | Change to `433E6` or `868E6` if needed |
| Spreading Factor | 7 | Higher = longer range, slower |
| Bandwidth | 125 kHz | Standard setting |
| Coding Rate | 4/5 | Error correction |
| TX Power | 20 dBm | Sender only, max power |
| Sync Word | 0xF3 | Private network identifier |
| Send Rate | 200 ms (5 Hz) | Configurable via `SEND_INTERVAL_MS` |

### LoRa Packet Format

Data is transmitted as a comma-separated string of `key:value` pairs. Example:

```
R:5.49,P:15.77,Y:44.24,AX:-0.294,AY:0.104,AZ:0.998,GX:0.00,GY:0.12,GZ:0.00,T:38.8,N:660
```

| Key | Meaning | Unit |
|---|---|---|
| R | Roll | Degrees (±180) |
| P | Pitch | Degrees (±180) |
| Y | Yaw | Degrees (±180) |
| AX/AY/AZ | Acceleration X/Y/Z | g-force (±16 g) |
| GX/GY/GZ | Gyroscope X/Y/Z | Degrees/second (±2000) |
| T | Temperature | Celsius |
| N | Packet sequence number | Integer counter |

---

## PC Dashboard

### Architecture

| Component | Description |
|---|---|
| Flask | Web server — serves the dashboard at `http://localhost:5000` |
| Flask-SocketIO | Pushes IMU data to the browser in real time via WebSocket |
| PySerial | Reads raw serial data from the USB-connected Heltec sender board |
| Background Thread | Continuously reads serial, parses data, and emits to all clients |
| Browser (HTML/JS) | Connects via Socket.IO and displays live values and bar indicators |

### Installation

```bash
pip install flask flask-socketio eventlet pyserial
```

### Configuration

Edit the top of `app.py` to match your system:

```python
SERIAL_PORT = "COM6"    # Change to your COM port
SERIAL_BAUD = 115200    # Must match Heltec Serial.begin() baud
```

To find your COM port: open **Device Manager → Ports (COM & LPT)** and look for the Heltec/CP2102 entry.

### Running the Dashboard

1. Connect the Sender Heltec board via USB to your PC.
2. Start the Flask server:
   ```bash
   python app.py
   ```
3. Open your browser and navigate to `http://localhost:5000`.

### Dashboard Panels

| Panel | Shows |
|---|---|
| Roll / Pitch / Yaw | Orientation angles in degrees with progress bar |
| Accelerometer | X, Y, Z acceleration in g-force (3 decimal places) |
| Gyroscope | X, Y, Z angular velocity in degrees/second |
| Stats Bar | Temperature, packet count, refresh rate (Hz), last update time, COM port |
| Connection Status | Green pulsing dot = connected, red dot = disconnected |

![IMU Live Dashboard](/source/dashboard_view.png)
*Live browser dashboard showing Roll/Pitch/Yaw, Accelerometer, and Gyroscope readings streamed in real time via LoRa and Flask-SocketIO.*

---

## Troubleshooting

| Problem | Cause | Solution |
|---|---|---|
| All values show 0.00 | TX/RX wires swapped or wrong baud rate | Swap GPIO13 and GPIO12 wires. Try `IMU_BAUD 115200`. |
| `PermissionError` on COM port | Arduino IDE Serial Monitor is open | Close Serial Monitor before running `app.py`. |
| Dashboard shows NO SIGNAL | WebSocket blocked or server not running | Access via `http://localhost:5000`, not by opening the HTML file directly. |
| LoRa FAILED on startup | Wrong SPI pins or module not connected | Check LoRa pin definitions match Heltec V2 pinout. |
| OLED blank | RST pin not toggled | Ensure `OLED_RST` (GPIO16) is toggled LOW then HIGH in `setup()`. |
| `SERIAL_8N1` compile error | Board package version incompatibility | Replace `SERIAL_8N1` with `134217756UL` in `imuSerial.begin()`. |
| Receiver shows NO SIGNAL | LoRa settings mismatch between boards | Verify frequency, SF, bandwidth, and sync word are identical on both boards. |

---

## File Reference

| File | Description |
|---|---|
| `WT61C_Heltec_SENDER.ino` | Arduino sketch for the board connected to the WT61C-TTL sensor. Reads IMU data, displays on OLED, transmits via LoRa. |
| `WT61C_Heltec_RECEIVER.ino` | Arduino sketch for the second Heltec board. Receives LoRa packets, parses data, and displays on OLED with 3 rotating pages. |
| `app.py` | Flask + SocketIO web server. Reads USB serial from sender board, parses IMU data, and serves the browser dashboard at `http://localhost:5000`. |
