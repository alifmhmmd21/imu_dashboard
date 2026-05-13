// ============================================================
//  SENDER — WT61C-TTL + Heltec LoRa 32 V2
//  Reads IMU data, sends via LoRa, displays on local OLED
//
//  Wiring:
//    WT61C-TTL TX  →  GPIO13 (UART2 RX)
//    WT61C-TTL RX  →  GPIO12 (UART2 TX)
//    WT61C-TTL VCC →  3.3V
//    WT61C-TTL GND →  GND
// ============================================================

#include <HardwareSerial.h>
#include "SSD1306Wire.h"
#include <SPI.h>
#include <LoRa.h>

// ── OLED ─────────────────────────────────────────────────────
SSD1306Wire display(0x3C, 4, 15);
#define OLED_RST 16

// ── LoRa pins (Heltec LoRa 32 V2) ────────────────────────────
#define LORA_SCK   5
#define LORA_MISO  19
#define LORA_MOSI  27
#define LORA_SS    18
#define LORA_RST   14
#define LORA_DIO0  26
#define LORA_FREQ  915E6

// ── UART2 for WT61C-TTL ───────────────────────────────────────
HardwareSerial imuSerial(2);
#define IMU_RX_PIN  13
#define IMU_TX_PIN  12
#define IMU_BAUD    115200

// ── Sensor values ─────────────────────────────────────────────
float accX,   accY,   accZ;
float gyroX,  gyroY,  gyroZ;
float angleX, angleY, angleZ;
float temperature;

// ── Packet buffer ─────────────────────────────────────────────
#define PACKET_LEN 11
uint8_t buf[PACKET_LEN];
uint8_t bufIdx    = 0;
bool    receiving = false;

// ── Timing ────────────────────────────────────────────────────
uint32_t lastSend    = 0;
uint32_t packetCount = 0;
#define  SEND_INTERVAL_MS 200

// ─────────────────────────────────────────────────────────────
void setup() {
  Serial.begin(115200);

  // Reset & init OLED
  pinMode(OLED_RST, OUTPUT);
  digitalWrite(OLED_RST, LOW);
  delay(50);
  digitalWrite(OLED_RST, HIGH);
  display.init();
  display.flipScreenVertically();

  // Init LoRa
  SPI.begin(LORA_SCK, LORA_MISO, LORA_MOSI, LORA_SS);
  LoRa.setPins(LORA_SS, LORA_RST, LORA_DIO0);

  display.clear();
  display.setFont(ArialMT_Plain_10);
  display.drawString(0, 0, "Starting LoRa...");
  display.display();

  if (!LoRa.begin(LORA_FREQ)) {
    display.drawString(0, 16, "LoRa FAILED!");
    display.display();
    Serial.println("LoRa init failed!");
    while (1);
  }

  LoRa.setSpreadingFactor(7);
  LoRa.setSignalBandwidth(125E3);
  LoRa.setCodingRate4(5);
  LoRa.setTxPower(20);
  LoRa.setSyncWord(0xF3);

  // Init IMU — use 134217756UL instead of SERIAL_8N1
  imuSerial.begin(IMU_BAUD, 134217756UL, IMU_RX_PIN, IMU_TX_PIN);

  // Splash
  display.clear();
  display.setFont(ArialMT_Plain_16);
  display.drawString(0, 0, "IMU SENDER");
  display.setFont(ArialMT_Plain_10);
  display.drawString(0, 20, "LoRa : OK");
  display.drawString(0, 32, "IMU  : OK");
  display.drawString(0, 44, "915MHz  SF7  20dBm");
  display.display();
  delay(1500);

  Serial.println("[OK] Sender ready");
}

// ── Checksum ──────────────────────────────────────────────────
bool verifyChecksum(uint8_t* p) {
  uint8_t sum = 0;
  for (int i = 0; i < PACKET_LEN - 1; i++) sum += p[i];
  return (sum == p[PACKET_LEN - 1]);
}

// ── Parse WITMotion packet ────────────────────────────────────
void parsePacket(uint8_t* p) {
  if (!verifyChecksum(p)) return;

  int16_t r0 = (int16_t)(p[3] << 8 | p[2]);
  int16_t r1 = (int16_t)(p[5] << 8 | p[4]);
  int16_t r2 = (int16_t)(p[7] << 8 | p[6]);
  int16_t r3 = (int16_t)(p[9] << 8 | p[8]);

  switch (p[1]) {
    case 0x51:
      accX        = r0 / 32768.0f * 16.0f;
      accY        = r1 / 32768.0f * 16.0f;
      accZ        = r2 / 32768.0f * 16.0f;
      temperature = r3 / 340.0f + 36.53f;
      break;
    case 0x52:
      gyroX = r0 / 32768.0f * 2000.0f;
      gyroY = r1 / 32768.0f * 2000.0f;
      gyroZ = r2 / 32768.0f * 2000.0f;
      break;
    case 0x53:
      angleX = r0 / 32768.0f * 180.0f;
      angleY = r1 / 32768.0f * 180.0f;
      angleZ = r2 / 32768.0f * 180.0f;
      break;
  }
}

// ── Read IMU ──────────────────────────────────────────────────
void readIMU() {
  while (imuSerial.available()) {
    uint8_t b = imuSerial.read();
    if (b == 0x55) { bufIdx = 0; receiving = true; }
    if (receiving) {
      buf[bufIdx++] = b;
      if (bufIdx == PACKET_LEN) {
        parsePacket(buf);
        receiving = false;
        bufIdx = 0;
      }
    }
  }
}

// ── Send via LoRa ─────────────────────────────────────────────
void sendLoRa() {
  if (millis() - lastSend < SEND_INTERVAL_MS) return;
  lastSend = millis();
  packetCount++;

  String payload = "";
  payload += "R:"   + String(angleX, 2);
  payload += ",P:"  + String(angleY, 2);
  payload += ",Y:"  + String(angleZ, 2);
  payload += ",AX:" + String(accX, 3);
  payload += ",AY:" + String(accY, 3);
  payload += ",AZ:" + String(accZ, 3);
  payload += ",GX:" + String(gyroX, 2);
  payload += ",GY:" + String(gyroY, 2);
  payload += ",GZ:" + String(gyroZ, 2);
  payload += ",T:"  + String(temperature, 1);
  payload += ",N:"  + String(packetCount);

  LoRa.beginPacket();
  LoRa.print(payload);
  LoRa.endPacket();

  Serial.println("Sent: " + payload);
}

// ── Update OLED ───────────────────────────────────────────────
void updateOLED() {
  char line[28];
  display.clear();
  display.setFont(ArialMT_Plain_10);
  display.drawString(0, 0, "SENDER  #" + String(packetCount));
  display.drawHorizontalLine(0, 11, 128);

  snprintf(line, sizeof(line), "Roll : %7.2f deg", angleX);
  display.drawString(0, 14, line);
  snprintf(line, sizeof(line), "Pitch: %7.2f deg", angleY);
  display.drawString(0, 26, line);
  snprintf(line, sizeof(line), "Yaw  : %7.2f deg", angleZ);
  display.drawString(0, 38, line);
  snprintf(line, sizeof(line), "Az:%.2fg  T:%.1fC", accZ, temperature);
  display.drawString(0, 52, line);

  display.display();
}

// ─────────────────────────────────────────────────────────────
void loop() {
  readIMU();
  sendLoRa();
  updateOLED();
}
